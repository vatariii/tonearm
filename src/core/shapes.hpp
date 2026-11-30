// SPDX-License-Identifier: GPL-2.0-or-later
// Analytic shapes used by the Apex, Halo, Frequency and Chromatic presets: half
// planes (slanted cuts and chamfers), convex polygons, round-capped arcs and
// rotated or skewed rounded rectangles. The coverage functions here are the CPU
// reference for the matching shader code in data/effects/tonearm.effect, so a
// still layer masked on the CPU and a video frame masked on the GPU share edges.
#pragma once

#include "image.hpp"

#include <vector>

namespace tonearm {

// Inside where nx * x + ny * y + c >= 0, with (nx, ny) a unit normal.
struct HalfPlane {
	float nx = 0, ny = 0, c = 0;
	bool enabled = false;
};

// The half plane bounded by the line through a and b that contains `inside`.
HalfPlane halfPlaneThrough(Vec2 a, Vec2 b, Vec2 inside);

// The same half plane after moving the content by (dx, dy).
HalfPlane translated(const HalfPlane &h, float dx, float dy);

// Moves the boundary by `d` pixels toward the inside (d > 0 shrinks the region).
HalfPlane inset(const HalfPlane &h, float d);

// Anti-aliased coverage of a pixel centered at (x, y). Disabled planes cover everything.
inline float halfPlaneCoverage(const HalfPlane &h, float x, float y)
{
	if (!h.enabled)
		return 1.0f;
	return clampf(h.nx * x + h.ny * y + h.c + 0.5f, 0.0f, 1.0f);
}

// Half planes of a convex polygon (vertices in either winding order).
std::vector<HalfPlane> convexPlanes(const std::vector<Vec2> &pts);
float convexCoverage(const std::vector<HalfPlane> &planes, float x, float y);
Rect boundsOf(const std::vector<Vec2> &pts);

void fillConvex(Image &dst, const std::vector<Vec2> &pts, const Paint &paint, float opacity = 1.0f);
// A band of `width` pixels along the inside of the polygon's edges.
void strokeConvex(Image &dst, const std::vector<Vec2> &pts, float width, const Paint &paint, float opacity = 1.0f);

// Multiplies `img` (premultiplied) by the coverage of the given planes. `origin` is the
// position of the image's top-left corner in the planes' coordinate space.
void maskHalfPlanes(Image &img, Vec2 origin, const HalfPlane *planes, int count);

// Round-capped arc: center (cx, cy), radius r to the middle of the stroke, stroke
// thickness t, start angle and sweep in radians measured clockwise from 12 o'clock.
// A sweep of 2*pi or more is a full ring. Returns a signed distance (negative inside).
float arcDistance(float px, float py, float cx, float cy, float r, float t, float start, float sweep);
float arcCoverage(float px, float py, float cx, float cy, float r, float t, float start, float sweep);
// `softness` > 0 draws a blurred falloff (same curve as soft round rects).
void fillArc(Image &dst, float cx, float cy, float r, float t, float start, float sweep, const Color &color, float softness = 0);

// Rounded rectangle rotated by `angle` radians (clockwise on screen) about its center.
float rotatedRoundRectDistance(const Rect &r, float radius, float angle, float px, float py);
void fillRotatedRoundRect(Image &dst, const Rect &r, float radius, float angle, const Paint &paint, float opacity = 1.0f);
// Axis-aligned bounds of a rotated rectangle.
Rect rotatedBounds(const Rect &r, float angle);

// Rounded rectangle sheared horizontally: x shifts by -skew * (y - center y), so a
// positive skew leans the top to the right ("/"). Mirrors the shader's skewed rects.
float skewedRoundRectDistance(const Rect &r, float radius, float skew, float px, float py);

} // namespace tonearm
