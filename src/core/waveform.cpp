// SPDX-License-Identifier: GPL-2.0-or-later
#include "waveform.hpp"

#include <algorithm>
#include <cmath>

namespace tonearm {

namespace {

inline float clean(float v)
{
	return std::isfinite(v) ? std::clamp(v, -1.0f, 1.0f) : 0.0f;
}

} // namespace

void buildWave(const float *samples, size_t n, size_t window, WaveFrame &out)
{
	out.active = false;
	out.lo.fill(0.0f);
	out.hi.fill(0.0f);
	if (!samples || n < 2 || window < kWaveColumns)
		return;
	window = std::min(window, n);

	// Hysteresis scales with the signal so quiet passages still trigger and noise near
	// zero does not.
	float peak = 0.0f;
	for (size_t i = 0; i < n; ++i)
		peak = std::max(peak, std::fabs(clean(samples[i])));
	const size_t latest = n - window; // last start that still fits a full window
	size_t start = latest;
	if (peak > 1e-4f) {
		const float hys = std::max(0.004f, peak * 0.12f);
		bool armed = false;
		size_t found = latest + 1;
		for (size_t i = 1; i <= latest; ++i) {
			const float v = clean(samples[i]);
			if (v < -hys)
				armed = true;
			else if (armed && v >= 0.0f && clean(samples[i - 1]) < 0.0f) {
				found = i;
				armed = false;
			}
		}
		if (found <= latest)
			start = found;
	}

	for (int c = 0; c < kWaveColumns; ++c) {
		const size_t a = start + window * static_cast<size_t>(c) / kWaveColumns;
		const size_t b = std::max(a + 1, start + window * static_cast<size_t>(c + 1) / kWaveColumns);
		float lo = 1.0f, hi = -1.0f;
		for (size_t i = a; i < b && i < n; ++i) {
			const float v = clean(samples[i]);
			lo = std::min(lo, v);
			hi = std::max(hi, v);
		}
		if (lo > hi)
			lo = hi = 0.0f;
		out.lo[c] = lo;
		out.hi[c] = hi;
	}
	out.active = true;
	++out.serial;
}

} // namespace tonearm
