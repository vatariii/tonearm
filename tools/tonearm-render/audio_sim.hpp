// SPDX-License-Identifier: GPL-2.0-or-later
// Shared by tonearm-render and tonearm-sequence (documentation tools only).
#pragma once
#include "core/spectrum.hpp"
#include "core/waveform.hpp"

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

namespace tonearm {

// Generated audio for Frequency and Oscillo, fed through the same path the plugin
// uses: planar stereo blocks into an AudioRing, analysis of the latest 2048 samples
// at 50 Hz. Nothing here is recorded; the samples exist only in memory.
struct AudioSim {
	static constexpr float kRate = 48000.0f;
	std::string kind = "none";
	std::vector<float> wav; // mono, from a file
	float wavRate = kRate;
	AudioRing ring{8192};
	SpectrumAnalyzer analyzer{kRate};
	uint64_t fed = 0;
	double nextAnalysis = 0;
	SpectrumFrame frame;
	WaveFrame wave; // Oscillo

	// A deterministic "track": kick and bass, a chord pad, hi-hats and a lead that
	// moves, so all eight bands breathe at musical rates.
	float synth(uint64_t i) const
	{
		const double t = static_cast<double>(i) / kRate;
		const double beat = std::fmod(t, 0.5); // 120 bpm
		const double bar = std::fmod(t, 2.0);
		auto sn = [](double ph) { return std::sin(6.283185307179586 * ph); };
		double v = 0;
		v += 0.55 * std::exp(-beat * 18.0) * sn(52.0 * t + 6.0 * std::exp(-beat * 30.0)); // kick
		const double roots[4] = {55.0, 65.41, 49.0, 73.42};
		const double root = roots[static_cast<int>(t / 2.0) % 4];
		v += 0.22 * (0.6 + 0.4 * std::exp(-std::fmod(t, 0.25) * 8.0)) * sn(root * t);  // bass
		for (double m : {2.0, 2.52, 3.0, 4.0})                                          // pad
			v += 0.05 * (0.7 + 0.3 * sn(0.25 * t)) * sn(root * m * 2.0 * t);
		const double leadF = 440.0 * std::pow(2.0, (static_cast<int>(t * 4) % 7) / 12.0 * 2.0);
		v += 0.07 * std::exp(-std::fmod(t, 0.25) * 6.0) * sn(leadF * t) * (bar < 1.5 ? 1.0 : 0.2); // lead
		// hi-hat: hashed noise, high-passed by differencing, on the off-beats
		auto noise = [](uint64_t n) {
			n = (n ^ (n >> 33)) * 0xff51afd7ed558ccdull;
			n = (n ^ (n >> 33)) * 0xc4ceb9fe1a85ec53ull;
			return static_cast<double>((n ^ (n >> 33)) & 0xffff) / 32768.0 - 1.0;
		};
		const double hat = std::exp(-std::fmod(t + 0.25, 0.5) * 40.0) + 0.35 * std::exp(-std::fmod(t, 0.125) * 70.0);
		v += 0.10 * hat * (noise(i) - noise(i - 1));
		return static_cast<float>(v * 0.6);
	}

	float sample(uint64_t i) const
	{
		if (kind == "synth")
			return synth(i);
		if (kind.rfind("sine:", 0) == 0)
			return 0.3f * static_cast<float>(std::sin(6.283185307179586 * std::atof(kind.c_str() + 5) * static_cast<double>(i) / kRate));
		if (!wav.empty()) {
			const size_t j = static_cast<size_t>(static_cast<double>(i) * wavRate / kRate);
			return j < wav.size() ? wav[j] : 0.0f;
		}
		return 0.0f; // silence
	}

	void advance(double t)
	{
		if (kind == "none") {
			frame.active = false;
			wave.active = false;
			return;
		}
		const uint64_t target = static_cast<uint64_t>(t * kRate);
		float l[1024], r[1024];
		while (fed + 1024 <= target) {
			for (int k = 0; k < 1024; ++k)
				l[k] = r[k] = sample(fed + k);
			const float *planes[2] = {l, r};
			ring.writePlanar(planes, 2, 1024, false);
			fed += 1024;
		}
		while (t >= nextAnalysis) {
			nextAnalysis += 1.0 / 50.0;
			float block[SpectrumAnalyzer::kSize];
			if (ring.readLatest(block, SpectrumAnalyzer::kSize)) {
				analyzer.analyze(block, frame.db);
				frame.active = true;
				++frame.serial;
				buildWave(block, SpectrumAnalyzer::kSize, 1024, wave);
			}
		}
	}
};

} // namespace tonearm
