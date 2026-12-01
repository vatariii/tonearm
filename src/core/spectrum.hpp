// SPDX-License-Identifier: GPL-2.0-or-later
// Audio analysis for the Frequency preset. Pure C++ with no OBS dependency, so the
// whole chain (ring buffer -> windowed FFT -> eight bands -> meter ballistics) is
// unit tested with generated signals.
//
// Privacy: nothing here stores, logs or forwards audio. The ring buffer holds the
// last ~170 ms of a mono downmix and is overwritten continuously; only eight band
// levels leave the analyzer.
#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace tonearm {

constexpr int kSpectrumBands = 8;

// Band levels in dBFS, as produced by the analyzer (after the spectral tilt).
// `active` is false when there is no source, the source is silent-by-absence
// (no audio arriving) or analysis is off; the meter then falls to rest.
struct SpectrumFrame {
	bool active = false;
	std::array<float, kSpectrumBands> db{};
	uint64_t serial = 0; // increases with each analyzed block
};

// Single-producer, single-consumer ring of mono samples. The producer (the OBS
// audio callback) never blocks, allocates or waits: it overwrites the oldest data.
// The consumer copies the most recent N samples and detects a lapping producer.
class AudioRing {
public:
	explicit AudioRing(size_t capacityPow2 = 8192);

	// Producer: mixes `channels` planar float channels down to mono and appends.
	// A null channel pointer or `muted` writes silence. Bounded by `frames`.
	void writePlanar(const float *const *planes, int channels, size_t frames, bool muted);
	// Producer: appends mono samples.
	void writeMono(const float *samples, size_t frames);

	// Consumer: copies the latest `n` samples (n <= capacity / 2) into `out`. Returns
	// false when fewer than `n` samples were ever written or the producer overwrote
	// the region while it was being read.
	bool readLatest(float *out, size_t n) const;

	uint64_t written() const { return write_.load(std::memory_order_acquire); }
	size_t capacity() const { return mask_ + 1; }

private:
	std::unique_ptr<std::atomic<float>[]> buf_;
	size_t mask_;
	std::atomic<uint64_t> write_{0};
	std::atomic<uint64_t> reserve_{0};
};

// 2048-point Hann-windowed FFT folded into eight log-spaced bands (40 Hz - 16 kHz).
class SpectrumAnalyzer {
public:
	static constexpr size_t kSize = 2048;

	explicit SpectrumAnalyzer(float sampleRate = 48000.0f);
	float sampleRate() const { return rate_; }

	// Analyzes kSize mono samples. Writes band levels in dBFS: a full-scale sine
	// reads about 0 dB in its band before the tilt; the tilt adds +3 dB per octave
	// above 1 kHz (and subtracts below) so typical music sits level across bands.
	void analyze(const float *samples, std::array<float, kSpectrumBands> &db);

	// Band edges in Hz (kSpectrumBands + 1 values).
	const std::array<float, kSpectrumBands + 1> &edges() const { return edges_; }

private:
	float rate_;
	std::array<float, kSpectrumBands + 1> edges_{};
	std::array<int, kSpectrumBands> binLo_{}, binHi_{};
	std::array<float, kSpectrumBands> tiltDb_{};
	std::vector<float> window_, re_, im_, cosT_, sinT_;
	std::vector<uint32_t> rev_;
};

// Display ballistics for the eight bars: sensitivity mapping, attack and release,
// and optional falling peak caps. Advanced with the render clock, so the bars move
// smoothly at any frame rate even though analysis runs at 30-60 Hz.
class SpectrumMeter {
public:
	struct Settings {
		float sensitivity = 1.0f; // 0.25 .. 4: input gain applied before the dB mapping
		float smoothing = 0.5f;   // 0 .. 1: release time from ~90 ms to ~650 ms
		bool peaks = true;
	};

	void configure(const Settings &s) { settings_ = s; }
	void update(const SpectrumFrame &frame, float dt);
	void reset();

	float level(int band) const { return level_[band]; }
	float peak(int band) const { return peak_[band]; }
	float peakAlpha(int band) const;
	// True when every bar and peak has settled at zero.
	bool resting() const;

	// The 0..1 bar target for a band level in dBFS at a given sensitivity.
	static float normalize(float db, float sensitivity);

private:
	Settings settings_;
	std::array<float, kSpectrumBands> level_{}, peak_{}, hold_{}, velocity_{};
};

} // namespace tonearm
