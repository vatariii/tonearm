// SPDX-License-Identifier: GPL-2.0-or-later
// The Frequency audio tap lease an OBS overlay holds (core/activity.hpp).
#include "check.hpp"

#include "core/activity.hpp"

using namespace tonearm;
using Action = AudioTapLease::Action;

namespace {

// Drives a lease like the OBS source does: one update per 60 fps frame, attaching
// and releasing as told. Records when each attach and release happened.
struct Host {
	AudioTapLease lease;
	bool attached = false;
	int attaches = 0, releases = 0;
	double releasedAt = -1;

	void frame(double t, bool shown, bool frequency = true, bool sourceSelected = true)
	{
		const bool keepable = frequency && sourceSelected;
		switch (lease.update(t, shown && keepable, attached, keepable)) {
		case Action::Attach:
			attached = true;
			++attaches;
			break;
		case Action::Release:
			attached = false;
			++releases;
			releasedAt = t;
			break;
		case Action::None:
			break;
		}
	}

	void run(double from, double to, bool shown, bool frequency = true, bool sourceSelected = true)
	{
		for (double t = from; t <= to + 1e-9; t += 1.0 / 60.0)
			frame(t, shown, frequency, sourceSelected);
	}
};

} // namespace

TEST("audio tap: attaches once while a Frequency overlay is shown")
{
	Host h;
	h.run(0, 5, true);
	CHECK(h.attached);
	CHECK(h.attaches == 1);
	CHECK(h.releases == 0);
}

TEST("audio tap: hidden, it is released just after the two-second grace period, not before")
{
	Host h;
	h.run(0, 1, true);
	h.run(1 + 1.0 / 60.0, 2.99, false); // hidden at about 1.017 s
	CHECK_MSG(h.attached, "still held inside the grace period");
	h.run(3.0, 3.2, false);
	CHECK(!h.attached);
	CHECK(h.releases == 1);
	CHECK(h.releasedAt > 1.0 + AudioTapLease::kGraceSec);
	CHECK(h.releasedAt < 1.0 + AudioTapLease::kGraceSec + 0.05);
}

TEST("audio tap: a quick scene switch keeps the tap instead of re-attaching it")
{
	Host h;
	h.run(0, 1, true);
	h.run(1.01, 2.5, false);
	h.run(2.51, 6, true);
	CHECK(h.attached);
	CHECK(h.attaches == 1);
	CHECK(h.releases == 0);
}

TEST("audio tap: shown again after the release, it attaches again")
{
	Host h;
	h.run(0, 1, true);
	h.run(1.01, 5, false);
	CHECK(!h.attached);
	h.run(5.01, 6, true);
	CHECK(h.attached);
	CHECK(h.attaches == 2);
	CHECK(h.releases == 1);
}

TEST("audio tap: changing the preset or clearing the source releases at once, even while shown")
{
	Host a;
	a.run(0, 1, true);
	a.frame(1.01, true, /*frequency=*/false);
	CHECK(!a.attached);
	CHECK(a.releasedAt == 1.01);

	Host b;
	b.run(0, 1, true);
	b.frame(1.01, true, true, /*sourceSelected=*/false);
	CHECK(!b.attached);
}

TEST("audio tap: never attaches for other presets, without a source, or while hidden")
{
	Host h;
	h.run(0, 2, true, false);
	h.run(2, 4, true, true, false);
	h.run(4, 6, false);
	CHECK(h.attaches == 0);
	CHECK(!h.attached);
}
