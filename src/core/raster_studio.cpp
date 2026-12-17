// SPDX-License-Identifier: GPL-2.0-or-later
#include "raster_studio.hpp"

#include "shapes.hpp"

#include <algorithm>
#include <cmath>

namespace tonearm {

namespace {

constexpr float kPi = 3.14159265f;

Rect localRect(const Rect &r, const Rect &origin)
{
	return {r.x - origin.x, r.y - origin.y, r.w, r.h};
}

ImagePtr share(Image &&img)
{
	return std::make_shared<const Image>(std::move(img));
}

Oklch lchOf(const Color &c)
{
	return toOklch(toOklab(c));
}

Color lch(float L, float C, float h, float alpha = 1.0f)
{
	return fromOklab(fromOklch({std::clamp(L, 0.0f, 1.0f), std::max(0.0f, C), h}), alpha);
}

Color withL(const Color &c, float L)
{
	Oklch l = lchOf(c);
	return lch(L, l.C, l.h, c.a);
}

Color shade(const Color &c, float dL)
{
	Oklch l = lchOf(c);
	return lch(l.L + dL, l.C, l.h, c.a);
}

void fill(Image &img, const Rect &r, float radius, const Color &c)
{
	fillRoundRect(img, r, radius, Paint::solid(c));
}

void vertical(Image &img, const Rect &r, float radius, const Color &top, const Color &bottom)
{
	fillRoundRect(img, r, radius, Paint::linear({r.x, r.y}, {r.x, r.bottom()}, {{0, top}, {1, bottom}}));
}

void circle(Image &img, float cx, float cy, float r, const Paint &p)
{
	fillRoundRect(img, {cx - r, cy - r, r * 2, r * 2}, r, p);
}

// Multiplies every pixel (premultiplied) by the mask's alpha, or by its inverse.
void applyMask(Image &img, const Image &mask, bool invert)
{
	const int w = std::min(img.width(), mask.width()), h = std::min(img.height(), mask.height());
	for (int y = 0; y < h; ++y) {
		uint8_t *p = img.row(y);
		const uint8_t *m = mask.row(y);
		for (int x = 0; x < w; ++x, p += 4, m += 4) {
			const float k = invert ? 1.0f - m[3] / 255.0f : m[3] / 255.0f;
			if (k >= 0.999f)
				continue;
			for (int ch = 0; ch < 4; ++ch)
				p[ch] = static_cast<uint8_t>(p[ch] * k + 0.5f);
		}
	}
}

// Clears a rounded rect out of an image.
void punch(Image &img, const Rect &r, float radius)
{
	Image m(img.width(), img.height());
	fill(m, r, radius, Color{1, 1, 1, 1});
	applyMask(img, m, true);
}

// The silhouette of the card in card-local coordinates (panels or the rounded card,
// less the notches) as an alpha mask.
Image silhouette(const Layout &L, int w, int h, float ox = 0, float oy = 0)
{
	Image m(w, h);
	const Rect c = L.card;
	if (L.panelSilhouette) {
		for (const auto &p : L.panels)
			if (p.role != 9)
				fill(m, {p.rect.x - c.x + ox, p.rect.y - c.y + oy, p.rect.w, p.rect.h}, p.radius, Color{1, 1, 1, 1});
	} else {
		fill(m, {ox, oy, c.w, c.h}, L.cardRadius, Color{1, 1, 1, 1});
	}
	if (!L.notches.empty() && L.notchRadius > 0) {
		Image holes(w, h);
		for (const Vec2 &n : L.notches)
			circle(holes, n.x - c.x + ox, n.y - c.y + oy, L.notchRadius, Paint::solid(Color{1, 1, 1, 1}));
		applyMask(m, holes, true);
	}
	return m;
}

uint32_t hash32(uint32_t x)
{
	x ^= x >> 16;
	x *= 0x7feb352dU;
	x ^= x >> 15;
	x *= 0x846ca68bU;
	x ^= x >> 16;
	return x;
}

// Soft, low-frequency mottling (paper fibre, brushed metal) baked at low alpha.
void mottle(Image &img, uint32_t seed, float amount, float scale, bool streaks)
{
	const int sw = std::max(4, static_cast<int>(img.width() / scale)), sh = std::max(4, static_cast<int>(img.height() / (streaks ? 1.0f : scale)));
	Image n(sw, sh);
	for (int y = 0; y < sh; ++y) {
		uint8_t *p = n.row(y);
		for (int x = 0; x < sw; ++x, p += 4) {
			const uint32_t r = hash32(seed ^ static_cast<uint32_t>(y * 7919 + (streaks ? 0 : x * 104729)));
			const uint32_t r2 = hash32(r ^ static_cast<uint32_t>(x * 31));
			const float v = streaks ? ((r & 0xff) / 255.0f) * 0.75f + ((r2 & 0xff) / 255.0f) * 0.25f : (r & 0xff) / 255.0f;
			const uint8_t g = v > 0.5f ? 255 : 0;
			const uint8_t a = static_cast<uint8_t>(std::fabs(v - 0.5f) * 2.0f * amount * 255.0f);
			p[0] = p[1] = p[2] = static_cast<uint8_t>(g * a / 255);
			p[3] = a;
		}
	}
	if (!streaks)
		blur(n, 1.2f);
	Image big = resize(n, img.width(), img.height());
	// Only where the card already has paint.
	for (int y = 0; y < img.height(); ++y) {
		uint8_t *b = big.row(y);
		const uint8_t *q = img.row(y);
		for (int x = 0; x < img.width(); ++x, b += 4, q += 4) {
			const float k = q[3] / 255.0f;
			for (int ch = 0; ch < 4; ++ch)
				b[ch] = static_cast<uint8_t>(b[ch] * k + 0.5f);
		}
	}
	composite(img, big, 0, 0);
}

// The cover's own light filling `r` (blurred, softened, never sharp).
void bleed(Image &card, const DisplayContent &c, const Palette &pal, const Rect &r, float sat, float bright, float opacity = 1.0f)
{
	const int w = std::max(1, static_cast<int>(std::lround(r.w))), h = std::max(1, static_cast<int>(std::lround(r.h)));
	Image b = coverBleed(c, pal, w, h);
	adjustColor(b, sat, bright);
	composite(card, b, static_cast<int>(std::lround(r.x)), static_cast<int>(std::lround(r.y)), opacity);
}

bool horizontal(const Style &s)
{
	return s.layout == LayoutMode::CompactHorizontal || s.layout == LayoutMode::ExpandedHorizontal;
}

// Duotone fields from OKLCH roles: A deep (L <= 0.32), B light (L >= 0.82). A monochrome
// cover gets a warm graphite and paper pair.
void duotoneFields(const Palette &p, Color &A, Color &B)
{
	const Oklch a = lchOf(p.accent), d = lchOf(p.dominant);
	const bool colorful = a.C > 0.045f || d.C > 0.04f;
	const float h = a.C > 0.045f ? a.h : d.h;
	if (!colorful) {
		A = lch(0.24f, 0.008f, 1.2f);
		B = lch(0.92f, 0.012f, 1.4f);
		return;
	}
	// A curated pair, not a tint ramp: a deep, held-back ink field and a pale field whose
	// hue is turned a little warmer or cooler so the two read as chosen, not computed.
	const float C = std::clamp(std::max(a.C, d.C), 0.06f, 0.15f);
	A = lch(0.26f, std::min(0.1f, C * 0.62f), h);
	const float turn = std::sin(h) > 0 ? 0.42f : -0.42f;
	B = lch(0.91f, std::min(0.034f, C * 0.26f), h + turn);
}

// --- Per preset cards (card-local coordinates) ---------------------------------

void mosaicCard(Image &card, const Style &s, const LayerSet &set, float u)
{
	const Layout &L = set.layout;
	const Color base = s.artworkBackground ? s.surfaceColor.mix(set.palette.deep, 0.45f) : s.surfaceColor;
	// The meta tile: a tonal gradient drawn from the cover (its dominant into its deep).
	const Oklch dom = lchOf(set.palette.dominant), dp = lchOf(set.palette.deep);
	const Color metaA = lch(std::clamp(dom.L * 0.45f, 0.2f, 0.27f), std::min(dom.C * 0.7f, 0.07f), dom.h);
	const Color metaB = lch(std::clamp(dp.L, 0.13f, 0.18f), std::min(dp.C, 0.04f), dp.h);
	for (const auto &p : L.panels) {
		const Rect r = localRect(p.rect, L.card);
		if (p.role == 2) {
			// The rail: an inset instrument, darker than its neighbours, shaded from above.
			const Color rc = shade(base, -0.035f);
			vertical(card, r, p.radius, shade(rc, -0.02f), shade(rc, 0.01f));
			strokeRoundRect(card, r.inset(std::max(0.5f, 0.5f * u)), p.radius, std::max(1.0f, u),
				Paint::linear({0, r.y}, {0, r.bottom()}, {{0, Color{0, 0, 0, 0.45f}}, {0.5f, Color{0, 0, 0, 0.1f}}, {1, Color{1, 1, 1, 0.07f}}}));
			continue;
		}
		fillRoundRect(card, r, p.radius, Paint::linear({r.x, r.y}, {r.right(), r.bottom()}, {{0, metaA}, {1, metaB}}));
		// A faint light on the upper edge of the tile.
		fillRoundRect(card, r, p.radius, Paint::linear({0, r.y}, {0, r.y + std::min(r.h, 26 * u)},
			{{0, Color{1, 1, 1, 0.06f}}, {1, Color{1, 1, 1, 0}}}));
	}
}

void auraCard(Image &card, const Style &s, const DisplayContent &c, const LayerSet &set, float u)
{
	const Layout &L = set.layout;
	const Rect r{0, 0, static_cast<float>(card.width()), static_cast<float>(card.height())};
	// The panel is a softened crop of the cover itself, over a floor of its own colour so
	// a dark cover never makes a black slab.
	const Oklch dom = lchOf(set.palette.dominant);
	fill(card, r, 0, lch(std::clamp(dom.L, 0.32f, 0.5f), std::min(dom.C, 0.12f), dom.h));
	if (L.artVisible) {
		Image crop = coverCrop(c, set.palette, card.width(), card.height());
		adjustColor(crop, 1.1f, 0.95f);
		composite(card, crop, 0, 0, 0.82f);
	}
	// A scrim toward the type keeps white text at 4.5:1 without dimming it to black.
	const Color deep = lch(std::clamp(lchOf(set.palette.deep).L, 0.12f, 0.2f), std::min(lchOf(set.palette.deep).C, 0.06f), lchOf(set.palette.deep).h);
	if (horizontal(s)) {
		const float ax = L.artVisible ? L.art.right() - L.card.x : 0;
		fillRoundRect(card, r, 0, Paint::linear({ax - 20 * u, 0}, {r.w, 0}, {{0, deep.withAlpha(0.3f)}, {0.3f, deep.withAlpha(0.5f)}, {1, deep.withAlpha(0.56f)}}));
	} else {
		fillRoundRect(card, r, 0, Paint::linear({0, 0}, {0, r.h}, {{0, deep.withAlpha(0.32f)}, {0.4f, deep.withAlpha(0.52f)}, {1, deep.withAlpha(0.6f)}}));
	}
	fillRoundRect(card, r, 0, Paint::linear({0, 0}, {0, std::min(r.h, 40 * u)}, {{0, Color{1, 1, 1, 0.1f}}, {1, Color{1, 1, 1, 0}}}));
}

void galleryCard(Image &card, const Style &s, const LayerSet &set, float u)
{
	const Layout &L = set.layout;
	const Rect r{0, 0, static_cast<float>(card.width()), static_cast<float>(card.height())};
	// A cool plaster wall, lit from the upper left.
	vertical(card, r, 0, shade(s.surfaceColor, 0.014f), shade(s.surfaceColor, -0.02f));
	fillRoundRect(card, r, 0, Paint::radial({r.w * 0.12f, -r.h * 0.2f}, std::max(r.w, r.h) * 0.95f,
		{{0, Color{1, 1, 1, 0.22f}}, {1, Color{1, 1, 1, 0}}}));
	mottle(card, static_cast<uint32_t>(set.serial), 0.035f, 12.0f * u, false);
	if (!L.artVisible || L.feature.empty())
		return;
	const Rect f = localRect(L.feature, L.card), m = localRect(L.feature2, L.card), a = localRect(L.art, L.card);
	// The shadow falls down and to the right, away from the light.
	dropShadow(card, f.translated(4 * u, 0), 0, 11 * u, 7 * u, Color{0.05f, 0.06f, 0.08f, 0.30f});
	dropShadow(card, f.translated(1 * u, 0), 0, 2 * u, 1.5f * u, Color{0, 0, 0, 0.32f});
	// The moulding: satin charcoal with a lit outer edge and a shaded inner lip.
	fillRoundRect(card, f, 0, Paint::linear({f.x, f.y}, {f.right(), f.bottom()}, {{0, Color::hex("#34373b")}, {0.5f, Color::hex("#222427")}, {1, Color::hex("#121315")}}));
	const float lw = std::max(1.0f, 0.75f * u);
	fill(card, {f.x, f.y, f.w, lw}, 0, Color{1, 1, 1, 0.26f});
	fill(card, {f.x, f.y, lw, f.h}, 0, Color{1, 1, 1, 0.16f});
	fill(card, {m.x - lw, m.bottom(), m.w + 2 * lw, lw}, 0, Color{1, 1, 1, 0.12f});
	fill(card, {m.right(), m.y - lw, lw, m.h + 2 * lw}, 0, Color{1, 1, 1, 0.08f});
	fill(card, {m.x - lw, m.y - lw, m.w + 2 * lw, lw}, 0, Color{0, 0, 0, 0.5f});
	fill(card, {m.x - lw, m.y - lw, lw, m.h + 2 * lw}, 0, Color{0, 0, 0, 0.4f});
	// The mat, shaded by the moulding along its top and left, and its bevelled window.
	vertical(card, m, 0, Color::hex("#f7f6f2"), Color::hex("#eeede8"));
	const float sh = std::min(m.h, 7 * u);
	fillRoundRect(card, {m.x, m.y, m.w, sh}, 0, Paint::linear({0, m.y}, {0, m.y + sh}, {{0, Color{0, 0, 0, 0.16f}}, {1, Color{0, 0, 0, 0}}}));
	fillRoundRect(card, {m.x, m.y, sh, m.h}, 0, Paint::linear({m.x, 0}, {m.x + sh, 0}, {{0, Color{0, 0, 0, 0.1f}}, {1, Color{0, 0, 0, 0}}}));
	const float b = std::max(1.0f, std::round(2 * u));
	fill(card, a.inset(-b), 0, Color::hex("#fffefb"));
	fill(card, {a.x - b, a.bottom(), a.w + 2 * b, b}, 0, Color{0, 0, 0, 0.07f});
	fill(card, {a.right(), a.y - b, b, a.h + 2 * b}, 0, Color{0, 0, 0, 0.05f});
	strokeRoundRect(card, a.inset(-b), 0, std::max(1.0f, 0.6f * u), Paint::solid(Color{0, 0, 0, 0.10f}));
}

void indexCard(Image &card, const Style &s, const LayerSet &set, float u)
{
	const Layout &L = set.layout;
	const Rect r{0, 0, static_cast<float>(card.width()), static_cast<float>(card.height())};
	// Graphite stock, a touch lighter at the head, with consistent hairlines.
	vertical(card, r, 0, shade(s.surfaceColor, 0.02f), shade(s.surfaceColor, -0.012f));
	fill(card, {0, 0, r.w, std::max(1.0f, u)}, 0, Color{1, 1, 1, 0.06f});
	for (const auto &p : L.panels)
		if (p.role == 9)
			fill(card, localRect(p.rect, L.card), 0, Color{1, 1, 1, 0.13f});
}

void columnCard(Image &card, const Style &s, const DisplayContent &c, const LayerSet &set, float u)
{
	const Layout &L = set.layout;
	const Rect r{0, 0, static_cast<float>(card.width()), static_cast<float>(card.height())};
	const Color field = s.artworkBackground ? withL(set.palette.deep, std::min(lchOf(set.palette.deep).L, 0.2f)) : s.surfaceColor;
	vertical(card, r, 0, shade(field, 0.02f), shade(field, -0.015f));
	if (L.panels.empty())
		return;
	const Rect col = localRect(L.panels[0].rect, L.card);
	if (s.layout == LayoutMode::Vertical || s.layout == LayoutMode::Square) {
		// A colour spine in the cover's muted accent; in Square the cover's light carries
		// on past it across the field.
		Oklch a = lchOf(set.palette.accent);
		const Color spine = lch(0.42f, std::min(a.C, 0.11f), a.h);
		vertical(card, col, 0, shade(spine, 0.03f), shade(spine, -0.04f));
		if (!L.feature.empty() && L.artVisible) {
			// The band: the cover's own light, blurred and held back so the cover leads,
			// settling into the field at its foot so the type sits on calm ground.
			const Rect band = localRect(L.feature, L.card);
			bleed(card, c, set.palette, band, 0.62f, 0.5f);
			fillRoundRect(card, band, 0, Paint::linear({band.x, 0}, {band.right(), 0}, {{0, Color{0, 0, 0, 0.16f}}, {0.5f, Color{0, 0, 0, 0.0f}}, {1, Color{0, 0, 0, 0.16f}}}));
			fillRoundRect(card, band, 0, Paint::linear({0, band.y}, {0, band.bottom()}, {{0.6f, field.withAlpha(0.0f)}, {1, field}}));
		}
		return;
	}
	if (L.artVisible) {
		// The cover's colour extends past it to fill the column, muted so the cover leads.
		bleed(card, c, set.palette, col, 0.7f, 0.62f);
		fillRoundRect(card, col, 0, Paint::linear({0, col.y}, {0, col.bottom()}, {{0, Color{0, 0, 0, 0.05f}}, {1, Color{0, 0, 0, 0.28f}}}));
	} else {
		fill(card, col, 0, shade(field, 0.05f));
	}
	(void)u;
}

void cassetteCard(Image &card, const Style &s, const LayerSet &set, float u)
{
	const Layout &L = set.layout;
	const Color plastic = s.surfaceColor.mix(set.palette.deep, 0.22f);
	const bool compact = s.layout == LayoutMode::CompactHorizontal;
	for (const auto &p : L.panels) {
		const Rect r = localRect(p.rect, L.card);
		if (p.role == 9) {
			fill(card, r, 0, Color::hex("#1d1b18").withAlpha(0.55f)); // the counter's printed rules
			continue;
		}
		if (p.role == 2) {
			// The J-card: printed stock tinted by the cover, with a colour spine.
			const Oklch d = lchOf(set.palette.dominant);
			const Color paper = lch(0.93f, std::min(0.035f, d.C * 0.4f), d.h);
			vertical(card, r, p.radius, shade(paper, 0.015f), shade(paper, -0.025f));
			fill(card, {r.x, r.y, std::max(3.0f, std::round(5 * u)), r.h}, 0, set.accent);
			continue;
		}
		// The shell, cast on whatever it overlaps.
		if (L.panels.size() > 1)
			dropShadow(card, r, p.radius, 6 * u, 2.5f * u, Color{0, 0, 0, 0.45f});
		vertical(card, r, p.radius, shade(plastic, 0.05f), shade(plastic, -0.025f));
		if (compact) {
			const float sr = std::max(1.5f, 2.0f * u), si = std::max(4.0f, 6.0f * u);
			for (const Vec2 &sc : {Vec2{r.x + si, r.y + si}, Vec2{r.right() - si, r.y + si}, Vec2{r.x + si, r.bottom() - si}, Vec2{r.right() - si, r.bottom() - si}})
				circle(card, sc.x, sc.y, sr, Paint::solid(Color::hex("#4a4b50")));
			continue;
		}
		// Bevel: a raised inner face with a lit top edge and a shaded lip.
		const float bv = std::round(4 * u);
		const Rect face = r.inset(bv);
		strokeRoundRect(card, r.inset(std::max(0.5f, 0.5f * u)), p.radius, std::max(1.0f, u), Paint::linear({0, r.y}, {0, r.bottom()},
			{{0, Color{1, 1, 1, 0.16f}}, {0.5f, Color{1, 1, 1, 0.03f}}, {1, Color{0, 0, 0, 0.3f}}}));
		strokeRoundRect(card, face, std::max(1.0f, p.radius - bv), std::max(1.0f, 0.75f * u), Paint::linear({0, face.y}, {0, face.bottom()},
			{{0, Color{0, 0, 0, 0.28f}}, {1, Color{1, 1, 1, 0.07f}}}));
		// The foot: the raised tape-guide zone with the head openings.
		const float tw = r.w * 0.58f, bw = r.w * 0.7f, th = r.h * 0.15f;
		const float cx = r.cx(), y1 = r.bottom() - std::max(1.0f, u), y0 = y1 - th;
		const std::vector<Vec2> bump{{cx - tw * 0.5f, y0}, {cx + tw * 0.5f, y0}, {cx + bw * 0.5f, y1}, {cx - bw * 0.5f, y1}};
		fillConvex(card, bump, Paint::linear({0, y0}, {0, y1}, {{0, shade(plastic, 0.035f)}, {1, shade(plastic, 0.0f)}}));
		strokeConvex(card, bump, std::max(1.0f, 0.75f * u), Paint::solid(Color{0, 0, 0, 0.3f}));
		const Color hole = Color{0, 0, 0, 0.62f};
		const float oh = th * 0.42f, oy = y1 - oh - th * 0.12f;
		fill(card, {std::round(cx - r.w * 0.045f), std::round(oy), std::round(r.w * 0.09f), std::round(oh)}, std::max(1.0f, u), hole); // head
		for (float k : {-1.0f, 1.0f}) {
			fill(card, {std::round(cx + k * r.w * 0.12f - oh * 0.5f), std::round(oy), std::round(oh), std::round(oh)}, std::max(1.0f, u), hole); // pinch roller
			circle(card, cx + k * r.w * 0.21f, oy + oh * 0.5f, oh * 0.32f, Paint::solid(hole)); // guide
		}
		// Five screws: four corners and one in the foot.
		const float sr = std::max(1.5f, 2.3f * u), si = std::max(6.0f, 9.0f * u);
		const Vec2 screws[5] = {{r.x + si, r.y + si}, {r.right() - si, r.y + si}, {r.x + si, r.bottom() - si}, {r.right() - si, r.bottom() - si},
			{cx, y0 - sr * 2.2f}};
		for (const Vec2 &sc : screws) {
			circle(card, sc.x, sc.y + 0.6f * u, sr * 1.15f, Paint::solid(Color{0, 0, 0, 0.35f}));
			circle(card, sc.x, sc.y, sr, Paint::radial({sc.x - sr * 0.3f, sc.y - sr * 0.3f}, sr * 1.4f, {{0, Color::hex("#9a9ba0")}, {1, Color::hex("#3a3b40")}}));
			fillRotatedRoundRect(card, {sc.x - sr * 0.75f, sc.y - 0.35f * u, sr * 1.5f, std::max(0.75f, 0.7f * u)}, 0, 0.5f, Paint::solid(Color{0, 0, 0, 0.55f}));
			fillRotatedRoundRect(card, {sc.x - sr * 0.75f, sc.y - 0.35f * u, sr * 1.5f, std::max(0.75f, 0.7f * u)}, 0, 0.5f + kPi * 0.5f, Paint::solid(Color{0, 0, 0, 0.55f}));
		}
	}
	// The label.
	if (!L.feature2.empty()) {
		const Rect lab = localRect(L.feature2, L.card);
		const Color paper = Color::hex("#efe8d8").mix(set.accent, 0.05f);
		dropShadow(card, lab, 3 * u, 1.5f * u, 0.5f * u, Color{0, 0, 0, 0.35f});
		vertical(card, lab, 3 * u, paper, shade(paper, -0.03f));
		const float stripe = std::round(lab.h * (compact ? 0.16f : 0.13f));
		Image band(card.width(), card.height());
		fill(band, {lab.x, lab.y, lab.w, stripe}, 0, set.accent);
		fill(band, {lab.x, lab.y + stripe, lab.w, std::max(1.0f, 0.75f * u)}, 0, shade(set.accent, -0.12f));
		Image clip(card.width(), card.height());
		fill(clip, lab, 3 * u, Color{1, 1, 1, 1});
		applyMask(band, clip, false);
		composite(card, band, 0, 0);
	}
	// The counter's printed rules go on the label (panels of role 9 come first in
	// paint order, so repaint them over it).
	for (const auto &p : L.panels)
		if (p.role == 9)
			fill(card, localRect(p.rect, L.card), 0, Color::hex("#1d1b18").withAlpha(0.55f));
	// The window: smoked glass over the reels (drawn beneath this surface), set into a
	// recessed frame.
	if (!L.feature.empty()) {
		const Rect w = localRect(L.feature, L.card);
		const float wr = std::min(w.h * 0.3f, 7 * u);
		const float fr = std::max(2.0f, 3 * u);
		fillRoundRect(card, w.inset(-fr), wr + fr, Paint::linear({0, w.y - fr}, {0, w.bottom() + fr}, {{0, shade(plastic, -0.07f)}, {1, shade(plastic, 0.03f)}}));
		punch(card, w, wr);
		fillRoundRect(card, w, wr, Paint::linear({w.x, w.y}, {w.x + w.w * 0.4f, w.bottom()},
			{{0, Color{1, 1, 1, 0.10f}}, {0.45f, Color{1, 1, 1, 0.02f}}, {1, Color{0, 0, 0, 0.14f}}}));
		strokeRoundRect(card, w, wr, std::max(1.0f, 0.75f * u), Paint::solid(Color{1, 1, 1, 0.12f}));
	}
}

void jewelCard(Image &card, const Style &s, const LayerSet &set, float u)
{
	const Layout &L = set.layout;
	const Rect r{0, 0, static_cast<float>(card.width()), static_cast<float>(card.height())};
	const Color base = s.artworkBackground ? s.surfaceColor.mix(set.palette.deep, 0.35f) : s.surfaceColor;
	vertical(card, r, 0, shade(base, 0.025f), shade(base, -0.012f));
	if (L.artVisible && !L.feature.empty()) {
		const Rect d = localRect(L.feature, L.card);
		// The disc's contact shadow on the card, and a little of its colour bounced back.
		circle(card, d.cx(), d.cy(), d.w * 0.72f, Paint::radial({d.cx(), d.cy()}, d.w * 0.72f, {{0, set.accent.withAlpha(0.08f)}, {1, set.accent.withAlpha(0)}}));
		Image sh(card.width(), card.height());
		circle(sh, d.cx() + 2 * u, d.cy() + 5 * u, d.w * 0.5f, Paint::solid(Color{0, 0, 0, 0.5f}));
		blur(sh, 6 * u);
		composite(card, sh, 0, 0);
	}
}

void radioCard(Image &card, const Style &s, const LayerSet &set, float u)
{
	const Layout &L = set.layout;
	const Rect r{0, 0, static_cast<float>(card.width()), static_cast<float>(card.height())};
	// Brushed aluminium: a light silver plate, horizontal grain, a lit top edge.
	vertical(card, r, 0, shade(s.surfaceColor, 0.035f), shade(s.surfaceColor, -0.05f));
	mottle(card, static_cast<uint32_t>(set.serial * 31u), 0.09f, 1.0f, true);
	fill(card, {0, 0, r.w, std::max(1.0f, u)}, 0, Color{1, 1, 1, 0.55f});
	fill(card, {0, r.h - std::max(1.0f, u), r.w, std::max(1.0f, u)}, 0, Color{0, 0, 0, 0.22f});
	const Color amber = set.accent;
	// A smoked-glass window set into the plate: a shaded bevel above, a lit lip below.
	auto glass = [&](const Rect &d, float glow) {
		const float dr = std::max(2.0f, 3 * u);
		const float bv = std::max(1.0f, 1.25f * u);
		fill(card, d.inset(-bv * 1.5f).translated(0, bv * 0.5f), dr + bv, Color{1, 1, 1, 0.45f});
		fill(card, d.inset(-bv * 1.5f).translated(0, -bv * 0.5f), dr + bv, Color{0, 0, 0, 0.42f});
		vertical(card, d, dr, Color::hex("#0c0d0f"), Color::hex("#17181b"));
		fillRoundRect(card, d, dr, Paint::radial({d.cx(), d.bottom() + d.h * 0.2f}, std::max(d.w, d.h) * 0.8f,
			{{0, amber.withAlpha(glow)}, {0.6f, amber.withAlpha(glow * 0.3f)}, {1, amber.withAlpha(0)}}));
		fillRoundRect(card, d, dr, Paint::linear({d.x, d.y}, {d.x + d.w * 0.35f, d.bottom()},
			{{0, Color{1, 1, 1, 0.07f}}, {0.4f, Color{1, 1, 1, 0.015f}}, {0.42f, Color{1, 1, 1, 0}}, {1, Color{1, 1, 1, 0}}}));
	};
	if (!L.feature.empty())
		glass(localRect(L.feature, L.card), 0.09f);
	// The scale window: backlit, calibrated every 1/40 with majors every 1/8.
	if (!L.feature2.empty()) {
		const Rect lane = localRect(L.feature2, L.card);
		glass(lane, 0.16f);
		if (L.progressVisible) {
			const Rect pr = localRect(L.progress, L.card);
			fill(card, pr, 0, amber.withAlpha(0.45f));
			const float tw = std::max(1.0f, 0.9f * u);
			for (int i = 0; i <= 40; ++i) {
				const bool major = i % 5 == 0;
				const float x = std::round(pr.x + pr.w * i / 40.0f - tw * 0.5f);
				const float th = (major ? 8.5f : 4.0f) * u;
				fill(card, {x, pr.y - th - 2 * u, tw, th}, 0, amber.withAlpha(major ? 0.85f : 0.45f));
			}
		}
	}
	// Faceplate screws at the corners.
	if (s.layout != LayoutMode::CompactHorizontal) {
		const float sr = std::max(1.5f, 2.1f * u), si = std::max(5.0f, 8.0f * u);
		for (const Vec2 &sc : {Vec2{si, si}, Vec2{r.w - si, si}, Vec2{si, r.h - si}, Vec2{r.w - si, r.h - si}}) {
			circle(card, sc.x, sc.y + 0.5f * u, sr * 1.1f, Paint::solid(Color{0, 0, 0, 0.25f}));
			circle(card, sc.x, sc.y, sr, Paint::radial({sc.x - sr * 0.3f, sc.y - sr * 0.3f}, sr * 1.5f, {{0, Color::hex("#f1f2f3")}, {1, Color::hex("#8d9094")}}));
			fill(card, {sc.x - sr * 0.7f, sc.y - 0.35f * u, sr * 1.4f, std::max(0.75f, 0.7f * u)}, 0, Color{0, 0, 0, 0.35f});
		}
	}
}

void terminalCard(Image &card, const Style &s, const LayerSet &set, float u)
{
	const Layout &L = set.layout;
	const Rect r{0, 0, static_cast<float>(card.width()), static_cast<float>(card.height())};
	fill(card, r, 0, s.surfaceColor);
	fillRoundRect(card, r, 0, Paint::radial({r.w * 0.3f, r.h * 0.25f}, std::max(r.w, r.h) * 0.9f, {{0, set.accent.withAlpha(0.045f)}, {1, set.accent.withAlpha(0)}}));
	// Faint scan lines.
	const int pitch = std::max(2, static_cast<int>(std::round(3 * u)));
	for (int y = 0; y < card.height(); y += pitch)
		fill(card, {0, static_cast<float>(y), r.w, 1}, 0, Color{1, 1, 1, 0.016f});
	// A thin status rule along the top edge, in the phosphor.
	fill(card, {0, 0, r.w, std::max(1.0f, u)}, 0, set.accent.withAlpha(0.28f));
	if (!L.feature2.empty()) {
		// Bordered viewport with corner brackets.
		const Rect v = localRect(L.feature2, L.card);
		const float lw = std::max(1.0f, u);
		fill(card, v, 0, Color{1, 1, 1, 0.02f});
		strokeRoundRect(card, v, 0, lw, Paint::solid(set.accent.withAlpha(0.22f)));
		const float b = std::round(10 * u);
		const Color bc = set.accent.withAlpha(0.9f);
		const Vec2 cs[4] = {{v.x, v.y}, {v.right(), v.y}, {v.x, v.bottom()}, {v.right(), v.bottom()}};
		for (int i = 0; i < 4; ++i) {
			const float sx = i % 2 ? -1.0f : 1.0f, sy = i / 2 ? -1.0f : 1.0f;
			const float x0 = sx > 0 ? cs[i].x : cs[i].x - b, y0 = sy > 0 ? cs[i].y : cs[i].y - lw * 2;
			fill(card, {x0, y0, b, lw * 2}, 0, bc);
			const float x1 = sx > 0 ? cs[i].x : cs[i].x - lw * 2, y1 = sy > 0 ? cs[i].y : cs[i].y - b;
			fill(card, {x1, y1, lw * 2, b}, 0, bc);
		}
	}
}

void broadcastCard(Image &card, const Style &s, const LayerSet &set, float u)
{
	const Layout &L = set.layout;
	const Color plate = s.surfaceColor.mix(set.palette.deep, 0.25f);
	for (const auto &p : L.panels) {
		const Rect r = localRect(p.rect, L.card);
		if (p.role == 2) {
			vertical(card, r, p.radius, set.tones[0], shade(set.tones[0], -0.025f));
		} else {
			vertical(card, r, p.radius, shade(plate, 0.035f), shade(plate, -0.01f));
			fillRoundRect(card, r, p.radius, Paint::linear({0, r.y}, {0, r.y + r.h * 0.5f}, {{0, Color{1, 1, 1, 0.05f}}, {1, Color{1, 1, 1, 0}}}));
		}
	}
	if (!L.feature.empty())
		fill(card, localRect(L.feature, L.card), 0, set.accent);
	(void)u;
}

void metroCard(Image &card, const Style &s, const LayerSet &set, float u)
{
	const Rect r{0, 0, static_cast<float>(card.width()), static_cast<float>(card.height())};
	vertical(card, r, 0, shade(s.surfaceColor, 0.01f), shade(s.surfaceColor, -0.015f));
	// A quiet map grid.
	const float pitch = std::round(12 * u), dot = std::max(1.0f, 1.1f * u);
	for (float y = pitch * 0.5f; y < r.h; y += pitch)
		for (float x = pitch * 0.5f; x < r.w; x += pitch)
			fill(card, {std::round(x), std::round(y), dot, dot}, dot * 0.5f, Color{0, 0, 0, 0.045f});
	(void)set;
}

void paperCard(Image &card, const Style &s, const LayerSet &set, float u)
{
	const Layout &L = set.layout;
	const Rect r{0, 0, static_cast<float>(card.width()), static_cast<float>(card.height())};
	// Warm newsprint with a barely-there grain; printed ink rules.
	vertical(card, r, 0, shade(s.surfaceColor, 0.01f), shade(s.surfaceColor, -0.02f));
	mottle(card, static_cast<uint32_t>(set.serial * 13u + 7u), 0.045f, 3.0f * u, false);
	const Color ink = s.titleColor;
	for (const auto &p : L.panels) {
		if (p.role == 8)
			fill(card, localRect(p.rect, L.card), 0, ink.withAlpha(0.9f));
		else if (p.role == 9)
			fill(card, localRect(p.rect, L.card), 0, ink.withAlpha(0.55f));
	}
	(void)u;
}

void kineticCard(Image &card, const Style &s, const LayerSet &set, float u)
{
	const Rect r{0, 0, static_cast<float>(card.width()), static_cast<float>(card.height())};
	vertical(card, r, 0, shade(s.surfaceColor, 0.015f), shade(s.surfaceColor, -0.01f));
	fillRoundRect(card, r, 0, Paint::radial({r.w, r.h}, std::max(r.w, r.h) * 0.8f, {{0, set.accent.withAlpha(0.08f)}, {1, set.accent.withAlpha(0)}}));
	(void)u;
}

void oscilloCard(Image &card, const Style &s, const LayerSet &set, float u)
{
	const Layout &L = set.layout;
	const Rect r{0, 0, static_cast<float>(card.width()), static_cast<float>(card.height())};
	vertical(card, r, 0, shade(s.surfaceColor, 0.02f), shade(s.surfaceColor, -0.01f));
	if (L.feature.empty())
		return;
	const Rect sc = localRect(L.feature, L.card);
	const float rr = std::max(2.0f, 4 * u);
	fill(card, sc, rr, Color::hex("#08090a"));
	fillRoundRect(card, sc, rr, Paint::linear({0, sc.y}, {0, sc.y + std::min(sc.h, 12 * u)}, {{0, Color{0, 0, 0, 0.5f}}, {1, Color{0, 0, 0, 0}}}));
	fillRoundRect(card, sc, rr, Paint::radial({sc.cx(), sc.cy()}, sc.w * 0.6f, {{0, set.accent.withAlpha(0.05f)}, {1, set.accent.withAlpha(0)}}));
	// Graticule: ten divisions across, four down, a brighter centre line with fine ticks.
	const float lw = std::max(1.0f, 0.75f * u);
	const Color g = Color{1, 1, 1, 0.05f};
	for (int i = 1; i < 10; ++i)
		fill(card, {std::round(sc.x + sc.w * i / 10.0f), sc.y + 2 * u, lw, sc.h - 4 * u}, 0, g);
	for (int i = 1; i < 4; ++i)
		fill(card, {sc.x + 2 * u, std::round(sc.y + sc.h * i / 4.0f), sc.w - 4 * u, lw}, 0, i == 2 ? Color{1, 1, 1, 0.09f} : g);
	for (int i = 1; i < 50; ++i)
		fill(card, {std::round(sc.x + sc.w * i / 50.0f), std::round(sc.cy() - 1.5f * u), lw, std::round(3 * u)}, 0, Color{1, 1, 1, 0.07f});
	strokeRoundRect(card, sc, rr, lw, Paint::linear({0, sc.y}, {0, sc.bottom()}, {{0, Color{0, 0, 0, 0.4f}}, {1, Color{1, 1, 1, 0.08f}}}));
}

void duotoneCard(Image &card, const Style &s, const LayerSet &set, float u)
{
	const Layout &L = set.layout;
	const Rect r{0, 0, static_cast<float>(card.width()), static_cast<float>(card.height())};
	const Color A = set.tones[0], B = set.tones[1];
	fill(card, r, 0, B);
	const Rect a = L.splitVertical ? Rect{0, 0, L.split - L.card.x, r.h} : Rect{0, 0, r.w, L.split - L.card.y};
	fill(card, a, 0, A);
	// The notch: a tab of field B biting into field A at the boundary.
	if (!L.feature.empty())
		fill(card, localRect(L.feature, L.card), std::max(1.0f, u), B);
	(void)s;
}

void parallaxCard(Image &card, const Style &s, const DisplayContent &c, const LayerSet &set, float u)
{
	// The back plate: the cover's own light, lifted so it never reads as a black slab.
	const Rect r{0, 0, static_cast<float>(card.width()), static_cast<float>(card.height())};
	const Oklch dk = lchOf(s.artworkBackground ? set.palette.deep : s.surfaceColor);
	const Color deep = lch(std::max(dk.L, 0.2f), std::min(dk.C, 0.06f), dk.h);
	vertical(card, r, 0, shade(deep, 0.03f), shade(deep, -0.03f));
	if (set.layout.artVisible)
		bleed(card, c, set.palette, r, 1.15f, 0.85f, 0.55f);
	fillRoundRect(card, r, 0, Paint::radial({r.w * 0.3f, r.h * 0.25f}, std::max(r.w, r.h) * 0.9f, {{0.4f, Color{0, 0, 0, 0}}, {1, Color{0, 0, 0, 0.22f}}}));
	(void)u;
}

void cinemaCard(Image &card, const Style &s, const DisplayContent &c, const LayerSet &set, float u)
{
	const Layout &L = set.layout;
	const Rect r{0, 0, static_cast<float>(card.width()), static_cast<float>(card.height())};
	vertical(card, r, 0, shade(s.surfaceColor, 0.012f), s.surfaceColor);
	if (!L.artVisible || L.feature.empty())
		return;
	const Rect f = localRect(L.feature, L.card), a = localRect(L.art, L.card);
	// Spill: the screen's light falls faintly on the dark around it.
	{
		const Oklch d = lchOf(set.palette.dominant);
		const Color spill = lch(std::clamp(d.L, 0.45f, 0.62f), std::min(d.C, 0.1f), d.h);
		const float rad = std::max(f.w, f.h) * 0.95f;
		fillRoundRect(card, r, 0, Paint::radial({f.cx(), f.cy()}, rad, {{0, spill.withAlpha(0.2f)}, {0.55f, spill.withAlpha(0.07f)}, {1, spill.withAlpha(0)}}));
	}
	// The held frame: the cover's own light behind it, a vignette and letterbox bars.
	Image frame(static_cast<int>(std::lround(f.w)), static_cast<int>(std::lround(f.h)));
	{
		Image b = coverBleed(c, set.palette, frame.width(), frame.height());
		adjustColor(b, 1.05f, 0.62f);
		composite(frame, b, 0, 0);
		const Rect fr{0, 0, f.w, f.h};
		fillRoundRect(frame, fr, 0, Paint::radial({f.w * 0.5f, f.h * 0.5f}, std::max(f.w, f.h) * 0.62f, {{0.35f, Color{0, 0, 0, 0}}, {1, Color{0, 0, 0, 0.55f}}}));
		const float bar = std::max(0.0f, std::floor((f.h - a.h) * 0.5f) - std::max(2.0f, std::round(4 * u)));
		if (bar > 0 && f.w > f.h) {
			fill(frame, {0, 0, f.w, bar}, 0, Color::hex("#040405"));
			fill(frame, {0, f.h - bar, f.w, bar}, 0, Color::hex("#040405"));
		}
		applyRoundedMask(frame, std::max(1.0f, 2 * u));
	}
	composite(card, frame, static_cast<int>(std::lround(f.x)), static_cast<int>(std::lround(f.y)));
}

// Ticket stock: warm card, faintly tinted by the cover; the stub is the same stock
// printed a shade deeper.
Color ticketStock(const Style &s, const Palette &p)
{
	const Oklch a = lchOf(p.accent), base = lchOf(s.surfaceColor);
	if (a.C < 0.04f)
		return s.surfaceColor;
	return lch(base.L, std::min(0.022f, 0.01f + a.C * 0.08f), a.h);
}

void ticketCard(Image &card, const Style &s, const LayerSet &set, float u)
{
	const Layout &L = set.layout;
	const Rect r{0, 0, static_cast<float>(card.width()), static_cast<float>(card.height())};
	const Color stock = ticketStock(s, set.palette);
	vertical(card, r, 0, shade(stock, 0.012f), shade(stock, -0.012f));
	mottle(card, static_cast<uint32_t>(set.serial * 5u + 3u), 0.03f, 3.0f * u, false);
	const Color ink = s.titleColor;
	const Color rule = set.accent;
	const bool compact = s.layout == LayoutMode::CompactHorizontal;
	const float bi = std::round((compact ? 5 : 7) * u);
	const float lw = std::max(1.0f, 1.25f * u), hair = std::max(0.75f, 0.6f * u);
	// A printed double border, kept clear of the notches.
	auto border = [&](const Rect &b) {
		const float rr = std::max(2.0f, L.cardRadius - bi);
		strokeRoundRect(card, b, rr, lw, Paint::solid(rule.withAlpha(0.62f)));
		const float g = std::round(3 * u);
		strokeRoundRect(card, b.inset(g), std::max(1.0f, rr - g), hair, Paint::solid(rule.withAlpha(0.32f)));
	};
	if (L.feature.empty()) {
		border(r.inset(bi));
		return;
	}
	const Rect stub = localRect(L.feature, L.card);
	const Oklch st = lchOf(stock);
	const Color stubC = lch(st.L - 0.045f, st.C + 0.012f, st.h);
	vertical(card, stub, 0, shade(stubC, 0.01f), shade(stubC, -0.012f));
	mottle(card, static_cast<uint32_t>(set.serial * 7u + 1u), 0.015f, 3.0f * u, false);
	const float n = L.notchRadius;
	// Perforation: a row of punched dots between the notches.
	const float dot = std::max(0.9f, 1.15f * u), pitch = std::round(5.5f * u);
	const Color hole = ink.withAlpha(0.34f);
	if (L.splitVertical) {
		const float x = L.split - L.card.x;
		border({bi, bi, x - n * 0.5f - bi * 2, r.h - bi * 2});
		border({x + n * 0.5f + bi, bi, r.w - x - n * 0.5f - bi * 2, r.h - bi * 2});
		for (float y = n + pitch; y <= r.h - n - pitch * 0.5f; y += pitch)
			circle(card, x, y, dot, Paint::solid(hole));
	} else {
		const float y = L.split - L.card.y;
		border({bi, bi, r.w - bi * 2, y - n * 0.5f - bi * 2});
		border({bi, y + n * 0.5f + bi, r.w - bi * 2, r.h - y - n * 0.5f - bi * 2});
		for (float x = n + pitch; x <= r.w - n - pitch * 0.5f; x += pitch)
			circle(card, x, y, dot, Paint::solid(hole));
	}
}

} // namespace

// ---------------------------------------------------------------------------

void tuneStudioAccent(const Style &s, LayerSet &set)
{
	// Preset tones that do not depend on the accent mode.
	switch (s.composition) {
	case Composition::Duotone:
		duotoneFields(set.palette, set.tones[0], set.tones[1]);
		break;
	case Composition::Broadcast: {
		// The band: a light card faintly tinted by the cover, never pure white.
		const Oklch a = lchOf(set.palette.accent);
		set.tones[0] = a.C > 0.04f ? lch(0.955f, std::min(a.C * 0.16f, 0.016f), a.h) : Color::hex("#f2f1ed");
		break;
	}
	default:
		break;
	}
	if (s.accentMode != AccentMode::FromArtwork)
		return;
	Oklch a = lchOf(set.accent);
	const bool colorful = a.C > 0.04f;
	switch (s.composition) {
	case Composition::Gallery:
	case Composition::Paper:
	case Composition::Ticket:
		// Ink on light stock.
		a = colorful ? Oklch{std::clamp(a.L, 0.46f, 0.56f), std::clamp(a.C, 0.08f, 0.15f), a.h} : Oklch{0.34f, 0.01f, 1.2f};
		break;
	case Composition::Metro:
		// A transit line: saturated, mid-dark, never pastel.
		a = colorful ? Oklch{std::clamp(a.L, 0.55f, 0.62f), std::clamp(a.C * 1.1f, 0.13f, 0.2f), a.h} : Oklch{0.58f, 0.19f, 0.5f};
		break;
	case Composition::Terminal:
		// Phosphor: the cover's hue when it has one, else classic green.
		a = colorful ? Oklch{0.86f, 0.13f, a.h} : Oklch{0.87f, 0.16f, 2.48f};
		break;
	case Composition::Duotone:
		a = lchOf(set.tones[0]);
		break;
	case Composition::Kinetic:
		a = colorful ? Oklch{std::clamp(a.L, 0.74f, 0.84f), std::clamp(a.C * 1.2f, 0.12f, 0.2f), a.h} : Oklch{0.9f, 0.01f, 1.2f};
		break;
	case Composition::Cassette:
		a = colorful ? Oklch{std::clamp(a.L, 0.66f, 0.76f), std::clamp(a.C, 0.1f, 0.17f), a.h} : Oklch{0.68f, 0.14f, 0.55f};
		break;
	default:
		a = colorful ? Oklch{std::clamp(a.L, 0.72f, 0.84f), std::min(0.18f, a.C * 1.1f + 0.01f), a.h} : Oklch{0.9f, 0.012f, 1.4f};
		break;
	}
	set.accent = lch(a.L, a.C, a.h);
}

void paintStudioBackdrop(Image &surface, const Style &s, const LayerSet &set, float u)
{
	const Layout &L = set.layout;
	const float k = s.shadowStrength;
	if (s.composition == Composition::Aura && L.artVisible) {
		// The panel's light spills softly past it.
		const float g = std::clamp(s.glowStrength, 0.0f, 1.0f);
		const Rect &c = L.card;
		const float r = std::max(c.w, c.h) * 0.62f;
		fillRoundRect(surface, {c.cx() - r, c.cy() - r * 0.7f, r * 2, r * 1.4f}, r * 0.7f,
			      Paint::radial({c.cx(), c.cy()}, r, {{0, set.palette.accent.withAlpha(0.14f * g)}, {0.6f, set.palette.accent.withAlpha(0.04f * g)}, {1, set.palette.accent.withAlpha(0)}}));
	}
	if (k <= 0 || !s.showSurface)
		return;
	// Shadows that follow the true silhouette: tiles, notches and all.
	const float blurR = 20.0f * u;
	const int pad = static_cast<int>(std::ceil(blurR * 1.6f)) + 2;
	const Rect &c = L.card;
	const int w = static_cast<int>(std::ceil(c.w)) + pad * 2, h = static_cast<int>(std::ceil(c.h)) + pad * 2;
	Image sil = silhouette(L, w, h, static_cast<float>(pad), static_cast<float>(pad));
	auto tinted = [&](float alpha, float radius) {
		Image img = sil;
		for (int y = 0; y < img.height(); ++y) {
			uint8_t *p = img.row(y);
			for (int x = 0; x < img.width(); ++x, p += 4) {
				p[0] = p[1] = p[2] = 0;
				p[3] = static_cast<uint8_t>(p[3] * alpha + 0.5f);
			}
		}
		blur(img, radius);
		return img;
	};
	const Image broad = tinted(0.42f * k, blurR);
	composite(surface, broad, static_cast<int>(std::lround(c.x)) - pad, static_cast<int>(std::lround(c.y + 9 * u)) - pad);
	const Image contact = tinted(0.28f * k, 3.0f * u);
	composite(surface, contact, static_cast<int>(std::lround(c.x)) - pad, static_cast<int>(std::lround(c.y + 1 * u)) - pad);
}

void paintStudioCard(Image &card, const Style &s, const DisplayContent &c, const LayerSet &set, float u)
{
	switch (s.composition) {
	case Composition::Mosaic: mosaicCard(card, s, set, u); break;
	case Composition::Aura: auraCard(card, s, c, set, u); break;
	case Composition::Gallery: galleryCard(card, s, set, u); break;
	case Composition::Index: indexCard(card, s, set, u); break;
	case Composition::Column: columnCard(card, s, c, set, u); break;
	case Composition::Cassette: cassetteCard(card, s, set, u); break;
	case Composition::Jewel: jewelCard(card, s, set, u); break;
	case Composition::Radio: radioCard(card, s, set, u); break;
	case Composition::Terminal: terminalCard(card, s, set, u); break;
	case Composition::Broadcast: broadcastCard(card, s, set, u); break;
	case Composition::Metro: metroCard(card, s, set, u); break;
	case Composition::Paper: paperCard(card, s, set, u); break;
	case Composition::Kinetic: kineticCard(card, s, set, u); break;
	case Composition::Oscillo: oscilloCard(card, s, set, u); break;
	case Composition::Duotone: duotoneCard(card, s, set, u); break;
	case Composition::Parallax: parallaxCard(card, s, c, set, u); break;
	case Composition::Cinema: cinemaCard(card, s, c, set, u); break;
	case Composition::Ticket: ticketCard(card, s, set, u); break;
	default: {
		const Rect r{0, 0, static_cast<float>(card.width()), static_cast<float>(card.height())};
		fill(card, r, 0, s.surfaceColor);
		break;
	}
	}
}

void maskStudioCard(Image &card, const Layout &L)
{
	if (!L.panelSilhouette && L.notches.empty()) {
		applyRoundedMask(card, L.cardRadius);
		return;
	}
	applyMask(card, silhouette(L, card.width(), card.height()), false);
}

void strokeStudioCard(Image &card, const Style &s, const LayerSet &set, float u)
{
	const Layout &L = set.layout;
	if (s.borderOpacity <= 0)
		return;
	const float lw = std::max(1.0f, u);
	auto edge = [&](const Rect &r) {
		return Paint::linear({0, r.y}, {0, r.bottom()}, {{0, Color{1, 1, 1, s.borderOpacity}}, {1, Color{1, 1, 1, s.borderOpacity * 0.3f}}});
	};
	if (L.panelSilhouette) {
		for (const auto &p : L.panels) {
			if (p.role == 9)
				continue;
			const Rect r = localRect(p.rect, L.card);
			strokeRoundRect(card, r, p.radius, lw, edge(r));
		}
		return;
	}
	const Rect r{0, 0, static_cast<float>(card.width()), static_cast<float>(card.height())};
	if (s.composition == Composition::Radio) {
		// The silver chassis: a dark outer chamfer so it keeps its edge on a white scene,
		// and the lit edge just inside it.
		strokeRoundRect(card, r, L.cardRadius, lw, Paint::solid(Color{0.05f, 0.05f, 0.06f, 0.5f}));
		strokeRoundRect(card, r.inset(lw), std::max(0.0f, L.cardRadius - lw), lw, edge(r));
		return;
	}
	strokeRoundRect(card, r, L.cardRadius, lw, edge(r));
	if (!L.notches.empty()) {
		// The notches would otherwise cut the hairline into stubs; trim it with them.
		Image holes(card.width(), card.height());
		for (const Vec2 &n : L.notches)
			circle(holes, n.x - L.card.x, n.y - L.card.y, L.notchRadius, Paint::solid(Color{1, 1, 1, 1}));
		applyMask(card, holes, true);
	}
}

// Mean relative luminance of a cover's outer two-pixel ring (once per track, not per frame).
float edgeLuminance(const Image &art)
{
	const int W = art.width(), H = art.height();
	if (W < 6 || H < 6)
		return 1.0f;
	double sum = 0;
	int n = 0;
	auto add = [&](int x, int y) {
		const uint8_t *p = art.row(y) + x * 4;
		if (p[3] < 8)
			return;
		const float a = p[3] / 255.0f;
		sum += relativeLuminance(Color{p[2] / 255.0f / a, p[1] / 255.0f / a, p[0] / 255.0f / a, 1});
		++n;
	};
	for (int x = 0; x < W; x += 2)
		for (int k = 0; k < 2; ++k) {
			add(x, k);
			add(x, H - 1 - k);
		}
	for (int y = 2; y < H - 2; y += 2)
		for (int k = 0; k < 2; ++k) {
			add(k, y);
			add(W - 1 - k, y);
		}
	return n ? static_cast<float>(sum / n) : 1.0f;
}

// A near-black cover on a dark ground loses its silhouette: a faint light rim, only then.
void darkCoverRim(Image &art, float r, float u, float alpha)
{
	const float w = static_cast<float>(art.width()), h = static_cast<float>(art.height());
	if (edgeLuminance(art) < 0.03f)
		strokeRoundRect(art, {0, 0, w, h}, r, std::max(1.0f, u), Paint::solid(Color{1, 1, 1, alpha}));
}

void finishStudioArt(Image &art, const Style &s, const LayerSet &set, float u)
{
	const float w = static_cast<float>(art.width()), h = static_cast<float>(art.height());
	const float r = set.layout.artRadius;
	switch (s.composition) {
	case Composition::Jewel:
		// The case's clear front: a diagonal sheen and a lit top edge.
		fillRoundRect(art, {0, 0, w, h}, r, Paint::linear({0, 0}, {w * 0.75f, h * 0.75f},
			{{0, Color{1, 1, 1, 0.16f}}, {0.38f, Color{1, 1, 1, 0.04f}}, {0.4f, Color{1, 1, 1, 0.0f}}, {1, Color{1, 1, 1, 0.03f}}}));
		strokeRoundRect(art, {0, 0, w, h}, r, std::max(1.0f, 0.75f * u), Paint::linear({0, 0}, {0, h}, {{0, Color{1, 1, 1, 0.3f}}, {1, Color{1, 1, 1, 0.08f}}}));
		darkCoverRim(art, r, u, 0.16f);
		break;
	case Composition::Duotone:
		darkCoverRim(art, r, u, 0.2f);
		break;
	case Composition::Gallery:
	case Composition::Paper:
	case Composition::Cinema:
		break;
	case Composition::Metro:
		strokeRoundRect(art, {0, 0, w, h}, r, std::max(1.0f, 0.75f * u), Paint::solid(Color{0, 0, 0, 0.10f}));
		break;
	case Composition::Terminal:
		strokeRoundRect(art, {0, 0, w, h}, r, std::max(1.0f, 0.75f * u), Paint::solid(set.accent.withAlpha(0.25f)));
		break;
	default:
		strokeRoundRect(art, {0, 0, w, h}, r, std::max(1.0f, 0.75f * u),
				Paint::linear({0, 0}, {0, h}, {{0, Color{1, 1, 1, 0.16f}}, {1, Color{1, 1, 1, 0.05f}}}));
		if (s.composition == Composition::Parallax)
			darkCoverRim(art, r, u, 0.16f);
		break;
	}
}

void studioLayers(const Style &s, const DisplayContent &c, LayerSet &set, float u)
{
	const Layout &L = set.layout;
	switch (s.composition) {
	case Composition::Capsule:
		set.tones[0] = s.surfaceColor;
		break;
	case Composition::Cassette: {
		set.tones[0] = Color::hex("#5e412c");
		set.tones[1] = Color::hex("#1b1b1f");
		set.tones[2] = Color{0, 0, 0, 0.35f};
		if (L.hubRadius <= 0)
			break;
		// One reel hub sprocket, rotated per reel on the GPU.
		const float R = L.hubRadius;
		const int side = static_cast<int>(std::ceil(R * 2)) + 4;
		Image hub(side, side);
		const float cx = side * 0.5f, cy = side * 0.5f;
		const Color white = Color::hex("#ece8df");
		circle(hub, cx, cy, R, Paint::radial({cx - R * 0.3f, cy - R * 0.3f}, R * 1.5f, {{0, white}, {1, Color::hex("#bdb7ab")}}));
		circle(hub, cx, cy, R * 0.6f, Paint::solid(Color::hex("#1b1b1e")));
		for (int i = 0; i < 6; ++i) {
			const float a = i * kPi / 3.0f;
			const float tr = R * 0.47f;
			fillRotatedRoundRect(hub, {cx + std::sin(a) * tr - R * 0.09f, cy - std::cos(a) * tr - R * 0.16f, R * 0.18f, R * 0.32f}, R * 0.04f, a, Paint::solid(white));
		}
		circle(hub, cx, cy, std::max(1.0f, R * 0.14f), Paint::solid(Color::hex("#6b6860")));
		set.parts[0].image = share(std::move(hub));
		set.parts[0].id = nextImageId();
		set.parts[0].dst = {L.hubs[0].x - side * 0.5f, L.hubs[0].y - side * 0.5f, static_cast<float>(side), static_cast<float>(side)};
		set.parts[0].box = set.parts[0].dst;
		break;
	}
	case Composition::Jewel: {
		if (!L.artVisible || L.feature.empty() || set.placeholder)
			break;
		// The disc (rotates): silver data side, mirror band, clear clamping ring with its
		// stacking ring, and printed matrix marks so the turn reads. Its light (fixed): a
		// conic iridescence rasterized once per track.
		const int D = std::max(8, static_cast<int>(std::lround(L.feature.w)));
		const float R = D * 0.5f;
		Image disc(D, D);
		circle(disc, R, R, R, Paint::radial({R * 0.78f, R * 0.72f}, R * 1.35f, {{0, Color::hex("#f3f4f6")}, {0.55f, Color::hex("#c9cdd3")}, {1, Color::hex("#a2a8b1")}}));
		strokeRoundRect(disc, {0.5f, 0.5f, D - 1.0f, D - 1.0f}, R - 0.5f, std::max(1.0f, 0.9f * u), Paint::solid(Color{1, 1, 1, 0.55f}));
		for (float rr = R * 0.4f; rr < R - 2 * u; rr += std::max(1.5f, 2.4f * u))
			strokeRoundRect(disc, {R - rr, R - rr, rr * 2, rr * 2}, rr, std::max(0.5f, 0.45f * u), Paint::solid(Color{0, 0, 0, 0.03f}));
		circle(disc, R, R, R * 0.36f, Paint::solid(Color::hex("#b9bec6"))); // mirror band
		circle(disc, R, R, R * 0.3f, Paint::radial({R * 0.9f, R * 0.85f}, R * 0.4f, {{0, Color{0.95f, 0.96f, 0.98f, 0.9f}}, {1, Color{0.82f, 0.85f, 0.9f, 0.75f}}})); // clamping area
		strokeRoundRect(disc, {R - R * 0.22f, R - R * 0.22f, R * 0.44f, R * 0.44f}, R * 0.22f, std::max(0.75f, 0.9f * u), Paint::solid(Color{0, 0, 0, 0.16f})); // stacking ring
		// Matrix marks and one printed accent arc: the cues that make rotation visible.
		fillArc(disc, R, R, R * 0.33f, std::max(0.75f, R * 0.012f), 0.4f, 1.1f, Color{0, 0, 0, 0.3f}, 0);
		fillArc(disc, R, R, R * 0.33f, std::max(0.75f, R * 0.012f), 2.2f, 0.45f, Color{0, 0, 0, 0.3f}, 0);
		fillArc(disc, R, R, R * 0.9f, std::max(1.0f, R * 0.03f), 3.6f, 1.25f, set.accent.withAlpha(0.75f), 0);
		fillArc(disc, R, R, R * 0.84f, std::max(0.75f, R * 0.01f), 3.6f, 0.7f, Color{0, 0, 0, 0.22f}, 0);
		Image hole(D, D);
		circle(hole, R, R, R * 0.075f, Paint::solid(Color{1, 1, 1, 1}));
		applyMask(disc, hole, true);
		set.parts[0].image = share(std::move(disc));
		set.parts[0].id = nextImageId();
		set.parts[0].dst = L.feature;
		set.parts[0].box = L.feature;

		Image sheen(D, D);
		for (int y = 0; y < D; ++y) {
			uint8_t *px = sheen.row(y);
			for (int x = 0; x < D; ++x, px += 4) {
				const float dx = x + 0.5f - R, dy = y + 0.5f - R;
				const float rad = std::sqrt(dx * dx + dy * dy) / R;
				if (rad > 0.985f || rad < 0.37f)
					continue;
				const float th = std::atan2(dy, dx);
				// Two light lobes (a lamp above-left) and a hue that cycles twice around.
				const float lobe = std::pow(0.5f + 0.5f * std::cos(2.0f * (th + 2.3f)), 3.0f);
				const float edge = std::clamp((0.985f - rad) / 0.04f, 0.0f, 1.0f) * std::clamp((rad - 0.37f) / 0.05f, 0.0f, 1.0f);
				const float aIr = (0.05f + 0.3f * lobe) * edge;
				const Color c = lch(0.82f, 0.11f, 2.0f * th + rad * 2.4f);
				px[0] = static_cast<uint8_t>(std::lround(c.b * aIr * 255.0f));
				px[1] = static_cast<uint8_t>(std::lround(c.g * aIr * 255.0f));
				px[2] = static_cast<uint8_t>(std::lround(c.r * aIr * 255.0f));
				px[3] = static_cast<uint8_t>(std::lround(aIr * 255.0f));
			}
		}
		set.parts[1].image = share(std::move(sheen));
		set.parts[1].id = nextImageId();
		set.parts[1].dst = L.feature;
		set.parts[1].box = L.feature;

		const Rect cs = L.feature2;
		const int cw = static_cast<int>(std::lround(cs.w)), chh = static_cast<int>(std::lround(cs.h));
		const int pad = static_cast<int>(std::ceil(10 * u));
		Image frame(cw + pad * 2, chh + pad * 2);
		const Rect cr{(float)pad, (float)pad, (float)cw, (float)chh};
		dropShadow(frame, cr, 1.5f * u, 8 * u, 3 * u, Color{0, 0, 0, 0.45f});
		// Thickness: the case's back edge shows past its front, down and to the right.
		const float tk = std::max(1.5f, 2.5f * u);
		strokeRoundRect(frame, cr.translated(tk, tk), 1.5f * u, std::max(1.0f, 0.75f * u), Paint::solid(Color{1, 1, 1, 0.12f}));
		fill(frame, {cr.right(), cr.y + tk, tk, cr.h}, 0, Color{1, 1, 1, 0.07f});
		fill(frame, {cr.x + tk, cr.bottom(), cr.w, tk}, 0, Color{1, 1, 1, 0.05f});
		const Rect hinge{cr.x, cr.y, L.art.x - cs.x, cr.h};
		fillRoundRect(frame, hinge, 0, Paint::linear({hinge.x, 0}, {hinge.right(), 0}, {{0, Color::hex("#2f3238e6")}, {1, Color::hex("#1a1c20e6")}}));
		for (float x = hinge.x + 2 * u; x < hinge.right() - u; x += std::max(2.0f, 2.5f * u))
			fill(frame, {std::round(x), hinge.y + 2 * u, std::max(0.75f, 0.6f * u), hinge.h - 4 * u}, 0, Color{1, 1, 1, 0.08f});
		strokeRoundRect(frame, cr, 1.5f * u, std::max(1.0f, u), Paint::linear({0, cr.y}, {0, cr.bottom()}, {{0, Color{1, 1, 1, 0.34f}}, {1, Color{1, 1, 1, 0.1f}}}));
		set.parts[2].image = share(std::move(frame));
		set.parts[2].id = nextImageId();
		set.parts[2].dst = {cs.x - pad, cs.y - pad, (float)(cw + pad * 2), (float)(chh + pad * 2)};
		set.parts[2].box = cs;
		break;
	}
	case Composition::Radio:
		set.tones[0] = set.accent.mix(Color{1, 0.97f, 0.9f, 1}, 0.55f); // a bright, warm needle
		break;
	case Composition::Terminal:
		set.tones[0] = set.accent;
		break;
	case Composition::Metro:
		set.tones[0] = set.accent;
		set.tones[1] = Color{0.1f, 0.1f, 0.11f, 0.16f};
		set.tones[2] = Color::hex("#fbfaf7");
		break;
	case Composition::Kinetic:
		set.tones[0] = set.accent;
		break;
	case Composition::Oscillo:
		set.tones[0] = set.accent;
		break;
	case Composition::Cutout:
		set.tones[0] = Color{0, 0, 0, 0.5f};
		break;
	case Composition::Parallax: {
		// The cover's cast shadow and the text plane: separate planes the scene moves apart.
		if (L.artVisible) {
			const Rect f = L.art;
			const float pad = std::ceil(34 * u);
			Image sh(static_cast<int>(std::ceil(f.w + pad * 2)), static_cast<int>(std::ceil(f.h + pad * 2)));
			const Rect lr{pad, pad, f.w, f.h};
			dropShadow(sh, lr.translated(4 * u, 0), L.artRadius, 18 * u, 12 * u, Color{0, 0, 0, 0.62f});
			dropShadow(sh, lr, L.artRadius, 4 * u, 3 * u, Color{0, 0, 0, 0.35f});
			set.parts[0].image = share(std::move(sh));
			set.parts[0].id = nextImageId();
			set.parts[0].dst = {f.x - pad, f.y - pad, f.w + pad * 2, f.h + pad * 2};
			set.parts[0].box = f;
		}
		if (!L.feature2.empty()) {
			const float pad = std::ceil(20 * u);
			const Rect f = L.feature2;
			Image plane(static_cast<int>(std::ceil(f.w + pad * 2)), static_cast<int>(std::ceil(f.h + pad * 2)));
			const Rect lr{pad, pad, f.w, f.h};
			const float rr = std::min(std::max(8 * u, L.cardRadius - 4 * u), f.h * 0.5f);
			dropShadow(plane, lr, rr, 14 * u, 7 * u, Color{0, 0, 0, 0.34f});
			const Oklch d = lchOf(set.palette.deep);
			const Color top = lch(std::clamp(d.L + 0.05f, 0.18f, 0.27f), std::min(d.C, 0.05f), d.h, 0.9f);
			const Color bot = lch(std::clamp(d.L - 0.02f, 0.12f, 0.2f), std::min(d.C, 0.04f), d.h, 0.92f);
			fillRoundRect(plane, lr, rr, Paint::linear({0, lr.y}, {0, lr.bottom()}, {{0, top}, {1, bot}}));
			strokeRoundRect(plane, lr, rr, std::max(1.0f, 0.75f * u), Paint::linear({0, lr.y}, {0, lr.bottom()}, {{0, Color{1, 1, 1, 0.2f}}, {1, Color{1, 1, 1, 0.04f}}}));
			set.parts[1].image = share(std::move(plane));
			set.parts[1].id = nextImageId();
			set.parts[1].dst = {f.x - pad, f.y - pad, f.w + pad * 2, f.h + pad * 2};
			set.parts[1].box = f;
		}
		break;
	}
	default:
		break;
	}
	(void)c;
}

std::string studioLabelText(const Style &s, Layout::Field f)
{
	const bool lower = s.composition == Composition::Terminal;
	switch (f) {
	case Layout::Field::Artist: return lower ? "artist" : "Artist";
	case Layout::Field::Album: return lower ? "album" : "Album";
	case Layout::Field::Elapsed: return lower ? "elapsed" : "Elapsed";
	case Layout::Field::Remaining: return lower ? "remaining" : "Remaining";
	case Layout::Field::Title: return lower ? "title" : "Title";
	}
	return {};
}

Color studioLabelColor(const Style &s, const LayerSet &set)
{
	if (s.composition == Composition::Terminal)
		return set.accent.withAlpha(0.64f);
	// Index: a quiet neutral; Square/Vertical labels are a step brighter (6:1 on the graphite)
	// so the small caps hold at 720p.
	if (s.layout == LayoutMode::Square || s.layout == LayoutMode::Vertical)
		return ensureContrast(Color::hex("#a9aba6"), s.surfaceColor, 6.0f);
	return ensureContrast(Color::hex("#8e908c"), s.surfaceColor, 4.6f);
}

void studioColors(const Style &s, LayerSet &set, Color &title, Color &artist, Color &album)
{
	switch (s.composition) {
	case Composition::Duotone: {
		const Color A = set.tones[0], B = set.tones[1];
		title = A;
		artist = A.withAlpha(0.86f);
		album = A.withAlpha(0.66f);
		// The progress sits in field B: ink fill on an opaque mid-tone track. The track is
		// at least 3:1 against the paper and the fill at least 3:1 against the track.
		Color track = ensureContrast(B.mix(A, 0.5f), B, 3.2f);
		if (contrastRatio(A, track) < 3.0f)
			track = B.mix(A, 0.42f);
		set.trackColor = track;
		set.timeColor = A.withAlpha(0.8f);
		set.accent = A;
		break;
	}
	case Composition::Kinetic: {
		const Color block = set.tones[0];
		artist = contrastRatio(Color::hex("#111112"), block) >= contrastRatio(Color{1, 1, 1, 1}, block) ? Color::hex("#111112") : Color{1, 1, 1, 1};
		break;
	}
	case Composition::Broadcast: {
		const Color band = set.tones[0];
		artist = ensureContrast(Color::hex("#141518"), band, 7.0f);
		album = ensureContrast(Color::hex("#141518b0"), band, 4.5f);
		set.timeColor = ensureContrast(Color::hex("#141518c0"), band, 4.5f);
		// The tab and the lower-third rule both run on the plate.
		set.trackColor = Color{1, 1, 1, 0.16f};
		set.accent = ensureContrast(set.accent, set.surfaceTone, 3.2f);
		break;
	}
	case Composition::Cassette:
		// The timeline runs on the dark shell, under the window; the times are printed on
		// the label.
		set.trackColor = Color{1, 1, 1, 0.14f};
		break;
	case Composition::Radio:
		artist = set.accent.withAlpha(0.92f);
		set.timeColor = set.accent.withAlpha(0.78f);
		break;
	case Composition::Terminal:
		artist = set.accent.withAlpha(0.9f);
		set.timeColor = set.accent.withAlpha(0.72f);
		set.trackColor = set.accent.withAlpha(0.14f);
		break;
	case Composition::Metro:
		set.tones[0] = set.accent;
		break;
	case Composition::Cutout:
		set.trackColor = Color{1, 1, 1, 0.3f};
		set.timeColor = Color{1, 1, 1, 0.86f};
		break;
	default:
		break;
	}
}

} // namespace tonearm
