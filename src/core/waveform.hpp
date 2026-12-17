// SPDX-License-Identifier: GPL-2.0-or-later
// Oscillo: a triggered, per-column min/max trace of the selected source's waveform.
// Pure and allocation-free; the audio tap worker builds frames from the same block it
// already reads for Frequency, never on the audio thread.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace tonearm {

constexpr int kWaveColumns = 192;

struct WaveFrame {
	bool active = false;
	// Per column, the lowest and highest sample in that column's slice (-1..1). Using the
	// extremes instead of one sample per column keeps dense audio from aliasing into a
	// misleading thin line.
	std::array<float, kWaveColumns> lo{}, hi{};
	uint64_t serial = 0; // increases with each block
};

// Builds `out` from the latest `n` mono samples. Shows `window` samples (window <= n)
// starting at the most recent rising zero crossing (with hysteresis) that still leaves a
// full window, so a steady tone holds its phase from frame to frame. Without a crossing
// (silence, noise, DC) the window ends at the newest sample. Non-finite samples read as 0.
void buildWave(const float *samples, size_t n, size_t window, WaveFrame &out);

} // namespace tonearm
