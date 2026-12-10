// SPDX-License-Identifier: GPL-2.0-or-later
#include "pixel_art.hpp"

#include <algorithm>
#include <cmath>

namespace tonearm {
namespace pixelart {

int cellPx(ArcadeDetail d, float side)
{
	side = std::max(1.0f, side);
	const int fine = std::max(2, static_cast<int>(std::lround(side / 96.0f)));
	const int classic = std::max(2, static_cast<int>(std::ceil(side / 64.0f - 1e-4f)));
	switch (d) {
	case ArcadeDetail::Fine:
		return std::min(fine, classic);
	case ArcadeDetail::Classic:
		return classic;
	case ArcadeDetail::Chunky:
		return std::max(classic + 1, static_cast<int>(std::ceil(side / 40.0f - 1e-4f)));
	}
	return classic;
}

bool cellAt(const Grid &g, float px, float py, int &cx, int &cy)
{
	if (g.cells <= 0 || g.rect.empty())
		return false;
	const float fx = (px - g.rect.x) / g.rect.w * g.cells, fy = (py - g.rect.y) / g.rect.h * g.cells;
	if (fx < 0 || fy < 0 || fx >= g.cells || fy >= g.cells)
		return false;
	cx = std::clamp(static_cast<int>(std::floor(fx)), 0, g.cells - 1);
	cy = std::clamp(static_cast<int>(std::floor(fy)), 0, g.cells - 1);
	return true;
}

float cellHash(int cx, int cy)
{
	// Integer arithmetic that stays below 2^24, so 32-bit floats on the GPU compute the
	// same values: a lattice step folded through a quadratic residue mod 257.
	const int a = ((cx * 73 + cy * 151 + 17) % 257 + 257) % 257;
	const int b = ((a * a + cx * 19 + cy * 41 + 3) % 257 + 257) % 257;
	return (static_cast<float>(b) + 0.5f) / 257.0f;
}

float cellMask(const Grid &g, int cx, int cy)
{
	if (g.notch) {
		const bool ex = cx == 0 || cx == g.cells - 1, ey = cy == 0 || cy == g.cells - 1;
		if (ex && ey)
			return 0.0f;
	}
	if (g.dissolve >= 0.0f) {
		const float h = cellHash(cx, cy);
		const bool keep = g.invert ? h >= g.dissolve : h < g.dissolve;
		return keep ? 1.0f : 0.0f;
	}
	return 1.0f;
}

float bayer4(int cx, int cy)
{
	// Standard 4x4 Bayer matrix, written the way the shader computes it.
	auto b2 = [](float x, float y) {
		x = std::floor(x);
		y = std::floor(y);
		const float v = x * 0.5f + y * y * 0.75f;
		return v - std::floor(v);
	};
	const float x = static_cast<float>(cx), y = static_cast<float>(cy);
	return b2(x * 0.5f, y * 0.5f) * 0.25f + b2(x, y);
}

float quantize(float v, float bayer, bool dither)
{
	const float n = kPaletteLevels - 1;
	v = std::clamp(v, 0.0f, 1.0f);
	// Restrained: the threshold moves by at most +-0.3 of a level around rounding.
	const float t = dither ? 0.5f + (bayer - 0.46875f) * 0.6f : 0.5f;
	return std::clamp(std::floor(v * n + t), 0.0f, n) / n;
}

int taps(float texelsPerCell)
{
	return std::clamp(static_cast<int>(std::ceil(texelsPerCell * 0.5f - 1e-3f)), 1, kMaxTaps);
}

void sampleBilinear(const Image &img, float u, float v, float out[4])
{
	const int w = img.width(), h = img.height();
	if (w <= 0 || h <= 0) {
		out[0] = out[1] = out[2] = out[3] = 0;
		return;
	}
	const float sx = u * w - 0.5f, sy = v * h - 0.5f;
	const int ix = static_cast<int>(std::floor(sx)), iy = static_cast<int>(std::floor(sy));
	const float tx = sx - ix, ty = sy - iy;
	const int x0 = std::clamp(ix, 0, w - 1), x1 = std::clamp(ix + 1, 0, w - 1);
	const int y0 = std::clamp(iy, 0, h - 1), y1 = std::clamp(iy + 1, 0, h - 1);
	const uint8_t *r0 = img.row(y0), *r1 = img.row(y1);
	for (int c = 0; c < 4; ++c) {
		const float top = r0[x0 * 4 + c] * (1 - tx) + r0[x1 * 4 + c] * tx;
		const float bottom = r1[x0 * 4 + c] * (1 - tx) + r1[x1 * 4 + c] * tx;
		out[c] = top * (1 - ty) + bottom * ty;
	}
}

} // namespace pixelart
} // namespace tonearm
