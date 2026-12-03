// SPDX-License-Identifier: GPL-2.0-or-later
// Lifecycle check of the Frequency audio tap against a real (headless) libobs:
// a test source plays a generated 1 kHz tone through obs_source_output_audio, and
// the tap must attach, share, analyze, go quiet, notice removal and detach.
// subscribe/unsubscribe return at once (they run on OBS's graphics thread); the
// worker attaches and detaches shortly after, so counts are awaited.
// Nothing is recorded or written anywhere.
#include "obs/audio-tap.hpp"

#include <obs.h>
#include <util/platform.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <thread>
#include <vector>

using namespace tonearm;
using namespace std::chrono_literals;

namespace {

int failures = 0;
#define EXPECT(c)                                                            \
	do {                                                                 \
		if (!(c)) {                                                  \
			std::fprintf(stderr, "  FAILED line %d: %s\n", __LINE__, #c); \
			++failures;                                          \
		}                                                            \
	} while (0)

struct Tone {
	obs_source_t *source = nullptr;
	std::atomic<bool> playing{true};
	std::atomic<bool> quit{false};
	std::thread thread;
};

void *toneCreate(obs_data_t *, obs_source_t *source)
{
	auto *t = new Tone;
	t->source = source;
	t->thread = std::thread([t] {
		std::vector<float> l(480), r(480);
		uint64_t n = 0;
		uint64_t ts = os_gettime_ns();
		while (!t->quit) {
			if (t->playing) {
				for (int i = 0; i < 480; ++i, ++n)
					l[i] = r[i] = 0.4f * static_cast<float>(std::sin(2.0 * 3.14159265358979 * 1000.0 * static_cast<double>(n) / 48000.0));
				obs_source_audio a = {};
				a.data[0] = reinterpret_cast<const uint8_t *>(l.data());
				a.data[1] = reinterpret_cast<const uint8_t *>(r.data());
				a.frames = 480;
				a.speakers = SPEAKERS_STEREO;
				a.format = AUDIO_FORMAT_FLOAT_PLANAR;
				a.samples_per_sec = 48000;
				a.timestamp = ts;
				obs_source_output_audio(t->source, &a);
			}
			ts += 10'000'000ull;
			std::this_thread::sleep_for(10ms);
		}
	});
	return t;
}

void toneDestroy(void *data)
{
	auto *t = static_cast<Tone *>(data);
	t->quit = true;
	t->thread.join();
	delete t;
}

const char *toneName(void *)
{
	return "Test tone";
}

long long usSince(std::chrono::steady_clock::time_point t)
{
	return std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - t).count();
}

template <typename F> bool waitFor(F cond, std::chrono::milliseconds limit)
{
	const auto end = std::chrono::steady_clock::now() + limit;
	while (std::chrono::steady_clock::now() < end) {
		if (cond())
			return true;
		std::this_thread::sleep_for(10ms);
	}
	return cond();
}

} // namespace

int main()
{
	if (!obs_startup("en-US", nullptr, nullptr)) {
		std::fprintf(stderr, "obs_startup failed\n");
		return 2;
	}
	obs_audio_info ai = {};
	ai.samples_per_sec = 48000;
	ai.speakers = SPEAKERS_STEREO;
	if (!obs_reset_audio(&ai)) {
		std::fprintf(stderr, "obs_reset_audio failed\n");
		obs_shutdown();
		return 2;
	}

	obs_source_info info = {};
	info.id = "tonearm_test_tone";
	info.type = OBS_SOURCE_TYPE_INPUT;
	info.output_flags = OBS_SOURCE_AUDIO;
	info.get_name = toneName;
	info.create = toneCreate;
	info.destroy = toneDestroy;
	obs_register_source(&info);

	obs_source_t *src = obs_source_create("tonearm_test_tone", "Tone", nullptr, nullptr);
	Tone *tone = static_cast<Tone *>(obs_obj_get_data(src));
	const std::string uuid = obs_source_get_uuid(src);
	AudioTaps &taps = AudioTaps::instance();

	std::printf("subscribe and analyze\n");
	EXPECT(taps.attachedCount() == 0);
	const uint64_t a = taps.subscribe(uuid);
	const uint64_t b = taps.subscribe(uuid);
	EXPECT(a && b && a != b);
	EXPECT(waitFor([&] { return taps.attachedCount() == 1; }, 2000ms)); // shared per source
	EXPECT(waitFor([&] { return taps.status(a) == TapStatus::Listening; }, 2000ms));
	SpectrumFrame f = taps.frame(b);
	EXPECT(f.active);
	int loudest = 0;
	for (int i = 1; i < kSpectrumBands; ++i)
		if (f.db[i] > f.db[loudest])
			loudest = i;
	std::printf("  bands:");
	for (float v : f.db)
		std::printf(" %.0f", v);
	std::printf("  (loudest %d)\n", loudest);
	EXPECT(loudest == 4); // 800 Hz - 1.7 kHz

	std::printf("muted source reads as silence\n");
	obs_source_set_muted(src, true);
	std::this_thread::sleep_for(300ms);
	f = taps.frame(a);
	EXPECT(!f.active || f.db[4] < -90.0f);
	obs_source_set_muted(src, false);
	EXPECT(waitFor([&] { return taps.frame(a).db[4] > -30.0f; }, 2000ms));
	EXPECT(obs_source_muted(src) == false); // the tap never changes mute

	std::printf("no audio -> quiet\n");
	tone->playing = false;
	EXPECT(waitFor([&] { return taps.status(a) == TapStatus::Quiet && !taps.frame(a).active; }, 2000ms));
	tone->playing = true;
	EXPECT(waitFor([&] { return taps.status(a) == TapStatus::Listening; }, 2000ms));

	std::printf("one unsubscribe keeps the shared tap\n");
	taps.unsubscribe(b);
	std::this_thread::sleep_for(100ms);
	EXPECT(taps.attachedCount() == 1);
	EXPECT(taps.status(b) == TapStatus::None);

	std::printf("removed source -> missing and detached\n");
	obs_source_remove(src);
	obs_source_release(src);
	EXPECT(waitFor([&] { return taps.status(a) == TapStatus::Missing; }, 2000ms));
	EXPECT(waitFor([&] { return taps.attachedCount() == 0; }, 2000ms));
	EXPECT(!taps.frame(a).active);
	taps.unsubscribe(a);
	EXPECT(waitFor([&] { return taps.attachedCount() == 0; }, 2000ms));

	std::printf("unknown source -> missing, no attach\n");
	const uint64_t c = taps.subscribe("00000000-0000-0000-0000-000000000000");
	EXPECT(c != 0);
	EXPECT(waitFor([&] { return taps.status(c) == TapStatus::Missing; }, 2000ms));
	EXPECT(taps.attachedCount() == 0);
	taps.unsubscribe(c);
	EXPECT(taps.subscribe("") == 0);

	std::printf("churn: subscribe/unsubscribe repeatedly\n");
	obs_source_t *src2 = obs_source_create("tonearm_test_tone", "Tone 2", nullptr, nullptr);
	const std::string uuid2 = obs_source_get_uuid(src2);
	for (int i = 0; i < 200; ++i) {
		const uint64_t h = taps.subscribe(uuid2);
		if (i % 7 == 0)
			std::this_thread::sleep_for(5ms);
		taps.unsubscribe(h);
	}
	EXPECT(waitFor([&] { return taps.attachedCount() == 0; }, 2000ms));

	std::printf("graphics-thread calls never wait for a slow worker (TA-001)\n");
	taps.setWorkerDelayForTesting(150);
	long long worstUs = 0;
	for (int i = 0; i < 50; ++i) { // 50 show/hide cycles
		auto t = std::chrono::steady_clock::now();
		const uint64_t h = taps.subscribe(uuid2);
		worstUs = std::max(worstUs, usSince(t));
		std::this_thread::sleep_for(std::chrono::milliseconds(i % 3 == 0 ? 0 : 7));
		t = std::chrono::steady_clock::now();
		(void)taps.frame(h);
		(void)taps.status(h);
		taps.unsubscribe(h);
		worstUs = std::max(worstUs, usSince(t));
	}
	std::printf("  worst subscribe/unsubscribe/frame %lld us with a 150 ms worker round\n", worstUs);
	EXPECT(worstUs < 20000); // far below one worker round; target < 1 ms
	EXPECT(waitFor([&] { return taps.attachedCount() == 0; }, 3000ms));

	std::printf("rapid source switching settles on the last source\n");
	obs_source_t *src3 = obs_source_create("tonearm_test_tone", "Tone 3", nullptr, nullptr);
	const std::string uuid3 = obs_source_get_uuid(src3);
	uint64_t cur = 0;
	for (int i = 0; i < 30; ++i) {
		if (cur)
			taps.unsubscribe(cur);
		cur = taps.subscribe(i % 2 ? uuid2 : uuid3);
	}
	EXPECT(waitFor([&] { return taps.attachedCount() == 1; }, 3000ms));
	EXPECT(waitFor([&] { return taps.status(cur) == TapStatus::Listening; }, 3000ms));
	taps.unsubscribe(cur);
	EXPECT(waitFor([&] { return taps.attachedCount() == 0; }, 3000ms));

	std::printf("shutdown with work pending detaches everything\n");
	const uint64_t p1 = taps.subscribe(uuid2);
	const uint64_t p2 = taps.subscribe(uuid3);
	EXPECT(p1 && p2);
	taps.unsubscribe(p1);
	const auto t0 = std::chrono::steady_clock::now();
	taps.shutdown(); // p2 still subscribed, p1 pending detach
	std::printf("  shutdown took %lld ms\n", usSince(t0) / 1000);
	EXPECT(taps.attachedCount() == 0);
	taps.setWorkerDelayForTesting(0);
	// The module can be used again after a shutdown (OBS reloads are not expected,
	// but the singleton must not be left wedged).
	const uint64_t again = taps.subscribe(uuid2);
	EXPECT(waitFor([&] { return taps.status(again) == TapStatus::Listening; }, 3000ms));
	taps.unsubscribe(again);

	taps.shutdown();
	EXPECT(taps.attachedCount() == 0);
	obs_source_release(src3);
	obs_source_release(src2);
	obs_shutdown();
	std::printf("%s (%d failures)\n", failures ? "FAILED" : "OK", failures);
	return failures ? 1 : 0;
}
