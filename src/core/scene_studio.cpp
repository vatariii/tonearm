// SPDX-License-Identifier: GPL-2.0-or-later
// Frames for the twenty studio presets. As in the rest of the scene, everything that
// moves is a GPU-side parameter: image offsets and scales, clips and cuts, rotations of
// cached textures, analytic rects and arcs. No texture is rebuilt per frame. Only
// Oscillo reacts to audio, and only to the waveform frame it is given.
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
constexpr float kPi = 3.14159265f;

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

float win(float p, float start, float len)
{
	return std::clamp((p - start) / std::max(1e-4f, len), 0.0f, 1.0f);
}

float smooth(float x)
{
	x = std::clamp(x, 0.0f, 1.0f);
	return x * x * (3.0f - 2.0f * x);
}

// Clockwise angle from 12 o'clock of a direction (screen coordinates, y down).
float angleOf(float x, float y)
{
	return std::atan2(x, -y);
}

} // namespace

// --- State ------------------------------------------------------------------

void Scene::updateStudio(double t, float dt, const SceneInput &in, bool resuming)
{
	const Composition comp = style_.composition;
	const bool playing = status_ == PlaybackStatus::Playing;
	const bool calm = style_.reducedMotion;
	if (!isStudio(comp)) {
		waveActive_ = false;
		waveLevel_ = 0;
		return;
	}
	const float fdt = std::min(dt, 0.05f);

	if (comp == Composition::Capsule) {
		// Opens for a new track and on resume, rests as a pill otherwise; pausing contracts it.
		if (playing && studioLastStatus_ == PlaybackStatus::Paused)
			capsuleOpenUntil_ = std::max(capsuleOpenUntil_, t + 2.5);
		const bool open = !calm && t < capsuleOpenUntil_ && status_ != PlaybackStatus::Paused;
		const float target = open ? 1.0f : 0.0f;
		if (calm || resuming) {
			capsuleM_ = target;
			capsuleV_ = 0;
		} else {
			// A critically damped spring: no overshoot, no linear ramp, settles in ~0.7 s.
			constexpr float w = 9.0f;
			const int n = std::max(1, static_cast<int>(std::ceil(fdt / 0.008f)));
			const float h = fdt / n;
			for (int i = 0; i < n; ++i) {
				capsuleV_ += (w * w * (target - capsuleM_) - 2.0f * w * capsuleV_) * h;
				capsuleM_ += capsuleV_ * h;
			}
			capsuleM_ = std::clamp(capsuleM_, 0.0f, 1.0f);
		}
		if (std::fabs(capsuleM_ - target) < 0.002f && std::fabs(capsuleV_) < 0.05f) {
			capsuleM_ = target;
			capsuleV_ = 0;
		}
	}
	studioLastStatus_ = status_;

	if (comp == Composition::Cassette || comp == Composition::Jewel) {
		const float want = playing && !calm ? 1.0f : 0.0f;
		float &spin = comp == Composition::Cassette ? reelSpin_ : discSpin_;
		spin = resuming ? want : approach(spin, want, fdt, 0.05f); // eases over about 150 ms
		if (want == 0.0f && spin < 0.01f)
			spin = 0;
		if (comp == Composition::Cassette && cur_.layers && spin > 0) {
			const Layout &L = cur_.layers->layout;
			const float f = timelineKnown_ ? std::clamp(progressShown_, 0.0f, 1.0f) : 0.5f;
			const float rL = lerp(L.packMax, L.packMin, f), rR = lerp(L.packMin, L.packMax, f);
			// Constant tape speed: each hub turns at v / r, the emptier reel faster.
			const float v = 1.6f * 0.5f * (L.packMin + L.packMax);
			reelAngle_[0] = std::fmod(reelAngle_[0] - spin * v / std::max(1.0f, rL) * fdt, kTau);
			reelAngle_[1] = std::fmod(reelAngle_[1] - spin * v / std::max(1.0f, rR) * fdt, kTau);
		}
		if (comp == Composition::Jewel)
			discAngle_ = std::fmod(discAngle_ + spin * 0.5f * fdt, kTau);
	}

	if (comp == Composition::Oscillo) {
		// The trace is held and refreshed at a bounded cadence, never every frame.
		const double period = calm ? 1.0 / 12.0 : 1.0 / 30.0;
		if (in.wave.active && in.wave.serial != wave_.serial && (t - waveAt_ >= period || resuming)) {
			wave_ = in.wave;
			waveAt_ = t;
		}
		waveActive_ = in.wave.active;
		const float want = in.wave.active ? 1.0f : 0.0f;
		waveLevel_ = resuming ? want : approach(waveLevel_, want, fdt, want > 0 ? 0.05f : 0.12f);
		if (want == 0.0f && waveLevel_ < 0.004f)
			waveLevel_ = 0;
	} else {
		waveActive_ = false;
		waveLevel_ = 0;
	}
}

bool Scene::studioAnimating() const
{
	switch (style_.composition) {
	case Composition::Capsule:
		return (capsuleM_ > 0.0f && capsuleM_ < 1.0f) || (capsuleM_ > 0.0f && lastT_ >= capsuleOpenUntil_) ||
		       (capsuleM_ < 1.0f && lastT_ < capsuleOpenUntil_ && !style_.reducedMotion);
	case Composition::Cassette:
		return reelSpin_ > 0;
	case Composition::Jewel:
		return discSpin_ > 0;
	case Composition::Oscillo:
		return waveActive_ || waveLevel_ > 0;
	default:
		return false;
	}
}

// --- Capsule ----------------------------------------------------------------

void Scene::buildCapsuleFrame(double t, std::vector<DrawOp> &out)
{
	const LayerSet &C = *cur_.layers;
	const LayerSet *P = prev_.layers.get();
	const Layout &L = C.layout;
	const float u = L.unit;
	const float p = P ? phase(t, transitionStart_, 0, transitionDuration()) : 1.0f;
	const float dimArt = 1.0f - 0.38f * dim_;
	const float dimText = 1.0f - 0.28f * dim_;
	const float m = capsuleM_; // already eased by the spring
	auto rrect = [&](const Rect &r, float radius, Color c, float softness = 0.0f) {
		DrawOp op;
		op.kind = DrawOp::Kind::RoundRect;
		op.rect = transform(r);
		op.radius = radius * gScale_;
		op.color = c;
		op.color.a *= gOpacity_;
		op.softness = softness * gScale_;
		out.push_back(op);
	};

	// Body: one shape morphing between the resting pill and the open island.
	const Rect body = lerp(L.pill, L.card, m);
	const float radius = std::min(lerp(L.pillRadius, L.cardRadius, m), std::min(body.w, body.h) * 0.5f);
	const float k = style_.shadowStrength;
	if (k > 0) {
		rrect(body.translated(0, 8 * u), radius, Color{0, 0, 0, 0.42f * k}, 16 * u);
		rrect(body.translated(0, 1 * u), radius, Color{0, 0, 0, 0.3f * k}, 2 * u);
	}
	Color bodyC = C.tones[0];
	bodyC.a = std::clamp(style_.surfaceOpacity, 0.0f, 1.0f);
	if (style_.borderOpacity > 0)
		rrect(body.inset(-std::max(1.0f, u)), radius + std::max(1.0f, u), Color{1, 1, 1, style_.borderOpacity * bodyC.a});
	rrect(body, radius, bodyC);

	const float island = smooth(win(m, 0.55f, 0.45f)); // open content
	const float rest = 1.0f - smooth(win(m, 0.0f, 0.4f)); // resting content
	const float inK = P ? elementOpacityIn(kArt, p) : 1.0f;
	const float outK = P ? elementOpacityOut(kArt, p) : 0.0f;

	// Artwork travels with the body between its two places.
	auto art = [&](const LayerSet &S, float opacity, bool video) {
		const Layout &SL = S.layout;
		if (!SL.artVisible)
			return;
		const Rect A = lerp(SL.pillArt.empty() ? SL.art : SL.pillArt, SL.art, m);
		const float big = smooth(win(m, 0.2f, 0.5f));
		if (S.parts[0].valid() && big < 1.0f) {
			const LayerImage &small = S.parts[0];
			const float sc = A.w / std::max(1.0f, small.box.w);
			emitImage(out, small, opacity * (1.0f - big), {A.cx() - small.box.cx(), A.cy() - small.box.cy()}, sc);
		}
		if (big > 0.0f) {
			const float sc = A.w / std::max(1.0f, SL.art.w);
			const Vec2 sh{A.cx() - SL.art.cx(), A.cy() - SL.art.cy()};
			emitImage(out, S.art, opacity * big, sh, sc);
			if (video && videoMix_ > 0.0f) {
				const float mix = easing::inOut(videoMix_);
				emitVideo(out, S, opacity / std::max(0.01f, dimArt) * big * mix, sc, sh);
				if (!out.empty() && out.back().kind == DrawOp::Kind::Video) {
					out.back().color = S.surfaceTone;
					out.back().color.a = 1.0f - dimArt;
				}
			}
		}
	};
	if (P)
		art(*P, outK * dimArt, false);
	art(C, inK * dimArt, true);

	// Text: the island's full stack, or the pill's own line(s).
	auto texts = [&](const LayerSet &S, const Deck &deck, bool in) {
		const float base = P ? (in ? elementOpacityIn(kTitle, p) : elementOpacityOut(kTitle, p)) : 1.0f;
		const Vec2 sh = P ? (in ? shiftIn(kTitle, p) : shiftOut(kTitle, p)) : Vec2{};
		if (island > 0.0f) {
			emitText(out, S.title, t, deck, base * island * dimText, sh);
			emitText(out, S.artist, t, deck, base * island * dimText, sh);
			emitText(out, S.album, t, deck, base * island * dimText, sh);
			emitText(out, S.source, t, deck, base * island * dimText, sh);
		}
		if (rest > 0.0f) {
			emitText(out, S.pillTitle, t, deck, base * rest * dimText, sh);
			emitText(out, S.pillArtist, t, deck, base * rest * dimText, sh);
		}
	};
	// While the body morphs, the island's text is clipped to it: nothing spills past the
	// edge of a shape that is still opening or closing.
	auto clipToBody = [&](size_t from) {
		if (m >= 0.999f)
			return;
		const Rect b = transform(body);
		for (size_t i = from; i < out.size(); ++i) {
			DrawOp &op = out[i];
			if (op.kind != DrawOp::Kind::Image)
				continue;
			if (!op.clip) {
				op.clip = true;
				op.clipRect = b;
				op.fadeLeft = op.fadeRight = 0;
			} else {
				const float x0 = std::max(op.clipRect.x, b.x), y0 = std::max(op.clipRect.y, b.y);
				const float x1 = std::min(op.clipRect.right(), b.right()), y1 = std::min(op.clipRect.bottom(), b.bottom());
				op.clipRect = {x0, y0, std::max(0.0f, x1 - x0), std::max(0.0f, y1 - y0)};
			}
		}
	};
	const size_t textFrom = out.size();
	if (P && transitionKind_ != TransitionKind::Artwork)
		texts(*P, prev_, false);
	texts(C, cur_, true);
	clipToBody(textFrom);

	if (C.placeholder)
		return;
	const float frac = timelineKnown_ ? std::clamp(progressShown_, 0.0f, 1.0f) : 0.0f;
	Color accent = P ? P->accent.mix(C.accent, easing::inOut(p)) : C.accent;
	accent = accent.mix(accent.withAlpha(accent.a * 0.45f), dim_);
	// Open: the island's bar.
	if (L.progressVisible && island > 0.0f) {
		rrect(L.progress, L.progressRadius, C.trackColor.withAlpha(C.trackColor.a * island));
		if (frac > 0) {
			Rect f = L.progress;
			f.w = std::max(L.progress.h, L.progress.w * frac);
			rrect(f, L.progressRadius, accent.withAlpha(accent.a * island));
		}
	}
	// Resting: a small ring bead at the pill's end.
	if (L.pillBeadRadius > 0 && rest > 0.0f) {
		const Rect c0 = transform(Rect{L.pillBead.x, L.pillBead.y, 0, 0});
		auto arc = [&](float sweep, Color col) {
			DrawOp op;
			op.kind = DrawOp::Kind::Arc;
			op.center = {c0.x, c0.y};
			op.arcRadius = L.pillBeadRadius * gScale_;
			op.arcThickness = std::max(1.5f, 2.2f * u) * gScale_;
			op.arcStart = 0;
			op.arcSweep = sweep;
			op.color = col;
			op.color.a *= gOpacity_ * rest;
			out.push_back(op);
		};
		arc(kTau, C.trackColor);
		if (frac > 0)
			arc(kTau * frac, accent);
	}
	if (times_.layerSerial == C.serial && island > 0.0f) {
		const float o = (P && transitionKind_ == TransitionKind::Track ? elementOpacityIn(kTimes, p) : 1.0f) * dimText * island;
		const size_t a = out.size();
		emitImage(out, times_.elapsed, o, {});
		emitImage(out, times_.remaining, o, {});
		clipToBody(a);
	}
}

// --- Everything else ----------------------------------------------------------

void Scene::buildStudioFrame(double t, std::vector<DrawOp> &out)
{
	const Composition comp = style_.composition;
	if (comp == Composition::Capsule) {
		buildCapsuleFrame(t, out);
		return;
	}
	const LayerSet &C = *cur_.layers;
	const LayerSet *P = prev_.layers.get();
	const Layout &L = C.layout;
	const float u = L.unit;
	const double d = transitionDuration();
	const float p = P ? phase(t, transitionStart_, 0, d) : 1.0f;
	const bool track = P && transitionKind_ == TransitionKind::Track;
	const bool calm = style_.reducedMotion;
	const float intensity = calm ? 0.0f : std::clamp(style_.motionIntensity, 0.0f, 2.0f);
	const float dimArt = 1.0f - 0.38f * dim_;
	const float dimText = 1.0f - 0.28f * dim_;
	const bool sameGeometry = P && sameSurfaceGeometry(P->layout, L);
	// Tracks from the same album keep their cover still; only the type changes.
	const bool sameAlbum = track && P->artworkHash != 0 && P->artworkHash == C.artworkHash;
	const float frac = timelineKnown_ ? std::clamp(progressShown_, 0.0f, 1.0f) : 0.0f;
	Color accent = P ? P->accent.mix(C.accent, easing::inOut(p)) : C.accent;
	accent = accent.mix(accent.withAlpha(accent.a * 0.45f), dim_);
	const float showIn = P && !C.placeholder ? std::max(elementOpacityIn(kProgress, p), P->layout.progressVisible ? 1.0f : 0.0f) : 1.0f;
	const float po = gOpacity_ * showIn;

	auto rrect = [&](const Rect &r, float radius, Color c, float softness = 0.0f) -> DrawOp & {
		DrawOp op;
		op.kind = DrawOp::Kind::RoundRect;
		op.rect = transform(r);
		op.radius = radius * gScale_;
		op.color = c;
		op.softness = softness * gScale_;
		out.push_back(op);
		return out.back();
	};
	auto arcOp = [&](Vec2 c, float r, float thick, float start, float sweep, Color col, float soft = 0.0f) {
		const Rect sc = transform(Rect{c.x, c.y, 0, 0});
		DrawOp op;
		op.kind = DrawOp::Kind::Arc;
		op.center = {sc.x, sc.y};
		op.arcRadius = r * gScale_;
		op.arcThickness = thick * gScale_;
		op.arcStart = start;
		op.arcSweep = sweep;
		op.color = col;
		op.softness = soft * gScale_;
		out.push_back(op);
	};
	// Rotates the last op about a point (canvas coordinates) within its destination.
	auto rotateLast = [&](size_t before, float angle, Vec2 pivot, const LayerImage &li) {
		if (out.size() <= before)
			return;
		DrawOp &op = out.back();
		op.rotation = angle;
		op.rotationOrigin = {(pivot.x - li.dst.x) / std::max(1.0f, li.dst.w), (pivot.y - li.dst.y) / std::max(1.0f, li.dst.h)};
	};

	// --- Wipes: Duotone's fields on an album change, Broadcast's plate on every track --
	bool wipe = false;
	HalfPlane wipeIn, wipeOut;
	float wipeE = 0.0f;
	if (P && sameGeometry && intensity > 0.0f &&
	    ((comp == Composition::Duotone && track && !sameAlbum) || (comp == Composition::Broadcast && track))) {
		wipe = true;
		wipeE = easing::inOut(win(p, 0.02f, 0.6f));
		const bool across = comp == Composition::Broadcast || L.splitVertical;
		const Rect &c = L.card;
		if (across) {
			const float x = c.x - 2.0f + (c.w + 4.0f) * wipeE;
			wipeIn = screenPlane({-1, 0, x, true});
			wipeOut = screenPlane({1, 0, -x, true});
		} else {
			const float y = c.y - 2.0f + (c.h + 4.0f) * wipeE;
			wipeIn = screenPlane({0, -1, y, true});
			wipeOut = screenPlane({0, 1, -y, true});
		}
	}
	auto cut = [&](size_t from, bool in) {
		if (wipe)
			addCut(out, from, in ? wipeIn : wipeOut);
	};

	// Cinema fades through its own dark: the outgoing frame is gone before the new one rises.
	const bool fadeThrough = comp == Composition::Cinema && track && !sameAlbum;
	auto artIn = [&]() {
		if (!P)
			return 1.0f;
		if (fadeThrough)
			return easing::enter(win(p, 0.45f, 0.5f));
		return elementOpacityIn(kArt, p);
	};
	auto artOut = [&]() {
		if (fadeThrough)
			return 1.0f - easing::exit(win(p, 0.0f, 0.42f));
		return elementOpacityOut(kArt, p);
	};

	// --- Cassette: the window's back and the tape packs, beneath the shell ------------
	if (comp == Composition::Cassette && !L.feature.empty() && L.hubRadius > 0) {
		const Rect &w = L.feature;
		rrect(w, std::min(w.h * 0.32f, 8 * u), C.tones[1].withAlpha(gOpacity_));
		const float f = timelineKnown_ ? frac : 0.5f;
		const float r[2] = {lerp(L.packMax, L.packMin, f), lerp(L.packMin, L.packMax, f)};
		for (int i = 0; i < 2; ++i) {
			const Vec2 h = L.hubs[i];
			Color edge = C.tones[0].mix(Color{1, 1, 1, 1}, 0.12f);
			edge.a = gOpacity_;
			rrect({h.x - r[i], h.y - r[i], r[i] * 2, r[i] * 2}, r[i], edge);
			Color pack = C.tones[0];
			pack.a = gOpacity_;
			const float ri = std::max(L.hubRadius, r[i] - std::max(0.75f, 0.75f * u));
			rrect({h.x - ri, h.y - ri, ri * 2, ri * 2}, ri, pack);
		}
		// The tape span: leaving each pack at its foot and running across the window floor.
		const float lw = std::max(1.0f, 1.25f * u);
		const float ty = std::min(w.bottom() - lw - std::max(1.0f, u), std::max(L.hubs[0].y + r[0], L.hubs[1].y + r[1]));
		Color tape = C.tones[0].mix(Color{0, 0, 0, 1}, 0.25f);
		tape.a = gOpacity_;
		rrect({w.x, ty, w.w, lw}, 0, tape);
	}

	// Parallax depth: plate, shadow, text plane and cover move by different amounts.
	const float parallaxQ = P && comp == Composition::Parallax && track && !calm ? easing::standard(phase(t, transitionStart_, 0, duration(420.0))) : 1.0f;
	auto depth = [&](float px, bool in) -> Vec2 {
		if (comp != Composition::Parallax || !track || calm)
			return {};
		const float k = px * u * intensity;
		return in ? Vec2{k * (1.0f - parallaxQ), 0} : Vec2{-k * parallaxQ, 0};
	};
	// --- Surfaces ------------------------------------------------------------------
	if (P) {
		const size_t a = out.size();
		emitImage(out, P->surface, wipe || sameGeometry ? 1.0f : 1.0f - easing::inOut(p), depth(3, false));
		cut(a, false);
	}
	{
		const size_t a = out.size();
		emitImage(out, C.surface, P && !wipe ? elementOpacityIn(kSurface, p) : 1.0f, depth(3, true));
		cut(a, true);
	}

	// Radio: the display dims through a track change.
	if (comp == Composition::Radio && track && !L.feature.empty()) {
		const float k = std::sin(kPi * std::clamp(p / 0.8f, 0.0f, 1.0f)) * 0.55f * std::min(1.0f, intensity + (calm ? 0.6f : 0.0f));
		if (k > 0.004f)
			rrect(L.feature, std::max(2.0f, 3 * u), Color{0, 0, 0, k * gOpacity_});
	}

	// --- Parts beneath the cover ------------------------------------------------------
	if (comp == Composition::Parallax) {
		// Back to front: plate (surface, 3), cast shadow (7), text plane (5) and, later,
		// the cover (11) and its type (6). Offsets exist only inside the transition.
		if (P) {
			if (!sameAlbum)
				emitImage(out, P->parts[0], artOut() * dimArt, depth(7, false));
			emitImage(out, P->parts[1], elementOpacityOut(kTitle, p), depth(5, false));
		}
		emitImage(out, C.parts[0], (P && !sameAlbum ? artIn() : 1.0f) * dimArt, depth(7, true));
		emitImage(out, C.parts[1], P ? std::max(elementOpacityIn(kSurface, p), sameGeometry ? 1.0f : 0.0f) : 1.0f, depth(5, true));
	}

	// Jewel: the disc turns behind the case; on an album change it slides home and out again.
	if (comp == Composition::Jewel) {
		auto disc = [&](const LayerSet &S, float opacity, float tuck) {
			if (!S.parts[0].valid())
				return;
			const Layout &SL = S.layout;
			const Vec2 sh{(SL.feature2.cx() - SL.feature.cx()) * tuck, (SL.feature2.cy() - SL.feature.cy()) * tuck};
			const size_t a = out.size();
			emitImage(out, S.parts[0], opacity, sh);
			rotateLast(a, discAngle_, {SL.feature.cx() + sh.x, SL.feature.cy() + sh.y}, S.parts[0]);
			if (out.size() > a) {
				// The pivot is the disc's own center, which moved with it.
				out.back().rotationOrigin = {0.5f, 0.5f};
			}
			emitImage(out, S.parts[1], opacity, sh);
		};
		const bool swap = track && !sameAlbum && !calm;
		if (P && swap)
			disc(*P, 1.0f - easing::exit(win(p, 0.3f, 0.2f)), easing::inOut(win(p, 0.0f, 0.42f)) * 0.92f);
		disc(C, P && swap ? easing::enter(win(p, 0.45f, 0.15f)) : 1.0f, P && swap ? 0.92f * (1.0f - easing::enter(win(p, 0.45f, 0.5f))) : 0.0f);
		if (P && !sameGeometry)
			emitImage(out, P->parts[2], artOut(), {});
		emitImage(out, C.parts[2], P && !sameGeometry ? artIn() : 1.0f, {});
	}

	// --- Artwork ------------------------------------------------------------------------
	float artScale = 1.0f;
	Vec2 artShift{};
	if (track && !sameAlbum && intensity > 0.0f) {
		const float q = easing::enter(win(p, 0.1f, 0.75f));
		switch (comp) {
		case Composition::Mosaic:
		case Composition::Aura:
		case Composition::Oscillo:
		case Composition::Cutout: {
			const float from = comp == Composition::Aura ? 0.95f : comp == Composition::Oscillo ? 0.97f : 0.96f;
			const float f = 1.0f - (1.0f - from) * intensity;
			artScale = f + (1.0f - f) * q;
			break;
		}
		case Composition::Column:
			artShift = {0, 10.0f * u * intensity * (1.0f - q)}; // rises against the type
			break;
		case Composition::Cinema:
			artScale = 1.0f + 0.015f * intensity * (1.0f - easing::standard(win(p, 0.45f, 0.55f)));
			break;
		case Composition::Cassette:
		case Composition::Ticket:
		case Composition::Index:
			artShift = {0, 4.0f * u * intensity * (1.0f - q)};
			break;
		default:
			break;
		}
	}
	if (comp == Composition::Parallax)
		artShift = depth(11, true);
	if (P) {
		const size_t a = out.size();
		// Same album: the outgoing cover stays opaque underneath an identical one.
		emitImage(out, P->art, (wipe || sameAlbum ? 1.0f : artOut()) * dimArt, comp == Composition::Parallax ? depth(11, false) : Vec2{});
		cut(a, false);
	}
	{
		const float inOpacity = P && !wipe && !sameAlbum ? artIn() : 1.0f;
		const float artOpacity = inOpacity * dimArt;
		const size_t a = out.size();
		emitImage(out, C.art, artOpacity, artShift, artScale);
		if (videoMix_ > 0.0f) {
			const float mix = easing::inOut(videoMix_);
			emitVideo(out, C, inOpacity * mix, artScale, artShift);
			if (!out.empty() && out.back().kind == DrawOp::Kind::Video) {
				out.back().color = C.surfaceTone;
				out.back().color.a = 1.0f - dimArt;
			}
			const size_t before = out.size();
			emitImage(out, C.artOverlay, artOpacity * mix, artShift, artScale);
			if (out.size() > before)
				out.back().needsVideo = true;
		}
		cut(a, true);
	}

	// --- Parts above the cover ----------------------------------------------------------
	if (comp == Composition::Cassette && C.parts[0].valid()) {
		for (int i = 0; i < 2; ++i) {
			const Vec2 sh{L.hubs[i].x - L.hubs[0].x, L.hubs[i].y - L.hubs[0].y};
			const size_t a = out.size();
			emitImage(out, C.parts[0], 1.0f, sh);
			if (out.size() > a) {
				out.back().rotation = calm ? 0.0f : reelAngle_[i];
				out.back().rotationOrigin = {0.5f, 0.5f};
			}
		}
	}

	// Index: the stripe draws down beside the new record.
	if (comp == Composition::Index && !L.feature.empty() && !C.placeholder) {
		if (P && !P->layout.feature.empty() && track)
			rrect(P->layout.feature, 0, P->accent.withAlpha(gOpacity_ * (1.0f - easing::exit(win(p, 0.0f, 0.3f)))));
		const float g = track && !calm ? easing::enter(win(p, 0.2f, 0.5f)) : 1.0f;
		if (g > 0.0f) {
			Rect s = L.feature;
			s.h = std::max(1.0f, s.h * g);
			rrect(s, 0, accent.withAlpha(accent.a * gOpacity_));
		}
	}

	// Column: one continuous seam between the fields.
	if (comp == Composition::Column && L.split > 0) {
		// Side by side the seam is a quiet hairline; stacked it is the spine's lit edge.
		const bool side = style_.layout == LayoutMode::CompactHorizontal || style_.layout == LayoutMode::ExpandedHorizontal;
		const float w = side ? std::max(1.0f, std::round(u)) : std::max(1.5f, std::round(2 * u));
		const Rect &c = L.card;
		const float g = track && !calm ? easing::inOut(win(p, 0.15f, 0.6f)) : 1.0f;
		const float h = c.h * (0.25f + 0.75f * g);
		rrect({L.split - w * 0.5f, c.cy() - h * 0.5f, w, h}, 0, accent.withAlpha(accent.a * gOpacity_ * (side ? 0.5f : 0.95f)));
	}

	// Terminal: the status prompt - a block while playing, two bars when paused.
	if (comp == Composition::Terminal && !L.feature.empty() && !C.placeholder) {
		const Rect &g = L.feature;
		Color c = C.tones[0];
		c.a *= gOpacity_ * (P ? std::max(0.0f, elementOpacityIn(kTitle, p)) : 1.0f);
		if (status_ == PlaybackStatus::Paused) {
			const float bw = std::max(1.0f, std::round(g.w * 0.36f));
			rrect({g.x, g.y, bw, g.h}, 0, c);
			rrect({g.right() - bw, g.y, bw, g.h}, 0, c);
		} else {
			if (status_ != PlaybackStatus::Playing)
				c.a *= 0.5f;
			rrect(g, 0, c);
		}
	}

	// Kinetic: the accent block under the artist name, fitted to the name on screen.
	auto kineticBlock = [&](const LayerSet &S, float extent) {
		const Layout &SL = S.layout;
		if (SL.feature.empty() || !S.artist.valid() || extent <= 0.0f)
			return;
		const float pad = S.artist.box.x - SL.feature.x;
		const float full = std::min(SL.feature.w, S.artist.naturalWidth + pad * 2.0f);
		Rect b = SL.feature;
		b.w = std::max(2.0f, full * extent);
		Color c = S.tones[0];
		c.a *= gOpacity_ * dimText;
		rrect(b, 0, c);
	};
	if (comp == Composition::Kinetic && !C.placeholder) {
		if (P && track)
			kineticBlock(*P, 1.0f - easing::exit(win(p, 0.0f, 0.3f)));
		kineticBlock(C, track && !calm ? easing::enter(win(p, 0.2f, 0.45f)) : (P && track ? elementOpacityIn(kArtist, p) : 1.0f));
	}

	// --- Text -----------------------------------------------------------------------
	// Per element: the generic choreography, then each preset's own reveal.
	auto reveal = [&](size_t a, const LayerImage &li, float q, bool soft) {
		// Masks the text from its left edge to a growing width.
		for (size_t i = a; i < out.size(); ++i) {
			DrawOp &op = out[i];
			const Rect box = transform(Rect{li.box.x, li.dst.y, li.box.w, li.dst.h});
			const float w = (li.box.w + 24 * u) * q;
			const Rect clip{box.x - 4 * u, box.y, std::min(op.clip ? op.clipRect.right() : box.right() + 24 * u, box.x + w) - box.x + 4 * u, box.h};
			op.clip = true;
			op.clipRect = clip;
			if (soft)
				op.fadeRight = std::max(op.fadeRight, 14.0f * u * gScale_ * (q < 1.0f ? 1.0f : 0.0f));
		}
	};
	auto textOut = [&](const LayerImage &li, int e) {
		const size_t a = out.size();
		Vec2 sh = wipe ? Vec2{} : shiftOut(e, p);
		float o = wipe ? 1.0f : elementOpacityOut(e, p);
		if (fadeThrough)
			o = 1.0f - easing::exit(win(p, 0.0f, 0.38f));
		if (comp == Composition::Parallax)
			sh = depth(6, false);
		if (comp == Composition::Kinetic && e == kTitle && !calm) {
			// The title leaves upward through its own line.
			sh = {0, -li.box.h * easing::exit(win(p, 0.0f, 0.32f)) * std::min(1.0f, intensity)};
			o = 1.0f;
		}
		emitText(out, li, t, prev_, o * dimText, sh);
		if (comp == Composition::Kinetic && e == kTitle && !calm)
			for (size_t i = a; i < out.size(); ++i) {
				out[i].clip = true;
				out[i].clipRect = transform(Rect{li.box.x - 8 * u, li.box.y - 2 * u, li.box.w + 16 * u, li.box.h + 4 * u});
			}
		cut(a, false);
	};
	auto textIn = [&](const LayerImage &li, int e) {
		Vec2 sh = P ? shiftIn(e, p) : Vec2{};
		float o = P ? elementOpacityIn(e, p) : 1.0f;
		if (fadeThrough) {
			o = easing::enter(win(p, 0.5f + 0.05f * (e == kTitle ? 0 : 1), 0.45f));
			sh = {0, 4.0f * u * intensity * (1.0f - o)};
		}
		if (wipe) {
			// Type follows the plate a beat later, element by element.
			const float lag = 0.06f * (e == kTitle ? 0 : e == kArtist ? 1 : 2);
			const float q = easing::enter(win(p, 0.18f + lag, 0.5f));
			sh = {12.0f * u * intensity * (1.0f - q), 0};
			o = q;
		}
		if (comp == Composition::Parallax)
			sh = depth(6, true);
		const size_t a = out.size();
		const bool kinetic = comp == Composition::Kinetic && e == kTitle && P && track && !calm;
		if (kinetic) {
			const float q = easing::enter(win(p, 0.18f, 0.55f));
			sh = {0, li.box.h * 1.05f * (1.0f - q) * std::min(1.0f, intensity)};
			o = 1.0f;
		}
		emitText(out, li, t, cur_, o * dimText, sh);
		if (kinetic)
			for (size_t i = a; i < out.size(); ++i) {
				out[i].clip = true;
				out[i].clipRect = transform(Rect{li.box.x - 8 * u, li.box.y - 2 * u, li.box.w + 16 * u, li.box.h + 4 * u});
			}
		if (P && track && !calm && li.valid() && !li.overflow) {
			if (comp == Composition::Terminal && e == kTitle) {
				// A typed-in line: the clip advances in whole character steps over ~240 ms.
				const float q = win(p, 0.22f, static_cast<float>(0.24 / std::max(0.05, d)));
				const int steps = std::max(6, static_cast<int>(li.naturalWidth / std::max(1.0f, li.emPx * 0.6f)));
				reveal(a, li, std::floor(q * steps) / steps, false);
			} else if (comp == Composition::Paper) {
				// Ink set line by line behind a soft edge.
				const float lag = 0.08f * (e == kTitle ? 0 : e == kArtist ? 1 : 2);
				reveal(a, li, easing::inOut(win(p, 0.24f + lag, 0.5f)), true);
			}
		}
		cut(a, true);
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

	// --- Progress -------------------------------------------------------------------
	if (!C.placeholder && L.progressVisible) {
		Color trackC = C.trackColor;
		trackC.a *= po;
		Color fillC = accent;
		fillC.a *= po;
		auto glowBar = [&](const Rect &r, float radius) {
			if (style_.progressGlow <= 0)
				return;
			Color g = accent;
			g.a *= 0.45f * style_.progressGlow * po * (1.0f - 0.6f * dim_);
			rrect(r, radius, g, 6.0f * u);
		};
		switch (comp) {
		case Composition::Terminal: {
			// Character cells: whole cells fill, the current one fills exactly.
			const int n = std::max(1, L.segments);
			const float gap = L.segmentGap;
			const float sw = (L.progress.w - gap * (n - 1)) / n;
			const float f = frac * n;
			for (int i = 0; i < n; ++i) {
				const Rect seg{L.progress.x + i * (sw + gap), L.progress.y, sw, L.progress.h};
				const float q = std::clamp(f - i, 0.0f, 1.0f);
				if (q < 1.0f)
					rrect(seg, 0, trackC);
				if (q > 0.0f && sw * q >= 0.5f) {
					Rect fl = seg;
					fl.w = sw * q;
					rrect(fl, 0, fillC);
				}
			}
			break;
		}
		case Composition::Radio: {
			// The needle rides the dial at the true elapsed fraction.
			const Rect &lane = L.feature2;
			const float x = L.progress.x + L.progress.w * frac;
			const float nw = std::max(1.5f, std::round(2 * u));
			const Rect needle{x - nw * 0.5f, lane.y + 4 * u, nw, std::max(4.0f, L.progress.bottom() + 3 * u - lane.y - 4 * u)};
			Color nc = C.tones[0];
			nc.a *= po * (timelineKnown_ ? 1.0f : 0.5f);
			Color glow = C.accent;
			glow.a = nc.a * 0.75f * (1.0f - 0.6f * dim_);
			rrect(needle.inset(-nw * 0.5f, 0), nw, glow, 7.0f * u);
			rrect(needle, nw * 0.5f, nc);
			break;
		}
		case Composition::Metro: {
			// The route: remaining line, traveled line up to the playhead, stations.
			if (L.route.size() < 2)
				break;
			const float lw = L.progress.h > 0 ? std::min(L.progress.h, std::max(2.0f, std::round(style_.progressHeight * u))) : 2 * u;
			const float len = routeLength(L);
			const float r = L.routeCorner;
			auto drawUpTo = [&](float upTo, Color col) {
				float done = 0.0f;
				const size_t n = L.route.size();
				for (size_t i = 1; i < n && done < upTo; ++i) {
					const Vec2 a = L.route[i - 1], b = L.route[i];
					const float legLen = std::hypot(b.x - a.x, b.y - a.y);
					const float dx = legLen > 0 ? (b.x - a.x) / legLen : 0, dy = legLen > 0 ? (b.y - a.y) / legLen : 0;
					const float s0 = i > 1 ? r : 0.0f, s1 = i + 1 < n ? r : 0.0f;
					const float straight = std::max(0.0f, legLen - s0 - s1);
					const float take = std::min(straight, upTo - done);
					if (take > 0) {
						const Vec2 p0{a.x + dx * s0, a.y + dy * s0}, p1{p0.x + dx * take, p0.y + dy * take};
						const Rect seg{std::min(p0.x, p1.x) - lw * 0.5f, std::min(p0.y, p1.y) - lw * 0.5f, std::fabs(p1.x - p0.x) + lw, std::fabs(p1.y - p0.y) + lw};
						rrect(seg, lw * 0.5f, col);
					}
					done += straight;
					if (i + 1 >= n || done >= upTo)
						break;
					// Quarter turn to the next leg.
					const Vec2 c2 = L.route[i + 1];
					const float l2 = std::hypot(c2.x - b.x, c2.y - b.y);
					const float ex = l2 > 0 ? (c2.x - b.x) / l2 : 0, ey = l2 > 0 ? (c2.y - b.y) / l2 : 0;
					const Vec2 cen{b.x - dx * r + ex * r, b.y - dy * r + ey * r};
					const float a0 = angleOf(-ex, -ey), a1 = angleOf(dx, dy);
					float sweep = a1 - a0;
					while (sweep > kPi)
						sweep -= kTau;
					while (sweep < -kPi)
						sweep += kTau;
					const float arcLen = 0.5f * kPi * r;
					const float q = std::clamp((upTo - done) / std::max(0.01f, arcLen), 0.0f, 1.0f);
					if (q > 0.0f) {
						const float sw = sweep * q;
						if (sw >= 0)
							arcOp(cen, r, lw, a0, sw, col);
						else
							arcOp(cen, r, lw, a0 + sw, -sw, col);
					}
					done += arcLen;
				}
			};
			Color rem = C.tones[1];
			rem.a *= po;
			drawUpTo(len + 1.0f, rem);
			Color line = C.tones[0].mix(P ? P->tones[0] : C.tones[0], P ? 1.0f - easing::inOut(p) : 0.0f);
			line = line.mix(line.withAlpha(line.a * 0.55f), dim_);
			line.a *= po;
			if (frac > 0.0f)
				drawUpTo(len * frac, line);
			// Stations: terminals and quarter stops.
			Color st = C.tones[2];
			st.a *= po;
			for (int i = 0; i <= 4; ++i) {
				const Vec2 q = routePoint(L, i / 4.0f);
				const bool terminal = i == 0 || i == 4;
				const float rr = terminal ? lw * 1.45f : lw * 0.62f;
				if (terminal) {
					Color ring = i == 0 || frac >= 1.0f ? line : rem;
					ring.a = po;
					rrect({q.x - rr - lw * 0.45f, q.y - rr - lw * 0.45f, (rr + lw * 0.45f) * 2, (rr + lw * 0.45f) * 2}, rr + lw * 0.45f, i == 0 || frac >= 1.0f ? line : Color{0.1f, 0.1f, 0.11f, 0.4f * po});
				}
				rrect({q.x - rr, q.y - rr, rr * 2, rr * 2}, rr, st);
			}
			if (timelineKnown_) {
				// The train: a ringed playhead at the exact fraction.
				const Vec2 h = routePoint(L, frac);
				const float hr = lw * 1.8f;
				Color sh{0, 0, 0, 0.22f * po};
				rrect({h.x - hr, h.y - hr + 1.2f * u, hr * 2, hr * 2}, hr, sh, 2.0f * u);
				rrect({h.x - hr, h.y - hr, hr * 2, hr * 2}, hr, line);
				const float ir = hr * 0.48f;
				rrect({h.x - ir, h.y - ir, ir * 2, ir * 2}, ir, st);
			}
			break;
		}
		default: {
			if (comp == Composition::Cutout) {
				// A dark under-stroke so the rail holds over any scene.
				Color us = C.tones[0];
				us.a *= po;
				rrect(L.progress.inset(-1.5f * u), L.progressRadius + 1.5f * u, us, 2.0f * u);
			}
			const size_t a = out.size();
			rrect(L.progress, L.progressRadius, trackC);
			if (frac > 0) {
				Rect fill = L.progress;
				if (L.progressVertical) {
					const float h = std::max(L.progress.w, L.progress.h * frac);
					fill = {L.progress.x, L.progress.bottom() - h, L.progress.w, h};
				} else {
					fill.w = std::max(L.progress.h, L.progress.w * frac);
				}
				glowBar(fill, L.progressRadius);
				rrect(fill, L.progressRadius, fillC);
			}
			(void)a;
			break;
		}
		}
	}

	// --- Oscillo: the source's waveform inside the scope --------------------------------
	if (comp == Composition::Oscillo && !L.feature.empty()) {
		const Rect &sc = L.feature;
		const float mid = sc.cy();
		const float amp = sc.h * 0.42f * waveLevel_;
		const float lw = std::max(1.25f, 1.6f * u);
		const float gain = std::clamp(style_.meterSensitivity, 0.25f, 4.0f);
		// A bright phosphor core: the accent lifted toward white.
		Color trace = C.tones[0].mix(Color{1, 1, 1, C.tones[0].a}, 0.3f);
		trace.a *= gOpacity_ * (1.0f - 0.35f * dim_);
		if (amp < 0.25f || !wave_.active) {
			Color flat = trace;
			flat.a *= 0.55f;
			rrect({sc.x + 3 * u, mid - lw * 0.5f, sc.w - 6 * u, lw}, lw * 0.5f, flat);
		} else {
			const float inner = sc.w - 6 * u;
			const float cw = inner / kWaveColumns;
			auto y = [&](float v) { return mid - std::clamp(v * gain, -1.0f, 1.0f) * amp; };
			// A soft glow from merged columns, then the crisp trace.
			if (style_.glowStrength > 0) {
				Color g = C.tones[0];
				g.a *= gOpacity_ * (1.0f - 0.35f * dim_) * 0.42f * std::clamp(style_.glowStrength, 0.0f, 1.0f);
				for (int c = 0; c < kWaveColumns; c += 4) {
					float lo = 1, hi = -1;
					for (int k = c; k < c + 4 && k < kWaveColumns; ++k) {
						lo = std::min(lo, wave_.lo[k]);
						hi = std::max(hi, wave_.hi[k]);
					}
					const float y0 = y(hi), y1 = y(lo);
					rrect({sc.x + 3 * u + c * cw, y0 - lw, cw * 4, std::max(lw, y1 - y0) + lw * 2}, lw, g, 5.0f * u);
				}
			}
			float prevLo = wave_.lo[0], prevHi = wave_.hi[0];
			for (int c = 0; c < kWaveColumns; ++c) {
				// Join neighbours so a steep edge reads as one stroke, not dots.
				const float lo = std::min(wave_.lo[c], prevHi), hi = std::max(wave_.hi[c], prevLo);
				prevLo = wave_.lo[c];
				prevHi = wave_.hi[c];
				const float y0 = y(hi), y1 = y(lo);
				rrect({sc.x + 3 * u + c * cw, y0 - lw * 0.5f, std::max(cw, lw * 0.75f), std::max(lw, y1 - y0 + lw)}, lw * 0.4f, trace);
			}
		}
	}

	// --- Times ------------------------------------------------------------------------
	if (times_.layerSerial == C.serial) {
		float o = (track && !wipe ? elementOpacityIn(kTimes, p) : 1.0f) * dimText;
		if (fadeThrough)
			o = easing::enter(win(p, 0.6f, 0.4f)) * dimText;
		const Vec2 s = P && !wipe && comp != Composition::Parallax ? shiftIn(kTimes, p) : depth(6, true);
		const size_t a = out.size();
		emitImage(out, times_.elapsed, o, s);
		emitImage(out, times_.remaining, o, s);
		cut(a, true);
	}
}

} // namespace tonearm
