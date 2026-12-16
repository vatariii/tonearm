// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "raster.hpp"
#include "shapes.hpp"
#include "spectrum.hpp"
#include "waveform.hpp"

#include <memory>
#include <optional>
#include <vector>

namespace tonearm {

// One draw command for the compositor. Images are premultiplied.
struct DrawOp {
	enum class Kind { Image, RoundRect, Video, Arc } kind = Kind::Image;

	// Image
	ImagePtr image;
	uint64_t imageId = 0;
	Rect dst;
	float opacity = 1;
	float rotation = 0;     // radians; GPU rotates cached textures, never re-rasterizes per frame
	Vec2 rotationOrigin{0.5f, 0.5f}; // normalized anchor within the image destination
	bool clip = false;       // restrict to clipRect with soft horizontal edges
	Rect clipRect;
	float fadeLeft = 0, fadeRight = 0;

	// RoundRect (progress bar, glows)
	Rect rect;
	float radius = 0;
	Color color;             // straight alpha
	float softness = 0;      // 0 = crisp anti-aliased edge; > 0 = blurred glow falloff in px

	// Image and Video: up to two straight cuts (slanted artwork edges, wipes). A pixel
	// is kept where every enabled half plane covers it. Not combined with rotation.
	HalfPlane cuts[2];

	// RoundRect: horizontal shear (positive leans the top right) and an optional
	// vertical gradient from `color` at the bottom to `color2` at the top.
	float skew = 0;
	bool gradient = false;
	Color color2;

	// Arc (progress rings): round-capped stroke around `center`. `arcRadius` is the
	// middle of the stroke; angles in radians, clockwise from 12 o'clock. Uses
	// `color` and `softness` like RoundRect.
	Vec2 center;
	float arcRadius = 0, arcThickness = 0, arcStart = 0, arcSweep = 0;

	// Image drawn only together with the video (scrim/stroke over animated artwork);
	// skipped whenever the compositor has no video frame.
	bool needsVideo = false;

	// Video (animated artwork): the host supplies the current frame. `dst` is the
	// artwork box; the frame is center-cropped to fill it ("cover"), masked by a
	// rounded rect of `radius`, clipped to `clipRect`/`clipRadius`, and feathered
	// along one edge. Opacity is in `opacity`; `color` (rgb) is a tint mixed in by
	// `color.a` (used for the paused dim).
	float clipRadius = 0;
	int featherEdge = 0;     // 0 none, 1 right, 2 bottom
	float focusY = 0.5f;     // Video: vertical anchor of the cover crop
	float feather = 0;

	// Image and Video: Arcade's live pixel treatment (core/pixel_art.hpp). With
	// pixelCells > 0 the content is resampled on a pixelCells x pixelCells grid that
	// tiles `pixelRect` exactly; every cell is one flat, area-averaged color, so the
	// enlargement is nearest-neighbour by construction. Applied on the GPU to every
	// displayed frame; `dissolve` keeps only part of the cells (track changes).
	int pixelCells = 0;
	int pixelMode = 0;          // 0 original pixels, 1 pixelated, 2 pixelated + limited palette
	bool pixelDither = false;   // palette mode only
	bool pixelNotch = false;    // cut the four corner cells
	Rect pixelRect;
	float dissolve = -1.0f;     // < 0 off; else cells whose hash is below it are kept
	bool dissolveInvert = false; // keep the complementary cells instead
};

// Moves every position in an op (destination, rects, clip, cuts, arc center).
void translateOp(DrawOp &op, float dx, float dy);

// The host's animated artwork state for the current frame.
struct MotionFrame {
	std::string identity;    // track identity the loaded video belongs to
	bool ready = false;      // a decoded frame of that video is available
};

struct SceneInput {
	ProviderState provider = ProviderState::Starting;
	const MediaSession *session = nullptr; // selected session, may be null
	Clock::time_point now{};
	MotionFrame motion;
	// Frequency preset: band levels of the selected audio source (inactive when none).
	SpectrumFrame spectrum;
	// Oscillo preset: the triggered waveform of the selected audio source (inactive when none).
	WaveFrame wave;
};

struct LayerRequest {
	uint64_t key = 0;
	Style style;
	DisplayContent content;
};

struct TimeRequest {
	uint64_t key = 0;
	Style style;
	std::shared_ptr<const LayerSet> set;
	int elapsed = 0, remaining = 0;
};

// Scene owns presentation state: which content is shown, transitions, visibility,
// marquee and progress animation. It never touches the GPU or the OS; the host
// rasterizes requested layers (on any thread) and executes the draw list.
class Scene {
public:
	explicit Scene(const Style &style);

	void setStyle(const Style &style);
	const Style &style() const { return style_; }

	// Advance with a monotonic time in seconds.
	void update(double t, const SceneInput &in);
	// The host calls this on the first frame OBS shows the source again after it skipped
	// update() while hidden. The next update() catches up without the viewer seeing it:
	// a card that is still current stays put with its progress, platter and dimming
	// brought up to date at once; anything out of date (another track, new settings, a
	// card that should have gone) is dropped, and the current card appears as if new
	// once it is rasterized. The old card never crossfades out on screen.
	void resumeAfterHidden() { resumePending_ = true; }

	// Work the host should perform. Keys change when the request changes.
	std::optional<LayerRequest> layerRequest() const;
	void provideLayers(uint64_t key, std::shared_ptr<LayerSet> set);
	std::optional<TimeRequest> timeRequest() const;
	void provideTimes(uint64_t key, TimeLayers times);

	void buildFrame(double t, std::vector<DrawOp> &out);

	// True while anything is moving; hosts may skip redundant work otherwise.
	bool animating(double t) const;
	bool visible() const { return appear_ > 0.001f || targetVisible_; }

	// Identity of the track whose artwork is shown (empty when none).
	const std::string &shownIdentity() const;
	// Layers currently shown (null before the first raster).
	const std::shared_ptr<const LayerSet> &currentLayers() const { return cur_.layers; }
	// Opacity of the animated artwork over the still cover, 0..1.
	float videoMix() const { return videoMix_; }
	// Frequency preset: the bars as currently displayed.
	const SpectrumMeter &meter() const { return meter_; }

private:
	struct Deck {
		std::shared_ptr<const LayerSet> layers;
		double shownAt = 0;
	};

	enum class TransitionKind { Track, Artwork, Restyle };

	float elementOpacityIn(int element, float p) const;
	float elementOpacityOut(int element, float p) const;
	Vec2 shiftIn(int element, float p) const;
	Vec2 shiftOut(int element, float p) const;
	void emitText(std::vector<DrawOp> &out, const LayerImage &li, double t, const Deck &deck, float opacity, Vec2 shift) const;
	void emitImage(std::vector<DrawOp> &out, const LayerImage &li, float opacity, Vec2 shift, float scale = 1.0f) const;
	void emitVideo(std::vector<DrawOp> &out, const LayerSet &set, float opacity, float scale, Vec2 shift = {}) const;
	Rect transform(const Rect &r) const;
	// A canvas-space half plane mapped like transform(), after an optional scale about
	// `center` and a shift (as applied to the element it cuts).
	HalfPlane screenPlane(const HalfPlane &h, Vec2 center = {}, float scale = 1.0f, Vec2 shift = {}) const;
	// Apex, Halo, Frequency and Chromatic (scene_collection.cpp).
	void buildCollectionFrame(double t, std::vector<DrawOp> &out);
	// Arcade (scene_arcade.cpp).
	void buildArcadeFrame(double t, std::vector<DrawOp> &out);
	// The twenty studio presets (scene_studio.cpp).
	void buildStudioFrame(double t, std::vector<DrawOp> &out);
	void buildCapsuleFrame(double t, std::vector<DrawOp> &out);
	void updateStudio(double t, float dt, const SceneInput &in, bool resuming);
	bool studioAnimating() const;
	// Length of the current transition in seconds (Arcade's track change is shorter).
	double transitionDuration() const;
	void updateCollection(float dt, const SceneInput &in);
	double duration(double baseMs) const;
	uint64_t lastProvidedKey() const;
	uint64_t providedKey_ = 0;

	Style style_;
	uint64_t styleVersion_ = 1;

	// Desired content
	DisplayContent desired_;
	bool hasDesired_ = false;
	uint64_t desiredKey_ = 0;

	// Displayed content
	Deck cur_, prev_;
	double transitionStart_ = -1e9;
	TransitionKind transitionKind_ = TransitionKind::Track;
	TimeLayers times_;
	int wantElapsed_ = -1, wantRemaining_ = -1;

	// Physical turntable animation (no per-frame CPU image generation).
	float recordAngle_ = 0; // platter angle, radians
	float spin_ = 0;        // platter speed, radians per second (eases up and down)
	float armAngle_ = 0;    // arm rotation from rest, radians (critically damped spring)
	float armVelocity_ = 0;
	float armTarget_ = 0;

	// Playback
	PlaybackStatus status_ = PlaybackStatus::Unknown;
	double positionSec_ = 0, durationSec_ = 0;
	bool timelineKnown_ = false;
	float progressShown_ = 0;
	float progressAtSwap_ = 0; // progress of the outgoing track when a transition starts
	double pausedSince_ = -1;

	// Visibility
	bool targetVisible_ = false;
	float appear_ = 0;          // eased presence 0..1
	double appearChangedAt_ = -1e9;
	float appearFrom_ = 0;
	float dim_ = 0;             // paused dimming 0..1

	// Frequency meter (display ballistics run on the render clock)
	SpectrumMeter meter_;
	bool spectrumActive_ = false;

	// Studio presets. Every one of these only drives GPU parameters.
	float capsuleM_ = 0;          // Capsule: 0 resting pill .. 1 open island
	float capsuleV_ = 0;          // Capsule: the morph's velocity (critically damped spring)
	double capsuleOpenUntil_ = -1; // Capsule: stay open until (seconds)
	PlaybackStatus studioLastStatus_ = PlaybackStatus::Unknown;
	float reelAngle_[2] = {0, 0}; // Cassette hubs
	float reelSpin_ = 0;          // 0..1 of full tape speed (eases with play/pause)
	float discAngle_ = 0;         // Jewel disc
	float discSpin_ = 0;
	WaveFrame wave_;              // Oscillo: the trace as displayed (held, bounded cadence)
	double waveAt_ = -1e9;
	float waveLevel_ = 0;         // fades the trace to a flat line when the source goes quiet
	bool waveActive_ = false;

	// Animated artwork
	float videoMix_ = 0;
	std::string videoIdentity_;

	double lastT_ = 0;
	bool resumePending_ = false;
	std::string lastAppId_;
	// Global transform for appear/disappear
	float gOpacity_ = 1, gScale_ = 1, gDy_ = 0;
};

} // namespace tonearm
