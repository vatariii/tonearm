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
| 11 | `capsule` | Capsule | new | – | 520×120 | 640×212 | 380×380 | 320×440 | an island that opens for a new track and rests as a pill: one continuous, interruptible morph on fixed bounds. |
| 12 | `mosaic` | Mosaic | new | – | 520×120 | 660×196 | 380×380 | 320×468 | separate tiles with transparent gutters; a cover-toned meta tile and an inset rail. |
| 13 | `aura` | Aura | new | – | 520×124 | 660×204 | 380×380 | 320×470 | a crisp cover overlapping a panel made from a softened crop of the cover itself. |
| 14 | `gallery` | Gallery | new | – | 520×124 | 660×228 | 380×380 | 320×450 | a cool plaster wall, a dark frame with a proper mat, and a wall label. |
| 15 | `index` | Index | new | – | 520×112 | 640×188 | 380×380 | 320×450 | an archival catalogue card: a ruled data grid with real field labels and a registration stripe. |
| 16 | `column` | Column | new | – | 520×116 | 660×200 | 400×400 | 320×484 | a slim colour spine; the whole cover and the type on one axis. |
| 17 | `cassette` | Cassette | new | – | 520×128 | 640×256 | 380×380 | 320×520 | a shell with bevels, screws, a head opening and a window with real tape; a J-card behind it in Square/Vertical. |
| 18 | `jewel` | Jewel | new | – | 520×124 | 660×212 | 380×380 | 320×420 | a clear case; a silver disc whose orientation cues turn under fixed iridescent light. |
| 19 | `radio` | Radio | new | – | 540×124 | 680×212 | 380×380 | 320×520 | a brushed-aluminium receiver: smoked-glass display and a calibrated scale with an accent needle. |
| 20 | `terminal` | Terminal | new | – | 520×112 | 660×196 | 380×380 | 320×450 | a character-cell interface: viewport, key column, prompt and cell progress. |
| 21 | `broadcast` | Broadcast | new | – | 540×112 | 680×176 | 380×380 | 320×500 | a stepped lower third: a dark title plate over a light band with artist, album and times. |
| 22 | `metro` | Metro | new | – | 520×120 | 660×196 | 380×380 | 320×450 | a route line whose playhead is the real elapsed fraction; terminals carry the times. |
| 23 | `paper` | Paper | new | – | 520×124 | 660×212 | 380×380 | 320×460 | warm newsprint: an unframed printed photograph, a masthead rule and editorial ink. |
| 24 | `kinetic` | Kinetic | new | – | 540×120 | 680×204 | 380×380 | 320×520 | type as the hero, the artist set on an accent block. |
| 25 | `oscillo` | Oscillo | new | Waveform | 540×112 | 700×196 | 380×380 | 320×520 | cover, type and an inset scope showing the selected source's real waveform. |
| 26 | `duotone` | Duotone | new | – | 520×120 | 660×200 | 380×380 | 320×450 | two curated solid fields; the cover in one, the type in the other, progress on the seam. |
| 27 | `parallax` | Parallax | new | – | 520×128 | 660×212 | 380×380 | 320×480 | three planes: a back plate, the raised cover with its cast shadow, a text plane crossing the plate's edge. |
| 28 | `cutout` | Cutout | new | – | 520×120 | 660×200 | 380×380 | 320×500 | no card; cover, type and rail float on their own with a tight dark halo. |
| 29 | `cinema` | Cinema | new | – | 540×124 | 700×212 | 380×380 | 320×548 | the whole cover held in a letterbox (a matted poster in Vertical), credits-style title card. |
| 30 | `ticket` | Ticket | new | – | 540×124 | 680×212 | 380×380 | 320×480 | light printed stock: a body and a stub either side of a punched perforation with real notches. |

Sizes are the default source sizes in px, shadow room included (`defaultSize` in `src/core/style.cpp`).

## Combination ledger: new presets (80)

Every row: laid out by `tests/test_studio.cpp` (title and artist present, art inside the canvas, no text over art except Cutout, no title/artist overlap, panels inside the canvas), frame built through play, pause and a track change with finite values and no per-frame raster, rendered at default size on the CPU compositor and reviewed by eye on its sheet.

| Preset | Layout | Size | Result | Note |
|---|---|---|---|---|
| Capsule | Compact | 520×120 | Pass |  |
| Capsule | Expanded | 640×212 | Pass |  |
| Capsule | Square | 380×380 | Pass | Open island about 0.92 wide-to-tall (was portrait) |
| Capsule | Vertical | 320×440 | Pass | Long titles scroll (marquee) in the narrow island |
| Mosaic | Compact | 520×120 | Pass |  |
| Mosaic | Expanded | 660×196 | Pass |  |
| Mosaic | Square | 380×380 | Pass | Art tile keeps the card radius (see Limitations) |
| Mosaic | Vertical | 320×468 | Pass |  |
| Aura | Compact | 520×124 | Pass |  |
| Aura | Expanded | 660×204 | Pass |  |
| Aura | Square | 380×380 | Pass |  |
| Aura | Vertical | 320×470 | Pass |  |
| Gallery | Compact | 520×124 | Pass |  |
| Gallery | Expanded | 660×228 | Pass |  |
| Gallery | Square | 380×380 | Pass |  |
| Gallery | Vertical | 320×450 | Pass |  |
| Index | Compact | 520×112 | Pass |  |
| Index | Expanded | 640×188 | Pass |  |
| Index | Square | 380×380 | Pass | Cover with elapsed/remaining beside it, the ruled record below; labels 10.5u semibold at 6:1 (final polish) |
| Index | Vertical | 320×450 | Pass | Two-line title when it fits; larger labels (final polish) |
| Column | Compact | 520×116 | Pass |  |
| Column | Expanded | 660×200 | Pass |  |
| Column | Square | 400×400 | Pass | Rebuilt (final polish): whole cover centred in a cover-toned band, 16u spine, no dark gap above the title |
| Column | Vertical | 320×484 | Pass | Spine 13u (was 18u) |
| Cassette | Compact | 520×128 | Pass |  |
| Cassette | Expanded | 640×256 | Pass | Times read as a counter on the label |
| Cassette | Square | 380×380 | Pass | Two-line titles break only at spaces and never ellipsize line one (final polish) |
| Cassette | Vertical | 320×520 | Pass |  |
| Jewel | Compact | 520×124 | Pass | Disc shows 4u more |
| Jewel | Expanded | 660×212 | Pass |  |
| Jewel | Square | 380×380 | Pass |  |
| Jewel | Vertical | 320×420 | Pass | Two-line title |
| Radio | Compact | 540×124 | Pass |  |
| Radio | Expanded | 680×212 | Pass |  |
| Radio | Square | 380×380 | Pass | Two-line title; dark chamfer outside the lit edge for white scenes |
| Radio | Vertical | 320×520 | Pass |  |
| Terminal | Compact | 520×112 | Pass |  |
| Terminal | Expanded | 660×196 | Pass |  |
| Terminal | Square | 380×380 | Pass | Title first; times at the ends of the cell bar; larger key rows (final polish) |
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
| Paper | Square | 380×380 | Pass | Long artists take two lines (final polish) |
| Paper | Vertical | 320×460 | Pass |  |
| Kinetic | Compact | 540×120 | Pass | Gaps compress so title, artist block and rail fit; title tracking −1.5% |
| Kinetic | Expanded | 680×204 | Pass | Title tracking −1.5% |
| Kinetic | Square | 380×380 | Pass |  |
| Kinetic | Vertical | 320×520 | Pass |  |
| Oscillo | Compact | 540×112 | Pass |  |
| Oscillo | Expanded | 700×196 | Pass | Scope 0.32 of the width (was 0.42): more room for the title |
| Oscillo | Square | 380×380 | Pass | Cover 0.43 of the width, 12u gap; two-line title |
| Oscillo | Vertical | 320×520 | Pass |  |
| Duotone | Compact | 520×120 | Pass | Inset 3u progress in the pale field (all four layouts) |
| Duotone | Expanded | 660×200 | Pass |  |
| Duotone | Square | 380×380 | Pass | Progress inset in the pale field (no seam bar); 1u rim on near-black covers |
| Duotone | Vertical | 320×450 | Pass |  |
| Parallax | Compact | 520×128 | Pass |  |
| Parallax | Expanded | 660×212 | Pass |  |
| Parallax | Square | 380×380 | Pass |  |
| Parallax | Vertical | 320×480 | Pass | Back plate runs 7u further past the cover |
| Cutout | Compact | 520×120 | Pass | 1.5–3 px dark stroke on all text (final polish) |
| Cutout | Expanded | 660×200 | Pass |  |
| Cutout | Square | 380×380 | Pass |  |
| Cutout | Vertical | 320×500 | Pass |  |
| Cinema | Compact | 540×124 | Pass |  |
| Cinema | Expanded | 700×212 | Pass |  |
| Cinema | Square | 380×380 | Pass | Letterbox about 19% taller (1.6:1 frame) |
| Cinema | Vertical | 320×548 | Pass | Long title scrolls in the title card |
| Ticket | Compact | 540×124 | Pass |  |
| Ticket | Expanded | 680×212 | Pass |  |
| Ticket | Square | 380×380 | Pass |  |
| Ticket | Vertical | 320×480 | Pass |  |

The 40 existing combinations were re-rendered as regression sheets (`sheets/regression/` in the evidence ZIP) and compared by eye with their 0.4.2 look; the existing unit tests for them (layout, transition, audit bounds, Arcade) pass unchanged.
## Studio refinement pass (final handoff)

One coordinated pass over the twenty studio presets after the post-Gemini handoff. The ten original presets are untouched: their four-layout CPU sheets are pixel-identical to `2aaa4fd`. Shared plumbing that changed is opt-in per preset (it does nothing for the original ten):

- **Two-line titles.** A studio layout may set `Layout::titleWrap`; when the title is too wide, the rasterizer lays out again with `titleLines = 2` and keeps the result only if artist and album stay visible and the title has a word break. Otherwise the single line and the existing marquee/ellipsis stay.
- **Field labels** (`Layout::labels`) for Index and Terminal: real labels (artist, album, elapsed, remaining), never invented data.
- `coverCrop` (Aura's panel): a softened crop of the cover, made once per track.

| Preset | What changed |
|---|---|
| Capsule | Critically damped spring morph (no crossfade) on fixed bounds, interruptible; island text clipped to the morphing body. Square is a portrait island; titles wrap in Expanded/Square/Vertical. The 4 s open/rest stays. |
| Mosaic | Art radius capped, gutters 6/8/10, meta tile toned from the cover, the rail an inset instrument. Square's time tile: remaining over elapsed. |
| Aura | Panel made from a softened crop of the cover over a dominant-colour floor and scrim; Expanded panel 0.8 of the cover. |
| Gallery | Cool plaster wall, dark frame, proper mat; two-line labels in Expanded/Square/Vertical. Expanded height 212→228. |
| Index | Rebuilt in all four layouts as a ruled data grid with real field labels and a registration stripe. |
| Column | 18u spine (was 30u). Square: the whole cover (no wide crop) over a tonal extension band. Vertical: the cover the field's full width, type directly under it. Compact/Expanded seam a 1u hairline. |
| Cassette | Rebuilt shell (bevels, five screws, foot with head opening, recessed window, tape span), a counter box in Expanded, a J-card behind the shell in Square/Vertical. Tape packs follow elapsed time. Expanded height 232→256. |
| Jewel | Silver disc with mirror band and matrix/accent arcs that turn; the iridescent sheen is a separate fixed layer. Case thickness, blurred contact shadow. |
| Radio | The decorative knob is gone. Brushed-aluminium plate, smoked-glass display with amber backlight, 41-tick calibrated scale, needle glow in the accent. |
| Terminal | Square rebuilt: a centred viewport (0.52 of the width) with a key column (artist, album, elapsed, remaining); the artist keeps its weight at the album size so typical names fit, and the column spacing tightens when the viewport is short. Two-line prompt titles in Square/Vertical. |
| Broadcast | The plate carries only the title (two lines in Square/Vertical); a light, cover-tinted band holds artist over album and the times. Square/Vertical: cover, plate and band stepped and anchored to the foot. No LIVE label. |
| Metro | Square: an L-shaped route down the left edge and along the foot. Vertical: the route runs the full card height. Elapsed at the first terminal, remaining at the last. |
| Paper | Warm newsprint, unframed photograph, masthead rules; two-line headlines. Square is a printed page: the masthead across the top, the photograph (0.55 of the width) with a credits sidebar opened by a hairline, the headline group centred between masthead and underline. |
| Kinetic | Square/Vertical rebuilt type-first with two-line titles; Compact chip tightened. |
| Oscillo | Brighter 1.6u trace core with a halo; Expanded scope 0.42 of the width; Square type top-aligned over a full-width scope; Vertical scope 0.28 of the height; two-line titles in Square/Vertical. Silence is a flat line. |
| Duotone | Curated pair (held-back ink field, pale field turned in hue; neutral fallback). Square/Vertical: centred larger cover, progress along the seam inside the pale field, two-line title. Vertical height 520→450. |
| Parallax | Three planes: plate inset under an overhanging cover, the cover's own cast shadow, a text plane crossing the plate edge. Depth offsets only during transitions; no drift. Square sets the times large on the plate. |
| Cutout | Type column capped (300/360u) in Compact/Expanded; rails exactly the cover width in Square/Vertical; halo tightened to 4.5u. Surface alpha stays 0. |
| Cinema | Compact/Expanded: a 16:9 letterbox strip. Square: a wide scope frame. Vertical: a matted poster. Credits order (artist above title), soft spill light, two-line titles. Vertical height 490→548. |
| Ticket | Light, cover-tinted stock; double printed border; punched perforation; real notches; the stub carries the times and bar. The pseudo-barcode is gone. |

## Final surgical polish (Gemini round 2)

Scoped fixes on top of `a2dff5d`. The original ten and the approved five (Mosaic, Gallery, Broadcast, Metro, Ticket) are frozen; the shared changes are opt-in (`Layout::artistWrap`, the Cutout stroke, `darkCoverRim`) or proven not to change them (pixel regression in the evidence ZIP).

- **Two-line split** (`splitTitle`): the first line must fit the box exactly (no 0.5 px tolerance), because DirectWrite ellipsizes anything strictly wider. That tolerance produced "Slow Light Ov… / the Harbour" in Cassette Square. Breaks fall only at spaces; a title with no space (a long word, Japanese) stays one line and scrolls or ellipsizes as before. UTF-8 is never split.
- **Column Square** rebuilt; **Duotone** progress inset in the pale field (3u, opaque track at ≥3:1 to the field and the fill at ≥3:1 to the track); **Cutout** dark stroke; **Radio** chamfer; Paper/Terminal/Capsule/Oscillo/Cinema/Jewel/Aura/Index/Parallax/Kinetic adjustments as listed in the table above.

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
| Unit tests, llvm-mingw 20261104 (clang, `-Wall -Wextra`) | 190 of 190 pass after the final polish (new: two-line split never ellipsizes line one; Duotone progress 3:1; Paper artist wrap) |
| Full plugin build against OBS 33.0.1 headers with llvm-mingw (diagnostic, SMTC stubbed) | Compiles and links `tonearm.dll`; only pre-existing warnings in untouched files |
| CPU renders of all 120 combinations at default size | 20 new sheets + 10 regression sheets + 30-preset overview, reviewed by eye |
| Motion strips | Track change for all 20 new presets; Capsule open/rest; Cassette, Jewel and Oscillo playing |
| Fixes from review | Vertical dead space (12 presets shortened), Cassette times, Kinetic compact overflow, Gallery/Cutout progress and time alignment, Column square, Duotone stray notch lines, Terminal header rule, Broadcast accent contrast, Aura/Paper/Kinetic/Cinema/Radio/Column margins that dropped the cover, an empty-card crash on degenerate canvases in `raster.cpp` |

## Not verified

- **MSVC** (`/W4`, the release compiler) was not run locally; the GitHub Actions Windows job is the first MSVC build of this code.
- The plugin was loaded only in a separate portable OBS 33.0.1 for focused captures and a short perf A/B; no soak or long-run test. Oscillo with live (non-synthetic) audio was not checked.
- Linux CI builds `audio-tap.cpp` into its smoke test; the local build was Windows-only.
- No soak or long-run test, by request.

## Known limitations and judgement calls

- **Mosaic** art tiles use the card radius rather than a separate art radius (a TODO in `layout_studio.cpp`).
- Very long titles still end in an ellipsis on the second line, or scroll (the existing marquee) where a second line would cost the album (for example Radio Expanded/Square, Kinetic Expanded, Cinema Expanded).
- **Cutout** has no surface. Since the final polish every text run carries a 1.5–3 px near-black stroke, so glyph edges hold against white and busy scenes; the fill itself (white) still has no contrast against a white scene.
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

