// SPDX-License-Identifier: GPL-2.0-or-later
// When an OBS overlay should do its per-frame work, and how long it keeps its
// Frequency audio tap once it no longer needs it.
#pragma once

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

} // namespace tonearm
