// SPDX-License-Identifier: GPL-2.0-or-later
// Arcade's live pixel-art cover: the shared rules of the cell grid. The GPU applies
// them in data/effects/tonearm.effect (PSLayer and PSVideo) to every displayed frame of
// a still or animated cover; compositor_cpu.cpp mirrors them for tests and previews.
// Nothing here allocates per frame or reads pixels back from the GPU.
#pragma once

#include "geometry.hpp"
#include "image.hpp"
#include "style.hpp"

namespace tonearm {
namespace pixelart {

constexpr int kPaletteLevels = 8; // per channel: a 9-bit, 512 color space in the spirit of late 16-bit hardware
constexpr int kMaxTaps = 6;       // area samples per axis and cell

// Screen pixels per cell for a cover `side` px wide. Targets are about 96 (Fine),
// 64 (Classic) and 40 (Chunky) cells across, but a cell never drops below 2 screen
// pixels, so it always reads as a crisp square. Chunky is always coarser than Classic.
// On covers under about 130 px Fine and Classic resolve to the same 2 px cells.
int cellPx(ArcadeDetail d, float side);

// Where the cover's grid sits and how it is drawn, in canvas pixels.
struct Grid {
	Rect rect;              // the cover box the cells tile exactly (cells x cells)
	int cells = 0;          // cells across (and down); 0 = no grid
	int mode = 0;           // 0 original pixels, 1 pixelated, 2 pixelated + limited palette
	bool dither = false;    // palette mode: 4x4 ordered dither fixed in cell space
	bool notch = false;     // the four corner cells are cut (pixel-step corners)
	float dissolve = -1.0f; // < 0 off; otherwise cells whose hash is below it are kept
	bool invert = false;    // keep cells whose hash is at or above `dissolve` (outgoing cover)
};

// The cell containing canvas point (px, py). False outside the grid.
bool cellAt(const Grid &g, float px, float py, int &cx, int &cy);

// 1 when the cell is drawn, 0 when the notch or the dissolve removes it.
float cellMask(const Grid &g, int cx, int cy);

// Deterministic value in (0, 1) per cell, used for the dissolve. Exact in 32-bit floats,
// so the GPU (cell_hash in tonearm.effect) produces the same order of cells.
float cellHash(int cx, int cy);

// 4x4 Bayer threshold in [0, 1). Mirrors bayer4() in tonearm.effect.
float bayer4(int cx, int cy);

// One channel (0..1, straight color) reduced to kPaletteLevels levels. With `dither`
// the threshold follows the cell's Bayer value, kept to a restrained amplitude.
float quantize(float v, float bayer, bool dither);

// Area samples per axis for a cell `texelsPerCell` texels wide: each linear tap
// averages about two texels, so this covers the cell without per-frame allocation.
int taps(float texelsPerCell);

// Bilinear sample at normalized (u, v), clamp addressing, texel centres at +0.5 (the
// D3D convention). Returns the four BGRA channels (0..255, as stored).
void sampleBilinear(const Image &img, float u, float v, float out[4]);

} // namespace pixelart
} // namespace tonearm
