// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "color.hpp"
#include "text.hpp"

#include <string>
#include <vector>

namespace tonearm {

// ---------------------------------------------------------------------------
// Design tokens. Every preset is composed from these scales so spacing, type,
// radii and timing stay consistent. Values are in logical pixels at a 1x scale
// and milliseconds; the layout engine scales them to the source size.
// ---------------------------------------------------------------------------
namespace tokens {
// 4 px spacing grid.
constexpr float space1 = 4, space2 = 8, space3 = 12, space4 = 16, space5 = 20, space6 = 24, space8 = 32, space10 = 40;

// Type scale (minor third, rounded to whole pixels).
constexpr float typeCaption = 11, typeSmall = 13, typeBody = 15, typeTitle = 18, typeHeadline = 22, typeDisplay = 30,
		typeHero = 40;

// Corner radii.
constexpr float radiusXs = 4, radiusSm = 8, radiusMd = 12, radiusLg = 18, radiusXl = 24;

// Motion durations in milliseconds.
constexpr float durQuick = 160, durStandard = 280, durEmphasis = 460, durTrack = 640, durAppear = 520;

// Stagger between elements of one transition.
constexpr float stagger = 50;
} // namespace tokens

// Appended only: serialized ids, not these values, identify presets, but keep the order stable anyway.
enum class Composition {
	Glass, Minimal, Neon, Editorial, Turntable, Apex, Halo, Frequency, Chromatic, Arcade,
	// The 0.5 studio collection (layout_studio.cpp, raster_studio.cpp, scene_studio.cpp).
	Capsule, Mosaic, Aura, Gallery, Index, Column,                     // contemporary
	Cassette, Jewel, Radio, Terminal, Broadcast, Metro, Paper,         // music culture
	Kinetic, Oscillo, Duotone, Parallax, Cutout, Cinema, Ticket,       // experimental
};

// True for the twenty presets of the studio collection (Capsule .. Ticket).
constexpr bool isStudio(Composition c)
{
	return static_cast<int>(c) >= static_cast<int>(Composition::Capsule);
}

// Presets that may listen to an OBS audio source the user selects.
constexpr bool usesAudio(Composition c)
{
	return c == Composition::Frequency || c == Composition::Oscillo;
}
enum class LayoutMode { CompactHorizontal, ExpandedHorizontal, Square, Vertical };
enum class TimeDisplay { Hidden, Elapsed, Remaining, Both };
enum class PausedBehavior { Keep, Dim, HideAfterDelay };
enum class IdleBehavior { Hide, ShowPlaceholder };
enum class AccentMode { FromArtwork, Custom };
enum class ArtworkMode { Static, AnimatedWhenAvailable };
enum class MotionOrientation { Automatic, Square, Portrait };
enum class MotionQuality { Balanced, Maximum, Smart };
enum class MotionPause { WithMusic, KeepLooping };

// Arcade only. Serialized by the ids in arcadeArtId() and friends, never by value.
enum class ArcadeArt { Original, Pixelated, Palette };   // how the cover (still and animated) is drawn
enum class ArcadeDetail { Fine, Classic, Chunky };        // pixel grid density (about 96 / 64 / 40 cells across)
enum class ArcadeTheme { Scarlet, Album, Custom };        // fixed Scarlet palette, artwork-derived, or the custom accent
enum class ArcadeCadence { Native, Retro12 };             // animated covers at their own rate or held at 12 fps

struct Style {
	std::string presetId = "glass";
	Composition composition = Composition::Glass;
	LayoutMode layout = LayoutMode::ExpandedHorizontal;

	// Surface
	float cornerRadius = tokens::radiusLg;   // logical px at 1x
	float surfaceOpacity = 1.0f;
	float backdropBlur = 1.0f;                // 0..1, glass only
	float shadowStrength = 0.55f;             // 0..1
	float borderOpacity = 0.14f;              // hairline highlight
	float glowStrength = 0.0f;                // neon
	float noise = 0.012f;                     // anti-banding grain
	bool showSurface = true;
	bool artworkBackground = true;            // derive surface colors from artwork
	Color surfaceColor = Color::hex("#14110f");

	// Artwork
	bool showArtwork = true;
	float artworkRadius = tokens::radiusMd;
	float artworkShadow = 0.6f;

	// Typography
	FontSpec titleFont{"Inter Display", 600, false, tokens::typeHeadline, -0.01f, false, false};
	FontSpec artistFont{"Inter", 500, false, tokens::typeBody, 0.0f, false, false};
	FontSpec albumFont{"Inter", 400, false, tokens::typeSmall, 0.0f, false, false};
	FontSpec timeFont{"Inter", 500, false, tokens::typeCaption, 0.02f, true, false};
	Color titleColor = Color::hex("#fbf8f4");
	Color artistColor = Color::hex("#fbf8f4cc");
	Color albumColor = Color::hex("#fbf8f48c");
	bool autoTextColor = true;                // keep text readable against artwork-derived surfaces

	// Content
	bool showAlbum = true;
	bool showProgress = true;
	TimeDisplay times = TimeDisplay::Both;
	bool showSourceApp = false;

	// Accent
	AccentMode accentMode = AccentMode::FromArtwork;
	Color accentColor = Color::hex("#f2b36b");

	// Progress
	float progressHeight = 4;
	float progressGlow = 0.0f;

	// Motion
	float motionDuration = 1.0f;              // multiplier
	float motionIntensity = 1.0f;             // scales travel distances, 0 = fades only
	bool reducedMotion = false;
	bool marquee = true;
	float marqueeSpeed = 36;                  // logical px per second
	float marqueePause = 1.2f;                // seconds a long title rests at its start before moving
	float marqueeEndHold = 1.6f;              // seconds it rests with its end in view before resetting
	bool marqueeLoop = false;                 // continuous loop instead of a read-through cycle (comparison renders only)

	// States
	PausedBehavior paused = PausedBehavior::Dim;
	float hideAfterPausedSec = 8;
	IdleBehavior idle = IdleBehavior::Hide;
	std::string placeholderText = "Nothing playing";
	bool sampleWhenIdle = false;              // show the sample track while configuring

	// Frequency only: how the spectrum meter maps the selected audio source.
	float meterSensitivity = 1.0f;            // 0.25..4, gain applied before the level mapping
	float meterSmoothing = 0.5f;              // 0..1, longer release at higher values
	bool meterPeaks = true;                   // peak markers that hold and fall back

	// Arcade only: the live pixel treatment of the cover and the color theme.
	ArcadeArt arcadeArt = ArcadeArt::Pixelated;
	ArcadeDetail arcadeDetail = ArcadeDetail::Classic;
	bool arcadeDither = false;                // ordered dithering, palette mode only
	ArcadeCadence arcadeCadence = ArcadeCadence::Native;
	ArcadeTheme arcadeTheme = ArcadeTheme::Scarlet;

	// Mosaic only: the details tile and the time tile relative to their designed size
	// (1). Smaller tiles never hide a line; in Square the cover takes the space they free.
	float mosaicInfoScale = 1.0f;             // 0.5..1.5
	float mosaicTimeScale = 1.0f;             // 0.5..1.5

	// Design studies (tonearm-render --variant). 0 is the shipped design.
	int variant = 0;

	// Animated artwork (experimental, off by default). Not part of a preset's look.
	ArtworkMode artworkMode = ArtworkMode::Static;
	MotionOrientation motionOrientation = MotionOrientation::Automatic;
	MotionQuality motionQuality = MotionQuality::Smart;
	MotionPause motionPause = MotionPause::WithMusic;
	std::string motionFolder;                 // local motion artwork library

	// Source canvas size in OBS pixels.
	int width = 560;
	int height = 168;
};

struct PresetInfo {
	const char *id;
	const char *name;
};

const std::vector<PresetInfo> &presetList();

// How much larger than the design tokens every preset sets its text. Compact cards are
// sized for exactly two lines, so they take a smaller step.
constexpr float kPresetTextScale = 1.06f;
constexpr float kPresetTextScaleCompact = 1.05f;

// Returns the preset with the given id (see presetList(): "glass" .. "arcade", then the
// studio collection "capsule" .. "ticket").
// Unknown ids return Glass.
Style makePreset(const std::string &id, LayoutMode layout);

// Recommended canvas size for a layout in a given composition.
void defaultSize(Composition c, LayoutMode layout, int &w, int &h);

const char *layoutId(LayoutMode m);
LayoutMode layoutFromId(const std::string &id);
const char *compositionId(Composition c);
Composition compositionFromId(const std::string &id);

// Arcade setting ids. Unknown or empty ids fall back to the defaults (Pixelated,
// Classic, Scarlet, Native), so hand-edited or older settings never fail.
const char *arcadeArtId(ArcadeArt a);
ArcadeArt arcadeArtFromId(const std::string &id);
const char *arcadeDetailId(ArcadeDetail d);
ArcadeDetail arcadeDetailFromId(const std::string &id);
const char *arcadeThemeId(ArcadeTheme t);
ArcadeTheme arcadeThemeFromId(const std::string &id);
const char *arcadeCadenceId(ArcadeCadence c);
ArcadeCadence arcadeCadenceFromId(const std::string &id);

// Arcade's Scarlet palette (straight sRGB).
namespace scarlet {
inline Color plumDeep() { return Color::hex("#120b15"); }
inline Color plum() { return Color::hex("#1c1220"); }
inline Color violet() { return Color::hex("#4a3060"); }
inline Color wine() { return Color::hex("#5e1a30"); }
inline Color crimson() { return Color::hex("#b3303f"); }
inline Color rose() { return Color::hex("#e47f86"); }
inline Color gold() { return Color::hex("#f1c27d"); }
} // namespace scarlet

// The surface sliders (Corner Radius 0-200 %, Surface Opacity, Shadow, Blur, Border
// and Glow 0-100 %) as fractions. Settings can also arrive from an imported preset,
// a hand-edited scene collection or obs-websocket, so the value is clamped to the
// slider's range before anything uses it.
constexpr long long kCornerRadiusMaxPercent = 200;
constexpr long long kSurfaceSliderMaxPercent = 100;
constexpr float sliderFraction(long long percent, long long maxPercent)
{
	return static_cast<float>(percent < 0 ? 0 : (percent > maxPercent ? maxPercent : percent)) / 100.0f;
}

} // namespace tonearm
