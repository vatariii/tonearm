// SPDX-License-Identifier: GPL-2.0-or-later
// v0.4.1 audit remediation: motion activity (TA-003), slider scaling (TA-004),
// decode bounds (TA-007), text bounds (TA-008) and snapshot dedupe (TA-006).
#include "check.hpp"
#include "support.hpp"

#include "core/activity.hpp"
#include "core/media.hpp"
#include "core/style.hpp"
#include "core/text_limits.hpp"
#include "media/image_bounds.hpp"

#include <string>

using namespace tonearm;

namespace {
MediaSession session(PlaybackStatus status, const char *title = "Song")
{
	MediaSession s;
	s.appId = "player";
	s.status = status;
	s.track.title = title;
	return s;
}
} // namespace

TEST("motion activity: decodes only while shown with a playing (or unpaused) track")
{
	const MediaSession playing = session(PlaybackStatus::Playing);
	const MediaSession paused = session(PlaybackStatus::Paused);
	const MediaSession stopped = session(PlaybackStatus::Stopped);
	const MediaSession unknown = session(PlaybackStatus::Unknown);
	const MediaSession empty = session(PlaybackStatus::Playing, "");

	MotionActivity a = motionActivity(true, &playing, true);
	CHECK(a.lookup && a.decode);
	a = motionActivity(false, &playing, true);
	CHECK(!a.lookup && !a.decode); // hidden in OBS
	a = motionActivity(true, nullptr, false);
	CHECK(!a.lookup && !a.decode); // no session at all (TA-003)
	a = motionActivity(true, &stopped, false);
	CHECK(!a.lookup && !a.decode); // stopped player (TA-003)
	a = motionActivity(true, &empty, false);
	CHECK(!a.lookup && !a.decode); // session without metadata
	a = motionActivity(true, &paused, true);
	CHECK(a.lookup && !a.decode); // paused with "pause with music"
	a = motionActivity(true, &paused, false);
	CHECK(a.lookup && a.decode); // keeps looping when not following pause
	a = motionActivity(true, &unknown, true);
	CHECK(a.lookup && a.decode); // unknown status with metadata still shows the track
}

TEST("style sliders: corner radius keeps its 0..200 range; surface sliders clamp to 0..100")
{
	CHECK_NEAR(sliderFraction(150, kCornerRadiusMaxPercent), 1.5f, 1e-6);
	CHECK_NEAR(sliderFraction(200, kCornerRadiusMaxPercent), 2.0f, 1e-6);
	CHECK_NEAR(sliderFraction(10000, kCornerRadiusMaxPercent), 2.0f, 1e-6);
	CHECK_NEAR(sliderFraction(-5, kCornerRadiusMaxPercent), 0.0f, 1e-6);
	CHECK_NEAR(sliderFraction(55, kSurfaceSliderMaxPercent), 0.55f, 1e-6);
	CHECK_NEAR(sliderFraction(10000, kSurfaceSliderMaxPercent), 1.0f, 1e-6);
	CHECK_NEAR(sliderFraction(-10000, kSurfaceSliderMaxPercent), 0.0f, 1e-6);
}

TEST("decode bounds: real artwork decodes; hostile dimensions are refused before allocation")
{
	DecodePlan p = planDecode(3000, 3000, 0);
	CHECK(p.ok && !p.scale && p.width == 3000 && p.height == 3000);
	p = planDecode(3000, 3000, 512);
	CHECK(p.ok && p.scale && p.width == 512 && p.height == 512);
	p = planDecode(8192, 4096, 0);
	CHECK(p.ok && p.scale && p.width == 4096 && p.height == 2048);
	p = planDecode(1, 8192, 64);
	CHECK(p.ok && p.width == 1 && p.height == 64);
	CHECK(!planDecode(0, 100, 0).ok);
	CHECK(!planDecode(8193, 10, 0).ok);
	CHECK(!planDecode(8192, 8192, 0).ok);          // 64 Mpx: over the pixel budget
	CHECK(!planDecode(65535, 65535, 0).ok);        // PNG/JPEG header maximums
	CHECK(!planDecode(0xFFFFFFFFull, 0xFFFFFFFFull, 0).ok);
}

TEST("text bounds: ordinary titles are untouched; huge or invalid input is shortened safely")
{
	const std::string title = "Bohemian Rhapsody \xE2\x80\x93 Remastered 2011 (Live Aid) \xF0\x9F\x8E\xB8";
	CHECK(boundTextInput(title) == title);
	const std::string longTitle(600, 'a');
	CHECK(boundTextInput(longTitle) == longTitle); // long but real titles still scroll in full

	const std::string huge(1 << 20, 'x');
	const std::string bounded = boundTextInput(huge);
	CHECK(bounded.size() <= kMaxTextBytes + 3);
	CHECK(bounded.compare(bounded.size() - 3, 3, "\xE2\x80\xA6") == 0);

	// Invalid UTF-8 becomes U+FFFD, never passed through raw.
	CHECK(boundTextInput("a\xFF" "b") == "a\xEF\xBF\xBD" "b");
	CHECK(boundTextInput("\xC0\xAF") == "\xEF\xBF\xBD\xEF\xBF\xBD"); // overlong '/'
	CHECK(boundTextInput("\xED\xA0\x80") == "\xEF\xBF\xBD\xEF\xBF\xBD\xEF\xBF\xBD"); // surrogate

	// A cut never splits a code point or separates a combining mark from its base.
	std::string accents;
	while (accents.size() < kMaxTextBytes + 100)
		accents += "e\xCC\x81"; // e + COMBINING ACUTE ACCENT
	const std::string cut = boundTextInput(accents);
	const std::string body = cut.substr(0, cut.size() - 3);
	CHECK(body.size() % 3 == 0); // whole "e + accent" pairs only
}

TEST("text bounds: a pathological marquee title renders within the run limits")
{
	FontSpec f;
	f.sizePx = 48;
	const std::string huge(200000, 'W');
	const TextRun marquee = testsupport::text().render(huge, f, Color{1, 1, 1, 1}, 400, /*ellipsize=*/false, 100000);
	CHECK(marquee.image.width() <= kMaxTextRunPx);
	CHECK(marquee.image.height() <= kMaxTextRunPx);
	CHECK(marquee.pad <= kMaxTextPad);
	const TextRun fitted = testsupport::text().render(huge, f, Color{1, 1, 1, 1}, 400, /*ellipsize=*/true, 4);
	CHECK(fitted.image.width() <= 400 + 2 * 4 + 2);
	const TextMetrics m = testsupport::text().measure(huge, f);
	CHECK(m.width > 0);
	// A normal title is unaffected.
	const TextRun normal = testsupport::text().render("Hello", f, Color{1, 1, 1, 1}, 0, false, 4);
	CHECK(normal.image.width() > 0 && !normal.truncated);
}

TEST("snapshot dedupe: a periodic refresh that changes nothing is recognised")
{
	const auto now = Clock::now();
	MediaSnapshot a;
	a.state = ProviderState::Ready;
	a.systemCurrentAppId = "player";
	MediaSession s = session(PlaybackStatus::Playing);
	s.timeline.known = true;
	s.timeline.durationSec = 200;
	s.timeline.positionSec = 10;
	s.timeline.sampledAt = now;
	a.sessions.push_back(s);

	MediaSnapshot b = a;
	b.sessions[0].version = 99; // version bumps alone are not a visible change
	CHECK(sameForDisplay(a, b, now));
	// Re-sampled one second later at the predicted position: same display.
	b.sessions[0].timeline.positionSec = 11;
	b.sessions[0].timeline.sampledAt = now + std::chrono::seconds(1);
	CHECK(sameForDisplay(a, b, now + std::chrono::seconds(1)));
	// A seek is a change.
	b.sessions[0].timeline.positionSec = 60;
	CHECK(!sameForDisplay(a, b, now + std::chrono::seconds(1)));
	b = a;
	b.sessions[0].status = PlaybackStatus::Paused;
	CHECK(!sameForDisplay(a, b, now));
	b = a;
	b.sessions[0].track.title = "Other";
	CHECK(!sameForDisplay(a, b, now));
	b = a;
	b.sessions[0].track.artworkHash = 7;
	CHECK(!sameForDisplay(a, b, now));
	b = a;
	b.sessions.clear();
	CHECK(!sameForDisplay(a, b, now));
	b = a;
	b.state = ProviderState::Unavailable;
	CHECK(!sameForDisplay(a, b, now));
}
