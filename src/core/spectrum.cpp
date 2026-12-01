// SPDX-License-Identifier: GPL-2.0-or-later
#include "spectrum.hpp"

#include <algorithm>
#include <cmath>

namespace tonearm {

namespace {
constexpr double kPi = 3.14159265358979323846;
}

// --- AudioRing --------------------------------------------------------------

AudioRing::AudioRing(size_t capacityPow2)
{
	size_t cap = 1;
	while (cap < std::max<size_t>(capacityPow2, 64))
		cap <<= 1;
	mask_ = cap - 1;
	buf_ = std::make_unique<std::atomic<float>[]>(cap);
	for (size_t i = 0; i < cap; ++i)
		buf_[i].store(0.0f, std::memory_order_relaxed);
}

void AudioRing::writePlanar(const float *const *planes, int channels, size_t frames, bool muted)
{
	const uint64_t w = write_.load(std::memory_order_relaxed);
	const bool silent = muted || !planes || channels <= 0;
	int used = 0;
	if (!silent)
		for (int ch = 0; ch < channels; ++ch)
			used += planes[ch] != nullptr;
	const float scale = used > 0 ? 1.0f / static_cast<float>(used) : 0.0f;
	// Announce the overwrite before touching the samples (seqlock style), so a reader
	// that saw any of the new values also sees the announcement.
	reserve_.store(w + frames, std::memory_order_relaxed);
	std::atomic_thread_fence(std::memory_order_release);
	for (size_t i = 0; i < frames; ++i) {
		float v = 0.0f;
		if (!silent && used > 0) {
			for (int ch = 0; ch < channels; ++ch)
				if (planes[ch])
					v += planes[ch][i];
			v *= scale;
			if (!std::isfinite(v))
				v = 0.0f;
		}
		buf_[(w + i) & mask_].store(v, std::memory_order_relaxed);
	}
	write_.store(w + frames, std::memory_order_release);
}

void AudioRing::writeMono(const float *samples, size_t frames)
{
	const float *planes[1] = {samples};
	writePlanar(planes, 1, frames, false);
}

bool AudioRing::readLatest(float *out, size_t n) const
{
	if (n == 0 || n > capacity() / 2)
		return false;
	const uint64_t w = write_.load(std::memory_order_acquire);
	if (w < n)
		return false;
	const uint64_t start = w - n;
	for (size_t i = 0; i < n; ++i)
		out[i] = buf_[(start + i) & mask_].load(std::memory_order_relaxed);
	// The producer would have to write more than capacity - n samples during this
	// copy to reach the copied region (a stalled reader). Treat that as a torn read.
	std::atomic_thread_fence(std::memory_order_acquire);
	const uint64_t reserved = reserve_.load(std::memory_order_relaxed);
	return reserved - start <= capacity();
}

// --- SpectrumAnalyzer -------------------------------------------------------

SpectrumAnalyzer::SpectrumAnalyzer(float sampleRate) : rate_(sampleRate > 1000.0f ? sampleRate : 48000.0f)
{
	const size_t N = kSize;
	window_.resize(N);
	for (size_t i = 0; i < N; ++i)
		window_[i] = static_cast<float>(0.5 - 0.5 * std::cos(2.0 * kPi * static_cast<double>(i) / static_cast<double>(N)));
	re_.assign(N, 0.0f);
	im_.assign(N, 0.0f);
	cosT_.resize(N / 2);
	sinT_.resize(N / 2);
	for (size_t i = 0; i < N / 2; ++i) {
		cosT_[i] = static_cast<float>(std::cos(2.0 * kPi * static_cast<double>(i) / static_cast<double>(N)));
		sinT_[i] = static_cast<float>(-std::sin(2.0 * kPi * static_cast<double>(i) / static_cast<double>(N)));
	}
	rev_.resize(N);
	int bits = 0;
	while ((size_t{1} << bits) < N)
		++bits;
	for (size_t i = 0; i < N; ++i) {
		uint32_t r = 0;
		for (int b = 0; b < bits; ++b)
			if (i & (size_t{1} << b))
				r |= 1u << (bits - 1 - b);
		rev_[i] = r;
	}

	const float lo = 40.0f, hi = std::min(16000.0f, rate_ * 0.45f);
	for (int i = 0; i <= kSpectrumBands; ++i)
		edges_[i] = lo * std::pow(hi / lo, static_cast<float>(i) / kSpectrumBands);
	const float df = rate_ / static_cast<float>(N);
	int prevHi = 1;
	for (int b = 0; b < kSpectrumBands; ++b) {
		int a = std::max(prevHi, static_cast<int>(std::ceil(edges_[b] / df)));
		int z = std::max(a + 1, static_cast<int>(std::ceil(edges_[b + 1] / df)));
		z = std::min<int>(z, static_cast<int>(N / 2));
		a = std::min(a, z - 1);
		binLo_[b] = a;
		binHi_[b] = z; // exclusive
		prevHi = z;
		const float fc = std::sqrt(edges_[b] * edges_[b + 1]);
		// Lifts the treble, where music carries less energy per octave; the bass is left
		// close to level because music is already strong there.
		tiltDb_[b] = std::clamp(3.0f * std::log2(fc / 1000.0f), -3.0f, 12.0f);
	}
}

void SpectrumAnalyzer::analyze(const float *samples, std::array<float, kSpectrumBands> &db)
{
	const size_t N = kSize;
	for (size_t i = 0; i < N; ++i) {
		const float v = samples[i];
		re_[rev_[i]] = (std::isfinite(v) ? v : 0.0f) * window_[i];
		im_[rev_[i]] = 0.0f;
	}
	for (size_t len = 2; len <= N; len <<= 1) {
		const size_t half = len >> 1, step = N / len;
		for (size_t i = 0; i < N; i += len) {
			for (size_t j = 0; j < half; ++j) {
				const float wr = cosT_[j * step], wi = sinT_[j * step];
				const size_t a = i + j, b = a + half;
				const float tr = re_[b] * wr - im_[b] * wi;
				const float ti = re_[b] * wi + im_[b] * wr;
				re_[b] = re_[a] - tr;
				im_[b] = im_[a] - ti;
				re_[a] += tr;
				im_[a] += ti;
			}
		}
	}
	// Parseval with a Hann window: a sine of amplitude A puts about 3 A^2 N^2 / 32 of
	// power into the positive bins, so this scale reads a full-scale sine as 0 dB.
	const double norm = 32.0 / (3.0 * static_cast<double>(N) * static_cast<double>(N));
	for (int b = 0; b < kSpectrumBands; ++b) {
		double p = 0;
		for (int k = binLo_[b]; k < binHi_[b]; ++k)
			p += static_cast<double>(re_[k]) * re_[k] + static_cast<double>(im_[k]) * im_[k];
		const double v = 10.0 * std::log10(std::max(p * norm, 1e-14));
		db[b] = std::max(-120.0f, static_cast<float>(v) + tiltDb_[b]);
	}
}

// --- SpectrumMeter ----------------------------------------------------------

float SpectrumMeter::normalize(float db, float sensitivity)
{
	constexpr float floorDb = -56.0f, ceilDb = -10.0f;
	const float gain = 20.0f * std::log10(std::clamp(sensitivity, 0.25f, 4.0f));
	return std::clamp((db + gain - floorDb) / (ceilDb - floorDb), 0.0f, 1.0f);
}

void SpectrumMeter::update(const SpectrumFrame &frame, float dt)
{
	dt = std::clamp(dt, 0.0f, 0.25f);
	const float sm = std::clamp(settings_.smoothing, 0.0f, 1.0f);
	const float attack = 0.03f + 0.035f * sm;
	const float release = 0.09f + 0.56f * sm;
	for (int b = 0; b < kSpectrumBands; ++b) {
		const float target = frame.active ? normalize(frame.db[b], settings_.sensitivity) : 0.0f;
		const float tau = target > level_[b] ? attack : release;
		level_[b] += (target - level_[b]) * (1.0f - std::exp(-dt / tau));
		if (level_[b] < 0.0015f && target <= 0.0f)
			level_[b] = 0.0f;

		if (!settings_.peaks) {
			peak_[b] = hold_[b] = velocity_[b] = 0.0f;
			continue;
		}
		if (level_[b] >= peak_[b]) {
			peak_[b] = level_[b];
			hold_[b] = 0.55f;
			velocity_[b] = 0.0f;
		} else if (hold_[b] > 0.0f) {
			hold_[b] -= dt;
		} else {
			velocity_[b] += 2.4f * dt; // falls with gentle gravity
			peak_[b] = std::max(level_[b], peak_[b] - velocity_[b] * dt);
			if (peak_[b] < 0.0015f)
				peak_[b] = 0.0f;
		}
	}
}

void SpectrumMeter::reset()
{
	level_.fill(0);
	peak_.fill(0);
	hold_.fill(0);
	velocity_.fill(0);
}

float SpectrumMeter::peakAlpha(int band) const
{
	if (!settings_.peaks)
		return 0.0f;
	const float p = peak_[band];
	// Caps sitting on top of the bar disappear into it; they read once they float.
	const float lift = std::clamp((p - level_[band]) / 0.04f, 0.0f, 1.0f);
	return std::clamp(p / 0.03f, 0.0f, 1.0f) * lift;
}

bool SpectrumMeter::resting() const
{
	for (int b = 0; b < kSpectrumBands; ++b)
		if (level_[b] > 0.0f || peak_[b] > 0.0f)
			return false;
	return true;
}

} // namespace tonearm
