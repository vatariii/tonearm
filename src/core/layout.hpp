// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "geometry.hpp"
#include "shapes.hpp"
#include "style.hpp"

#include <cmath>
#include <vector>

namespace tonearm {

enum class TextAlign { Left, Center, Right };

struct TextBox {
	Rect rect;              // line box; height = font line height
	FontSpec font;          // size already scaled to source pixels
	TextAlign align = TextAlign::Left;
	bool visible = false;
};

enum class ArtPlacement { Inset, FullBleedLeft, FullBleedTop, Fill };

struct LayoutContent {
	bool hasArtwork = true;
	bool hasAlbum = true;
	bool hasTimeline = true;
	bool hasArtist = true;
	bool hasSource = true;      // cleared by the layout when the player name does not fit
};

struct Layout {
	float unit = 1;           // design scale: logical px -> source px
	int width = 0, height = 0;
	Rect card;                // surface bounds
	float cardRadius = 0;
	float shadowMargin = 0;

	// Only the Turntable preset uses these; the disc and stylus are separate from the cover sleeve.
	Rect record;            // the pressing (square bounds of the disc)
	Rect armZone;           // tonearm sprite bounds at rest
	Vec2 armPivot;          // bearing centre
	float armOuter = 0;     // arm rotation (radians from rest) at the first and last groove
	float armInner = 0;
	bool recordVisible = false;

	Rect art;
	ArtPlacement artPlacement = ArtPlacement::Inset;
	float artFocusY = 0.5f; // where a cover cropped to a wide window is anchored (0 top, 1 bottom)
	float artRadius = 0;
	bool artVisible = false;

	TextBox title, artist, album, source;
	TextBox elapsed, remaining;

	Rect progress;            // track rect
	float progressRadius = 0;
	bool progressVisible = false;

	// Apex: the card's convex outline (chamfered blade) and the cover's slanted edges.
	std::vector<Vec2> cardShape;  // empty: rounded rect `card`
	HalfPlane artCuts[2];          // the artwork is also clipped by these
	Vec2 seamA, seamB;             // luminous seam along the cover's slanted edge
	bool seamBehindArt = false;    // Apex square: the whole cover sits in front of the seam
	// Square layouts of Apex and Editorial: the whole cover sits on a soft bleed of its own
	// light instead of being cropped into a wide band. `bleed` is the band it fills.
	bool artBleed = false;
	Rect bleed;
	float slant = 0;               // the preset's angle family (dx per dy)
	Vec2 wipeNormal{1, 0}; // Apex: direction the track-change wipe travels (perpendicular to the seam)
	int segments = 0;              // elapsed strip: segment count (0 = plain bar)
	float segmentGap = 0;

	// Halo: the elapsed ring around the circular cover.
	Vec2 ringCenter;
	float ringRadius = 0, ringWidth = 0;
	bool ringVisible = false;

	// Frequency: the spectrum meter well.
	Rect meter;
	int meterBands = 0;
	float meterGap = 0, meterPad = 0;
	bool meterVisible = false;

	// Chromatic: palette-colored sleeves behind the primary cover.
	struct Sleeve {
		Rect rect;
		float angle = 0;   // radians, clockwise
		float radius = 0;
	};
	Sleeve sleeves[2];
	int sleeveCount = 0;

	// Arcade: the cover is a grid of pixelCells x pixelCells whole-pixel cells (the art
	// rect is snapped to it), and pixelUnit is the HUD's own pixel (rims, bevels, steps).
	int pixelCells = 0;
	float pixelUnit = 0;

	// Overlay layouts draw a scrim from the artwork's deep color behind the text.
	Rect scrim;
	bool scrimVisible = false;

	// Text column (used for marquee clipping and placeholder text)
	Rect textColumn;
};

// Pure function: computes all element boxes for a style at its canvas size.
Layout computeLayout(const Style &style, const LayoutContent &content);

// True when two layouts draw their card in exactly the same place and shape, so one
// surface can sit opaque under the other during a crossfade without showing an edge.
bool sameSurfaceGeometry(const Layout &a, const Layout &b);

// Frequency: the rect of meter band `i` (0 = lowest frequency) in canvas coordinates.
inline Rect meterBandRect(const Layout &L, int i)
{
	const Rect m{L.meter.x + L.meterPad, L.meter.y + L.meterPad, L.meter.w - 2 * L.meterPad, L.meter.h - 2 * L.meterPad};
	const int n = L.meterBands > 0 ? L.meterBands : 1;
	const float bw = (m.w - L.meterGap * (n - 1)) / n;
	return {std::round(m.x + i * (bw + L.meterGap)), m.y, std::round(bw), m.h};
}

} // namespace tonearm
