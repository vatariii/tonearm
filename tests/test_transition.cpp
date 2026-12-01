// SPDX-License-Identifier: GPL-2.0-or-later
// Settings changes on screen: a layout change never draws the old deck into the new
// canvas, a restyle never leaves an opaque card edge to pop off, and once a transition
// has finished nothing from the previous deck is drawn.
#include "check.hpp"
#include "rig.hpp"

#include "core/layout.hpp"

#include <vector>

using namespace tonearm;

namespace {

const char *kPresets[] = {"glass", "minimal", "neon", "editorial", "turntable", "apex", "halo", "frequency", "chromatic"};
const LayoutMode kLayouts[] = {LayoutMode::CompactHorizontal, LayoutMode::ExpandedHorizontal, LayoutMode::Square,
			       LayoutMode::Vertical};

std::vector<uint64_t> deckIds(const LayerSet &s)
{
	std::vector<uint64_t> ids;
	for (const LayerImage *li : {&s.surface, &s.glowRing, &s.art, &s.platter, &s.record, &s.sheen, &s.arm, &s.seam, &s.sleeves[0],
				     &s.sleeves[1], &s.artOverlay, &s.title, &s.artist, &s.album, &s.source})
		if (li->valid())
			ids.push_back(li->id);
	return ids;
}

bool drawsAny(const Rig &r, const std::vector<uint64_t> &ids)
{
	for (const auto &op : r.ops)
		if (op.kind == DrawOp::Kind::Image)
			for (uint64_t id : ids)
				if (op.imageId == id)
					return true;
	return false;
}

const DrawOp *find(const Rig &r, uint64_t id)
{
	for (const auto &op : r.ops)
		if (op.kind == DrawOp::Kind::Image && op.imageId == id)
			return &op;
	return nullptr;
}

} // namespace

TEST("transition: a layout change swaps decks at once instead of cropping the old one")
{
	for (const char *preset : kPresets) {
		for (int i = 0; i < 4; ++i) {
			const LayoutMode from = kLayouts[i], to = kLayouts[(i + 1) % 4];
			Rig r(makePreset(preset, from));
			r.run(0, 1.5);
			const auto old = r.scene.currentLayers();
			CHECK(old != nullptr);
			const Style next = makePreset(preset, to);
			CHECK(next.width != old->layout.width || next.height != old->layout.height);
			r.scene.setStyle(next);
			r.step(1.5 + 1.0 / 60.0); // the rig rasterizes synchronously: the new deck is in
			const auto now = r.scene.currentLayers();
			CHECK(now && now != old && now->layout.width == next.width && now->layout.height == next.height);
			CHECK_MSG(!drawsAny(r, deckIds(*old)), preset);
		}
	}
}

TEST("transition: a restyle fades a differently shaped card out and leaves nothing behind")
{
	for (LayoutMode lm : kLayouts) {
		for (int i = 0; i < 9; ++i) {
			const char *from = kPresets[i], *to = kPresets[(i + 1) % 9];
			Rig r(makePreset(from, lm));
			r.run(0, 1.5);
			const auto old = r.scene.currentLayers();
			r.scene.setStyle(makePreset(to, lm));
			r.step(1.5 + 1.0 / 60.0);
			const auto now = r.scene.currentLayers();
			CHECK(now && now != old);
			if (old->layout.width == now->layout.width && old->layout.height == now->layout.height &&
			    !sameSurfaceGeometry(old->layout, now->layout)) {
				r.run(1.5 + 2.0 / 60.0, 1.62);
				const DrawOp *s = find(r, old->surface.id);
				CHECK_MSG(s == nullptr || s->opacity < 0.999f, from);
			}
			r.run(1.62, 4.0);
			CHECK_MSG(!drawsAny(r, deckIds(*old)), to);
		}
	}
}
