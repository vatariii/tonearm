// SPDX-License-Identifier: GPL-2.0-or-later
#include "motion-player.hpp"
#include "remote-motion-source.hpp"

#include "core/activity.hpp"

#include <obs-module.h>
#include <graphics/vec4.h>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <thread>

namespace tonearm {

namespace {
constexpr double kMaxCaptureFps = 60.0; // match the fastest full-motion Apple artwork and 60 FPS OBS canvases
// After artwork has been unwanted this long (overlay hidden, or no playing track), its
// decoder is closed and its memory returned. Shorter absences keep it, so a quick scene
// switch or track gap resumes instantly; after a release the next track reopens it.
constexpr auto kReleaseAfterIdle = std::chrono::seconds(60);
// Videos up to this many pixels per frame (1920x1080; Apple's square artwork is 1080 or
// 1440 wide at Balanced) are decoded in software. OBS's hardware path adds a GPU decoder
// context and copies every frame back to system memory: for a 1080x1080 H.264 loop it
// measured about 340 MB more RAM, 250 MB more video memory and more GPU 3D load than
// software decoding, which costs about 0.3 points of total CPU on the reference PC. The
// decoded pixels are the same. Larger videos (2160 HEVC at Maximum) switch to hardware
// decoding once their size is known, so the CPU never decodes 4K.
constexpr uint64_t kSoftwareDecodeMaxPixels = 1920ull * 1080ull;

// One private OBS media source per loaded video. Creating it opens the file on the
// calling thread (OBS runs a new source's first update directly), and the last release
// hands destruction to OBS's destruction thread. Tonearm never calls obs_source_update()
// on it: for video sources OBS defers updates to the graphics thread's tick, where
// closing the previous decoder (joining FFmpeg's thread, freeing the hardware decoder)
// stalled rendering at every album change.
obs_source_t *createMediaChild(const std::string &location, bool hardwareDecode)
{
	obs_data_t *settings = obs_data_create();
	// OBS's non-local "input" mode treats HLS as a live broadcast and
	// explicitly DISABLES looping, even for a finite video-on-demand playlist.
	// Genuine Apple motion artwork is a short VOD loop. FFmpeg accepts an
	// HTTPS HLS URL as its "local_file" path; this selects OBS's seekable,
	// looping media-file playback semantics while still fetching over HTTPS.
	obs_data_set_bool(settings, "is_local_file", true);
	obs_data_set_string(settings, "local_file", location.c_str());
	obs_data_set_string(settings, "input", "");
	obs_data_set_bool(settings, "looping", true);
	obs_data_set_bool(settings, "restart_on_activate", false);
	obs_data_set_bool(settings, "close_when_inactive", false);
	obs_data_set_bool(settings, "clear_on_media_end", false);
	obs_data_set_bool(settings, "hw_decode", hardwareDecode);
	obs_data_set_bool(settings, "log_changes", false);
	obs_source_t *child = obs_source_create_private("ffmpeg_source", "Tonearm animated artwork", settings);
	obs_data_release(settings);
	if (!child)
		return nullptr;
	obs_source_set_muted(child, true); // motion artwork is silent; never feed the mixer
	// A private OBS FFmpeg source is NOT automatically considered visible just
	// because Tonearm renders it with obs_source_video_render(). Without an
	// explicit showing reference, FFmpeg's media_restart callback refuses
	// to start it. This matters most for short, finite Apple Music HLS loops.
	obs_source_inc_showing(child);
	return child;
}

// Returns the showing reference taken in createMediaChild and drops Tonearm's own
// reference. Safe on any thread; the source is destroyed (off the graphics thread)
// once nobody else holds a reference.
void releaseMediaChild(obs_source_t *child)
{
	if (!child)
		return;
	obs_source_dec_showing(child);
	obs_source_release(child);
}
} // namespace

MotionPlayer::~MotionPlayer()
{
	teardown();
	if (texrender_) {
		obs_enter_graphics();
		gs_texrender_destroy(texrender_);
		texrender_ = nullptr;
		obs_leave_graphics();
	}
}

void MotionPlayer::teardown()
{
	std::unique_ptr<MotionResolver> resolver;
	obs_source_t *child = nullptr;
	{
		std::lock_guard<std::mutex> lock(mutex_);
		resolver = std::move(resolver_);
		child = child_;
		child_ = nullptr;
		loadedIdentity_.clear();
		loadedPath_.clear();
		loadedLease_ = {};
		lastMissAt_ = {};
		wantedSerial_ = 0;
		wantedIdentity_.clear();
	}
	resolver.reset(); // joins the resolver thread (it may be opening media) outside the lock
	// This private media source is a child, not a scene item. We explicitly
	// hold a showing reference while it exists, so return it exactly once.
	releaseMediaChild(child);
	++loadGeneration_;
	enabled_ = false;
}

void MotionPlayer::configure(const Style &style)
{
	const bool want = wantsMotion(style);
	pauseWithMusic_ = style.motionPause == MotionPause::WithMusic;
	cadenceFps_ = style.composition == Composition::Arcade && style.arcadeCadence == ArcadeCadence::Retro12 ? 12.0 : 0.0;
	if (want == enabled_.load() && (!want || (style.motionFolder == folder_ && style.motionQuality == quality_.load())))
		return;

	teardown();
	folder_ = style.motionFolder;
	quality_.store(style.motionQuality);
	if (!want)
		return;

	// The media source itself is created per video, on the resolver thread, when one
	// is found (deliver). Until then animated artwork costs only the resolver thread.
	std::unique_ptr<MotionSource> motionSource;
#ifdef _WIN32
	if (folder_.empty())
		motionSource = std::make_unique<RemoteArtworkApiSource>();
#endif
	if (!motionSource)
		motionSource = std::make_unique<LocalFolderSource>(folder_);
	auto resolver = std::make_unique<MotionResolver>(std::move(motionSource),
							 [this](uint64_t serial, const std::optional<MotionAsset> &asset) { deliver(serial, asset); });
	{
		std::lock_guard<std::mutex> lock(mutex_);
		resolver_ = std::move(resolver);
	}
	// The graphics thread notices the new generation and re-requests the current track.
	// requestedKey_ itself belongs to the graphics thread and is never written here.
	configureGeneration_.fetch_add(1);
	enabled_ = true;
	blog(LOG_INFO, "[tonearm] animated artwork on (%s)", folder_.empty() ? "online lookup" : "local folder");
}

obs_source_t *MotionPlayer::childRef() const
{
	std::lock_guard<std::mutex> lock(mutex_);
	return child_ ? obs_source_get_ref(child_) : nullptr;
}

// Resolver thread.
void MotionPlayer::deliver(uint64_t serial, const std::optional<MotionAsset> &asset)
{
	std::string identity;
	{
		std::lock_guard<std::mutex> lock(mutex_);
		if (serial != wantedSerial_)
			return; // obsolete answer
		identity = wantedIdentity_;
		if (asset && child_ && asset->location == loadedPath_) {
			// Same video (another track of the same album): keep it running seamlessly.
			loadedIdentity_ = identity;
			lastMissAt_ = {};
			++loadGeneration_;
			return;
		}
		loadedIdentity_.clear(); // hide the old video before anything else happens
	}

	if (!asset) {
		// No motion artwork for this release: close the decoder and free its memory.
		// The next release that has artwork opens a new one, as it would anyway.
		obs_source_t *old = nullptr;
		{
			std::lock_guard<std::mutex> lock(mutex_);
			if (serial == wantedSerial_)
				lastMissAt_ = std::chrono::steady_clock::now();
			old = child_;
			child_ = nullptr;
			loadedPath_.clear();
			loadedLease_ = {};
			++loadGeneration_;
		}
		releaseMediaChild(old);
		return;
	}

	// A new video: open it in a fresh media source here, on the resolver thread, so a
	// stale frame can never be shown for this track and nothing blocks the graphics thread.
	obs_source_t *fresh = createMediaChild(asset->location, false);
	if (!fresh)
		blog(LOG_WARNING, "[tonearm] animated artwork unavailable: OBS media source could not be created");
	obs_source_t *old = nullptr;
	{
		std::lock_guard<std::mutex> lock(mutex_);
		old = child_;
		child_ = fresh;
		childHardware_ = false;
		if (fresh) {
			loadedPath_ = asset->location;
			loadedLease_ = MotionCacheLeases::Lease(
				MotionCacheLeases::shared(),
				motionCacheKeyForPath(std::filesystem::path(std::u8string(asset->location.begin(), asset->location.end()))));
			if (serial == wantedSerial_) {
				loadedIdentity_ = identity;
				lastMissAt_ = {};
			}
		} else {
			loadedPath_.clear();
			loadedLease_ = {};
		}
		++loadGeneration_;
	}
	releaseMediaChild(old);
	if (fresh)
		blog(LOG_INFO, "[tonearm] motion asset loaded; source=%s, shape=%s",
		     asset->location.find("MotionCache") != std::string::npos ? "cached online HLS" :
		     asset->location.rfind("https://", 0) == 0 ? "online" : "local",
		     asset->shape == MotionShape::Portrait ? "portrait" : "square");
}

// Resolver thread (posted by tick after kReleaseAfterIdle without a wanted track).
void MotionPlayer::releaseIfStillUnwanted(uint64_t serial)
{
	obs_source_t *old = nullptr;
	{
		std::lock_guard<std::mutex> lock(mutex_);
		// A track was wanted again since the decision (tick bumps wantedSerial_ for every
		// request): keep the decoder; the delivery for that request decides what to show.
		if (serial != wantedSerial_ || !child_)
			return;
		old = child_;
		child_ = nullptr;
		loadedIdentity_.clear();
		loadedPath_.clear();
		loadedLease_ = {};
		++loadGeneration_;
	}
	releaseMediaChild(old);
	blog(LOG_INFO, "[tonearm] animated artwork idle; decoder released");
}

// Resolver thread (posted by tick once a software-decoded video turns out to be larger
// than kSoftwareDecodeMaxPixels). Opens the same video with hardware decoding and swaps
// it in once it has a first frame, so the artwork never drops back to the still cover.
void MotionPlayer::switchToHardwareDecode(obs_source_t *expected)
{
	std::string path;
	{
		std::lock_guard<std::mutex> lock(mutex_);
		if (child_ != expected || childHardware_ || loadedPath_.empty())
			return; // replaced or released since the decision
		path = loadedPath_;
	}
	obs_source_t *fresh = createMediaChild(path, true);
	if (!fresh)
		return; // keep decoding in software
	// Bounded wait for the first decoded frame; resolver shutdown waits at most this long.
	for (int i = 0; i < 50 && obs_source_get_width(fresh) == 0; ++i)
		std::this_thread::sleep_for(std::chrono::milliseconds(20));
	obs_source_t *old = nullptr;
	{
		std::lock_guard<std::mutex> lock(mutex_);
		if (child_ == expected && !childHardware_ && loadedPath_ == path) {
			old = child_;
			child_ = fresh;
			childHardware_ = true;
			fresh = nullptr;
			++loadGeneration_;
		}
	}
	releaseMediaChild(fresh); // not needed after all
	releaseMediaChild(old);
	if (old)
		blog(LOG_INFO, "[tonearm] motion video is larger than 1080p; using hardware decoding");
}

void MotionPlayer::tick(const MediaSession *session, bool showing, MotionShape preferred, float artworkSize)
{
	if (!enabled_)
		return;
	const uint64_t configured = configureGeneration_.load();
	if (configured != seenConfigureGeneration_) {
		seenConfigureGeneration_ = configured;
		requestedKey_.clear(); // a new resolver: ask again for the current track
		releasePosted_ = false;
	}

	// Only a shown overlay with a playing (or paused) track looks up, loads and decodes
	// artwork. With no player, a stopped or closed player, or while hidden, the decoder
	// pauses (it keeps its frame and memory, so the same album resumes without a reopen)
	// and nothing new is looked up. After kReleaseAfterIdle of that, the decoder is
	// closed and its memory returned (the next track opens a new one).
	const MotionActivity activity = motionActivity(showing, session, pauseWithMusic_);

	// New track (or new preferred shape): ask the resolver. It cancels older work.
	if (activity.lookup) {
		idle_ = false;
		releasePosted_ = false;
		const std::string identity = session->track.identity();
		const MotionQuality requestedQuality = effectiveMotionQuality(quality_.load(), artworkSize);
		effectiveQuality_.store(requestedQuality);
		const std::string key = identity + (preferred == MotionShape::Portrait ? "\x1fp" : "\x1fs") +
				(requestedQuality == MotionQuality::Maximum ? "m" : "b");
		bool retryMiss = false;
		if (key == requestedKey_) {
			std::lock_guard<std::mutex> lock(mutex_);
			retryMiss = lastMissAt_ != std::chrono::steady_clock::time_point{} &&
				std::chrono::steady_clock::now() - lastMissAt_ > std::chrono::seconds(75);
		}
		if (key != requestedKey_ || retryMiss) {
			requestedKey_ = key;
			MotionQuery q;
			q.artist = session->track.artist;
			q.albumArtist = session->track.albumArtist;
			q.album = session->track.album;
			q.title = session->track.title;
			q.preferred = preferred;
			q.quality = requestedQuality;
			std::lock_guard<std::mutex> lock(mutex_);
			wantedSerial_ = ++serial_;
			wantedIdentity_ = identity;
			lastMissAt_ = {};
			if (loadedIdentity_ != identity)
				loadedIdentity_.clear();
			if (resolver_)
				resolver_->request(wantedSerial_, q);
		}
	} else if (!idle_) {
		// Gone idle (or hidden): a lookup still running or an answer still on its way
		// is for a track nobody will see, so it must not load anything. The next
		// request, when a track plays again, asks afresh (a cache hit for the same album).
		idle_ = true;
		idleSince_ = std::chrono::steady_clock::now();
		requestedKey_.clear();
		std::lock_guard<std::mutex> lock(mutex_);
		wantedSerial_ = ++serial_;
		if (resolver_)
			resolver_->cancel();
	} else if (!releasePosted_ && std::chrono::steady_clock::now() - idleSince_ >= kReleaseAfterIdle) {
		// Unwanted for a while: close the decoder on the resolver thread (ordered with
		// deliveries). It is a no-op if a track was requested again in the meantime.
		releasePosted_ = true;
		std::lock_guard<std::mutex> lock(mutex_);
		if (resolver_ && child_) {
			const uint64_t serial = wantedSerial_;
			resolver_->post([this, serial] { releaseIfStillUnwanted(serial); });
		}
	}

	obs_source_t *child = childRef();
	if (!child)
		return; // nothing loaded (yet, or released)

	// Decoder choice: once a newly loaded video reports its size, a large one moves to
	// hardware decoding (see kSoftwareDecodeMaxPixels). Only while wanted, so this never
	// displaces the idle release job.
	const uint64_t sizeGeneration = loadGeneration_.load();
	if (activity.lookup && sizeGeneration != decoderCheckedGeneration_) {
		const uint64_t w = obs_source_get_width(child), h = obs_source_get_height(child);
		if (w > 0 && h > 0) {
			decoderCheckedGeneration_ = sizeGeneration;
			if (w * h > kSoftwareDecodeMaxPixels) {
				std::lock_guard<std::mutex> lock(mutex_);
				if (resolver_ && child_ == child && !childHardware_)
					resolver_->post([this, child] { switchToHardwareDecode(child); });
			}
		}
	}

	const bool wantPaused = !activity.decode;
	const uint64_t gen = loadGeneration_.load();
	if (wantPaused != appliedPaused_ || gen != appliedGeneration_) {
		const obs_media_state st = obs_source_media_get_state(child);
		if (st == OBS_MEDIA_STATE_PLAYING || st == OBS_MEDIA_STATE_PAUSED) {
			obs_source_media_play_pause(child, wantPaused);
			appliedPaused_ = wantPaused;
			appliedGeneration_ = gen;
		}
	}
	// Short Apple motion loops should continuously advance even when OBS keeps
	// reporting PLAYING. Recover from missing loop transitions and rare stalled
	// decoders without touching the current album's other UI layers.
	const bool shouldRunVideo = activity.decode;
	if (shouldRunVideo) {
		bool loaded = false;
		{
			std::lock_guard<std::mutex> lock(mutex_);
			loaded = !loadedIdentity_.empty();
		}
		if (loaded) {
			const auto now = std::chrono::steady_clock::now();
			const obs_media_state st = obs_source_media_get_state(child);
			const int64_t elapsed = obs_source_media_get_time(child);
			if (gen != lastObservedGeneration_) {
				lastObservedGeneration_ = gen;
				lastObservedMediaTime_ = elapsed;
				lastPlaybackProgressAt_ = now;
			}
			if (elapsed >= 0 && elapsed != lastObservedMediaTime_) {
				lastObservedMediaTime_ = elapsed;
				lastPlaybackProgressAt_ = now;
			}
			if (now - lastDiagnosticsAt_ >= std::chrono::seconds(8)) {
				blog(LOG_INFO, "[tonearm] motion playback: state=%d, elapsed_ms=%lld, duration_ms=%lld, showing=%d",
				     static_cast<int>(st),
				     static_cast<long long>(elapsed),
				     static_cast<long long>(obs_source_media_get_duration(child)), showing ? 1 : 0);
				lastDiagnosticsAt_ = now;
			}
			const bool reachedEnd = st == OBS_MEDIA_STATE_ENDED;
			const bool stopped = st == OBS_MEDIA_STATE_STOPPED &&
					     now - lastPlaybackProgressAt_ >= std::chrono::seconds(7);
			const bool stalled = st == OBS_MEDIA_STATE_PLAYING &&
					    now - lastPlaybackProgressAt_ >= std::chrono::seconds(9);
			if ((reachedEnd || stopped || stalled) &&
			    now - lastRestartAt_ >= std::chrono::seconds(15)) {
				blog(LOG_WARNING, "[tonearm] motion playback %s; attempting bounded restart",
				     reachedEnd ? "ended" : stopped ? "stopped" : "stalled");
				obs_source_media_restart(child);
				lastRestartAt_ = now;
				lastObservedMediaTime_ = -1;
				lastPlaybackProgressAt_ = now;
			}
		}
	}

	obs_source_release(child);
}

MotionFrame MotionPlayer::frame() const
{
	MotionFrame f;
	if (!enabled_)
		return f;
	obs_source_t *child = nullptr;
	{
		std::lock_guard<std::mutex> lock(mutex_);
		if (!child_ || loadedIdentity_.empty())
			return f;
		f.identity = loadedIdentity_;
		child = obs_source_get_ref(child_);
	}
	if (!child)
		return f;
	const obs_media_state st = obs_source_media_get_state(child);
	f.ready = (st == OBS_MEDIA_STATE_PLAYING || st == OBS_MEDIA_STATE_PAUSED) && obs_source_get_width(child) > 0 &&
		  obs_source_get_height(child) > 0 && haveTexture_;
	obs_source_release(child);
	return f;
}

void MotionPlayer::releaseGraphics()
{
	haveTexture_ = false;
	if (texrender_) {
		gs_texrender_destroy(texrender_);
		texrender_ = nullptr;
		texW_ = texH_ = 0;
	}
}

gs_texture_t *MotionPlayer::prepare(const std::vector<DrawOp> &ops, const Rect &box, double t)
{
	if (!enabled_) {
		releaseGraphics();
		return nullptr;
	}
	// Only copy frames while a video is loaded for the shown track. The scene asks for
	// the video op only after `frame().ready`, which needs a first copy, so capture
	// whenever something is loaded, and draw only when the op is present.
	bool loaded;
	{
		std::lock_guard<std::mutex> lock(mutex_);
		loaded = child_ && !loadedIdentity_.empty();
	}
	if (!loaded) {
		haveTexture_ = false;
		captureReportStart_ = -1.0;
		capturedFramesInWindow_ = 0;
		return nullptr;
	}
	const bool wanted = std::any_of(ops.begin(), ops.end(), [](const DrawOp &op) { return op.kind == DrawOp::Kind::Video; });
	obs_source_t *child = childRef();
	if (!child)
		return nullptr;
	// OBS provides already sRGB-encoded RGB for ordinary 8-bit SDR media.
	// Its high-precision SDR format is linear and needs one transfer to match
	// Tonearm's sRGB layers. Inspect actual decoder output rather than assuming
	// HEVC = linear and H.264 = encoded; codecs can have different bit depths.
	const auto videoColorSpace = obs_source_get_color_space(child, 0, nullptr);
	const bool previousTransfer = videoNeedsSrgbEncode_;
	videoNeedsSrgbEncode_ = videoColorSpace == GS_CS_SRGB_16F;
	const uint64_t colorGeneration = loadGeneration_.load();
	if (colorGeneration != loggedTransferGeneration_ || previousTransfer != videoNeedsSrgbEncode_) {
		blog(LOG_INFO, "[tonearm] motion video colorspace=%d; sRGB-encode=%s",
		     static_cast<int>(videoColorSpace), videoNeedsSrgbEncode_ ? "yes" : "no");
		loggedTransferGeneration_ = colorGeneration;
	}
	const uint32_t vw = obs_source_get_width(child), vh = obs_source_get_height(child);
	if (vw == 0 || vh == 0 || box.empty()) {
		obs_source_release(child);
		haveTexture_ = false;
		return nullptr;
	}

	// Preserve native decoded detail until the final compositor draw. Capturing
	// directly at the small overlay box size used to throw away most of the
	// Apple artwork pixels, which became visibly soft when OBS scaled the card.
	// Cap the GPU capture to avoid excessive bandwidth on slower computers;
	// this is a *downscale-only* cap, never an artificial upscale.
	float focusY = 0.5f;
	for (const DrawOp &op : ops)
		if (op.kind == DrawOp::Kind::Video)
			focusY = op.focusY;
	const CropRect crop = coverCrop(static_cast<int>(vw), static_cast<int>(vh), box.w, box.h, focusY);
	// A 2160-pixel GPU copy every frame is wasteful for a 200-400-pixel
	// OBS overlay, even when the source video itself is 2160p. Preserve
	// excellent detail by supersampling at 3x the displayed artwork size,
	// while bounding the GPU pass to 1440p (Maximum) or 1080p (Balanced).
	// This leaves the original high-bitrate decoded Apple video untouched.
	const bool maximum = effectiveQuality_.load() == MotionQuality::Maximum;
	const float requested = std::max(box.w, box.h) * (maximum ? 3.0f : 2.5f);
	const float captureLimit = std::clamp(requested, maximum ? 768.0f : 576.0f,
					     maximum ? 1440.0f : 1080.0f);
	const float captureScale = std::min(1.0f, captureLimit / std::max(crop.w, crop.h));
	const uint32_t tw = std::max(1u, static_cast<uint32_t>(std::lround(crop.w * captureScale)));
	const uint32_t th = std::max(1u, static_cast<uint32_t>(std::lround(crop.h * captureScale)));
	const bool sizeChanged = tw != texW_ || th != texH_;
	const uint64_t gen = loadGeneration_.load();
	if (gen != capturedGeneration_) {
		haveTexture_ = false; // a different video was loaded: never show the old frame
		captureReportStart_ = -1.0;
		capturedFramesInWindow_ = 0;
	}
	// Before the first frame is shown, capture once so the scene can start fading in;
	// after that, copy only while the video is drawn, up to 60 times a second.
	// A paused decoder keeps presenting the same frame, so once that frame has been
	// copied at the current size there is nothing new to capture until playback resumes,
	// the size changes or another video loads (the generation check above).
	const bool pausedFrameHeld = haveTexture_ && !sizeChanged && gen == capturedGeneration_ &&
				     capturedWhilePaused_ && obs_source_media_get_state(child) == OBS_MEDIA_STATE_PAUSED;
	const bool due = !haveTexture_ ||
			 (wanted && !pausedFrameHeld &&
			  (sizeChanged || t < lastCapture_ ||
			   (cadenceFps_.load() > 0.0 ? motionCadenceDue(t, lastCapture_, cadenceFps_.load())
						     : shouldCaptureMotionFrame(t, lastCapture_, kMaxCaptureFps))));
	if (due) {
		if (!texrender_)
			texrender_ = gs_texrender_create(GS_RGBA, GS_ZS_NONE);
		if (!texrender_) {
			// No capture target (out of video memory or a lost device): show the still
			// cover instead of a stale frame, and try again on a later frame.
			haveTexture_ = false;
			obs_source_release(child);
			return nullptr;
		}
		gs_texrender_reset(texrender_);
		if (!gs_texrender_begin(texrender_, tw, th)) {
			haveTexture_ = false; // the held frame may be another size or video; never present it
		} else {
			struct vec4 clear;
			vec4_zero(&clear);
			gs_clear(GS_CLEAR_COLOR, &clear, 0.0f, 0);
			gs_ortho(crop.x, crop.x + crop.w, crop.y, crop.y + crop.h, -100.0f, 100.0f);
			// Explicitly keep the intermediate in the same non-sRGB-write
			// mode as Tonearm's final compositor. Otherwise OBS's inherited
			// framebuffer state can encode an already-encoded 8-bit source.
			const bool previousSrgb = gs_framebuffer_srgb_enabled();
			gs_enable_framebuffer_srgb(false);
			gs_blend_state_push();
			gs_blend_function(GS_BLEND_ONE, GS_BLEND_ZERO);
			obs_source_video_render(child);
			gs_blend_state_pop();
			gs_enable_framebuffer_srgb(previousSrgb);
			gs_texrender_end(texrender_);
			texW_ = tw;
			texH_ = th;
			lastCapture_ = t;
			haveTexture_ = true;
			capturedGeneration_ = gen;
			capturedWhilePaused_ = obs_source_media_get_state(child) == OBS_MEDIA_STATE_PAUSED;
			if (wanted) {
				if (captureReportStart_ < 0.0)
					captureReportStart_ = t;
				++capturedFramesInWindow_;
				const double window = t - captureReportStart_;
				if (window >= 10.0) {
					blog(LOG_INFO, "[tonearm] animation capture performance: %.1f fps, %ux%u px",
					     static_cast<double>(capturedFramesInWindow_) / window, tw, th);
					captureReportStart_ = t;
					capturedFramesInWindow_ = 0;
				}
			}
		}
	}
	obs_source_release(child);
	return wanted && haveTexture_ ? gs_texrender_get_texture(texrender_) : nullptr;
}

} // namespace tonearm
