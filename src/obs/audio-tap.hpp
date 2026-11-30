// SPDX-License-Identifier: GPL-2.0-or-later
// Audio input for the Frequency preset.
//
// A tap listens to one OBS source the user picked, through
// obs_source_add_audio_capture_callback. The callback only mixes the block down to
// mono into a lock-free ring buffer (no locks, no allocation, no waiting). A worker
// thread analyzes the latest 2048 samples at 50 Hz into eight band levels. Taps are
// shared per source and exist only while a showing Frequency source needs them;
// the worker exists only while there is at least one tap.
//
// What it never does: create sources, change routing, volume, mute, monitoring or
// track assignments, record or store audio, or send it anywhere. Only the eight
// band levels leave this module.
#pragma once

#include "core/spectrum.hpp"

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

class AudioTaps {
public:
	static AudioTaps &instance();

	// Starts (or shares) a tap on the source with this UUID. Returns a handle that
	// stays valid until unsubscribe(), even when the source is missing; a missing
	// source is retried every two seconds. Never call from an audio callback.
	uint64_t subscribe(const std::string &uuid);
	void unsubscribe(uint64_t handle);

	SpectrumFrame frame(uint64_t handle) const;
	TapStatus status(uint64_t handle) const;
	// Status of a source by UUID without subscribing (for the properties dialog).
	TapStatus probe(const std::string &uuid) const;

	// Number of attached audio callbacks (diagnostics and tests).
	int attachedCount() const;

	// Module unload: detaches everything and stops the worker.
	void shutdown();

private:
	AudioTaps() = default;
	struct Impl;
	Impl &impl() const;
};

} // namespace tonearm
