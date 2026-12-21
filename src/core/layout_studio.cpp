// SPDX-License-Identifier: GPL-2.0-or-later
// Layouts for the studio collection: Capsule, Mosaic, Aura, Gallery, Index, Column,
// Cassette, Jewel, Radio, Terminal, Broadcast, Metro, Paper, Kinetic, Oscillo, Duotone,
// Parallax, Cutout, Cinema and Ticket. Each preset designs its four layouts on its own;
// they share only text stacking, the progress row and a few placement helpers.
//
// Rules every layout keeps: the cover stays square and whole; a hidden element (cover,
// album, times, progress) gives its room back instead of leaving a hole; text drops
// album, then player name, then artist before it would shrink.
#include "layout_internal.hpp"

#include <algorithm>
#include <cmath>

namespace tonearm {

using namespace tokens;
using namespace lay;

namespace {

float R(float v)
{
	return std::round(v);
}

void fitText(const Style &s, LayoutContent &c, float u, float room)
{
	if (s.showAlbum && c.hasAlbum && textBlockHeight(s, c, u) > room + 0.5f)
		c.hasAlbum = false;
	if (s.showSourceApp && c.hasSource && textBlockHeight(s, c, u) > room + 0.5f)
		c.hasSource = false;
	if (c.hasArtist && textBlockHeight(s, c, u) > room + 0.5f)
		c.hasArtist = false;
}

bool hasProgress(const Style &s, const LayoutContent &c)
{
	return s.showProgress && c.hasTimeline;
}

// Height of the progress row: bar alone, bar with times beside it, or times under it.
float rowH(const Style &s, const LayoutContent &c, float u, bool beside)
{
	if (!hasProgress(s, c))
		return 0;
	const float ph = std::max(1.0f, R(s.progressHeight * u));
	if (!showTimes(s, c))
		return ph;
	const float th = lineHeightFor(scaled(s.timeFont, u));
	if (beside || s.times != TimeDisplay::Both)
		return std::max(th, ph);
	return th + R(space2 * u) - 1 + ph;
}

// The shared progress row, remaining time flush with the end of the bar.
void progressRow(Layout &L, const Style &s, const LayoutContent &c, float x, float bottom, float w, bool beside)
{
	placeProgress(L, s, c, x, bottom, w, beside);
	if (L.remaining.visible && (!L.elapsed.visible || L.remaining.rect.x > L.elapsed.rect.x)) {
		L.remaining.align = TextAlign::Right;
		if (!beside && L.elapsed.visible)
			L.remaining.rect = {x + w * 0.5f, L.remaining.rect.y, w * 0.5f, L.remaining.rect.h};
		else if (!L.elapsed.visible && s.times == TimeDisplay::Remaining)
			L.remaining.rect.x = x + w - L.remaining.rect.w;
	}
}

// Text block plus progress row inside `a`, aligned vertically by `v` (0 top, 0.5 center,
// 1 bottom). Returns the bottom of the group.
float group(Layout &L, const Style &s, LayoutContent &c, const Rect &a, TextAlign al, float v, float gap, bool beside, bool artistFirst = false)
{
	const float u = L.unit;
	const float ph = rowH(s, c, u, beside);
	fitText(s, c, u, a.h - (ph > 0 ? ph + gap : 0));
	const float tb = textBlockHeight(s, c, u);
	const float total = tb + (ph > 0 ? gap + ph : 0);
	const float y = total >= a.h ? a.y : a.y + R((a.h - total) * v);
	const float bottom = stackText(L, s, c, a.x, y, a.w, al, artistFirst);
	if (ph > 0)
		progressRow(L, s, c, a.x, bottom + gap + ph, a.w, beside);
	L.textColumn = {a.x, y, a.w, total};
	return y + total;
}

// Text block alone (no progress row).
float textOnly(Layout &L, const Style &s, LayoutContent &c, const Rect &a, TextAlign al, float v)
{
	const float u = L.unit;
	fitText(s, c, u, a.h);
	const float tb = textBlockHeight(s, c, u);
	const float y = tb >= a.h ? a.y : a.y + R((a.h - tb) * v);
	const float bottom = stackText(L, s, c, a.x, y, a.w, al, false);
	L.textColumn = {a.x, y, a.w, bottom - y};
	return bottom;
}

void setArt(Layout &L, const Rect &r, float radius)
{
	L.artVisible = true;
	L.artPlacement = ArtPlacement::Inset;
	L.art = {R(r.x), R(r.y), std::max(1.0f, R(r.w)), std::max(1.0f, R(r.h))};
	L.artRadius = std::min(radius, L.art.w * 0.5f);
}

Rect square(float x, float y, float side)
{
	return {R(x), R(y), R(side), R(side)};
}

float artR(const Style &s, float u, float side)
{
	return std::min(R(s.artworkRadius * u), side * 0.5f);
}

void addPanel(Layout &L, const Rect &r, float radius, int role)
{
	Layout::Panel p;
	p.rect = {R(r.x), R(r.y), R(r.w), R(r.h)};
	p.radius = radius;
	p.role = role;
	L.panels.push_back(p);
}

void rule(Layout &L, float x, float y, float w)
{
	addPanel(L, {x, y, w, std::max(1.0f, R(L.unit))}, 0, 9);
}

// Time labels in one row: elapsed at x, remaining ending at x + w.
void timesRow(Layout &L, const Style &s, const LayoutContent &c, float x, float y, float w)
{
	if (!showTimes(s, c))
		return;
	const FontSpec tf = scaled(s.timeFont, L.unit);
	const float tw = R(tf.sizePx * 3.6f);
	L.elapsed = box(x, y, tw, tf, TextAlign::Left);
	L.remaining = box(x + w - tw, y, tw, tf, TextAlign::Right);
	L.elapsed.visible = s.times == TimeDisplay::Elapsed || s.times == TimeDisplay::Both;
	L.remaining.visible = s.times == TimeDisplay::Remaining || s.times == TimeDisplay::Both;
}

// A printed field label (Index, Terminal), named by the rasterizer.
void label(Layout &L, Layout::Field f, float x, float y, float w, const FontSpec &font, TextAlign al = TextAlign::Left)
{
	Layout::Label lb;
	lb.box = box(x, y, w, font, al);
	lb.field = f;
	L.labels.push_back(lb);
}

// The labels' face: the preset's time face, small; uppercase and spaced when `upper`.
FontSpec labelFont(const Style &s, float u, bool upper, float size)
{
	FontSpec f = scaled(s.timeFont, u);
	f.sizePx = std::max(6.0f, std::round(size * u * 2.0f) / 2.0f);
	f.uppercase = upper;
	f.tabularNumbers = false;
	f.trackingEm = upper ? 0.1f : 0.0f;
	return f;
}

// A time label at an explicit place (layouts that do not use the shared progress row).
void timeAt(Layout &L, bool elapsed, float x, float y, float w, const FontSpec &f, TextAlign al)
{
	TextBox &b = elapsed ? L.elapsed : L.remaining;
	b = box(x, y, w, f, al);
}

float timeH(const Style &s, const LayoutContent &c, float u)
{
	return showTimes(s, c) ? lineHeightFor(scaled(s.timeFont, u)) : 0.0f;
}

// Shortens the bar to `w`; a time row under the bar keeps its remaining time flush with
// the bar's new end.
void trimProgress(Layout &L, float w)
{
	if (!L.progressVisible || w >= L.progress.w)
		return;
	L.progress.w = R(w);
	if (L.remaining.visible && L.remaining.rect.y > L.progress.y)
		L.remaining.rect.x = L.progress.right() - L.remaining.rect.w;
}

void plainBar(Layout &L, const Style &s, const LayoutContent &c, float x, float y, float w)
{
	if (!hasProgress(s, c))
		return;
	const float ph = std::max(1.0f, R(s.progressHeight * L.unit));
	L.progressVisible = true;
	L.progressRadius = ph * 0.5f;
	L.progress = {R(x), R(y), R(w), ph};
}

// ---------------------------------------------------------------------------
// Capsule: the open island is `card`; the resting pill sits inside it.

void layoutCapsule(Layout &L, const Style &s, LayoutContent &c)
{
	const float u = L.unit;
	const Rect C = L.card;
	const bool art = s.showArtwork && c.hasArtwork;
	const FontSpec tf = scaled(s.titleFont, u), af = scaled(s.artistFont, u);
	L.panelSilhouette = false;
	auto pillContent = [&](bool withArtist) {
		const Rect &P = L.pill;
		const float ip = R(P.h * 0.16f);
		float x = P.x + R(P.h * 0.5f) - (art ? 0.0f : R(4 * u));
		if (art) {
			L.pillArt = square(P.x + ip, P.y + ip, P.h - 2 * ip);
			x = L.pillArt.right() + R(10 * u);
		}
		const bool bead = hasProgress(s, c);
		L.pillBeadRadius = bead ? R(P.h * 0.17f) : 0.0f;
		L.pillBead = {P.right() - R(P.h * 0.5f), P.cy()};
		const float right = bead ? L.pillBead.x - L.pillBeadRadius - R(10 * u) : P.right() - R(P.h * 0.45f);
		FontSpec pt = tf;
		pt.sizePx = std::max(6.0f, std::round(tf.sizePx * 0.94f * 2) / 2);
		const float th = lineHeightFor(pt), ah = lineHeightFor(af);
		const bool two = withArtist && c.hasArtist && th + ah <= P.h - 2 * R(6 * u);
		const float y0 = P.y + R((P.h - th - (two ? ah : 0)) * 0.5f);
		L.pillTitle = box(x, y0, std::max(0.0f, right - x), pt);
		if (two)
			L.pillArtist = box(x, y0 + th, std::max(0.0f, right - x), af);
	};

	if (s.layout == LayoutMode::CompactHorizontal || s.layout == LayoutMode::ExpandedHorizontal) {
		const bool compact = s.layout == LayoutMode::CompactHorizontal;
		L.cardRadius = compact ? std::floor(C.h * 0.5f) : std::min(R(34 * u), std::floor(C.h * 0.5f));
		const float p = compact ? R(C.h * 0.13f) : R(16 * u);
		float x = C.x + (compact ? R(C.h * 0.5f) : R(24 * u));
		if (art) {
			setArt(L, square(C.x + p, C.y + p, C.h - 2 * p), compact ? R(C.h * 0.22f) : R(s.artworkRadius * u * 1.6f));
			x = L.art.right() + R((compact ? 12 : 20) * u);
		}
		const float right = C.right() - (compact ? R(C.h * 0.42f) : R(26 * u));
		L.titleWrap = !compact;
		group(L, s, c, {x, C.y + p, std::max(0.0f, right - x), C.h - 2 * p}, TextAlign::Left, 0.5f, R((compact ? 8 : 12) * u), compact);
		// The settled island: anchored to the top centre of the canvas, so the open island
		// unfolds downward from the same edge.
		const float ph = compact ? R(std::max(36 * u, C.h * 0.5f)) : R(std::max(52 * u, C.h * 0.34f));
		const float pw = R(C.w * 0.62f);
		L.pill = {R(C.cx() - pw * 0.5f), C.y, pw, ph};
		L.pillRadius = std::floor(ph * 0.5f);
		pillContent(!compact);
		return;
	}

	const bool vertical = s.layout == LayoutMode::Vertical;
	L.titleWrap = true;
	// Square opens into a near-square panel (about 0.9 wide for its height, distinct from
	// Vertical's tall one); Vertical uses the whole canvas.
	const Rect full = C;
	Rect P = C;
	if (!vertical) {
		const float w = std::min(C.w, R(C.h * 0.92f));
		P = {R(C.cx() - w * 0.5f), C.y, w, C.h};
		L.card = P;
	}
	L.cardRadius = std::min(R((vertical ? 38 : 36) * u), std::min(P.w, P.h) * 0.5f);
	const float p = R((vertical ? 22 : 20) * u);
	const Rect in = P.inset(p);
	const float ph = rowH(s, c, u, false);
	const float gapP = R(12 * u);
	LayoutContent probe = c;
	fitText(s, probe, u, in.h * 0.36f);
	const float textH = textBlockHeight(s, probe, u) + (ph > 0 ? ph + gapP : 0);
	float y = in.y;
	if (art) {
		const float gap = R(16 * u);
		const float side = std::max(8.0f, std::min(in.w, in.h - textH - gap));
		setArt(L, square(P.cx() - side * 0.5f, in.y, side), R(s.artworkRadius * u * 1.8f));
		y = L.art.bottom() + gap;
	}
	group(L, s, c, {in.x, y, in.w, in.bottom() - y}, TextAlign::Center, art ? 0.0f : 0.5f, gapP, false);
	// The resting pill: small, at the top centre, like the other layouts.
	const float pph = R(std::max(48 * u, std::min(full.w, full.h) * 0.15f));
	const float pw = R(full.w * 0.62f);
	L.pill = {R(full.cx() - pw * 0.5f), full.y, pw, pph};
	L.pillRadius = std::floor(pph * 0.5f);
	pillContent(false);
}

// ---------------------------------------------------------------------------
// Mosaic: three surfaces with transparent gutters - the cover tile, a meta tile toned
// from the cover, and an inset timing instrument.
//
// Details tile size and Time tile size scale the meta and timing tiles from their designed
// size. At 100% both, the layout is the designed one. Otherwise the tiles are measured
// from the designed sizes and packed from the top left, so a smaller tile gives its space
// to the cover where the cover can grow and otherwise leaves the canvas's edge clear.
// A tile never shrinks below what its lines need.

float mosaicK(float k)
{
	return std::clamp(k, 0.5f, 1.5f);
}

// `base` scaled by `k`, never below `floor` (unless the base itself was smaller).
float mosaicTile(float base, float k, float floor)
{
	if (k == 1.0f)
		return base;
	return std::max(R(base * k), std::min(base, R(floor)));
}

void layoutMosaic(Layout &L, const Style &s, LayoutContent &c)
{
	const float u = L.unit;
	const Rect C = L.card;
	const bool art = s.showArtwork && c.hasArtwork;
	const float ik = mosaicK(s.mosaicInfoScale), tk = mosaicK(s.mosaicTimeScale);
	const bool tuned = ik != 1.0f || tk != 1.0f;
	// Height the meta tile needs to show every line it would show at its designed size.
	auto metaNeed = [&](float designed, float vpad) {
		LayoutContent probe = c;
		fitText(s, probe, u, designed - 2 * vpad);
		return textBlockHeight(s, probe, u) + 2 * vpad;
	};
	const float g = R((s.layout == LayoutMode::CompactHorizontal ? 6 : s.layout == LayoutMode::ExpandedHorizontal ? 8 : 10) * u);
	const float r = std::min(R(s.cornerRadius * u), R(12 * u));
	const float tp = R(14 * u);
	L.panelSilhouette = true;
	L.cardRadius = r;
	const bool prog = hasProgress(s, c);
	const float ar = std::min(R(r * 1.5f), R(22 * u)); // the cover tile's own, rounder radius

	if (s.layout == LayoutMode::CompactHorizontal || s.layout == LayoutMode::ExpandedHorizontal) {
		const bool compact = s.layout == LayoutMode::CompactHorizontal;
		float x0 = C.x;
		if (art) {
			setArt(L, square(C.x, C.y, C.h), ar);
			x0 = L.art.right() + g;
		}
		float railH = prog ? (compact ? R(18 * u) : R(std::max(40 * u, rowH(s, c, u, true) + 20 * u))) : 0.0f;
		if (railH > 0 && tk != 1.0f) {
			// Only the time tile scales here: the meta tile fills the height the cover sets.
			const float floor = compact ? std::max(1.0f, R(s.progressHeight * u)) + R(8 * u) : rowH(s, c, u, true) + R(10 * u);
			const float keep = metaNeed(C.h - railH - g, R(8 * u)); // the details tile keeps its lines
			railH = std::max(std::min(mosaicTile(railH, tk, floor), C.h - g - keep), std::min(railH, floor));
		}
		const Rect meta{x0, C.y, C.right() - x0, C.h - (railH > 0 ? railH + g : 0)};
		addPanel(L, meta, r, 1);
		textOnly(L, s, c, meta.inset(tp + R(2 * u), R(8 * u)), TextAlign::Left, 0.5f);
		L.textColumn = meta;
		if (railH > 0) {
			const Rect rail{x0, meta.bottom() + g, C.right() - x0, railH};
			addPanel(L, rail, r, 2);
			const float rp = compact ? R(12 * u) : tp + R(2 * u);
			if (compact)
				plainBar(L, s, c, rail.x + rp, R(rail.cy() - s.progressHeight * u * 0.5f), rail.w - 2 * rp);
			else
				progressRow(L, s, c, rail.x + rp, R(rail.cy() + rowH(s, c, u, true) * 0.5f), rail.w - 2 * rp, true);
		}
		return;
	}

	if (s.layout == LayoutMode::Square) {
		const float railW = prog ? R(56 * u) : 0.0f;
		float top = C.y;
		float metaH = -1, right = C.right(); // designed: the meta tile fills the card below the cover
		if (art) {
			float side = std::min(C.w - (railW > 0 ? railW + g : 0), R(C.h * 0.64f));
			float railTile = -1; // designed: the timing tile takes the width beside the cover
			if (tuned) {
				// Both tiles are measured from the designed layout; the cover then takes what
				// is left, so a larger tile shrinks it and a smaller one lets it grow.
				const float designed = C.bottom() - (C.y + side + g);
				metaH = mosaicTile(designed, ik, metaNeed(designed, R(10 * u)));
				if (railW > 0) {
					railTile = mosaicTile(C.right() - (C.x + side) - g, tk, timeH(s, c, u) > 0 ? R(40 * u) : R(24 * u));
					side = std::max(0.0f, std::min(C.w - railTile - g, C.h - metaH - g));
					right = C.x + side + g + railTile;
				} else {
					side = std::max(0.0f, std::min(C.w, C.h - metaH - g));
				}
			}
			const float ax = railW > 0 ? C.x : R(C.cx() - side * 0.5f);
			setArt(L, square(ax, C.y, side), ar);
			top = L.art.bottom() + g;
			if (railW > 0) {
				// A tall timing tile beside the cover: the rail fills upward.
				const Rect rail{L.art.right() + g, C.y, railTile >= 0 ? railTile : C.right() - L.art.right() - g, side};
				addPanel(L, rail, r, 2);
				const float th = timeH(s, c, u);
				const float pw = std::max(2.0f, R(s.progressHeight * u * 1.5f));
				const float ty = rail.y + R(10 * u);
				float y0 = rail.y + R(14 * u), y1 = rail.bottom() - R(14 * u);
				if (th > 0) {
					// The bar fills upward: elapsed sits at its origin (the foot), remaining at
					// the top where it is headed.
					const FontSpec tf = scaled(s.timeFont, u);
					L.remaining = box(rail.x, ty, rail.w, tf, TextAlign::Center);
					L.elapsed = box(rail.x, rail.bottom() - R(10 * u) - th, rail.w, tf, TextAlign::Center);
					L.elapsed.visible = s.times == TimeDisplay::Elapsed || s.times == TimeDisplay::Both;
					L.remaining.visible = s.times == TimeDisplay::Remaining || s.times == TimeDisplay::Both;
					y0 = ty + th + R(8 * u);
					y1 = L.elapsed.rect.y - R(8 * u);
				}
				L.progressVisible = true;
				L.progressVertical = true;
				L.progress = {R(rail.cx() - pw * 0.5f), R(y0), pw, std::max(4.0f, R(y1 - y0))};
				L.progressRadius = pw * 0.5f;
			}
		}
		const Rect meta{C.x, top, right - C.x, metaH >= 0 ? metaH : C.bottom() - top};
		addPanel(L, meta, r, 1);
		if (art || !prog) {
			textOnly(L, s, c, meta.inset(tp + R(4 * u), R(10 * u)), TextAlign::Left, 0.5f);
		} else {
			group(L, s, c, meta.inset(tp + R(4 * u), R(14 * u)), TextAlign::Left, 0.5f, R(14 * u), false);
		}
		L.textColumn = meta;
		return;
	}

	// Vertical: cover tile, text tile, timing tile.
	const float baseRail = prog ? R(std::max(44 * u, rowH(s, c, u, false) + 24 * u)) : 0.0f;
	const float railH = baseRail > 0 ? mosaicTile(baseRail, tk, rowH(s, c, u, false) + R(14 * u)) : 0.0f;
	float top = C.y;
	LayoutContent probe = c;
	fitText(s, probe, u, C.h * 0.26f);
	const float textTile = textBlockHeight(s, probe, u) + R(32 * u);
	float side = 0;
	if (art)
		side = std::min(C.w, C.h - textTile - g - (baseRail > 0 ? baseRail + g : 0));
	float metaH = C.bottom() - (art ? C.y + side + g : C.y) - (baseRail > 0 ? baseRail + g : 0); // designed
	if (tuned) {
		metaH = mosaicTile(metaH, ik, metaNeed(metaH, R(10 * u)));
		if (art) // the cover takes freed height, up to the full width
			side = std::min(C.w, C.h - metaH - g - (railH > 0 ? railH + g : 0));
	}
	if (art) {
		setArt(L, square(C.cx() - side * 0.5f, C.y, side), ar);
		top = L.art.bottom() + g;
	}
	if (!tuned)
		metaH = C.bottom() - top - (railH > 0 ? railH + g : 0);
	const Rect meta{C.x, top, C.w, metaH};
	addPanel(L, meta, r, 1);
	textOnly(L, s, c, meta.inset(tp + R(2 * u), R(10 * u)), TextAlign::Left, 0.5f);
	L.textColumn = meta;
	if (railH > 0) {
		const Rect rail{C.x, meta.bottom() + g, C.w, railH};
		addPanel(L, rail, r, 2);
		progressRow(L, s, c, rail.x + tp, R(rail.cy() + rowH(s, c, u, false) * 0.5f), rail.w - 2 * tp, false);
	}
}

// ---------------------------------------------------------------------------
// Aura: a crisp cover overlapping a soft panel made of its own light.

void layoutAura(Layout &L, const Style &s, LayoutContent &c)
{
	const float u = L.unit;
	const Rect C = L.card;
	const bool art = s.showArtwork && c.hasArtwork;
	L.cardRadius = std::min(R(s.cornerRadius * u), std::min(C.w, C.h) * 0.5f);
	if (s.layout == LayoutMode::CompactHorizontal || s.layout == LayoutMode::ExpandedHorizontal) {
		const bool compact = s.layout == LayoutMode::CompactHorizontal;
		if (!art) {
			group(L, s, c, C.inset(R(22 * u), R(14 * u)), TextAlign::Left, 0.5f, R(10 * u), compact);
			return;
		}
		// The cover is the full height; the panel is ~0.72 of it, so the cover overhangs it
		// by about 14% above and below.
		const float side = R(C.h);
		setArt(L, square(C.x, C.y, side), artR(s, u, side));
		const float panelH = R(side * (compact ? 0.76f : 0.8f));
		const float px = R(L.art.x + side * 0.55f);
		L.card = {px, R(C.cy() - panelH * 0.5f), C.right() - px, panelH};
		L.cardRadius = std::min(R(s.cornerRadius * u), panelH * 0.5f);
		const float tx = L.art.right() + R((compact ? 16 : 22) * u);
		const float ip = R((compact ? 6 : 10) * u);
		group(L, s, c, {tx, L.card.y + ip, L.card.right() - R(20 * u) - tx, panelH - 2 * ip}, TextAlign::Left, 0.5f,
		      R((compact ? 6 : 10) * u), compact);
		return;
	}
	const bool vertical = s.layout == LayoutMode::Vertical;
	if (!art) {
		group(L, s, c, C.inset(R(24 * u)), TextAlign::Center, 0.5f, R(12 * u), false);
		return;
	}
	L.titleWrap = vertical; // Vertical has the height for a second title line
	LayoutContent probe = c;
	fitText(s, probe, u, C.h * (vertical ? 0.4f : 0.34f));
	const float textH = textBlockHeight(s, probe, u) + rowH(s, c, u, false) + R(46 * u);
	const float side = std::max(8.0f, std::min(C.w * (vertical ? 0.9f : 0.7f), C.h - textH));
	setArt(L, square(C.cx() - side * 0.5f, C.y + R(2 * u), side), artR(s, u, side));
	const float py = R(L.art.y + side * (vertical ? 0.72f : 0.66f));
	L.card = {C.x, py, C.w, C.bottom() - py};
	L.cardRadius = std::min(R(s.cornerRadius * u * 1.2f), L.card.h * 0.5f);
	const float ty = L.art.bottom() + R(14 * u);
	group(L, s, c, {C.x + R(20 * u), ty, C.w - R(40 * u), L.card.bottom() - R(16 * u) - ty}, TextAlign::Center, 0.5f, R(12 * u), false);
}

// ---------------------------------------------------------------------------
// Gallery: a framed, matted work on a plaster wall and its museum label.

void frameArt(Layout &L, const Style &s, const Rect &frame, float matK)
{
	// A moulding about 4.5% of the frame's width, an off-white mat inside it.
	L.feature = frame; // outer edge of the frame
	const float rail = std::max(3.0f, R(frame.w * 0.045f));
	const float mat = std::max(R(4 * L.unit), R(frame.w * matK));
	L.feature2 = frame.inset(rail); // the mat
	setArt(L, frame.inset(rail + mat), 0);
	(void)s;
}

void layoutGallery(Layout &L, const Style &s, LayoutContent &c)
{
	const float u = L.unit;
	const Rect C = L.card;
	const bool art = s.showArtwork && c.hasArtwork;
	L.cardRadius = std::min(R(s.cornerRadius * u), std::min(C.w, C.h) * 0.5f);
	const bool compact = s.layout == LayoutMode::CompactHorizontal;
	L.titleWrap = !compact;
	if (s.layout == LayoutMode::CompactHorizontal || s.layout == LayoutMode::ExpandedHorizontal) {
		const float p = R((compact ? 10 : 16) * u);
		float x = C.x + R(26 * u);
		if (art) {
			frameArt(L, s, square(C.x + p + R(4 * u), C.y + p, C.h - 2 * p), compact ? 0.1f : 0.115f);
			x = L.feature.right() + R((compact ? 20 : 30) * u);
		}
		const float right = C.right() - R(26 * u);
		if (compact) {
			group(L, s, c, {x, C.y + p, right - x, C.h - 2 * p}, TextAlign::Left, 0.5f, R(8 * u), true);
			trimProgress(L, std::min(L.progress.w, R(240 * u)));
			return;
		}
		// The wall label hangs on the work's baseline: its last line meets the picture's foot.
		const float bottom = art ? L.art.bottom() : C.bottom() - p;
		const float top = art ? L.art.y : C.y + p;
		group(L, s, c, {x, top, right - x, bottom - top}, TextAlign::Left, art ? 1.0f : 0.5f, R(12 * u), false);
		trimProgress(L, std::min(L.progress.w, R(260 * u)));
		return;
	}
	const bool vertical = s.layout == LayoutMode::Vertical;
	const float p = R((vertical ? 22 : 24) * u);
	const Rect in = C.inset(p);
	const float ph = rowH(s, c, u, false);
	LayoutContent probe = c;
	fitText(s, probe, u, in.h * (c.titleLines > 1 ? 0.42f : 0.3f));
	const float capH = textBlockHeight(s, probe, u) + (ph > 0 ? ph + R(12 * u) : 0);
	const float gap = R((vertical ? 20 : 18) * u);
	float y = in.y;
	if (art) {
		// The work hangs centred, its label centred beneath it on the same axis.
		// (A few units of slack so rounding never costs the label a line.)
		const float side = std::max(8.0f, std::min(in.w * (vertical ? 1.0f : 0.78f), in.h - capH - gap - R(4 * u)));
		frameArt(L, s, square(C.cx() - side * 0.5f, in.y, side), vertical ? 0.1f : 0.11f);
		y = L.feature.bottom() + gap;
	}
	const float cw = art ? std::max(L.feature.w, std::min(in.w, R(260 * u))) : in.w;
	group(L, s, c, {R(C.cx() - cw * 0.5f), y, cw, in.bottom() - y}, TextAlign::Center, art ? 0.0f : 0.5f, R(12 * u), false);
	if (L.progressVisible) {
		// The rule spans the caption, centred on the work.
		const float rw = std::min(cw, R(220 * u));
		const float dx = R((cw - rw) * 0.5f);
		L.progress.x += dx;
		L.progress.w = rw;
		if (L.elapsed.visible)
			L.elapsed.rect.x = L.progress.x;
		if (L.remaining.visible)
			L.remaining.rect.x = L.progress.right() - L.remaining.rect.w;
	}
}

// ---------------------------------------------------------------------------
// Index: an archival catalogue card - a ruled data grid with real field labels and a
// registration stripe.

void layoutIndex(Layout &L, const Style &s, LayoutContent &c)
{
	const float u = L.unit;
	const Rect C = L.card;
	const bool art = s.showArtwork && c.hasArtwork;
	L.cardRadius = std::min(R(s.cornerRadius * u), std::min(C.w, C.h) * 0.5f);
	const float stripeW = std::max(2.0f, R(3 * u));
	const FontSpec tf = scaled(s.titleFont, u), af = scaled(s.artistFont, u), bf = scaled(s.albumFont, u);
	const bool stackedIdx = s.layout == LayoutMode::Square || s.layout == LayoutMode::Vertical;
	// Square/Vertical field labels: a step larger and heavier so they hold at 720p.
	FontSpec lf = labelFont(s, u, true, stackedIdx ? 10.5f : 9.5f);
	if (stackedIdx)
		lf.weight = std::max(lf.weight, 600);
	const bool compact = s.layout == LayoutMode::CompactHorizontal;
	const bool prog = hasProgress(s, c);
	L.titleWrap = s.layout == LayoutMode::Vertical; // Vertical has the height for a second title line

	// The ruled record: a title row, then labelled field rows, then the timeline row, each
	// closed by a hairline. `fill` spreads spare height over the rows so the grid locks to
	// the edges of `a` (the cover's top and bottom beside it).
	auto record = [&](const Rect &a, bool labels, bool timeRow, bool fill, float v) {
		const float x0 = a.x + stripeW + R(12 * u), x1 = a.right();
		const float labelW = labels ? R(66 * u) : 0.0f;
		const float tPad = R((compact ? 6 : 10) * u), fPad = R((compact ? 5 : 8) * u);
		const float ph = timeRow ? rowH(s, c, u, true) : (prog ? std::max(1.0f, R(s.progressHeight * u)) : 0.0f);
		const float tl = titleBlockHeight(tf, c.titleLines);
		auto rows = [&]() {
			float h = tl + tPad;
			if (c.hasArtist)
				h += lineHeightFor(af) + fPad;
			if (s.showAlbum && c.hasAlbum)
				h += lineHeightFor(bf) + fPad;
			if (ph > 0)
				h += ph + fPad;
			return h;
		};
		if (rows() > a.h + 0.5f && s.showAlbum && c.hasAlbum)
			c.hasAlbum = false;
		if (rows() > a.h + 0.5f && c.hasArtist)
			c.hasArtist = false;
		const int n = 1 + (c.hasArtist ? 1 : 0) + (s.showAlbum && c.hasAlbum ? 1 : 0) + (ph > 0 ? 1 : 0);
		const float spare = std::max(0.0f, a.h - rows());
		const float extra = fill ? std::min(R(14 * u), std::floor(spare / n)) : 0.0f;
		const float total = rows() + extra * n;
		float y = a.y + (total >= a.h ? 0.0f : R((a.h - total) * v));
		const float top = y;
		// Title row: the headline spans the label column too.
		float rh = tl + tPad + extra;
		L.title = box(x0, R(y + (rh - tl) * 0.5f), x1 - x0, tf);
		L.title.lines = c.titleLines;
		L.title.rect.h = tl;
		y += rh;
		float textBottom = y;
		auto field = [&](TextBox &value, Layout::Field f, const FontSpec &font) {
			rule(L, x0, R(y), x1 - x0);
			const float h = lineHeightFor(font) + fPad + extra;
			const float vy = R(y + (h - lineHeightFor(font)) * 0.5f);
			value = box(x0 + labelW, vy, x1 - x0 - labelW, font);
			if (labels)
				label(L, f, x0, R(vy + (lineHeightFor(font) - lineHeightFor(lf)) * 0.5f + 0.5f * u), labelW - R(6 * u), lf);
			y += h;
			textBottom = y;
		};
		if (c.hasArtist)
			field(L.artist, Layout::Field::Artist, af);
		if (s.showAlbum && c.hasAlbum)
			field(L.album, Layout::Field::Album, bf);
		if (ph > 0) {
			rule(L, x0, R(y), x1 - x0);
			const float h = ph + fPad + extra;
			if (timeRow)
				progressRow(L, s, c, x0, R(y + (h + ph) * 0.5f), x1 - x0, true);
			else
				plainBar(L, s, c, x0, R(y + (h - ph) * 0.5f), x1 - x0);
			y += h;
		}
		// The registration stripe runs beside the text rows.
		L.feature = {R(a.x), R(top + R(3 * u)), stripeW, std::max(4.0f, R(textBottom - top - R(6 * u)))};
		L.textColumn = {x0, top, x1 - x0, y - top};
	};

	if (s.layout == LayoutMode::CompactHorizontal || s.layout == LayoutMode::ExpandedHorizontal) {
		const float p = R((compact ? 10 : 16) * u);
		float x = C.x + R(18 * u);
		if (art) {
			setArt(L, square(C.x + p, C.y + p, C.h - 2 * p), artR(s, u, C.h));
			x = L.art.right() + R(16 * u);
			addPanel(L, {L.art.right() + R(8 * u), C.y + p, std::max(1.0f, R(u)), C.h - 2 * p}, 0, 9);
		}
		const Rect a{x, C.y + p, C.right() - R(18 * u) - x, C.h - 2 * p};
		record(a, !compact, !compact, !compact && art, 0.5f);
		return;
	}
	const bool vertical = s.layout == LayoutMode::Vertical;
	const float p = R(20 * u);
	const Rect in = C.inset(p);
	const bool times = showTimes(s, c);
	if (!vertical && art) {
		// Square: the cover and a numeric column beside it (elapsed over remaining, or the
		// artist and album when times are off), the ruled record full width beneath.
		LayoutContent probe = c;
		const float need = lineHeightFor(tf) + R(10 * u) + lineHeightFor(af) + R(8 * u) +
				   (times ? lineHeightFor(bf) + R(8 * u) : 0.0f) + (prog ? R(s.progressHeight * u) + R(8 * u) : 0.0f);
		(void)probe;
		const float gap = R(16 * u);
		const float side = std::max(8.0f, std::min(R(in.w * 0.52f), in.h - need - gap));
		setArt(L, square(in.x, in.y, side), artR(s, u, side));
		const float cx = L.art.right() + R(18 * u), cw = in.right() - cx;
		const Rect col{cx, L.art.y, cw, side};
		rule(L, cx, col.y, cw);
		rule(L, cx, R(col.cy()), cw);
		rule(L, cx, col.bottom() - std::max(1.0f, R(u)), cw);
		auto stackCell = [&](float y0, Layout::Field f, TextBox &value, const FontSpec &font, bool time) {
			label(L, f, cx, y0 + R(9 * u), cw, lf);
			const float vy = y0 + R(9 * u) + lineHeightFor(lf) + R(4 * u);
			value = box(cx, vy, cw, font);
			if (time)
				value.visible = f == Layout::Field::Elapsed ? s.times != TimeDisplay::Remaining : s.times != TimeDisplay::Elapsed;
		};
		if (times) {
			FontSpec big = scaled(s.timeFont, u);
			big.sizePx = std::round(big.sizePx * 1.9f * 2.0f) / 2.0f;
			stackCell(col.y, Layout::Field::Elapsed, L.elapsed, big, true);
			stackCell(R(col.cy()), Layout::Field::Remaining, L.remaining, big, true);
			if (!L.elapsed.visible)
				L.labels.erase(L.labels.begin());
			if (!L.remaining.visible)
				L.labels.pop_back();
			record({in.x, L.art.bottom() + gap, in.w, in.bottom() - L.art.bottom() - gap}, true, false, true, 0.0f);
		} else {
			LayoutContent below = c;
			stackCell(col.y, Layout::Field::Artist, L.artist, af, false);
			if (s.showAlbum && c.hasAlbum)
				stackCell(R(col.cy()), Layout::Field::Album, L.album, bf, false);
			below.hasArtist = false;
			below.hasAlbum = false;
			LayoutContent keep = c;
			c = below;
			record({in.x, L.art.bottom() + gap, in.w, in.bottom() - L.art.bottom() - gap}, true, false, true, 0.0f);
			c.hasArtist = keep.hasArtist;
			c.hasAlbum = keep.hasAlbum;
		}
		return;
	}
	// Vertical (and Square without a cover): the cover over the ruled record.
	float y = in.y;
	if (art) {
		const float need = titleBlockHeight(tf, c.titleLines) + R(10 * u) + lineHeightFor(af) + R(8 * u) + lineHeightFor(bf) + R(8 * u) +
				   (prog ? rowH(s, c, u, true) + R(8 * u) : 0.0f);
		const float side = std::max(8.0f, std::min(in.w, in.h - need - R(16 * u)));
		setArt(L, square(in.x, in.y, side), artR(s, u, side));
		y = L.art.bottom() + R(16 * u);
	}
	record({in.x, y, in.w, in.bottom() - y}, true, true, art, art ? 0.0f : 0.5f);
}

// ---------------------------------------------------------------------------
// Column: an art column and a type column on either side of one continuous seam.

void layoutColumn(Layout &L, const Style &s, LayoutContent &c)
{
	const float u = L.unit;
	const Rect C = L.card;
	const bool art = s.showArtwork && c.hasArtwork;
	L.cardRadius = std::min(R(s.cornerRadius * u), std::min(C.w, C.h) * 0.5f);
	L.splitVertical = true;
	if (s.layout == LayoutMode::Vertical || s.layout == LayoutMode::Square) {
		// A slim colour spine runs the full height. Square: the whole cover, centred in a
		// top band that its own muted light fills edge to edge. Vertical: the cover the
		// field's full width. The type sits directly under it, two lines when needed.
		L.titleWrap = true;
		const bool vertical = s.layout == LayoutMode::Vertical;
		const float spine = R((vertical ? 13 : 16) * u);
		L.split = C.x + spine;
		const float fieldW = C.right() - L.split;
		const float x = L.split + R(18 * u);
		const float gap = R((vertical ? 12 : 16) * u);
		const float ph = rowH(s, c, u, false);
		LayoutContent probe = c;
		fitText(s, probe, u, C.h * 0.36f);
		const float textH = textBlockHeight(s, probe, u) + (ph > 0 ? ph + R(12 * u) : 0) + gap + R(18 * u);
		float y = C.y + R(18 * u);
		if (art) {
			const float side = std::max(8.0f, std::min(vertical ? fieldW : R(C.h * 0.6f), C.h - textH - (vertical ? 0 : R(10 * u))));
			if (vertical) {
				setArt(L, square(L.split, C.y, side), 0);
			} else {
				// The band is the cover's own light, so the flanks carry its colour, not a void.
				const float band = side + R(20 * u);
				setArt(L, square(R(L.split + (fieldW - side) * 0.5f), C.y + R(10 * u), side), 0);
				L.feature = {L.split, C.y, fieldW, band};
			}
			y = L.art.bottom() + gap;
		}
		group(L, s, c, {x, y, C.right() - R(18 * u) - x, C.bottom() - R(18 * u) - y}, TextAlign::Left, art ? 0.0f : 0.5f, R(12 * u), false);
		addPanel(L, {C.x, C.y, spine, C.h}, 0, 1);
		return;
	}
	const bool compact = s.layout == LayoutMode::CompactHorizontal;
	const float colK = compact ? 0.27f : (s.layout == LayoutMode::Square ? 0.54f : 0.33f);
	const float colW = art ? R(C.w * colK) : R(12 * u);
	L.split = C.x + colW;
	if (art) {
		// The whole cover, centred in its column; the column's colour extends past it.
		const float side = std::min(colW, C.h);
		setArt(L, square(C.x + (colW - side) * 0.5f, C.cy() - side * 0.5f, side), 0);
	}
	addPanel(L, {C.x, C.y, colW, C.h}, 0, 1);
	const float p = R((compact ? 12 : 16) * u);
	const float x = L.split + R((compact ? 16 : 24) * u);
	group(L, s, c, {x, C.y + p, C.right() - R((compact ? 12 : 22) * u) - x, C.h - 2 * p}, TextAlign::Left, 0.5f, R((compact ? 8 : 12) * u), compact);
}

// ---------------------------------------------------------------------------
// Cassette: a shell with bevels, five screws, a label, an inset window with two reels
// and their tape packs, and the head openings along its foot; in the stacked layouts
// the J-card stands behind it.

void cassetteDevice(Layout &L, const Rect &shell, bool labelFull, float u)
{
	// Proportions of a real compact cassette: hubs 0.425 of the width apart, a window
	// between them below the label, the head opening zone along the foot.
	const float half = R(shell.w * 0.2125f);
	const float ww = R(shell.w * 0.6f), wh = R(shell.h * 0.27f);
	const Rect win{R(shell.cx() - ww * 0.5f), R(shell.y + shell.h * 0.52f), ww, wh};
	L.feature = win;
	L.hubs[0] = {R(shell.cx() - half), R(win.cy())};
	L.hubs[1] = {R(shell.cx() + half), R(win.cy())};
	L.hubRadius = std::max(3.0f, R(wh * 0.27f));
	const float d = L.hubs[1].x - L.hubs[0].x;
	L.packMin = L.hubRadius + std::max(1.0f, R(1.5f * u));
	L.packMax = std::max(L.packMin + 1.0f, std::min(d - L.packMin - R(3 * u), wh * 0.78f));
	const float lp = R(shell.h * 0.07f);
	L.feature2 = labelFull ? Rect{shell.x + lp, shell.y + lp, shell.w - 2 * lp, R(win.y - shell.y - lp - shell.h * 0.05f)}
			       : Rect{shell.x + lp, shell.y + lp, shell.w - 2 * lp, R(shell.h * 0.3f)};
}

// The window carries the timeline as its printed index scale.
void windowScale(Layout &L, const Style &s, const LayoutContent &c, float u)
{
	if (!hasProgress(s, c))
		return;
	const Rect &w = L.feature;
	const float ph = std::max(1.0f, R(s.progressHeight * u));
	L.progressVisible = true;
	L.progressRadius = ph * 0.5f;
	L.progress = {w.x + R(14 * u), w.y + R(5 * u), w.w - R(28 * u), ph};
}

void layoutCassette(Layout &L, const Style &s, LayoutContent &c)
{
	const float u = L.unit;
	const Rect C = L.card;
	const bool art = s.showArtwork && c.hasArtwork;
	L.panelSilhouette = true;
	L.cardRadius = std::min(R(s.cornerRadius * u), std::min(C.w, C.h) * 0.5f);
	if (s.layout == LayoutMode::CompactHorizontal) {
		// The distilled tape: label on the left, a two-reel window on the right.
		addPanel(L, C, L.cardRadius, 1);
		const float p = R(9 * u);
		const float ww = R(C.w * 0.27f), wh = R(C.h * 0.5f);
		const Rect win{C.right() - p - R(8 * u) - ww, R(C.cy() - wh * 0.5f), ww, wh};
		L.feature = win;
		L.hubs[0] = {R(win.x + ww * 0.27f), R(win.cy())};
		L.hubs[1] = {R(win.right() - ww * 0.27f), R(win.cy())};
		L.hubRadius = std::max(3.0f, R(wh * 0.24f));
		L.packMin = L.hubRadius + std::max(1.0f, R(1.5f * u));
		L.packMax = std::max(L.packMin + 1, std::min(L.hubs[1].x - L.hubs[0].x - L.packMin - R(3 * u), wh * 0.6f));
		L.feature2 = {C.x + p, C.y + p, win.x - R(12 * u) - C.x - p, C.h - 2 * p};
		const Rect &lab = L.feature2;
		const float stripe = R(lab.h * 0.16f);
		float x = lab.x + R(10 * u);
		if (art) {
			setArt(L, square(lab.x + R(6 * u), lab.y + stripe + R(5 * u), lab.h - stripe - R(11 * u)), artR(s, u, lab.h));
			x = L.art.right() + R(10 * u);
		}
		group(L, s, c, {x, lab.y + stripe, lab.right() - R(10 * u) - x, lab.h - stripe}, TextAlign::Left, 0.5f, R(6 * u), true);
		return;
	}
	if (s.layout == LayoutMode::ExpandedHorizontal) {
		// The label fills the top half; the window and reels sit below it.
		addPanel(L, C, L.cardRadius, 1);
		cassetteDevice(L, C, true, u);
		const Rect &lab = L.feature2;
		const float stripe = R(lab.h * 0.13f);
		float x = lab.x + R(14 * u);
		if (art) {
			setArt(L, square(lab.x + R(10 * u), lab.y + stripe + R(7 * u), lab.h - stripe - R(14 * u)), artR(s, u, lab.h));
			x = L.art.right() + R(14 * u);
		}
		// The counter: elapsed over remaining, printed in a ruled box at the label's end.
		const FontSpec tf = scaled(s.timeFont, u);
		const bool counter = hasProgress(s, c) && showTimes(s, c);
		const float cw = counter ? R(tf.sizePx * 3.8f) + R(14 * u) : 0.0f;
		const float textRight = lab.right() - R(14 * u) - (counter ? cw + R(12 * u) : 0);
		textOnly(L, s, c, {x, lab.y + stripe, textRight - x, lab.h - stripe}, TextAlign::Left, 0.5f);
		windowScale(L, s, c, u);
		if (counter) {
			const float th = lineHeightFor(tf);
			const bool el = s.times != TimeDisplay::Remaining, re = s.times != TimeDisplay::Elapsed;
			const float boxH = th * ((el ? 1 : 0) + (re ? 1 : 0)) + R(10 * u);
			const Rect box{lab.right() - R(12 * u) - cw, R(lab.y + stripe + (lab.h - stripe - boxH) * 0.5f), cw, boxH};
			rule(L, box.x, box.y, box.w); // the counter's ruled box, top and bottom
			rule(L, box.x, box.bottom() - std::max(1.0f, R(u)), box.w);
			float ty = box.y + R(5 * u);
			if (el) {
				timeAt(L, true, box.x, ty, box.w, tf, TextAlign::Center);
				ty += th;
			}
			if (re)
				timeAt(L, false, box.x, ty, box.w, tf, TextAlign::Center);
			L.elapsed.visible = el;
			L.remaining.visible = re;
		}
		return;
	}
	// Square and Vertical: the J-card stands behind the tape; the shell overlaps its foot.
	const bool vertical = s.layout == LayoutMode::Vertical;
	const float overlap = R(14 * u);
	const float shellH = R(std::min(C.w / (vertical ? 1.6f : 1.7f), C.h * (vertical ? 0.38f : 0.5f)));
	const Rect shell{C.x, C.bottom() - shellH, C.w, shellH};
	const float jx = R(10 * u);
	const Rect jcard{C.x + jx, C.y, C.w - 2 * jx, shell.y + overlap - C.y};
	addPanel(L, jcard, std::max(2.0f, L.cardRadius - R(2 * u)), 2);
	addPanel(L, shell, L.cardRadius, 1);
	cassetteDevice(L, shell, false, u);
	const float p = R(14 * u);
	const Rect face{jcard.x + R(6 * u), jcard.y, jcard.w - R(6 * u), jcard.h - overlap}; // right of the spine
	L.titleWrap = true;
	if (vertical) {
		float y = face.y + p;
		LayoutContent probe = c;
		fitText(s, probe, u, face.h * 0.3f);
		const float th = textBlockHeight(s, probe, u) + R(12 * u);
		if (art) {
			const float side = std::max(8.0f, std::min(face.w - 2 * p, face.h - 2 * p - th));
			setArt(L, square(face.cx() - side * 0.5f, y, side), artR(s, u, side));
			y = L.art.bottom() + R(12 * u);
		}
		textOnly(L, s, c, {face.x + p, y, face.w - 2 * p, face.bottom() - p - y}, TextAlign::Center, art ? 0.0f : 0.5f);
	} else {
		float x = face.x + p;
		if (art) {
			// The cover leaves the J-card's text column room for common titles on two
			// lines and a full artist name.
			const float side = std::min(face.h - 2 * p, R(face.w * 0.4f));
			setArt(L, square(face.x + p, R(face.cy() - side * 0.5f), side), artR(s, u, side));
			x = L.art.right() + R(12 * u);
		}
		textOnly(L, s, c, {x, face.y + p, face.right() - p - x, face.h - 2 * p}, TextAlign::Left, 0.5f);
	}
	windowScale(L, s, c, u);
	if (hasProgress(s, c)) {
		// The shell's label carries the times.
		const Rect &lab = L.feature2;
		const float stripe = R(lab.h * 0.13f);
		const float th = lineHeightFor(scaled(s.timeFont, u));
		timesRow(L, s, c, lab.x + R(12 * u), R(lab.y + stripe + (lab.h - stripe - th) * 0.5f), lab.w - R(24 * u));
	}
}

// ---------------------------------------------------------------------------
// Jewel: a clear case with its disc slipping out from behind it.

void jewelCase(Layout &L, const Style &s, float x, float y, float side, bool discBelow)
{
	const float u = L.unit;
	const float hinge = std::max(3.0f, R(side * 0.075f)), rim = std::max(1.0f, R(side * 0.022f));
	const float a = std::max(8.0f, side - hinge - rim);
	L.feature2 = {R(x), R(y), R(a + hinge + rim), R(a + 2 * rim)}; // the case
	setArt(L, {L.feature2.x + hinge, L.feature2.y + rim, a, a}, 0);
	const float D = R(a * 0.94f);
	const float cx = discBelow ? L.feature2.cx() + a * 0.12f : L.feature2.right() - D * 0.16f;
	const float cy = discBelow ? L.feature2.bottom() - D * 0.2f : L.feature2.cy();
	L.feature = {R(cx - D * 0.5f), R(cy - D * 0.5f), D, D}; // the disc
	(void)s;
	(void)u;
}

void layoutJewel(Layout &L, const Style &s, LayoutContent &c)
{
	const float u = L.unit;
	const Rect C = L.card;
	const bool art = s.showArtwork && c.hasArtwork;
	L.cardRadius = std::min(R(s.cornerRadius * u), std::min(C.w, C.h) * 0.5f);
	if (s.layout == LayoutMode::CompactHorizontal || s.layout == LayoutMode::ExpandedHorizontal) {
		const bool compact = s.layout == LayoutMode::CompactHorizontal;
		const float p = R((compact ? 11 : 18) * u);
		float x = C.x + R(20 * u);
		if (art) {
			jewelCase(L, s, C.x + p, C.y + p, C.h - 2 * p, false);
			if (compact)
				L.feature.x += R(4 * u); // the disc shows a little more at this size
			x = L.feature.right() + R((compact ? 14 : 22) * u);
		}
		group(L, s, c, {x, C.y + p, C.right() - R(20 * u) - x, C.h - 2 * p}, TextAlign::Left, 0.5f, R((compact ? 8 : 12) * u), compact);
		return;
	}
	const bool vertical = s.layout == LayoutMode::Vertical;
	L.titleWrap = vertical; // Vertical has the height for a second title line
	const float p = R(20 * u);
	const Rect in = C.inset(p);
	LayoutContent probe = c;
	fitText(s, probe, u, in.h * (vertical ? 0.38f : 0.3f));
	const float textH = textBlockHeight(s, probe, u) + rowH(s, c, u, false) + R(22 * u);
	float y = in.y;
	if (art) {
		// The disc peeks out to the right; the case leaves it room.
		const float side = std::max(8.0f, std::min(in.w * (vertical ? 0.76f : 0.66f), in.h - textH - R(18 * u)));
		jewelCase(L, s, in.x, in.y, side, false);
		const float shift = R((in.w - (L.feature.right() - L.feature2.x)) * 0.5f);
		L.feature2.x += shift;
		L.feature.x += shift;
		L.art.x += shift;
		y = std::max(L.feature2.bottom(), L.feature.bottom()) + R(18 * u);
	}
	group(L, s, c, {in.x, y, in.w, in.bottom() - y}, TextAlign::Left, art ? 0.0f : 0.5f, R(12 * u), false);
}

// ---------------------------------------------------------------------------
// Radio: a brushed-aluminium faceplate with a smoked-glass display and a backlit,
// calibrated scale whose needle is the true elapsed fraction.

void dialLane(Layout &L, const Style &s, const LayoutContent &c, const Rect &lane, bool timesBelow)
{
	const float u = L.unit;
	L.feature2 = lane;
	if (!hasProgress(s, c))
		return;
	const float th = timesBelow ? timeH(s, c, u) : 0.0f;
	const float scaleH = lane.h - (th > 0 ? th + R(4 * u) : 0);
	const float m = R(12 * u);
	L.progressVisible = true;
	L.progress = {lane.x + m, R(lane.y + scaleH * 0.62f), lane.w - 2 * m, std::max(1.0f, R(u))};
	L.progressRadius = 0;
	if (th > 0)
		timesRow(L, s, c, lane.x + m, R(lane.y + scaleH + R(2 * u)), lane.w - 2 * m);
}

void layoutRadio(Layout &L, const Style &s, LayoutContent &c)
{
	const float u = L.unit;
	const Rect C = L.card;
	const bool art = s.showArtwork && c.hasArtwork;
	L.cardRadius = std::min(R(s.cornerRadius * u), std::min(C.w, C.h) * 0.5f);
	const bool compact = s.layout == LayoutMode::CompactHorizontal;
	const float p = R((compact ? 10 : 16) * u);
	auto display = [&](const Rect &d, TextAlign al, bool stack) {
		L.feature = d;
		const float ip = R((stack ? 12 : 8) * u);
		if (stack) {
			float y = d.y + ip;
			if (art) {
				// Room for a two-line title as well as the artist and album.
				LayoutContent probe = c;
				fitText(s, probe, u, d.h * 0.42f);
				const float side = std::max(8.0f, std::min(d.w - 2 * ip, d.h - 2 * ip - textBlockHeight(s, probe, u) - R(12 * u)));
				setArt(L, square(d.cx() - side * 0.5f, y, side), artR(s, u, side));
				y = L.art.bottom() + R(12 * u);
			}
			textOnly(L, s, c, {d.x + ip, y, d.w - 2 * ip, d.bottom() - ip - y}, al, art ? 0.0f : 0.5f);
			return;
		}
		float x = d.x + ip + R(4 * u);
		if (art) {
			setArt(L, square(d.x + ip, d.y + ip, d.h - 2 * ip), artR(s, u, d.h));
			x = L.art.right() + R(14 * u);
		}
		textOnly(L, s, c, {x, d.y + ip, d.right() - ip - x, d.h - 2 * ip}, al, 0.5f);
	};
	if (compact) {
		const float dw = R(C.w * (hasProgress(s, c) ? 0.66f : 1.0f)) - p;
		display({C.x + p, C.y + p, dw, C.h - 2 * p}, TextAlign::Left, false);
		if (hasProgress(s, c))
			dialLane(L, s, c, {L.feature.right() + R(10 * u), C.y + p, C.right() - p - L.feature.right() - R(10 * u), C.h - 2 * p}, false);
		return;
	}
	L.titleWrap = true;
	if (s.layout == LayoutMode::ExpandedHorizontal) {
		// No decorative knob: its width belongs to the display.
		const float laneH = hasProgress(s, c) ? R(C.h * 0.25f) : 0.0f;
		const Rect d{C.x + p, C.y + p, C.w - 2 * p, C.h - 2 * p - (laneH > 0 ? laneH + R(8 * u) : 0)};
		display(d, TextAlign::Left, false);
		if (laneH > 0)
			dialLane(L, s, c, {C.x + p, C.bottom() - p - laneH, C.w - 2 * p, laneH}, true);
		return;
	}
	const float laneH = hasProgress(s, c) ? R(std::max(40 * u, C.h * 0.14f)) : 0.0f;
	const Rect d{C.x + p, C.y + p, C.w - 2 * p, C.h - 2 * p - (laneH > 0 ? laneH + R(10 * u) : 0)};
	display(d, TextAlign::Center, true);
	if (laneH > 0)
		dialLane(L, s, c, {C.x + p, C.bottom() - p - laneH, C.w - 2 * p, laneH}, true);
}

// ---------------------------------------------------------------------------
// Terminal: a character grid - status glyph, title, key/value rows and a cell meter.

void terminalCells(Layout &L, float u)
{
	if (!L.progressVisible || L.progress.w <= 0)
		return;
	const float gap = std::max(1.0f, R(2 * u));
	const float pitch = std::max(gap + 3.0f, R(std::max(9.0f * u, L.progress.h * 1.6f)));
	L.segments = std::max(8, static_cast<int>(std::floor((L.progress.w + gap) / pitch)));
	L.segmentGap = gap;
	const float sw = std::floor((L.progress.w - gap * (L.segments - 1)) / L.segments);
	L.progress.w = sw * L.segments + gap * (L.segments - 1);
	L.progressRadius = 0;
}

void layoutTerminal(Layout &L, const Style &s, LayoutContent &c)
{
	const float u = L.unit;
	const Rect C = L.card;
	const bool art = s.showArtwork && c.hasArtwork;
	L.cardRadius = std::min(R(s.cornerRadius * u), std::min(C.w, C.h) * 0.5f);
	Style cell = s;
	cell.progressHeight = std::max(s.progressHeight, 6.0f);
	const FontSpec tf = scaled(s.titleFont, u), af = scaled(s.artistFont, u), bf = scaled(s.albumFont, u);
	const FontSpec kf = labelFont(s, u, false, s.artistFont.sizePx * 0.92f);
	const bool compact = s.layout == LayoutMode::CompactHorizontal;
	const float prompt = R(tf.sizePx * 1.2f); // two character cells: the status glyph and a space
	// Key column: "artist" plus two cells, in the key face.
	const float keyW = R(kf.sizePx * 0.6f * 8.0f);

	// The cover in a bordered viewport (corner brackets are painted on the surface).
	auto viewport = [&](float x, float y, float side) {
		const float vpad = R((compact ? 4 : 6) * u);
		const Rect vp = square(x, y, side);
		L.feature2 = vp;
		setArt(L, vp.inset(vpad), artR(s, u, side));
	};
	// The prompt line, key/value rows and the cell meter, top to bottom inside `a`.
	auto lines = [&](const Rect &a, bool keys, bool fill, float v, const Style &st) {
		const float gap = R((compact ? 4 : 7) * u);
		const float ph = rowH(st, c, u, true);
		auto need = [&]() {
			float h = titleBlockHeight(tf, c.titleLines);
			if (c.hasArtist)
				h += gap + lineHeightFor(af);
			if (s.showAlbum && c.hasAlbum)
				h += gap + lineHeightFor(bf);
			if (ph > 0)
				h += R(10 * u) + ph;
			return h;
		};
		if (need() > a.h + 0.5f && s.showAlbum && c.hasAlbum)
			c.hasAlbum = false;
		if (need() > a.h + 0.5f && c.hasArtist)
			c.hasArtist = false;
		const float spare = std::max(0.0f, a.h - need());
		const float meterGap = R(10 * u) + (fill ? spare : 0.0f);
		const float total = need() + (fill ? spare : 0.0f);
		float y = a.y + (total >= a.h ? 0.0f : R((a.h - total) * v));
		const float top = y;
		L.title = box(a.x + prompt, y, a.w - prompt, tf);
		L.title.lines = c.titleLines;
		L.title.rect.h = titleBlockHeight(tf, c.titleLines);
		y += L.title.rect.h;
		const float vx = keys ? a.x + prompt + keyW : a.x + prompt;
		auto row = [&](TextBox &value, Layout::Field f, const FontSpec &font) {
			y += gap;
			value = box(vx, y, a.right() - vx, font);
			if (keys)
				label(L, f, a.x + prompt, R(y + (lineHeightFor(font) - lineHeightFor(kf)) * 0.5f), keyW - R(4 * u), kf);
			y += lineHeightFor(font);
		};
		if (c.hasArtist)
			row(L.artist, Layout::Field::Artist, af);
		if (s.showAlbum && c.hasAlbum)
			row(L.album, Layout::Field::Album, bf);
		if (ph > 0) {
			y += meterGap;
			progressRow(L, st, c, a.x + prompt, y + ph, a.w - prompt, true);
			terminalCells(L, u);
			y += ph;
		}
		// The status glyph sits in the title row's first cell.
		const float gh = R(lineHeightFor(tf) * 0.56f);
		L.feature = {a.x, R(L.title.rect.y + (lineHeightFor(tf) - gh) * 0.5f), R(tf.sizePx * 0.5f), gh};
		L.textColumn = {a.x, top, a.w, y - top};
	};

	if (s.layout == LayoutMode::CompactHorizontal || s.layout == LayoutMode::ExpandedHorizontal) {
		const float p = R((compact ? 10 : 16) * u);
		float x = C.x + R(16 * u);
		if (art) {
			viewport(C.x + p, C.y + p, C.h - 2 * p);
			x = L.feature2.right() + R(16 * u);
		}
		lines({x, C.y + p + (compact ? 0 : R(2 * u)), C.right() - R(16 * u) - x, C.h - 2 * p - (compact ? 0 : R(4 * u))}, !compact, !compact && art, 0.5f, cell);
		return;
	}
	const bool vertical = s.layout == LayoutMode::Vertical;
	L.titleWrap = true;  // Square/Vertical: the prompt line may take two lines
	const float p = R(18 * u);
	const Rect in = C.inset(p);
	if (!vertical && art) {
		// Square, title first: the prompt line (two lines when it needs them) across the
		// top; the viewport with the artist and album rows beside it, set large enough to
		// read at 720p; the cell meter across the foot with elapsed and remaining at its ends.
		const float ph = rowH(cell, c, u, true);
		const float th = titleBlockHeight(tf, c.titleLines);
		const float gapT = R(12 * u), gapM = R(14 * u);
		const float side = std::max(8.0f, std::min(R(in.w * 0.5f), in.h - th - gapT - (ph > 0 ? gapM + ph : 0.0f)));
		const float used = th + gapT + side + (ph > 0 ? gapM + ph : 0.0f);
		float y = in.y + R(std::max(0.0f, in.h - used) * 0.5f);
		const float top = y;
		L.title = box(in.x + prompt, y, in.w - prompt, tf);
		L.title.lines = c.titleLines;
		L.title.rect.h = th;
		const float gh = R(lineHeightFor(tf) * 0.56f);
		L.feature = {in.x, R(y + (lineHeightFor(tf) - gh) * 0.5f), R(tf.sizePx * 0.5f), gh};
		y += th + gapT;
		viewport(in.x, y, side);
		const float cx = L.feature2.right() + R(14 * u), cw = in.right() - cx;
		float ky = L.feature2.y + R(4 * u);
		L.artistWrap = true; // a long name takes two rows in the column, not a marquee
		if (c.hasArtist) {
			label(L, Layout::Field::Artist, cx, ky, cw, kf);
			ky += lineHeightFor(kf) + R(2 * u);
			L.artist = box(cx, ky, cw, af);
			if (c.artistLines > 1) {
				L.artist.lines = 2;
				L.artist.rect.h = titleBlockHeight(af, 2);
			}
			ky += L.artist.rect.h + R(12 * u);
		}
		if (s.showAlbum && c.hasAlbum && ky + lineHeightFor(kf) + R(2 * u) + lineHeightFor(bf) <= L.feature2.bottom() + 0.5f) {
			label(L, Layout::Field::Album, cx, ky, cw, kf);
			ky += lineHeightFor(kf) + R(2 * u);
			L.album = box(cx, ky, cw, bf);
		}
		if (ph > 0) {
			progressRow(L, cell, c, in.x, L.feature2.bottom() + gapM + ph, in.w, true);
			terminalCells(L, u);
		}
		L.textColumn = {in.x, top, in.w, used};
		return;
	}
	float y = in.y;
	if (art) {
		const float ph = rowH(cell, c, u, true);
		const float need = titleBlockHeight(tf, c.titleLines) + R(7 * u) * 2 + lineHeightFor(af) + lineHeightFor(bf) + (ph > 0 ? R(12 * u) + ph : 0.0f);
		const float side = std::max(8.0f, std::min(in.w, in.h - need - R(18 * u)));
		viewport(in.x, in.y, side);
		y = L.feature2.bottom() + R(18 * u);
	}
	lines({in.x, y, in.w, in.bottom() - y}, true, art, art ? 0.0f : 0.5f, cell);
}

// ---------------------------------------------------------------------------
// Broadcast: a stepped lower third. A dark title plate carries only the title; under
// it, stepped in by the tab, a light band holds artist over album on the left and the
// times on the right. Square and Vertical stack cover, plate and band as one stepped
// silhouette anchored to the foot of the canvas.

void layoutBroadcast(Layout &L, const Style &s, LayoutContent &c)
{
	const float u = L.unit;
	const Rect C = L.card;
	const bool art = s.showArtwork && c.hasArtwork;
	const bool stacked = s.layout == LayoutMode::Square || s.layout == LayoutMode::Vertical;
	L.panelSilhouette = true;
	L.titleWrap = stacked;
	L.cardRadius = std::min(R(s.cornerRadius * u), R(3 * u));
	const FontSpec tf = scaled(s.titleFont, u), af = scaled(s.artistFont, u), bf = scaled(s.albumFont, u);
	const FontSpec ft = scaled(s.timeFont, u);
	const float tab = std::max(3.0f, R(6 * u));
	const float progRoom = hasProgress(s, c) ? std::max(2.0f, R(s.progressHeight * u)) : 0.0f;
	const bool compact = s.layout == LayoutMode::CompactHorizontal;
	const bool showAlbum = !compact && s.showAlbum && c.hasAlbum;
	const float padB = R((compact ? 7 : 10) * u);
	const float lineGap = R(2 * u);
	const float textB = (c.hasArtist ? lineHeightFor(af) : 0) + (showAlbum ? lineHeightFor(bf) + (c.hasArtist ? lineGap : 0) : 0);
	const bool times = showTimes(s, c);
	const bool both = times && s.times == TimeDisplay::Both;
	const float timesB = times ? lineHeightFor(ft) * (both ? 2 : 1) + (both ? lineGap : 0) : 0;
	const float bandNeed = R(std::max(textB, timesB) + padB * 2);
	const float padT = R((compact ? 8 : 14) * u);
	auto plates = [&](float x, float y, float w, float titleH, float bandH) {
		const Rect plate{x, y, w, titleH};
		const float inset = R(tab * 3);
		const Rect band{x + inset, y + titleH, std::max(8.0f, w - inset - R(w * (stacked ? 0.1f : 0.14f))), bandH};
		addPanel(L, plate, L.cardRadius, 1);
		addPanel(L, band, L.cardRadius, 2);
		L.feature = {plate.x, plate.y, tab, plate.h}; // the accent tab
		const float tx = plate.x + tab + R(14 * u);
		const float th = titleBlockHeight(tf, c.titleLines);
		L.title = box(tx, R(plate.y + (plate.h - progRoom - th) * 0.5f), plate.right() - R(14 * u) - tx, tf);
		L.title.lines = c.titleLines;
		L.title.rect.h = th;
		// The band: artist over album on the left, the times stacked on the right.
		const float bx = band.x + R(12 * u);
		const float tw = times ? R(ft.sizePx * 3.6f) : 0.0f;
		const float tr = band.right() - R(12 * u);
		const float textW = tr - bx - (times ? tw + R(12 * u) : 0);
		float by = R(band.y + (band.h - textB) * 0.5f);
		if (c.hasArtist) {
			L.artist = box(bx, by, textW, af);
			by += lineHeightFor(af) + lineGap;
		}
		if (showAlbum)
			L.album = box(bx, by, textW, bf);
		if (times) {
			float ty = R(band.y + (band.h - timesB) * 0.5f);
			if (s.times == TimeDisplay::Elapsed || both) {
				timeAt(L, true, tr - tw, ty, tw, ft, TextAlign::Right);
				ty += lineHeightFor(ft) + lineGap;
			}
			if (s.times == TimeDisplay::Remaining || both)
				timeAt(L, false, tr - tw, ty, tw, ft, TextAlign::Right);
			L.elapsed.visible = s.times == TimeDisplay::Elapsed || both;
			L.remaining.visible = s.times == TimeDisplay::Remaining || both;
		}
		if (progRoom > 0) {
			L.progressVisible = true;
			L.progressRadius = 0;
			// A lower-third rule along the plate's foot, between the tab and the plate's end.
			L.progress = {plate.x + tab, plate.bottom() - progRoom, plate.w - tab, progRoom};
		}
		L.textColumn = {plate.x, plate.y, plate.w, plate.h - progRoom};
	};
	if (!stacked) {
		float x = C.x;
		if (art) {
			setArt(L, square(C.x, C.y, C.h), artR(s, u, C.h));
			x = L.art.right() + R(4 * u);
		}
		const float bandH = std::min(bandNeed, R(C.h * 0.48f));
		plates(x, C.y, C.right() - x, C.h - bandH, bandH);
		return;
	}
	// Square / Vertical: cover, plate and band stepped down the left edge, bottom-anchored.
	const bool vertical = s.layout == LayoutMode::Vertical;
	const float titleH = R(titleBlockHeight(tf, c.titleLines) + padT * 2 + progRoom);
	const float stackH = titleH + bandNeed;
	const float plateW = vertical ? C.w : R(C.w * 0.9f);
	float y = C.bottom() - stackH;
	if (art) {
		const float side = std::max(8.0f, std::min(vertical ? C.w : R(C.w * 0.62f), y - C.y));
		setArt(L, square(C.x, y - side, side), artR(s, u, side));
	}
	plates(C.x, y, plateW, titleH, bandNeed);
}

// ---------------------------------------------------------------------------
// Metro: a route line whose playhead is the real elapsed fraction.

void layoutMetro(Layout &L, const Style &s, LayoutContent &c)
{
	const float u = L.unit;
	const Rect C = L.card;
	const bool art = s.showArtwork && c.hasArtwork;
	L.cardRadius = std::min(R(s.cornerRadius * u), std::min(C.w, C.h) * 0.5f);
	const bool prog = hasProgress(s, c);
	const float lw = std::max(2.0f, R(s.progressHeight * u));
	const float station = R(lw * 1.5f + 2 * u);
	L.routeCorner = R(14 * u);
	auto straight = [&](float x0, float x1, float y) {
		L.route = {{R(x0 + station), R(y)}, {R(x1 - station), R(y)}};
	};
	auto finish = [&]() {
		if (L.route.size() < 2)
			return;
		L.progressVisible = true;
		Rect b{L.route[0].x, L.route[0].y, 0, 0};
		for (const Vec2 &p : L.route) {
			const float x0 = std::min(b.x, p.x), y0 = std::min(b.y, p.y);
			const float x1 = std::max(b.right(), p.x), y1 = std::max(b.bottom(), p.y);
			b = {x0, y0, x1 - x0, y1 - y0};
		}
		L.progress = {b.x, b.y - lw * 0.5f, std::max(1.0f, b.w), std::max(lw, b.h + lw)};
		L.progressRadius = lw * 0.5f;
	};
	if (s.layout == LayoutMode::CompactHorizontal || s.layout == LayoutMode::ExpandedHorizontal) {
		const bool compact = s.layout == LayoutMode::CompactHorizontal;
		const float p = R((compact ? 10 : 18) * u);
		float x = C.x + R(20 * u);
		if (art) {
			setArt(L, square(C.x + p, C.y + p, C.h - 2 * p), artR(s, u, C.h));
			x = L.art.right() + R((compact ? 16 : 22) * u);
		}
		const float right = C.right() - R(20 * u);
		const float th = !compact ? timeH(s, c, u) : 0.0f;
		const float lane = prog ? station * 2 + R(10 * u) + (th > 0 ? th + R(2 * u) : 0) : 0.0f;
		textOnly(L, s, c, {x, C.y + p, right - x, C.h - 2 * p - lane}, TextAlign::Left, compact ? 0.5f : 0.4f);
		if (prog) {
			const float y = R(std::min(C.bottom() - p - (th > 0 ? th + R(4 * u) : 0) - station, L.textColumn.bottom() + R(10 * u) + station));
			straight(x, right, y);
			if (th > 0)
				timesRow(L, s, c, x, R(y + station + R(4 * u)), right - x);
		}
		finish();
		return;
	}
	// Square / Vertical: the line enters at the top-left terminal and runs down the left
	// edge - in Square it turns and runs along the foot to the far terminal. The elapsed
	// time is posted at the first terminal, the remaining time at the last.
	const bool vertical = s.layout == LayoutMode::Vertical;
	const float p = R(20 * u);
	const Rect in = C.inset(p);
	L.titleWrap = true;
	const bool times = prog && showTimes(s, c);
	const FontSpec ft = scaled(s.timeFont, u);
	const float th = times ? lineHeightFor(ft) : 0.0f;
	const float tw = R(ft.sizePx * 3.6f);
	const float laneW = prog ? R(30 * u) : 0.0f;
	const float xl = R(in.x + station);
	const float x0 = in.x + laneW;
	const float top = in.y + (prog ? std::max(th, station * 2) + R(10 * u) : 0.0f);
	const float footY = R(in.bottom() - station);
	// Room the type needs, measured with the wrapped title.
	const float tail = prog ? (vertical ? std::max(th, station * 2) + R(10 * u) : station + R(8 * u) + th + R(8 * u)) : 0.0f;
	const float bottom = in.bottom() - tail;
	LayoutContent probe = c;
	fitText(s, probe, u, in.h * 0.36f);
	const float textH = textBlockHeight(s, probe, u) + R(12 * u);
	float y = top;
	if (art) {
		const float side = std::max(8.0f, std::min(in.right() - x0, bottom - textH - R(14 * u) - top));
		setArt(L, square(x0, top, side), artR(s, u, side));
		y = L.art.bottom() + R(14 * u);
	}
	textOnly(L, s, c, {x0, y, in.right() - x0, bottom - y}, TextAlign::Left, art ? 0.0f : 0.5f);
	if (prog) {
		const float y0 = R(in.y + station);
		if (vertical) {
			L.route = {{xl, y0}, {xl, footY}};
		} else {
			L.route = {{xl, y0}, {xl, footY}, {R(in.right() - station), footY}};
		}
		if (times) {
			// Elapsed beside the first terminal; remaining beside (Vertical) or above
			// (Square) the last.
			timeAt(L, true, xl + station + R(8 * u), R(y0 - th * 0.5f), tw, ft, TextAlign::Left);
			if (vertical)
				timeAt(L, false, xl + station + R(8 * u), R(footY - th * 0.5f), tw, ft, TextAlign::Left);
			else
				timeAt(L, false, R(in.right() - tw), R(footY - station - R(6 * u) - th), tw, ft, TextAlign::Right);
			L.elapsed.visible = s.times == TimeDisplay::Elapsed || s.times == TimeDisplay::Both;
			L.remaining.visible = s.times == TimeDisplay::Remaining || s.times == TimeDisplay::Both;
		}
	}
	finish();
}

// ---------------------------------------------------------------------------
// Paper: a printed page - masthead rules, an unframed photograph, headline and credits.

void layoutPaper(Layout &L, const Style &s, LayoutContent &c)
{
	const float u = L.unit;
	const Rect C = L.card;
	const bool art = s.showArtwork && c.hasArtwork;
	L.cardRadius = std::min(R(s.cornerRadius * u), std::min(C.w, C.h) * 0.5f);
	const bool compact = s.layout == LayoutMode::CompactHorizontal;
	// A masthead: a heavy ink rule over a hairline (role 8 heavy, role 9 hairline).
	auto masthead = [&](float x, float y, float w) {
		addPanel(L, {x, y, w, std::max(2.0f, R(2.5f * u))}, 0, 8);
		rule(L, x, y + std::max(2.0f, R(2.5f * u)) + R(3 * u), w);
		return y + std::max(2.0f, R(2.5f * u)) + R(3 * u) + std::max(1.0f, R(u));
	};
	// The photograph is printed straight on the stock: no border, no mount.
	auto photo = [&](const Rect &r) {
		L.feature2 = r;
		setArt(L, r, 0);
	};
	L.titleWrap = !compact;
	if (s.layout == LayoutMode::CompactHorizontal || s.layout == LayoutMode::ExpandedHorizontal) {
		const float p = R((compact ? 12 : 18) * u);
		float x = C.x + R(24 * u);
		if (art) {
			photo(square(C.x + p, C.y + p, C.h - 2 * p));
			x = L.art.right() + R((compact ? 16 : 22) * u);
		}
		const float right = C.right() - R(22 * u);
		if (compact) {
			group(L, s, c, {x, C.y + p, right - x, C.h - 2 * p}, TextAlign::Left, 0.5f, R(6 * u), true);
			return;
		}
		// Expanded: masthead on the photograph's top line, the type set beneath it and the
		// inked underline on its bottom line.
		const float top = masthead(x, C.y + p, right - x) + R(8 * u);
		const float bottom = C.bottom() - p;
		const float ph = rowH(s, c, u, false);
		fitText(s, c, u, bottom - top - (ph > 0 ? ph + R(8 * u) : 0));
		stackText(L, s, c, x, top, right - x, TextAlign::Left, false);
		if (ph > 0)
			progressRow(L, s, c, x, bottom, std::min(right - x, R(320 * u)), false);
		L.textColumn = {x, top, right - x, bottom - top};
		return;
	}
	const bool vertical = s.layout == LayoutMode::Vertical;
	const float p = R(22 * u);
	const Rect in = C.inset(p);
	const FontSpec tf = scaled(s.titleFont, u);
	const float ph = rowH(s, c, u, false);
	if (!vertical && art) {
		// Square: the photograph with a sidebar column of the artist and album beside it,
		// the headline and the inked underline across the page beneath.
		// The masthead runs across the whole page; the photograph keeps a sidebar wide enough
		// for the credits, and whatever height that leaves is shared above and below the
		// photograph-and-headline group so the page has no dead band.
		const float th = titleBlockHeight(tf, c.titleLines);
		const float below = R(12 * u) + th + (ph > 0 ? R(14 * u) + ph : 0.0f);
		const float y0 = masthead(in.x, in.y, in.w) + R(10 * u);
		const float side = std::max(8.0f, std::min(R(in.w * 0.55f), in.bottom() - y0 - below));
		const float slack = std::max(0.0f, in.bottom() - y0 - below - side);
		photo(square(in.x, y0 + R(slack * 0.5f), side));
		const float cx = L.art.right() + R(16 * u), cw = in.right() - cx;
		rule(L, cx, L.art.y, cw);
		float y = L.art.y + R(8 * u);
		const FontSpec af = scaled(s.artistFont, u), bf = scaled(s.albumFont, u);
		L.artistWrap = true; // a long band name takes two lines in the column, not a marquee
		if (c.hasArtist) {
			L.artist = box(cx, y, cw, af);
			if (c.artistLines > 1) {
				L.artist.lines = 2;
				L.artist.rect.h = titleBlockHeight(af, 2);
			}
			y += L.artist.rect.h + R(6 * u);
		}
		if (s.showAlbum && c.hasAlbum)
			L.album = box(cx, y, cw, bf);
		float ty = L.art.bottom() + R(12 * u);
		L.title = box(in.x, ty, in.w, tf);
		L.title.lines = c.titleLines;
		L.title.rect.h = th;
		ty += th;
		if (ph > 0)
			progressRow(L, s, c, in.x, in.bottom(), in.w, false);
		L.textColumn = {in.x, L.art.bottom(), in.w, in.bottom() - L.art.bottom()};
		return;
	}
	// Vertical: a full page - masthead, the photograph, headline, credits, underline.
	float y = masthead(in.x, in.y, in.w) + R(10 * u);
	if (art) {
		LayoutContent probe = c;
		fitText(s, probe, u, in.h * 0.3f);
		const float textH = textBlockHeight(s, probe, u) + (ph > 0 ? ph + R(12 * u) : 0.0f) + R(14 * u);
		const float side = std::max(8.0f, std::min(in.w, in.bottom() - y - textH));
		photo(square(in.x + (in.w - side) * 0.5f, y, side));
		y = L.art.bottom() + R(14 * u);
	}
	group(L, s, c, {in.x, y, in.w, in.bottom() - y}, TextAlign::Left, art ? 0.0f : 0.5f, R(12 * u), false);
	if (art && ph > 0 && L.progressVisible) {
		// The underline sits on the page's foot, not under the last line.
		const float dy = in.bottom() - (L.progress.bottom() + (L.elapsed.visible || L.remaining.visible ? lineHeightFor(scaled(s.timeFont, u)) + R(7 * u) : 0.0f));
		if (dy > 0) {
			L.progress.y += R(dy);
			L.elapsed.rect.y += R(dy);
			L.remaining.rect.y += R(dy);
		}
	}
}

// ---------------------------------------------------------------------------
// Kinetic: type as the hero (two lines when it needs them), the artist set on an
// accent chip; Square sets the cover as an offset anchor top right.

void layoutKinetic(Layout &L, const Style &s, LayoutContent &c)
{
	const float u = L.unit;
	const Rect C = L.card;
	const bool art = s.showArtwork && c.hasArtwork;
	L.cardRadius = std::min(R(s.cornerRadius * u), std::min(C.w, C.h) * 0.5f);
	const bool compact = s.layout == LayoutMode::CompactHorizontal;
	L.titleWrap = !compact;
	FontSpec tf = scaled(s.titleFont, u);
	const FontSpec af = scaled(s.artistFont, u);
	// Compact/Expanded set the headline on one long line: tighten it optically (-1.5%).
	if (s.layout == LayoutMode::CompactHorizontal || s.layout == LayoutMode::ExpandedHorizontal)
		tf.trackingEm -= 0.015f;
	const float bp = R((compact ? 3 : 6) * u); // chip padding around the artist
	auto type = [&](const Style &st, const Rect &a, float v) {
		// Title, then the artist on its chip, then album/timeline in a quiet row.
		fitText(st, c, u, a.h);
		const float th = titleBlockHeight(tf, c.titleLines), ah = c.hasArtist ? lineHeightFor(af) + 2 * bp : 0.0f;
		const float ph = rowH(st, c, u, true);
		const bool album = st.showAlbum && c.hasAlbum;
		const FontSpec bf = scaled(st.albumFont, u);
		float g1 = R(8 * u), g2 = R(12 * u);
		auto sum = [&]() {
			return th + (ah > 0 ? ah + g1 : 0) + (st.showAlbum && c.hasAlbum ? lineHeightFor(bf) + R(6 * u) : 0) + (ph > 0 ? ph + g2 : 0);
		};
		float total = sum();
		if (total > a.h && album) {
			c.hasAlbum = false;
			total = sum();
		}
		if (total > a.h) {
			// Tight (Compact): close the gaps before anything leaves the card.
			g1 = R(3 * u);
			g2 = R(6 * u);
			total = sum();
		}
		float y = total >= a.h ? a.y : a.y + R((a.h - total) * v);
		L.title = box(a.x, y, a.w, tf);
		L.title.lines = c.titleLines;
		L.title.rect.h = th;
		y += th + g1;
		if (ah > 0) {
			L.artist = box(a.x + bp + R(4 * u), y + bp, a.w - 2 * bp - R(8 * u), af);
			L.feature = {a.x, y, a.w, ah}; // chip (width fitted to the name on screen)
			y += ah;
		}
		if (st.showAlbum && c.hasAlbum) {
			L.album = box(a.x, y + R(6 * u), a.w, bf);
			y += R(6 * u) + lineHeightFor(bf);
		}
		if (ph > 0)
			progressRow(L, st, c, a.x, y + g2 + ph, a.w, true);
		L.textColumn = {a.x, L.title.rect.y, a.w, total};
	};
	if (s.layout == LayoutMode::CompactHorizontal || s.layout == LayoutMode::ExpandedHorizontal) {
		const float p = R((compact ? 10 : 12) * u);
		float x0 = C.x + R(20 * u), x1 = C.right() - R(20 * u);
		if (art) {
			if (compact) {
				setArt(L, square(C.x + p, C.y + p, C.h - 2 * p), artR(s, u, C.h));
				x0 = L.art.right() + R(16 * u);
			} else {
				// The cover anchors the far end; the title owns the field.
				setArt(L, square(C.right() - p - (C.h - 2 * p), C.y + p, C.h - 2 * p), artR(s, u, C.h));
				x1 = L.art.x - R(22 * u);
				x0 = C.x + R(24 * u);
			}
		}
		type(s, {x0, C.y + p, x1 - x0, C.h - 2 * p}, 0.5f);
		return;
	}
	const bool vertical = s.layout == LayoutMode::Vertical;
	const float p = R(22 * u);
	const Rect in = C.inset(p);
	if (vertical || !art) {
		// Vertical: the cover across the top, the title directly under it.
		float y = in.y;
		if (art) {
			LayoutContent probe = c;
			fitText(s, probe, u, in.h * 0.4f);
			const float need = titleBlockHeight(tf, c.titleLines) + lineHeightFor(af) + 2 * bp + R(8 * u) + rowH(s, c, u, true) + R(12 * u) +
					   (s.showAlbum && probe.hasAlbum ? lineHeightFor(scaled(s.albumFont, u)) + R(6 * u) : 0.0f);
			const float side = std::max(8.0f, std::min(in.w, in.h - need - R(18 * u)));
			setArt(L, square(in.x, in.y, side), artR(s, u, side));
			y = L.art.bottom() + R(18 * u);
		}
		type(s, {in.x, y, in.w, in.bottom() - y}, art ? 0.0f : 0.5f);
		return;
	}
	// Square: the cover as an offset anchor top right; the album and times set quietly at
	// top left; the title (two lines when needed) and the chip on the foot.
	const float side = R(std::min(in.w * 0.46f, in.h * 0.46f));
	setArt(L, square(in.right() - side, in.y, side), artR(s, u, side));
	const float lx = in.x, lw = L.art.x - R(16 * u) - in.x;
	float ly = in.y;
	const FontSpec bf = scaled(s.albumFont, u), tm = scaled(s.timeFont, u);
	if (s.showAlbum && c.hasAlbum) {
		L.album = box(lx, ly, lw, bf);
		ly += lineHeightFor(bf) + R(10 * u);
	}
	if (showTimes(s, c)) {
		const bool el = s.times != TimeDisplay::Remaining, re = s.times != TimeDisplay::Elapsed;
		if (el) {
			timeAt(L, true, lx, ly, lw, tm, TextAlign::Left);
			ly += lineHeightFor(tm);
		}
		if (re)
			timeAt(L, false, lx, ly, lw, tm, TextAlign::Left);
		L.elapsed.visible = el;
		L.remaining.visible = re;
	}
	Style bare = s;
	bare.showAlbum = false;
	bare.times = TimeDisplay::Hidden;
	const TextBox keepAlbum = L.album, e0 = L.elapsed, r0 = L.remaining;
	const float top = L.art.bottom() + R(16 * u);
	type(bare, {in.x, top, in.w, in.bottom() - top}, 1.0f);
	L.album = keepAlbum;
	L.elapsed = e0;
	L.remaining = r0;
	L.textColumn = {in.x, in.y, in.w, in.h};
}

// ---------------------------------------------------------------------------
// Oscillo: cover, type and an inset scope showing the selected source's waveform.

void layoutOscillo(Layout &L, const Style &s, LayoutContent &c)
{
	const float u = L.unit;
	const Rect C = L.card;
	const bool art = s.showArtwork && c.hasArtwork;
	L.cardRadius = std::min(R(s.cornerRadius * u), std::min(C.w, C.h) * 0.5f);
	if (s.layout == LayoutMode::CompactHorizontal || s.layout == LayoutMode::ExpandedHorizontal) {
		const bool compact = s.layout == LayoutMode::CompactHorizontal;
		const float p = R((compact ? 10 : 16) * u);
		float x = C.x + R(18 * u);
		if (art) {
			setArt(L, square(C.x + p, C.y + p, C.h - 2 * p), artR(s, u, C.h));
			x = L.art.right() + R(16 * u);
		}
		// Expanded gives the title about 45 px more than the scope used to leave it, so
		// common 24-28 character titles fit; the scope keeps about a third of the card.
		const float sw = R(C.w * (compact ? 0.3f : 0.32f));
		L.feature = {C.right() - p - sw, C.y + p, sw, C.h - 2 * p};
		const float gut = R((compact ? 16 : 14) * u);
		group(L, s, c, {x, C.y + p, L.feature.x - gut - x, C.h - 2 * p}, TextAlign::Left, 0.5f, R((compact ? 8 : 12) * u), true);
		return;
	}
	const bool vertical = s.layout == LayoutMode::Vertical;
	L.titleWrap = true;  // Square/Vertical have the height for a second title line
	const float p = R(18 * u);
	const Rect in = C.inset(p);
	const float ph = rowH(s, c, u, true);
	const float scopeH = R(in.h * (vertical ? 0.28f : 0.3f));
	const float bottomH = scopeH + (ph > 0 ? ph + R(12 * u) : 0);
	if (vertical) {
		LayoutContent probe = c;
		fitText(s, probe, u, in.h * 0.26f);
		const float textH = textBlockHeight(s, probe, u);
		float y = in.y;
		if (art) {
			const float side = std::max(8.0f, std::min(in.w, in.h - bottomH - textH - R(32 * u)));
			setArt(L, square(in.cx() - side * 0.5f, in.y, side), artR(s, u, side));
			y = L.art.bottom() + R(16 * u);
		}
		textOnly(L, s, c, {in.x, y, in.w, in.bottom() - bottomH - R(16 * u) - y}, TextAlign::Left, art ? 0.0f : 0.5f);
	} else {
		// Cover and type side by side over a full-width scope strip.
		const float topH = in.h - bottomH - R(16 * u);
		float x = in.x;
		if (art) {
			// A slightly smaller cover and a tighter gap leave the title column about 20 px
			// more, so common titles fit their two lines.
			setArt(L, square(in.x, in.y, std::min(topH, R(in.w * 0.43f))), artR(s, u, topH));
			x = L.art.right() + R(12 * u);
		}
		// Square: the type hangs from the cover's top edge; the scope spans the foot.
		textOnly(L, s, c, {x, in.y, in.right() - x, topH}, TextAlign::Left, art ? 0.0f : 0.5f);
	}
	L.feature = {in.x, in.bottom() - bottomH, in.w, scopeH};
	if (ph > 0)
		progressRow(L, s, c, in.x, in.bottom(), in.w, true);
}

// ---------------------------------------------------------------------------
// Duotone: two solid fields; the cover sits in one, the type in the other.

void layoutDuotone(Layout &L, const Style &s, LayoutContent &c)
{
	const float u = L.unit;
	const Rect C = L.card;
	const bool art = s.showArtwork && c.hasArtwork;
	L.cardRadius = std::min(R(s.cornerRadius * u), std::min(C.w, C.h) * 0.5f);
	// The progress is an inset instrument in the light field, at least 3 px tall, with an
	// ink fill on a darker-than-paper track (raster_studio.cpp checks both against field B).
	const float ph = hasProgress(s, c) ? std::max(3.0f, R(std::max(3.0f, s.progressHeight) * u)) : 0.0f;
	auto bar = [&](float x, float y, float w) {
		L.progressVisible = true;
		L.progressRadius = ph * 0.5f;
		L.progress = {x, y, w, ph};
	};
	if (s.layout == LayoutMode::CompactHorizontal || s.layout == LayoutMode::ExpandedHorizontal) {
		const bool compact = s.layout == LayoutMode::CompactHorizontal;
		const float p = R((compact ? 10 : 18) * u);
		const float fieldW = art ? R(C.h + (compact ? 22 : 56) * u) : R(C.w * 0.12f);
		L.split = C.x + fieldW;
		L.splitVertical = true;
		if (art) {
			setArt(L, square(C.x + p, C.y + p, C.h - 2 * p), 0);
		}
		const float x = L.split + R((compact ? 16 : 26) * u);
		const float tw = C.right() - R(20 * u) - x;
		const float th = compact ? 0.0f : timeH(s, c, u);
		const float gap = ph > 0 ? ph + R((compact ? 7 : 9) * u) : 0;
		textOnly(L, s, c, {x, C.y + p, tw, C.h - 2 * p - gap - (th > 0 ? th + R(6 * u) : 0)}, TextAlign::Left, 0.5f);
		if (th > 0)
			timesRow(L, s, c, x, R(C.bottom() - p - th), tw);
		if (ph > 0)
			bar(x, R(C.bottom() - p - (th > 0 ? th + R(6 * u) : 0) - ph), tw);
		return;
	}
	// Square / Vertical: the cover centred in field A; the type below it in field B, the
	// title on two lines when it needs them; the progress inset above the times.
	const bool vertical = s.layout == LayoutMode::Vertical;
	L.splitVertical = false;
	L.titleWrap = true;
	const FontSpec tf = scaled(s.titleFont, u);
	LayoutContent probe = c;
	fitText(s, probe, u, C.h * 0.3f);
	const float th = timeH(s, c, u);
	const float p = R((vertical ? 20 : 16) * u);
	const float barH = ph > 0 ? ph + R(8 * u) : 0;
	const float textH = textBlockHeight(s, probe, u) + (titleBlockHeight(tf, 2) - lineHeightFor(tf)) + th + barH + R(36 * u);
	float fieldH = art ? std::max(R(C.h * 0.42f), std::min(C.h - textH, R(C.w * (vertical ? 1.0f : 0.8f)))) : R(C.h * 0.22f);
	L.split = C.y + fieldH;
	if (art) {
		const float side = std::max(8.0f, std::min(C.w - 2 * p, fieldH - 2 * p));
		setArt(L, square(C.cx() - side * 0.5f, C.y + R((fieldH - side) * 0.5f), side), 0);
	}
	const float top = L.split + R(14 * u);
	const Rect a{C.x + p, top, C.w - 2 * p, C.bottom() - top - R(14 * u)};
	const float timesY = R(a.bottom() - th);
	const float barY = R((th > 0 ? timesY - R(6 * u) : a.bottom()) - ph);
	textOnly(L, s, c, {a.x, a.y, a.w, barY - R(8 * u) - a.y}, TextAlign::Left, 0.0f);
	if (th > 0)
		timesRow(L, s, c, a.x, timesY, a.w);
	if (ph > 0)
		bar(a.x, barY, a.w);
}

// ---------------------------------------------------------------------------
// Parallax: three planes. A back plate (the card's own silhouette) set in from the cover
// so the cover overhangs it; the cover raised above it with a cast shadow of its own; and
// a text plane that crosses the plate's edge. The cover stays whole: nothing sits on it.

void layoutParallax(Layout &L, const Style &s, LayoutContent &c)
{
	const float u = L.unit;
	const Rect C = L.card;
	const bool art = s.showArtwork && c.hasArtwork;
	L.cardRadius = std::min(R(s.cornerRadius * u), std::min(C.w, C.h) * 0.5f);
	L.panelSilhouette = true;
	const bool compact = s.layout == LayoutMode::CompactHorizontal;
	L.titleWrap = !compact;
	auto plate = [&](const Rect &r) { addPanel(L, r, L.cardRadius, 1); };
	if (s.layout == LayoutMode::CompactHorizontal || s.layout == LayoutMode::ExpandedHorizontal) {
		const float lift = R((compact ? 9 : 14) * u);
		if (!art) {
			plate({C.x, C.y + lift, C.w - R(12 * u), C.h - 2 * lift});
			const Rect plane{C.x + R(14 * u), C.y + R(lift * 0.5f), C.w - R(14 * u), C.h - lift};
			L.feature2 = plane;
			group(L, s, c, plane.inset(R(16 * u), R((compact ? 6 : 12) * u)), TextAlign::Left, 0.5f, R((compact ? 8 : 12) * u), compact);
			return;
		}
		setArt(L, square(C.x, C.y, C.h), artR(s, u, C.h));
		const float px = C.x + R(C.h * 0.42f);
		plate({px, C.y + lift, C.right() - R((compact ? 8 : 12) * u) - px, C.h - 2 * lift});
		// The plane starts inside the plate (plate showing above it and to its right) and
		// crosses the plate's foot.
		const float x = L.art.right() + R((compact ? 12 : 18) * u);
		const float top = C.y + lift + R((compact ? 7 : 12) * u);
		const Rect plane{x, top, C.right() - R((compact ? 18 : 26) * u) - x, C.bottom() - top};
		L.feature2 = plane;
		group(L, s, c, plane.inset(R((compact ? 14 : 18) * u), R((compact ? 6 : 12) * u)), TextAlign::Left, 0.5f, R((compact ? 8 : 12) * u), compact);
		return;
	}
	const bool vertical = s.layout == LayoutMode::Vertical;
	const float gap = R(12 * u), pad = R(14 * u);
	if (!art) {
		plate({C.x, C.y, C.w - R(10 * u), C.h});
		const Rect plane = Rect{C.x + R(14 * u), C.y + R(24 * u), C.w - R(14 * u), C.h - R(48 * u)};
		L.feature2 = plane;
		group(L, s, c, plane.inset(R(18 * u), pad), TextAlign::Left, 0.5f, gap, false);
		return;
	}
	// The plane's height decides the cover's: text, then the bar, inside the plane's padding.
	Style bare = s;
	if (!vertical)
		bare.times = TimeDisplay::Hidden; // Square sets the times large on the plate instead
	LayoutContent probe = c;
	fitText(bare, probe, u, C.h * 0.45f);
	const float planeH = textBlockHeight(bare, probe, u) + (rowH(bare, c, u, false) > 0 ? gap + rowH(bare, c, u, false) : 0.0f) + 2 * pad;
	// (The plane starts 14u under the cover and stops 8u short of the foot.)
	const float side = std::max(8.0f, std::min(C.w * (vertical ? 0.86f : 0.64f), C.h - planeH - R(24 * u)));
	setArt(L, square(C.x, C.y, side), artR(s, u, side));
	const float px = C.x + R(side * (vertical ? 0.14f : 0.2f)), py = C.y + R(side * 0.22f);
	// Vertical runs the plate 7u further past the cover so its offset reads as a separate plane.
	plate({px, py, C.right() - R((vertical ? 3 : 10) * u) - px, C.bottom() - py});
	const float planeX = C.x + R(side * (vertical ? 0.05f : 0.08f));
	const float planeY = L.art.bottom() + R(14 * u);
	const Rect plane{planeX, planeY, C.right() - planeX, std::max(8.0f, C.bottom() - R(8 * u) - planeY)};
	L.feature2 = plane;
	group(L, bare, c, plane.inset(R(18 * u), pad), TextAlign::Left, 0.5f, gap, false);
	if (!vertical && showTimes(s, c)) {
		// Square: elapsed and remaining set large on the plate beside the cover, on its foot.
		FontSpec big = scaled(s.timeFont, u);
		big.sizePx = std::round(big.sizePx * 1.7f);
		const float tx = L.art.right() + R(14 * u), tw = C.right() - R(10 * u) - R(14 * u) - tx;
		const float lh = lineHeightFor(big);
		const bool el = s.times != TimeDisplay::Remaining, re = s.times != TimeDisplay::Elapsed;
		float ty = L.art.bottom() - R(4 * u) - lh * ((el ? 1 : 0) + (re ? 1 : 0));
		if (el) {
			timeAt(L, true, tx, ty, tw, big, TextAlign::Right);
			ty += lh;
		}
		if (re)
			timeAt(L, false, tx, ty, tw, big, TextAlign::Right);
		L.elapsed.visible = el;
		L.remaining.visible = re;
	}
}

// ---------------------------------------------------------------------------
// Cutout: no card; cover, type and rail float on their own.

void layoutCutout(Layout &L, const Style &s, LayoutContent &c)
{
	const float u = L.unit;
	const Rect C = L.card.inset(R(4 * u));
	const bool art = s.showArtwork && c.hasArtwork;
	L.cardRadius = 0;
	if (s.layout == LayoutMode::CompactHorizontal || s.layout == LayoutMode::ExpandedHorizontal) {
		const bool compact = s.layout == LayoutMode::CompactHorizontal;
		float x = C.x;
		if (art) {
			const float side = C.h - R((compact ? 6 : 10) * u);
			setArt(L, square(C.x, C.y, side), artR(s, u, side));
			x = L.art.right() + R((compact ? 18 : 28) * u);
		}
		// The type column - and the rail with it - stops at a readable measure instead of
		// running the full width of the source.
		const float colW = std::min(C.right() - x, R((compact ? 300 : 360) * u));
		group(L, s, c, {x, C.y, colW, C.h - R(6 * u)}, TextAlign::Left, 0.5f, R((compact ? 10 : 14) * u), compact);
		return;
	}
	const bool vertical = s.layout == LayoutMode::Vertical;
	LayoutContent probe = c;
	fitText(s, probe, u, C.h * 0.3f);
	const float textH = textBlockHeight(s, probe, u) + rowH(s, c, u, false) + R(36 * u);
	float y = C.y;
	if (art) {
		const float side = std::max(8.0f, std::min(C.w * (vertical ? 0.96f : 0.7f), C.h - textH));
		setArt(L, square(vertical ? C.x : C.cx() - side * 0.5f, C.y, side), artR(s, u, side));
		y = L.art.bottom() + R(22 * u);
	}
	// The type and the rail share the cover's width exactly.
	const float x = art ? L.art.x : C.x;
	group(L, s, c, {x, y, art ? L.art.w : C.w, C.bottom() - y}, TextAlign::Left, art ? 0.0f : 0.5f, R(14 * u), false);
}

// ---------------------------------------------------------------------------
// Cinema: the cover held whole inside a wider frame - letterboxed in the horizontal
// layouts and Square, a matted poster in Vertical - lit by its own soft extension, and
// a title card set like credits: the artist above the title.

void layoutCinema(Layout &L, const Style &s, LayoutContent &c)
{
	const float u = L.unit;
	const Rect C = L.card;
	const bool art = s.showArtwork && c.hasArtwork;
	L.cardRadius = std::min(R(s.cornerRadius * u), std::min(C.w, C.h) * 0.5f);
	// Letterbox: the cover centred between bars, the frame's sides the cover's own light.
	auto frame = [&](const Rect &f) {
		L.feature = f;
		const float bar = std::max(2.0f, R(f.h * 0.06f));
		const float side = std::max(8.0f, std::min(f.w, f.h - 2 * bar));
		setArt(L, square(f.cx() - side * 0.5f, f.cy() - side * 0.5f, side), 0);
	};
	if (s.layout == LayoutMode::CompactHorizontal || s.layout == LayoutMode::ExpandedHorizontal) {
		const bool compact = s.layout == LayoutMode::CompactHorizontal;
		L.titleWrap = !compact;
		const float p = R((compact ? 8 : 14) * u);
		float x = C.x + R(24 * u);
		if (art) {
			const float fh = C.h - 2 * p;
			frame({C.x + p, C.y + p, R(fh * 1.78f), fh}); // a 16:9 strip
			x = L.feature.right() + R((compact ? 18 : 30) * u);
		}
		group(L, s, c, {x, C.y + p, C.right() - R(24 * u) - x, C.h - 2 * p}, TextAlign::Left, 0.5f, R((compact ? 8 : 14) * u), compact, true);
		return;
	}
	L.titleWrap = true;
	const bool vertical = s.layout == LayoutMode::Vertical;
	const float p = R(16 * u);
	const FontSpec tf = scaled(s.titleFont, u);
	LayoutContent probe = c;
	fitText(s, probe, u, C.h * 0.34f);
	const float textH = textBlockHeight(s, probe, u) + (titleBlockHeight(tf, 2) - lineHeightFor(tf)) + rowH(s, c, u, false) + R(50 * u);
	float y = C.y + R(28 * u);
	if (art) {
		const float fw = C.w - 2 * p;
		if (vertical) {
			// A poster: the cover in a matte of its own light, a little more below than above.
			const float fh = std::max(8.0f, std::min(C.h - textH - p, R(fw * 1.2f)));
			L.feature = {C.x + p, C.y + p, fw, fh};
			const float side = std::max(8.0f, std::min(fw - R(28 * u), fh - R(28 * u)));
			setArt(L, square(L.feature.cx() - side * 0.5f, L.feature.y + R((fh - side) * 0.42f), side), 0);
		} else {
			// Square: a wide scope frame over a deep lower title area.
			// About 1.6:1 (was 1.9:1): a taller window, so the whole cover reads at stream scale.
			frame({C.x + p, C.y + p, fw, std::max(8.0f, std::min(C.h - textH - p, R(fw / 1.6f)))});
		}
		y = L.feature.bottom() + R(18 * u);
	}
	group(L, s, c, {C.x + R(24 * u), y, C.w - R(48 * u), C.bottom() - R(18 * u) - y}, TextAlign::Center, 0.5f, R(14 * u), false, true);
}

// ---------------------------------------------------------------------------
// Ticket: printed stock - a body and a stub on either side of a perforated seam with
// real notches, each inside its own printed border; the stub carries the times and bar.

void layoutTicket(Layout &L, const Style &s, LayoutContent &c)
{
	const float u = L.unit;
	const Rect C = L.card;
	const bool art = s.showArtwork && c.hasArtwork;
	L.cardRadius = std::min(R(s.cornerRadius * u), std::min(C.w, C.h) * 0.5f);
	const bool prog = hasProgress(s, c);
	L.notchRadius = R(8 * u);
	if (s.layout == LayoutMode::CompactHorizontal || s.layout == LayoutMode::ExpandedHorizontal) {
		const bool compact = s.layout == LayoutMode::CompactHorizontal;
		L.titleWrap = !compact;
		const float p = R((compact ? 12 : 18) * u);
		const float stubW = prog ? R((compact ? 92 : 148) * u) : 0.0f;
		L.splitVertical = true;
		L.split = C.right() - stubW;
		if (prog) {
			L.notches = {{L.split, C.y}, {L.split, C.bottom()}};
			const Rect stub{L.split, C.y, stubW, C.h};
			L.feature = stub;
			const float sp = R((compact ? 14 : 26) * u);
			if (showTimes(s, c)) {
				const FontSpec tf = scaled(s.timeFont, u);
				const float th = lineHeightFor(tf);
				const bool both = s.times == TimeDisplay::Both;
				const float total = th * (both ? 2 : 1) + R(4 * u) + R(12 * u);
				float y = R(stub.cy() - total * 0.5f);
				L.elapsed = box(stub.x + sp, y, stub.w - 2 * sp, tf, TextAlign::Left);
				L.elapsed.visible = s.times != TimeDisplay::Remaining;
				if (L.elapsed.visible)
					y += th + R(4 * u);
				L.remaining = box(stub.x + sp, y, stub.w - 2 * sp, tf, TextAlign::Left);
				L.remaining.visible = s.times != TimeDisplay::Elapsed;
				if (L.remaining.visible)
					y += th;
				plainBar(L, s, c, stub.x + sp, y + R(10 * u), stub.w - 2 * sp);
			} else {
				plainBar(L, s, c, stub.x + sp, R(stub.cy()), stub.w - 2 * sp);
			}
		}
		float x = C.x + R(20 * u);
		if (art) {
			setArt(L, square(C.x + p, C.y + p, C.h - 2 * p), artR(s, u, C.h));
			x = L.art.right() + R((compact ? 14 : 20) * u);
		}
		textOnly(L, s, c, {x, C.y + p, L.split - R(16 * u) - x, C.h - 2 * p}, TextAlign::Left, 0.5f);
		return;
	}
	const bool vertical = s.layout == LayoutMode::Vertical;
	L.titleWrap = true;
	const float stubH = prog ? R(std::max(60 * u, (showTimes(s, c) ? timeH(s, c, u) + 44 * u : 44 * u))) : 0.0f;
	L.splitVertical = false;
	L.split = C.bottom() - stubH;
	if (prog) {
		L.notches = {{C.x, L.split}, {C.right(), L.split}};
		const Rect stub{C.x, L.split, C.w, stubH};
		L.feature = stub;
		const float sp = R(24 * u);
		const float th = timeH(s, c, u);
		if (th > 0) {
			timesRow(L, s, c, stub.x + sp, R(stub.y + (stubH - th) * 0.5f), stub.w - 2 * sp);
			const float tw = L.elapsed.rect.w;
			plainBar(L, s, c, stub.x + sp + tw + R(8 * u), R(stub.cy() - s.progressHeight * u * 0.5f), stub.w - 2 * sp - 2 * tw - R(16 * u));
		} else {
			plainBar(L, s, c, stub.x + sp, R(stub.cy()), stub.w - 2 * sp);
		}
	}
	// The body: the cover centred inside the printed border with the type centred under it,
	// the pair sized together so the body has no slack.
	const Rect inner = Rect{C.x, C.y, C.w, L.split - C.y}.inset(R(24 * u));
	LayoutContent probe = c;
	fitText(s, probe, u, inner.h * 0.38f);
	const float textH = textBlockHeight(s, probe, u);
	const float gap = R(14 * u);
	float y = inner.y;
	if (art) {
		const float side = std::max(8.0f, std::min(inner.w * (vertical ? 0.9f : 0.66f), inner.h - textH - gap));
		const float top = R(inner.y + std::max(0.0f, inner.h - side - gap - textH) * 0.5f);
		setArt(L, square(C.cx() - side * 0.5f, top, side), artR(s, u, side));
		y = L.art.bottom() + gap;
	}
	textOnly(L, s, c, {inner.x, y, inner.w, inner.bottom() - y}, TextAlign::Center, art ? 0.0f : 0.5f);
}

} // namespace

float routeLength(const Layout &L)
{
	float len = 0;
	const size_t n = L.route.size();
	for (size_t i = 1; i < n; ++i)
		len += std::hypot(L.route[i].x - L.route[i - 1].x, L.route[i].y - L.route[i - 1].y);
	// Each rounded junction is shorter than its two straight legs by (2 - pi/2) r.
	if (n > 2)
		len -= static_cast<float>(n - 2) * (2.0f - 1.5707963f) * L.routeCorner;
	return std::max(0.0f, len);
}

Vec2 routePoint(const Layout &L, float f)
{
	const size_t n = L.route.size();
	if (n == 0)
		return {};
	if (n == 1)
		return L.route[0];
	f = std::clamp(std::isfinite(f) ? f : 0.0f, 0.0f, 1.0f);
	float want = routeLength(L) * f;
	const float r = L.routeCorner;
	// Walk legs; each inner junction replaces r of both neighbouring legs with a quarter arc.
	for (size_t i = 1; i < n; ++i) {
		const Vec2 a = L.route[i - 1], b = L.route[i];
		const float legLen = std::hypot(b.x - a.x, b.y - a.y);
		const float dx = legLen > 0 ? (b.x - a.x) / legLen : 0, dy = legLen > 0 ? (b.y - a.y) / legLen : 0;
		const float s0 = i > 1 ? r : 0.0f;
		const float s1 = i + 1 < n ? r : 0.0f;
		const float straight = std::max(0.0f, legLen - s0 - s1);
		if (want <= straight || (i + 1 == n)) {
			const float t = std::min(want, straight) + s0;
			return {a.x + dx * t, a.y + dy * t};
		}
		want -= straight;
		// The arc to the next leg.
		const Vec2 c2 = L.route[i + 1];
		const float l2 = std::hypot(c2.x - b.x, c2.y - b.y);
		const float ex = l2 > 0 ? (c2.x - b.x) / l2 : 0, ey = l2 > 0 ? (c2.y - b.y) / l2 : 0;
		const float arc = 1.5707963f * r;
		if (want <= arc) {
			const float th = arc > 0 ? want / arc * 1.5707963f : 0.0f;
			// Centre of the arc: back from the corner along d by r, then along e by r.
			const Vec2 cen{b.x - dx * r + ex * r, b.y - dy * r + ey * r};
			// Start point relative to the centre is -e*r; rotate toward d.
			const float sx = -ex * r, sy = -ey * r;
			const float cs = std::cos(th), sn = std::sin(th);
			return {cen.x + sx * cs + dx * r * sn, cen.y + sy * cs + dy * r * sn};
		}
		want -= arc;
	}
	return L.route.back();
}

void layoutStudio(Layout &L, const Style &s, LayoutContent &c)
{
	switch (s.composition) {
	case Composition::Capsule: layoutCapsule(L, s, c); break;
	case Composition::Mosaic: layoutMosaic(L, s, c); break;
	case Composition::Aura: layoutAura(L, s, c); break;
	case Composition::Gallery: layoutGallery(L, s, c); break;
	case Composition::Index: layoutIndex(L, s, c); break;
	case Composition::Column: layoutColumn(L, s, c); break;
	case Composition::Cassette: layoutCassette(L, s, c); break;
	case Composition::Jewel: layoutJewel(L, s, c); break;
	case Composition::Radio: layoutRadio(L, s, c); break;
	case Composition::Terminal: layoutTerminal(L, s, c); break;
	case Composition::Broadcast: layoutBroadcast(L, s, c); break;
	case Composition::Metro: layoutMetro(L, s, c); break;
	case Composition::Paper: layoutPaper(L, s, c); break;
	case Composition::Kinetic: layoutKinetic(L, s, c); break;
	case Composition::Oscillo: layoutOscillo(L, s, c); break;
	case Composition::Duotone: layoutDuotone(L, s, c); break;
	case Composition::Parallax: layoutParallax(L, s, c); break;
	case Composition::Cutout: layoutCutout(L, s, c); break;
	case Composition::Cinema: layoutCinema(L, s, c); break;
	case Composition::Ticket: layoutTicket(L, s, c); break;
	default: break;
	}
	// Never leave a text column wider than the card it sits in.
	L.textColumn.w = std::max(0.0f, L.textColumn.w);
}

} // namespace tonearm
