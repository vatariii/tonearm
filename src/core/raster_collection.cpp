// SPDX-License-Identifier: GPL-2.0-or-later
#include "raster_collection.hpp"

#include "raster_studio.hpp"

#include "pixel_art.hpp"
#include "shapes.hpp"

#include <algorithm>
#include <cmath>

namespace tonearm {

namespace {

Rect localRect(const Rect &r, const Rect &origin)
{
	return {r.x - origin.x, r.y - origin.y, r.w, r.h};
}

Vec2 localPt(Vec2 p, const Rect &origin)
{
	return {p.x - origin.x, p.y - origin.y};
}

ImagePtr share(Image &&img)
{
	return std::make_shared<const Image>(std::move(img));
}

Oklch lchOf(const Color &c)
{
	return toOklch(toOklab(c));
}

Color fromLch(Oklch l, float alpha = 1.0f)
{
	l.L = std::clamp(l.L, 0.0f, 1.0f);
	l.C = std::max(0.0f, l.C);
	return fromOklab(fromOklch(l), alpha);
}

// Gradient stops interpolated in OKLab, so mid tones stay clean instead of going gray.
std::vector<GradientStop> oklabStops(const Color &a, const Color &b, int n = 7)
{
	const Oklab la = toOklab(a), lb = toOklab(b);
	std::vector<GradientStop> stops;
	for (int i = 0; i < n; ++i) {
		const float t = static_cast<float>(i) / (n - 1);
		const Oklab m{la.L + (lb.L - la.L) * t, la.a + (lb.a - la.a) * t, la.b + (lb.b - la.b) * t};
		stops.push_back({t, fromOklab(m, a.a + (b.a - a.a) * t)});
	}
	return stops;
}

// Chromatic's color field: a lit mid tone and a deep tone from the cover. Neutral covers
// borrow the accent's hue; fully monochrome covers get a quiet graphite with a hint of warmth.
struct Field {
	Color lit, deep, sleeveA, sleeveB;
};

Field chromaticField(const Palette &p)
{
	Oklch d = lchOf(p.dominant), s2 = lchOf(p.secondary), a = lchOf(p.accent);
	// Pick the most colorful of dominant/secondary for the lit tone.
	Oklch lit = d.C >= s2.C ? d : s2;
	Oklch other = d.C >= s2.C ? s2 : d;
	float hue = lit.h, chroma = lit.C;
	if (chroma < 0.035f && a.C >= 0.05f) {
		hue = a.h;
		chroma = std::min(0.09f, a.C * 0.6f);
	}
	const bool mono = chroma < 0.03f;
	if (mono) {
		hue = 1.2f; // warm
		chroma = 0.012f;
	}
	Field f;
	const float litC = mono ? chroma : std::clamp(chroma * 1.15f + 0.02f, 0.05f, 0.155f);
	f.lit = fromLch({std::clamp(lit.L, 0.40f, 0.52f), litC, hue});
	float deepHue = other.C > 0.04f && !mono ? other.h : hue;
	// Keep the far end in the same family: rotate at most ~50 degrees from the lit hue.
	float dh = std::remainder(deepHue - hue, 6.2831853f);
	dh = std::clamp(dh, -0.9f, 0.9f);
	f.deep = fromLch({std::clamp(std::min(other.L, lit.L) * 0.6f, 0.17f, 0.25f), mono ? chroma : std::clamp(litC * 0.8f, 0.03f, 0.11f), hue + dh});
	const float ah = a.C >= 0.05f ? a.h : hue;
	f.sleeveA = fromLch({0.66f, mono ? 0.015f : std::clamp(std::max(a.C, litC) * 0.85f, 0.06f, 0.15f), ah});
	f.sleeveB = fromLch({0.30f, mono ? 0.012f : std::clamp(litC * 0.9f, 0.04f, 0.12f), hue + dh * 0.5f});
	return f;
}

// Apex's panel: graphite with a controlled undertone from the cover, lit from the seam.
// The cover's deep tone is pulled into a narrow lightness and chroma band so a black
// cover still gives a dimensional panel and a vivid one never turns it into Neon.
Color apexPanelBase(const Style &s, const LayerSet &set)
{
	Oklch d = lchOf(set.palette.deep);
	Oklch base = lchOf(s.surfaceColor);
	Oklch out;
	const float chroma = std::clamp(d.C * 0.55f, 0.0f, 0.034f);
	out.L = std::clamp(base.L + 0.045f, 0.17f, 0.22f);
	out.C = chroma;
	out.h = d.C > 0.012f ? d.h : base.h;
	return fromLch(out);
}

void apexCard(Image &card, const Style &s, const DisplayContent &c, const LayerSet &set, float u)
{
	const Layout &L = set.layout;
	const float w = static_cast<float>(card.width()), h = static_cast<float>(card.height());
	const Color base = apexPanelBase(s, set);
	const bool art = L.artVisible;
	const bool horizontal = s.layout == LayoutMode::CompactHorizontal || s.layout == LayoutMode::ExpandedHorizontal;
	const Vec2 sa = localPt(L.seamA, L.card), sb = localPt(L.seamB, L.card);
	const Color white{1, 1, 1, 1}, black{0, 0, 0, 1};
	// Directional light: brightest just past the seam, falling off across the panel.
	if (horizontal) {
		const float from = art ? std::min(sa.x, sb.x) : 0.0f;
		fillRoundRect(card, {0, 0, w, h}, 0,
			      Paint::linear({from, 0}, {w, h * 0.25f}, oklabStops(base.mix(white, 0.05f), base.mix(black, 0.34f), 6)));
	} else {
		const float from = art ? std::min(sa.y, sb.y) : 0.0f;
		fillRoundRect(card, {0, 0, w, h}, 0,
			      Paint::linear({w * 0.1f, from}, {w * 0.3f, h}, oklabStops(base.mix(white, 0.05f), base.mix(black, 0.34f), 6)));
	}
	if (art) {
		// Light thrown by the seam onto the panel: a band parallel to the edge, tinted
		// by the accent, that fades within a fraction of the card. No glow leaves the card.
		if (horizontal) {
			const float bw = h * 0.55f;
			const std::vector<Vec2> band{{sa.x, h}, {sb.x, 0}, {sb.x + bw, 0}, {sa.x + bw, h}};
			const float nx = 1.0f / std::sqrt(1.0f + L.slant * L.slant), ny = L.slant * nx;
			const Vec2 p0{sa.x, h}, p1{sa.x + bw * nx * nx, h + bw * nx * ny};
			fillConvex(card, band, Paint::linear(p0, p1, {{0, set.accent.withAlpha(0.10f)}, {0.35f, set.accent.withAlpha(0.035f)}, {1, set.accent.withAlpha(0.0f)}}));
		} else {
			const float bw = w * 0.30f;
			const std::vector<Vec2> band{{0, sa.y}, {w, sb.y}, {w, sb.y + bw}, {0, sa.y + bw}};
			const float n = 1.0f / std::sqrt(1.0f + L.slant * L.slant);
			const Vec2 p0{0, sa.y}, p1{-bw * L.slant * n * n, sa.y + bw * n * n};
			fillConvex(card, band, Paint::linear(p0, p1, {{0, set.accent.withAlpha(0.09f)}, {0.35f, set.accent.withAlpha(0.03f)}, {1, set.accent.withAlpha(0.0f)}}));
		}
	}
	if (art && L.artBleed) {
		// Square: the band above the seam is the cover's own light, enlarged and soft,
		// graded toward the panel so the sharp cover in front stays the hero. It is
		// brightest along the seam, where the light comes from.
		const Rect b = localRect(L.bleed, L.card);
		Image bleed = coverBleed(c, set.palette, std::max(1, (int)std::lround(w)), std::max(1, (int)std::lround(b.bottom())));
		fillRoundRect(bleed, {0, 0, (float)bleed.width(), (float)bleed.height()}, 0,
			      Paint::linear({0, 0}, {w * 0.35f, (float)bleed.height()},
					    {{0, base.mix(black, 0.25f).withAlpha(0.55f)}, {1, base.withAlpha(0.18f)}}));
		std::vector<Vec2> band{{0, 0}, {w, 0}, {w, sb.y}, {0, sa.y}};
		const std::vector<HalfPlane> planes = convexPlanes(band);
		maskHalfPlanes(bleed, {0, 0}, planes.data(), static_cast<int>(planes.size()));
		composite(card, bleed, 0, 0);
	}
	// A brushed top light and a grounded bottom edge give the panel thickness.
	fillRoundRect(card, {0, 0, w, h * 0.35f}, 0, Paint::linear({0, 0}, {0, h * 0.35f}, {{0, Color{1, 1, 1, 0.05f}}, {1, Color{1, 1, 1, 0}}}));
	fillRoundRect(card, {0, h * 0.6f, w, h * 0.4f}, 0, Paint::linear({0, h * 0.6f}, {0, h}, {{0, Color{0, 0, 0, 0}}, {1, Color{0, 0, 0, 0.22f}}}));
	(void)u;
}

void haloCard(Image &card, const Style &s, const LayerSet &set, float u)
{
	const Layout &L = set.layout;
	const float w = static_cast<float>(card.width()), h = static_cast<float>(card.height());
	const Vec2 c = localPt(L.ringCenter, L.card);
	const bool frameless = s.variant == 1;
	const bool horizontal = s.layout == LayoutMode::CompactHorizontal || s.layout == LayoutMode::ExpandedHorizontal;
	// A night-sky tone taken from the cover: never lighter than dusk, never a flat black.
	Oklch d = lchOf(set.palette.deep), a = lchOf(set.accent);
	const float hue = d.C > 0.015f ? d.h : a.h;
	const Color base = fromLch({0.185f, std::min(0.045f, std::max(d.C, a.C * 0.3f) * 0.7f), hue});
	if (frameless) {
		// Study B: no panel, only a soft shade under the text for legibility.
		const Rect tc = localRect(L.textColumn, L.card);
		fillRoundRect(card, {0, 0, w, h}, 0,
			      Paint::radial({tc.x + tc.w * 0.35f, h * 0.5f}, std::max(tc.w * 0.75f, h), {{0, base.withAlpha(0.72f)}, {1, base.withAlpha(0.0f)}}));
		return;
	}
	const Color white{1, 1, 1, 1}, black{0, 0, 0, 1};
	if (horizontal)
		fillRoundRect(card, {0, 0, w, h}, 0, Paint::linear({c.x, 0}, {w, 0}, oklabStops(base.mix(white, 0.03f), base.mix(black, 0.30f), 6)));
	else
		fillRoundRect(card, {0, 0, w, h}, 0, Paint::linear({0, 0}, {0, h}, oklabStops(base.mix(white, 0.03f), base.mix(black, 0.32f), 6)));
	if (L.ringRadius > 0 || L.artVisible) {
		// The light field: a soft radial glow of the cover's own light behind the orbit,
		// wide enough to be seen across the card but never brighter than a dusk sky.
		const float r = L.ringRadius > 0 ? L.ringRadius : L.art.w * 0.5f;
		const float g = std::clamp(s.glowStrength / 0.6f, 0.0f, 1.6f);
		const Oklch lit{0.56f, std::clamp(a.C * 0.85f, 0.02f, 0.12f), a.h};
		const float reach = horizontal ? r * 4.6f : r * 2.6f;
		fillRoundRect(card, {0, 0, w, h}, 0,
			      Paint::radial(c, reach, {{0, fromLch(lit, 0.6f * g)}, {0.42f, fromLch(lit, 0.26f * g)}, {0.72f, fromLch(lit, 0.07f * g)}, {1, fromLch(lit, 0.0f)}}));
	}
	// A fine top light, as on polished stone, and a quiet floor under the text.
	fillRoundRect(card, {0, 0, w, h * 0.45f}, 0, Paint::linear({0, 0}, {0, h * 0.45f}, {{0, Color{1, 1, 1, 0.05f}}, {1, Color{1, 1, 1, 0}}}));
	(void)u;
}

void frequencyCard(Image &card, const Style &s, const LayerSet &set, float u)
{
	const Layout &L = set.layout;
	const float w = static_cast<float>(card.width()), h = static_cast<float>(card.height());
	// Anodized graphite, faintly warmed by the cover's accent, lit from above.
	const Color base = s.surfaceColor.mix(set.accent, 0.04f);
	const Color white{1, 1, 1, 1}, black{0, 0, 0, 1};
	fillRoundRect(card, {0, 0, w, h}, 0,
		      Paint::linear({0, 0}, {w * 0.12f, h}, oklabStops(base.mix(white, 0.055f), base.mix(black, 0.2f), 5)));
	fillRoundRect(card, {0, 0, w, std::min(h, 10 * u)}, 0,
		      Paint::linear({0, 0}, {0, std::min(h, 10 * u)}, {{0, Color{1, 1, 1, 0.04f}}, {1, Color{1, 1, 1, 0}}}));
	if (!L.meterVisible)
		return;
	const Rect m = localRect(L.meter, L.card);
	const Rect b0 = localRect(meterBandRect(L, 0), L.card), b7 = localRect(meterBandRect(L, L.meterBands - 1), L.card);
	const float hair = std::max(1.0f, 0.75f * u);
	if (L.meterPad > 0) {
		// A recessed display: a shade darker than the panel, an inner shadow under the top
		// lip and a fine line of light along the lower edge. Part of the material, not a box.
		const float r = std::min(std::round(6 * u), m.h * 0.2f);
		fillRoundRect(card, m, r, Paint::linear({0, m.y}, {0, m.bottom()}, {{0, Color{0, 0, 0, 0.30f}}, {1, Color{0, 0, 0, 0.16f}}}));
		fillRoundRect(card, m, r, Paint::linear({0, m.y}, {0, m.y + 6 * u}, {{0, Color{0, 0, 0, 0.22f}}, {1, Color{0, 0, 0, 0}}}));
		strokeRoundRect(card, m, r, hair,
				Paint::linear({0, m.y}, {0, m.bottom()}, {{0, Color{0, 0, 0, 0.22f}}, {0.55f, Color{1, 1, 1, 0.0f}}, {1, Color{1, 1, 1, 0.09f}}}));
	} else if (s.layout == LayoutMode::CompactHorizontal) {
		// Compact: a hairline divider instead of a panel.
		const float x = m.x - std::round(12 * u);
		fillRoundRect(card, {x, m.y, hair, m.h}, 0,
			      Paint::linear({0, m.y}, {0, m.bottom()}, {{0, Color{1, 1, 1, 0}}, {0.5f, Color{1, 1, 1, 0.12f}}, {1, Color{1, 1, 1, 0}}}));
	}
	// Scale: faint level guides across the bars, so silence still reads as an instrument.
	const float x0 = b0.x, x1 = b7.right();
	const int guides = b0.h >= 34 * u ? 3 : (b0.h >= 18 * u ? 1 : 0);
	for (int g = 1; g <= guides; ++g) {
		const float gy = std::round(b0.bottom() - b0.h * g / (guides + 1.0f));
		fillRoundRect(card, {x0, gy, x1 - x0, hair}, 0, Paint::solid(Color{1, 1, 1, 0.035f}));
	}
	// Unlit channels and the zero line each bar rises from.
	for (int i = 0; i < L.meterBands; ++i) {
		const Rect b = localRect(meterBandRect(L, i), L.card);
		fillRoundRect(card, b, std::min(1.5f * u, b.w * 0.5f), Paint::solid(Color{1, 1, 1, 0.03f}));
		const float fh = std::max(1.0f, std::round(1.5f * u));
		fillRoundRect(card, {b.x, b.bottom() - fh, b.w, fh}, std::min(fh * 0.5f, b.w * 0.5f), Paint::solid(Color{1, 1, 1, 0.16f}));
	}
}

void chromaticCard(Image &card, const Style &s, const LayerSet &set, float u)
{
	const Layout &L = set.layout;
	const float w = static_cast<float>(card.width()), h = static_cast<float>(card.height());
	const Field f = chromaticField(set.palette);
	const bool horizontal = s.layout == LayoutMode::CompactHorizontal || s.layout == LayoutMode::ExpandedHorizontal;
	// Base: the lit tone flowing into the deep tone, the light coming from the cover side.
	const Vec2 g0 = horizontal ? Vec2{0, 0} : Vec2{w * 0.2f, 0};
	const Vec2 g1 = horizontal ? Vec2{w, h * 0.6f} : Vec2{w * 0.8f, h};
	fillRoundRect(card, {0, 0, w, h}, 0, Paint::linear(g0, g1, oklabStops(f.lit, f.deep, 8)));
	// Sculpted color: a broad, soft pool of the sleeve tone behind the stack, so the
	// cover sits in its own light, and a cooler secondary pool at the far corner that
	// keeps the field from reading as a single flat gradient.
	if (L.artVisible) {
		const Vec2 c{L.art.cx() - L.card.x, L.art.cy() - L.card.y};
		const float r = L.art.w * (horizontal ? 1.5f : 1.15f);
		Oklch pool = lchOf(f.lit);
		pool.L = std::min(0.75f, pool.L + 0.14f);
		pool.C *= 1.05f;
		fillRoundRect(card, {0, 0, w, h}, 0,
			      Paint::radial(c, r, {{0, fromLch(pool, 0.42f)}, {0.5f, fromLch(pool, 0.14f)}, {1, fromLch(pool, 0.0f)}}));
	}
	{
		Oklch far = lchOf(f.sleeveB);
		far.L = std::max(far.L, 0.34f);
		const Vec2 c = horizontal ? Vec2{w * 1.02f, h * 1.1f} : Vec2{w * 1.0f, h * 1.02f};
		const float r = horizontal ? w * 0.42f : std::max(w, h) * 0.55f;
		fillRoundRect(card, {0, 0, w, h}, 0, Paint::radial(c, r, {{0, fromLch(far, 0.30f)}, {1, fromLch(far, 0.0f)}}));
	}
	// Soft top light and a deeper floor under the progress row.
	fillRoundRect(card, {0, 0, w, h * 0.5f}, 0, Paint::linear({0, 0}, {0, h * 0.5f}, {{0, Color{1, 1, 1, 0.05f}}, {1, Color{1, 1, 1, 0}}}));
	fillRoundRect(card, {0, h * 0.55f, w, h * 0.45f}, 0, Paint::linear({0, h * 0.55f}, {0, h}, {{0, Color{0, 0, 0, 0}}, {1, Color{0, 0, 0, 0.18f}}}));
	(void)u;
}


// ---------------------------------------------------------------------------
// Arcade: a plum panel with a pixel-step silhouette, dithered light and an inset
// bevel, all in whole multiples of the HUD pixel (Layout::pixelUnit).

struct ArcadeTones {
	Color base, glow, sheen;
};

ArcadeTones arcadeTones(const Style &s, const LayerSet &set)
{
	ArcadeTones t{scarlet::plum(), scarlet::crimson(), scarlet::violet()};
	if (s.arcadeTheme == ArcadeTheme::Album && set.palette.valid) {
		// The cover's own color, kept as dark and quiet as the Scarlet panel.
		Oklch d = lchOf(set.palette.dominant);
		d.L = std::clamp(d.L, 0.15f, 0.2f);
		d.C = std::min(d.C, 0.045f);
		t.base = fromLch(d).mix(scarlet::plum(), 0.3f);
		Oklch g = lchOf(set.accent);
		g.L = 0.44f;
		g.C = std::min(g.C, 0.12f);
		t.glow = fromLch(g);
		Oklch v = lchOf(set.palette.secondary);
		v.L = 0.36f;
		v.C = std::min(v.C, 0.07f);
		t.sheen = fromLch(v);
	} else if (s.arcadeTheme == ArcadeTheme::Custom) {
		Oklch g = lchOf(s.accentColor);
		g.L = 0.44f;
		g.C = std::min(g.C, 0.13f);
		t.glow = fromLch(g);
	}
	return t;
}

// Source-over of a straight color onto one premultiplied pixel.
void blendPx(Image &img, int x, int y, const Color &c, float alpha = 1.0f)
{
	if (x < 0 || y < 0 || x >= img.width() || y >= img.height())
		return;
	const float a = std::clamp(c.a * alpha, 0.0f, 1.0f);
	if (a <= 0)
		return;
	uint8_t *p = img.row(y) + x * 4;
	const float src[4] = {c.b * a * 255.0f, c.g * a * 255.0f, c.r * a * 255.0f, a * 255.0f};
	for (int ch = 0; ch < 4; ++ch)
		p[ch] = static_cast<uint8_t>(std::clamp(src[ch] + p[ch] * (1.0f - a), 0.0f, 255.0f) + 0.5f);
}

// A rectangle whose corners are cut in two whole-pixel steps of `step`.
struct Stepped {
	float x, y, w, h, step;
	bool inside(float px, float py) const
	{
		const float dx = px - x, dy = py - y;
		if (dx < 0 || dy < 0 || dx >= w || dy >= h)
			return false;
		const float ex = std::min(dx, w - 1 - dx), ey = std::min(dy, h - 1 - dy);
		return !((ex < 2 * step && ey < step) || (ex < step && ey < 2 * step));
	}
};

void arcadeCard(Image &card, const Style &s, const LayerSet &set, float u)
{
	const int W = card.width(), H = card.height();
	const float P = std::max(1.0f, set.layout.pixelUnit);
	const ArcadeTones t = arcadeTones(s, set);
	card.fill(t.base);
	// Light in pixel-art terms: a low crimson glow and a violet sheen from the upper
	// right, each a few flat levels joined by a 4x4 ordered dither in HUD pixels.
	const float glowTop = H * 0.45f;
	for (int y = 0; y < H; ++y) {
		for (int x = 0; x < W; ++x) {
			const int cx = static_cast<int>(x / P), cy = static_cast<int>(y / P);
			const float b = pixelart::bayer4(cx, cy);
			if (y >= glowTop) {
				const float g = (y - glowTop) / std::max(1.0f, H - glowTop);
				const float level = std::floor(std::clamp(g * g * 3.0f + b, 0.0f, 3.0f));
				if (level > 0)
					blendPx(card, x, y, t.glow, 0.075f * level);
			}
			const float dx = (W - x) / std::max(1.0f, W * 0.45f), dy = y / std::max(1.0f, H * 0.9f);
			const float r = std::sqrt(dx * dx + dy * dy);
			if (r < 1.0f) {
				const float level = std::floor(std::clamp((1.0f - r) * 2.0f + b, 0.0f, 2.0f));
				if (level > 0)
					blendPx(card, x, y, t.sheen, 0.07f * level);
			}
		}
	}
	(void)u;
}

void arcadeMask(Image &card, const Layout &L)
{
	const float P = std::max(1.0f, L.pixelUnit);
	const Stepped shape{0, 0, static_cast<float>(card.width()), static_cast<float>(card.height()), 2 * P};
	for (int y = 0; y < card.height(); ++y) {
		uint8_t *p = card.row(y);
		for (int x = 0; x < card.width(); ++x, p += 4)
			if (!shape.inside(x + 0.5f, y + 0.5f))
				p[0] = p[1] = p[2] = p[3] = 0;
	}
}

// Rim, bevel, inset frame, the cover's well and two quiet motes.
void arcadeFrame(Image &card, const Style &s, const LayerSet &set)
{
	const Layout &L = set.layout;
	const float P = std::max(1.0f, L.pixelUnit);
	const int W = card.width(), H = card.height();
	const float k = std::clamp(s.borderOpacity, 0.0f, 1.0f);
	const Stepped shape{0, 0, static_cast<float>(W), static_cast<float>(H), 2 * P};
	const Color rim = Color::hex("#07040a");
	const Color hi = scarlet::rose(), lo = Color{0, 0, 0, 1}, inset = scarlet::wine();
	auto in = [&](float x, float y) { return shape.inside(x + 0.5f, y + 0.5f); };
	for (int y = 0; y < H; ++y) {
		for (int x = 0; x < W; ++x) {
			if (!in(x, y))
				continue;
			const bool edge1 = !in(x - P, y) || !in(x + P, y) || !in(x, y - P) || !in(x, y + P);
			if (edge1) {
				blendPx(card, x, y, rim, 0.92f);
				continue;
			}
			const bool topLeft2 = !in(x, y - 2 * P) || !in(x - 2 * P, y);
			const bool botRight2 = !in(x, y + 2 * P) || !in(x + 2 * P, y);
			if (topLeft2) {
				blendPx(card, x, y, hi, 0.42f * k);
				continue;
			}
			if (botRight2) {
				blendPx(card, x, y, lo, 0.5f * k);
				continue;
			}
			const bool ring4 = !in(x - 4 * P, y) || !in(x + 4 * P, y) || !in(x, y - 4 * P) || !in(x, y + 4 * P);
			const bool ring3 = !in(x - 3 * P, y) || !in(x + 3 * P, y) || !in(x, y - 3 * P) || !in(x, y + 3 * P);
			if (ring4 && !ring3)
				blendPx(card, x, y, inset, 0.85f * k);
		}
	}

	if (L.artVisible) {
		// The well: a dark recess two HUD pixels wide (it shows through the cover's cut
		// corner cells), with a raised bevel around it: gold light above, wine below.
		const Rect a = localRect(L.art, L.card);
		const Stepped well{a.x - 2 * P, a.y - 2 * P, a.w + 4 * P, a.h + 4 * P, P};
		const Stepped outer{a.x - 3 * P, a.y - 3 * P, a.w + 6 * P, a.h + 6 * P, P};
		const int x0 = std::max(0, static_cast<int>(outer.x)), y0 = std::max(0, static_cast<int>(outer.y));
		const int x1 = std::min(W, static_cast<int>(outer.x + outer.w)), y1 = std::min(H, static_cast<int>(outer.y + outer.h));
		for (int y = y0; y < y1; ++y) {
			for (int x = x0; x < x1; ++x) {
				const float px = x + 0.5f, py = y + 0.5f;
				if (well.inside(px, py)) {
					blendPx(card, x, y, Color::hex("#060308"));
				} else if (outer.inside(px, py)) {
					const bool upper = py < a.y || (px < a.x && py < a.y + a.h);
					blendPx(card, x, y, upper ? scarlet::gold() : scarlet::wine(), upper ? 0.38f * k + 0.1f : 0.75f);
				}
			}
		}
	}

	// Two four-point motes in the margins, fixed in place (never animated, never audio).
	auto mote = [&](float cx, float cy, float alpha) {
		const int x = static_cast<int>(std::round(cx)), y = static_cast<int>(std::round(cy)), p = static_cast<int>(P);
		for (int dy = 0; dy < p; ++dy)
			for (int dx = 0; dx < p; ++dx) {
				blendPx(card, x + dx, y + dy, scarlet::gold(), alpha);
				blendPx(card, x + dx - p, y + dy, scarlet::gold(), alpha * 0.45f);
				blendPx(card, x + dx + p, y + dy, scarlet::gold(), alpha * 0.45f);
				blendPx(card, x + dx, y + dy - p, scarlet::gold(), alpha * 0.45f);
				blendPx(card, x + dx, y + dy + p, scarlet::gold(), alpha * 0.45f);
			}
	};
	const float m = std::floor(7 * P);
	if (W > 60 * P && H > 20 * P) {
		mote(W - m - P, m * 0.8f, 0.55f);
		if (L.artVisible) {
			const Rect a = localRect(L.art, L.card);
			if (a.bottom() + 9 * P < H)
				mote(a.right() + 4 * P, a.bottom() + 4 * P, 0.35f);
			else if (s.layout == LayoutMode::Square || s.layout == LayoutMode::Vertical)
				mote(a.right() + 5 * P, a.y + 2 * P, 0.35f);
		}
	}
}

} // namespace

bool isCollection(Composition c)
{
	return c == Composition::Apex || c == Composition::Halo || c == Composition::Frequency || c == Composition::Chromatic ||
	       c == Composition::Arcade || isStudio(c);
}

void tuneCollectionAccent(const Style &s, LayerSet &set)
{
	if (isStudio(s.composition)) {
		tuneStudioAccent(s, set);
		return;
	}
	if (s.accentMode != AccentMode::FromArtwork)
		return;
	Oklch a = lchOf(set.accent);
	switch (s.composition) {
	case Composition::Apex:
		// Luminous, saturated light; monochrome covers get a cool white.
		if (a.C > 0.04f) {
			a.C = std::min(0.21f, a.C * 1.3f + 0.02f);
			a.L = std::clamp(a.L, 0.76f, 0.86f);
		} else {
			a = {0.9f, 0.012f, 3.6f};
		}
		break;
	case Composition::Halo:
		// Soft and luminous rather than vivid.
		if (a.C > 0.03f) {
			a.C = std::clamp(a.C * 0.85f, 0.05f, 0.13f);
			a.L = std::clamp(a.L, 0.8f, 0.88f);
		} else {
			a = {0.9f, 0.018f, 1.2f};
		}
		break;
	case Composition::Frequency:
		if (a.C > 0.04f) {
			a.C = std::min(0.19f, a.C * 1.15f + 0.015f);
			a.L = std::clamp(a.L, 0.72f, 0.82f);
		} else {
			a = {0.86f, 0.02f, 2.5f};
		}
		break;
	case Composition::Arcade:
		// Album theme: the cover's accent as warm lamp light, never neon.
		if (a.C > 0.035f) {
			a.C = std::clamp(a.C, 0.07f, 0.15f);
			a.L = std::clamp(a.L, 0.7f, 0.8f);
		} else {
			a = {0.8f, 0.07f, 0.35f}; // monochrome covers: Scarlet's rose
		}
		break;
	case Composition::Chromatic: {
		// Progress reads as a pale tint of the cover against the color field.
		const float C = a.C > 0.03f ? 0.045f : 0.012f;
		a = {0.94f, C, a.C > 0.03f ? a.h : 1.2f};
		break;
	}
	default:
		return;
	}
	set.accent = fromLch(a);
}

void paintCollectionBackdrop(Image &surface, const Style &s, const LayerSet &set, float u)
{
	if (isStudio(s.composition)) {
		paintStudioBackdrop(surface, s, set, u);
		return;
	}
	const Layout &L = set.layout;
	const float k = s.shadowStrength;
	if (!L.cardShape.empty() && k > 0) {
		// Shadow of the blade, following its chamfers.
		const Rect b = boundsOf(L.cardShape);
		const float blurR = 20.0f * u;
		const int pad = static_cast<int>(std::ceil(blurR * 1.5f)) + 2;
		Image tmp(static_cast<int>(std::ceil(b.w)) + pad * 2, static_cast<int>(std::ceil(b.h)) + pad * 2);
		std::vector<Vec2> pts;
		for (const Vec2 &p : L.cardShape)
			pts.push_back({p.x - b.x + pad, p.y - b.y + pad});
		Image contact = tmp;
		fillConvex(tmp, pts, Paint::solid(Color{0, 0, 0, 0.44f * k}));
		blur(tmp, blurR);
		composite(surface, tmp, static_cast<int>(std::lround(b.x)) - pad, static_cast<int>(std::lround(b.y + 8 * u)) - pad);
		fillConvex(contact, pts, Paint::solid(Color{0, 0, 0, 0.3f * k}));
		blur(contact, 3.0f * u);
		composite(surface, contact, static_cast<int>(std::lround(b.x)) - pad, static_cast<int>(std::lround(b.y + 1 * u)) - pad);
	}
	if (s.composition == Composition::Halo && L.artVisible && L.ringRadius > 0) {
		// The halo spills softly past the panel.
		const float g = std::clamp(s.glowStrength, 0.0f, 1.0f);
		const float r = L.ringRadius * 1.9f;
		fillRoundRect(surface, {L.ringCenter.x - r, L.ringCenter.y - r, r * 2, r * 2}, r,
			      Paint::radial(L.ringCenter, r, {{0, set.accent.withAlpha(0.16f * g)}, {0.55f, set.accent.withAlpha(0.06f * g)}, {1, set.accent.withAlpha(0)}}));
	}
}

void paintCollectionCard(Image &card, const Style &s, const DisplayContent &c, const LayerSet &set, float u)
{
	switch (s.composition) {
	case Composition::Apex:
		apexCard(card, s, c, set, u);
		break;
	case Composition::Halo:
		haloCard(card, s, set, u);
		break;
	case Composition::Frequency:
		frequencyCard(card, s, set, u);
		break;
	case Composition::Chromatic:
		chromaticCard(card, s, set, u);
		break;
	case Composition::Arcade:
		arcadeCard(card, s, set, u);
		break;
	default:
		paintStudioCard(card, s, c, set, u);
		break;
	}
}

void maskCollectionCard(Image &card, const Layout &L)
{
	if (L.panelSilhouette || !L.notches.empty()) {
		maskStudioCard(card, L);
		return;
	}
	if (L.pixelUnit > 0) {
		arcadeMask(card, L);
		return;
	}
	if (L.cardShape.empty()) {
		applyRoundedMask(card, L.cardRadius);
		return;
	}
	std::vector<Vec2> pts;
	for (const Vec2 &p : L.cardShape)
		pts.push_back(localPt(p, L.card));
	const std::vector<HalfPlane> planes = convexPlanes(pts);
	maskHalfPlanes(card, {0, 0}, planes.data(), static_cast<int>(planes.size()));
}

void strokeCollectionCard(Image &card, const Style &s, const LayerSet &set, float u)
{
	const Layout &L = set.layout;
	if (s.composition == Composition::Arcade) {
		arcadeFrame(card, s, set);
		return;
	}
	if (isStudio(s.composition)) {
		strokeStudioCard(card, s, set, u);
		return;
	}
	if (s.borderOpacity <= 0 || (s.composition == Composition::Halo && s.variant == 1))
		return;
	const float h = static_cast<float>(card.height());
	const Paint edge = Paint::linear({0, 0}, {0, h}, {{0, Color{1, 1, 1, s.borderOpacity}}, {1, Color{1, 1, 1, s.borderOpacity * 0.3f}}});
	if (!L.cardShape.empty()) {
		std::vector<Vec2> pts;
		for (const Vec2 &p : L.cardShape)
			pts.push_back(localPt(p, L.card));
		strokeConvex(card, pts, std::max(1.0f, u), edge);
		return;
	}
	strokeRoundRect(card, {0, 0, static_cast<float>(card.width()), h}, L.cardRadius, std::max(1.0f, u), edge);
}

void finishCollectionArt(Image &art, const Style &s, const LayerSet &set, float u)
{
	const float w = static_cast<float>(art.width()), h = static_cast<float>(art.height());
	const float r = set.layout.artRadius;
	switch (s.composition) {
	case Composition::Halo:
		strokeRoundRect(art, {0, 0, w, h}, r, std::max(1.0f, 0.75f * u),
				Paint::linear({0, 0}, {0, h}, {{0, Color{1, 1, 1, 0.22f}}, {1, Color{1, 1, 1, 0.06f}}}));
		break;
	case Composition::Chromatic:
		strokeRoundRect(art, {0, 0, w, h}, r, std::max(1.0f, 0.75f * u),
				Paint::linear({0, 0}, {0, h}, {{0, Color{1, 1, 1, 0.24f}}, {1, Color{1, 1, 1, 0.06f}}}));
		break;
	case Composition::Frequency:
		strokeRoundRect(art, {0, 0, w, h}, r, std::max(1.0f, 0.75f * u), Paint::solid(Color{1, 1, 1, 0.10f}));
		break;
	default:
		if (isStudio(s.composition))
			finishStudioArt(art, s, set, u);
		break;
	}
}

void collectionLayers(const Style &s, const DisplayContent &c, LayerSet &set, float u)
{
	if (isStudio(s.composition)) {
		studioLayers(s, c, set, u);
		return;
	}
	const Layout &L = set.layout;
	if (s.composition == Composition::Apex && L.artVisible && !set.placeholder) {
		// The seam: a crisp, narrow line of light along the cover's edge, a tight inner
		// glow and a broad, faint secondary glow. All of it is masked to the blade.
		const float wd = std::max(1.0f, std::round(1.5f * u * 2) / 2);
		const float glowR = 3.0f * u, wideR = 9.0f * u;
		const bool horizontal = s.layout == LayoutMode::CompactHorizontal || s.layout == LayoutMode::ExpandedHorizontal;
		const Vec2 a = L.seamA, b = L.seamB;
		std::vector<Vec2> line = horizontal ? std::vector<Vec2>{a, b, {b.x + wd, b.y}, {a.x + wd, a.y}}
						    : std::vector<Vec2>{a, b, {b.x, b.y + wd}, {a.x, a.y + wd}};
		const Rect bb = boundsOf(line);
		const int pad = static_cast<int>(std::ceil(wideR * 2.5f)) + 2;
		Image img(static_cast<int>(std::ceil(bb.w)) + pad * 2, static_cast<int>(std::ceil(bb.h)) + pad * 2);
		const Rect origin{std::floor(bb.x) - pad, std::floor(bb.y) - pad, static_cast<float>(img.width()), static_cast<float>(img.height())};
		std::vector<Vec2> local;
		for (const Vec2 &p : line)
			local.push_back(localPt(p, origin));
		const float g = std::clamp(s.glowStrength, 0.0f, 1.0f);
		Image wide(img.width(), img.height());
		fillConvex(wide, local, Paint::solid(set.accent));
		blur(wide, wideR);
		multiplyAlpha(wide, 0.55f * g);
		composite(img, wide, 0, 0);
		Image glowImg(img.width(), img.height());
		fillConvex(glowImg, local, Paint::solid(set.accent));
		blur(glowImg, glowR);
		multiplyAlpha(glowImg, 0.8f * g);
		composite(img, glowImg, 0, 0);
		fillConvex(img, local, Paint::solid(set.accent.mix(Color{1, 1, 1, 1}, 0.45f)));
		// Keep the seam inside the blade.
		std::vector<Vec2> card;
		for (const Vec2 &p : L.cardShape)
			card.push_back(localPt(p, origin));
		const std::vector<HalfPlane> planes = convexPlanes(card);
		maskHalfPlanes(img, {0, 0}, planes.data(), static_cast<int>(planes.size()));
		set.seam.image = share(std::move(img));
		set.seam.id = nextImageId();
		set.seam.dst = origin;
		set.seam.box = bb;
	}

	if (s.composition == Composition::Chromatic && L.artVisible && !set.placeholder) {
		const Field f = chromaticField(set.palette);
		const Color tones[2] = {f.sleeveB, f.sleeveA};
		for (int i = 0; i < L.sleeveCount; ++i) {
			const auto &sl = L.sleeves[i];
			const Color col = L.sleeveCount == 1 ? f.sleeveA : tones[i];
			const float blurR = 12.0f * u;
			const Rect rb = rotatedBounds(sl.rect, sl.angle);
			const int pad = static_cast<int>(std::ceil(blurR * 1.6f + 6 * u));
			Image img(static_cast<int>(std::ceil(rb.w)) + pad * 2, static_cast<int>(std::ceil(rb.h)) + pad * 2);
			const Rect origin{std::floor(rb.x) - pad, std::floor(rb.y) - pad, static_cast<float>(img.width()), static_cast<float>(img.height())};
			const Rect lr = localRect(sl.rect, origin);
			// Two shadows: a broad directional one (light from the upper left) and a tight
			// contact shadow where the sleeve rests on the one beneath it.
			Image sh(img.width(), img.height());
			fillRotatedRoundRect(sh, lr.translated(2.5f * u, 6 * u), sl.radius, sl.angle, Paint::solid(Color{0, 0, 0, 0.40f * s.artworkShadow}));
			blur(sh, blurR);
			composite(img, sh, 0, 0);
			Image contact(img.width(), img.height());
			fillRotatedRoundRect(contact, lr.translated(0.5f * u, 1.5f * u), sl.radius, sl.angle, Paint::solid(Color{0, 0, 0, 0.45f * s.artworkShadow}));
			blur(contact, 2.0f * u);
			composite(img, contact, 0, 0);
			// Board thickness: a darker body offset under the face shows the sleeve's edge.
			Oklch edgeTone = lchOf(col);
			edgeTone.L *= 0.62f;
			fillRotatedRoundRect(img, lr.translated(0.6f * u, 1.6f * u), sl.radius, sl.angle, Paint::solid(fromLch(edgeTone)));
			Oklch top = lchOf(col);
			top.L = std::min(0.95f, top.L + 0.07f);
			Oklch bot = lchOf(col);
			bot.L = std::max(0.0f, bot.L - 0.05f);
			fillRotatedRoundRect(img, lr, sl.radius, sl.angle,
					     Paint::linear({lr.x, lr.y}, {lr.x + lr.w * 0.4f, lr.bottom()}, oklabStops(fromLch(top), fromLch(bot), 5)));
			// Edge light so each sleeve reads as card stock, not a flat shape.
			Image edge(img.width(), img.height());
			fillRotatedRoundRect(edge, lr, sl.radius, sl.angle, Paint::solid(Color{1, 1, 1, 0.22f}));
			Image hole(img.width(), img.height());
			const float e = std::max(1.0f, 0.75f * u);
			fillRotatedRoundRect(hole, {lr.x + e, lr.y + e, lr.w - 2 * e, lr.h - 2 * e}, std::max(0.0f, sl.radius - e), sl.angle,
					     Paint::solid(Color{1, 1, 1, 1}));
			for (int y = 0; y < edge.height(); ++y) {
				uint8_t *p = edge.row(y);
				const uint8_t *q = hole.row(y);
				for (int x = 0; x < edge.width(); ++x, p += 4, q += 4) {
					const float keep = 1.0f - q[3] / 255.0f;
					for (int ch = 0; ch < 4; ++ch)
						p[ch] = static_cast<uint8_t>(p[ch] * keep + 0.5f);
				}
			}
			composite(img, edge, 0, 0);
			set.sleeves[i].image = share(std::move(img));
			set.sleeves[i].id = nextImageId();
			set.sleeves[i].dst = origin;
			set.sleeves[i].box = sl.rect;
		}
	}

	if (s.composition == Composition::Frequency) {
		Oklch a = lchOf(set.accent);
		Oklch hi = a, lo = a, pk = a;
		hi.L = std::min(0.94f, a.L + 0.07f);
		lo.L = std::max(0.36f, a.L - 0.24f);
		lo.C = a.C * 0.9f;
		pk.L = std::min(0.97f, a.L + 0.15f);
		pk.C = a.C * 0.55f;
		set.meterHigh = fromLch(hi);
		set.meterLow = fromLch(lo);
		set.meterPeak = fromLch(pk);
		set.meterRest = Color{1, 1, 1, 0.03f};
	}
	(void)c;
}

} // namespace tonearm
