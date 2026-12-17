// SPDX-License-Identifier: GPL-2.0-or-later
// Audio input for the Frequency and Oscillo presets.
//
// A tap listens to one OBS source the user picked, through
// obs_source_add_audio_capture_callback. The callback only mixes the block down to
// mono into a lock-free ring buffer (no locks, no allocation, no waiting). A worker
// thread reads the latest 2048 samples at 50 Hz and, only for what its subscribers
// asked for, analyzes them into eight band levels (Frequency) and/or reduces them to a
// 192-column min/max trace (Oscillo). Taps are shared per source and exist only while
// a showing Frequency or Oscillo source needs them; the worker exists only while there
// is at least one tap.
//
// What it never does: create sources, change routing, volume, mute, monitoring or
// track assignments, record or store audio, or send it anywhere. Only the eight
// band levels and the 192-column display trace leave this module, and only in memory.
//
// Threads: subscribe, unsubscribe, frame and status never call into OBS and never
// wait for the worker, so they are safe on OBS's graphics thread. Attaching and
// detaching the audio callback, and looking up and releasing the source, all happen
// on the worker. The worker starts with the first tap, parks without waking while
// no tap exists, and is joined only by shutdown() on module unload.
#pragma once

#include "core/spectrum.hpp"
#include "core/waveform.hpp"

#include <cstdint>
#include <string>

namespace tonearm {

enum class TapStatus {
	None,      // no source selected
	Listening, // attached and receiving audio
	Quiet,     // attached, no audio arriving (source inactive or nothing playing)
	Missing,   // the selected source no longer exists (renamed sources keep working)
	NoAudio,   // the selected source has no audio
};

// What a subscriber reads from its tap. The worker computes only what some handle uses.
enum class TapUse { Spectrum, Wave };

class AudioTaps {
public:
	static AudioTaps &instance();

	// Starts (or shares) a tap on the source with this UUID. Returns a handle that
	// stays valid until unsubscribe(), even when the source is missing; a missing
	// source is retried every two seconds. The worker attaches the callback shortly
	// after. Never call from an audio callback.
	uint64_t subscribe(const std::string &uuid, TapUse use = TapUse::Spectrum);
	// Returns at once. When this was the last handle on the source, the worker
	// detaches the callback and releases the source.
	void unsubscribe(uint64_t handle);

	SpectrumFrame frame(uint64_t handle) const;
	WaveFrame wave(uint64_t handle) const;
	TapStatus status(uint64_t handle) const;
	// Status of a source by UUID without subscribing (for the properties dialog).
	TapStatus probe(const std::string &uuid) const;

	// Number of audio callbacks currently registered with OBS, including ones the
	// worker has yet to detach (diagnostics and tests).
	int attachedCount() const;

	// Tests only: makes each worker round take this much longer, outside every lock.
	void setWorkerDelayForTesting(int milliseconds);

	// Module unload: detaches everything and stops the worker.
	void shutdown();

private:
	AudioTaps() = default;
	struct Impl;
	Impl &impl() const;
};

} // namespace tonearm
