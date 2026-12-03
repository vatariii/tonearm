// SPDX-License-Identifier: GPL-2.0-or-later
#include "wic_decode.hpp"
#include "image_bounds.hpp"

#include <windows.h>
#include <wincodec.h>

#include <algorithm>
#include <cmath>
#include <new>

namespace tonearm {

namespace {

// WICBitmapInterpolationModeHighQualityCubic (Windows 10+). Spelled numerically so
// older SDK headers, including MinGW's, still compile.
constexpr auto kHighQualityCubic = static_cast<WICBitmapInterpolationMode>(4);

template <typename T> struct ComPtr {
	T *p = nullptr;
	~ComPtr()
	{
		if (p)
			p->Release();
	}
	T **put() { return &p; }
	T *operator->() const { return p; }
	explicit operator bool() const { return p != nullptr; }
};

} // namespace

Image decodeWithWic(const std::vector<uint8_t> &bytes, int maxSide)
{
	if (bytes.empty() || bytes.size() > 64u * 1024u * 1024u)
		return {};

	ComPtr<IWICImagingFactory> factory;
	if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(factory.put()))))
		return {};

	ComPtr<IWICStream> stream;
	if (FAILED(factory->CreateStream(stream.put())) ||
	    FAILED(stream->InitializeFromMemory(const_cast<BYTE *>(bytes.data()), static_cast<DWORD>(bytes.size()))))
		return {};

	ComPtr<IWICBitmapDecoder> decoder;
	if (FAILED(factory->CreateDecoderFromStream(stream.p, nullptr, WICDecodeMetadataCacheOnDemand, decoder.put())))
		return {};

	ComPtr<IWICBitmapFrameDecode> frame;
	if (FAILED(decoder->GetFrame(0, frame.put())))
		return {};

	UINT srcW = 0, srcH = 0;
	if (FAILED(frame->GetSize(&srcW, &srcH)))
		return {};
	// Refuse absurd dimensions before anything is scaled or allocated: a tiny file can
	// declare a huge image.
	const DecodePlan plan = planDecode(srcW, srcH, maxSide);
	if (!plan.ok)
		return {};

	IWICBitmapSource *source = frame.p;
	ComPtr<IWICBitmapScaler> scaler;
	if (plan.scale) {
		// Without a working scaler, fail rather than decode at the full source size.
		if (FAILED(factory->CreateBitmapScaler(scaler.put())) ||
		    FAILED(scaler->Initialize(frame.p, plan.width, plan.height, kHighQualityCubic)))
			return {};
		source = scaler.p;
	}

	// Convert straight to premultiplied BGRA, the layout Tonearm uses everywhere.
	ComPtr<IWICFormatConverter> converter;
	if (FAILED(factory->CreateFormatConverter(converter.put())) ||
	    FAILED(converter->Initialize(source, GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0.0,
					 WICBitmapPaletteTypeCustom)))
		return {};

	// plan.width/height <= 4096, so the stride and size fit in UINT (at most 64 MiB).
	const UINT stride = plan.width * 4u;
	const UINT size = stride * plan.height;
	try {
		Image img(static_cast<int>(plan.width), static_cast<int>(plan.height));
		if (FAILED(converter->CopyPixels(nullptr, stride, size, img.data())))
			return {};
		return img;
	} catch (const std::bad_alloc &) {
		return {};
	}
}

} // namespace tonearm
