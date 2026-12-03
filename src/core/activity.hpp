// SPDX-License-Identifier: GPL-2.0-or-later
// When an OBS overlay should do its per-frame work, and how long it keeps its
// Frequency audio tap once it no longer needs it.
#pragma once

#include "media.hpp"

namespace tonearm {

// OBS draws nothing for a source that isn't shown in any scene, nested scene or
// projector, so the card's own fade-out can never be seen once it is hidden.
// Waiting for that fade (the earlier rule `showing || scene.visible()`) kept a
// hidden overlay resolving and decoding animated artwork, rasterizing and
// listening to its Frequency audio source for as long as a player had a
// session, because the scene only fades out when playback goes idle.
constexpr bool overlayNeedsWork(bool shownInObs)
{
	return shownInObs;
}

// The Frequency audio tap of one overlay. It is held while the overlay is shown
// with the Frequency preset and a source selected, and released once it has been
// unneeded for longer than the grace period, so a quick scene switch doesn't
// detach and re-attach the audio callback. Changing the preset or clearing the
// source releases it at once. Times are the host's monotonic seconds.
class AudioTapLease {
public:
	static constexpr double kGraceSec = 2.0;
	enum class Action { None, Attach, Release };

	// `needed`: shown, Frequency and a source selected. `keepable`: Frequency and a
	// source selected (false means the tap can never be needed again as configured).
	Action update(double t, bool needed, bool attached, bool keepable)
	{
		if (needed) {
			unneededSince_ = -1;
			return attached ? Action::None : Action::Attach;
		}
		if (!attached)
			return Action::None;
		if (unneededSince_ < 0)
			unneededSince_ = t;
		if (!keepable || t - unneededSince_ > kGraceSec) {
			unneededSince_ = -1;
			return Action::Release;
		}
		return Action::None;
	}

private:
	double unneededSince_ = -1;
};

// What the animated artwork of one overlay may do this frame. A track counts as
// playing material when it has metadata and its player is not stopped (the same
// rule the card itself uses: a stopped or closed player, or no player, fades the
// card out). Unknown is a player in transition (opened, changing) and keeps its
// track, as the card does. Paused stops decoding only with "pause with music".
struct MotionActivity {
	bool lookup = false; // may look up and load artwork for the session's track
	bool decode = false; // the private media decoder may run
};

inline MotionActivity motionActivity(bool shownInObs, const MediaSession *session, bool pauseWithMusic)
{
	MotionActivity a;
	const bool hasTrack = session && session->track.hasMetadata() && session->status != PlaybackStatus::Stopped;
	if (!shownInObs || !hasTrack)
		return a;
	a.lookup = true;
	a.decode = !(pauseWithMusic && session->status == PlaybackStatus::Paused);
	return a;
}

} // namespace tonearm
