// SPDX-License-Identifier: GPL-2.0-or-later
#include "style.hpp"

#include <algorithm>
#include <cmath>

namespace tonearm {

using namespace tokens;

const std::vector<PresetInfo> &presetList()
{
	static const std::vector<PresetInfo> list = {
		{"glass", "Glass"},
		{"minimal", "Minimal"},
		{"neon", "Neon"},
		{"editorial", "Editorial"},
		{"turntable", "Turntable"},
		{"apex", "Apex"},
		{"halo", "Halo"},
		{"frequency", "Frequency"},
		{"chromatic", "Chromatic"},
		{"arcade", "Arcade"},
	};
	return list;
}

const char *layoutId(LayoutMode m)
{
	switch (m) {
	case LayoutMode::CompactHorizontal:
		return "compact";
	case LayoutMode::ExpandedHorizontal:
		return "expanded";
	case LayoutMode::Square:
		return "square";
	case LayoutMode::Vertical:
		return "vertical";
	}
	return "expanded";
}

LayoutMode layoutFromId(const std::string &id)
{
	if (id == "compact")
		return LayoutMode::CompactHorizontal;
	if (id == "square")
		return LayoutMode::Square;
	if (id == "vertical")
		return LayoutMode::Vertical;
	return LayoutMode::ExpandedHorizontal;
}

const char *compositionId(Composition c)
{
	switch (c) {
	case Composition::Glass:
		return "glass";
	case Composition::Minimal:
		return "minimal";
	case Composition::Neon:
		return "neon";
	case Composition::Editorial:
		return "editorial";
	case Composition::Turntable:
		return "turntable";
	case Composition::Apex:
		return "apex";
	case Composition::Halo:
		return "halo";
	case Composition::Frequency:
		return "frequency";
	case Composition::Chromatic:
		return "chromatic";
	case Composition::Arcade:
		return "arcade";
	}
	return "glass";
}

Composition compositionFromId(const std::string &id)
{
	if (id == "minimal")
		return Composition::Minimal;
	if (id == "neon")
		return Composition::Neon;
	if (id == "editorial")
		return Composition::Editorial;
	if (id == "turntable")
		return Composition::Turntable;
	if (id == "apex")
		return Composition::Apex;
	if (id == "halo")
		return Composition::Halo;
	if (id == "frequency")
		return Composition::Frequency;
	if (id == "chromatic")
		return Composition::Chromatic;
	if (id == "arcade")
		return Composition::Arcade;
	return Composition::Glass;
}

const char *arcadeArtId(ArcadeArt a)
{
	switch (a) {
	case ArcadeArt::Original:
		return "original";
	case ArcadeArt::Pixelated:
		return "pixelated";
	case ArcadeArt::Palette:
		return "palette";
	}
	return "pixelated";
}

ArcadeArt arcadeArtFromId(const std::string &id)
{
	if (id == "original")
		return ArcadeArt::Original;
	if (id == "palette")
		return ArcadeArt::Palette;
	return ArcadeArt::Pixelated;
}

const char *arcadeDetailId(ArcadeDetail d)
{
	switch (d) {
	case ArcadeDetail::Fine:
		return "fine";
	case ArcadeDetail::Classic:
		return "classic";
	case ArcadeDetail::Chunky:
		return "chunky";
	}
	return "classic";
}

ArcadeDetail arcadeDetailFromId(const std::string &id)
{
	if (id == "fine")
		return ArcadeDetail::Fine;
	if (id == "chunky")
		return ArcadeDetail::Chunky;
	return ArcadeDetail::Classic;
}

const char *arcadeThemeId(ArcadeTheme t)
{
	switch (t) {
	case ArcadeTheme::Scarlet:
		return "scarlet";
	case ArcadeTheme::Album:
		return "album";
	case ArcadeTheme::Custom:
		return "custom";
	}
	return "scarlet";
}

ArcadeTheme arcadeThemeFromId(const std::string &id)
{
	if (id == "album")
		return ArcadeTheme::Album;
	if (id == "custom")
		return ArcadeTheme::Custom;
	return ArcadeTheme::Scarlet;
}

const char *arcadeCadenceId(ArcadeCadence c)
{
	return c == ArcadeCadence::Retro12 ? "12fps" : "native";
}

ArcadeCadence arcadeCadenceFromId(const std::string &id)
{
	return id == "12fps" ? ArcadeCadence::Retro12 : ArcadeCadence::Native;
}

void defaultSize(Composition c, LayoutMode layout, int &w, int &h)
{
	// The four newer presets each have their own proportions.
	struct Sizes {
		int cw, ch, ew, eh, sq, vw, vh;
	};
	const Sizes *sz = nullptr;
	static const Sizes apex{500, 104, 640, 184, 380, 320, 480};
	static const Sizes halo{500, 100, 640, 180, 380, 320, 500};
	static const Sizes freq{520, 100, 680, 188, 380, 320, 500};
	static const Sizes chroma{520, 116, 640, 200, 380, 320, 500};
	static const Sizes arc{500, 112, 640, 196, 380, 320, 500};
	switch (c) {
	case Composition::Apex: sz = &apex; break;
	case Composition::Halo: sz = &halo; break;
	case Composition::Frequency: sz = &freq; break;
	case Composition::Chromatic: sz = &chroma; break;
	case Composition::Arcade: sz = &arc; break;
	default: break;
	}
	if (sz) {
		switch (layout) {
		case LayoutMode::CompactHorizontal: w = sz->cw; h = sz->ch; break;
		case LayoutMode::ExpandedHorizontal: w = sz->ew; h = sz->eh; break;
		case LayoutMode::Square: w = h = sz->sq; break;
		case LayoutMode::Vertical: w = sz->vw; h = sz->vh; break;
		}
		return;
	}
	if (c == Composition::Turntable) {
		switch (layout) {
		case LayoutMode::CompactHorizontal: w = 540; h = 132; break;
		case LayoutMode::ExpandedHorizontal: w = 650; h = 220; break;
		case LayoutMode::Square: w = h = 400; break;
		case LayoutMode::Vertical: w = 340; h = 540; break;
		}
		return;
	}
	switch (layout) {
	case LayoutMode::CompactHorizontal:
		w = c == Composition::Minimal ? 420 : 460;
		h = c == Composition::Minimal ? 88 : 100;
		if (c == Composition::Editorial) {
			w = 480;
			h = 108;
		}
		break;
	case LayoutMode::ExpandedHorizontal:
		w = 600;
		h = c == Composition::Editorial ? 212 : 196;
		if (c == Composition::Minimal)
			h = 164;
		break;
	case LayoutMode::Square:
		w = h = 360;
		break;
	case LayoutMode::Vertical:
		w = 300;
		h = c == Composition::Editorial ? 500 : 460;
		break;
	}
}

static Style glass()
{
	Style s;
	s.presetId = "glass";
	s.composition = Composition::Glass;
	s.cornerRadius = radiusLg;
	s.backdropBlur = 1.0f;
	s.shadowStrength = 0.55f;
	s.borderOpacity = 0.16f;
	s.artworkRadius = radiusMd;
	s.artworkShadow = 0.65f;
	s.titleFont = {"Inter Display", 600, false, typeHeadline, -0.012f, false, false};
	s.artistFont = {"Inter", 500, false, typeBody, -0.004f, false, false};
	s.albumFont = {"Inter", 400, false, typeSmall, 0.0f, false, false};
	s.timeFont = {"Inter", 500, false, typeCaption, 0.02f, true, false};
	s.titleColor = Color::hex("#fdfbf8");
	s.artistColor = Color::hex("#fdfbf8d0");
	s.albumColor = Color::hex("#fdfbf890");
	s.progressHeight = 4;
	s.noise = 0.014f;
	return s;
}

static Style minimal()
{
	Style s;
	s.presetId = "minimal";
	s.composition = Composition::Minimal;
	s.cornerRadius = radiusSm;
	s.surfaceOpacity = 0.9f;
	s.backdropBlur = 0;
	s.shadowStrength = 0.25f;
	s.borderOpacity = 0.0f;
	s.artworkBackground = false;
	s.surfaceColor = Color::hex("#0f0f0f");
	s.artworkRadius = radiusXs;
	s.artworkShadow = 0.0f;
	s.titleFont = {"Inter", 500, false, typeTitle, -0.008f, false, false};
	s.artistFont = {"Inter", 400, false, typeSmall, 0.0f, false, false};
	s.albumFont = {"Inter", 400, false, typeSmall, 0.0f, false, false};
	s.timeFont = {"Inter", 400, false, typeCaption, 0.03f, true, false};
	s.titleColor = Color::hex("#f4f4f4");
	s.artistColor = Color::hex("#f4f4f499");
	s.albumColor = Color::hex("#f4f4f466");
	s.accentMode = AccentMode::Custom;
	s.accentColor = Color::hex("#f4f4f4");
	s.progressHeight = 2;
	s.motionIntensity = 0.5f;
	s.noise = 0;
	s.times = TimeDisplay::Remaining;
	return s;
}

static Style neon()
{
	Style s;
	s.presetId = "neon";
	s.composition = Composition::Neon;
	s.cornerRadius = radiusMd + 2;
	s.backdropBlur = 0.0f;
	s.shadowStrength = 0.5f;
	s.borderOpacity = 0.8f;
	s.glowStrength = 0.65f;
	s.surfaceColor = Color::hex("#07070d");
	s.artworkRadius = radiusSm;
	s.artworkShadow = 0.0f;
	s.titleFont = {"IBM Plex Sans", 600, false, typeHeadline - 1, 0.0f, false, false};
	s.artistFont = {"IBM Plex Sans", 500, false, typeBody, 0.01f, false, false};
	s.albumFont = {"IBM Plex Sans", 400, false, typeSmall, 0.01f, false, false};
	s.timeFont = {"IBM Plex Mono", 500, false, typeCaption, 0.02f, true, false};
	s.titleColor = Color::hex("#f6f4ff");
	s.artistColor = Color::hex("#f6f4ffcc");
	s.albumColor = Color::hex("#f6f4ff80");
	s.progressHeight = 3;
	s.progressGlow = 0.8f;
	s.noise = 0.01f;
	return s;
}

static Style editorial()
{
	Style s;
	s.presetId = "editorial";
	s.composition = Composition::Editorial;
	s.cornerRadius = radiusLg + 2;
	s.backdropBlur = 0.35f;
	s.shadowStrength = 0.6f;
	s.borderOpacity = 0.08f;
	s.artworkRadius = 0; // full-bleed artwork follows the card's own corners
	s.artworkShadow = 0.0f;
	s.titleFont = {"EB Garamond", 400, false, typeDisplay, -0.01f, false, false};
	s.artistFont = {"Inter", 600, false, typeCaption, 0.1f, false, true};
	s.albumFont = {"EB Garamond", 400, true, typeBody + 1, 0.0f, false, false};
	s.timeFont = {"Inter", 500, false, typeCaption, 0.04f, true, false};
	s.titleColor = Color::hex("#fbf6ee");
	s.artistColor = Color::hex("#fbf6eed9");
	s.albumColor = Color::hex("#fbf6eea6");
	s.progressHeight = 2;
	s.noise = 0.018f;
	return s;
}

static Style turntable()
{
	Style s;
	s.presetId = "turntable";
	s.composition = Composition::Turntable;
	s.cornerRadius = radiusLg;
	s.surfaceOpacity = 0.96f;
	s.shadowStrength = 0.42f;
	s.backdropBlur = 0;
	s.borderOpacity = 0.20f;
	s.artworkBackground = false; // a neutral plinth lets colored records stand apart from the sleeve
	s.surfaceColor = Color::hex("#17191b");
	s.artworkRadius = radiusXs;
	s.artworkShadow = 0.7f;
	s.titleFont = {"Inter Display", 600, false, typeHeadline, -0.01f, false, false};
	s.artistFont = {"Inter", 500, false, typeBody, 0, false, false};
	s.albumFont = {"Inter", 400, false, typeSmall, 0, false, false};
	s.timeFont = {"IBM Plex Mono", 500, false, typeCaption, 0.015f, true, false};
	s.titleColor = Color::hex("#faf7f1");
	s.artistColor = Color::hex("#d6d5d0");
	s.albumColor = Color::hex("#adaca8");
	s.progressHeight = 3;
	s.noise = 0.008f;
	return s;
}

// Precision broadcast graphics: a graphite blade with a slanted cover, heavy italic
// capitals and a segmented elapsed strip.
static Style apex()
{
	Style s;
	s.presetId = "apex";
	s.composition = Composition::Apex;
	s.cornerRadius = 2;
	s.surfaceOpacity = 0.97f;
	s.backdropBlur = 0;
	s.shadowStrength = 0.5f;
	s.borderOpacity = 0.10f;
	s.glowStrength = 0.5f;            // the seam's light
	s.surfaceColor = Color::hex("#0b0d10");
	s.artworkRadius = 0;
	s.artworkShadow = 0;
	s.titleFont = {"Inter Display", 800, true, typeHeadline + 4, 0.0f, false, true};
	s.artistFont = {"Inter", 600, false, typeBody, 0.0f, false, false};
	s.albumFont = {"Inter", 500, false, typeSmall, 0.0f, false, false};
	s.timeFont = {"IBM Plex Mono", 500, false, typeCaption, 0.02f, true, false};
	s.titleColor = Color::hex("#ffffff");
	s.artistColor = Color::hex("#e6ebefd9");
	s.albumColor = Color::hex("#e6ebef8c");
	s.progressHeight = 5;
	s.noise = 0.006f;
	return s;
}

// Quiet luxury: circular cover inside a fine elapsed ring, a soft artwork halo and
// light display type.
static Style halo()
{
	Style s;
	s.presetId = "halo";
	s.composition = Composition::Halo;
	s.cornerRadius = 999; // capsule
	s.surfaceOpacity = 0.94f;
	s.backdropBlur = 0;
	s.shadowStrength = 0.45f;
	s.borderOpacity = 0.10f;
	s.glowStrength = 0.6f;            // ambient halo
	s.surfaceColor = Color::hex("#121016");
	s.artworkRadius = 999;
	s.artworkShadow = 0.5f;
	// An old-style serif gives the title a quiet, celestial voice the thin sans lacked,
	// stays legible at stream sizes, and sets more of a long title before it scrolls.
	s.titleFont = {"EB Garamond", 400, false, typeDisplay + 1, 0.0f, false, false};
	s.artistFont = {"Inter", 500, false, typeCaption + 0.5f, 0.14f, false, true};
	s.albumFont = {"Inter", 400, false, typeSmall, 0.0f, false, false};
	s.timeFont = {"Inter", 500, false, typeCaption, 0.06f, true, false};
	s.titleColor = Color::hex("#fbf8ff");
	s.artistColor = Color::hex("#fbf8ffb8");
	s.albumColor = Color::hex("#fbf8ff80");
	s.progressHeight = 3; // ring stroke
	s.noise = 0.01f;
	return s;
}

// Digital hi-fi: a dark instrument panel with an eight-band spectrum meter driven by
// a user-selected OBS audio source.
static Style frequency()
{
	Style s;
	s.presetId = "frequency";
	s.composition = Composition::Frequency;
	s.cornerRadius = radiusMd + 2;
	s.surfaceOpacity = 0.97f;
	s.backdropBlur = 0;
	s.shadowStrength = 0.5f;
	s.borderOpacity = 0.12f;
	s.artworkBackground = false;
	s.surfaceColor = Color::hex("#121416");
	s.artworkRadius = radiusSm;
	s.artworkShadow = 0.45f;
	s.titleFont = {"Inter Display", 700, false, typeHeadline + 2, -0.01f, false, false};
	s.artistFont = {"Inter", 500, false, typeBody, 0.0f, false, false};
	s.albumFont = {"Inter", 400, false, typeSmall, 0.0f, false, false};
	s.timeFont = {"IBM Plex Mono", 500, false, typeCaption, 0.02f, true, false};
	s.titleColor = Color::hex("#f5f7f6");
	s.artistColor = Color::hex("#f5f7f6c7");
	s.albumColor = Color::hex("#f5f7f685");
	s.progressHeight = 3;
	s.noise = 0.008f;
	return s;
}

// Expressive color: an album-derived color field, a primary cover over palette-colored
// sleeves and bold display type.
static Style chromatic()
{
	Style s;
	s.presetId = "chromatic";
	s.composition = Composition::Chromatic;
	s.cornerRadius = radiusXl;
	s.surfaceOpacity = 1.0f;
	s.backdropBlur = 0;
	s.shadowStrength = 0.5f;
	s.borderOpacity = 0.10f;
	s.artworkRadius = radiusSm - 2;
	s.artworkShadow = 0.8f;
	s.titleFont = {"Inter Display", 700, false, typeDisplay, -0.022f, false, false};
	s.artistFont = {"Inter", 500, false, typeBody + 1, -0.004f, false, false};
	s.albumFont = {"Inter", 400, false, typeSmall, 0.0f, false, false};
	s.timeFont = {"Inter", 500, false, typeCaption, 0.03f, true, false};
	s.titleColor = Color::hex("#fffaf6");
	s.artistColor = Color::hex("#fffaf6d6");
	s.albumColor = Color::hex("#fffaf699");
	s.progressHeight = 3;
	s.noise = 0.012f;
	return s;
}

// A late 16-bit HUD for the Scarlet Arcade scenes: a near-black plum panel with a
// pixel-step silhouette and inset bevel, the cover drawn as live pixel art and a warm
// segmented track. The plain text faces keep titles readable in any language; the
// time readout uses Tonearm's own pixel numerals.
static Style arcade()
{
	Style s;
	s.presetId = "arcade";
	s.composition = Composition::Arcade;
	s.cornerRadius = 0;               // the silhouette is stepped in whole pixels instead
	s.surfaceOpacity = 0.96f;
	s.backdropBlur = 0;
	s.shadowStrength = 0.32f;
	s.borderOpacity = 0.5f;           // bevel and inset frame strength
	s.glowStrength = 0.4f;            // the track's warm light
	s.artworkBackground = false;
	s.surfaceColor = scarlet::plum();
	s.artworkRadius = 0;
	s.artworkShadow = 0;
	s.titleFont = {"IBM Plex Sans", 600, false, typeTitle, 0.0f, false, false};
	s.artistFont = {"IBM Plex Sans", 400, false, typeBody - 1, 0.01f, false, false};
	s.albumFont = {"IBM Plex Mono", 500, false, typeCaption + 1, 0.0f, false, false};
	s.timeFont = {"IBM Plex Mono", 500, false, typeCaption, 0.0f, true, false};
	s.titleColor = Color::hex("#f8eee9");
	s.artistColor = Color::hex("#ead2d6e0");
	s.albumColor = Color::hex("#c9a9b4b8");
	s.accentMode = AccentMode::Custom; // Scarlet theme: the fixed palette, not the cover's
	s.accentColor = scarlet::rose();
	s.progressHeight = 4;
	s.progressGlow = 0.35f;
	s.noise = 0;                      // flat pixel fills, no grain
	return s;
}

Style makePreset(const std::string &id, LayoutMode layout)
{
	Style s;
	if (id == "arcade")
		s = arcade();
	else if (id == "apex")
		s = apex();
	else if (id == "halo")
		s = halo();
	else if (id == "frequency")
		s = frequency();
	else if (id == "chromatic")
		s = chromatic();
	else if (id == "minimal")
		s = minimal();
	else if (id == "neon")
		s = neon();
	else if (id == "editorial")
		s = editorial();
	else if (id == "turntable")
		s = turntable();
	else
		s = glass();
	s.layout = layout;
	defaultSize(s.composition, layout, s.width, s.height);

	// Halo's serif title is set a size smaller in the stacked layouts, whose text column
	// is narrower than the capsule's, so normal titles fit without scrolling.
	if (s.composition == Composition::Halo && (layout == LayoutMode::Square || layout == LayoutMode::Vertical))
		s.titleFont.sizePx = typeDisplay - 2;

	// Apex and Editorial show the whole cover in Square, lifted off its bleed.
	if (layout == LayoutMode::Square && s.composition == Composition::Apex)
		s.artworkShadow = 0.6f;

	// Small layouts drop secondary information instead of shrinking it into illegibility.
	if (layout == LayoutMode::CompactHorizontal) {
		s.showAlbum = false;
		s.times = TimeDisplay::Hidden;
		s.titleFont.sizePx = std::round(s.titleFont.sizePx * 0.82f);
		s.artistFont.sizePx = std::round(s.artistFont.sizePx * 0.92f);
		s.progressHeight = std::min(s.progressHeight, s.composition == Composition::Apex ? 4.0f : 3.0f);
	}

	// Every preset's text is set a little larger than the type scale, for readability
	// on stream. Sizes stay on half pixels; the Text size setting scales on top of this.
	const float textScale = layout == LayoutMode::CompactHorizontal ? kPresetTextScaleCompact : kPresetTextScale;
	for (FontSpec *f : {&s.titleFont, &s.artistFont, &s.albumFont, &s.timeFont})
		f->sizePx = std::round(f->sizePx * textScale * 2.0f) / 2.0f;
	return s;
}

} // namespace tonearm
