// SPDX-License-Identifier: GPL-2.0-or-later
// Frequency preset audio analysis, driven by generated signals only.
#include "check.hpp"

#include "core/spectrum.hpp"

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cmath>
#include <random>
#include <thread>
#include <vector>

using namespace tonearm;

namespace {

constexpr float kRate = 48000.0f;
constexpr double kPi = 3.14159265358979323846;

std::vector<float> sine(float hz, float amp, size_t n, float rate = kRate)
{
	std::vector<float> v(n);
	for (size_t i = 0; i < n; ++i)
		v[i] = amp * static_cast<float>(std::sin(2.0 * kPi * hz * static_cast<double>(i) / rate));
	return v;
}

int bandOf(const SpectrumAnalyzer &a, float hz)
{
	for (int b = 0; b < kSpectrumBands; ++b)
		if (hz >= a.edges()[b] && hz < a.edges()[b + 1])
			return b;
	return -1;
}

float tilt(const SpectrumAnalyzer &a, int b)
{
	return std::clamp(3.0f * std::log2(std::sqrt(a.edges()[b] * a.edges()[b + 1]) / 1000.0f), -3.0f, 12.0f);
}

} // namespace

TEST("spectrum: band edges are log spaced from 40 Hz to 16 kHz")
{
	SpectrumAnalyzer a(kRate);
	CHECK(std::fabs(a.edges()[0] - 40.0f) < 0.01f);
	CHECK(std::fabs(a.edges()[kSpectrumBands] - 16000.0f) < 1.0f);
	const float ratio = a.edges()[1] / a.edges()[0];
	for (int b = 1; b < kSpectrumBands; ++b)
		CHECK(std::fabs(a.edges()[b + 1] / a.edges()[b] - ratio) < 0.001f);
}

TEST("spectrum: a sine lands in its own band at the expected level")
{
	for (float rate : {44100.0f, 48000.0f}) {
		SpectrumAnalyzer a(rate);
		for (float hz : {60.0f, 250.0f, 1000.0f, 2500.0f, 5000.0f, 11000.0f}) {
			const auto x = sine(hz, 0.5f, SpectrumAnalyzer::kSize, rate);
			std::array<float, kSpectrumBands> db{};
			a.analyze(x.data(), db);
			const int b = bandOf(a, hz);
			CHECK(b >= 0);
			// 0.5 amplitude is -6 dBFS before the tilt.
			const float level = db[b] - tilt(a, b);
			CHECK_MSG(std::fabs(level + 6.02f) < 1.5f, std::to_string(hz) + " Hz read " + std::to_string(level));
			for (int o = 0; o < kSpectrumBands; ++o) {
				if (std::abs(o - b) >= 2)
					CHECK_MSG(db[o] - tilt(a, o) < level - 40.0f, std::to_string(hz) + " Hz leaks into band " + std::to_string(o));
			}
		}
	}
}

TEST("spectrum: silence and invalid samples read as the floor")
{
	SpectrumAnalyzer a(kRate);
	std::vector<float> x(SpectrumAnalyzer::kSize, 0.0f);
	std::array<float, kSpectrumBands> db{};
	a.analyze(x.data(), db);
	for (float v : db)
		CHECK(v < -100.0f);
	x[100] = NAN;
	x[200] = INFINITY;
	a.analyze(x.data(), db);
	for (float v : db)
		CHECK(std::isfinite(v) && v < -100.0f);
}

TEST("spectrum: level scales with amplitude (20 dB per decade)")
{
	SpectrumAnalyzer a(kRate);
	std::array<float, kSpectrumBands> loud{}, quiet{};
	auto x = sine(1000.0f, 0.5f, SpectrumAnalyzer::kSize);
	a.analyze(x.data(), loud);
	x = sine(1000.0f, 0.05f, SpectrumAnalyzer::kSize);
	a.analyze(x.data(), quiet);
	const int b = bandOf(a, 1000.0f);
	CHECK(std::fabs((loud[b] - quiet[b]) - 20.0f) < 0.2f);
}

TEST("spectrum: ring keeps the latest samples and mixes channels down")
{
	AudioRing ring(1024);
	std::vector<float> l(300), r(300);
	for (int i = 0; i < 300; ++i) {
		l[i] = static_cast<float>(i);
		r[i] = static_cast<float>(i) + 2.0f;
	}
	const float *planes[2] = {l.data(), r.data()};
	std::vector<float> out(256);
	CHECK(!ring.readLatest(out.data(), 256)); // nothing written yet
	for (int k = 0; k < 5; ++k)
		ring.writePlanar(planes, 2, 300, false);
	CHECK(ring.written() == 1500);
	CHECK(ring.readLatest(out.data(), 256));
	CHECK(out[255] == 300.0f); // (299 + 301) / 2
	CHECK(out[0] == 45.0f);    // sample 44 of the last block
	CHECK(!ring.readLatest(out.data(), 1024)); // more than half the capacity

	ring.writePlanar(planes, 2, 300, true); // muted -> silence
	CHECK(ring.readLatest(out.data(), 256));
	for (float v : out)
		CHECK(v == 0.0f);

	const float *missing[2] = {nullptr, r.data()};
	ring.writePlanar(missing, 2, 300, false); // a missing plane is skipped, not read
	CHECK(ring.readLatest(out.data(), 1));
	CHECK(out[0] == 301.0f);
}

TEST("spectrum: concurrent producer and consumer never return torn data")
{
	// The producer writes blocks whose samples all equal the block number; a read of
	// the latest 64 samples spans at most three consecutive blocks.
	AudioRing ring(4096);
	std::atomic<bool> stop{false};
	std::thread producer([&] {
		std::vector<float> block(48);
		for (int n = 1; !stop.load(); ++n) {
			std::fill(block.begin(), block.end(), static_cast<float>(n % 100000));
			ring.writeMono(block.data(), block.size());
			std::this_thread::yield();
		}
	});
	std::vector<float> out(64);
	int good = 0, bad = 0;
	while (ring.written() < 4096)
		std::this_thread::yield();
	for (int i = 0; i < 20000; ++i) {
		if (!ring.readLatest(out.data(), out.size()))
			continue;
		float lo = out[0], hi = out[0];
		for (float v : out) {
			lo = std::min(lo, v);
			hi = std::max(hi, v);
		}
		(hi - lo <= 2.0f || hi - lo > 90000.0f) ? ++good : ++bad;
	}
	stop = true;
	producer.join();
	CHECK(bad == 0);
	CHECK(good > 0);
}

TEST("spectrum: meter maps sensitivity and rests when inactive")
{
	CHECK(SpectrumMeter::normalize(-80.0f, 1.0f) == 0.0f);
	CHECK(SpectrumMeter::normalize(0.0f, 1.0f) == 1.0f);
	const float mid = SpectrumMeter::normalize(-33.0f, 1.0f);
	CHECK(mid > 0.4f && mid < 0.6f);
	CHECK(SpectrumMeter::normalize(-33.0f, 2.0f) > mid);
	CHECK(SpectrumMeter::normalize(-33.0f, 0.5f) < mid);

	SpectrumMeter m;
	m.configure({1.0f, 0.5f, true});
	CHECK(m.resting());
	SpectrumFrame f;
	f.active = true;
	f.db.fill(-20.0f);
	for (int i = 0; i < 60; ++i)
		m.update(f, 1.0f / 60.0f);
	CHECK(m.level(0) > 0.7f);
	CHECK(!m.resting());
	f.active = false; // no source, or the source stopped sending audio
	for (int i = 0; i < 60 * 6; ++i)
		m.update(f, 1.0f / 60.0f);
	CHECK(m.resting());
	for (int b = 0; b < kSpectrumBands; ++b)
		CHECK(m.level(b) == 0.0f && m.peak(b) == 0.0f);
}

TEST("spectrum: smoothing lengthens the release, peaks hold then fall")
{
	auto releaseAfter = [](float smoothing) {
		SpectrumMeter m;
		m.configure({1.0f, smoothing, true});
		SpectrumFrame f;
		f.active = true;
		f.db.fill(-12.0f);
		for (int i = 0; i < 60; ++i)
			m.update(f, 1.0f / 60.0f);
		f.db.fill(-90.0f);
		for (int i = 0; i < 12; ++i)
			m.update(f, 1.0f / 60.0f);
		return m.level(3);
	};
	CHECK(releaseAfter(0.0f) < releaseAfter(1.0f));

	SpectrumMeter m;
	m.configure({1.0f, 0.0f, true});
	SpectrumFrame f;
	f.active = true;
	f.db.fill(-12.0f);
	for (int i = 0; i < 30; ++i)
		m.update(f, 1.0f / 60.0f);
	const float top = m.peak(2);
	f.db.fill(-90.0f);
	for (int i = 0; i < 15; ++i) // 250 ms: inside the hold
		m.update(f, 1.0f / 60.0f);
	CHECK(m.peak(2) == top);
	CHECK(m.peakAlpha(2) > 0.9f);
	for (int i = 0; i < 120; ++i)
		m.update(f, 1.0f / 60.0f);
	CHECK(m.peak(2) < top * 0.5f);

	m.configure({1.0f, 0.0f, false}); // peaks off
	m.update(f, 1.0f / 60.0f);
	CHECK(m.peak(2) == 0.0f && m.peakAlpha(2) == 0.0f);
}

TEST("spectrum: noise spreads energy over all bands, music-like levels sit mid-scale")
{
	// Pink-ish noise at about -18 dBFS RMS should land the bars in a readable middle range.
	std::mt19937 rng(7);
	std::normal_distribution<float> n(0.0f, 1.0f);
	std::vector<float> x(SpectrumAnalyzer::kSize);
	float b0 = 0, b1 = 0, b2 = 0;
	for (float &v : x) {
		const float w = n(rng);
		b0 = 0.99765f * b0 + w * 0.0990460f;
		b1 = 0.96300f * b1 + w * 0.2965164f;
		b2 = 0.57000f * b2 + w * 1.0526913f;
		v = (b0 + b1 + b2 + w * 0.1848f) * 0.035f;
	}
	SpectrumAnalyzer a(kRate);
	std::array<float, kSpectrumBands> db{};
	a.analyze(x.data(), db);
	for (int b = 0; b < kSpectrumBands; ++b) {
		const float lv = SpectrumMeter::normalize(db[b], 1.0f);
		CHECK_MSG(lv > 0.15f && lv < 0.95f, "band " + std::to_string(b) + " at " + std::to_string(db[b]) + " dB");
	}
}
