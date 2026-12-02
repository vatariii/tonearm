// SPDX-License-Identifier: GPL-2.0-or-later
// When an OBS overlay should do its per-frame work.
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

} // namespace tonearm
