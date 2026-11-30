// SPDX-License-Identifier: GPL-2.0-or-later
// Frames for Apex, Halo, Frequency and Chromatic. Everything that moves here is a
// GPU-side parameter (cuts, arcs, bar rects, rotations); no texture is rebuilt per
// frame. Only Frequency reacts to audio, and only to the band levels it is given.
#include "scene.hpp"

#include "animation.hpp"
#include "scene_internal.hpp"

#include <algorithm>
#include <cmath>

namespace tonearm {

using namespace scene_detail;
using namespace tokens;

namespace {

constexpr float kTau = 6.2831853f;

Color mixColor(const Color &a, const Color &b, float t)
{
	return a.mix(b, std::clamp(t, 0.0f, 1.0f));
}

// Sets the first free cut of every op from `from` on.
void addCut(std::vector<DrawOp> &out, size_t from, const HalfPlane &h)
{
	for (size_t i = from; i < out.size(); ++i) {
		DrawOp &op = out[i];
		if (op.kind != DrawOp::Kind::Image && op.kind != DrawOp::Kind::Video)
			continue;
		for (HalfPlane &c : op.cuts) {
			if (!c.enabled) {
				c = h;
				break;
			}
		}
	}
}

} // namespace

void Scene::updateCollection(float dt, const SceneInput &in)
{
	if (style_.composition != Composition::Frequency) {
		meter_.reset();
		spectrumActive_ = false;
		return;
	}
	SpectrumMeter::Settings ms;
	ms.sensitivity = style_.meterSensitivity;
	ms.smoothing = style_.meterSmoothing;
	ms.peaks = style_.meterPeaks;
	if (style_.reducedMotion) {
		// Calmer bars and no floating caps; the levels stay truthful.
		ms.smoothing = std::max(ms.smoothing, 0.8f);
		ms.peaks = false;
	}
	meter_.configure(ms);
	meter_.update(in.spectrum, dt);
	spectrumActive_ = in.spectrum.active;
}

void Scene::buildCollectionFrame(double t, std::vector<DrawOp> &out)
{
	const LayerSet &C = *cur_.layers;
	const LayerSet *P = prev_.layers.get();
	const Layout &L = C.layout;
	const float u = L.unit;
	const Composition comp = style_.composition;
	const double d = transitionKind_ == TransitionKind::Track ? duration(durTrack)
			 : transitionKind_ == TransitionKind::Artwork ? duration(durEmphasis)
								     : duration(durQuick);
	const float p = P ? phase(t, transitionStart_, 0, d) : 1.0f;
	const bool track = P && transitionKind_ == TransitionKind::Track;
	const bool calm = style_.reducedMotion;
	const float intensity = calm ? 0.0f : std::clamp(style_.motionIntensity, 0.0f, 2.0f);
	const float dimArt = 1.0f - 0.38f * dim_;
	const float dimText = 1.0f - 0.28f * dim_;
	const auto ch = [&] {
		struct {
			float artScaleFrom;
		} c{1.0f};
		switch (comp) {
		case Composition::Halo:
			c.artScaleFrom = 0.94f;
			break;
		case Composition::Frequency:
			c.artScaleFrom = 0.97f;
			break;
		case Composition::Chromatic:
			c.artScaleFrom = 0.96f;
			break;
		default:
			break;
		}
		return c;
	}();

	// --- Apex: a directional wipe along the card's angle family --------------
	// The incoming deck is revealed behind an edge parallel to the seam; the
	// outgoing deck is cut by the complementary plane, so nothing is ever drawn
	// twice. Reduced motion (or zero intensity) falls back to a crossfade.
	const bool wipe = comp == Composition::Apex && track && intensity > 0.0f && !L.cardShape.empty() && sameSurfaceGeometry(P->layout, L);
	HalfPlane wipeIn, wipeOut;
	float wipeE = 0.0f, wipeW = 0.0f;
	const float k = L.slant;
	const float nx = L.wipeNormal.x, ny = L.wipeNormal.y;
	const bool steepEdge = ny < nx; // horizontal cards: the edge leans like the seam
	if (wipe) {
		float lo = 1e9f, hi = -1e9f;
		for (const Vec2 &v : L.cardShape) {
			const float dd = nx * v.x + ny * v.y;
			lo = std::min(lo, dd);
			hi = std::max(hi, dd);
		}
		wipeE = easing::inOut(std::clamp((p - 0.03f) / 0.62f, 0.0f, 1.0f));
		wipeW = lo - 2.0f + (hi - lo + 4.0f) * wipeE;
		wipeIn = screenPlane({-nx, -ny, wipeW, true});
		wipeOut = screenPlane({nx, ny, -wipeW, true});
	}

	// --- Surfaces -------------------------------------------------------------
	if (P) {
		// Opaque underneath only when the incoming card has exactly the same shape (see buildFrame).
		const size_t a = out.size();
		emitImage(out, P->surface, wipe || sameSurfaceGeometry(P->layout, C.layout) ? 1.0f : 1.0f - easing::inOut(p), {});
		if (wipe)
			addCut(out, a, wipeOut);
	}
	{
		const size_t a = out.size();
		emitImage(out, C.surface, P && !wipe ? elementOpacityIn(kSurface, p) : 1.0f, {});
		if (wipe)
			addCut(out, a, wipeIn);
	}

	// --- Chromatic: palette sleeves fan out from behind the cover ------------
	auto sleeves = [&](const LayerSet &S, float opacity, float open) {
		for (int i = 0; i < S.layout.sleeveCount; ++i) {
			const LayerImage &li = S.sleeves[i];
			if (!li.valid())
				continue;
			const auto &sl = S.layout.sleeves[i];
			const float closed = 1.0f - open;
			const Vec2 shift{(S.layout.art.cx() - sl.rect.cx()) * 0.85f * closed, (S.layout.art.cy() - sl.rect.cy()) * 0.85f * closed};
			const size_t a = out.size();
			emitImage(out, li, opacity, shift);
			if (out.size() > a && closed > 0.0f) {
				DrawOp &op = out.back();
				op.rotation = -sl.angle * closed;
				op.rotationOrigin = {(sl.rect.cx() - li.dst.x) / std::max(1.0f, li.dst.w), (sl.rect.cy() - li.dst.y) / std::max(1.0f, li.dst.h)};
			}
		}
	};
	if (comp == Composition::Chromatic) {
		if (P) {
			const float closing = track && !calm ? easing::exit(std::clamp(p / 0.45f, 0.0f, 1.0f)) : 0.0f;
			sleeves(*P, elementOpacityOut(kArt, p) * dimArt, 1.0f - closing * std::min(1.0f, intensity));
		}
		const float opening = track && !calm ? easing::enter(std::clamp((p - 0.18f) / 0.7f, 0.0f, 1.0f)) : 1.0f;
		sleeves(C, (P ? elementOpacityIn(kArt, p) : 1.0f) * dimArt, 1.0f - (1.0f - opening) * std::min(1.0f, intensity));
	}

	// --- Artwork --------------------------------------------------------------
	const Vec2 riseIn = comp == Composition::Chromatic && track ? Vec2{0, 6.0f * u * intensity * (1.0f - easing::enter(p))} : Vec2{};
	if (P) {
		// Apex square keeps its whole cover in front of the seam.
		const bool behind = P->layout.seamBehindArt;
		const size_t a = out.size();
		if (behind)
			emitImage(out, P->seam, wipe ? 1.0f : elementOpacityOut(kArt, p), {});
		emitImage(out, P->art, (wipe ? 1.0f : elementOpacityOut(kArt, p)) * dimArt, {});
		if (!behind)
			emitImage(out, P->seam, wipe ? 1.0f : elementOpacityOut(kArt, p), {});
		if (wipe)
			addCut(out, a, wipeOut);
	}
	{
		float scale = 1.0f;
		if (track && ch.artScaleFrom < 1.0f && intensity > 0.0f) {
			const float from = 1.0f - (1.0f - ch.artScaleFrom) * intensity;
			scale = from + (1.0f - from) * easing::enter(std::clamp((p - 0.1f) / 0.75f, 0.0f, 1.0f));
		}
		const float inOpacity = P && !wipe ? elementOpacityIn(kArt, p) : 1.0f;
		const float artOpacity = inOpacity * dimArt;
		const size_t a = out.size();
		if (C.layout.seamBehindArt)
			emitImage(out, C.seam, inOpacity, {}); // light, never dimmed for pauses
		emitImage(out, C.art, artOpacity, riseIn, scale);
		if (videoMix_ > 0.0f) {
			const float mix = easing::inOut(videoMix_);
			emitVideo(out, C, inOpacity * mix, scale, riseIn);
			if (!out.empty() && out.back().kind == DrawOp::Kind::Video) {
				out.back().color = C.surfaceTone;
				out.back().color.a = 1.0f - dimArt;
			}
			const size_t before = out.size();
			emitImage(out, C.artOverlay, artOpacity * mix, riseIn, scale);
			if (out.size() > before)
				out.back().needsVideo = true;
		}
		// The seam is light, not print: it is never dimmed for pauses.
		if (!C.layout.seamBehindArt)
			emitImage(out, C.seam, inOpacity, {});
		if (wipe)
			addCut(out, a, wipeIn);
	}

	// --- Text -----------------------------------------------------------------
	auto textOut = [&](const LayerImage &li, int e) {
		const size_t a = out.size();
		emitText(out, li, t, prev_, (wipe ? 1.0f : elementOpacityOut(e, p)) * dimText, wipe ? Vec2{} : shiftOut(e, p));
		if (wipe)
			addCut(out, a, wipeOut);
	};
	auto textIn = [&](const LayerImage &li, int e) {
		Vec2 shift = P ? shiftIn(e, p) : Vec2{};
		float o = P ? elementOpacityIn(e, p) : 1.0f;
		if (wipe) {
			// Text rides in just behind the wipe edge.
			shift = {14.0f * u * intensity * (1.0f - wipeE), 0};
			o = 1.0f;
		}
		const size_t a = out.size();
		emitText(out, li, t, cur_, o * dimText, shift);
		if (wipe)
			addCut(out, a, wipeIn);
	};
	if (P && transitionKind_ != TransitionKind::Artwork) {
		textOut(P->title, kTitle);
		textOut(P->artist, kArtist);
		textOut(P->album, kAlbum);
		textOut(P->source, kSource);
	}
	textIn(C.title, kTitle);
	textIn(C.artist, kArtist);
	textIn(C.album, kAlbum);
	textIn(C.source, kSource);

	// --- Progress -------------------------------------------------------------
	const float frac = timelineKnown_ ? std::clamp(progressShown_, 0.0f, 1.0f) : 0.0f;
	Color accent = P ? P->accent.mix(C.accent, easing::inOut(p)) : C.accent;
	accent = accent.mix(Color{accent.r, accent.g, accent.b, accent.a * 0.45f}, dim_);
	const float showIn = P && !C.placeholder ? std::max(elementOpacityIn(kProgress, p), P->layout.progressVisible || P->layout.ringVisible ? 1.0f : 0.0f)
						 : 1.0f;
	const float po = gOpacity_ * showIn;
	auto rrect = [&](const Rect &r, float radius, Color c, float softness = 0.0f, float skew = 0.0f) -> DrawOp & {
		DrawOp op;
		op.kind = DrawOp::Kind::RoundRect;
		op.rect = transform(r);
		op.radius = radius * gScale_;
		op.color = c;
		op.softness = softness * gScale_;
		op.skew = skew;
		out.push_back(op);
		return out.back();
	};

	if (!C.placeholder && comp == Composition::Apex && L.progressVisible && L.segments > 0) {
		// Segmented elapsed strip: whole segments fill, the current one fills exactly.
		const int n = L.segments;
		const float gap = L.segmentGap;
		const float sw = (L.progress.w - gap * (n - 1)) / n;
		const float f = frac * n;
		Color track = C.trackColor;
		track.a *= po;
		if (frac > 0 && style_.progressGlow > 0 && !wipe) {
			Color g = accent;
			g.a *= 0.42f * style_.progressGlow * po * (1.0f - 0.6f * dim_);
			Rect gr = L.progress;
			gr.w = std::max(sw * 0.5f, L.progress.w * frac);
			rrect(gr, L.progress.h * 0.5f, g, 6.0f * u);
		}
		for (int i = 0; i < n; ++i) {
			const Rect seg{L.progress.x + i * (sw + gap), L.progress.y, sw, L.progress.h};
			// During the wipe, segments still ahead of the edge show the previous track.
			const bool ahead = wipe && nx * seg.cx() + ny * seg.cy() > wipeW;
			const float q = std::clamp((ahead ? progressAtSwap_ * n : f) - i, 0.0f, 1.0f);
			if (q < 1.0f)
				rrect(seg, L.progressRadius, track, 0.0f, k);
			if (q > 0.0f && sw * q >= 0.35f) {
				Color c = ahead ? P->accent : wipe ? C.accent : accent;
				c.a *= po;
				// A partial segment shares the left edge and slant of its slot.
				Rect fill = seg;
				fill.w = sw * q;
				rrect(fill, std::min(L.progressRadius, fill.w * 0.5f), c, 0.0f, k);
			}
		}
	}

	if (!C.placeholder && comp == Composition::Halo && L.ringVisible) {
		// Elapsed ring around the cover, clockwise from a start mark at 12 o'clock.
		const Rect cb{L.ringCenter.x, L.ringCenter.y, 0, 0};
		const Rect sc = transform(cb);
		const Vec2 c{sc.x, sc.y};
		const float r = L.ringRadius * gScale_, w = L.ringWidth * gScale_;
		auto arc = [&](float start, float sweep, Color col, float thick, float soft) {
			DrawOp op;
			op.kind = DrawOp::Kind::Arc;
			op.center = c;
			op.arcRadius = r;
			op.arcThickness = thick;
			op.arcStart = start;
			op.arcSweep = sweep;
			op.color = col;
			op.softness = soft;
			out.push_back(op);
		};
		// A layered orbit: a hairline track, the elapsed arc at full weight, and a bead.
		Color track = C.trackColor;
		track.a *= po * 1.15f;
		const float hair = std::max(1.0f * gScale_, w * 0.42f);
		arc(0.0f, kTau, track, hair, 0.0f);
		// Start mark: a short tick across the orbit at 12 o'clock, so an empty ring reads as a dial.
		{
			Color m = C.trackColor;
			m.a = std::min(1.0f, m.a * 2.2f) * po;
			const float tw = std::max(1.0f, 1.25f * u), th = L.ringWidth * 2.4f;
			rrect({L.ringCenter.x - tw * 0.5f, L.ringCenter.y - L.ringRadius - th * 0.5f, tw, th}, tw * 0.5f, m);
		}
		if (frac > 0.0f) {
			const float sweep = kTau * frac;
			if (style_.progressGlow > 0) {
				Color g = accent;
				g.a *= 0.45f * style_.progressGlow * po * (1.0f - 0.6f * dim_);
				arc(0.0f, sweep, g, w, 4.0f * u * gScale_);
			}
			Color f = accent;
			f.a *= po;
			arc(0.0f, sweep, f, w, 0.0f);
			// Head: a bead marking "now", with a small soft light around it.
			const float hr = std::max(L.ringWidth * 1.15f, 2.5f * u);
			const Vec2 hp{L.ringCenter.x + L.ringRadius * std::sin(sweep), L.ringCenter.y - L.ringRadius * std::cos(sweep)};
			Color halo = accent;
			halo.a *= 0.45f * po * (1.0f - 0.6f * dim_);
			rrect({hp.x - hr * 2.0f, hp.y - hr * 2.0f, hr * 4.0f, hr * 4.0f}, hr * 2.0f, halo, hr * 1.6f);
			Color hc = accent.mix(Color{1, 1, 1, accent.a}, 0.55f);
			hc.a *= po;
			rrect({hp.x - hr, hp.y - hr, hr * 2, hr * 2}, hr, hc);
		}
	}

	if (!C.placeholder && (comp == Composition::Frequency || comp == Composition::Chromatic) && L.progressVisible) {
		Color track = C.trackColor;
		track.a *= po;
		rrect(L.progress, L.progressRadius, track);
		if (frac > 0) {
			Rect fill = L.progress;
			fill.w = std::max(L.progress.h, L.progress.w * frac);
			if (style_.progressGlow > 0) {
				Color g = accent;
				g.a *= 0.5f * style_.progressGlow * po * (1.0f - 0.6f * dim_);
				rrect(fill, L.progressRadius, g, 6.0f * u);
			}
			Color f = accent;
			f.a *= po;
			rrect(fill, L.progressRadius, f);
		}
		if (comp == Composition::Chromatic && timelineKnown_) {
			// Playhead: a pale bead riding the line, lifted by a soft shadow.
			const float hr = std::max(L.progress.h * 1.7f, 4.0f * u);
			const float x = L.progress.x + L.progress.w * frac;
			const float y = L.progress.y + L.progress.h * 0.5f;
			Color sh{0, 0, 0, 0.35f * po};
			rrect({x - hr, y - hr + 1.5f * u, hr * 2, hr * 2}, hr, sh, 3.0f * u);
			Color hc = accent;
			hc.a *= po;
			rrect({x - hr, y - hr, hr * 2, hr * 2}, hr, hc);
		}
	}

	// --- Frequency: eight bands of the selected source ------------------------
	if (comp == Composition::Frequency && L.meterVisible && !C.placeholder) {
		const float mo = gOpacity_ * (P && !P->layout.meterVisible ? elementOpacityIn(kSurface, p) : 1.0f);
		const float mx = P ? easing::inOut(p) : 1.0f;
		const LayerSet &from = P ? *P : C;
		const Color low = mixColor(from.meterLow, C.meterLow, mx), high = mixColor(from.meterHigh, C.meterHigh, mx),
			    peakC = mixColor(from.meterPeak, C.meterPeak, mx);
		const bool led = style_.variant == 3; // design study: segmented LED levels
		for (int i = 0; i < L.meterBands && i < kSpectrumBands; ++i) {
			const Rect b = meterBandRect(L, i);
			const float lv = meter_.level(i);
			const float radius = std::min(1.5f * u, b.w * 0.5f);
			const float hb = lv * b.h;
			if (led && hb >= 0.75f) {
				const float seg = std::max(2.0f, std::round(3.0f * u)), sg = std::max(1.0f, std::round(1.0f * u));
				const int lit = static_cast<int>(std::ceil(hb / (seg + sg)));
				for (int k = 0; k < lit; ++k) {
					const float y1 = b.bottom() - k * (seg + sg);
					const float t = std::clamp((k * (seg + sg)) / std::max(1.0f, b.h), 0.0f, 1.0f);
					Color col = mixColor(low, high, t);
					col.a *= mo;
					rrect({b.x, y1 - seg, b.w, seg}, std::min(0.75f * u, seg * 0.5f), col);
				}
			} else if (hb >= 0.75f) {
				const Rect bar{b.x, b.bottom() - hb, b.w, hb};
				if (style_.glowStrength > 0) {
					Color g = high;
					g.a = 0.18f * lv * std::clamp(style_.glowStrength, 0.0f, 1.0f) * mo;
					rrect(bar, radius, g, 4.0f * u);
				}
				DrawOp &op = rrect(bar, std::min(radius, hb * 0.5f), low);
				op.color.a *= mo;
				op.gradient = true;
				op.color2 = mixColor(low, high, std::min(1.0f, 0.35f + lv));
				op.color2.a *= mo;
			}
			const float pa = meter_.peakAlpha(i);
			if (pa > 0.01f) {
				const float ph = std::max(1.5f, std::round(2.0f * u));
				const float py = b.bottom() - meter_.peak(i) * b.h - ph - std::max(1.0f, u);
				Color c = peakC;
				c.a *= pa * mo;
				rrect({b.x, std::max(b.y, py), b.w, ph}, std::min(radius, ph * 0.5f), c);
			}
		}
	}

	// --- Times ----------------------------------------------------------------
	if (times_.layerSerial == C.serial) {
		const float o = (track && !wipe ? elementOpacityIn(kTimes, p) : 1.0f) * dimText;
		const Vec2 s = P && !wipe ? shiftIn(kTimes, p) : Vec2{};
		const size_t a = out.size();
		emitImage(out, times_.elapsed, o, s);
		emitImage(out, times_.remaining, o, s);
		if (wipe)
			addCut(out, a, wipeIn);
	}

	// --- Apex: the wipe's leading edge, a bright line along the angle family ----
	if (wipe && steepEdge && wipeE > 0.0f && wipeE < 1.0f) {
		const float nlen = std::sqrt(1.0f + k * k);
		// The line lives only while it crosses the card, never past its ends.
		const float env = std::clamp(std::min((wipeE - 0.07f) / 0.12f, (0.93f - wipeE) / 0.12f), 0.0f, 1.0f);
		const Rect &cd = L.card;
		const float x = wipeW * nlen - k * cd.cy();
		const float lw = std::max(1.5f, 2.0f * u);
		const Rect line{x - lw * 0.5f, cd.y, lw, cd.h};
		Color g = C.accent;
		g.a = 0.55f * env * gOpacity_ * std::clamp(style_.glowStrength, 0.0f, 1.0f);
		rrect(line, lw * 0.5f, g, 7.0f * u, k);
		Color c = C.accent.mix(Color{1, 1, 1, 1}, 0.35f);
		c.a = env * gOpacity_;
		rrect(line, lw * 0.5f, c, 0.0f, k);
	}
}

} // namespace tonearm
