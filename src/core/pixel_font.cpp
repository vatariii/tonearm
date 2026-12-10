// SPDX-License-Identifier: GPL-2.0-or-later
#include "pixel_font.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

namespace tonearm {
namespace pixelfont {

namespace {

struct Glyph {
	int width;
	const char *rows[7]; // '#' lit, '.' clear; every row is `width` characters
};

// Designed for Tonearm: open counters and a flat-topped 3 and 5, so digits stay
// distinct at 1x. Digits share one width, so a running clock never shifts.
const Glyph kDigits[10] = {
	{5, {".###.", "#...#", "#..##", "#.#.#", "##..#", "#...#", ".###."}},
	{5, {"..#..", ".##..", "..#..", "..#..", "..#..", "..#..", ".###."}},
	{5, {".###.", "#...#", "....#", "...#.", "..#..", ".#...", "#####"}},
	{5, {"#####", "...#.", "..#..", "...#.", "....#", "#...#", ".###."}},
	{5, {"...#.", "..##.", ".#.#.", "#..#.", "#####", "...#.", "...#."}},
	{5, {"#####", "#....", "####.", "....#", "....#", "#...#", ".###."}},
	{5, {"..##.", ".#...", "#....", "####.", "#...#", "#...#", ".###."}},
	{5, {"#####", "....#", "...#.", "..#..", ".#...", ".#...", ".#..."}},
	{5, {".###.", "#...#", "#...#", ".###.", "#...#", "#...#", ".###."}},
	{5, {".###.", "#...#", "#...#", ".####", "....#", "...#.", ".##.."}},
};
const Glyph kColon = {1, {".", ".", "#", ".", "#", ".", "."}};
const Glyph kMinus = {4, {"....", "....", "....", "####", "....", "....", "...."}};

// Glyphs of a UTF-8 string; characters without a glyph are dropped (nullptr marks none).
std::vector<const Glyph *> glyphs(const std::string &s, bool *allSupported = nullptr)
{
	std::vector<const Glyph *> out;
	bool ok = true;
	for (size_t i = 0; i < s.size();) {
		const unsigned char ch = static_cast<unsigned char>(s[i]);
		if (ch >= '0' && ch <= '9') {
			out.push_back(&kDigits[ch - '0']);
			++i;
		} else if (ch == ':') {
			out.push_back(&kColon);
			++i;
		} else if (ch == '-') {
			out.push_back(&kMinus);
			++i;
		} else if (ch == 0xE2 && i + 2 < s.size() && static_cast<unsigned char>(s[i + 1]) == 0x88 &&
			   static_cast<unsigned char>(s[i + 2]) == 0x92) {
			out.push_back(&kMinus); // U+2212 minus sign, as formatTime() writes it
			i += 3;
		} else {
			ok = false;
			// Skip the whole UTF-8 sequence.
			++i;
			while (i < s.size() && (static_cast<unsigned char>(s[i]) & 0xC0) == 0x80)
				++i;
		}
	}
	if (allSupported)
		*allSupported = ok;
	return out;
}

} // namespace

int scaleFor(float unit)
{
	return std::max(1, static_cast<int>(std::lround(unit * 1.5f)));
}

int lineHeight(int scale)
{
	return 8 * std::max(1, scale);
}

bool supports(const std::string &utf8)
{
	bool ok = true;
	glyphs(utf8, &ok);
	return ok;
}

int textWidth(const std::string &utf8, int scale)
{
	scale = std::max(1, scale);
	const auto g = glyphs(utf8);
	int w = 0;
	for (size_t i = 0; i < g.size(); ++i)
		w += g[i]->width + (i + 1 < g.size() ? 1 : 0);
	return w * scale;
}

Image render(const std::string &utf8, int scale, const Color &color, const Color &shadow)
{
	scale = std::max(1, scale);
	const auto g = glyphs(utf8);
	const int w = textWidth(utf8, scale) + scale, h = lineHeight(scale);
	Image img(std::max(1, w), h);
	auto put = [&](int x0, int y0, const Color &c) {
		const float a = std::clamp(c.a, 0.0f, 1.0f);
		const uint8_t px[4] = {static_cast<uint8_t>(std::lround(c.b * a * 255)), static_cast<uint8_t>(std::lround(c.g * a * 255)),
				       static_cast<uint8_t>(std::lround(c.r * a * 255)), static_cast<uint8_t>(std::lround(a * 255))};
		for (int y = y0; y < y0 + scale && y < img.height(); ++y) {
			uint8_t *row = img.row(y);
			for (int x = x0; x < x0 + scale && x < img.width(); ++x)
				std::copy(px, px + 4, row + x * 4);
		}
	};
	// Shadow first, then the lit pixels over it.
	for (int pass = 0; pass < 2; ++pass) {
		int pen = 0;
		for (const Glyph *gl : g) {
			for (int r = 0; r < 7; ++r)
				for (int col = 0; col < gl->width; ++col)
					if (gl->rows[r][col] == '#') {
						if (pass == 0)
							put((pen + col + 1) * scale, (r + 1) * scale, shadow);
						else
							put((pen + col) * scale, r * scale, color);
					}
			pen += gl->width + 1;
		}
	}
	return img;
}

} // namespace pixelfont
} // namespace tonearm
