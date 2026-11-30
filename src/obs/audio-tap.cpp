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
	obs_source_t *source = nullptr; // strong reference while attached
	AudioRing ring{8192};
	std::unique_ptr<SpectrumAnalyzer> analyzer;
	std::atomic<uint64_t> lastAudioNs{0};
	int channels = 2; // fixed before the callback is added
	int refs = 0;
	TapStatus status = TapStatus::Missing;
	SpectrumFrame frame;
	uint64_t nextRetryNs = 0;
};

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
	std::mutex life; // serializes subscribe/unsubscribe/shutdown (worker start and join)
	mutable std::mutex m;
	std::map<std::string, std::unique_ptr<Tap>> taps; // by source UUID
	std::map<uint64_t, std::string> handles;
	uint64_t nextHandle = 1;
	std::thread worker;
	std::condition_variable cv;
	bool stop = false;
	std::vector<float> block = std::vector<float>(SpectrumAnalyzer::kSize);
	// Detached sources are released after `m` is unlocked: a final release can run
	// the source's destructor, which must never happen under our lock.
	std::vector<obs_source_t *> releases;

	void flushReleases(std::vector<obs_source_t *> &list)
	{
		for (obs_source_t *src : list)
			obs_source_release(src);
		list.clear();
	}

	// Both run with `m` held.
	void attach(Tap &t)
	{
		obs_source_t *src = obs_get_source_by_uuid(t.uuid.c_str());
		if (!src) {
			t.status = TapStatus::Missing;
			t.nextRetryNs = os_gettime_ns() + kRetryNs;
			return;
		}
		if (!(obs_source_get_output_flags(src) & OBS_SOURCE_AUDIO)) {
			releases.push_back(src);
			t.status = TapStatus::NoAudio;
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
		t.status = TapStatus::Quiet;
		t.frame = {};
		obs_source_add_audio_capture_callback(src, onAudio, &t);
	}

	void detach(Tap &t)
	{
		if (!t.source)
			return;
		// Returns only once no callback for this tap is running (OBS holds the
		// callback mutex while calling), so the tap can be freed right after.
		obs_source_remove_audio_capture_callback(t.source, onAudio, &t);
		releases.push_back(t.source);
		t.source = nullptr;
		t.frame = {};
	}

	void run()
	{
		std::unique_lock<std::mutex> lock(m);
		while (!stop) {
			cv.wait_for(lock, kPeriod, [&] { return stop; });
			if (stop)
				break;
			const uint64_t now = os_gettime_ns();
			for (auto &[uuid, tp] : taps) {
				Tap &t = *tp;
				if (t.source && obs_source_removed(t.source)) {
					detach(t);
					t.status = TapStatus::Missing;
					t.nextRetryNs = now + kRetryNs;
				}
				if (!t.source) {
					if (now >= t.nextRetryNs)
						attach(t);
					continue;
				}
				const uint64_t last = t.lastAudioNs.load(std::memory_order_relaxed);
				if (last == 0 || now - last > kQuietNs) {
					t.frame.active = false;
					t.status = TapStatus::Quiet;
					continue;
				}
				if (t.ring.readLatest(block.data(), block.size())) {
					t.analyzer->analyze(block.data(), t.frame.db);
					t.frame.active = true;
					++t.frame.serial;
					t.status = TapStatus::Listening;
				}
			}
			if (!releases.empty()) {
				std::vector<obs_source_t *> list;
				list.swap(releases);
				lock.unlock();
				flushReleases(list);
				lock.lock();
			}
		}
	}

	void stopWorker()
	{
		{
			std::lock_guard<std::mutex> lock(m);
			stop = true;
		}
		cv.notify_all();
		if (worker.joinable())
			worker.join();
		stop = false;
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

uint64_t AudioTaps::subscribe(const std::string &uuid)
{
	if (uuid.empty())
		return 0;
	Impl &I = impl();
	std::lock_guard<std::mutex> life(I.life);
	uint64_t handle = 0;
	std::vector<obs_source_t *> list;
	{
		std::lock_guard<std::mutex> lock(I.m);
		auto &slot = I.taps[uuid];
		if (!slot) {
			slot = std::make_unique<Tap>();
			slot->uuid = uuid;
			I.attach(*slot);
			blog(LOG_INFO, "[tonearm] Frequency: listening to an audio source (%s)",
			     slot->status == TapStatus::Missing ? "not found yet" : "attached");
		}
		++slot->refs;
		handle = I.nextHandle++;
		I.handles[handle] = uuid;
		list.swap(I.releases);
	}
	I.flushReleases(list);
	if (!I.worker.joinable())
		I.worker = std::thread([&I] { I.run(); });
	return handle;
}

void AudioTaps::unsubscribe(uint64_t handle)
{
	if (!handle)
		return;
	Impl &I = impl();
	std::lock_guard<std::mutex> life(I.life);
	bool empty = false;
	std::vector<obs_source_t *> list;
	{
		std::lock_guard<std::mutex> lock(I.m);
		auto h = I.handles.find(handle);
		if (h == I.handles.end())
			return;
		auto it = I.taps.find(h->second);
		I.handles.erase(h);
		if (it != I.taps.end() && --it->second->refs <= 0) {
			I.detach(*it->second);
			I.taps.erase(it);
			blog(LOG_INFO, "[tonearm] Frequency: audio source released");
		}
		empty = I.taps.empty();
		list.swap(I.releases);
	}
	I.flushReleases(list);
	if (empty)
		I.stopWorker();
}

SpectrumFrame AudioTaps::frame(uint64_t handle) const
{
	Impl &I = impl();
	std::lock_guard<std::mutex> lock(I.m);
	auto h = I.handles.find(handle);
	if (h == I.handles.end())
		return {};
	auto it = I.taps.find(h->second);
	return it != I.taps.end() ? it->second->frame : SpectrumFrame{};
}

TapStatus AudioTaps::status(uint64_t handle) const
{
	Impl &I = impl();
	std::lock_guard<std::mutex> lock(I.m);
	auto h = I.handles.find(handle);
	if (h == I.handles.end())
		return TapStatus::None;
	auto it = I.taps.find(h->second);
	return it != I.taps.end() ? it->second->status : TapStatus::None;
}

TapStatus AudioTaps::probe(const std::string &uuid) const
{
	if (uuid.empty())
		return TapStatus::None;
	Impl &I = impl();
	{
		std::lock_guard<std::mutex> lock(I.m);
		auto it = I.taps.find(uuid);
		if (it != I.taps.end())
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
	Impl &I = impl();
	std::lock_guard<std::mutex> lock(I.m);
	int n = 0;
	for (const auto &[uuid, t] : I.taps)
		n += t->source != nullptr;
	return n;
}

void AudioTaps::shutdown()
{
	Impl &I = impl();
	std::lock_guard<std::mutex> life(I.life);
	std::vector<obs_source_t *> list;
	{
		std::lock_guard<std::mutex> lock(I.m);
		for (auto &[uuid, t] : I.taps)
			I.detach(*t);
		I.taps.clear();
		I.handles.clear();
		list.swap(I.releases);
	}
	I.flushReleases(list);
	I.stopWorker();
}

} // namespace tonearm
