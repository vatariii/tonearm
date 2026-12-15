# Thirty presets: development ledger

Branch `feature/thirty-presets`, from `main` at `04caed9`. Durable record of the 30-preset collection run. Not a release note: nothing here is merged, tagged or released.

## Scope

- The handoff asked for 21 new presets on top of "9 existing". `main` already had **10** (Arcade shipped in 0.4.2), so 21 would have made 31.
- On the user's instruction, **Ribbon was cut**. 20 new presets + 10 existing = **30 presets**, × 4 layouts = **120 combinations**.
- The 10 existing presets keep their ids, order, defaults and drawing code. Only shared plumbing changed (a guard in `raster.cpp`, the audio tap's new waveform path).

## Registry (30)

| # | id | Name | Origin | Audio | Compact | Expanded | Square | Vertical | Design idea |
|---|---|---|---|---|---|---|---|---|---|
| 1 | `glass` | Glass | existing | – | 460×100 | 600×196 | 360×360 | 300×460 | unchanged |
| 2 | `minimal` | Minimal | existing | – | 420×88 | 600×164 | 360×360 | 300×460 | unchanged |
| 3 | `neon` | Neon | existing | – | 460×100 | 600×196 | 360×360 | 300×460 | unchanged |
| 4 | `editorial` | Editorial | existing | – | 480×108 | 600×212 | 360×360 | 300×500 | unchanged |
| 5 | `turntable` | Turntable | existing | – | 540×132 | 650×220 | 400×400 | 340×540 | unchanged |
| 6 | `apex` | Apex | existing | – | 500×104 | 640×184 | 380×380 | 320×480 | unchanged |
| 7 | `halo` | Halo | existing | – | 500×100 | 640×180 | 380×380 | 320×500 | unchanged |
| 8 | `frequency` | Frequency | existing | Spectrum | 520×100 | 680×188 | 380×380 | 320×500 | unchanged |
| 9 | `chromatic` | Chromatic | existing | – | 520×116 | 640×200 | 380×380 | 320×500 | unchanged |
| 10 | `arcade` | Arcade | existing | – | 500×112 | 640×196 | 380×380 | 320×500 | unchanged |
| 11 | `capsule` | Capsule | new | – | 520×120 | 640×212 | 380×380 | 320×440 | the open island is `card`; the resting pill sits inside it. |
| 12 | `mosaic` | Mosaic | new | – | 520×120 | 660×196 | 380×380 | 320×520 | separate tiles with transparent gutters. |
| 13 | `aura` | Aura | new | – | 520×124 | 660×204 | 380×380 | 320×470 | a crisp cover overlapping a soft panel made of its own light. |
| 14 | `gallery` | Gallery | new | – | 520×124 | 660×212 | 380×380 | 320×450 | a matted, framed cover and a wall caption. |
| 15 | `index` | Index | new | – | 520×112 | 640×188 | 380×380 | 320×450 | a catalog record on a baseline grid with an index stripe. |
| 16 | `column` | Column | new | – | 520×116 | 660×200 | 400×400 | 320×460 | an art column and a type column on either side of one continuous seam. |
| 17 | `cassette` | Cassette | new | – | 520×128 | 640×232 | 380×380 | 320×520 | a shell with a label, a window and two reels (and a J-card above it |
| 18 | `jewel` | Jewel | new | – | 520×124 | 660×212 | 380×380 | 320×420 | a clear case with its disc slipping out from behind it. |
| 19 | `radio` | Radio | new | – | 540×124 | 680×212 | 380×380 | 320×520 | a receiver faceplate with a display window and a tuning-style dial. |
| 20 | `terminal` | Terminal | new | – | 520×112 | 660×196 | 380×380 | 320×450 | monospaced fields, a status prompt and character-cell progress. |
| 21 | `broadcast` | Broadcast | new | – | 540×112 | 680×176 | 380×380 | 320×500 | a stepped lower third - title plate over an offset secondary band. |
| 22 | `metro` | Metro | new | – | 520×120 | 660×196 | 380×380 | 320×450 | a route line whose playhead is the real elapsed fraction. |
| 23 | `paper` | Paper | new | – | 520×124 | 660×212 | 380×380 | 320×460 | a printed clipping with a mounted photograph and margin rules. |
| 24 | `kinetic` | Kinetic | new | – | 540×120 | 680×204 | 380×380 | 320×520 | type as the hero, the artist set on an accent block. |
| 25 | `oscillo` | Oscillo | new | Waveform | 540×112 | 700×196 | 380×380 | 320×520 | cover, type and an inset scope showing the selected source's waveform. |
| 26 | `duotone` | Duotone | new | – | 520×120 | 660×200 | 380×380 | 320×520 | two solid fields; the cover sits in one, the type in the other. |
| 27 | `parallax` | Parallax | new | – | 520×128 | 660×212 | 380×380 | 320×480 | an ambient plate, an offset slab under the cover and a text plane. |
| 28 | `cutout` | Cutout | new | – | 520×120 | 660×200 | 380×380 | 320×500 | no card; cover, type and rail float on their own. |
| 29 | `cinema` | Cinema | new | – | 540×124 | 700×212 | 380×380 | 320×490 | the cover as a held frame in a matte, and a quiet title card. |
| 30 | `ticket` | Ticket | new | – | 540×124 | 680×212 | 380×380 | 320×480 | a body and a stub on either side of a perforated seam with real notches. |

Sizes are the default source sizes in px, shadow room included (`defaultSize` in `src/core/style.cpp`).

## Combination ledger: new presets (80)

Every row: laid out by `tests/test_studio.cpp` (title and artist present, art inside the canvas, no text over art except Cutout, no title/artist overlap, panels inside the canvas), frame built through play, pause and a track change with finite values and no per-frame raster, rendered at default size on the CPU compositor and reviewed by eye on its sheet.

| Preset | Layout | Size | Result | Note |
|---|---|---|---|---|
| Capsule | Compact | 520×120 | Pass |  |
| Capsule | Expanded | 640×212 | Pass |  |
| Capsule | Square | 380×380 | Pass |  |
| Capsule | Vertical | 320×440 | Pass | Long titles scroll (marquee) in the narrow island |
| Mosaic | Compact | 520×120 | Pass |  |
| Mosaic | Expanded | 660×196 | Pass |  |
| Mosaic | Square | 380×380 | Pass | Art tile keeps the card radius (see Limitations) |
| Mosaic | Vertical | 320×520 | Pass |  |
| Aura | Compact | 520×124 | Pass |  |
| Aura | Expanded | 660×204 | Pass |  |
| Aura | Square | 380×380 | Pass |  |
| Aura | Vertical | 320×470 | Pass |  |
| Gallery | Compact | 520×124 | Pass |  |
| Gallery | Expanded | 660×212 | Pass |  |
| Gallery | Square | 380×380 | Pass |  |
| Gallery | Vertical | 320×450 | Pass |  |
| Index | Compact | 520×112 | Pass |  |
| Index | Expanded | 640×188 | Pass |  |
| Index | Square | 380×380 | Pass | Catalog layout: cover top-left, open field to its right (deliberate, see Limitations) |
| Index | Vertical | 320×450 | Pass |  |
| Column | Compact | 520×116 | Pass |  |
| Column | Expanded | 660×200 | Pass |  |
| Column | Square | 400×400 | Pass | Cover is a wide cropped window above the seam |
| Column | Vertical | 320×460 | Pass |  |
| Cassette | Compact | 520×128 | Pass |  |
| Cassette | Expanded | 640×232 | Pass | Times read as a counter on the label |
| Cassette | Square | 380×380 | Pass |  |
| Cassette | Vertical | 320×520 | Pass |  |
| Jewel | Compact | 520×124 | Pass |  |
| Jewel | Expanded | 660×212 | Pass |  |
| Jewel | Square | 380×380 | Pass |  |
| Jewel | Vertical | 320×420 | Pass |  |
| Radio | Compact | 540×124 | Pass |  |
| Radio | Expanded | 680×212 | Pass |  |
| Radio | Square | 380×380 | Pass |  |
| Radio | Vertical | 320×520 | Pass |  |
| Terminal | Compact | 520×112 | Pass |  |
| Terminal | Expanded | 660×196 | Pass |  |
| Terminal | Square | 380×380 | Pass |  |
| Terminal | Vertical | 320×450 | Pass |  |
| Broadcast | Compact | 540×112 | Pass |  |
| Broadcast | Expanded | 680×176 | Pass |  |
| Broadcast | Square | 380×380 | Pass | No card; plate and band float, album may scroll in the band |
| Broadcast | Vertical | 320×500 | Pass |  |
| Metro | Compact | 520×120 | Pass |  |
| Metro | Expanded | 660×196 | Pass |  |
| Metro | Square | 380×380 | Pass |  |
| Metro | Vertical | 320×450 | Pass |  |
| Paper | Compact | 520×124 | Pass |  |
| Paper | Expanded | 660×212 | Pass |  |
| Paper | Square | 380×380 | Pass | Accent rule beside the photograph is the printed-column detail |
| Paper | Vertical | 320×460 | Pass |  |
| Kinetic | Compact | 540×120 | Pass | Gaps compress so title, artist block and rail fit |
| Kinetic | Expanded | 680×204 | Pass |  |
| Kinetic | Square | 380×380 | Pass |  |
| Kinetic | Vertical | 320×520 | Pass |  |
| Oscillo | Compact | 540×112 | Pass |  |
| Oscillo | Expanded | 700×196 | Pass |  |
| Oscillo | Square | 380×380 | Pass | Long title scrolls beside the cover |
| Oscillo | Vertical | 320×520 | Pass |  |
| Duotone | Compact | 520×120 | Pass |  |
| Duotone | Expanded | 660×200 | Pass |  |
| Duotone | Square | 380×380 | Pass | Long title scrolls; cover sits left in the colour field |
| Duotone | Vertical | 320×520 | Pass |  |
| Parallax | Compact | 520×128 | Pass |  |
| Parallax | Expanded | 660×212 | Pass |  |
| Parallax | Square | 380×380 | Pass |  |
| Parallax | Vertical | 320×480 | Pass |  |
| Cutout | Compact | 520×120 | Pass |  |
| Cutout | Expanded | 660×200 | Pass |  |
| Cutout | Square | 380×380 | Pass |  |
| Cutout | Vertical | 320×500 | Pass |  |
| Cinema | Compact | 540×124 | Pass |  |
| Cinema | Expanded | 700×212 | Pass |  |
| Cinema | Square | 380×380 | Pass | Long title scrolls in the title card |
| Cinema | Vertical | 320×490 | Pass | Long title scrolls in the title card |
| Ticket | Compact | 540×124 | Pass |  |
| Ticket | Expanded | 680×212 | Pass |  |
| Ticket | Square | 380×380 | Pass |  |
| Ticket | Vertical | 320×480 | Pass |  |

The 40 existing combinations were re-rendered as regression sheets (`sheets/regression/` in the evidence ZIP) and compared by eye with their 0.4.2 look; the existing unit tests for them (layout, transition, audit bounds, Arcade) pass unchanged.
## Design rubric

Each new preset was held to the same five tests during review:

1. **One idea.** It reads as an object or genre (a cassette, a ticket, a lower third, a metro line), not as a recoloured card. No two presets share a silhouette at thumbnail size (see the overview sheet).
2. **Type first.** The title is the brightest, largest text. Secondary text keeps at least 4.5:1 against its own surface and accents at least 3:1 (`ensureContrast`); Broadcast checks its accent against its plate.
3. **Same content, four shapes.** Compact, expanded, square and vertical each carry title, artist and progress; album and times appear where there is room. Nothing overlaps, nothing leaves the canvas.
4. **Motion with a reason.** Each preset has its own track change (wipe, fade-through, reveal, rise, tuck) and at most one idle motion tied to playback (reels, disc, Oscillo trace, Capsule open/rest). Paused means still. With Reduce motion, Capsule stays a pill, the reels and disc stop, and Oscillo's trace updates at 12 Hz instead of 30.
5. **Cheap.** All drawing is static layers made once per track or resize, then GPU parameters per frame. No per-frame raster, no new decoders, no new threads.

## Motion and resource notes

- Idle motion: Cassette reels (counter-clockwise at constant tape speed, so the emptier reel turns faster as the track plays), Jewel disc (0.5 rad/s), Oscillo trace (held at 30 Hz, 12 Hz with reduce motion), Capsule opens for a new track or resume and rests as a pill after ~4 s. Everything else is still between track changes.
- `studioAnimating` reports motion only while one of those is actually moving, so OBS stops redrawing an idle card as before.
- Oscillo's waveform uses the existing audio tap: one tap per source, shared by subscribers; the FFT runs only when a Frequency subscriber exists and the waveform only when an Oscillo subscriber exists. A 1024-sample window from a 2048 block, 192 columns, zero-crossing phase lock so the trace does not jitter.

## Audio and privacy

- `usesAudio()` is true only for Frequency and Oscillo; every other preset never subscribes.
- The default audio source stays **None**. Nothing captures a microphone or desktop audio by itself.
- Samples stay in memory in the tap's ring; nothing is recorded, written to disk or sent anywhere. The OBS audio callback is unchanged: it only copies into the ring, with no locks, allocation or logging. Spectrum and waveform analysis run on the tap's existing worker thread.
- The settings page shows a short note under Oscillo saying this.

## Checks run

| Check | Result |
|---|---|
| Unit tests, llvm-mingw 20261104 (clang, `-Wall -Wextra`), Release and Debug | 186 of 186 pass, including 8 new studio tests; no warnings from new code |
| Full plugin build against OBS 33.0.1 headers with llvm-mingw (diagnostic, SMTC stubbed) | Compiles and links `tonearm.dll`; only pre-existing warnings in untouched files |
| CPU renders of all 120 combinations at default size | 20 new sheets + 10 regression sheets + 30-preset overview, reviewed by eye |
| Motion strips | Track change for all 20 new presets; Capsule open/rest; Cassette, Jewel and Oscillo playing |
| Fixes from review | Vertical dead space (12 presets shortened), Cassette times, Kinetic compact overflow, Gallery/Cutout progress and time alignment, Column square, Duotone stray notch lines, Terminal header rule, Broadcast accent contrast, Aura/Paper/Kinetic/Cinema/Radio/Column margins that dropped the cover, an empty-card crash on degenerate canvases in `raster.cpp` |

## Not verified

- **MSVC** (`/W4`, the release compiler) was not run locally; the GitHub Actions Windows job is the first MSVC build of this code.
- **The plugin was not loaded in OBS.** No GPU-side check of the new presets, no frame-time or GPU-load measurement, no live audio for Oscillo (its tests use synthetic signals).
- Linux CI builds `audio-tap.cpp` into its smoke test; the local build was Windows-only.
- No soak or long-run test, by request.

## Known limitations and judgement calls

- **Index square** puts the cover top-left with open field to its right. It reads as a catalog card and was kept; a centred variant is easy if preferred.
- **Mosaic** art tiles use the card radius rather than a separate art radius (a TODO in `layout_studio.cpp`).
- **Paper square** has a short accent rule beside the photograph as the "printed column"; it can look like a stray line at a glance.
- Long titles scroll (the existing marquee) in narrow studio layouts: Capsule vertical, Duotone square, Oscillo square, Cinema square and vertical.
- README, `docs/media/` previews and the release notes still describe ten presets. They should be regenerated after review, not before.

## Evidence

The evidence ZIP (`Tonearm_30_Presets_Evidence.zip`, kept outside the repo) holds the overview, 20 new and 10 regression sheets, the motion strips, the unit-test log and this ledger. A few previews are committed in `docs/dev/thirty-presets/` so the branch can be reviewed on GitHub.

## Previews

![All 30 presets as square cards](thirty-presets/00-overview-30-presets.webp)

![capsule in compact, expanded, square and vertical](thirty-presets/01-capsule.webp)

![mosaic in compact, expanded, square and vertical](thirty-presets/02-mosaic.webp)

![aura in compact, expanded, square and vertical](thirty-presets/03-aura.webp)

![gallery in compact, expanded, square and vertical](thirty-presets/04-gallery.webp)

![index in compact, expanded, square and vertical](thirty-presets/05-index.webp)

![column in compact, expanded, square and vertical](thirty-presets/06-column.webp)

![cassette in compact, expanded, square and vertical](thirty-presets/07-cassette.webp)

![jewel in compact, expanded, square and vertical](thirty-presets/08-jewel.webp)

![radio in compact, expanded, square and vertical](thirty-presets/09-radio.webp)

![terminal in compact, expanded, square and vertical](thirty-presets/10-terminal.webp)

![broadcast in compact, expanded, square and vertical](thirty-presets/11-broadcast.webp)

![metro in compact, expanded, square and vertical](thirty-presets/12-metro.webp)

![paper in compact, expanded, square and vertical](thirty-presets/13-paper.webp)

![kinetic in compact, expanded, square and vertical](thirty-presets/14-kinetic.webp)

![oscillo in compact, expanded, square and vertical](thirty-presets/15-oscillo.webp)

![duotone in compact, expanded, square and vertical](thirty-presets/16-duotone.webp)

![parallax in compact, expanded, square and vertical](thirty-presets/17-parallax.webp)

![cutout in compact, expanded, square and vertical](thirty-presets/18-cutout.webp)

![cinema in compact, expanded, square and vertical](thirty-presets/19-cinema.webp)

![ticket in compact, expanded, square and vertical](thirty-presets/20-ticket.webp)

