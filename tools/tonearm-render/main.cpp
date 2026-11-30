// SPDX-License-Identifier: GPL-2.0-or-later
// tonearm-render: drives the real Scene, layer rasterizer and the CPU reference
// compositor headlessly. Used for documentation images and visual checks.
#include "core/compositor_cpu.hpp"
#include "core/demo.hpp"
#include "core/scene.hpp"
#include "core/spectrum.hpp"
#include "media/provider.hpp"
#include "png.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <sstream>
#include <vector>
#include <map>
#include <string>

using namespace tonearm;

namespace {

struct Args {
	std::string mode = "still";
	std::string preset = "glass";
	std::string layout = "expanded";
	std::string out = "out.png";
	std::string outdir = "frames";
	std::string bg = "stage";
	int track = 0, toTrack = 1;
	double pos = 74;
	std::string status = "playing";
	float scale = 1.0f;
	int fps = 30;
	double seconds = 2.4;
	double at = -1;
	int margin = 40;
	bool noArt = false;
	bool reduced = false;
	int width = 0, height = 0;
	std::string tracks; // manifest of real tracks (see loadManifest)
	int variant = 0;
	std::string audio = "none"; // none | silence | synth | sine:<hz> | path to a .wav file
	std::string fixture;        // generated cover with a difficult palette
	bool unknownDuration = false;
	bool marqueeLoop = false;
	double frameFrom = 0.8;
	std::string titleFont; // design studies: "Family:weight[:size[:tracking]]"
};

Args parse(int argc, char **argv)
{
	Args a;
	if (argc > 1)
		a.mode = argv[1];
	for (int i = 2; i < argc; ++i) {
		const std::string k = argv[i];
		auto next = [&]() -> std::string { return i + 1 < argc ? argv[++i] : ""; };
		if (k == "--preset")
			a.preset = next();
		else if (k == "--layout")
			a.layout = next();
		else if (k == "--out")
			a.out = next();
		else if (k == "--outdir")
			a.outdir = next();
		else if (k == "--bg")
			a.bg = next();
		else if (k == "--track")
			a.track = std::atoi(next().c_str());
		else if (k == "--to")
			a.toTrack = std::atoi(next().c_str());
		else if (k == "--pos")
			a.pos = std::atof(next().c_str());
		else if (k == "--status")
			a.status = next();
		else if (k == "--scale")
			a.scale = static_cast<float>(std::atof(next().c_str()));
		else if (k == "--fps")
			a.fps = std::atoi(next().c_str());
		else if (k == "--seconds")
			a.seconds = std::atof(next().c_str());
		else if (k == "--at")
			a.at = std::atof(next().c_str());
		else if (k == "--margin")
			a.margin = std::atoi(next().c_str());
		else if (k == "--tracks")
			a.tracks = next();
		else if (k == "--no-art")
			a.noArt = true;
		else if (k == "--reduced-motion")
			a.reduced = true;
		else if (k == "--variant")
			a.variant = std::atoi(next().c_str());
		else if (k == "--audio")
			a.audio = next();
		else if (k == "--fixture")
			a.fixture = next();
		else if (k == "--unknown-duration")
			a.unknownDuration = true;
		else if (k == "--title-font")
			a.titleFont = next();
		else if (k == "--marquee")
			a.marqueeLoop = next() == "loop";
		else if (k == "--from")
			a.frameFrom = std::atof(next().c_str());
		else if (k == "--size") {
			const std::string v = next();
			std::sscanf(v.c_str(), "%dx%d", &a.width, &a.height);
		}
	}
	return a;
}

void loadFonts(TextEngine &te)
{
	namespace fs = std::filesystem;
	const fs::path dir = fs::path(TONEARM_DATA_DIR) / "fonts";
	if (!fs::exists(dir))
		return;
	for (const auto &e : fs::directory_iterator(dir)) {
		const auto ext = e.path().extension().string();
		if (ext == ".otf" || ext == ".ttf")
			te.addFontFile(e.path().string());
	}
}

Image stage(int w, int h, float scale)
{
	Image img(w, h);
	const float W = static_cast<float>(w), H = static_cast<float>(h);
	fillRoundRect(img, {0, 0, W, H}, 0, Paint::linear({0, 0}, {W * 0.4f, H}, {{0, Color::hex("#1b1a20")}, {1, Color::hex("#0c0c10")}}));
	fillRoundRect(img, {0, 0, W, H}, 0,
		      Paint::radial({W * 0.85f, H * 0.1f}, std::max(W, H) * 0.8f, {{0, Color::hex("#ffffff0d")}, {1, Color::hex("#ffffff00")}}));
	addNoise(img, 0.012f, 7);
	(void)scale;
	return img;
}

// Real tracks for documentation renders. The manifest is tab-separated, one track
// per line: cover.rgba, title, artist, album, duration in seconds. Each cover is
// "RGBA <w> <h>\n" followed by straight RGBA bytes (tools/media/covers.py writes them).
struct ManifestTrack {
	TrackInfo info;
	double duration = 200;
};

std::vector<ManifestTrack> loadManifest(const std::string &path)
{
	std::vector<ManifestTrack> out;
	std::ifstream in(path);
	const auto dir = std::filesystem::path(path).parent_path();
	std::string line;
	while (std::getline(in, line)) {
		std::vector<std::string> f;
		std::stringstream ss(line);
		std::string cell;
		while (std::getline(ss, cell, '\t'))
			f.push_back(cell);
		if (f.size() < 5)
			continue;
		ManifestTrack t;
		t.info.title = f[1];
		t.info.artist = f[2];
		t.info.album = f[3];
		t.info.albumArtist = f[2];
		t.duration = std::atof(f[4].c_str());
		std::ifstream img(dir / f[0], std::ios::binary);
		std::string magic;
		int w = 0, h = 0;
		img >> magic >> w >> h;
		img.get();
		if (magic == "RGBA" && w > 0 && h > 0) {
			std::vector<uint8_t> px(static_cast<size_t>(w) * h * 4);
			img.read(reinterpret_cast<char *>(px.data()), static_cast<std::streamsize>(px.size()));
			t.info.artwork = std::make_shared<Image>(Image::fromRgbaStraight(w, h, px.data(), w * 4));
			t.info.artworkHash = std::hash<std::string>{}(f[0]);
		}
		out.push_back(std::move(t));
	}
	return out;
}

class ManifestProvider final : public MediaProvider {
public:
	std::vector<ManifestTrack> tracks;
	Clock::time_point now{};
	bool unknownDuration = false;
	void start() override {}
	void stop() override {}
	void set(int index, PlaybackStatus status, double positionSec, bool withArtwork)
	{
		const auto &t = tracks[static_cast<size_t>(index) % tracks.size()];
		MediaSession s;
		s.appId = "AppleInc.AppleMusicWin_nzyj5cx40ttba!App";
		s.appName = "Apple Music";
		s.status = status;
		s.track = t.info;
		if (!withArtwork)
			s.track.artwork.reset();
		s.timeline.known = !unknownDuration;
		s.timeline.durationSec = unknownDuration ? 0 : t.duration;
		s.timeline.positionSec = positionSec;
		s.timeline.sampledAt = now;
		MediaSnapshot snap;
		snap.state = ProviderState::Ready;
		snap.systemCurrentAppId = s.appId;
		snap.sessions.push_back(std::move(s));
		publish(std::move(snap));
	}
};

// Generated audio for the Frequency preset, fed through the same path the plugin
// uses: planar stereo blocks into an AudioRing, analysis of the latest 2048 samples
// at 50 Hz. Nothing here is recorded; the samples exist only in memory.
struct AudioSim {
	static constexpr float kRate = 48000.0f;
	std::string kind = "none";
	std::vector<float> wav; // mono, from a file
	float wavRate = kRate;
	AudioRing ring{8192};
	SpectrumAnalyzer analyzer{kRate};
	uint64_t fed = 0;
	double nextAnalysis = 0;
	SpectrumFrame frame;

	// A deterministic "track": kick and bass, a chord pad, hi-hats and a lead that
	// moves, so all eight bands breathe at musical rates.
	float synth(uint64_t i) const
	{
		const double t = static_cast<double>(i) / kRate;
		const double beat = std::fmod(t, 0.5); // 120 bpm
		const double bar = std::fmod(t, 2.0);
		auto sn = [](double ph) { return std::sin(6.283185307179586 * ph); };
		double v = 0;
		v += 0.55 * std::exp(-beat * 18.0) * sn(52.0 * t + 6.0 * std::exp(-beat * 30.0)); // kick
		const double roots[4] = {55.0, 65.41, 49.0, 73.42};
		const double root = roots[static_cast<int>(t / 2.0) % 4];
		v += 0.22 * (0.6 + 0.4 * std::exp(-std::fmod(t, 0.25) * 8.0)) * sn(root * t);  // bass
		for (double m : {2.0, 2.52, 3.0, 4.0})                                          // pad
			v += 0.05 * (0.7 + 0.3 * sn(0.25 * t)) * sn(root * m * 2.0 * t);
		const double leadF = 440.0 * std::pow(2.0, (static_cast<int>(t * 4) % 7) / 12.0 * 2.0);
		v += 0.07 * std::exp(-std::fmod(t, 0.25) * 6.0) * sn(leadF * t) * (bar < 1.5 ? 1.0 : 0.2); // lead
		// hi-hat: hashed noise, high-passed by differencing, on the off-beats
		auto noise = [](uint64_t n) {
			n = (n ^ (n >> 33)) * 0xff51afd7ed558ccdull;
			n = (n ^ (n >> 33)) * 0xc4ceb9fe1a85ec53ull;
			return static_cast<double>((n ^ (n >> 33)) & 0xffff) / 32768.0 - 1.0;
		};
		const double hat = std::exp(-std::fmod(t + 0.25, 0.5) * 40.0) + 0.35 * std::exp(-std::fmod(t, 0.125) * 70.0);
		v += 0.10 * hat * (noise(i) - noise(i - 1));
		return static_cast<float>(v * 0.6);
	}

	float sample(uint64_t i) const
	{
		if (kind == "synth")
			return synth(i);
		if (kind.rfind("sine:", 0) == 0)
			return 0.3f * static_cast<float>(std::sin(6.283185307179586 * std::atof(kind.c_str() + 5) * static_cast<double>(i) / kRate));
		if (!wav.empty()) {
			const size_t j = static_cast<size_t>(static_cast<double>(i) * wavRate / kRate);
			return j < wav.size() ? wav[j] : 0.0f;
		}
		return 0.0f; // silence
	}

	void advance(double t)
	{
		if (kind == "none") {
			frame.active = false;
			return;
		}
		const uint64_t target = static_cast<uint64_t>(t * kRate);
		float l[1024], r[1024];
		while (fed + 1024 <= target) {
			for (int k = 0; k < 1024; ++k)
				l[k] = r[k] = sample(fed + k);
			const float *planes[2] = {l, r};
			ring.writePlanar(planes, 2, 1024, false);
			fed += 1024;
		}
		while (t >= nextAnalysis) {
			nextAnalysis += 1.0 / 50.0;
			float block[SpectrumAnalyzer::kSize];
			if (ring.readLatest(block, SpectrumAnalyzer::kSize)) {
				analyzer.analyze(block, frame.db);
				frame.active = true;
				++frame.serial;
			}
		}
	}
};

// Reads 16-bit PCM or 32-bit float WAV files, mixed to mono.
bool readWav(const std::string &path, std::vector<float> &out, float &rate)
{
	std::ifstream f(path, std::ios::binary);
	if (!f)
		return false;
	char riff[12];
	f.read(riff, 12);
	if (std::strncmp(riff, "RIFF", 4) != 0 || std::strncmp(riff + 8, "WAVE", 4) != 0)
		return false;
	int channels = 0, bits = 0, format = 0;
	while (f) {
		char id[4];
		uint32_t size = 0;
		f.read(id, 4);
		f.read(reinterpret_cast<char *>(&size), 4);
		if (!f)
			break;
		if (std::strncmp(id, "fmt ", 4) == 0) {
			std::vector<char> b(size);
			f.read(b.data(), size);
			format = *reinterpret_cast<uint16_t *>(&b[0]);
			channels = *reinterpret_cast<uint16_t *>(&b[2]);
			rate = static_cast<float>(*reinterpret_cast<uint32_t *>(&b[4]));
			bits = *reinterpret_cast<uint16_t *>(&b[14]);
		} else if (std::strncmp(id, "data", 4) == 0 && channels > 0) {
			std::vector<char> b(size);
			f.read(b.data(), size);
			const int bytes = bits / 8;
			const size_t frames = size / (bytes * channels);
			out.resize(frames);
			for (size_t i = 0; i < frames; ++i) {
				float v = 0;
				for (int c = 0; c < channels; ++c) {
					const char *q = &b[(i * channels + c) * bytes];
					if (format == 3 && bits == 32)
						v += *reinterpret_cast<const float *>(q);
					else if (bits == 16)
						v += *reinterpret_cast<const int16_t *>(q) / 32768.0f;
				}
				out[i] = v / channels;
			}
			return !out.empty();
		} else {
			f.seekg(size + (size & 1), std::ios::cur);
		}
	}
	return false;
}

// Generated covers with palettes that stress accent and contrast choices.
std::shared_ptr<Image> fixtureCover(const std::string &name)
{
	const int n = 512;
	auto img = std::make_shared<Image>(n, n);
	const float N = static_cast<float>(n);
	auto lin = [&](const char *a, const char *b) {
		fillRoundRect(*img, {0, 0, N, N}, 0, Paint::linear({0, 0}, {N, N}, {{0, Color::hex(a)}, {1, Color::hex(b)}}));
	};
	if (name == "white") {
		lin("#ffffff", "#ecebe7");
		fillRoundRect(*img, {N * 0.3f, N * 0.3f, N * 0.4f, N * 0.4f}, N * 0.2f, Paint::solid(Color::hex("#d9d8d2")));
	} else if (name == "black") {
		lin("#0a0a0a", "#000000");
		fillRoundRect(*img, {N * 0.25f, N * 0.46f, N * 0.5f, N * 0.02f}, 0, Paint::solid(Color::hex("#2a2a2a")));
	} else if (name == "gray") {
		lin("#9a9a9a", "#4a4a4a");
		fillRoundRect(*img, {N * 0.2f, N * 0.2f, N * 0.6f, N * 0.6f}, N * 0.3f, Paint::solid(Color::hex("#cfcfcf")));
	} else if (name == "saturated") {
		lin("#ff0044", "#ffdd00");
		fillRoundRect(*img, {N * 0.35f, N * 0.1f, N * 0.3f, N * 0.8f}, 0, Paint::solid(Color::hex("#0033ff")));
	} else if (name == "muddy") {
		lin("#6b5d43", "#3e3a2b");
		fillRoundRect(*img, {N * 0.1f, N * 0.55f, N * 0.8f, N * 0.3f}, N * 0.05f, Paint::solid(Color::hex("#57503a")));
	} else {
		return nullptr;
	}
	return img;
}

struct Harness {
	Style style;
	Scene scene;
	DemoProvider provider;
	ManifestProvider real;
	std::unique_ptr<TextEngine> text;
	Clock::time_point base = Clock::now();
	bool noArt = false;
	bool unknownDuration = false;
	AudioSim audio;

	explicit Harness(const Style &s) : style(s), scene(s), provider(0), text(createTextEngine()) { loadFonts(*text); }

	void setTrack(int idx, PlaybackStatus st, double pos, double t)
	{
		const auto now = base + std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(t));
		if (!real.tracks.empty()) {
			real.now = now;
			real.set(idx, st, pos, !noArt);
			return;
		}
		provider.setNow(now);
		provider.set(idx, st, pos, !noArt);
	}

	void step(double t)
	{
		auto snap = real.tracks.empty() ? provider.snapshot() : real.snapshot();
		SceneInput in;
		in.provider = snap->state;
		in.session = snap->sessions.empty() ? nullptr : &snap->sessions[0];
		in.now = base + std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(t));
		audio.advance(t);
		in.spectrum = audio.frame;
		scene.update(t, in);
		if (auto req = scene.layerRequest()) {
			scene.provideLayers(req->key, rasterizeLayers(req->style, req->content, *text));
			scene.update(t, in);
		}
		if (auto req = scene.timeRequest())
			scene.provideTimes(req->key, rasterizeTimes(req->style, *req->set, req->elapsed, req->remaining, *text));
	}

	Image frame(double t, int margin, const std::string &bg)
	{
		std::vector<DrawOp> ops;
		scene.buildFrame(t, ops);
		const int W = style.width + margin * 2, H = style.height + margin * 2;
		Image img = bg == "none" ? Image(W, H) : stage(W, H, 1);
		for (auto &op : ops)
			translateOp(op, static_cast<float>(margin), static_cast<float>(margin));
		executeOnCpu(img, ops);
		return img;
	}
};

PlaybackStatus statusFrom(const std::string &s)
{
	if (s == "paused")
		return PlaybackStatus::Paused;
	if (s == "stopped")
		return PlaybackStatus::Stopped;
	return PlaybackStatus::Playing;
}

} // namespace

int main(int argc, char **argv)
{
	const Args a = parse(argc, argv);
	Style style = makePreset(a.preset, layoutFromId(a.layout));
	if (a.width > 0 && a.height > 0) {
		style.width = a.width;
		style.height = a.height;
	}
	style.width = static_cast<int>(std::lround(style.width * a.scale));
	style.height = static_cast<int>(std::lround(style.height * a.scale));
	style.reducedMotion = a.reduced;
	style.variant = a.variant;
	style.marqueeLoop = a.marqueeLoop;
	if (!a.titleFont.empty()) {
		std::stringstream ss(a.titleFont);
		std::string fam, wt, sz, tr;
		std::getline(ss, fam, ':');
		std::getline(ss, wt, ':');
		std::getline(ss, sz, ':');
		std::getline(ss, tr, ':');
		style.titleFont.family = fam;
		if (!wt.empty())
			style.titleFont.weight = std::atoi(wt.c_str());
		if (!sz.empty())
			style.titleFont.sizePx = static_cast<float>(std::atof(sz.c_str()));
		if (!tr.empty())
			style.titleFont.trackingEm = static_cast<float>(std::atof(tr.c_str()));
	}
	const int margin = static_cast<int>(std::lround(a.margin * a.scale));

	Harness h(style);
	h.noArt = a.noArt;
	h.unknownDuration = a.unknownDuration;
	h.real.unknownDuration = a.unknownDuration;
	h.audio.kind = a.audio;
	if (a.audio != "none" && a.audio != "silence" && a.audio != "synth" && a.audio.rfind("sine:", 0) != 0) {
		if (!readWav(a.audio, h.audio.wav, h.audio.wavRate)) {
			std::fprintf(stderr, "cannot read %s (16-bit PCM or float WAV)\n", a.audio.c_str());
			return 1;
		}
		h.audio.kind = "wav";
	}
	if (!a.fixture.empty()) {
		ManifestTrack t;
		t.info.title = "Paper Lanterns in the Rain";
		t.info.artist = "The Quiet Fixture";
		t.info.album = "Palette Tests";
		t.info.albumArtist = t.info.artist;
		t.info.artwork = fixtureCover(a.fixture);
		t.info.artworkHash = std::hash<std::string>{}(a.fixture);
		t.duration = 214;
		if (!t.info.artwork) {
			std::fprintf(stderr, "unknown fixture %s (white|black|gray|saturated|muddy)\n", a.fixture.c_str());
			return 1;
		}
		h.real.tracks.push_back(t);
		ManifestTrack t2 = t;
		t2.info.title = "Second Fixture Track";
		t2.info.artworkHash ^= 1;
		h.real.tracks.push_back(t2);
	}
	if (!a.tracks.empty()) {
		h.real.tracks = loadManifest(a.tracks);
		if (h.real.tracks.empty()) {
			std::fprintf(stderr, "no tracks in %s\n", a.tracks.c_str());
			return 1;
		}
	}
	const double dt = 1.0 / std::max(1, a.fps);

	if (a.mode == "still") {
		const double end = a.at >= 0 ? a.at : 1.6;
		h.setTrack(a.track, statusFrom(a.status), a.pos, 0);
		for (double t = 0; t <= end + 1e-9; t += dt)
			h.step(t);
		if (!writePng(h.frame(end, margin, a.bg), a.out)) {
			std::fprintf(stderr, "failed to write %s\n", a.out.c_str());
			return 1;
		}
		std::printf("%s\n", a.out.c_str());
		return 0;
	}

	if (a.mode == "transition") {
		// Shows track A, switches to track B at 1.0 s, records until `seconds`.
		std::filesystem::create_directories(a.outdir);
		h.setTrack(a.track, PlaybackStatus::Playing, a.pos, 0);
		int frame = 0;
		bool switched = false;
		for (double t = 0; t <= a.seconds + 1e-9; t += dt) {
			if (!switched && t >= 1.0) {
				h.setTrack(a.toTrack, PlaybackStatus::Playing, 2, t);
				switched = true;
			}
			h.step(t);
			if (t >= 0.6) {
				char name[64];
				std::snprintf(name, sizeof name, "/f%04d.png", frame++);
				writePng(h.frame(t, margin, a.bg), a.outdir + name);
			}
		}
		std::printf("%d frames\n", frame);
		return 0;
	}

	if (a.mode == "seek" || a.mode == "record") {
		// seek: plays from --pos, jumps back to 20 s at 1.0 s. record: just plays.
		std::filesystem::create_directories(a.outdir);
		h.setTrack(a.track, statusFrom(a.status), a.pos, 0);
		int frame = 0;
		bool jumped = false;
		for (double t = 0; t <= a.seconds + 1e-9; t += dt) {
			if (a.mode == "seek" && !jumped && t >= 1.0) {
				h.setTrack(a.track, PlaybackStatus::Playing, 20, t);
				jumped = true;
			}
			h.step(t);
			if (t >= 0.6) {
				char name[64];
				std::snprintf(name, sizeof name, "/f%04d.png", frame++);
				writePng(h.frame(t, margin, a.bg), a.outdir + name);
			}
		}
		std::printf("%d frames\n", frame);
		return 0;
	}

	if (a.mode == "marquee") {
		std::filesystem::create_directories(a.outdir);
		h.setTrack(a.tracks.empty() && a.fixture.empty() ? 3 : a.track, PlaybackStatus::Playing, a.pos, 0);
		int frame = 0;
		for (double t = 0; t <= a.seconds + 1e-9; t += dt) {
			h.step(t);
			if (t >= a.frameFrom) {
				char name[64];
				std::snprintf(name, sizeof name, "/f%04d.png", frame++);
				writePng(h.frame(t, margin, a.bg), a.outdir + name);
			}
		}
		std::printf("%d frames\n", frame);
		return 0;
	}

	if (a.mode == "pause") {
		std::filesystem::create_directories(a.outdir);
		h.setTrack(a.track, PlaybackStatus::Playing, a.pos, 0);
		int frame = 0;
		bool paused = false, resumed = false;
		for (double t = 0; t <= a.seconds + 1e-9; t += dt) {
			if (!paused && t >= 1.0) {
				h.setTrack(a.track, PlaybackStatus::Paused, a.pos + 1.0, t);
				paused = true;
			}
			if (!resumed && t >= 2.2) {
				h.setTrack(a.track, PlaybackStatus::Playing, a.pos + 1.0, t);
				resumed = true;
			}
			h.step(t);
			if (t >= 0.6) {
				char name[64];
				std::snprintf(name, sizeof name, "/f%04d.png", frame++);
				writePng(h.frame(t, margin, a.bg), a.outdir + name);
			}
		}
		std::printf("%d frames\n", frame);
		return 0;
	}

	std::fprintf(stderr, "usage: tonearm-render still|transition|marquee|pause|seek|record [--preset glass|minimal|neon|editorial|turntable|apex|halo|frequency|chromatic] "
			     "[--layout compact|expanded|square|vertical] [--track N] [--to N] [--pos S] [--status playing|paused] "
			     "[--scale F] [--out file.png] [--outdir dir] [--bg stage|none] [--no-art] [--reduced-motion] [--tracks manifest.tsv]\n"
			     "       [--variant N] [--audio none|silence|synth|sine:HZ|file.wav] [--fixture white|black|gray|saturated|muddy] [--unknown-duration]\n");
	return 2;
}
