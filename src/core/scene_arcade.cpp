// SPDX-License-Identifier: GPL-2.0-or-later
// Frames for Arcade. The cover (still or animated) is drawn through the GPU's pixel
// treatment: each op carries its cell grid, and a track change is a cell dissolve
// between the two covers on that grid, with stepped fades for the text. Nothing here
// rebuilds a texture per frame; progress is the real playback position.
#include "scene.hpp"

#include "animation.hpp"
#include "scene_internal.hpp"

#include <algorithm>
#include <cmath>

namespace tonearm {

using namespace scene_detail;
using namespace tokens;

namespace {

// A fade in a few flat levels, the way old hardware stepped palette brightness.
float stepped(float x, int steps)
{
	x = std::clamp(x, 0.0f, 1.0f);
	return std::floor(x * steps + 1e-4f) / steps;
}

int pixelModeFor(ArcadeArt a)
{
	switch (a) {
	case ArcadeArt::Original:
		return 0;
	case ArcadeArt::Pixelated:
		return 1;
	case ArcadeArt::Palette:
		return 2;
	}
	return 1;
}

} // namespace

void Scene::buildArcadeFrame(double t, std::vector<DrawOp> &out)
{
	const LayerSet &C = *cur_.layers;
	const LayerSet *P = prev_.layers.get();
	const Layout &L = C.layout;
	const float u = L.unit;
	const float p = P ? phase(t, transitionStart_, 0, transitionDuration()) : 1.0f;
	const bool calm = style_.reducedMotion;
	const bool track = P && transitionKind_ == TransitionKind::Track;
	// Reduce motion (and settings changes) use a plain short crossfade instead.
	const bool dissolve = P && !calm && transitionKind_ != TransitionKind::Restyle;
	const bool steppedFades = track && !calm;
	const float dq = dissolve ? std::clamp((p - 0.04f) / 0.86f, 0.0f, 1.0f) : 1.0f;
	const float dimArt = 1.0f - 0.38f * dim_;
	const float dimText = 1.0f - 0.28f * dim_;
	const int mode = pixelModeFor(style_.arcadeArt);

	auto grid = [&](const LayerSet &S, DrawOp &op) {
		if (S.layout.pixelCells <= 0)
			return;
		op.pixelCells = S.layout.pixelCells;
		op.pixelMode = mode;
		op.pixelDither = style_.arcadeDither && mode == 2;
		op.pixelNotch = true;
		op.pixelRect = transform(S.layout.art);
	};

	// --- Surfaces -------------------------------------------------------------
	if (P)
		emitImage(out, P->surface, sameSurfaceGeometry(P->layout, L) ? 1.0f : 1.0f - (steppedFades ? stepped(p / 0.6f, 4) : easing::inOut(p)), {});
	emitImage(out, C.surface, P ? (steppedFades ? stepped(p / 0.6f, 4) : easing::inOut(p)) : 1.0f, {});

	// --- Cover: the outgoing cells give way to the incoming ones ----------------
	if (P) {
		const size_t a = out.size();
		emitImage(out, P->art, (dissolve ? 1.0f : elementOpacityOut(kArt, p)) * dimArt, {});
		if (out.size() > a) {
			grid(*P, out.back());
			if (dissolve) {
				out.back().dissolve = dq;
				out.back().dissolveInvert = true;
			}
		}
	}
	{
		const float inO = dissolve ? 1.0f : (P ? elementOpacityIn(kArt, p) : 1.0f);
		size_t a = out.size();
		emitImage(out, C.art, inO * dimArt, {});
		if (out.size() > a) {
			grid(C, out.back());
			if (dissolve)
				out.back().dissolve = dq;
		}
		if (videoMix_ > 0.0f) {
			// The animated cover gets exactly the same grid as the still under it.
			a = out.size();
			emitVideo(out, C, inO * easing::inOut(videoMix_), 1.0f);
			if (out.size() > a) {
				DrawOp &v = out.back();
				v.color = C.surfaceTone;
				v.color.a = 1.0f - dimArt;
				grid(C, v);
				if (dissolve)
					v.dissolve = dq;
			}
		}
	}

	// --- Text: stepped fades, never a sub-pixel slide ---------------------------
	auto textOpacity = [&](bool incoming, int e) {
		if (!P)
			return 1.0f;
		if (!steppedFades)
			return incoming ? elementOpacityIn(e, p) : elementOpacityOut(e, p);
		return incoming ? stepped((p - 0.3f) / 0.6f, 4) : 1.0f - stepped(p / 0.4f, 4);
	};
	if (P && transitionKind_ != TransitionKind::Artwork) {
		for (auto [li, e] : {std::pair{&P->title, kTitle}, {&P->artist, kArtist}, {&P->album, kAlbum}, {&P->source, kSource}})
			emitText(out, *li, t, prev_, textOpacity(false, e) * dimText, {});
	}
	for (auto [li, e] : {std::pair{&C.title, kTitle}, {&C.artist, kArtist}, {&C.album, kAlbum}, {&C.source, kSource}})
		emitText(out, *li, t, cur_, textOpacity(true, e) * dimText, {});

	// --- Progress: a row of lamps lit by the real playback position ----------------
	auto rrect = [&](const Rect &r, Color c, float softness = 0.0f) {
		DrawOp op;
		op.kind = DrawOp::Kind::RoundRect;
		op.rect = transform(r);
		op.radius = 0;
		op.color = c;
		op.softness = softness * gScale_;
		out.push_back(op);
	};
	if (!C.placeholder && L.progressVisible && L.segments > 0) {
		const float frac = timelineKnown_ ? std::clamp(progressShown_, 0.0f, 1.0f) : 0.0f;
		Color accent = P ? P->accent.mix(C.accent, steppedFades ? stepped(p, 4) : easing::inOut(p)) : C.accent;
		const float po = gOpacity_ * (P && !C.placeholder && !P->layout.progressVisible ? textOpacity(true, kProgress) : 1.0f);
		const float lampDim = 1.0f - 0.45f * dim_;
		const int n = L.segments;
		const float gap = L.segmentGap;
		const float sw = std::floor((L.progress.w - gap * (n - 1)) / n);
		const float f = frac * n;
		const int head = std::min(n - 1, static_cast<int>(std::floor(f)));
		Color unlit = accent.mix(Color{0.05f, 0.02f, 0.06f, 1.0f}, 0.74f);
		unlit.a = 0.8f * po;
		if (frac > 0 && style_.progressGlow > 0) {
			Color g = accent;
			g.a = 0.3f * style_.progressGlow * po * lampDim;
			Rect gr = L.progress;
			gr.w = std::max(sw, std::floor(L.progress.w * frac));
			rrect(gr, g, 5.0f * u);
		}
		for (int i = 0; i < n; ++i) {
			const Rect seg{L.progress.x + i * (sw + gap), L.progress.y, sw, L.progress.h};
			const float q = std::clamp(f - i, 0.0f, 1.0f);
			const float litW = q >= 1.0f ? sw : std::floor(sw * q);
			if (litW < sw)
				rrect(seg, unlit);
			if (litW >= 1.0f) {
				// The newest lamp burns a little brighter, toward Scarlet's gold.
				Color c = i == head ? accent.mix(scarlet::gold(), 0.4f) : accent;
				c.a = po * lampDim * (i == head ? 1.0f : 0.92f);
				Rect lit = seg;
				lit.w = litW;
				rrect(lit, c);
			}
		}
	}

	// --- Times ----------------------------------------------------------------------
	if (times_.layerSerial == C.serial) {
		const float o = (track ? textOpacity(true, kTimes) : 1.0f) * dimText;
		emitImage(out, times_.elapsed, o, {});
		emitImage(out, times_.remaining, o, {});
	}
}

} // namespace tonearm
