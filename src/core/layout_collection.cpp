// SPDX-License-Identifier: GPL-2.0-or-later
// Layouts for Apex, Halo, Frequency and Chromatic. Each preset designs its four
// layouts separately; they share only the text stacking and progress helpers.
#include "layout_internal.hpp"
#include "pixel_art.hpp"
#include "pixel_font.hpp"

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

bool horizontalLayout(const Style &s)
{
	return s.layout == LayoutMode::CompactHorizontal || s.layout == LayoutMode::ExpandedHorizontal;
}

// Drops the album, then the player name, then the artist, until the text fits `room`.
void fitText(const Style &s, LayoutContent &c, float u, float room)
{
	if (s.showAlbum && c.hasAlbum && textBlockHeight(s, c, u) > room + 0.5f)
		c.hasAlbum = false;
	if (s.showSourceApp && c.hasSource && textBlockHeight(s, c, u) > room + 0.5f)
		c.hasSource = false;
	// Only on canvases far shorter than the preset's own sizes: the title always stays.
	if (c.hasArtist && textBlockHeight(s, c, u) > room + 0.5f)
		c.hasArtist = false;
}

// Time labels on one row: elapsed at x (left aligned), remaining ending at x + w.
void timesRow(Layout &L, const Style &s, const LayoutContent &c, float x, float y, float w)
{
	if (!showTimes(s, c))
		return;
	const FontSpec tf = scaled(s.timeFont, L.unit);
	const float tw = R(tf.sizePx * 3.4f);
	L.elapsed = box(x, y, tw, tf, TextAlign::Left);
	L.remaining = box(x + w - tw, y, tw, tf, TextAlign::Right);
	L.elapsed.visible = s.times == TimeDisplay::Elapsed || s.times == TimeDisplay::Both;
	L.remaining.visible = s.times == TimeDisplay::Remaining || s.times == TimeDisplay::Both;
	if (!L.elapsed.visible) {
		// A single label sits at the end of the row.
		L.remaining.rect.x = x + w - tw;
	}
}

// The shared progress row, with the remaining time flush with the end of the bar.
float progressRow(Layout &L, const Style &s, const LayoutContent &c, float x, float bottom, float w, bool timesBeside)
{
	const float used = placeProgress(L, s, c, x, bottom, w, timesBeside);
	if (L.remaining.visible && (!L.elapsed.visible || L.remaining.rect.x > L.elapsed.rect.x)) {
		L.remaining.align = TextAlign::Right;
		if (!timesBeside && L.elapsed.visible)
			L.remaining.rect = {x + w * 0.5f, L.remaining.rect.y, w * 0.5f, L.remaining.rect.h};
		else if (!L.elapsed.visible && s.times == TimeDisplay::Remaining && L.remaining.rect.right() < x + w - 1)
			L.remaining.rect.x = x + w - L.remaining.rect.w;
	}
	return used;
}

// Elapsed and remaining centered on cx, separated by `gap`.
void timesCentered(Layout &L, const Style &s, const LayoutContent &c, float cx, float y, float gap)
{
	if (!showTimes(s, c))
		return;
	const FontSpec tf = scaled(s.timeFont, L.unit);
	const float tw = R(tf.sizePx * 3.4f);
	const bool both = s.times == TimeDisplay::Both;
	L.elapsed = box(both ? cx - gap * 0.5f - tw : cx - tw * 0.5f, y, tw, tf, both ? TextAlign::Right : TextAlign::Center);
	L.remaining = box(both ? cx + gap * 0.5f : cx - tw * 0.5f, y, tw, tf, both ? TextAlign::Left : TextAlign::Center);
	L.elapsed.visible = s.times == TimeDisplay::Elapsed || both;
	L.remaining.visible = s.times == TimeDisplay::Remaining || both;
}

// ---------------------------------------------------------------------------
// Apex

void apexSegments(Layout &L, float u)
{
	if (!L.progressVisible || L.progress.w <= 0)
		return;
	const float h = L.progress.h;
	const float gap = std::max(2.0f, R(2.5f * u));
	const float pitch = std::max(gap + 3.0f, R(std::max(15.0f * u, h * 3.2f)));
	L.segments = std::max(4, static_cast<int>(std::floor((L.progress.w + gap) / pitch)));
	L.segmentGap = gap;
	// Whole-pixel segments: every slot and every gutter gets the same width, so the
	// strip reads as an even rhythm instead of alternating soft and sharp edges.
	const float sw = std::floor((L.progress.w - gap * (L.segments - 1)) / L.segments);
	L.progress.w = sw * L.segments + gap * (L.segments - 1);
	L.progressRadius = std::min(1.0f * u, h * 0.25f);
}

void layoutApex(Layout &L, const Style &s, LayoutContent &c)
{
	const float u = L.unit;
	const bool compact = s.layout == LayoutMode::CompactHorizontal;
	const bool horizontal = horizontalLayout(s);
	const bool blade = s.variant == 1; // design study B: a parallelogram blade
	const bool art = s.showArtwork && c.hasArtwork;
	const Rect C = L.card;
	L.cardRadius = 0;
	const float k = blade ? 0.30f : 0.34f;
	L.slant = k;

	// Silhouette: chamfers on the top-left and bottom-right corners, cut parallel to
	// the cover's edge ("/"), so every angle on the card belongs to one family.
	const float ref = horizontal ? C.h : std::min(C.w, C.h) * 0.5f;
	const float chTL = R((blade ? 1.0f : 0.24f) * ref), chBR = R((blade ? 1.0f : 0.34f) * ref);
	if (blade && horizontal) {
		L.cardShape = {{C.x + C.h * k, C.y}, {C.right(), C.y}, {C.right() - C.h * k, C.bottom()}, {C.x, C.bottom()}};
	} else {
		const float tl = blade ? R(0.30f * ref) : chTL, br = blade ? R(0.40f * ref) : chBR;
		L.cardShape = {{C.x + tl * k, C.y}, {C.right(), C.y}, {C.right(), C.bottom() - br}, {C.right() - br * k, C.bottom()},
			       {C.x, C.bottom()}, {C.x, C.y + tl}};
	}
	const std::vector<HalfPlane> cardPlanes = convexPlanes(L.cardShape);
	// The top-left edge of the card also clips the cover.
	const Vec2 tlA = L.cardShape.back(), tlB = L.cardShape.front();
	const HalfPlane tlCut = halfPlaneThrough(tlA, tlB, {C.cx(), C.cy()});

	const float pad = R((compact ? space3 : space5) * u);
	const float seamGap = R((compact ? 14.0f : 22.0f) * u);

	if (horizontal) {
		{
			const float n = std::sqrt(1.0f + k * k);
			L.wipeNormal = {1.0f / n, k / n};
		}
		float textX = C.x + pad + (blade ? C.h * k : 0.0f);
		// x of the cover's slanted edge at height y
		float base = C.x;
		if (art) {
			const float artMid = R(C.h * (compact ? 1.0f : 1.04f));
			base = C.x + artMid - C.h * k * 0.5f;     // edge x at the bottom
			const float top = base + C.h * k;          // edge x at the top
			L.artVisible = true;
			L.artPlacement = ArtPlacement::Fill;
			L.art = {C.x, C.y, R(top - C.x) + 1, C.h};
			L.artRadius = 0;
			L.artCuts[0] = halfPlaneThrough({base, C.bottom()}, {top, C.y}, {C.x, C.cy()});
			L.artCuts[1] = tlCut;
			L.seamA = {base, C.bottom()};
			L.seamB = {top, C.y};
		}
		// Compact cards are short: tighter vertical padding keeps two lines and the strip apart.
		const float padY = compact ? R(space2 * u) : pad;
		const Rect inner{C.x + pad, C.y + padY, C.w - pad * 2, C.h - padY * 2};
		const float rightEdge = blade ? C.right() - pad - C.h * k * 0.5f : inner.right() - (compact ? 0.0f : R(4 * u));

		// Vertical rhythm: text block, then the strip (and time row) at the bottom.
		const float stripH = std::max(2.0f, R(s.progressHeight * u));
		float progH = 0;
		if (s.showProgress && c.hasTimeline) {
			progH = stripH;
			if (!compact && showTimes(s, c))
				progH += R(space2 * u) + lineHeightFor(scaled(s.timeFont, u));
		}
		const float gapP = progH > 0 ? R((compact ? space2 : space4) * u) : 0;
		fitText(s, c, u, inner.h - progH - gapP);
		const float block = textBlockHeight(s, c, u);
		const float y0 = inner.y + std::max(0.0f, R((inner.h - progH - gapP - block) * (compact ? 0.5f : 0.42f)));
		if (art) {
			// Text starts clear of the seam at its highest line.
			textX = std::max(textX, base + (C.bottom() - y0) * k + seamGap);
		}
		const float textW = std::max(0.0f, rightEdge - textX);
		stackText(L, s, c, textX, y0, textW, TextAlign::Left, false);
		if (blade) {
			// Each line steps along the slant, so the block's left edge is parallel to the seam.
			for (TextBox *t : {&L.source, &L.title, &L.artist, &L.album}) {
				if (!t->visible)
					continue;
				const float dx = R((t->rect.y - y0) * -k);
				t->rect.x += dx;
				t->rect.w = std::max(0.0f, t->rect.w - dx);
			}
		}
		if (progH > 0) {
			const float sy = inner.bottom() - progH;
			float sx = textX;
			if (art)
				sx = std::max(textX, base + (C.bottom() - sy) * k + seamGap) + (blade ? (sy - y0) * -k : 0.0f);
			if (blade)
				sx = textX + R((sy - y0) * -k);
			const float sw = std::max(0.0f, rightEdge - sx);
			L.progressVisible = true;
			L.progress = {R(sx), R(sy), R(sw), stripH};
			apexSegments(L, u);
			if (!compact)
				timesRow(L, s, c, R(sx), R(sy + stripH + space2 * u), L.progress.w);
		}
		L.textColumn = {textX, inner.y, textW, inner.h};
		return;
	}

	// Square and vertical: the cover spans the card's width with a slanted lower edge
	// that rises to the right; the text block sits underneath as one group.
	const bool vertical = s.layout == LayoutMode::Vertical;
	const Rect inner = C.inset(pad);
	const float stripH = std::max(2.0f, R(s.progressHeight * u));
	float progH = 0;
	if (s.showProgress && c.hasTimeline) {
		progH = stripH;
		if (showTimes(s, c))
			progH += R(space2 * u) + lineHeightFor(scaled(s.timeFont, u));
	}
	const float gapP = progH > 0 ? R((vertical ? space5 : space4) * u) : 0;
	fitText(s, c, u, inner.h * 0.42f);
	const float block = textBlockHeight(s, c, u);
	// One angle family: the cover's lower edge and both chamfers share the slope m.
	const float m = blade ? 0.24f : 0.2f;
	L.slant = m;
	{
		const float tl = R(C.w * (blade ? 0.26f : 0.2f)), br = R(C.w * (blade ? 0.3f : 0.24f));
		L.cardShape = {{C.x + tl, C.y}, {C.right(), C.y}, {C.right(), C.bottom() - br * m}, {C.right() - br, C.bottom()},
			       {C.x, C.bottom()}, {C.x, C.y + tl * m}};
	}
	const HalfPlane tlCutV = halfPlaneThrough(L.cardShape.back(), L.cardShape.front(), {C.cx(), C.cy()});
	{
		const float n = std::sqrt(1.0f + m * m);
		L.wipeNormal = {m / n, 1.0f / n};
	}
	// Space between the seam (at the text's left edge) and the title's cap height.
	const float seamGapV = R((vertical ? space6 : space5) * u);
	const float group = block + gapP + progH;
	float textTop = inner.y;
	if (art && !vertical) {
		// Square: the whole cover is the hero. It sits uncropped at the top left, in line
		// with the text, on a bleed of its own light. The seam starts just under the
		// cover's lower left corner and rises behind it, so the angle family and the
		// band of light stay while nothing of the cover is cut away.
		const float gapT = R(space5 * u);
		const float side = std::max(8.0f, std::min(inner.w, inner.bottom() - inner.y - gapT - group));
		L.artVisible = true;
		L.artPlacement = ArtPlacement::Inset;
		L.art = {inner.x, inner.y, R(side), R(side)};
		L.artRadius = 0;
		const float yl = R(L.art.bottom() + gapT * 0.45f), yr = yl - C.w * m;
		L.seamA = {C.x, yl};
		L.seamB = {C.right(), yr};
		L.seamBehindArt = true;
		L.artBleed = true;
		L.bleed = {C.x, C.y, C.w, yl - C.y};
		textTop = L.art.bottom() + gapT;
	} else if (art) {
		const float rise = R(C.w * m);
		// The cover takes everything the text group does not need, so the crop window
		// stays as close to square as the card allows and the panel never looks like
		// leftover space.
		const float textNeed = seamGapV + group + pad;
		const float artH = std::max(8.0f, C.h - textNeed - rise * 0.5f);
		const float yl = C.y + artH + rise * 0.5f, yr = C.y + artH - rise * 0.5f; // edge height at left and right
		L.artVisible = true;
		L.artPlacement = ArtPlacement::Fill;
		// A wide window crops the cover hard; keep its upper part (titles, faces) in view.
		L.artFocusY = vertical ? 0.35f : 0.2f;
		L.art = {C.x, C.y, C.w, R(yl - C.y) + 1};
		L.artRadius = 0;
		L.artCuts[0] = halfPlaneThrough({C.x, yl}, {C.right(), yr}, {C.cx(), C.y});
		L.artCuts[1] = tlCutV;
		L.seamA = {C.x, yl};
		L.seamB = {C.right(), yr};
		textTop = yl + seamGapV;
	}
	const float avail = inner.bottom() - textTop;
	const float y0 = textTop + std::max(0.0f, R((avail - group) * (L.seamBehindArt ? 0.0f : art ? 0.5f : 0.45f)));
	const float rightEdge = inner.right();
	const float bottom = stackText(L, s, c, inner.x, y0, rightEdge - inner.x, TextAlign::Left, false);
	if (progH > 0) {
		// The strip follows the text; the bottom-right chamfer shortens it.
		const float sy = R(bottom + gapP);
		const float brW = C.w * (blade ? 0.3f : 0.24f);
		const float rowBottom = sy + progH;
		const float chamferX = C.right() - brW + (C.bottom() - rowBottom) / m;
		const float sw = std::max(0.0f, std::min(rightEdge, chamferX - R(space2 * u)) - inner.x);
		L.progressVisible = true;
		L.progress = {inner.x, sy, R(sw), stripH};
		apexSegments(L, u);
		timesRow(L, s, c, inner.x, R(sy + stripH + space2 * u), L.progress.w);
	}
	L.textColumn = {inner.x, y0, rightEdge - inner.x, inner.bottom() - y0};
	(void)cardPlanes;
}

// ---------------------------------------------------------------------------
// Halo

// Elapsed and remaining side by side from x, both left aligned (Halo's inline times).
void timesInline(Layout &L, const Style &s, const LayoutContent &c, float x, float y, float gap)
{
	if (!showTimes(s, c))
		return;
	const FontSpec tf = scaled(s.timeFont, L.unit);
	const float tw = R(tf.sizePx * 3.0f);
	const bool both = s.times == TimeDisplay::Both;
	L.elapsed = box(x, y, tw, tf, TextAlign::Left);
	L.remaining = box(both ? x + tw + gap : x, y, tw, tf, TextAlign::Left);
	L.elapsed.visible = s.times == TimeDisplay::Elapsed || both;
	L.remaining.visible = s.times == TimeDisplay::Remaining || both;
}

void layoutHalo(Layout &L, const Style &s, LayoutContent &c)
{
	const float u = L.unit;
	const bool compact = s.layout == LayoutMode::CompactHorizontal;
	const bool horizontal = horizontalLayout(s);
	const bool art = s.showArtwork && c.hasArtwork;
	const Rect C = L.card;
	const float ringW = std::max(1.5f, std::round(s.progressHeight * u * 2.0f) / 2.0f);
	const bool ring = s.showProgress && c.hasTimeline && art;

	// The orbit: cover, a clear gap, then the ring, inside `outer`. The gap between the
	// cover's edge and the ring is wide enough that the ring never reads as a border.
	auto disc = [&](Vec2 center, float outer, float edgeK, float gapK) {
		const float edge = R(outer * edgeK);
		const float artGap = std::max(3.0f, R(outer * gapK));
		L.ringCenter = center;
		L.ringWidth = ringW;
		L.ringRadius = outer - edge - ringW * 0.5f;
		L.ringVisible = ring;
		const float ar = std::floor(L.ringRadius - ringW * 0.5f - artGap);
		if (art && ar >= 2) {
			L.artVisible = true;
			L.artPlacement = ArtPlacement::Inset;
			L.art = {R(center.x - ar), R(center.y - ar), ar * 2, ar * 2};
			L.artRadius = ar;
		}
	};

	if (horizontal) {
		// A capsule whose left cap is concentric with the ring and the cover.
		L.cardRadius = std::floor(C.h * 0.5f);
		const float capR = C.h * 0.5f;
		float textX = C.x + R(space6 * u);
		if (art) {
			disc({C.x + capR, C.cy()}, capR, compact ? 0.12f : 0.10f, compact ? 0.085f : 0.07f);
			textX = C.x + capR * 2 + R((compact ? space1 : space2) * u);
		}
		const float rightPad = R(capR * (compact ? 0.62f : 0.55f));
		const float textW = std::max(0.0f, C.right() - rightPad - textX);
		const float innerH = C.h - R(space3 * u) * 2;
		// Expanded: times sit under the text as part of the same group, never marooned
		// at the far end of the capsule.
		const bool times = !compact && showTimes(s, c);
		const FontSpec tf = scaled(s.timeFont, u);
		const float timeGap = R(space3 * u);
		const float timeH = times ? lineHeightFor(tf) + timeGap : 0.0f;
		fitText(s, c, u, innerH - timeH);
		const float block = textBlockHeight(s, c, u);
		// Optical centring: the title's cap height sits a little lower than its line box,
		// so the group rides one pixel high.
		const float y0 = C.y + R((C.h - block - timeH) * 0.5f) - R(u);
		const float bottom = stackText(L, s, c, textX, y0, textW, TextAlign::Left, false);
		if (times)
			timesInline(L, s, c, textX, R(bottom + timeGap), R(space3 * u));
		L.textColumn = {textX, C.y, textW, C.h};
		return;
	}

	// Square and vertical: one centred group (orbit, title, artist, album, times),
	// with the spare height split evenly so nothing is stranded at either end.
	const bool vertical = s.layout == LayoutMode::Vertical;
	L.cardRadius = std::min(R((vertical ? 36.0f : 40.0f) * u), std::min(C.w, C.h) * 0.5f);
	const float pad = R((vertical ? space6 : space5) * u);
	const Rect inner = C.inset(pad);
	fitText(s, c, u, inner.h * 0.4f);
	const float block = textBlockHeight(s, c, u);
	const FontSpec tf = scaled(s.timeFont, u);
	const float timeGap = R(space3 * u);
	const float timeH = showTimes(s, c) && c.hasTimeline ? lineHeightFor(tf) + timeGap : 0;
	const float textH = block + timeH;
	float y = inner.y;
	if (art) {
		const float gapText = R((vertical ? space6 : space4) * u);
		const float room = inner.h - textH - gapText;
		const float outer = std::floor(std::max(4.0f, std::min(inner.w * (vertical ? 0.5f : 0.36f), room * 0.5f)));
		const float groupH = outer * 2 + gapText + textH;
		const float top = inner.y + std::max(0.0f, R((inner.h - groupH) * (vertical ? 0.44f : 0.5f)));
		disc({C.cx(), top + outer}, outer, 0.035f, 0.055f);
		y = R(top + outer * 2 + gapText);
	} else {
		y = inner.y + R((inner.h - textH) * 0.5f);
	}
	const float bottom = stackText(L, s, c, inner.x, y, inner.w, TextAlign::Center, false);
	if (timeH > 0)
		timesCentered(L, s, c, C.cx(), R(bottom + timeGap), R(space4 * u));
	L.textColumn = {inner.x, y, inner.w, bottom + timeH - y};
}

// ---------------------------------------------------------------------------
// Frequency

// `well`: a recessed display with its own inner padding (Expanded); otherwise a lane
// drawn straight on the card's material.
void meterIn(Layout &L, const Rect &r, float u, bool well, float gapK = 0.36f)
{
	L.meter = r;
	L.meterBands = 8;
	L.meterPad = well ? std::max(3.0f, R(std::min(r.w, r.h) * 0.085f)) : 0.0f;
	const float inner = r.w - L.meterPad * 2;
	L.meterGap = std::max(2.0f, R(inner / 8.0f * gapK));
	// Whole-pixel bars and gutters: shrink the meter to an exact multiple, centred.
	const float bw = std::floor((inner - L.meterGap * 7) / 8.0f);
	const float used = bw * 8 + L.meterGap * 7;
	const float trim = std::floor((inner - used) * 0.5f);
	L.meter.x += trim;
	L.meter.w = used + L.meterPad * 2;
	L.meterVisible = r.w >= 16 && r.h >= 8 && bw >= 1;
	(void)u;
}

void layoutFrequency(Layout &L, const Style &s, LayoutContent &c)
{
	const float u = L.unit;
	const bool compact = s.layout == LayoutMode::CompactHorizontal;
	const bool horizontal = horizontalLayout(s);
	const bool band = s.variant == 1; // design study B: meter as a band under the text
	const bool art = s.showArtwork && c.hasArtwork;
	const Rect C = L.card;
	const float pad = R((compact ? space3 : space4) * u);
	const Rect inner = C.inset(pad);
	const bool placeholder = !c.hasTimeline; // idle message: no meter, nothing to measure

	if (horizontal) {
		float textX = inner.x;
		if (art) {
			L.artVisible = true;
			L.artPlacement = ArtPlacement::Inset;
			L.art = {inner.x, inner.y, inner.h, inner.h};
			L.artRadius = std::min(R(s.artworkRadius * u * (compact ? 0.75f : 1.0f)), inner.h * 0.5f);
			textX = L.art.right() + R((compact ? space3 : space5) * u);
		}
		float textRight = inner.right();
		if (!placeholder && !band) {
			if (compact) {
				// A lane at the right: eight bars on the card itself, past a hairline.
				const float mw = R(std::min(inner.w * 0.22f, 104.0f * u));
				const float mh = R(inner.h * 0.70f);
				meterIn(L, {inner.right() - mw, R(inner.y + (inner.h - mh) * 0.5f), mw, mh}, u, false, 0.34f);
				textRight = L.meter.x - R(space6 * u);
			} else {
				// The hero: a recessed instrument display, slightly narrower than before so the
				// cover stays primary and the text column keeps its width.
				const float mw = R(C.w * 0.23f);
				meterIn(L, {inner.right() - mw, inner.y, mw, inner.h}, u, true, 0.36f);
				textRight = L.meter.x - R(space6 * u);
			}
		}
		const float textW = std::max(0.0f, textRight - textX);
		L.textColumn = {textX, inner.y, textW, inner.h};
		if (compact) {
			fitText(s, c, u, inner.h);
			const float block = textBlockHeight(s, c, u);
			float y = inner.y + std::max(0.0f, R((inner.h - block) * 0.5f));
			if (s.showProgress && c.hasTimeline) {
				const float ph = std::max(1.0f, R(s.progressHeight * u));
				L.progressVisible = true;
				L.progressRadius = ph * 0.5f;
				L.progress = {textX, R(C.bottom() - R(space2 * u) - ph), textW, ph};
				y -= R(space1 * u * 0.5f);
			}
			stackText(L, s, c, textX, y, textW, TextAlign::Left, false);
			return;
		}
		const float progH = progressRow(L, s, c, textX, inner.bottom(), textW, false);
		float meterH = 0;
		if (band && !placeholder) {
			meterH = R(inner.h * 0.26f);
			const float my = inner.bottom() - progH - R(space3 * u) - meterH;
			meterIn(L, {textX, my, textW, meterH}, u, true);
		}
		float used = progH + (progH > 0 ? R(space3 * u) : 0) + (meterH > 0 ? meterH + R(space3 * u) : 0);
		// As in the base layout: the gap under the text closes a little before the album goes.
		if (used > 0 && s.showAlbum && c.hasAlbum) {
			const float block = textBlockHeight(s, c, u), squeeze = R(space3 * u) - R(space2 * u);
			if (block > inner.h - used + 0.5f && block <= inner.h - used + squeeze + 0.5f)
				used -= squeeze;
		}
		fitText(s, c, u, inner.h - used);
		const float block = textBlockHeight(s, c, u);
		const float y = inner.y + std::max(0.0f, R((inner.h - used - block) * 0.45f));
		stackText(L, s, c, textX, y, textW, TextAlign::Left, false);
		return;
	}

	const bool vertical = s.layout == LayoutMode::Vertical;
	const float progH = progressRowHeight(s, c, u);
	const float gapP = progH > 0 ? R(space4 * u) : 0;
	fitText(s, c, u, inner.h * 0.36f);
	const float block = textBlockHeight(s, c, u);
	float y = inner.y;
	if (vertical) {
		// Cover, text, then a low instrument strip that belongs to the transport row.
		const float gapArt = R(space4 * u);
		const float meterH = placeholder ? 0.0f : R(std::max(28.0f * u, inner.h * 0.085f));
		const float gapM = meterH > 0 ? R(space4 * u) : 0;
		if (art) {
			const float side = std::max(8.0f, std::min(inner.w, inner.h - block - gapP - progH - meterH - gapM - gapArt));
			L.artVisible = true;
			L.artPlacement = ArtPlacement::Inset;
			L.art = {R(inner.x + (inner.w - side) * 0.5f), inner.y, R(side), R(side)};
			L.artRadius = std::min(R(s.artworkRadius * u), side * 0.5f);
			y = L.art.bottom() + gapArt;
		}
		const float bottom = stackText(L, s, c, inner.x, y, inner.w, TextAlign::Left, false);
		// Progress sits under the strip; the strip under the text, spare height above the text group.
		const float rowTop = inner.bottom() - progH;
		if (meterH > 0) {
			const float my = std::max(bottom + gapM, rowTop - gapP - meterH);
			meterIn(L, {inner.x, R(my), inner.w, meterH}, u, false, 0.6f);
		}
		progressRow(L, s, c, inner.x, inner.bottom(), inner.w, false);
		L.textColumn = {inner.x, y, inner.w, inner.bottom() - y};
		return;
	}
	if (s.variant == 2 && !placeholder) {
		// Study: a wide, low strip under the cover, text beside the cover.
		const float stripH = R(inner.h * 0.14f);
		const float top = inner.h - stripH - gapP - progH - R(space3 * u);
		const float side = std::min(top, inner.w * 0.5f);
		if (art) {
			L.artVisible = true;
			L.artPlacement = ArtPlacement::Inset;
			L.art = {inner.x, inner.y, R(side), R(side)};
			L.artRadius = std::min(R(s.artworkRadius * u), side * 0.5f);
		}
		const float tx = art ? L.art.right() + R(space4 * u) : inner.x;
		const float tb = textBlockHeight(s, c, u);
		stackText(L, s, c, tx, inner.y + R(side) - tb, inner.right() - tx, TextAlign::Left, false);
		meterIn(L, {inner.x, inner.y + R(side) + R(space3 * u), inner.w, stripH}, u, false, 0.5f);
		progressRow(L, s, c, inner.x, inner.bottom(), inner.w, false);
		L.textColumn = {tx, inner.y, inner.right() - tx, inner.h};
		return;
	}
	// Square: the cover leads at the top left; the meter is a lane beside it, drawn on
	// the card's material rather than in a box, so the cover keeps the visual weight.
	const float gapArt = R(space4 * u);
	const float top = std::max(8.0f, inner.h - block - gapP - progH - gapArt);
	const float side = std::min(top, inner.w * 0.62f);
	if (art) {
		L.artVisible = true;
		L.artPlacement = ArtPlacement::Inset;
		L.art = {inner.x, inner.y, R(side), R(side)};
		L.artRadius = std::min(R(s.artworkRadius * u), side * 0.5f);
	}
	if (!placeholder) {
		const float mx = art ? L.art.right() + R(space5 * u) : inner.x;
		const float mh = R(side * 0.62f);
		meterIn(L, {mx, inner.y + R(side) - mh, inner.right() - mx, mh}, u, false, 0.4f);
	}
	y = inner.y + R(side) + gapArt;
	stackText(L, s, c, inner.x, y, inner.w, TextAlign::Left, false);
	progressRow(L, s, c, inner.x, inner.bottom(), inner.w, false);
	L.textColumn = {inner.x, y, inner.w, inner.bottom() - y};
}

// ---------------------------------------------------------------------------
// Chromatic

void layoutChromatic(Layout &L, const Style &s, LayoutContent &c)
{
	const float u = L.unit;
	const bool compact = s.layout == LayoutMode::CompactHorizontal;
	const bool horizontal = horizontalLayout(s);
	const bool offsetStack = s.variant == 1; // design study B: straight offset sleeves
	const bool art = s.showArtwork && c.hasArtwork;
	const Rect C = L.card;
	L.cardRadius = std::min(R(s.cornerRadius * u * (compact ? 0.75f : 1.0f)), std::min(C.w, C.h) * 0.5f);
	const float pad = R((compact ? space3 : space5) * u);
	const Rect inner = C.inset(pad);
	constexpr float deg = 3.14159265f / 180.0f;

	auto sleeves = [&](const Rect &cover, bool symmetric, float spread) {
		const float sd = cover.w;
		if (offsetStack) {
			const float step = R(sd * 0.075f);
			L.sleeves[0] = {Rect{cover.x + step * 2, cover.y - step * 2, sd, sd}.scaledAboutCenter(0.86f), 0, L.artRadius};
			L.sleeves[0].rect = L.sleeves[0].rect.translated(step * 0.6f, 0);
			L.sleeves[1] = {Rect{cover.x + step, cover.y - step, sd, sd}.scaledAboutCenter(0.93f), 0, L.artRadius};
			L.sleeveCount = 2;
			return;
		}
		// Sleeves fan from a shared pivot near the bottom of the stack, like records
		// pulled a little way out of a crate: small angles, offsets that follow them.
		if (symmetric) {
			L.sleeves[0] = {cover.translated(-sd * 0.075f * spread, sd * 0.02f).scaledAboutCenter(0.95f), -6.5f * deg * spread, L.artRadius};
			L.sleeves[1] = {cover.translated(sd * 0.075f * spread, sd * 0.005f).scaledAboutCenter(0.95f), 5.0f * deg * spread, L.artRadius};
		} else {
			L.sleeves[0] = {cover.translated(-sd * 0.04f, sd * 0.025f).scaledAboutCenter(0.97f), -6.0f * deg * spread, L.artRadius};
			L.sleeves[1] = {cover.translated(sd * 0.09f, -sd * 0.01f).scaledAboutCenter(0.95f), 4.5f * deg * spread, L.artRadius};
		}
		L.sleeveCount = compact ? 1 : 2;
		if (compact)
			L.sleeves[0] = {cover.translated(sd * 0.07f, sd * 0.0f).scaledAboutCenter(0.96f), 7.5f * deg, L.artRadius};
	};

	if (horizontal) {
		float textX = inner.x;
		if (art) {
			const float side = R(inner.h - (compact ? 0.0f : 2 * u));
			const float lead = compact ? 0.0f : R(side * 0.05f);
			L.artVisible = true;
			L.artPlacement = ArtPlacement::Inset;
			L.art = {inner.x + lead, R(inner.y + (inner.h - side) * 0.5f), side, side};
			L.artRadius = std::min(R(s.artworkRadius * u), side * 0.5f);
			sleeves(L.art, false, 1.0f);
			textX = L.art.right() + R(side * (compact ? 0.17f : 0.16f)) + R((compact ? space3 : space4) * u);
		}
		const float textW = std::max(0.0f, inner.right() - textX - (compact ? 0.0f : R(space1 * u)));
		L.textColumn = {textX, inner.y, textW, inner.h};
		if (compact) {
			// The line hugs the bottom edge; the text centers in the room above it.
			float roomBottom = inner.bottom();
			if (s.showProgress && c.hasTimeline) {
				const float ph = std::max(1.0f, R(s.progressHeight * u));
				L.progressVisible = true;
				L.progressRadius = ph * 0.5f;
				L.progress = {textX, R(C.bottom() - R(space3 * u) - ph), textW, ph};
				// 6 px rather than space2: the line boxes already carry their own leading, and
				// the default card then still holds both lines at the preset text scale.
				roomBottom = L.progress.y - R(6.0f * u);
			}
			const float room = std::max(0.0f, roomBottom - (C.y + R(space2 * u)));
			fitText(s, c, u, room);
			const float block = textBlockHeight(s, c, u);
			const float y = C.y + R(space2 * u) + std::max(0.0f, R((room - block) * 0.5f));
			stackText(L, s, c, textX, y, textW, TextAlign::Left, false);
			return;
		}
		const float progH = progressRow(L, s, c, textX, inner.bottom() - R(space1 * u), textW, false);
		const float used = progH > 0 ? progH + R(space4 * u) : 0;
		fitText(s, c, u, inner.h - used);
		const float block = textBlockHeight(s, c, u);
		const float y = inner.y + std::max(0.0f, R((inner.h - used - block) * 0.5f));
		stackText(L, s, c, textX, y, textW, TextAlign::Left, false);
		return;
	}

	// Square and vertical: a centered sleeve display above a left-aligned text block.
	const bool vertical = s.layout == LayoutMode::Vertical;
	const float progH = progressRowHeight(s, c, u);
	const float gapP = progH > 0 ? R(space4 * u) : 0;
	fitText(s, c, u, inner.h * 0.38f);
	const float block = textBlockHeight(s, c, u);
	const float gapArt = R((vertical ? space8 : space6) * u);
	float y = inner.y;
	if (art) {
		const float room = inner.h - block - gapP - progH - gapArt;
		// The cover is the hero: as large as the sleeves' spread allows across the card.
		const float side = std::max(8.0f, std::floor(std::min(inner.w * (vertical ? 0.84f : 0.66f), room - R(space2 * u))));
		L.artVisible = true;
		L.artPlacement = ArtPlacement::Inset;
		// Spare height is split around the group so it sits as one composed unit.
		L.art = {R(C.cx() - side * 0.5f), R(inner.y + std::max(0.0f, (room - side) * 0.5f) + R(space1 * u)), side, side};
		L.artRadius = std::min(R(s.artworkRadius * u), side * 0.5f);
		sleeves(L.art, true, vertical ? 0.9f : 1.0f);
		y = R(L.art.bottom() + gapArt);
	} else {
		y = inner.y + R((inner.h - block - gapP - progH) * 0.5f);
	}
	const float bottom = stackText(L, s, c, inner.x, y, inner.w, TextAlign::Left, false);
	const float rowH = progressRow(L, s, c, inner.x, inner.bottom(), inner.w, false);
	const float rowBottom = std::min(inner.bottom(), R(bottom + gapP + rowH));
	if (rowH > 0 && rowBottom < inner.bottom())
		progressRow(L, s, c, inner.x, rowBottom, inner.w, false);
	L.textColumn = {inner.x, y, inner.w, rowBottom - y};
}


// ---------------------------------------------------------------------------
// Arcade

// The HUD's own pixel: rims, bevels and steps are drawn in whole multiples of it.
float arcadePx(float u)
{
	return std::max(1.0f, R(u));
}

// Snaps a cover of at most `side` px to whole cells and records the grid.
float arcadeCover(Layout &L, const Style &s, float side)
{
	const int cell = pixelart::cellPx(s.arcadeDetail, side);
	const int n = std::max(4, static_cast<int>(std::floor(side / cell)));
	L.pixelCells = n;
	return static_cast<float>(n * cell);
}

// Whole-pixel segments with even gutters, like a row of HUD lamps.
void arcadeSegments(Layout &L, float u)
{
	if (!L.progressVisible || L.progress.w <= 0)
		return;
	const float gap = std::max(1.0f, R(1.5f * u));
	const float target = std::max(3.0f, R(7.0f * u));
	const int n = std::max(6, static_cast<int>(std::floor((L.progress.w + gap) / (target + gap))));
	const float sw = std::max(1.0f, std::floor((L.progress.w - gap * (n - 1)) / n));
	L.segments = n;
	L.segmentGap = gap;
	L.progress.w = sw * n + gap * (n - 1);
	L.progressRadius = 0;
}

// Elapsed at x, remaining ending at x + w, in Tonearm's pixel numerals.
void arcadeTimes(Layout &L, const Style &s, const LayoutContent &c, float x, float y, float w)
{
	if (!showTimes(s, c))
		return;
	const int k = pixelfont::scaleFor(L.unit);
	const float h = static_cast<float>(pixelfont::lineHeight(k));
	const float tw = static_cast<float>(pixelfont::textWidth("\xE2\x88\x92" "00:00:00", k));
	const FontSpec tf = scaled(s.timeFont, L.unit);
	L.elapsed = box(x, y, tw, tf, TextAlign::Left);
	L.remaining = box(x + w - tw, y, tw, tf, TextAlign::Right);
	L.elapsed.rect.h = L.remaining.rect.h = h;
	L.elapsed.visible = s.times == TimeDisplay::Elapsed || s.times == TimeDisplay::Both;
	L.remaining.visible = s.times == TimeDisplay::Remaining || s.times == TimeDisplay::Both;
}

float arcadeTimesHeight(const Style &s, const LayoutContent &c, float u)
{
	return showTimes(s, c) ? static_cast<float>(pixelfont::lineHeight(pixelfont::scaleFor(u))) : 0.0f;
}

void layoutArcade(Layout &L, const Style &s, LayoutContent &c)
{
	const float u = L.unit;
	const bool compact = s.layout == LayoutMode::CompactHorizontal;
	const bool horizontal = horizontalLayout(s);
	const bool art = s.showArtwork && c.hasArtwork;
	// Whole-pixel card: the stepped silhouette and the bevels need integer edges.
	L.card = snap(L.card);
	const Rect C = L.card;
	L.cardRadius = 0;
	L.pixelUnit = arcadePx(u);
	const float stripH = std::max(2.0f, R(s.progressHeight * u));
	const float gapT = R(6 * u); // strip to time row

	if (horizontal) {
		const float pad = R((compact ? 9.0f : 14.0f) * u);
		float textX = C.x + R((compact ? 14.0f : 20.0f) * u);
		if (art) {
			const float side = arcadeCover(L, s, std::max(8.0f, C.h - 2 * pad));
			L.artVisible = true;
			L.artPlacement = ArtPlacement::Inset;
			L.art = {C.x + pad, R(C.y + (C.h - side) * 0.5f), side, side};
			L.artRadius = 0;
			textX = L.art.right() + R((compact ? 14.0f : 20.0f) * u);
		}
		const float rightEdge = C.right() - R((compact ? 14.0f : 20.0f) * u);
		const float textW = std::max(0.0f, rightEdge - textX);
		const bool timesBelow = !compact && showTimes(s, c);
		float progH = 0;
		if (s.showProgress && c.hasTimeline)
			progH = stripH + (timesBelow ? gapT + arcadeTimesHeight(s, c, u) : 0.0f);
		const float top = C.y + R((compact ? 9.0f : 14.0f) * u);
		const float bottom = C.bottom() - R((compact ? 11.0f : 15.0f) * u);
		const float gapP = progH > 0 ? R((compact ? 7.0f : 12.0f) * u) : 0.0f;
		fitText(s, c, u, bottom - top - progH - gapP);
		const float block = textBlockHeight(s, c, u);
		const float y0 = top + std::max(0.0f, R((bottom - top - progH - gapP - block) * 0.5f));
		stackText(L, s, c, textX, y0, textW, TextAlign::Left, false);
		if (progH > 0) {
			const float sy = R(bottom - progH);
			L.progressVisible = true;
			L.progress = {textX, sy, textW, stripH};
			arcadeSegments(L, u);
			if (timesBelow)
				arcadeTimes(L, s, c, textX, sy + stripH + gapT, L.progress.w);
		}
		L.textColumn = {textX, top, textW, bottom - top};
		return;
	}

	// Square and vertical: the cover in its well at the top, the text group under it,
	// aligned with the cover's edges.
	const bool vertical = s.layout == LayoutMode::Vertical;
	const float pad = R((vertical ? 14.0f : 13.0f) * u);
	const Rect inner = C.inset(pad);
	float progH = 0;
	if (s.showProgress && c.hasTimeline)
		progH = stripH + (showTimes(s, c) ? gapT + arcadeTimesHeight(s, c, u) : 0.0f);
	const float gapP = progH > 0 ? R(12 * u) : 0.0f;
	const float gapArt = R((vertical ? 18.0f : 14.0f) * u);
	fitText(s, c, u, inner.h * 0.4f);
	const float block = textBlockHeight(s, c, u);
	const float group = block + gapP + progH;
	float textX = inner.x, textW = inner.w, y0 = inner.y;
	if (art) {
		const float side = arcadeCover(L, s, std::max(8.0f, std::min(inner.w, inner.h - group - gapArt)));
		// The whole stack is centered vertically, so spare height never collects at one end.
		const float stack = side + gapArt + group;
		const float top = inner.y + std::max(0.0f, R((inner.h - stack) * 0.5f));
		L.artVisible = true;
		L.artPlacement = ArtPlacement::Inset;
		L.art = {R(C.cx() - side * 0.5f), top, side, side};
		L.artRadius = 0;
		textX = L.art.x;
		textW = side;
		y0 = L.art.bottom() + gapArt;
	} else {
		y0 = inner.y + std::max(0.0f, R((inner.h - group) * 0.5f));
	}
	const float bottom = stackText(L, s, c, textX, y0, textW, TextAlign::Left, false);
	if (progH > 0) {
		const float sy = R(bottom + gapP);
		L.progressVisible = true;
		L.progress = {textX, sy, textW, stripH};
		arcadeSegments(L, u);
		arcadeTimes(L, s, c, textX, sy + stripH + gapT, L.progress.w);
	}
	L.textColumn = {textX, y0, textW, std::max(0.0f, inner.bottom() - y0)};
}

} // namespace

void layoutCollection(Layout &L, const Style &s, LayoutContent &c)
{
	switch (s.composition) {
	case Composition::Apex:
		layoutApex(L, s, c);
		break;
	case Composition::Halo:
		layoutHalo(L, s, c);
		break;
	case Composition::Frequency:
		layoutFrequency(L, s, c);
		break;
	case Composition::Chromatic:
		layoutChromatic(L, s, c);
		break;
	case Composition::Arcade:
		layoutArcade(L, s, c);
		break;
	default:
		break;
	}
}

} // namespace tonearm
