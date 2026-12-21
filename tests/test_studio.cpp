// SPDX-License-Identifier: GPL-2.0-or-later
// The twenty studio presets: registration, layout sanity in every mode, frames that stay
// finite and raster-free through playback and track changes, Metro's route math, the
// Oscillo waveform builder and the per-preset motion state. Covers are synthetic.
#include "check.hpp"
#include "rig.hpp"

#include "core/layout.hpp"
#include "core/raster.hpp"
#include "support.hpp"
#include "core/waveform.hpp"

#include <cmath>
#include <string>
#include <vector>

using namespace tonearm;

namespace {

const char *kStudio[] = {"capsule", "mosaic",   "aura",   "gallery", "index",  "column",   "cassette",
			 "jewel",   "radio",    "terminal", "broadcast", "metro", "paper",  "kinetic",
			 "oscillo", "duotone",  "parallax", "cutout", "cinema",  "ticket"};
const LayoutMode kModes[] = {LayoutMode::CompactHorizontal, LayoutMode::ExpandedHorizontal, LayoutMode::Square,
			     LayoutMode::Vertical};

LayoutContent full()
{
	LayoutContent c;
	c.hasArtwork = c.hasAlbum = c.hasArtist = c.hasTimeline = true;
	return c;
}

bool finite(const Rect &r)
{
	return std::isfinite(r.x) && std::isfinite(r.y) && std::isfinite(r.w) && std::isfinite(r.h) && r.w >= 0 && r.h >= 0;
}

bool within(const Rect &inner, float W, float H, float eps = 0.5f)
{
	return inner.x >= -eps && inner.y >= -eps && inner.right() <= W + eps && inner.bottom() <= H + eps;
}

bool overlaps(const Rect &a, const Rect &b)
{
	return a.x < b.right() - 0.5f && b.x < a.right() - 0.5f && a.y < b.bottom() - 0.5f && b.y < a.bottom() - 0.5f;
}

bool opsFinite(const std::vector<DrawOp> &ops)
{
	for (const DrawOp &op : ops) {
		if (!std::isfinite(op.opacity) || !std::isfinite(op.color.a) || !std::isfinite(op.rotation))
			return false;
		if (op.kind == DrawOp::Kind::Image && !finite(op.dst))
			return false;
		if (op.kind == DrawOp::Kind::RoundRect && !finite(op.rect))
			return false;
		if (op.kind == DrawOp::Kind::Arc && (!std::isfinite(op.arcSweep) || !std::isfinite(op.arcRadius)))
			return false;
	}
	return true;
}

} // namespace

TEST("studio: twenty presets follow Arcade, ids round-trip, only Frequency and Oscillo use audio")
{
	const auto &list = presetList();
	CHECK(list.size() == 30);
	for (size_t i = 0; i < 20 && 10 + i < list.size(); ++i) {
		CHECK_MSG(std::string(list[10 + i].id) == kStudio[i], kStudio[i]);
		const Style s = makePreset(kStudio[i], LayoutMode::ExpandedHorizontal);
		CHECK_MSG(s.presetId == kStudio[i], kStudio[i]);
		CHECK_MSG(compositionFromId(kStudio[i]) == s.composition, kStudio[i]);
		CHECK_MSG(isStudio(s.composition), kStudio[i]);
	}
	int audio = 0;
	for (const PresetInfo &p : presetList())
		if (usesAudio(makePreset(p.id, LayoutMode::ExpandedHorizontal).composition))
			++audio;
	CHECK(audio == 2);
	CHECK(usesAudio(Composition::Frequency) && usesAudio(Composition::Oscillo));
	for (Composition c : {Composition::Glass, Composition::Halo, Composition::Arcade, Composition::Chromatic})
		CHECK(!isStudio(c));
}

TEST("studio: every preset lays out sanely in all four modes")
{
	for (const char *id : kStudio)
		for (LayoutMode lm : kModes) {
			const Style s = makePreset(id, lm);
			const Layout L = computeLayout(s, full());
			const float W = static_cast<float>(s.width), H = static_cast<float>(s.height);
			const std::string what = std::string(id) + "/" + layoutId(lm);
			CHECK_MSG(L.title.visible && L.artist.visible, what);
			CHECK_MSG(L.artVisible && finite(L.art) && L.art.w > 8 && L.art.h > 8, what);
			CHECK_MSG(within(L.art, W, H), what + " art");
			CHECK_MSG(within(L.title.rect, W, H) && within(L.artist.rect, W, H), what + " text");
			CHECK_MSG(finite(L.card) && within(L.card, W, H), what + " card");
			if (L.progressVisible)
				CHECK_MSG(finite(L.progress) && within(L.progress, W, H), what + " progress");
			// Type never sits on the cover (Cutout's scene art is the backdrop, not the cover).
			if (std::string(id) != "cutout") {
				CHECK_MSG(!overlaps(L.title.rect, L.art), what + " title over art");
				CHECK_MSG(!overlaps(L.artist.rect, L.art), what + " artist over art");
			}
			CHECK_MSG(!overlaps(L.title.rect, L.artist.rect), what + " title/artist");
			for (const Layout::Panel &p : L.panels)
				CHECK_MSG(finite(p.rect) && within(p.rect, W, H), what + " panel");
		}
}

TEST("studio: frames stay finite and raster-free through playback, pause and a track change")
{
	for (const char *id : kStudio)
		for (LayoutMode lm : kModes) {
			const std::string what = std::string(id) + "/" + layoutId(lm);
			Rig rig(makePreset(id, lm));
			rig.run(0, 1.2);
			CHECK_MSG(!rig.ops.empty() && opsFinite(rig.ops), what + " steady");
			const int rasters = rig.layerRasters;
			rig.run(1.2 + 1.0 / 60, 2.5);
			CHECK_MSG(rig.layerRasters == rasters, what + " re-rasterized while steady");
			rig.setTimeline(PlaybackStatus::Paused, 32, 2.5, demoDuration(0));
			rig.run(2.5, 3.2);
			CHECK_MSG(opsFinite(rig.ops), what + " paused");
			rig.setTrack(1, PlaybackStatus::Playing, 0, 3.2);
			for (double t = 3.2; t < 4.6; t += 1.0 / 60) {
				rig.step(t);
				if (!opsFinite(rig.ops)) {
					CHECK_MSG(false, what + " transition");
					break;
				}
			}
			CHECK_MSG(rig.totalOpacity() > 0.5f, what + " visible after change");
		}
}

TEST("studio: Metro's route runs from its first to its last stop at an even pace")
{
	for (LayoutMode lm : kModes) {
		const Layout L = computeLayout(makePreset("metro", lm), full());
		const std::string what = layoutId(lm);
		CHECK_MSG(L.route.size() >= 2, what);
		if (L.route.size() < 2)
			continue;
		const float len = routeLength(L);
		CHECK_MSG(len > 20, what);
		const Vec2 a = routePoint(L, 0), b = routePoint(L, 1);
		CHECK_MSG(std::hypot(a.x - L.route.front().x, a.y - L.route.front().y) < 0.5f, what);
		CHECK_MSG(std::hypot(b.x - L.route.back().x, b.y - L.route.back().y) < 0.5f, what);
		// Equal steps in fraction are (nearly) equal steps along the line; corners are
		// chords of an arc, so a little shorter but never longer.
		const int n = 200;
		Vec2 prev = a;
		float worst = 0, sum = 0;
		for (int i = 1; i <= n; ++i) {
			const Vec2 p = routePoint(L, static_cast<float>(i) / n);
			const float d = std::hypot(p.x - prev.x, p.y - prev.y);
			worst = std::max(worst, d);
			sum += d;
			prev = p;
		}
		CHECK_MSG(worst <= len / n * 1.02f + 0.01f, what);
		CHECK_MSG(sum >= len * 0.97f && sum <= len * 1.001f, what);
	}
}

TEST("oscillo: a steady tone keeps its phase, silence is flat, bad samples are ignored")
{
	const size_t n = 2048, window = 1024;
	std::vector<float> buf(n);
	auto tone = [&](double offset) {
		for (size_t i = 0; i < n; ++i)
			buf[i] = 0.6f * static_cast<float>(std::sin(2 * 3.14159265 * 220.0 * (i + offset) / 48000.0));
	};
	WaveFrame a, b;
	tone(0);
	buildWave(buf.data(), n, window, a);
	b = a;
	tone(137); // a later block of the same tone
	buildWave(buf.data(), n, window, b);
	CHECK(a.active && b.active);
	CHECK(b.serial == a.serial + 1);
	float worst = 0;
	for (int c = 0; c < kWaveColumns; ++c)
		worst = std::max(worst, std::fabs(a.hi[c] - b.hi[c]) + std::fabs(a.lo[c] - b.lo[c]));
	CHECK(worst < 0.12f); // same picture, give or take a sample of trigger jitter
	// The first column starts near a rising zero crossing.
	CHECK(std::fabs(a.lo[0]) < 0.15f || std::fabs(a.hi[0]) < 0.15f);

	std::fill(buf.begin(), buf.end(), 0.0f);
	WaveFrame s;
	buildWave(buf.data(), n, window, s);
	for (int c = 0; c < kWaveColumns; ++c)
		CHECK(s.lo[c] == 0.0f && s.hi[c] == 0.0f);

	tone(0);
	buf[100] = std::nanf("");
	buf[900] = INFINITY;
	buf[1500] = 40.0f;
	WaveFrame bad;
	buildWave(buf.data(), n, window, bad);
	for (int c = 0; c < kWaveColumns; ++c)
		CHECK(std::isfinite(bad.lo[c]) && std::isfinite(bad.hi[c]) && bad.lo[c] >= -1.0f && bad.hi[c] <= 1.0f);

	// An impulse shows up as one tall column, wherever the window lands.
	std::fill(buf.begin(), buf.end(), 0.0f);
	buf[n - 10] = 0.9f;
	WaveFrame imp;
	buildWave(buf.data(), n, window, imp);
	int tall = 0;
	for (int c = 0; c < kWaveColumns; ++c)
		if (imp.hi[c] > 0.5f)
			++tall;
	CHECK(tall == 1);
}

TEST("oscillo: draws the trace it is given and rests on a flat line without audio")
{
	Rig rig(makePreset("oscillo", LayoutMode::ExpandedHorizontal));
	rig.run(0, 0.8);
	const Layout L = computeLayout(rig.style, full());
	auto inScope = [&]() {
		int n = 0;
		const Rect sc = L.feature;
		for (const DrawOp &op : rig.ops)
			if (op.kind == DrawOp::Kind::RoundRect && op.softness == 0 && op.rect.x >= sc.x - 1 && op.rect.right() <= sc.right() + 1 &&
			    op.rect.y >= sc.y - 1 && op.rect.bottom() <= sc.bottom() + 1)
				++n;
		return n;
	};
	const int idle = inScope();
	CHECK(idle >= 1);
	std::vector<float> buf(2048);
	for (size_t i = 0; i < buf.size(); ++i)
		buf[i] = 0.7f * static_cast<float>(std::sin(i * 0.05));
	buildWave(buf.data(), buf.size(), 1024, rig.wave);
	rig.run(0.8, 1.4);
	CHECK(inScope() > kWaveColumns / 2);
	CHECK(opsFinite(rig.ops));
	rig.wave.active = false;
	rig.run(1.4, 2.4);
	CHECK(inScope() <= idle + 1);
}

TEST("capsule: opens for a new track, rests as a pill, and stays put when reduced")
{
	Rig rig(makePreset("capsule", LayoutMode::ExpandedHorizontal));
	const Layout L = computeLayout(rig.style, full());
	auto bodyWidth = [&]() {
		float w = 0;
		for (const DrawOp &op : rig.ops)
			if (op.kind == DrawOp::Kind::RoundRect && op.softness == 0)
				w = std::max(w, op.rect.w);
		return w;
	};
	rig.run(0, 1.5);
	CHECK(bodyWidth() > L.pill.w + 4);
	rig.run(1.5, 6.5);
	CHECK(std::fabs(bodyWidth() - (L.pill.w + 2 * std::max(1.0f, L.unit))) < 3 || std::fabs(bodyWidth() - L.pill.w) < 3);
	rig.setTrack(2, PlaybackStatus::Playing, 0, 6.5);
	rig.run(6.5, 7.5);
	CHECK(bodyWidth() > L.pill.w + 4);

	Style calm = makePreset("capsule", LayoutMode::ExpandedHorizontal);
	calm.reducedMotion = true;
	Rig still(calm);
	still.run(0, 1.0);
	const float w0 = [&]() {
		float w = 0;
		for (const DrawOp &op : still.ops)
			if (op.kind == DrawOp::Kind::RoundRect && op.softness == 0)
				w = std::max(w, op.rect.w);
		return w;
	}();
	CHECK(w0 < L.card.w);
}

TEST("cassette and jewel: reels and disc turn while playing and stop when paused")
{
	auto rotations = [](const Rig &r) {
		std::vector<float> a;
		for (const DrawOp &op : r.ops)
			if (op.kind == DrawOp::Kind::Image && op.rotation != 0.0f)
				a.push_back(op.rotation);
		return a;
	};
	for (const char *id : {"cassette", "jewel"}) {
		Rig rig(makePreset(id, LayoutMode::Square));
		rig.run(0, 1.0);
		const auto a = rotations(rig);
		rig.run(1.0 + 1.0 / 60, 1.5);
		const auto b = rotations(rig);
		CHECK_MSG(!a.empty() && a.size() == b.size() && a[0] != b[0], id);
		rig.setTimeline(PlaybackStatus::Paused, 31.5, 1.5, demoDuration(0));
		rig.run(1.5, 2.5);
		const auto c = rotations(rig);
		rig.run(2.5 + 1.0 / 60, 3.0);
		const auto d = rotations(rig);
		CHECK_MSG(c == d, id);
	}
}

TEST("every preset's surface flag matches what the OBS settings derive from its opacity")
{
	// styleFromSettings() sets showSurface = surfaceOpacity > 0.001, so a preset that hides its
	// card must also default its opacity to zero, or OBS draws the card the CPU path omits.
	for (const PresetInfo &p : presetList())
		for (LayoutMode m : kModes) {
			const Style s = makePreset(p.id, m);
			CHECK_MSG(s.showSurface == (s.surfaceOpacity > 0.001f), std::string(p.id));
		}
}

TEST("two-line titles: the first line is never ellipsized, breaks fall at spaces, unbreakable titles stay whole")
{
	// The renderer ellipsizes a line exactly when it measures wider than its box; the split
	// must use the same rule, or a first line a fraction too wide comes out as "Slow Light Ov…".
	TextEngine &te = testsupport::text();
	const std::string fixtures[] = {"Slow Light Over the Harbour", "Everything I Never Said on the Last Train Home",
					"Everything I Never Said on the Last Train Home (Extended Version)",
					"Paper Lanterns in the Rain", "Über die Brücke — Nachtfahrt", "Tokyo 夜明け Session Two"};
	const char *presets[] = {"cassette", "paper", "terminal", "radio", "jewel", "aura", "oscillo", "duotone"};
	int splits = 0;
	for (const char *id : presets) {
		const FontSpec f = makePreset(id, LayoutMode::Square).titleFont;
		for (const std::string &t : fixtures) {
			const float natural = te.measure(t, f).width;
			for (float w = natural * 0.3f; w < natural; w += 0.37f) {
				std::string a, b;
				if (!splitTitle(te, t, f, w, a, b))
					continue;
				++splits;
				const TextRun r1 = te.render(a, f, Color{1, 1, 1, 1}, w, true, 0);
				CHECK_MSG(!r1.truncated, std::string(id) + ": \"" + a + "\" at " + std::to_string(w));
				CHECK_MSG(a + " " + b == t, t);
				CHECK(!a.empty() && a.back() != ' ' && !b.empty() && b.front() != ' ');
			}
		}
	}
	CHECK(splits > 1000);
	// No space: one long word, or Japanese written without spaces. No split; the layout keeps
	// one line and the marquee, and the UTF-8 is never cut.
	const FontSpec f = makePreset("cassette", LayoutMode::Square).titleFont;
	std::string a, b;
	CHECK(!splitTitle(te, "Supercalifragilisticexpialidociousness", f, 60.0f, a, b));
	CHECK(!splitTitle(te, "夜明けの港に降る静かな光と遠い汽笛の記憶", f, 60.0f, a, b));
}

TEST("mosaic: tile sizes stay in the canvas, keep every line, and are exact at 100%")
{
	auto panel = [](const Layout &L, int role) {
		for (const Layout::Panel &p : L.panels)
			if (p.role == role)
				return p.rect;
		return Rect{};
	};
	for (LayoutMode lm : kModes)
		for (int size : {0, 1}) {
			Style base = makePreset("mosaic", lm);
			if (size) { // a larger source, like a 480 px square, leaves the tiles room to shrink
				base.width = static_cast<int>(base.width * 1.3f);
				base.height = static_cast<int>(base.height * 1.3f);
			}
			const Layout ref = computeLayout(base, full());
			const float W = static_cast<float>(base.width), H = static_cast<float>(base.height);
			for (float ik : {0.5f, 0.75f, 1.0f, 1.25f, 1.5f})
				for (float tk : {0.5f, 0.75f, 1.0f, 1.25f, 1.5f}) {
					Style s = base;
					s.mosaicInfoScale = ik;
					s.mosaicTimeScale = tk;
					const Layout L = computeLayout(s, full());
					const std::string what = std::string(layoutId(lm)) + " " + std::to_string(ik) + "/" + std::to_string(tk);
					CHECK_MSG(L.title.visible && L.artist.visible && L.album.visible == ref.album.visible, what + " lines");
					CHECK_MSG(L.progressVisible == ref.progressVisible, what + " progress");
					CHECK_MSG(L.artVisible && L.art.w > 8 && within(L.art, W, H), what + " art");
					for (const Layout::Panel &p : L.panels)
						CHECK_MSG(finite(p.rect) && within(p.rect, W, H), what + " panel");
					CHECK_MSG(!overlaps(L.title.rect, L.art) && !overlaps(L.artist.rect, L.art), what + " text over art");
					if (L.progressVisible)
						CHECK_MSG(within(L.progress, W, H) && !overlaps(L.progress, L.art), what + " bar");
					// The text sits inside its tile.
					const Rect meta = panel(L, 1);
					CHECK_MSG(L.title.rect.y >= meta.y - 0.5f && L.artist.rect.bottom() <= meta.bottom() + 0.5f, what + " text in tile");
					if (ik == 1.0f && tk == 1.0f) {
						CHECK_MSG(L.art.x == ref.art.x && L.art.w == ref.art.w && meta.h == panel(ref, 1).h, what + " exact");
						CHECK_MSG(panel(L, 2).w == panel(ref, 2).w && panel(L, 2).h == panel(ref, 2).h, what + " exact rail");
					}
				}
			// Smaller tiles never take space from the cover; larger ones never give it any.
			Style small = base, large = base;
			small.mosaicInfoScale = small.mosaicTimeScale = 0.5f;
			large.mosaicInfoScale = large.mosaicTimeScale = 1.5f;
			const Layout S = computeLayout(small, full()), Lg = computeLayout(large, full());
			CHECK_MSG(S.art.w >= ref.art.w && Lg.art.w <= ref.art.w, layoutId(lm));
			if (lm == LayoutMode::Square || lm == LayoutMode::Vertical)
				CHECK_MSG(panel(S, 1).h <= panel(ref, 1).h && panel(Lg, 1).h >= panel(ref, 1).h, layoutId(lm));
		}
}
