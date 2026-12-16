// SPDX-License-Identifier: GPL-2.0-or-later
// Layout helpers shared by layout.cpp and the per-preset layouts.
#pragma once

#include "layout.hpp"

namespace tonearm {
namespace lay {

float lineHeightFor(const FontSpec &f);
FontSpec scaled(FontSpec f, float u);
TextBox box(float x, float y, float w, const FontSpec &font, TextAlign align = TextAlign::Left);
bool showTimes(const Style &s, const LayoutContent &c);
FontSpec sourceFont(const Style &s, float u);
// Stacks the eyebrow (player name), title, artist and album from y; returns the bottom.
float stackText(Layout &L, const Style &s, const LayoutContent &c, float x, float y, float w, TextAlign align, bool artistFirst);
float textBlockHeight(const Style &s, const LayoutContent &c, float u);
// Height of the title box for `lines` lines (the second line sits at a tighter pitch).
float titleBlockHeight(const FontSpec &f, int lines);
float placeProgress(Layout &L, const Style &s, const LayoutContent &c, float x, float bottom, float w, bool timesBeside);
float progressRowHeight(const Style &s, const LayoutContent &c, float u);
void baseUnit(const Style &s, float &u);

} // namespace lay

// Apex, Halo, Frequency, Chromatic and Arcade (src/core/layout_collection.cpp). `L` already
// holds the unit, the canvas size, the shadow margin and the card rect.
void layoutCollection(Layout &L, const Style &s, LayoutContent &c);
// The twenty studio presets (src/core/layout_studio.cpp), same contract.
void layoutStudio(Layout &L, const Style &s, LayoutContent &c);

} // namespace tonearm
