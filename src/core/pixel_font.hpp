// SPDX-License-Identifier: GPL-2.0-or-later
// Tonearm's pixel numerals: an original 5x7 bitmap face for Arcade's time readout
// (digits, colon and minus). Drawn as whole-pixel squares at an integer scale, so it is
// crisp at any source size and needs no font file. Text in other characters is never
// set in it: titles and names keep the regular text engine and its font fallback.
#pragma once

#include "color.hpp"
#include "image.hpp"

#include <string>

namespace tonearm {
namespace pixelfont {

// Integer scale for a layout unit (2 at the preset's own size, never below 1).
int scaleFor(float unit);

// Height of a line: seven glyph rows plus one row for the drop shadow.
int lineHeight(int scale);

// True when every character of `utf8` has a glyph (0-9, ':', '-', U+2212).
bool supports(const std::string &utf8);

// Advance width in pixels, without the trailing gap. Unsupported characters count as
// nothing.
int textWidth(const std::string &utf8, int scale);

// Renders `utf8` at `scale`: lit pixels in `color`, each with a one-pixel (`scale`)
// shadow below and to the right in `shadow`. Premultiplied, sized textWidth + scale by
// lineHeight.
Image render(const std::string &utf8, int scale, const Color &color, const Color &shadow);

} // namespace pixelfont
} // namespace tonearm
