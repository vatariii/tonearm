// SPDX-License-Identifier: GPL-2.0-or-later
// Long-title overflow: a title that fits never moves; one that overflows reads through
// once (rest, constant speed, rest on its ending, quiet reset) with a single copy on
// screen, crisp edges where its start or end is in view, and its italic ink intact.
#include "check.hpp"
#include "rig.hpp"

#include "core/image.hpp"
#include "core/layout.hpp"
#include "core/motion.hpp"

#include <cmath>
#include <string>

using namespace tonearm;

namespace {

const char *kAll[] = {"glass", "minimal", "neon", "editorial", "turntable", "apex", "halo", "frequency", "chromatic"};
const LayoutMode kLayouts[] = {LayoutMode::CompactHorizontal, LayoutMode::ExpandedHorizontal, LayoutMode::Square,
			       LayoutMode::Vertical};
const char *kLong = "Please Come Home for Christmas (Bells Will Be Ringing)";

std::vector<const DrawOp *> titleOps(const Rig &r)
{
	std::vector<const DrawOp *> out;
	const auto &L = r.scene.currentLayers();
	if (!L)
		return out;
	for (const auto &op : r.ops)
		if (op.kind == DrawOp::Kind::Image && op.imageId == L->title.id)
			out.push_back(&op);
	return out;
}

} // namespace

TEST("marquee: an overflowing title reads through once with a single copy, then resets")
{
	for (const char *id : kAll) {
		for (LayoutMode lm : kLayouts) {
			Rig r(makePreset(id, lm));
			r.session.track.title = kLong;
			r.step(0);
			r.run(0, 1.0);
			const auto &L = r.scene.currentLayers();
			CHECK(L && L->title.overflow);
			if (!L || !L->title.overflow)
				continue;
			const LayerImage &li = L->title;
			const float pad = li.box.x - li.dst.x; // baked margin left of the advance origin
			// Start: resting at its anchor with a crisp left edge.
			auto ops = titleOps(r);
			CHECK(ops.size() == 1);
			if (ops.size() == 1) {
				CHECK(std::fabs(ops[0]->dst.x - li.dst.x) < 1.0f);
				CHECK(ops[0]->fadeLeft == 0.0f);
				CHECK(ops[0]->fadeRight > 0.0f);
			}
			// Through the whole cycle: never more than one copy, never past either end.
			float minX = 1e9f;
			bool sawEnd = false, sawReset = false;
			for (double t = 1.0; t <= 40.0; t += 1.0 / 30.0) {
				r.step(t);
				ops = titleOps(r);
				CHECK(ops.size() <= 1);
				if (ops.empty())
					continue;
				const DrawOp &op = *ops[0];
				minX = std::min(minX, op.dst.x);
				// The text's ink end, including italic overhang, never stops short of the line's end.
				const float inkEnd = op.dst.x + pad + li.naturalWidth + li.overhang;
				CHECK(inkEnd >= li.box.right() - 1.0f);
				if (std::fabs(inkEnd - li.box.right()) < 1.0f && op.fadeRight == 0.0f && op.opacity > 0.99f)
					sawEnd = true;
				if (sawEnd && op.opacity < 0.5f)
					sawReset = true;
			}
			CHECK(sawEnd);  // the ending is shown fully, with a crisp right edge
			CHECK(sawReset); // and the reset is a fade, not a jump
			CHECK(minX >= li.dst.x - (li.naturalWidth + li.overhang - li.box.w) - 1.0f);
		}
	}
}

TEST("marquee: speed is measured in logical pixels, so long titles do not race")
{
	Style s = makePreset("glass", LayoutMode::ExpandedHorizontal);
	Rig r(s);
	r.session.track.title = std::string(kLong) + " " + kLong; // twice as long
	r.run(0, 1.0);
	const auto &L = r.scene.currentLayers();
	CHECK(L && L->title.overflow);
	// Mid-scroll, sample the speed over half a second.
	r.run(1.0, 4.0);
	const float x0 = titleOps(r)[0]->dst.x;
	r.run(4.0, 4.5);
	const float x1 = titleOps(r)[0]->dst.x;
	const float speed = (x0 - x1) / 0.5f / L->layout.unit;
	CHECK(speed > s.marqueeSpeed * 0.9f && speed < s.marqueeSpeed * 1.3f);
}

TEST("marquee: a title that fits never scrolls and stays at its anchor")
{
	for (const char *id : kAll) {
		for (LayoutMode lm : kLayouts) {
			Rig r(makePreset(id, lm));
			r.session.track.title = "Tree";
			r.run(0, 1.0);
			const auto &L = r.scene.currentLayers();
			CHECK(L && !L->title.overflow);
			const float x = titleOps(r).empty() ? -1 : titleOps(r)[0]->dst.x;
			for (double t = 1.0; t <= 20.0; t += 0.5) {
				r.step(t);
				auto ops = titleOps(r);
				CHECK(ops.size() == 1);
				if (!ops.empty()) {
					CHECK(!ops[0]->clip);
					CHECK(std::fabs(ops[0]->dst.x - x) < 0.01f);
				}
			}
		}
	}
}

TEST("marquee: italic titles keep their overhang inside the baked image")
{
	Style s = makePreset("apex", LayoutMode::ExpandedHorizontal);
	Rig r(s);
	r.session.track.title = "WAVY";
	r.run(0, 1.0);
	const auto &L = r.scene.currentLayers();
	CHECK(L && L->title.overhang > 0);
	if (L) {
		const float pad = L->title.box.x - L->title.dst.x;
		CHECK(pad >= L->title.overhang);
		// The image extends at least `overhang` past the advance width on the right.
		CHECK(L->title.dst.right() >= L->title.box.x + L->title.naturalWidth + L->title.overhang - 0.5f);
	}
}

TEST("collection: Apex segments are whole pixels with identical gutters")
{
	for (LayoutMode lm : kLayouts) {
		const Style s = makePreset("apex", lm);
		LayoutContent c;
		const Layout L = computeLayout(s, c);
		CHECK(L.progressVisible && L.segments > 0);
		const float sw = (L.progress.w - L.segmentGap * (L.segments - 1)) / L.segments;
		CHECK(std::fabs(sw - std::round(sw)) < 1e-3f);
		CHECK(std::fabs(L.segmentGap - std::round(L.segmentGap)) < 1e-3f);
		if (L.elapsed.visible && L.remaining.visible)
			CHECK(std::fabs(L.remaining.rect.right() - L.progress.right()) < 1.0f);
	}
}

TEST("artwork: the default crop anchor reproduces the centered crop exactly")
{
	// A tall source with a distinct value on every row: the crop's first row tells
	// exactly where the window starts.
	Image src(4, 11);
	for (int y = 0; y < src.height(); ++y)
		for (int x = 0; x < src.width(); ++x) {
			uint8_t *p = src.row(y) + x * 4;
			p[0] = p[1] = p[2] = static_cast<uint8_t>(y * 20);
			p[3] = 255;
		}
	// 4x4 window out of 11 rows: the centered crop starts at (11 - 4) / 2 = 3.
	CHECK(coverFit(src, 4, 4).row(0)[0] == 3 * 20);
	CHECK(coverFit(src, 4, 4, 0.0f).row(0)[0] == 0);
	CHECK(coverFit(src, 4, 4, 1.0f).row(0)[0] == 7 * 20);
	// The animated cover uses the same anchor, so the video never jumps against the still.
	const CropRect mid = coverCrop(400, 1100, 4, 4), top = coverCrop(400, 1100, 4, 4, 0.2f);
	CHECK_NEAR(mid.y, 350.0f, 1e-3f);
	CHECK_NEAR(top.y, 140.0f, 1e-3f);
}
