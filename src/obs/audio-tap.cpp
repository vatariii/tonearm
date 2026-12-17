// SPDX-License-Identifier: GPL-2.0-or-later
#include "audio-tap.hpp"

#include <obs-module.h>
#include <obs.h>
#include <util/platform.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <map>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

namespace tonearm {

namespace {

constexpr uint64_t kQuietNs = 300'000'000ull;  // no audio for this long -> bars rest
constexpr uint64_t kRetryNs = 2'000'000'000ull; // missing source retry interval
constexpr auto kPeriod = std::chrono::milliseconds(20); // 50 Hz analysis

struct Tap {
	std::string uuid;

	// Worker thread only.
	obs_source_t *source = nullptr; // strong reference while the callback is attached
	std::unique_ptr<SpectrumAnalyzer> analyzer;
	uint64_t nextRetryNs = 0;
	TapStatus workStatus = TapStatus::Missing;
	SpectrumFrame workFrame;
	WaveFrame workWave;
	bool wantSpectrum = false, wantWave = false; // copied from the counts each round

	// Audio thread (writer) and worker (reader).
	AudioRing ring{8192};
	std::atomic<uint64_t> lastAudioNs{0};
	int channels = 2; // fixed before the callback is added

	// Guarded by Impl::m.
	int refs = 0;
	int spectrumRefs = 0, waveRefs = 0;
	bool retired = false;   // no handle left; waiting for the worker to detach it
	bool attempted = false; // the worker has tried to attach at least once
	TapStatus status = TapStatus::Missing;
	SpectrumFrame frame;
	WaveFrame wave;
};

constexpr size_t kWaveWindow = 1024; // samples shown across the scope (about 21 ms at 48 kHz)

// Runs on OBS's audio thread under the source's audio callback mutex. Bounded work:
// one pass over the block; no locks, allocation, logging or waiting.
void onAudio(void *param, obs_source_t *, const struct audio_data *audio, bool muted)
{
	Tap *tap = static_cast<Tap *>(param);
	if (!audio || audio->frames == 0)
		return;
	const float *planes[MAX_AV_PLANES] = {};
	for (int c = 0; c < tap->channels; ++c)
		planes[c] = reinterpret_cast<const float *>(audio->data[c]);
	tap->ring.writePlanar(planes, tap->channels, audio->frames, muted);
	tap->lastAudioNs.store(os_gettime_ns(), std::memory_order_relaxed);
}

} // namespace

struct AudioTaps::Impl {
	std::mutex life; // serializes shutdown calls
	mutable std::mutex m;
	std::condition_variable cv;
	std::map<std::string, std::shared_ptr<Tap>> taps; // live taps, by source UUID
	struct Handle {
		std::shared_ptr<Tap> tap;
		TapUse use = TapUse::Spectrum;
	};
	std::map<uint64_t, Handle> handles;
	// Taps without handles. The worker removes their callbacks; the Tap object (the
	// callback's data) lives until then, so a running callback never sees freed memory.
	std::vector<std::shared_ptr<Tap>> retired;
	uint64_t nextHandle = 1;
	bool stop = false;
	bool wake = false;
	bool running = false;
	std::thread worker;
	std::atomic<int> attached{0};
	std::atomic<int> testDelayMs{0};
	std::vector<float> block = std::vector<float>(SpectrumAnalyzer::kSize); // worker only

	// Worker thread only, never with `m` held: these call into OBS, and a final
	// release can run the source's destructor.
	void attach(Tap &t)
	{
		obs_source_t *src = obs_get_source_by_uuid(t.uuid.c_str());
		if (!src) {
			t.workStatus = TapStatus::Missing;
			t.nextRetryNs = os_gettime_ns() + kRetryNs;
			return;
		}
		if (!(obs_source_get_output_flags(src) & OBS_SOURCE_AUDIO)) {
			obs_source_release(src);
			t.workStatus = TapStatus::NoAudio;
			t.nextRetryNs = os_gettime_ns() + kRetryNs;
			return;
		}
		audio_t *audio = obs_get_audio();
		t.channels = std::clamp(static_cast<int>(audio ? audio_output_get_channels(audio) : 2), 1, MAX_AV_PLANES);
		const float rate = audio ? static_cast<float>(audio_output_get_sample_rate(audio)) : 48000.0f;
		if (!t.analyzer || t.analyzer->sampleRate() != rate)
			t.analyzer = std::make_unique<SpectrumAnalyzer>(rate);
		t.lastAudioNs.store(0, std::memory_order_relaxed);
		t.source = src;
		t.workStatus = TapStatus::Quiet;
		t.workFrame = {};
		t.workWave = {};
		obs_source_add_audio_capture_callback(src, onAudio, &t);
		attached.fetch_add(1);
	}

	void detach(Tap &t)
	{
		if (!t.source)
			return;
		// Returns only once no callback for this tap is running (OBS holds the
		// callback mutex while calling), so the tap can be freed right after.
		obs_source_remove_audio_capture_callback(t.source, onAudio, &t);
		obs_source_release(t.source);
		t.source = nullptr;
		t.workFrame = {};
		t.workWave = {};
		attached.fetch_sub(1);
	}

	void service(Tap &t, uint64_t now)
	{
		if (t.source && obs_source_removed(t.source)) {
			detach(t);
			t.workStatus = TapStatus::Missing;
			t.nextRetryNs = now + kRetryNs;
		}
		if (!t.source) {
			if (now >= t.nextRetryNs)
				attach(t);
			return;
		}
		const uint64_t last = t.lastAudioNs.load(std::memory_order_relaxed);
		if (last == 0 || now - last > kQuietNs) {
			t.workFrame.active = false;
			t.workWave.active = false;
			t.workStatus = TapStatus::Quiet;
			return;
		}
		if ((t.wantSpectrum || t.wantWave) && t.ring.readLatest(block.data(), block.size())) {
			if (t.wantSpectrum) {
				t.analyzer->analyze(block.data(), t.workFrame.db);
				t.workFrame.active = true;
				++t.workFrame.serial;
			}
			if (t.wantWave)
				buildWave(block.data(), block.size(), kWaveWindow, t.workWave);
			t.workStatus = TapStatus::Listening;
		}
	}

	void run()
	{
		std::unique_lock<std::mutex> lock(m);
		for (;;) {
			if (taps.empty() && retired.empty())
				cv.wait(lock, [&] { return stop || wake || !taps.empty() || !retired.empty(); }); // parked
			else
				cv.wait_for(lock, kPeriod, [&] { return stop || wake; });
			wake = false;
			const bool stopping = stop;
			std::vector<std::shared_ptr<Tap>> gone;
			gone.swap(retired);
			std::vector<std::shared_ptr<Tap>> live;
			if (!stopping) {
				live.reserve(taps.size());
				for (auto &kv : taps) {
					kv.second->wantSpectrum = kv.second->spectrumRefs > 0;
					kv.second->wantWave = kv.second->waveRefs > 0;
					live.push_back(kv.second);
				}
			}
			lock.unlock();

			if (const int delay = testDelayMs.load(); delay > 0)
				std::this_thread::sleep_for(std::chrono::milliseconds(delay));
			for (auto &t : gone)
				detach(*t);
			gone.clear(); // frees retired taps: their callbacks are gone
			const uint64_t now = os_gettime_ns();
			for (auto &t : live)
				service(*t, now);

			lock.lock();
			for (auto &t : live) {
				// A tap retired meanwhile is detached on the next round, never published.
				if (t->retired)
					continue;
				t->status = t->workStatus;
				t->frame = t->workFrame;
				t->wave = t->workWave;
				t->attempted = true;
			}
			if (stopping && retired.empty())
				return;
		}
	}
};

AudioTaps &AudioTaps::instance()
{
	static AudioTaps taps;
	return taps;
}

AudioTaps::Impl &AudioTaps::impl() const
{
	static Impl impl;
	return impl;
}

uint64_t AudioTaps::subscribe(const std::string &uuid, TapUse use)
{
	if (uuid.empty())
		return 0;
	Impl &I = impl();
	bool created = false;
	uint64_t handle = 0;
	{
		std::lock_guard<std::mutex> lock(I.m);
		auto &slot = I.taps[uuid];
		if (!slot) {
			slot = std::make_shared<Tap>();
			slot->uuid = uuid;
			created = true;
			I.wake = true; // attach promptly, not on the next analysis round
		}
		++slot->refs;
		(use == TapUse::Wave ? slot->waveRefs : slot->spectrumRefs)++;
		handle = I.nextHandle++;
		I.handles[handle] = {slot, use};
		if (!I.running) {
			// Started once; it parks while no tap exists and is joined at module unload.
			I.running = true;
			I.worker = std::thread([&I] { I.run(); });
		}
	}
	I.cv.notify_all();
	if (created)
		blog(LOG_INFO, "[tonearm] %s: listening to an audio source", use == TapUse::Wave ? "Oscillo" : "Frequency");
	return handle;
}

void AudioTaps::unsubscribe(uint64_t handle)
{
	if (!handle)
		return;
	Impl &I = impl();
	bool released = false;
	{
		std::lock_guard<std::mutex> lock(I.m);
		auto h = I.handles.find(handle);
		if (h == I.handles.end())
			return;
		std::shared_ptr<Tap> tap = std::move(h->second.tap);
		(h->second.use == TapUse::Wave ? tap->waveRefs : tap->spectrumRefs)--;
		I.handles.erase(h);
		if (--tap->refs <= 0) {
			tap->retired = true;
			auto it = I.taps.find(tap->uuid);
			if (it != I.taps.end() && it->second == tap)
				I.taps.erase(it);
			I.retired.push_back(std::move(tap));
			I.wake = true;
			released = true;
		}
	}
	if (released) {
		I.cv.notify_all();
		blog(LOG_INFO, "[tonearm] Audio source released");
	}
}

SpectrumFrame AudioTaps::frame(uint64_t handle) const
{
	Impl &I = impl();
	std::lock_guard<std::mutex> lock(I.m);
	auto h = I.handles.find(handle);
	return h != I.handles.end() ? h->second.tap->frame : SpectrumFrame{};
}

WaveFrame AudioTaps::wave(uint64_t handle) const
{
	Impl &I = impl();
	std::lock_guard<std::mutex> lock(I.m);
	auto h = I.handles.find(handle);
	return h != I.handles.end() ? h->second.tap->wave : WaveFrame{};
}

TapStatus AudioTaps::status(uint64_t handle) const
{
	Impl &I = impl();
	std::lock_guard<std::mutex> lock(I.m);
	auto h = I.handles.find(handle);
	if (h == I.handles.end())
		return TapStatus::None;
	return h->second.tap->attempted ? h->second.tap->status : TapStatus::Quiet;
}

TapStatus AudioTaps::probe(const std::string &uuid) const
{
	if (uuid.empty())
		return TapStatus::None;
	Impl &I = impl();
	{
		std::lock_guard<std::mutex> lock(I.m);
		auto it = I.taps.find(uuid);
		if (it != I.taps.end() && it->second->attempted)
			return it->second->status;
	}
	obs_source_t *src = obs_get_source_by_uuid(uuid.c_str());
	if (!src)
		return TapStatus::Missing;
	const bool audio = obs_source_get_output_flags(src) & OBS_SOURCE_AUDIO;
	obs_source_release(src);
	return audio ? TapStatus::Quiet : TapStatus::NoAudio;
}

int AudioTaps::attachedCount() const
{
	return impl().attached.load();
}

void AudioTaps::setWorkerDelayForTesting(int milliseconds)
{
	impl().testDelayMs.store(std::max(0, milliseconds));
}

void AudioTaps::shutdown()
{
	Impl &I = impl();
	std::lock_guard<std::mutex> life(I.life);
	std::thread worker;
	{
		std::lock_guard<std::mutex> lock(I.m);
		for (auto &kv : I.taps) {
			kv.second->retired = true;
			I.retired.push_back(kv.second);
		}
		I.taps.clear();
		I.handles.clear();
		if (!I.running) {
			I.retired.clear(); // only the worker ever attaches, so nothing is registered
			return;
		}
		I.stop = true;
		worker = std::move(I.worker);
	}
	I.cv.notify_all();
	// The worker detaches every callback and releases every source before it exits.
	if (worker.joinable())
		worker.join();
	std::lock_guard<std::mutex> lock(I.m);
	I.stop = false;
	I.wake = false;
	I.running = false;
}

} // namespace tonearm
