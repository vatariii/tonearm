// SPDX-License-Identifier: GPL-2.0-or-later
// Arcade: registration and ids, layout geometry, the live pixel-art cover (cells,
// notch, palette, alpha, the dissolve) on still and moving frames, the 12 fps cadence
// and the scene's use of all of it. Images here are synthetic; no real covers.
#include "check.hpp"
#include "rig.hpp"

#include "core/compositor_cpu.hpp"
#include "core/layout.hpp"
#include "core/motion.hpp"
#include "core/pixel_art.hpp"
#include "core/pixel_font.hpp"

#include <cmath>
#include <cstring>
#include <memory>
#include <set>
#include <string>

using namespace tonearm;

namespace {

const LayoutMode kLayouts[] = {LayoutMode::CompactHorizontal, LayoutMode::ExpandedHorizontal, LayoutMode::Square,
			       LayoutMode::Vertical};

LayoutContent full()
{
	LayoutContent c;
	c.hasArtwork = c.hasAlbum = c.hasArtist = c.hasTimeline = true;
	return c;
}

bool inside(const Rect &inner, const Rect &outer, float eps = 0.01f)
{
	return inner.x >= outer.x - eps && inner.y >= outer.y - eps && inner.right() <= outer.right() + eps &&
	       inner.bottom() <= outer.bottom() + eps;
}

bool overlaps(const Rect &a, const Rect &b)
{
	return a.x < b.right() - 0.01f && b.x < a.right() - 0.01f && a.y < b.bottom() - 0.01f && b.y < a.bottom() - 0.01f;
}

bool whole(float v)
{
	return std::fabs(v - std::round(v)) < 1e-3f;
}

// Synthetic test card: diagonal bands of saturated color, a soft radial ramp and a
// sharp checker in one corner, so averages, edges and gradients are all exercised.
Image syntheticCover(int size, float phase = 0.0f, bool transparentHalf = false)
{
	Image img(size, size);
	for (int y = 0; y < size; ++y) {
		uint8_t *row = img.row(y);
		for (int x = 0; x < size; ++x) {
			const float u = (x + 0.5f) / size, v = (y + 0.5f) / size;
			float r = 0.5f + 0.5f * std::sin(6.28318f * (u + v + phase));
			float g = 0.5f + 0.5f * std::sin(6.28318f * (u * 1.7f - v + phase * 2.0f) + 2.0f);
			float b = std::clamp(1.2f - 1.6f * std::hypot(u - 0.6f, v - 0.4f), 0.0f, 1.0f);
			if (u < 0.25f && v < 0.25f) {
				const bool on = ((x / 3) + (y / 3)) % 2 == 0;
				r = g = b = on ? 1.0f : 0.0f;
			}
			float a = 1.0f;
			if (transparentHalf && u > 0.5f)
				a = 0.0f;
			row[x * 4 + 0] = static_cast<uint8_t>(std::lround(b * a * 255));
			row[x * 4 + 1] = static_cast<uint8_t>(std::lround(g * a * 255));
			row[x * 4 + 2] = static_cast<uint8_t>(std::lround(r * a * 255));
			row[x * 4 + 3] = static_cast<uint8_t>(std::lround(a * 255));
		}
	}
	return img;
}

DrawOp pixelOp(const Image &src, const Rect &box, int cells, int mode, bool notch = true)
{
	DrawOp op;
	op.kind = DrawOp::Kind::Image;
	op.image = std::make_shared<Image>(src);
	op.dst = box;
	op.pixelCells = cells;
	op.pixelMode = mode;
	op.pixelNotch = notch;
	op.pixelRect = box;
	return op;
}

Image render(int w, int h, const std::vector<DrawOp> &ops, const Image *video = nullptr)
{
	Image target(w, h);
	executeOnCpu(target, ops, video);
	return target;
}

const uint8_t *px(const Image &img, int x, int y)
{
	return img.row(y) + x * 4;
}

bool samePixels(const Image &a, const Image &b)
{
	if (a.width() != b.width() || a.height() != b.height())
		return false;
	for (int y = 0; y < a.height(); ++y)
		if (std::memcmp(a.row(y), b.row(y), static_cast<size_t>(a.width()) * 4) != 0)
			return false;
	return true;
}

// True when every pixel of every cell matches the cell's first pixel.
bool cellsAreFlat(const Image &img, const Rect &box, int cells)
{
	const int cs = static_cast<int>(box.w) / cells;
	for (int cy = 0; cy < cells; ++cy)
		for (int cx = 0; cx < cells; ++cx) {
			const int x0 = static_cast<int>(box.x) + cx * cs, y0 = static_cast<int>(box.y) + cy * cs;
			const uint8_t *ref = px(img, x0, y0);
			for (int y = y0; y < y0 + cs; ++y)
				for (int x = x0; x < x0 + cs; ++x)
					if (std::memcmp(px(img, x, y), ref, 4) != 0)
						return false;
		}
	return true;
}

int countDissolving(const std::vector<DrawOp> &ops, bool *sawInvert = nullptr)
{
	int n = 0;
	for (const auto &op : ops)
		if (op.dissolve >= 0.0f && op.dissolve < 1.0f) {
			++n;
			if (sawInvert && op.dissolveInvert)
				*sawInvert = true;
		}
	return n;
}

} // namespace

// --- Registration ---------------------------------------------------------------

TEST("arcade: registered as the tenth preset, id round-trips, other presets untouched")
{
	const auto &list = presetList();
	CHECK(list.size() == 30);
	CHECK(list.size() > 9 && std::string(list[9].id) == "arcade");
	const Style s = makePreset("arcade", LayoutMode::CompactHorizontal);
	CHECK(s.presetId == "arcade");
	CHECK(s.composition == Composition::Arcade);
	CHECK(std::string(compositionId(s.composition)) == "arcade");
	CHECK(compositionFromId("arcade") == Composition::Arcade);
	// Defaults from the brief.
	CHECK(s.arcadeArt == ArcadeArt::Pixelated);
	CHECK(s.arcadeDetail == ArcadeDetail::Classic);
	CHECK(!s.arcadeDither);
	CHECK(s.arcadeCadence == ArcadeCadence::Native);
	CHECK(s.arcadeTheme == ArcadeTheme::Scarlet);
	CHECK(s.cornerRadius == 0.0f && s.artworkRadius == 0.0f);
	// Global motion defaults are not changed by the preset.
	CHECK(s.artworkMode == makePreset("glass", LayoutMode::CompactHorizontal).artworkMode);
	CHECK(s.artworkMode == ArtworkMode::Static);
	for (const auto &p : list) {
		if (!std::strcmp(p.id, "arcade"))
			continue;
		for (LayoutMode m : kLayouts) {
			const Style o = makePreset(p.id, m);
			CHECK(o.composition != Composition::Arcade);
			CHECK(computeLayout(o, full()).pixelCells == 0);
		}
	}
}

TEST("arcade: setting ids round-trip and unknown values fall back to the defaults")
{
	for (ArcadeArt a : {ArcadeArt::Original, ArcadeArt::Pixelated, ArcadeArt::Palette})
		CHECK(arcadeArtFromId(arcadeArtId(a)) == a);
	for (ArcadeDetail d : {ArcadeDetail::Fine, ArcadeDetail::Classic, ArcadeDetail::Chunky})
		CHECK(arcadeDetailFromId(arcadeDetailId(d)) == d);
	for (ArcadeTheme t : {ArcadeTheme::Scarlet, ArcadeTheme::Album, ArcadeTheme::Custom})
		CHECK(arcadeThemeFromId(arcadeThemeId(t)) == t);
	for (ArcadeCadence c : {ArcadeCadence::Native, ArcadeCadence::Retro12})
		CHECK(arcadeCadenceFromId(arcadeCadenceId(c)) == c);
	CHECK(std::string(arcadeCadenceId(ArcadeCadence::Retro12)) == "12fps");
	CHECK(arcadeArtFromId("") == ArcadeArt::Pixelated);
	CHECK(arcadeArtFromId("vaporwave") == ArcadeArt::Pixelated);
	CHECK(arcadeDetailFromId("huge") == ArcadeDetail::Classic);
	CHECK(arcadeThemeFromId("neon") == ArcadeTheme::Scarlet);
	CHECK(arcadeCadenceFromId("24fps") == ArcadeCadence::Native);
}

// --- Layout ---------------------------------------------------------------------

TEST("arcade: cell size targets 96/64/40 cells, never under 2 px, Chunky always coarser")
{
	CHECK(pixelart::cellPx(ArcadeDetail::Classic, 640) == 10);  // 64 cells
	CHECK(pixelart::cellPx(ArcadeDetail::Fine, 640) == 7);      // ~91 cells
	CHECK(pixelart::cellPx(ArcadeDetail::Chunky, 640) == 16);   // 40 cells
	for (float side = 8; side <= 2000; side += 7) {
		const int f = pixelart::cellPx(ArcadeDetail::Fine, side);
		const int c = pixelart::cellPx(ArcadeDetail::Classic, side);
		const int k = pixelart::cellPx(ArcadeDetail::Chunky, side);
		CHECK(f >= 2 && c >= 2 && k >= 3);
		CHECK(f <= c && c < k);
	}
	// Small covers: Fine and Classic resolve to the same 2 px cells (documented).
	CHECK(pixelart::cellPx(ArcadeDetail::Fine, 68) == pixelart::cellPx(ArcadeDetail::Classic, 68));
}

TEST("arcade: every layout places a square, cell-exact cover and keeps text and progress apart")
{
	struct Size {
		int w, h;
	};
	for (LayoutMode m : kLayouts) {
		const Style base = makePreset("arcade", m);
		const Size sizes[] = {{base.width, base.height},
				      {base.width / 2, base.height / 2},                 // small
				      {std::max(160, base.width * 3 / 5), base.height}}; // narrow
		for (const Size &sz : sizes)
			for (ArcadeDetail d : {ArcadeDetail::Fine, ArcadeDetail::Classic, ArcadeDetail::Chunky}) {
				Style s = base;
				s.width = sz.w;
				s.height = sz.h;
				s.arcadeDetail = d;
				const Layout L = computeLayout(s, full());
				const std::string at = std::string(layoutId(m)) + " " + std::to_string(sz.w) + "x" + std::to_string(sz.h);
				CHECK_MSG(L.pixelCells >= 8, at);
				CHECK_MSG(std::fabs(L.art.w - L.art.h) < 0.01f, at);
				const float cell = L.art.w / L.pixelCells;
				CHECK_MSG(whole(cell) && cell >= 2.0f, at);
				CHECK_MSG(whole(L.art.x) && whole(L.art.y) && whole(L.art.w), at);
				CHECK_MSG(inside(L.art, L.card), at);
				CHECK_MSG(L.cardRadius == 0.0f, at);
				for (const TextBox *tb : {&L.title, &L.artist, &L.album, &L.elapsed, &L.remaining})
					if (tb->visible) {
						CHECK_MSG(inside(tb->rect, L.card, 1.0f), at);
						CHECK_MSG(!overlaps(tb->rect, L.art), at);
					}
				CHECK_MSG(L.title.visible, at);
				if (L.progressVisible) {
					CHECK_MSG(inside(L.progress, L.card), at);
					CHECK_MSG(!overlaps(L.progress, L.art), at);
					CHECK_MSG(L.progress.y >= L.title.rect.bottom() - 0.01f, at);
					CHECK_MSG(L.segments >= 6, at);
				}
			}
	}
	// Compact keeps to two lines; Expanded adds the time readout.
	const Layout c = computeLayout(makePreset("arcade", LayoutMode::CompactHorizontal), full());
	CHECK(!c.album.visible && !c.elapsed.visible);
	const Layout e = computeLayout(makePreset("arcade", LayoutMode::ExpandedHorizontal), full());
	CHECK(e.elapsed.visible && e.remaining.visible);
	// Missing art: no cells, the text still has its room.
	LayoutContent noArt = full();
	noArt.hasArtwork = false;
	for (LayoutMode m : kLayouts) {
		const Layout L = computeLayout(makePreset("arcade", m), noArt);
		CHECK(L.title.visible);
		CHECK(inside(L.title.rect, L.card, 1.0f));
	}
}

// --- Pixel treatment --------------------------------------------------------------

TEST("arcade: pixelation is deterministic, flat per cell and notched at the corners")
{
	const Image cover = syntheticCover(256);
	const Rect box{10, 6, 128, 128}; // 32 cells of 4 px
	for (int mode : {1, 2}) {
		const Image a = render(150, 140, {pixelOp(cover, box, 32, mode)});
		const Image b = render(150, 140, {pixelOp(cover, box, 32, mode)});
		CHECK(samePixels(a, b));
		CHECK(cellsAreFlat(a, box, 32));
		// The four corner cells are cut; their neighbours are drawn.
		for (auto [cx, cy] : {std::pair{0, 0}, {31, 0}, {0, 31}, {31, 31}}) {
			CHECK(px(a, 10 + cx * 4 + 1, 6 + cy * 4 + 1)[3] == 0);
		}
		CHECK(px(a, 10 + 1 * 4 + 1, 6 + 1)[3] == 255);
		CHECK(px(a, 10 + 1, 6 + 1 * 4 + 1)[3] == 255);
	}
	// Original: unchanged pixels (1:1), only the corners cut.
	const Image o = render(150, 140, {pixelOp(syntheticCover(128), box, 32, 0)});
	CHECK(!cellsAreFlat(o, box, 32));
	CHECK(px(o, 11, 7)[3] == 0);
	// A cell's color is the area average, not a single sample: a fine checker cell
	// becomes mid grey instead of black or white.
	const Image p = render(150, 140, {pixelOp(cover, box, 32, 1)});
	const uint8_t *c = px(p, 10 + 3 * 4 + 1, 6 + 3 * 4 + 1); // inside the checker corner
	CHECK(c[2] > 60 && c[2] < 200);
}

TEST("arcade: the limited palette uses eight levels per channel, alpha is preserved")
{
	const Image cover = syntheticCover(256);
	const Rect box{0, 0, 128, 128};
	for (bool dither : {false, true}) {
		DrawOp op = pixelOp(cover, box, 32, 2);
		op.pixelDither = dither;
		const Image img = render(128, 128, {op});
		std::set<int> levels;
		bool onPalette = true;
		for (int y = 1; y < 128; y += 4)
			for (int x = 1; x < 128; x += 4) {
				const uint8_t *q = px(img, x, y);
				if (q[3] != 255)
					continue;
				for (int k = 0; k < 3; ++k) {
					const float lv = q[k] / 255.0f * 7.0f;
					onPalette &= std::fabs(lv - std::round(lv)) < 0.03f;
					levels.insert(static_cast<int>(std::lround(lv)));
				}
			}
		CHECK(onPalette);
		CHECK(levels.size() >= 5 && levels.size() <= 8);
	}
	// Transparent half of a cover stays transparent; the opaque half stays opaque.
	const Image half = render(128, 128, {pixelOp(syntheticCover(256, 0, true), box, 32, 2)});
	CHECK(px(half, 100, 60)[3] == 0);
	CHECK(px(half, 20, 60)[3] == 255);
	// No grid: the op draws exactly as before (no pixel path).
	DrawOp plain = pixelOp(syntheticCover(128), box, 0, 1);
	const Image a = render(128, 128, {plain});
	DrawOp ref;
	ref.image = plain.image;
	ref.dst = box;
	CHECK(samePixels(a, render(128, 128, {ref})));
}

TEST("arcade: GPU hash formula (float mod 257) matches the CPU's integer hash")
{
	auto mod257 = [](float x) {
		float m = x - 257.0f * std::floor(x / 257.0f);
		if (m >= 257.0f)
			m -= 257.0f;
		if (m < 0.0f)
			m += 257.0f;
		return m;
	};
	bool same = true;
	for (int cy = 0; cy < 256; ++cy)
		for (int cx = 0; cx < 256; ++cx) {
			const float x = static_cast<float>(cx), y = static_cast<float>(cy);
			const float a = mod257(x * 73.0f + y * 151.0f + 17.0f);
			const float b = mod257(a * a + x * 19.0f + y * 41.0f + 3.0f);
			same &= (b + 0.5f) / 257.0f == pixelart::cellHash(cx, cy);
		}
	CHECK(same);
	// The hash spreads cells evenly: about half pass a 0.5 threshold.
	int below = 0;
	for (int cy = 0; cy < 64; ++cy)
		for (int cx = 0; cx < 64; ++cx)
			below += pixelart::cellHash(cx, cy) < 0.5f;
	CHECK(below > 64 * 64 * 0.45 && below < 64 * 64 * 0.55);
}

TEST("arcade: the dissolve shows every cell exactly once and only ever adds incoming cells")
{
	pixelart::Grid in, out;
	in.rect = out.rect = {0, 0, 64, 64};
	in.cells = out.cells = 32;
	out.invert = true;
	for (float d : {0.0f, 0.13f, 0.5f, 0.77f, 1.0f}) {
		in.dissolve = out.dissolve = d;
		bool exactlyOne = true;
		for (int cy = 0; cy < 32; ++cy)
			for (int cx = 0; cx < 32; ++cx)
				exactlyOne &= (pixelart::cellMask(in, cx, cy) + pixelart::cellMask(out, cx, cy)) == 1.0f;
		CHECK(exactlyOne);
	}
	pixelart::Grid early = in, late = in;
	early.dissolve = 0.3f;
	late.dissolve = 0.6f;
	bool monotonic = true;
	for (int cy = 0; cy < 32; ++cy)
		for (int cx = 0; cx < 32; ++cx)
			monotonic &= pixelart::cellMask(early, cx, cy) <= pixelart::cellMask(late, cx, cy);
	CHECK(monotonic);
}

TEST("arcade: moving video gets the same cells; a change touches only nearby cells")
{
	// Two synthetic frames, identical except for a small moving square.
	auto frame = [](int sx) {
		Image f = syntheticCover(384);
		for (int y = 40; y < 80; ++y)
			for (int x = sx; x < sx + 40; ++x) {
				uint8_t *p = f.row(y) + x * 4;
				p[0] = 255, p[1] = 255, p[2] = 255, p[3] = 255;
			}
		return f;
	};
	const Image f0 = frame(40), f1 = frame(60);
	const Rect box{0, 0, 128, 128}; // 32 cells of 4 px; 384 px frame = 3 texels per screen px
	DrawOp v;
	v.kind = DrawOp::Kind::Video;
	v.dst = box;
	v.pixelCells = 32;
	v.pixelMode = 1;
	v.pixelNotch = true;
	v.pixelRect = box;
	v.color = Color{0, 0, 0, 0}; // no pause tint
	const Image a0 = render(128, 128, {v}, &f0);
	const Image a0b = render(128, 128, {v}, &f0);
	const Image a1 = render(128, 128, {v}, &f1);
	CHECK(samePixels(a0, a0b)); // temporal stability: same frame, same output
	CHECK(cellsAreFlat(a0, box, 32));
	CHECK(cellsAreFlat(a1, box, 32));
	// The square spans frame x 40..100 -> screen 13..34, y 13..27. Cells away from it
	// are bit-identical between the frames.
	int changedFar = 0, changedNear = 0;
	for (int cy = 0; cy < 32; ++cy)
		for (int cx = 0; cx < 32; ++cx) {
			const bool differs = std::memcmp(px(a0, cx * 4 + 1, cy * 4 + 1), px(a1, cx * 4 + 1, cy * 4 + 1), 4) != 0;
			const bool near = cx >= 2 && cx <= 9 && cy >= 2 && cy <= 7;
			(near ? changedNear : changedFar) += differs;
		}
	CHECK(changedFar == 0);
	CHECK(changedNear > 0);
	// Still and video share the treatment: a still of the same frame (already at the
	// crop) gives the same cell colors to within rounding.
	const Image still = render(128, 128, {pixelOp(f0, box, 32, 1)});
	int maxDiff = 0;
	for (int cy = 1; cy < 31; ++cy)
		for (int cx = 1; cx < 31; ++cx)
			for (int k = 0; k < 4; ++k)
				maxDiff = std::max(maxDiff, std::abs(px(still, cx * 4 + 1, cy * 4 + 1)[k] - px(a0, cx * 4 + 1, cy * 4 + 1)[k]));
	CHECK(maxDiff <= 1);
}

TEST("arcade: area taps follow texture density and stay bounded")
{
	CHECK(pixelart::taps(1.0f) == 1);
	CHECK(pixelart::taps(2.0f) == 1);
	CHECK(pixelart::taps(4.0f) == 2);
	CHECK(pixelart::taps(12.0f) == 6);
	CHECK(pixelart::taps(100.0f) == pixelart::kMaxTaps);
}

// --- Cadence ----------------------------------------------------------------------

TEST("arcade: 12 fps cadence holds frames on a fixed grid regardless of display rate")
{
	for (double hz : {30.0, 60.0, 144.0}) {
		double last = -1;
		int captures = 0;
		for (int i = 0; i < static_cast<int>(hz * 2); ++i) { // two seconds
			const double t = 10.0 + i / hz;
			if (motionCadenceDue(t, last, 12.0)) {
				last = t;
				++captures;
			}
		}
		CHECK_MSG(captures >= 24 && captures <= 25, std::to_string(hz) + " Hz: " + std::to_string(captures));
	}
	CHECK(motionCadenceDue(5.0, -1.0, 12.0)); // first frame
	CHECK(motionCadenceDue(5.0, 6.0, 12.0));  // clock went back (new video)
	CHECK(motionCadenceDue(5.0, 4.99, 0.0));  // native
	CHECK(!motionCadenceDue(1.0 / 12.0 * 3 + 0.01, 1.0 / 12.0 * 3 + 0.001, 12.0));
}

// --- Scene ------------------------------------------------------------------------

TEST("arcade: the scene draws still and animated covers on one grid with the chosen mode")
{
	for (ArcadeArt art : {ArcadeArt::Original, ArcadeArt::Pixelated, ArcadeArt::Palette}) {
		Style s = makePreset("arcade", LayoutMode::ExpandedHorizontal);
		s.artworkMode = ArtworkMode::AnimatedWhenAvailable;
		s.arcadeArt = art;
		s.arcadeDither = true;
		Rig r(s);
		r.run(0, 1);
		r.motion = {r.session.track.identity(), true};
		r.run(1, 2.5);
		const auto set = r.scene.currentLayers();
		CHECK(set && set->layout.pixelCells > 0);
		const int mode = art == ArcadeArt::Original ? 0 : art == ArcadeArt::Pixelated ? 1 : 2;
		int stills = 0, videos = 0;
		for (const auto &op : r.ops) {
			if (op.kind == DrawOp::Kind::Image && op.imageId == set->art.id) {
				++stills;
				CHECK(op.pixelCells == set->layout.pixelCells && op.pixelMode == mode && op.pixelNotch);
				CHECK(op.pixelDither == (mode == 2));
				CHECK(std::fabs(op.pixelRect.w - set->layout.art.w) < 0.01f);
			}
			if (op.kind == DrawOp::Kind::Video) {
				++videos;
				CHECK(op.pixelCells == set->layout.pixelCells && op.pixelMode == mode);
				CHECK(std::fabs(op.pixelRect.x - set->layout.art.x) < 0.01f);
			}
		}
		CHECK(stills == 1);
		CHECK(videos == 1);
		// No overlay copy of the art is drawn over the video for Arcade.
		CHECK(!set->artOverlay.image);
	}
}

TEST("arcade: a track change is a short cell dissolve; Reduce motion makes it a plain fade")
{
	for (bool calm : {false, true}) {
		Style s = makePreset("arcade", LayoutMode::CompactHorizontal);
		s.reducedMotion = calm;
		Rig r(s);
		r.run(0, 1);
		r.setTrack(1, PlaybackStatus::Playing, 0, 1.0);
		int framesDissolving = 0;
		bool sawInvert = false;
		double lastDissolve = -1;
		for (double t = 1.0; t <= 2.0; t += 1.0 / 60.0) {
			r.step(t);
			if (countDissolving(r.ops, &sawInvert) > 0) {
				++framesDissolving;
				lastDissolve = t;
			}
		}
		if (calm) {
			CHECK(framesDissolving == 0);
		} else {
			CHECK(framesDissolving >= 6);
			CHECK(sawInvert);
			// 150-350 ms: the dissolve is over well within the transition.
			CHECK(lastDissolve > 1.0 && lastDissolve < 1.0 + 0.36);
		}
		// Settled: the new cover is fully drawn, no dissolve, one art op.
		const auto set = r.scene.currentLayers();
		int arts = 0;
		for (const auto &op : r.ops)
			if (op.kind == DrawOp::Kind::Image && op.imageId == set->art.id) {
				++arts;
				CHECK(op.dissolve < 0.0f || op.dissolve >= 1.0f);
				CHECK(op.opacity > 0.99f);
			}
		CHECK(arts == 1);
	}
}

TEST("arcade: progress lamps follow real playback, pause dims, and nothing is drawn sub-pixel")
{
	Style s = makePreset("arcade", LayoutMode::ExpandedHorizontal);
	Rig r(s);
	r.setTimeline(PlaybackStatus::Playing, 30, 0, 120); // 25%
	r.run(0, 1.2);
	const auto set = r.scene.currentLayers();
	const Layout &L = set->layout;
	auto lamps = [&](float &litWidth) {
		int n = 0;
		litWidth = 0;
		for (const auto &op : r.ops)
			if (op.kind == DrawOp::Kind::RoundRect && op.softness == 0.0f && op.rect.y >= L.progress.y - 0.01f &&
			    op.rect.bottom() <= L.progress.bottom() + 0.01f) {
				++n;
				CHECK(op.radius == 0.0f);
				CHECK(whole(op.rect.w));
				if (op.color.a > 0.85f)
					litWidth += op.rect.w;
			}
		return n;
	};
	float lit25 = 0;
	CHECK(lamps(lit25) >= L.segments);
	r.setTimeline(PlaybackStatus::Playing, 90, 1.2, 120); // 75%
	r.run(1.2, 3.0);
	float lit75 = 0;
	lamps(lit75);
	CHECK(lit75 > lit25 * 2.0f);
	// Pause: lamps and cover dim, the position holds.
	r.setTimeline(PlaybackStatus::Paused, 92, 3.0, 120);
	r.run(3.0, 5.0);
	float art = 1;
	for (const auto &op : r.ops)
		if (op.kind == DrawOp::Kind::Image && op.imageId == set->art.id)
			art = op.opacity;
	CHECK(art < 0.9f);
}

TEST("arcade: the pixel numerals render whole-pixel glyphs and cover the clock characters")
{
	CHECK(pixelfont::supports("12:34"));
	CHECK(pixelfont::supports("\xE2\x88\x92" "3:07"));
	CHECK(!pixelfont::supports("3:07 left"));
	CHECK(pixelfont::textWidth("0", 2) == 10);
	CHECK(pixelfont::textWidth("00:00", 1) == 5 * 4 + 1 + 4);
	// Digits share one width, so a running clock never shifts.
	for (char d = '0'; d <= '9'; ++d)
		CHECK(pixelfont::textWidth(std::string(1, d), 3) == 15);
	const Image g = pixelfont::render("8", 2, Color{1, 1, 1, 1}, Color{0, 0, 0, 0.5f});
	CHECK(g.width() == 12 && g.height() == pixelfont::lineHeight(2));
	bool binary = true; // every pixel is clear, shadow or lit: no anti-aliasing
	for (int y = 0; y < g.height(); ++y)
		for (int x = 0; x < g.width(); ++x) {
			const int a = g.row(y)[x * 4 + 3];
			binary &= a == 0 || a == 255 || a == 128;
		}
	CHECK(binary);
	// Expanded draws its times with the pixel face (images, not per-frame text).
	Rig r(makePreset("arcade", LayoutMode::ExpandedHorizontal));
	r.run(0, 1);
	const auto set = r.scene.currentLayers();
	CHECK(set->layout.elapsed.visible);
}
