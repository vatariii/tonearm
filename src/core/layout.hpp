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
	int lines = 1;          // studio titles may take two lines (rect.h then holds both)
};

enum class ArtPlacement { Inset, FullBleedLeft, FullBleedTop, Fill };

struct LayoutContent {
	bool hasArtwork = true;
	bool hasAlbum = true;
	bool hasTimeline = true;
	bool hasArtist = true;
	bool hasSource = true;      // cleared by the layout when the player name does not fit
	int titleLines = 1;         // 2: the layout sets the title on two lines (studio layouts with titleWrap)
	int artistLines = 1;        // 2: the artist on two lines (studio layouts with artistWrap)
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

	// The studio collection (layout_studio.cpp). Panels are painted into the surface;
	// with `panelSilhouette` the surface is only their union (transparent in between).
	struct Panel {
		Rect rect;
		float radius = 0;
		int role = 0; // per preset: 1 primary tile/plate, 2 secondary, 3 tertiary, 9 hairline rule
	};
	std::vector<Panel> panels;
	bool panelSilhouette = false;
	std::vector<Vec2> notches;      // Ticket: round cutouts through the surface (centers)
	float notchRadius = 0;
	Rect feature;                   // the design's signature element (scope, dial, tape window, disc, frame, stripe...)
	Rect feature2;                  // a second one (cassette label, jewel case, gallery mat, text plane...)
	Vec2 hubs[2];                   // Cassette: reel hub centers
	float hubRadius = 0, packMin = 0, packMax = 0; // hub radius; tape pack radius empty and full
	std::vector<Vec2> route;        // Metro: axis-aligned route polyline, start to end (canvas px)
	float routeCorner = 0;          // rounded junction radius
	bool progressVertical = false;  // the fill grows upward from the bottom of `progress`
	float split = 0;                // Column, Duotone, Ticket: the boundary between two fields
	bool splitVertical = true;      // true: a vertical boundary at x = split; false: horizontal at y = split
	// Capsule: the resting pill. The open island is `card` with its art and text.
	Rect pill;
	float pillRadius = 0;
	Rect pillArt;
	TextBox pillTitle, pillArtist;
	Vec2 pillBead;
	float pillBeadRadius = 0;

	// Studio layouts that can set a long title on two lines (the rasterizer measures the
	// title and lays out again with LayoutContent::titleLines = 2 when it is too wide).
	bool titleWrap = false;
	// Same for the artist (Paper Square's credits column); the raster checks the album stays.
	bool artistWrap = false;
	// Real field labels printed beside the metadata (Index, Terminal): which field each names.
	enum class Field { Artist, Album, Elapsed, Remaining, Title };
	struct Label {
		TextBox box;
		Field field = Field::Artist;
	};
	std::vector<Label> labels;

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

// Metro: total length of the route and the point at fraction `f` (0..1) along it,
// following rounded corners of radius `routeCorner`.
float routeLength(const Layout &L);
Vec2 routePoint(const Layout &L, float f);

// Frequency: the rect of meter band `i` (0 = lowest frequency) in canvas coordinates.
inline Rect meterBandRect(const Layout &L, int i)
{
	const Rect m{L.meter.x + L.meterPad, L.meter.y + L.meterPad, L.meter.w - 2 * L.meterPad, L.meter.h - 2 * L.meterPad};
	const int n = L.meterBands > 0 ? L.meterBands : 1;
	const float bw = (m.w - L.meterGap * (n - 1)) / n;
	return {std::round(m.x + i * (bw + L.meterGap)), m.y, std::round(bw), m.h};
}

} // namespace tonearm
