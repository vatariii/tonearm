// SPDX-License-Identifier: GPL-2.0-or-later
// Size limits for decoding untrusted artwork (player thumbnails). Compressed size
// alone does not bound the decoded size, so the header's dimensions are checked
// before anything is scaled or allocated. Platform independent so it can be tested
// everywhere; used by the Windows (WIC) decoder.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace tonearm {

// Generous for real artwork: Apple Music's largest covers are 3000 x 3000 px and
// Windows media thumbnails are far smaller. A 5792 x 5792 or 8192 x 4096 image still fits.
constexpr uint64_t kMaxDecodeSide = 8192;
constexpr uint64_t kMaxDecodePixels = 33'554'432; // 8192 x 4096
// Upper bound for the decoded result, whatever the caller asks for.
constexpr int kMaxDecodeOutputSide = 4096;

struct DecodePlan {
	bool ok = false;
	bool scale = false;   // the result is smaller than the source and needs a scaler
	uint32_t width = 0;   // size of the decoded result
	uint32_t height = 0;
};

// `maxSide`: the largest side the caller wants (<= 0: the module's own limit).
inline DecodePlan planDecode(uint64_t srcW, uint64_t srcH, int maxSide)
{
	DecodePlan p;
	if (srcW == 0 || srcH == 0 || srcW > kMaxDecodeSide || srcH > kMaxDecodeSide || srcW * srcH > kMaxDecodePixels)
		return p; // both factors are <= 8192 here, so the product cannot overflow
	const uint64_t side = static_cast<uint64_t>(maxSide > 0 ? std::min(maxSide, kMaxDecodeOutputSide) : kMaxDecodeOutputSide);
	const uint64_t longest = std::max(srcW, srcH);
	if (longest > side) {
		const double k = static_cast<double>(side) / static_cast<double>(longest);
		p.width = static_cast<uint32_t>(std::clamp<long long>(std::llround(static_cast<double>(srcW) * k), 1, static_cast<long long>(side)));
		p.height = static_cast<uint32_t>(std::clamp<long long>(std::llround(static_cast<double>(srcH) * k), 1, static_cast<long long>(side)));
		p.scale = true;
	} else {
		p.width = static_cast<uint32_t>(srcW);
		p.height = static_cast<uint32_t>(srcH);
	}
	p.ok = true;
	return p;
}

} // namespace tonearm
