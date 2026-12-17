// SPDX-License-Identifier: GPL-2.0-or-later
// Apex, Halo, Frequency and Chromatic: identity and fallback, masks, progress
// geometry and the motion that only these presets have.
#include "check.hpp"
#include "rig.hpp"

#include "core/compositor_cpu.hpp"
#include "core/layout.hpp"
#include "core/shapes.hpp"

#include <cmath>
#include <string>

using namespace tonearm;

namespace {

const char *kNew[] = {"apex", "halo", "frequency", "chromatic"};
const LayoutMode kLayouts[] = {LayoutMode::CompactHorizontal, LayoutMode::ExpandedHorizontal, LayoutMode::Square,
			       LayoutMode::Vertical};

LayoutContent full()
{
	LayoutContent c;
	c.hasArtwork = c.hasAlbum = c.hasArtist = c.hasTimeline = true;
	return c;
}

int count(const std::vector<DrawOp> &ops, DrawOp::Kind k)
{
	int n = 0;
	for (const auto &op : ops)
		n += op.kind == k;
	return n;
}

int cutImages(const std::vector<DrawOp> &ops)
{
	int n = 0;
	for (const auto &op : ops)
		if (op.kind == DrawOp::Kind::Image && (op.cuts[0].enabled || op.cuts[1].enabled))
			++n;
	return n;
}

} // namespace

TEST("collection: preset ids are appended, round-trip, and unknown ids fall back")
{
	const auto &list = presetList();
	CHECK(list.size() == 30); // Arcade (test_arcade.cpp) and the twenty studio presets follow these nine
	const char *order[] = {"glass", "minimal", "neon", "editorial", "turntable", "apex", "halo", "frequency", "chromatic"};
	for (size_t i = 0; i < 9 && i < list.size(); ++i)
		CHECK(std::string(list[i].id) == order[i]);
	for (const char *id : kNew) {
		const Style s = makePreset(id, LayoutMode::ExpandedHorizontal);
		CHECK(s.presetId == id);
		CHECK(std::string(compositionId(s.composition)) == id);
		CHECK(compositionFromId(id) == s.composition);
	}
	const Style unknown = makePreset("velocity", LayoutMode::ExpandedHorizontal);
	CHECK(unknown.composition == Composition::Glass);
	CHECK(makePreset("glass", LayoutMode::ExpandedHorizontal).composition == Composition::Glass);
}

TEST("collection: default sizes keep title and artist in every layout")
{
	for (const char *id : kNew)
		for (LayoutMode lm : kLayouts) {
			const Style s = makePreset(id, lm);
			const Layout L = computeLayout(s, full());
			const std::string what = std::string(id) + "/" + layoutId(lm);
			CHECK_MSG(L.title.visible && L.artist.visible, what);
			CHECK_MSG(L.artVisible, what);
		}
}

TEST("presets: default sizes keep the album line at the preset text scale")
{
	// Apex and Chromatic Expanded are designed as two-line cards; every other larger
	// layout shows the album at its own default size.
	for (const PresetInfo &p : presetList())
		for (LayoutMode lm : {LayoutMode::ExpandedHorizontal, LayoutMode::Square, LayoutMode::Vertical}) {
			const std::string id = p.id;
			if (lm == LayoutMode::ExpandedHorizontal && (id == "apex" || id == "chromatic"))
				continue;
			const Layout L = computeLayout(makePreset(id, lm), full());
			const std::string what = id + "/" + layoutId(lm);
			CHECK_MSG(L.title.visible && L.artist.visible && L.album.visible, what);
		}
}

TEST("collection: Apex cover cut and card share one angle family")
{
	for (LayoutMode lm : kLayouts) {
		const Style s = makePreset("apex", lm);
		const Layout L = computeLayout(s, full());
		const std::string what = layoutId(lm);
		CHECK_MSG(L.cardShape.size() == 6, what);
		// Square shows the whole cover in front of the seam, so it has no cut.
		const bool whole = lm == LayoutMode::Square;
		CHECK_MSG(whole ? (!L.artCuts[0].enabled && !L.artCuts[1].enabled) : (L.artCuts[0].enabled && L.artCuts[1].enabled), what);
		// The seam's normal is parallel to the cut, and the chamfer edges are parallel to the seam.
		const Vec2 d{L.seamB.x - L.seamA.x, L.seamB.y - L.seamA.y};
		const float len = std::hypot(d.x, d.y);
		if (!whole)
			CHECK_MSG(std::fabs(L.artCuts[0].nx * d.x + L.artCuts[0].ny * d.y) < 1e-3f * len, what);
		auto parallel = [&](Vec2 a, Vec2 b) {
			const Vec2 e{b.x - a.x, b.y - a.y};
			return std::fabs(e.x * d.y - e.y * d.x) < 0.02f * std::hypot(e.x, e.y) * len;
		};
		CHECK_MSG(parallel(L.cardShape[5], L.cardShape[0]), what + " top-left chamfer");
		CHECK_MSG(parallel(L.cardShape[2], L.cardShape[3]), what + " bottom-right chamfer");
		// The wipe travels perpendicular to the seam.
		CHECK_MSG(std::fabs(L.wipeNormal.x * d.x + L.wipeNormal.y * d.y) < 1e-3f * len, what);
		CHECK_MSG(L.segments >= 4, what);
	}
}

TEST("collection: half-plane masks match between still layers and video cuts")
{
	// The CPU mask (used for still art) and the per-pixel coverage (the video shader's
	// reference) agree everywhere, including the anti-aliased edge.
	const HalfPlane h = halfPlaneThrough({10, 60}, {40, 0}, {0, 30});
	Image img(64, 64);
	fillRoundRect(img, {0, 0, 64, 64}, 0, Paint::solid(Color{1, 1, 1, 1}));
	maskHalfPlanes(img, {0, 0}, &h, 1);
	int worst = 0;
	for (int y = 0; y < 64; ++y)
		for (int x = 0; x < 64; ++x) {
			const int want = static_cast<int>(std::lround(halfPlaneCoverage(h, x + 0.5f, y + 0.5f) * 255));
			worst = std::max(worst, std::abs(want - img.row(y)[x * 4 + 3]));
		}
	CHECK(worst <= 1);
	// Translated planes keep covering the same content.
	const HalfPlane t = translated(h, 7, -3);
	CHECK(std::fabs(halfPlaneCoverage(h, 20, 20) - halfPlaneCoverage(t, 27, 17)) < 1e-5f);
}

TEST("collection: arcs start at 12 o'clock and run clockwise")
{
	// A quarter arc from 12 to 3 o'clock covers the top-right, not the top-left.
	const float q = 3.14159265f * 0.5f;
	CHECK(arcCoverage(50 + 28.28f, 50 - 28.28f, 50, 50, 40, 4, 0, q) > 0.9f);
	CHECK(arcCoverage(50 - 28.28f, 50 - 28.28f, 50, 50, 40, 4, 0, q) < 0.01f);
	CHECK(arcCoverage(50, 10, 50, 50, 40, 4, 0, 0) == 0.0f); // empty sweep draws nothing
	CHECK(arcCoverage(50, 90, 50, 50, 40, 4, 0, 7.0f) > 0.9f); // full ring
}

TEST("collection: Apex segments fill exactly, including the partial one")
{
	Rig r(makePreset("apex", LayoutMode::ExpandedHorizontal));
	r.run(0, 2);
	const Layout &L = r.scene.currentLayers()->layout;
	const int n = L.segments;
	const float sw = (L.progress.w - L.segmentGap * (n - 1)) / n;
	float filled = 0;
	const Color accent = r.scene.currentLayers()->accent;
	for (const auto &op : r.ops)
		if (op.kind == DrawOp::Kind::RoundRect && op.skew != 0 && op.softness == 0 && std::fabs(op.color.r - accent.r) < 0.02f &&
		    std::fabs(op.color.g - accent.g) < 0.02f && op.color.a > 0.9f)
			filled += op.rect.w;
	const double elapsed = 30.0 + 2.0;
	const float expect = static_cast<float>(elapsed / demoDuration(0)) * n * sw;
	CHECK_NEAR(filled, expect, sw * 0.05f);
}

TEST("collection: Apex wipes on track change, crossfades with reduced motion")
{
	Rig r(makePreset("apex", LayoutMode::ExpandedHorizontal));
	r.run(0, 2);
	CHECK(cutImages(r.ops) == 0);
	r.setTrack(1, PlaybackStatus::Playing, 0, 2.0);
	r.run(2.0, 2.25);
	CHECK(cutImages(r.ops) >= 4); // both decks' surface, art and text are cut
	r.run(2.25, 4);
	CHECK(cutImages(r.ops) == 0);

	Style calm = makePreset("apex", LayoutMode::ExpandedHorizontal);
	calm.reducedMotion = true;
	Rig q(calm);
	q.run(0, 2);
	q.setTrack(1, PlaybackStatus::Playing, 0, 2.0);
	q.step(2.0);
	q.step(2.05);
	CHECK(cutImages(q.ops) == 0);
}

TEST("collection: Halo ring shows elapsed time and rests for unknown durations")
{
	Rig r(makePreset("halo", LayoutMode::ExpandedHorizontal));
	r.run(0, 2);
	CHECK(count(r.ops, DrawOp::Kind::Arc) >= 2); // track and fill (plus glow)
	float sweep = 0;
	for (const auto &op : r.ops)
		if (op.kind == DrawOp::Kind::Arc && op.arcSweep < 6.28f && op.softness == 0)
			sweep = op.arcSweep;
	CHECK_NEAR(sweep, 6.2831853f * 32.0f / demoDuration(0), 0.02f);

	r.session.timeline.known = false;
	++r.session.version;
	r.run(2, 3);
	CHECK(count(r.ops, DrawOp::Kind::Arc) == 1); // only the track ring, no invented progress

	// End of track: the fill closes the ring without overshooting.
	Rig e(makePreset("halo", LayoutMode::Square));
	e.setTimeline(PlaybackStatus::Playing, demoDuration(0) + 5, 0, demoDuration(0));
	e.run(0, 2);
	for (const auto &op : e.ops)
		if (op.kind == DrawOp::Kind::Arc)
			CHECK(op.arcSweep <= 6.2831853f + 1e-3f);
}

TEST("collection: Frequency bars rest without audio and follow real levels")
{
	Rig r(makePreset("frequency", LayoutMode::ExpandedHorizontal));
	auto bars = [&] {
		int n = 0;
		for (const auto &op : r.ops)
			n += op.kind == DrawOp::Kind::RoundRect && op.gradient;
		return n;
	};
	r.run(0, 2);
	CHECK(bars() == 0); // no source: nothing moves, no fake bars
	CHECK(!r.scene.animating(2));

	r.spectrum.active = true;
	r.spectrum.db = {-20, -20, -24, -30, -36, -40, -50, -70};
	r.run(2, 3);
	CHECK(bars() >= 6);
	CHECK(r.scene.meter().level(0) > r.scene.meter().level(6));
	CHECK(r.scene.animating(3));

	r.spectrum.active = false; // source removed or silent
	r.run(3, 7);
	CHECK(bars() == 0);
	CHECK(r.scene.meter().resting());
	CHECK(!r.scene.animating(7));

	// Other presets ignore audio entirely.
	Rig h(makePreset("halo", LayoutMode::ExpandedHorizontal));
	h.spectrum.active = true;
	h.spectrum.db.fill(-10);
	h.run(0, 1);
	CHECK(h.scene.meter().resting());
}

TEST("collection: Chromatic sleeves fan out on a track change")
{
	Rig r(makePreset("chromatic", LayoutMode::ExpandedHorizontal));
	r.run(0, 2);
	for (const auto &op : r.ops)
		CHECK(op.rotation == 0.0f);
	r.setTrack(1, PlaybackStatus::Playing, 0, 2.0);
	r.run(2.0, 2.2);
	int turning = 0;
	for (const auto &op : r.ops)
		turning += op.kind == DrawOp::Kind::Image && op.rotation != 0.0f;
	CHECK(turning >= 2);
	r.run(2.2, 4);
	for (const auto &op : r.ops)
		CHECK(op.rotation == 0.0f);
}

TEST("collection: frames render on the CPU reference without leaving the canvas")
{
	for (const char *id : kNew)
		for (LayoutMode lm : kLayouts) {
			Rig r(makePreset(id, lm));
			r.spectrum.active = true;
			r.spectrum.db.fill(-25);
			r.run(0, 1.2);
			Image img(r.style.width, r.style.height);
			executeOnCpu(img, r.ops);
			// Premultiplied output: no channel exceeds alpha.
			bool ok = true;
			for (int y = 0; y < img.height() && ok; ++y)
				for (int x = 0; x < img.width() && ok; ++x) {
					const uint8_t *p = img.row(y) + x * 4;
					ok = p[0] <= p[3] + 1 && p[1] <= p[3] + 1 && p[2] <= p[3] + 1;
				}
			CHECK_MSG(ok, std::string(id) + "/" + layoutId(lm) + ": premultiplied alpha violated");
		}
}

TEST("square: Apex shows the whole cover, uncut")
{
	for (const char *preset : {"apex"}) {
		const Style s = makePreset(preset, LayoutMode::Square);
		const Layout L = computeLayout(s, full());
		const std::string what = preset;
		CHECK_MSG(L.artVisible, what);
		CHECK_MSG(std::fabs(L.art.w - L.art.h) < 0.5f, what + " cover is square, so nothing is cropped");
		CHECK_MSG(!L.artCuts[0].enabled && !L.artCuts[1].enabled, what);
		CHECK_MSG(L.artBleed, what);
		CHECK_MSG(L.art.w >= L.card.w * 0.45f, what + " cover is a hero, not a thumbnail");
		CHECK_MSG(L.art.x >= L.card.x - 0.5f && L.art.y >= L.card.y - 0.5f && L.art.right() <= L.card.right() + 0.5f, what);
		// The text starts below the cover.
		CHECK_MSG(L.textColumn.y >= L.art.bottom(), what);
	}
}
