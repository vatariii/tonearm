// SPDX-License-Identifier: GPL-2.0-or-later
// Bounds for laying out and rasterizing one line of text, shared by the Pango and
// DirectWrite backends. Metadata comes from players, browsers and tags, so a title
// can be any length or not even valid UTF-8. Ordinary long titles (hundreds of
// characters) are untouched and scroll as before; only pathological input is
// shortened, with an ellipsis, before any expensive layout or allocation.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace tonearm {

// UTF-8 bytes laid out at all. About 1000 to 2000 characters, far beyond any real title.
constexpr std::size_t kMaxTextBytes = 4096;
// Widest bitmap one text run may produce (pixels, including its padding). Half of
// Direct3D 11's 16384 px texture limit, leaving room for glow, at a few MB per run.
constexpr int kMaxTextRunPx = 8192;
// Largest padding a caller may ask for around a run.
constexpr int kMaxTextPad = 512;

namespace text_limits_detail {

// Decodes one code point at `i`; invalid or truncated sequences yield U+FFFD and
// advance one byte.
inline uint32_t decode(const std::string &s, std::size_t &i)
{
	const auto b = [&](std::size_t k) { return static_cast<unsigned char>(s[k]); };
	const unsigned char c = b(i);
	if (c < 0x80) {
		++i;
		return c;
	}
	int len = 0;
	uint32_t cp = 0;
	if ((c & 0xE0) == 0xC0) {
		len = 2;
		cp = c & 0x1F;
	} else if ((c & 0xF0) == 0xE0) {
		len = 3;
		cp = c & 0x0F;
	} else if ((c & 0xF8) == 0xF0) {
		len = 4;
		cp = c & 0x07;
	} else {
		++i;
		return 0xFFFD;
	}
	if (i + static_cast<std::size_t>(len) > s.size()) {
		++i;
		return 0xFFFD;
	}
	for (int k = 1; k < len; ++k) {
		const unsigned char cc = b(i + static_cast<std::size_t>(k));
		if ((cc & 0xC0) != 0x80) {
			++i;
			return 0xFFFD;
		}
		cp = (cp << 6) | (cc & 0x3F);
	}
	// Overlong forms, surrogates and values past U+10FFFF are invalid.
	if ((len == 2 && cp < 0x80) || (len == 3 && cp < 0x800) || (len == 4 && cp < 0x10000) || cp > 0x10FFFF ||
	    (cp >= 0xD800 && cp <= 0xDFFF)) {
		++i;
		return 0xFFFD;
	}
	i += static_cast<std::size_t>(len);
	return cp;
}

inline void encode(uint32_t cp, std::string &out)
{
	if (cp < 0x80) {
		out += static_cast<char>(cp);
	} else if (cp < 0x800) {
		out += static_cast<char>(0xC0 | (cp >> 6));
		out += static_cast<char>(0x80 | (cp & 0x3F));
	} else if (cp < 0x10000) {
		out += static_cast<char>(0xE0 | (cp >> 12));
		out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
		out += static_cast<char>(0x80 | (cp & 0x3F));
	} else {
		out += static_cast<char>(0xF0 | (cp >> 18));
		out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
		out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
		out += static_cast<char>(0x80 | (cp & 0x3F));
	}
}

// Code points that attach to the one before (combining marks, joiners, variation
// selectors, skin-tone modifiers): a cut is never placed just before one.
inline bool attachesToPrevious(uint32_t cp)
{
	return (cp >= 0x0300 && cp <= 0x036F) || (cp >= 0x1AB0 && cp <= 0x1AFF) || (cp >= 0x1DC0 && cp <= 0x1DFF) ||
	       (cp >= 0x20D0 && cp <= 0x20FF) || (cp >= 0xFE20 && cp <= 0xFE2F) || (cp >= 0xFE00 && cp <= 0xFE0F) ||
	       cp == 0x200D || (cp >= 0x1F3FB && cp <= 0x1F3FF) || (cp >= 0xE0100 && cp <= 0xE01EF);
}

} // namespace text_limits_detail

// Valid UTF-8 of at most kMaxTextBytes (plus a trailing ellipsis when shortened).
// Invalid bytes become U+FFFD. Valid input that fits is returned unchanged.
inline std::string boundTextInput(const std::string &in)
{
	using namespace text_limits_detail;
	std::string out;
	out.reserve(in.size() < kMaxTextBytes ? in.size() : kMaxTextBytes);
	std::size_t i = 0;
	std::size_t safeCut = 0; // a length of `out` that ends between two whole graphemes (approximately)
	bool shortened = false;
	while (i < in.size()) {
		const uint32_t cp = decode(in, i);
		if (!attachesToPrevious(cp))
			safeCut = out.size();
		const std::size_t before = out.size();
		encode(cp, out);
		if (out.size() > kMaxTextBytes) {
			out.resize(attachesToPrevious(cp) ? safeCut : before);
			shortened = true;
			break;
		}
	}
	if (shortened)
		out += "\xE2\x80\xA6"; // U+2026 HORIZONTAL ELLIPSIS
	return out;
}

} // namespace tonearm
