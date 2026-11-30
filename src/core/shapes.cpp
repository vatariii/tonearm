// SPDX-License-Identifier: GPL-2.0-or-later
#include "shapes.hpp"

#include <algorithm>
#include <cmath>

namespace tonearm {

namespace {

constexpr float kTau = 6.28318530718f;

float sdRoundRect(float px, float py, float hx, float hy, float r)
{
	const float qx = std::fabs(px) - hx + r, qy = std::fabs(py) - hy + r;
	const float ox = std::max(qx, 0.0f), oy = std::max(qy, 0.0f);
	return std::sqrt(ox * ox + oy * oy) + std::min(std::max(qx, qy), 0.0f) - r;
}

// Same falloff as the soft round rect in the compositors.
float softAlpha(float d, float softness)
{
	if (softness <= 0)
		return std::clamp(0.5f - d, 0.0f, 1.0f);
	const float t = std::clamp((d + softness * 0.5f) / (softness * 1.5f), 0.0f, 1.0f);
	const float a = 1.0f - t;
	return a * a * (3.0f - 2.0f * a);
}

} // namespace

HalfPlane halfPlaneThrough(Vec2 a, Vec2 b, Vec2 inside)
{
	HalfPlane h;
	const float dx = b.x - a.x, dy = b.y - a.y;
	const float len = std::sqrt(dx * dx + dy * dy);
	if (len < 1e-6f)
		return h;
	h.nx = -dy / len;
	h.ny = dx / len;
	h.c = -(h.nx * a.x + h.ny * a.y);
	if (h.nx * inside.x + h.ny * inside.y + h.c < 0) {
		h.nx = -h.nx;
		h.ny = -h.ny;
		h.c = -h.c;
	}
	h.enabled = true;
	return h;
}

HalfPlane translated(const HalfPlane &h, float dx, float dy)
{
	HalfPlane o = h;
	o.c = h.c - h.nx * dx - h.ny * dy;
	return o;
}

HalfPlane inset(const HalfPlane &h, float d)
{
	HalfPlane o = h;
	o.c = h.c - d;
	return o;
}

std::vector<HalfPlane> convexPlanes(const std::vector<Vec2> &pts)
{
	std::vector<HalfPlane> planes;
	if (pts.size() < 3)
		return planes;
	Vec2 c{0, 0};
	for (const Vec2 &p : pts) {
		c.x += p.x;
		c.y += p.y;
	}
	c.x /= static_cast<float>(pts.size());
	c.y /= static_cast<float>(pts.size());
	for (size_t i = 0; i < pts.size(); ++i) {
		const HalfPlane h = halfPlaneThrough(pts[i], pts[(i + 1) % pts.size()], c);
		if (h.enabled)
			planes.push_back(h);
	}
	return planes;
}

float convexCoverage(const std::vector<HalfPlane> &planes, float x, float y)
{
	float m = 1.0f;
	for (const HalfPlane &h : planes)
		m = std::min(m, halfPlaneCoverage(h, x, y));
	return m;
}

Rect boundsOf(const std::vector<Vec2> &pts)
{
	if (pts.empty())
		return {};
	float x0 = pts[0].x, y0 = pts[0].y, x1 = x0, y1 = y0;
	for (const Vec2 &p : pts) {
		x0 = std::min(x0, p.x);
		y0 = std::min(y0, p.y);
		x1 = std::max(x1, p.x);
		y1 = std::max(y1, p.y);
	}
	return {x0, y0, x1 - x0, y1 - y0};
}

void fillConvex(Image &dst, const std::vector<Vec2> &pts, const Paint &paint, float opacity)
{
	const std::vector<HalfPlane> planes = convexPlanes(pts);
	if (planes.empty())
		return;
	fillCoverage(dst, boundsOf(pts).inset(-1), paint, [&](float x, float y) { return convexCoverage(planes, x, y); }, opacity);
}

void strokeConvex(Image &dst, const std::vector<Vec2> &pts, float width, const Paint &paint, float opacity)
{
	const std::vector<HalfPlane> outer = convexPlanes(pts);
	if (outer.empty() || width <= 0)
		return;
	std::vector<HalfPlane> inner = outer;
	for (HalfPlane &h : inner)
		h = inset(h, width);
	fillCoverage(dst, boundsOf(pts).inset(-1), paint,
		     [&](float x, float y) { return std::max(0.0f, convexCoverage(outer, x, y) - convexCoverage(inner, x, y)); }, opacity);
}

void maskHalfPlanes(Image &img, Vec2 origin, const HalfPlane *planes, int count)
{
	if (img.empty() || count <= 0)
		return;
	for (int y = 0; y < img.height(); ++y) {
		uint8_t *p = img.row(y);
		const float py = origin.y + y + 0.5f;
		for (int x = 0; x < img.width(); ++x, p += 4) {
			const float px = origin.x + x + 0.5f;
			float m = 1.0f;
			for (int i = 0; i < count; ++i)
				m = std::min(m, halfPlaneCoverage(planes[i], px, py));
			if (m >= 1.0f)
				continue;
			for (int c = 0; c < 4; ++c)
				p[c] = static_cast<uint8_t>(p[c] * m + 0.5f);
		}
	}
}

float arcDistance(float px, float py, float cx, float cy, float r, float t, float start, float sweep)
{
	const float dx = px - cx, dy = py - cy;
	const float len = std::sqrt(dx * dx + dy * dy);
	const float ring = std::fabs(len - r) - t * 0.5f;
	if (sweep >= kTau - 1e-4f)
		return ring;
	if (sweep <= 0.0f)
		return 1e6f;
	// Clockwise angle from 12 o'clock (screen y points down).
	float a = std::atan2(dx, -dy);
	float rel = a - start;
	rel -= kTau * std::floor(rel / kTau);
	if (rel <= sweep)
		return ring;
	const float e0x = cx + r * std::sin(start), e0y = cy - r * std::cos(start);
	const float e1x = cx + r * std::sin(start + sweep), e1y = cy - r * std::cos(start + sweep);
	const float d0 = std::hypot(px - e0x, py - e0y), d1 = std::hypot(px - e1x, py - e1y);
	return std::min(d0, d1) - t * 0.5f;
}

float arcCoverage(float px, float py, float cx, float cy, float r, float t, float start, float sweep)
{
	return std::clamp(0.5f - arcDistance(px, py, cx, cy, r, t, start, sweep), 0.0f, 1.0f);
}

void fillArc(Image &dst, float cx, float cy, float r, float t, float start, float sweep, const Color &color, float softness)
{
	if (color.a <= 0 || r <= 0 || t <= 0)
		return;
	const float reach = r + t * 0.5f + (softness > 0 ? softness * 2.0f : 1.0f);
	const Rect bounds{cx - reach, cy - reach, reach * 2, reach * 2};
	fillCoverage(dst, bounds, Paint::solid(color),
		     [&](float x, float y) { return softAlpha(arcDistance(x, y, cx, cy, r, t, start, sweep), softness); });
}

float rotatedRoundRectDistance(const Rect &r, float radius, float angle, float px, float py)
{
	const float c = std::cos(angle), s = std::sin(angle);
	const float dx = px - r.cx(), dy = py - r.cy();
	// Rotate the point back into the rectangle's frame.
	const float lx = c * dx + s * dy, ly = -s * dx + c * dy;
	const float hx = r.w * 0.5f, hy = r.h * 0.5f;
	return sdRoundRect(lx, ly, hx, hy, std::clamp(radius, 0.0f, std::min(hx, hy)));
}

void fillRotatedRoundRect(Image &dst, const Rect &r, float radius, float angle, const Paint &paint, float opacity)
{
	fillCoverage(dst, rotatedBounds(r, angle).inset(-1), paint,
		     [&](float x, float y) { return std::clamp(0.5f - rotatedRoundRectDistance(r, radius, angle, x, y), 0.0f, 1.0f); },
		     opacity);
}

Rect rotatedBounds(const Rect &r, float angle)
{
	const float c = std::fabs(std::cos(angle)), s = std::fabs(std::sin(angle));
	const float w = r.w * c + r.h * s, h = r.w * s + r.h * c;
	return {r.cx() - w * 0.5f, r.cy() - h * 0.5f, w, h};
}

float skewedRoundRectDistance(const Rect &r, float radius, float skew, float px, float py)
{
	const float dy = py - r.cy();
	const float dx = px - r.cx() - skew * -dy; // top (dy < 0) shifts right for skew > 0
	const float hx = r.w * 0.5f, hy = r.h * 0.5f;
	// Shearing stretches horizontal distances; scale back so edges stay ~1 px wide.
	const float k = 1.0f / std::sqrt(1.0f + skew * skew);
	return sdRoundRect(dx, dy, hx, hy, std::clamp(radius, 0.0f, std::min(hx, hy))) * (std::fabs(dx) - hx > std::fabs(dy) - hy ? k : 1.0f);
}

} // namespace tonearm
