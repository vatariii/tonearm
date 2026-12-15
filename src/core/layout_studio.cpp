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
float group(Layout &L, const Style &s, LayoutContent &c, const Rect &a, TextAlign al, float v, float gap, bool beside)
{
	const float u = L.unit;
	const float ph = rowH(s, c, u, beside);
	fitText(s, c, u, a.h - (ph > 0 ? ph + gap : 0));
	const float tb = textBlockHeight(s, c, u);
	const float total = tb + (ph > 0 ? gap + ph : 0);
	const float y = total >= a.h ? a.y : a.y + R((a.h - total) * v);
	const float bottom = stackText(L, s, c, a.x, y, a.w, al, false);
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
		group(L, s, c, {x, C.y + p, std::max(0.0f, right - x), C.h - 2 * p}, TextAlign::Left, 0.5f, R((compact ? 8 : 12) * u), compact);
		// The settled island: anchored to the top centre of the canvas.
		const float ph = compact ? R(std::max(36 * u, C.h * 0.5f)) : R(std::max(52 * u, C.h * 0.36f));
		const float pw = R(C.w * (compact ? 0.62f : 0.74f));
		L.pill = {R(C.cx() - pw * 0.5f), C.y, pw, ph};
		L.pillRadius = std::floor(ph * 0.5f);
		pillContent(!compact);
		return;
	}

	const bool vertical = s.layout == LayoutMode::Vertical;
	L.cardRadius = std::min(R((vertical ? 38 : 42) * u), std::min(C.w, C.h) * 0.5f);
	const float p = R(22 * u);
	const Rect in = C.inset(p);
	const float ph = rowH(s, c, u, false);
	const float gapP = R(12 * u);
	LayoutContent probe = c;
	fitText(s, probe, u, in.h * 0.36f);
	const float textH = textBlockHeight(s, probe, u) + (ph > 0 ? ph + gapP : 0);
	float y = in.y;
	if (art) {
		const float gap = R(16 * u);
		const float side = std::max(8.0f, std::min(in.w * (vertical ? 1.0f : 0.62f), in.h - textH - gap));
		setArt(L, square(C.cx() - side * 0.5f, in.y, side), R(s.artworkRadius * u * 1.8f));
		y = L.art.bottom() + gap;
	}
	group(L, s, c, {in.x, y, in.w, in.bottom() - y}, TextAlign::Center, art ? 0.0f : 0.5f, gapP, false);
	// Square rests at the centre; Vertical keeps a stable top anchor.
	const float pph = R(std::max(48 * u, std::min(C.w, C.h) * (vertical ? 0.17f : 0.16f)));
	const float pw = R(C.w * (vertical ? 0.92f : 0.84f));
	L.pill = {R(C.cx() - pw * 0.5f), vertical ? C.y : R(C.cy() - pph * 0.5f), pw, pph};
	L.pillRadius = std::floor(pph * 0.5f);
	pillContent(false);
}

// ---------------------------------------------------------------------------
// Mosaic: separate tiles with transparent gutters.

void layoutMosaic(Layout &L, const Style &s, LayoutContent &c)
{
	const float u = L.unit;
	const Rect C = L.card;
	const bool art = s.showArtwork && c.hasArtwork;
	const float g = R((s.layout == LayoutMode::CompactHorizontal ? 6 : 8) * u);
	const float r = std::min(R(s.cornerRadius * u), R(14 * u));
	const float tp = R(14 * u);
	L.panelSilhouette = true;
	L.cardRadius = r;
	const bool prog = hasProgress(s, c);
	const float ar = artR(s, u, C.h);

	if (s.layout == LayoutMode::CompactHorizontal || s.layout == LayoutMode::ExpandedHorizontal) {
		const bool compact = s.layout == LayoutMode::CompactHorizontal;
		float x0 = C.x;
		if (art) {
			setArt(L, square(C.x, C.y, C.h), ar);
			x0 = L.art.right() + g;
		}
		const float railH = prog ? (compact ? R(18 * u) : R(std::max(40 * u, rowH(s, c, u, true) + 20 * u))) : 0.0f;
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
		if (art) {
			const float side = std::min(C.w - (railW > 0 ? railW + g : 0), R(C.h * 0.64f));
			const float ax = railW > 0 ? C.x : R(C.cx() - side * 0.5f);
			setArt(L, square(ax, C.y, side), ar);
			top = L.art.bottom() + g;
			if (railW > 0) {
				// A tall timing tile beside the cover: the rail fills upward.
				const Rect rail{L.art.right() + g, C.y, C.right() - L.art.right() - g, side};
				addPanel(L, rail, r, 2);
				const float th = timeH(s, c, u);
				const float pw = std::max(2.0f, R(s.progressHeight * u * 1.5f));
				const float ty = rail.y + R(10 * u);
				float y0 = rail.y + R(14 * u), y1 = rail.bottom() - R(14 * u);
				if (th > 0) {
					const FontSpec tf = scaled(s.timeFont, u);
					L.elapsed = box(rail.x, ty, rail.w, tf, TextAlign::Center);
					L.remaining = box(rail.x, rail.bottom() - R(10 * u) - th, rail.w, tf, TextAlign::Center);
					L.elapsed.visible = s.times == TimeDisplay::Elapsed || s.times == TimeDisplay::Both;
					L.remaining.visible = s.times == TimeDisplay::Remaining || s.times == TimeDisplay::Both;
					y0 = ty + th + R(8 * u);
					y1 = L.remaining.rect.y - R(8 * u);
				}
				L.progressVisible = true;
				L.progressVertical = true;
				L.progress = {R(rail.cx() - pw * 0.5f), R(y0), pw, std::max(4.0f, R(y1 - y0))};
				L.progressRadius = pw * 0.5f;
			}
		}
		const Rect meta{C.x, top, C.w, C.bottom() - top};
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
	const float railH = prog ? R(std::max(44 * u, rowH(s, c, u, false) + 24 * u)) : 0.0f;
	float top = C.y;
	LayoutContent probe = c;
	fitText(s, probe, u, C.h * 0.26f);
	const float textTile = textBlockHeight(s, probe, u) + R(32 * u);
	if (art) {
		const float side = std::min(C.w, C.h - textTile - g - (railH > 0 ? railH + g : 0));
		setArt(L, square(C.cx() - side * 0.5f, C.y, side), ar);
		top = L.art.bottom() + g;
	}
	const Rect meta{C.x, top, C.w, C.bottom() - top - (railH > 0 ? railH + g : 0)};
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
		const float side = R(C.h * (compact ? 0.92f : 0.88f));
		setArt(L, square(C.x + R(2 * u), C.cy() - side * 0.5f, side), artR(s, u, side));
		const float panelH = R(C.h * (compact ? 0.9f : 0.8f));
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
	LayoutContent probe = c;
	fitText(s, probe, u, C.h * 0.34f);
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
// Gallery: a matted, framed cover and a wall caption.

void frameArt(Layout &L, const Style &s, const Rect &frame, float matK)
{
	const float u = L.unit;
	L.feature = frame; // outer edge of the frame
	const float rail = std::max(1.0f, R(2 * u));
	const float mat = std::max(R(4 * u), R(frame.w * matK));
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
	if (s.layout == LayoutMode::CompactHorizontal || s.layout == LayoutMode::ExpandedHorizontal) {
		const float p = R((compact ? 10 : 16) * u);
		float x = C.x + R(24 * u);
		if (art) {
			frameArt(L, s, square(C.x + p, C.y + p, C.h - 2 * p), compact ? 0.09f : 0.1f);
			x = L.feature.right() + R((compact ? 18 : 28) * u);
		}
		const Rect a{x, C.y + p + (art ? L.art.y - L.feature.y : 0), C.right() - R(24 * u) - x, C.h - 2 * p - 2 * (art ? L.art.y - L.feature.y : 0)};
		if (compact) {
			group(L, s, c, a, TextAlign::Left, 0.5f, R(8 * u), true);
			return;
		}
		// The caption hangs from the top of the image; the timeline sits on its bottom edge.
		const float ph = rowH(s, c, u, false);
		fitText(s, c, u, a.h - ph - R(14 * u));
		const float bottom = stackText(L, s, c, a.x, a.y, a.w, TextAlign::Left, false);
		if (ph > 0)
			progressRow(L, s, c, a.x, a.bottom(), std::min(a.w, R(300 * u)), false);
		L.textColumn = {a.x, a.y, a.w, std::max(bottom, a.bottom()) - a.y};
		return;
	}
	const bool vertical = s.layout == LayoutMode::Vertical;
	const float p = R((vertical ? 20 : 22) * u);
	const Rect in = C.inset(p);
	const float ph = rowH(s, c, u, false);
	LayoutContent probe = c;
	fitText(s, probe, u, in.h * 0.3f);
	const float capH = textBlockHeight(s, probe, u) + (ph > 0 ? ph + R(14 * u) : 0);
	const float gap = R(16 * u);
	float y = in.y, x = in.x, w = in.w;
	if (art) {
		const float side = std::max(8.0f, std::min(in.w, in.h - capH - gap));
		// Square hangs the work on the wall's left edge with its label beneath; Vertical
		// centres it.
		frameArt(L, s, square(vertical ? C.cx() - side * 0.5f : in.x, in.y, side), 0.08f);
		y = L.feature.bottom() + gap;
		// The caption aligns with the frame's outer edge.
		x = L.feature.x;
		w = in.right() - x;
	}
	group(L, s, c, {x, y, w, in.bottom() - y}, TextAlign::Left, art ? 0.0f : 0.5f, R(14 * u), false);
	if (art)
		trimProgress(L, std::min(w, std::max(L.feature.w, R(220 * u))));
}

// ---------------------------------------------------------------------------
// Index: a catalog record on a baseline grid with an index stripe.

void layoutIndex(Layout &L, const Style &s, LayoutContent &c)
{
	const float u = L.unit;
	const Rect C = L.card;
	const bool art = s.showArtwork && c.hasArtwork;
	L.cardRadius = std::min(R(s.cornerRadius * u), std::min(C.w, C.h) * 0.5f);
	const float stripeW = std::max(2.0f, R(3 * u));
	auto fields = [&](const Rect &a, bool beside, float v) {
		const float bottom = group(L, s, c, {a.x + stripeW + R(12 * u), a.y, a.w - stripeW - R(12 * u), a.h}, TextAlign::Left, v, R(10 * u), beside);
		const float top = L.textColumn.y;
		L.feature = {R(a.x), R(top + R(2 * u)), stripeW, std::max(4.0f, R(L.title.rect.bottom() - top - R(2 * u)))};
		// Hairlines group the record: under the title, and above the timeline.
		const float lx = L.title.rect.x;
		if (L.artist.visible)
			rule(L, lx, R((L.title.rect.bottom() + L.artist.rect.y) * 0.5f), a.right() - lx);
		if (L.progressVisible && !beside)
			rule(L, lx, R(L.progress.y - R(7 * u)), a.right() - lx);
		return bottom;
	};
	if (s.layout == LayoutMode::CompactHorizontal || s.layout == LayoutMode::ExpandedHorizontal) {
		const bool compact = s.layout == LayoutMode::CompactHorizontal;
		const float p = R((compact ? 10 : 16) * u);
		float x = C.x + R(18 * u);
		if (art) {
			setArt(L, square(C.x + p, C.y + p, C.h - 2 * p), artR(s, u, C.h));
			x = L.art.right() + R(16 * u);
			rule(L, L.art.right() + R(8 * u), C.y + p, 0); // placeholder keeps panel order stable
			L.panels.back().rect = {R(L.art.right() + R(8 * u)), C.y + p, std::max(1.0f, R(u)), C.h - 2 * p};
		}
		fields({x, C.y + p, C.right() - R(18 * u) - x, C.h - 2 * p}, compact, 0.5f);
		return;
	}
	const bool vertical = s.layout == LayoutMode::Vertical;
	const float p = R(20 * u);
	const Rect in = C.inset(p);
	LayoutContent probe = c;
	fitText(s, probe, u, in.h * 0.32f);
	const float textH = textBlockHeight(s, probe, u) + rowH(s, c, u, false) + R(24 * u);
	float y = in.y;
	if (art) {
		const float side = std::max(8.0f, std::min(in.w * (vertical ? 1.0f : 0.62f), in.h - textH - R(18 * u)));
		setArt(L, square(in.x, in.y, side), artR(s, u, side));
		y = L.art.bottom() + R(18 * u);
		rule(L, in.x, R(y - R(9 * u)), in.w);
	}
	fields({in.x, y, in.w, in.bottom() - y}, false, art ? 0.0f : 0.5f);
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
		// A colour spine runs the full height; the cover heads the field beside it (in
		// Square as a wide window across the field, cropped from the cover's centre).
		const float spine = R(30 * u);
		L.split = C.x + spine;
		const float x = L.split + R(18 * u);
		float y = C.y + R(18 * u);
		if (art) {
			const float side = C.right() - L.split;
			setArt(L, {L.split, C.y, side, std::min(side, C.h * 0.6f)}, 0);
			if (s.layout == LayoutMode::Square) {
				L.art.h = R(C.h * 0.5f);
				L.artFocusY = 0.5f;
			} else {
				L.art.h = L.art.w = std::min(L.art.w, L.art.h);
				L.art.x = R(C.right() - L.art.w);
			}
			y = L.art.bottom() + R(20 * u);
		}
		group(L, s, c, {x, y, C.right() - R(18 * u) - x, C.bottom() - R(18 * u) - y}, TextAlign::Left, art ? 0.0f : 0.5f, R(14 * u), false);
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
// Cassette: a shell with a label, a window and two reels (and a J-card above it
// in the stacked layouts).

void cassetteDevice(Layout &L, const Rect &shell, bool labelFull, float u)
{
	// Window across the lower middle, reels at a third from each end.
	const float ww = R(shell.w * 0.5f), wh = R(shell.h * 0.26f);
	const Rect win{R(shell.cx() - ww * 0.5f), R(shell.bottom() - shell.h * 0.12f - wh), ww, wh};
	L.feature = win;
	L.hubs[0] = {R(win.x + ww * 0.24f), R(win.cy())};
	L.hubs[1] = {R(win.right() - ww * 0.24f), R(win.cy())};
	L.hubRadius = std::max(3.0f, R(wh * 0.27f));
	const float d = L.hubs[1].x - L.hubs[0].x;
	L.packMin = L.hubRadius + std::max(1.0f, R(1.5f * u));
	L.packMax = std::max(L.packMin + 1.0f, std::min(d - L.packMin - R(3 * u), wh * 0.62f));
	const float lp = R(shell.h * 0.07f);
	L.feature2 = labelFull ? Rect{shell.x + lp, shell.y + lp, shell.w - 2 * lp, R(win.y - shell.y - lp - shell.h * 0.05f)}
			       : Rect{shell.x + lp, shell.y + lp, shell.w - 2 * lp, R(shell.h * 0.3f)};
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
		addPanel(L, C, L.cardRadius, 1);
		cassetteDevice(L, C, true, u);
		const Rect &lab = L.feature2;
		const float stripe = R(lab.h * 0.13f);
		float x = lab.x + R(14 * u);
		if (art) {
			setArt(L, square(lab.x + R(10 * u), lab.y + stripe + R(8 * u), lab.h - stripe - R(16 * u)), artR(s, u, lab.h));
			x = L.art.right() + R(14 * u);
		}
		// The times are a counter printed in the label's top-right corner.
		const float counter = hasProgress(s, c) && showTimes(s, c) ? R(scaled(s.timeFont, u).sizePx * 3.6f) * 2 + R(8 * u) : 0.0f;
		const float textRight = lab.right() - R(14 * u) - (counter > 0 ? counter + R(12 * u) : 0);
		textOnly(L, s, c, {x, lab.y + stripe, textRight - x, lab.h - stripe}, TextAlign::Left, 0.5f);
		// Timeline along the bottom of the shell, under the window.
		if (hasProgress(s, c)) {
			const Rect &w = L.feature;
			const float ph = std::max(1.0f, R(s.progressHeight * u));
			L.progressVisible = true;
			L.progressRadius = ph * 0.5f;
			L.progress = {w.x, R(w.bottom() + R(8 * u)), w.w, ph};
			if (counter > 0) {
				const float th = lineHeightFor(scaled(s.timeFont, u));
				timesRow(L, s, c, lab.right() - R(14 * u) - counter, R(L.title.rect.cy() - th * 0.5f), counter);
			}
		}
		return;
	}
	// Square and Vertical: the J-card (cover and titles) above the tape.
	const bool vertical = s.layout == LayoutMode::Vertical;
	const float g = R(10 * u);
	const float shellH = R(std::min(C.w / 1.62f, C.h * (vertical ? 0.4f : 0.52f)));
	const Rect shell{C.x, C.bottom() - shellH, C.w, shellH};
	const Rect card{C.x, C.y, C.w, shell.y - g - C.y};
	addPanel(L, card, L.cardRadius, 2);
	addPanel(L, shell, L.cardRadius, 1);
	cassetteDevice(L, shell, false, u);
	const float p = R(14 * u);
	if (vertical) {
		float y = card.y + p;
		LayoutContent probe = c;
		fitText(s, probe, u, card.h * 0.3f);
		const float th = textBlockHeight(s, probe, u) + R(12 * u);
		if (art) {
			const float side = std::max(8.0f, std::min(card.w - 2 * p, card.h - 2 * p - th));
			setArt(L, square(card.cx() - side * 0.5f, y, side), artR(s, u, side));
			y = L.art.bottom() + R(12 * u);
		}
		textOnly(L, s, c, {card.x + p, y, card.w - 2 * p, card.bottom() - p - y}, TextAlign::Center, art ? 0.0f : 0.5f);
	} else {
		float x = card.x + p;
		if (art) {
			setArt(L, square(card.x + p, card.y + p, card.h - 2 * p), artR(s, u, card.h));
			x = L.art.right() + R(16 * u);
		}
		textOnly(L, s, c, {x, card.y + p, card.right() - p - x, card.h - 2 * p}, TextAlign::Left, 0.5f);
	}
	if (hasProgress(s, c)) {
		const Rect &lab = L.feature2;
		const float ph = std::max(1.0f, R(s.progressHeight * u));
		L.progressVisible = true;
		L.progressRadius = ph * 0.5f;
		L.progress = {L.feature.x, R(L.feature.bottom() + R(7 * u)), L.feature.w, ph};
		timesRow(L, s, c, lab.x + R(10 * u), R(lab.cy() - lineHeightFor(scaled(s.timeFont, u)) * 0.5f + R(3 * u)), lab.w - R(20 * u));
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
			x = L.feature.right() + R((compact ? 14 : 22) * u);
		}
		group(L, s, c, {x, C.y + p, C.right() - R(20 * u) - x, C.h - 2 * p}, TextAlign::Left, 0.5f, R((compact ? 8 : 12) * u), compact);
		return;
	}
	const bool vertical = s.layout == LayoutMode::Vertical;
	const float p = R(20 * u);
	const Rect in = C.inset(p);
	LayoutContent probe = c;
	fitText(s, probe, u, in.h * 0.3f);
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
// Radio: a receiver faceplate with a display window and a tuning-style dial.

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
				LayoutContent probe = c;
				fitText(s, probe, u, d.h * 0.32f);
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
	if (s.layout == LayoutMode::ExpandedHorizontal) {
		const float knob = R(C.h * 0.36f);
		const float laneH = hasProgress(s, c) ? R(C.h * 0.25f) : 0.0f;
		const Rect d{C.x + p, C.y + p, C.w - 2 * p - knob - R(16 * u), C.h - 2 * p - (laneH > 0 ? laneH + R(8 * u) : 0)};
		display(d, TextAlign::Left, false);
		addPanel(L, {d.right() + R(16 * u), R(d.cy() - knob * 0.5f), knob, knob}, knob * 0.5f, 5);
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
// Terminal: monospaced fields, a status prompt and character-cell progress.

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
	const float prompt = R(scaled(s.titleFont, u).sizePx * 0.9f);
	auto fields = [&](const Rect &a, bool beside, float v) {
		group(L, cell, c, {a.x + prompt, a.y, a.w - prompt, a.h}, TextAlign::Left, v, R(10 * u), beside);
		terminalCells(L, u);
		// The prompt sits in the title row's left margin.
		const float ph = R(L.title.rect.h * 0.56f);
		L.feature = {a.x, R(L.title.rect.cy() - ph * 0.5f), R(prompt * 0.42f), ph};
	};
	if (s.layout == LayoutMode::CompactHorizontal || s.layout == LayoutMode::ExpandedHorizontal) {
		const bool compact = s.layout == LayoutMode::CompactHorizontal;
		const float p = R((compact ? 10 : 16) * u);
		float x = C.x + R(16 * u);
		if (art) {
			setArt(L, square(C.x + p, C.y + p, C.h - 2 * p), artR(s, u, C.h));
			x = L.art.right() + R(16 * u);
		}
		fields({x, C.y + p, C.right() - R(16 * u) - x, C.h - 2 * p}, true, 0.5f);
		if (!compact)
			rule(L, x, art ? L.art.y : C.y + p, C.right() - R(16 * u) - x); // a thin header rule on the cover's top line
		return;
	}
	const bool vertical = s.layout == LayoutMode::Vertical;
	const float p = R(18 * u);
	const Rect in = C.inset(p);
	LayoutContent probe = c;
	fitText(s, probe, u, in.h * 0.3f);
	const float textH = textBlockHeight(s, probe, u) + rowH(cell, c, u, true) + R(22 * u);
	float y = in.y;
	if (art) {
		// The cover in a bordered viewport.
		const float vpad = R(6 * u);
		const float side = std::max(8.0f, std::min(in.w * (vertical ? 1.0f : 0.66f), in.h - textH - R(16 * u)) - 2 * vpad);
		const Rect vp = square(in.x, in.y, side + 2 * vpad);
		L.feature2 = vp;
		setArt(L, vp.inset(vpad), artR(s, u, side));
		y = vp.bottom() + R(16 * u);
	}
	fields({in.x, y, in.w, in.bottom() - y}, true, art ? 0.0f : 0.5f);
}

// ---------------------------------------------------------------------------
// Broadcast: a stepped lower third - title plate over an offset secondary band.

void layoutBroadcast(Layout &L, const Style &s, LayoutContent &c)
{
	const float u = L.unit;
	const Rect C = L.card;
	const bool art = s.showArtwork && c.hasArtwork;
	L.panelSilhouette = true;
	L.cardRadius = std::min(R(s.cornerRadius * u), R(3 * u));
	const FontSpec tf = scaled(s.titleFont, u), af = scaled(s.artistFont, u), bf = scaled(s.albumFont, u);
	const float tab = std::max(3.0f, R(6 * u));
	auto plates = [&](float x, float y, float w, float h, bool album) {
		// Title plate (tall) and band (shallow, stepped in by the tab).
		const float titleH = R(std::max(lineHeightFor(tf) + 16 * u, h * 0.56f));
		const float bandH = R(h - titleH);
		const Rect plate{x, y, w, titleH};
		const float inset = R(tab * 3);
		const Rect band{x + inset, y + titleH, std::max(8.0f, w - inset - R(w * 0.14f)), bandH};
		addPanel(L, plate, L.cardRadius, 1);
		addPanel(L, band, L.cardRadius, 2);
		L.feature = {plate.x, plate.y, tab, plate.h}; // the accent tab
		const float tx = plate.x + tab + R(14 * u);
		L.title = box(tx, R(plate.cy() - lineHeightFor(tf) * 0.5f), plate.right() - R(14 * u) - tx, tf);
		const float bx = band.x + R(12 * u);
		const bool showAlbum = album && s.showAlbum && c.hasAlbum;
		const float progRoom = hasProgress(s, c) ? std::max(2.0f, R(s.progressHeight * u)) : 0.0f;
		const float lineH = lineHeightFor(af);
		const float by = R(band.y + (band.h - lineH) * 0.5f);
		if (c.hasArtist) {
			float aw = band.right() - R(12 * u) - bx;
			if (showAlbum)
				aw = R(aw * 0.55f);
			L.artist = box(bx, by, aw, af);
			if (showAlbum)
				L.album = box(bx + aw + R(16 * u), R(by + (lineH - lineHeightFor(bf)) * 0.5f), band.right() - R(12 * u) - bx - aw - R(16 * u), bf);
		} else if (showAlbum) {
			L.album = box(bx, by, band.right() - R(12 * u) - bx, bf);
		}
		if (progRoom > 0) {
			L.progressVisible = true;
			L.progressRadius = 0;
			// A lower-third rule along the plate's foot, between the tab and the plate's end.
			L.progress = {plate.x + tab, plate.bottom() - progRoom, plate.w - tab, progRoom};
			if (showTimes(s, c)) {
				const FontSpec ft = scaled(s.timeFont, u);
				const float tw = R(ft.sizePx * 3.6f);
				const float ty = R(plate.cy() - lineHeightFor(ft) * 0.5f);
				L.remaining = box(plate.right() - R(14 * u) - tw, ty, tw, ft, TextAlign::Right);
				L.remaining.visible = s.times != TimeDisplay::Hidden;
				L.title.rect.w = std::max(0.0f, L.remaining.rect.x - R(12 * u) - L.title.rect.x);
			}
		}
		L.textColumn = {plate.x, plate.y, plate.w, plate.h - progRoom};
	};
	if (s.layout == LayoutMode::CompactHorizontal || s.layout == LayoutMode::ExpandedHorizontal) {
		const bool compact = s.layout == LayoutMode::CompactHorizontal;
		float x = C.x;
		if (art) {
			setArt(L, square(C.x, C.y, C.h), artR(s, u, C.h));
			x = L.art.right() + R(4 * u);
		}
		plates(x, C.y, C.right() - x, C.h, !compact);
		return;
	}
	const bool vertical = s.layout == LayoutMode::Vertical;
	const float plateH = R(std::max(lineHeightFor(tf) + lineHeightFor(af) + 40 * u, C.h * (vertical ? 0.22f : 0.3f)));
	if (art) {
		const float side = std::min(C.w * (vertical ? 1.0f : 0.72f), C.h - plateH + R(C.h * (vertical ? 0.0f : 0.1f)));
		setArt(L, square(C.x, C.y, side), artR(s, u, side));
		// Square: the plate crosses the lower edge of the cover, never its centre.
		const float py = vertical ? L.art.bottom() + R(6 * u) : std::max(C.bottom() - plateH, L.art.bottom() - R(side * 0.12f));
		plates(C.x + (vertical ? 0 : R(18 * u)), R(py), C.w - (vertical ? 0 : R(18 * u)), C.bottom() - R(py), true);
		return;
	}
	plates(C.x, C.bottom() - plateH, C.w, plateH, true);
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
	const bool vertical = s.layout == LayoutMode::Vertical;
	const float p = R(20 * u);
	const Rect in = C.inset(p);
	if (!vertical) {
		// The route bends round the cover: down its right lane, then back along the foot.
		const float laneW = prog ? R(28 * u) : 0.0f;
		const float footH = prog ? R(26 * u) + timeH(s, c, u) : 0.0f;
		LayoutContent probe = c;
		fitText(s, probe, u, in.h * 0.3f);
		const float textH = textBlockHeight(s, probe, u);
		float y = in.y;
		if (art) {
			const float side = std::max(8.0f, std::min(in.w - laneW - R(8 * u), in.h - textH - footH - R(16 * u)));
			setArt(L, square(in.x, in.y, side), artR(s, u, side));
			y = L.art.bottom() + R(14 * u);
		}
		textOnly(L, s, c, {in.x, y, in.w - laneW, in.bottom() - footH - y}, TextAlign::Left, 0.0f);
		if (prog) {
			const float xr = in.right() - R(laneW * 0.5f);
			const float yb = R(in.bottom() - footH + R(12 * u));
			L.route = {{xr, R(in.y + station)}, {xr, yb}, {R(in.x + station), yb}};
			if (showTimes(s, c))
				timesRow(L, s, c, in.x, R(yb + station + R(3 * u)), in.w - laneW);
			if (L.remaining.visible)
				L.remaining.rect.x = R(in.x + (in.w - laneW) - L.remaining.rect.w);
		}
		finish();
		return;
	}
	// Vertical: cover on top, the route running down beside the type.
	float y = in.y;
	LayoutContent probe = c;
	fitText(s, probe, u, in.h * 0.3f);
	const float textH = textBlockHeight(s, probe, u) + timeH(s, c, u) + R(24 * u);
	if (art) {
		const float side = std::max(8.0f, std::min(in.w, in.h - textH - R(40 * u)));
		setArt(L, square(in.x, in.y, side), artR(s, u, side));
		y = L.art.bottom() + R(18 * u);
	}
	const float laneW = prog ? R(26 * u) : 0.0f;
	textOnly(L, s, c, {in.x + laneW, y, in.w - laneW, in.bottom() - y - timeH(s, c, u) - R(6 * u)}, TextAlign::Left, 0.0f);
	if (prog) {
		const float x = in.x + R(laneW * 0.3f);
		const float yb = std::max(L.textColumn.bottom() + R(8 * u) + timeH(s, c, u), y + R(60 * u));
		L.route = {{x, R(y + station)}, {x, R(std::min(in.bottom() - station, yb))}};
		if (showTimes(s, c)) {
			timesRow(L, s, c, in.x + laneW, R(L.route[1].y - lineHeightFor(scaled(s.timeFont, u)) * 0.5f), in.w - laneW);
		}
	}
	finish();
}

// ---------------------------------------------------------------------------
// Paper: a printed clipping with a mounted photograph and margin rules.

void layoutPaper(Layout &L, const Style &s, LayoutContent &c)
{
	const float u = L.unit;
	const Rect C = L.card;
	const bool art = s.showArtwork && c.hasArtwork;
	L.cardRadius = std::min(R(s.cornerRadius * u), std::min(C.w, C.h) * 0.5f);
	const float edge = std::max(2.0f, R(3 * u)); // the photograph's white border
	if (s.layout == LayoutMode::CompactHorizontal || s.layout == LayoutMode::ExpandedHorizontal) {
		const bool compact = s.layout == LayoutMode::CompactHorizontal;
		const float p = R((compact ? 12 : 18) * u);
		const float left = R((compact ? 14 : 26) * u); // the wider, asymmetric margin
		float x = C.x + R(24 * u);
		if (art) {
			const Rect photo = square(C.x + left, C.y + p, C.h - 2 * p);
			L.feature2 = photo;
			setArt(L, photo.inset(edge), 0);
			x = photo.right() + R((compact ? 16 : 24) * u);
		}
		const float right = C.right() - R(20 * u);
		if (!compact) {
			rule(L, x, C.y + p, right - x);
			rule(L, x, C.bottom() - p, right - x);
		}
		group(L, s, c, {x, C.y + p + (compact ? 0 : R(8 * u)), right - x, C.h - 2 * p - (compact ? 0 : R(16 * u))}, TextAlign::Left, 0.5f,
		      R((compact ? 6 : 10) * u), true);
		return;
	}
	const bool vertical = s.layout == LayoutMode::Vertical;
	const float p = R(22 * u);
	const Rect in = C.inset(p);
	LayoutContent probe = c;
	fitText(s, probe, u, in.h * 0.36f);
	const float textH = textBlockHeight(s, probe, u) + rowH(s, c, u, true) + R(36 * u);
	float y = in.y;
	if (art) {
		const float side = std::max(8.0f, std::min(in.w * (vertical ? 1.0f : 0.68f), in.h - textH));
		const Rect photo = square(vertical ? in.x : in.x, in.y, side);
		L.feature2 = photo;
		setArt(L, photo.inset(edge), 0);
		y = photo.bottom() + R(14 * u);
		if (!vertical) {
			// A narrow printed column beside the photograph carries the accent rule.
			L.feature = {R(photo.right() + R(14 * u)), photo.y, std::max(2.0f, R(3 * u)), R(photo.h * 0.4f)};
		}
	}
	rule(L, in.x, y, in.w);
	group(L, s, c, {in.x, y + R(10 * u), in.w, in.bottom() - y - R(10 * u)}, TextAlign::Left, art ? 0.0f : 0.5f, R(10 * u), true);
}

// ---------------------------------------------------------------------------
// Kinetic: type as the hero, the artist set on an accent block.

void layoutKinetic(Layout &L, const Style &s, LayoutContent &c)
{
	const float u = L.unit;
	const Rect C = L.card;
	const bool art = s.showArtwork && c.hasArtwork;
	L.cardRadius = std::min(R(s.cornerRadius * u), std::min(C.w, C.h) * 0.5f);
	const FontSpec tf = scaled(s.titleFont, u), af = scaled(s.artistFont, u);
	const float bp = R(6 * u); // block padding around the artist
	auto type = [&](const Rect &a, float v) {
		// Title, then the artist on its block, then album/timeline in a quiet row.
		fitText(s, c, u, a.h);
		const float th = lineHeightFor(tf), ah = c.hasArtist ? lineHeightFor(af) + 2 * bp : 0.0f;
		const float ph = rowH(s, c, u, true);
		const bool album = s.showAlbum && c.hasAlbum;
		const FontSpec bf = scaled(s.albumFont, u);
		float g1 = R(8 * u), g2 = R(12 * u);
		auto sum = [&]() {
			return th + (ah > 0 ? ah + g1 : 0) + (s.showAlbum && c.hasAlbum ? lineHeightFor(bf) + R(6 * u) : 0) + (ph > 0 ? ph + g2 : 0);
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
		y += th + g1;
		if (ah > 0) {
			L.artist = box(a.x + bp + R(4 * u), y + bp, a.w - 2 * bp - R(8 * u), af);
			L.feature = {a.x, y, a.w, ah}; // block (width fitted to the name on screen)
			y += ah;
		}
		if (s.showAlbum && c.hasAlbum) {
			L.album = box(a.x, y + R(6 * u), a.w, bf);
			y += R(6 * u) + lineHeightFor(bf);
		}
		if (ph > 0)
			progressRow(L, s, c, a.x, y + g2 + ph, a.w, true);
		L.textColumn = {a.x, L.title.rect.y, a.w, total};
	};
	if (s.layout == LayoutMode::CompactHorizontal || s.layout == LayoutMode::ExpandedHorizontal) {
		const bool compact = s.layout == LayoutMode::CompactHorizontal;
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
		type({x0, C.y + p, x1 - x0, C.h - 2 * p}, 0.5f);
		return;
	}
	const bool vertical = s.layout == LayoutMode::Vertical;
	const float p = R(22 * u);
	const Rect in = C.inset(p);
	float y = in.y;
	if (art) {
		const float side = std::max(8.0f, R(std::min(in.w * (vertical ? 1.0f : 0.44f), in.h * (vertical ? 0.62f : 0.43f))));
		setArt(L, square(in.x, in.y, side), artR(s, u, side));
		y = L.art.bottom() + R(18 * u);
	}
	type({in.x, y, in.w, in.bottom() - y}, art ? 1.0f : 0.5f);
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
		const float sw = R(C.w * (compact ? 0.3f : 0.34f));
		L.feature = {C.right() - p - sw, C.y + p, sw, C.h - 2 * p};
		group(L, s, c, {x, C.y + p, L.feature.x - R(16 * u) - x, C.h - 2 * p}, TextAlign::Left, 0.5f, R((compact ? 8 : 12) * u), true);
		return;
	}
	const bool vertical = s.layout == LayoutMode::Vertical;
	const float p = R(18 * u);
	const Rect in = C.inset(p);
	const float ph = rowH(s, c, u, true);
	const float scopeH = R(in.h * (vertical ? 0.2f : 0.24f));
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
			setArt(L, square(in.x, in.y, std::min(topH, in.w * 0.48f)), artR(s, u, topH));
			x = L.art.right() + R(16 * u);
		}
		textOnly(L, s, c, {x, in.y, in.right() - x, topH}, TextAlign::Left, art ? 1.0f : 0.5f);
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
	const float ph = hasProgress(s, c) ? std::max(2.0f, R(s.progressHeight * u)) : 0.0f;
	if (s.layout == LayoutMode::CompactHorizontal || s.layout == LayoutMode::ExpandedHorizontal) {
		const bool compact = s.layout == LayoutMode::CompactHorizontal;
		const float p = R((compact ? 10 : 18) * u);
		const float fieldW = art ? R(C.h + (compact ? 22 : 56) * u) : R(C.w * 0.12f);
		L.split = C.x + fieldW;
		L.splitVertical = true;
		if (art)
			setArt(L, square(C.x + p, C.y + p, C.h - 2 * p), 0);
		const float x = L.split + R((compact ? 16 : 26) * u);
		const float tw = C.right() - R(20 * u) - x;
		const float th = compact ? 0.0f : timeH(s, c, u);
		textOnly(L, s, c, {x, C.y + p, tw, C.h - 2 * p - ph - (th > 0 ? th + R(8 * u) : 0)}, TextAlign::Left, 0.5f);
		if (th > 0)
			timesRow(L, s, c, x, R(C.bottom() - ph - R(10 * u) - th), tw);
		// The progress is the reversed-colour edge along the foot of the type field.
		if (ph > 0) {
			L.progressVisible = true;
			L.progressRadius = 0;
			L.progress = {L.split, C.bottom() - ph, C.right() - L.split, ph};
		}
		return;
	}
	const bool vertical = s.layout == LayoutMode::Vertical;
	L.splitVertical = false;
	LayoutContent probe = c;
	fitText(s, probe, u, C.h * 0.3f);
	const float textH = textBlockHeight(s, probe, u) + timeH(s, c, u) + ph + R(44 * u);
	const float p = R(20 * u);
	float fieldH = art ? std::max(R(C.h * 0.4f), std::min(C.h - textH, R(C.w * (vertical ? 1.0f : 0.72f)))) : R(C.h * 0.22f);
	L.split = C.y + fieldH;
	if (art) {
		const float side = std::max(8.0f, std::min(C.w - 2 * p, fieldH - 2 * p));
		setArt(L, square(vertical ? C.cx() - side * 0.5f : C.x + p, C.y + p, side), 0);
	}
	const Rect a{C.x + p, L.split + R(16 * u), C.w - 2 * p, C.bottom() - L.split - R(16 * u) - ph - R(10 * u)};
	const float th = timeH(s, c, u);
	textOnly(L, s, c, {a.x, a.y, a.w, a.h - (th > 0 ? th + R(6 * u) : 0)}, TextAlign::Left, 0.4f);
	if (th > 0)
		timesRow(L, s, c, a.x, R(a.bottom() - th), a.w);
	if (ph > 0) {
		L.progressVisible = true;
		L.progressRadius = 0;
		L.progress = {C.x, C.bottom() - ph, C.w, ph};
	}
}

// ---------------------------------------------------------------------------
// Parallax: an ambient plate, an offset slab under the cover and a text plane.

void layoutParallax(Layout &L, const Style &s, LayoutContent &c)
{
	const float u = L.unit;
	const Rect C = L.card;
	const bool art = s.showArtwork && c.hasArtwork;
	L.cardRadius = std::min(R(s.cornerRadius * u), std::min(C.w, C.h) * 0.5f);
	const float off = R(8 * u);
	if (s.layout == LayoutMode::CompactHorizontal || s.layout == LayoutMode::ExpandedHorizontal) {
		const bool compact = s.layout == LayoutMode::CompactHorizontal;
		const float p = R((compact ? 14 : 22) * u);
		float x = C.x + R(18 * u);
		if (art) {
			setArt(L, square(C.x + p, C.y + p - R(2 * u), C.h - 2 * p), artR(s, u, C.h));
			L.feature = L.art.translated(off, off).inset(-R(2 * u)); // slab
			x = L.art.right() + R((compact ? 22 : 30) * u);
		}
		const Rect plane{x - R(12 * u), C.y + R(p * 0.6f), C.right() - R(p * 0.6f) - x + R(12 * u), C.h - R(p * 1.2f)};
		L.feature2 = plane;
		group(L, s, c, plane.inset(R(12 * u), R(8 * u)), TextAlign::Left, 0.5f, R((compact ? 8 : 12) * u), compact);
		return;
	}
	const bool vertical = s.layout == LayoutMode::Vertical;
	const float p = R(24 * u);
	const Rect in = C.inset(p);
	LayoutContent probe = c;
	fitText(s, probe, u, in.h * 0.3f);
	const float textH = textBlockHeight(s, probe, u) + rowH(s, c, u, false) + R(40 * u);
	float y = in.y + R(8 * u);
	if (art) {
		const float side = std::max(8.0f, std::min(in.w * (vertical ? 0.9f : 0.62f), in.h - textH));
		setArt(L, square(in.cx() - side * 0.5f, in.y, side), artR(s, u, side));
		L.feature = L.art.translated(off, off).inset(-R(2 * u));
		y = L.art.bottom() - R(14 * u);
	}
	const Rect plane{in.x - R(6 * u), y, in.w + R(12 * u), in.bottom() - y + R(8 * u)};
	L.feature2 = plane;
	group(L, s, c, {plane.x + R(14 * u), plane.y + (art ? R(26 * u) : R(12 * u)), plane.w - R(28 * u), plane.h - (art ? R(34 * u) : R(24 * u))},
	      TextAlign::Left, 0.5f, R(12 * u), false);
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
		group(L, s, c, {x, C.y, C.right() - x, C.h - R(6 * u)}, TextAlign::Left, 0.5f, R((compact ? 10 : 14) * u), compact);
		if (!compact)
			trimProgress(L, R(260 * u));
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
	const float x = art ? L.art.x : C.x;
	group(L, s, c, {x, y, C.right() - x - (vertical ? 0 : x - C.x), C.bottom() - y}, TextAlign::Left, art ? 0.0f : 0.5f, R(14 * u), false);
	trimProgress(L, R(std::max(120 * u, (art ? L.art.w : C.w) * 0.62f)));
}

// ---------------------------------------------------------------------------
// Cinema: the cover as a held frame in a matte, and a quiet title card.

void layoutCinema(Layout &L, const Style &s, LayoutContent &c)
{
	const float u = L.unit;
	const Rect C = L.card;
	const bool art = s.showArtwork && c.hasArtwork;
	L.cardRadius = std::min(R(s.cornerRadius * u), std::min(C.w, C.h) * 0.5f);
	auto frame = [&](const Rect &f, bool matte) {
		L.feature = f;
		const float bar = matte ? std::max(2.0f, R(f.h * 0.06f)) : std::max(1.0f, R(2 * u));
		const float side = std::max(8.0f, std::min(f.w, f.h - 2 * bar));
		setArt(L, square(f.cx() - side * 0.5f, f.cy() - side * 0.5f, side), 0);
	};
	if (s.layout == LayoutMode::CompactHorizontal || s.layout == LayoutMode::ExpandedHorizontal) {
		const bool compact = s.layout == LayoutMode::CompactHorizontal;
		const float p = R((compact ? 8 : 14) * u);
		float x = C.x + R(24 * u);
		if (art) {
			const float fh = C.h - 2 * p;
			frame({C.x + p, C.y + p, R(fh * (compact ? 1.0f : 1.62f)), fh}, !compact);
			x = L.feature.right() + R((compact ? 18 : 30) * u);
		}
		group(L, s, c, {x, C.y + p, C.right() - R(24 * u) - x, C.h - 2 * p}, TextAlign::Left, 0.5f, R((compact ? 8 : 14) * u), compact);
		return;
	}
	const bool vertical = s.layout == LayoutMode::Vertical;
	const float p = R(16 * u);
	LayoutContent probe = c;
	fitText(s, probe, u, C.h * 0.3f);
	const float textH = textBlockHeight(s, probe, u) + rowH(s, c, u, false) + R(58 * u);
	float y = C.y + R(28 * u);
	if (art) {
		const float fw = C.w - 2 * p;
		const float fh = std::max(8.0f, std::min(C.h - textH - p, R(fw * (vertical ? 1.08f : 0.68f))));
		frame({C.x + p, C.y + p, fw, fh}, true);
		y = L.feature.bottom() + R(20 * u);
	}
	group(L, s, c, {C.x + R(28 * u), y, C.w - R(56 * u), C.bottom() - R(20 * u) - y}, TextAlign::Center, art ? 0.0f : 0.5f, R(14 * u), false);
}

// ---------------------------------------------------------------------------
// Ticket: a body and a stub on either side of a perforated seam with real notches.

void layoutTicket(Layout &L, const Style &s, LayoutContent &c)
{
	const float u = L.unit;
	const Rect C = L.card;
	const bool art = s.showArtwork && c.hasArtwork;
	L.cardRadius = std::min(R(s.cornerRadius * u), std::min(C.w, C.h) * 0.5f);
	const bool prog = hasProgress(s, c);
	L.notchRadius = R(7 * u);
	if (s.layout == LayoutMode::CompactHorizontal || s.layout == LayoutMode::ExpandedHorizontal) {
		const bool compact = s.layout == LayoutMode::CompactHorizontal;
		const float p = R((compact ? 10 : 16) * u);
		const float stubW = prog ? R((compact ? 92 : 132) * u) : 0.0f;
		L.splitVertical = true;
		L.split = C.right() - stubW;
		if (prog) {
			L.notches = {{L.split, C.y}, {L.split, C.bottom()}};
			const Rect stub{L.split, C.y, stubW, C.h};
			L.feature = stub;
			const float sp = R(14 * u);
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
	const float stubH = prog ? R(std::max(56 * u, (showTimes(s, c) ? timeH(s, c, u) + 40 * u : 40 * u))) : 0.0f;
	L.splitVertical = false;
	L.split = C.bottom() - stubH;
	const float p = R(18 * u);
	if (prog) {
		L.notches = {{C.x, L.split}, {C.right(), L.split}};
		const Rect stub{C.x, L.split, C.w, stubH};
		L.feature = stub;
		const float sp = R(22 * u);
		const float th = timeH(s, c, u);
		const float barY = th > 0 ? R(stub.y + stubH * 0.5f + th * 0.5f - 1) : R(stub.cy());
		if (th > 0) {
			timesRow(L, s, c, stub.x + sp, R(stub.y + (stubH - th) * 0.5f), stub.w - 2 * sp);
			const float tw = L.elapsed.rect.w;
			plainBar(L, s, c, stub.x + sp + tw + R(8 * u), R(stub.cy() - s.progressHeight * u * 0.5f), stub.w - 2 * sp - 2 * tw - R(16 * u));
		} else {
			plainBar(L, s, c, stub.x + sp, barY, stub.w - 2 * sp);
		}
	}
	const Rect body{C.x + p, C.y + p, C.w - 2 * p, L.split - C.y - 2 * p};
	LayoutContent probe = c;
	fitText(s, probe, u, body.h * 0.34f);
	const float textH = textBlockHeight(s, probe, u) + R(14 * u);
	float y = body.y;
	if (art) {
		const float side = std::max(8.0f, std::min(body.w, body.h - textH));
		setArt(L, square(vertical ? body.x : body.x, body.y, side), artR(s, u, side));
		y = L.art.bottom() + R(14 * u);
	}
	textOnly(L, s, c, {body.x, y, body.w, body.bottom() - y}, TextAlign::Left, art ? 0.0f : 0.5f);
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
