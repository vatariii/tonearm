// SPDX-License-Identifier: GPL-2.0-or-later
#include "raster_collection.hpp"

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

void apexCard(Image &card, const Style &s, const LayerSet &set, float u)
{
	const Layout &L = set.layout;
	const float w = static_cast<float>(card.width()), h = static_cast<float>(card.height());
	const Color base = s.surfaceColor.mix(set.palette.deep, 0.16f);
	const bool art = L.artVisible;
	const Vec2 sa = localPt(L.seamA, L.card), sb = localPt(L.seamB, L.card);
	const float from = art ? std::max(sa.x, sb.x) : 0.0f;
	fillRoundRect(card, {0, 0, w, h}, 0,
		      Paint::linear({from, 0}, {w, h * 0.3f}, oklabStops(base.mix(Color{1, 1, 1, 1}, 0.045f), base.mix(Color{0, 0, 0, 1}, 0.22f), 5)));
	if (art) {
		const bool horizontal = s.layout == LayoutMode::CompactHorizontal || s.layout == LayoutMode::ExpandedHorizontal;
		if (horizontal) {
			// One faint band parallel to the seam gives the blade some depth.
			const float off = h * 0.10f, bw = h * 0.22f;
			const std::vector<Vec2> band{{sa.x + off, h}, {sb.x + off, 0}, {sb.x + off + bw, 0}, {sa.x + off + bw, h}};
			fillConvex(card, band, Paint::linear({sa.x + off, 0}, {sa.x + off + bw, 0}, {{0, Color{1, 1, 1, 0.035f}}, {1, Color{1, 1, 1, 0}}}));
		} else {
			const float off = w * 0.04f, bw = w * 0.10f;
			const std::vector<Vec2> band{{0, sa.y + off}, {w, sb.y + off}, {w, sb.y + off + bw}, {0, sa.y + off + bw}};
			fillConvex(card, band, Paint::linear({0, sa.y + off}, {0, sa.y + off + bw}, {{0, Color{1, 1, 1, 0.03f}}, {1, Color{1, 1, 1, 0}}}));
		}
	}
	// A low accent light from the far corner, very restrained.
	fillRoundRect(card, {0, 0, w, h}, 0,
		      Paint::radial({w, h}, std::max(w, h) * 0.7f, {{0, set.accent.withAlpha(0.07f)}, {1, set.accent.withAlpha(0.0f)}}));
	(void)u;
}

void haloCard(Image &card, const Style &s, const LayerSet &set, float u)
{
	const Layout &L = set.layout;
	const float w = static_cast<float>(card.width()), h = static_cast<float>(card.height());
	const Vec2 c = localPt(L.ringCenter, L.card);
	const bool frameless = s.variant == 1;
	const Color base = s.surfaceColor.mix(set.palette.deep, 0.42f);
	if (frameless) {
		// Study B: no panel, only a soft shade under the text for legibility.
		const Rect tc = localRect(L.textColumn, L.card);
		fillRoundRect(card, {0, 0, w, h}, 0,
			      Paint::radial({tc.x + tc.w * 0.35f, h * 0.5f}, std::max(tc.w * 0.75f, h), {{0, base.withAlpha(0.72f)}, {1, base.withAlpha(0.0f)}}));
	} else {
		const bool horizontal = s.layout == LayoutMode::CompactHorizontal || s.layout == LayoutMode::ExpandedHorizontal;
		if (horizontal)
			fillRoundRect(card, {0, 0, w, h}, 0,
				      Paint::linear({c.x, 0}, {w, 0}, oklabStops(base.mix(set.accent, 0.07f), base.mix(Color{0, 0, 0, 1}, 0.18f), 5)));
		else
			fillRoundRect(card, {0, 0, w, h}, 0,
				      Paint::linear({0, c.y}, {0, h}, oklabStops(base.mix(set.accent, 0.06f), base.mix(Color{0, 0, 0, 1}, 0.2f), 5)));
		// Top light, as on a polished stone.
		fillRoundRect(card, {0, 0, w, h * 0.5f}, 0,
			      Paint::linear({0, 0}, {0, h * 0.5f}, {{0, Color{1, 1, 1, 0.045f}}, {1, Color{1, 1, 1, 0}}}));
	}
	if (L.artVisible) {
		const float r = L.ringRadius > 0 ? L.ringRadius : L.art.w * 0.5f;
		const float g = std::clamp(s.glowStrength, 0.0f, 1.0f);
		fillRoundRect(card, {0, 0, w, h}, 0,
			      Paint::radial(c, r * 2.1f, {{0, set.accent.withAlpha(0.26f * g)}, {0.45f, set.accent.withAlpha(0.10f * g)}, {1, set.accent.withAlpha(0)}}));
	}
	(void)u;
}

void frequencyCard(Image &card, const Style &s, const LayerSet &set, float u)
{
	const Layout &L = set.layout;
	const float w = static_cast<float>(card.width()), h = static_cast<float>(card.height());
	const Color base = s.surfaceColor.mix(set.accent, 0.025f);
	fillRoundRect(card, {0, 0, w, h}, 0,
		      Paint::linear({0, 0}, {w * 0.2f, h}, {{0, base.mix(Color{1, 1, 1, 1}, 0.035f)}, {1, base.mix(Color{0, 0, 0, 1}, 0.16f)}}));
	if (!L.meterVisible)
		return;
	const Rect m = localRect(L.meter, L.card);
	if (L.meterPad > 0) {
		// The meter sits in a shallow well: darker floor, shade under the top lip and a
		// hairline of light along the bottom edge.
		const float r = std::min(std::round(7 * u), m.h * 0.2f);
		fillRoundRect(card, m, r, Paint::solid(Color{0, 0, 0, 0.42f}));
		fillRoundRect(card, m, r,
			      Paint::linear({0, m.y}, {0, m.y + 8 * u}, {{0, Color{0, 0, 0, 0.38f}}, {1, Color{0, 0, 0, 0}}}));
		strokeRoundRect(card, m, r, std::max(1.0f, 0.75f * u),
				Paint::linear({0, m.y}, {0, m.bottom()}, {{0, Color{0, 0, 0, 0.3f}}, {0.6f, Color{1, 1, 1, 0.0f}}, {1, Color{1, 1, 1, 0.075f}}}));
	} else {
		// Compact: a hairline divider instead of a panel.
		const float x = m.x - std::round(10 * u);
		fillRoundRect(card, {x, m.y, std::max(1.0f, 0.75f * u), m.h}, 0,
			      Paint::linear({0, m.y}, {0, m.bottom()}, {{0, Color{1, 1, 1, 0}}, {0.5f, Color{1, 1, 1, 0.12f}}, {1, Color{1, 1, 1, 0}}}));
	}
	// Resting rails: the meter's channels are visible even in silence.
	for (int i = 0; i < L.meterBands; ++i) {
		Rect b = localRect(meterBandRect(L, i), L.card);
		fillRoundRect(card, b, std::min(1.5f * u, b.w * 0.5f), Paint::solid(Color{1, 1, 1, L.meterPad > 0 ? 0.05f : 0.07f}));
	}
}

void chromaticCard(Image &card, const Style &s, const LayerSet &set, float u)
{
	const float w = static_cast<float>(card.width()), h = static_cast<float>(card.height());
	const Field f = chromaticField(set.palette);
	const bool horizontal = s.layout == LayoutMode::CompactHorizontal || s.layout == LayoutMode::ExpandedHorizontal;
	fillRoundRect(card, {0, 0, w, h}, 0, Paint::linear({0, 0}, {w, h * (horizontal ? 1.0f : 1.0f)}, oklabStops(f.lit, f.deep, 8)));
	// Two concentric discs from a corner: flat, poster-like planes of the same hue.
	Oklch l = lchOf(f.lit);
	l.L = std::min(0.9f, l.L + 0.08f);
	const Color light = fromLch(l);
	const Vec2 c = horizontal ? Vec2{w * 0.98f, -h * 0.55f} : Vec2{w * 1.05f, h * 0.02f};
	const float r = horizontal ? h * 1.35f : std::max(w, h) * 0.5f;
	fillRoundRect(card, {c.x - r * 1.35f, c.y - r * 1.35f, r * 2.7f, r * 2.7f}, r * 1.35f, Paint::solid(light.withAlpha(0.09f)));
	fillRoundRect(card, {c.x - r, c.y - r, r * 2, r * 2}, r, Paint::solid(light.withAlpha(0.13f)));
	// Soft top-left light and a deeper bottom edge under the progress row.
	fillRoundRect(card, {0, 0, w, h}, 0, Paint::radial({0, 0}, std::max(w, h) * 0.7f, {{0, Color{1, 1, 1, 0.07f}}, {1, Color{1, 1, 1, 0}}}));
	fillRoundRect(card, {0, h * 0.55f, w, h * 0.45f}, 0, Paint::linear({0, h * 0.55f}, {0, h}, {{0, Color{0, 0, 0, 0}}, {1, Color{0, 0, 0, 0.16f}}}));
	(void)u;
}

} // namespace

bool isCollection(Composition c)
{
	return c == Composition::Apex || c == Composition::Halo || c == Composition::Frequency || c == Composition::Chromatic;
}

void tuneCollectionAccent(const Style &s, LayerSet &set)
{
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
		apexCard(card, s, set, u);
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
	default:
		break;
	}
	(void)c;
}

void maskCollectionCard(Image &card, const Layout &L)
{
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
		break;
	}
}

void collectionLayers(const Style &s, const DisplayContent &c, LayerSet &set, float u)
{
	const Layout &L = set.layout;
	if (s.composition == Composition::Apex && L.artVisible && !set.placeholder) {
		// The seam: a narrow line of the accent along the cover's edge, with a tight glow.
		const float wd = std::max(1.5f, std::round(2.0f * u * 2) / 2);
		const float glowR = 4.0f * u;
		const bool horizontal = s.layout == LayoutMode::CompactHorizontal || s.layout == LayoutMode::ExpandedHorizontal;
		const Vec2 a = L.seamA, b = L.seamB;
		std::vector<Vec2> line = horizontal ? std::vector<Vec2>{a, b, {b.x + wd, b.y}, {a.x + wd, a.y}}
						    : std::vector<Vec2>{a, b, {b.x, b.y + wd}, {a.x, a.y + wd}};
		const Rect bb = boundsOf(line);
		const int pad = static_cast<int>(std::ceil(glowR * 2.5f)) + 2;
		Image img(static_cast<int>(std::ceil(bb.w)) + pad * 2, static_cast<int>(std::ceil(bb.h)) + pad * 2);
		const Rect origin{std::floor(bb.x) - pad, std::floor(bb.y) - pad, static_cast<float>(img.width()), static_cast<float>(img.height())};
		std::vector<Vec2> local;
		for (const Vec2 &p : line)
			local.push_back(localPt(p, origin));
		Image glowImg(img.width(), img.height());
		fillConvex(glowImg, local, Paint::solid(set.accent));
		blur(glowImg, glowR);
		multiplyAlpha(glowImg, 0.75f * std::clamp(s.glowStrength, 0.0f, 1.0f));
		composite(img, glowImg, 0, 0);
		fillConvex(img, local, Paint::solid(set.accent.mix(Color{1, 1, 1, 1}, 0.3f)));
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
			Image sh(img.width(), img.height());
			fillRotatedRoundRect(sh, lr.translated(0, 5 * u), sl.radius, sl.angle, Paint::solid(Color{0, 0, 0, 0.42f * s.artworkShadow}));
			blur(sh, blurR);
			composite(img, sh, 0, 0);
			Oklch top = lchOf(col);
			top.L = std::min(0.95f, top.L + 0.06f);
			fillRotatedRoundRect(img, lr, sl.radius, sl.angle,
					     Paint::linear({0, lr.y}, {0, lr.bottom()}, oklabStops(fromLch(top), col, 4)));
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
		set.meterRest = Color{1, 1, 1, L.meterPad > 0 ? 0.045f : 0.07f};
	}
	(void)c;
}

} // namespace tonearm
