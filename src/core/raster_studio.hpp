// SPDX-License-Identifier: GPL-2.0-or-later
// Rasterization for the twenty studio presets (Capsule ... Ticket). Called through the
// collection hooks in raster_collection.cpp and from rasterizeLayers(). Everything here
// runs once per raster (track, artwork or style change), never per frame.
#pragma once

#include "raster.hpp"

namespace tonearm {

// LayerSet::tones per preset (straight alpha):
//   Capsule   [0] body
//   Cassette  [0] tape pack, [1] window back, [2] hub shadow
//   Radio     [0] needle
//   Terminal  [0] status glyph
//   Broadcast [0] secondary band
//   Metro     [0] traveled line, [1] remaining line, [2] station fill
//   Kinetic   [0] artist block
//   Oscillo   [0] trace
//   Duotone   [0] field A (deep), [1] field B (light)
//   Cutout    [0] rail under-stroke

void tuneStudioAccent(const Style &s, LayerSet &set);
void paintStudioBackdrop(Image &surface, const Style &s, const LayerSet &set, float u);
void paintStudioCard(Image &card, const Style &s, const DisplayContent &c, const LayerSet &set, float u);
void maskStudioCard(Image &card, const Layout &L);
void strokeStudioCard(Image &card, const Style &s, const LayerSet &set, float u);
void finishStudioArt(Image &art, const Style &s, const LayerSet &set, float u);
// Parts the scene moves on its own (reel hubs, the disc, Parallax planes) and preset tones.
void studioLayers(const Style &s, const DisplayContent &c, LayerSet &set, float u);
// Runs after the generic text, track and time colors are chosen.
void studioColors(const Style &s, LayerSet &set, Color &title, Color &artist, Color &album);
// Field labels (Index, Terminal): the word printed for a field, and its ink.
std::string studioLabelText(const Style &s, Layout::Field f);
Color studioLabelColor(const Style &s, const LayerSet &set);

} // namespace tonearm
