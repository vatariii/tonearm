# Testing and verification status

This page says plainly what has been checked, how, and what still needs a Windows machine. It is updated with each release.

## Status for 0.5.0

0.5.0 adds twenty presets (Capsule to Ticket) for thirty in all. Oscillo is the second preset that uses audio, through the existing audio tap. Playback, artwork lookup and decoding are unchanged from 0.4.2.

| Area | Status | How |
|---|---|---|
| Unit tests | Verified | 190 tests pass locally on Windows with llvm-mingw (`-Wall -Wextra`). CI builds and runs the suite on Linux and on Windows with MSVC. New tests cover the twenty presets' registration and layouts, two-line titles that never cut line one mid-word, Duotone's progress contrast and Paper's artist wrap |
| The ten existing presets | Rendered and compared | All 10 presets in all 4 layouts, including Frequency's audio frames, render pixel-identical to 0.4.2 with the CPU reference compositor (120 stills: three sample tracks each) |
| The twenty new presets | Rendered with the CPU reference compositor | All 80 new combinations at default size, track-change strips for every new preset, Capsule's open and rest, and Cassette, Jewel and Oscillo playing. Contrast measured for Duotone's progress (track against field 3.2 to 3.5:1, fill against track 3.5 to 3.9:1) and Cutout's outlined text (edges 12 to 17:1 on white) |
| New presets in a live OBS | Verified (CI build) | A separate portable OBS 33.0.1 (D3D11, RTX 4070 Ti SUPER) with the scripted player and the plugin DLL built by CI for this code. Captures over white, busy and dark scenes at 1920 and 1280 wide, and a 16-second Capsule clip. OBS settings were backed up and restored. One short run per condition measured render time per frame: a still Aura card 0.49 ms against 0.36 ms for the baseline, Capsule 0.40 ms against 0.36 ms. One run each is not a statistical result |
| Windows package (MSVC, full SMTC provider) | Built by CI | The release zip comes from the same workflow |
| Long-running soak | Not run for 0.5.0 | |
| Oscillo with real audio, Capsule under rapid skipping or hide and show, a live Apple Music session | Not checked for 0.5.0 | Oscillo was checked with generated test audio only; Capsule's pause, seek and track change with the CPU renderer only |

## Status for 0.4.2

0.4.2 adds the Arcade preset (live pixel-art covers in the existing compositor shader, pixel numerals, a 12 fps cadence option) and sets every preset's text slightly larger. Playback, artwork lookup and decoding are unchanged from 0.4.1.

| Area | Status | How |
|---|---|---|
| Unit tests | Verified | 178 tests, run by CI on Linux and on Windows with MSVC, and locally on Windows with llvm-mingw. The new tests cover Arcade's registration, layouts at three sizes and three detail levels, the pixel grid (flat cells, notched corners, palette levels, preserved alpha), the GPU and CPU cell hash agreeing on a 256 × 256 grid, still and video frames sharing one grid, the cell dissolve, the 12 fps cadence at 30, 60 and 144 Hz, and every preset keeping its album line at the larger text size |
| Arcade shader branch | Compiled | The edited `tonearm.effect` compiles for every technique with the Windows D3D compiler at `ps_4_0`, the level OBS's D3D11 renderer uses, without warnings. The OpenGL path is not checked |
| Arcade look, layouts and track change | Rendered with the CPU reference compositor | Contact sheets and a motion clip from the real scene, layout and raster code with synthetic covers. The CPU compositor mirrors the shader; it is not a capture from OBS |
| Larger preset text | Rendered and tested | All 10 presets in all 4 layouts compared before and after at default sizes. Every combination shows the same lines as before |
| Windows package (MSVC, full SMTC provider) | Built by CI | The release zip comes from the same workflow |
| Arcade and the larger text in a live OBS | Verified (llvm-mingw build) | A separate portable OBS 33.0.1 (D3D11, RTX 4070 Ti SUPER) with the scripted player and a plugin built locally from the release code with llvm-mingw. 52 source screenshots: all 10 presets in all 4 layouts with still artwork, Arcade in all 4 layouts with animated artwork, and 8 Arcade variants (Original, Pixelated, limited palette with and without dither, Fine, Chunky, From artwork and Custom accent themes). Every shot drew a card, Arcade's cells were drawn by the GPU shader as intended, the settings read back unchanged, the log showed no shader errors and OBS shut down cleanly. A 22-second burst of screenshots 0.2 s apart (Square, animated, 12 fps cadence) went through four track changes and showed the card in every frame except the scripted player's planned 5-second "nothing playing" gap, where the card hides by design. The MSVC release build itself was not run in OBS, and no frame time or GPU load was measured for Arcade |
| 6-hour native soak | Not run for 0.4.2 | Playback and decoding didn't change since 0.4.1, whose soak results are below |
| Real Apple Music (live SMTC session), online animated artwork, a real game | Not checked for 0.4.2 | |

## Status for 0.4.1

0.4.1 combines two sets of changes. The reliability fixes: hidden sources go idle and catch up cleanly, Surface Opacity for Editorial and Turntable, and the external audit's findings TA-001 to TA-008. Lighter animated artwork: software decoding up to 1080p, decoders opened and closed off OBS's video thread, and idle decoders released. Each row says which build it applies to.

Native measurements below ran on one PC: Windows 11, i9-14900F, RTX 4070 Ti SUPER, 240 Hz display, portable OBS 33.0.1 (D3D11) at 1920×1080 and 60 fps with x264 recording, the scripted player and local video fixtures.

| Area | Status | How |
|---|---|---|
| Unit tests | Verified | 162 tests, run by CI on Linux and on Windows with MSVC. Also run locally on Windows with llvm-mingw, both plain and under AddressSanitizer and UndefinedBehaviorSanitizer |
| Windows package (MSVC, full SMTC provider) | Built by CI | The release zip comes from the same workflow. The pull request's build (`tonearm.dll` `ad10cc66`) was used for the rows marked MSVC |
| All 36 preset and layout combinations | Verified (MSVC) | All nine presets in all four layouts, with still and with animated artwork (72 screenshots), drew a card, and each source's settings read back unchanged. Hiding the source for 70 s, past the idle release, and showing it again brought the card back. Five screenshots fell in the scripted player's five-second "nothing playing" gap, where the card hides by design, and were retaken a few seconds later. An earlier run without the retry is kept with the evidence |
| Animated artwork cost | Measured | A/B against the reliability build without the performance changes. See [Animated artwork cost](#animated-artwork-cost-in-native-obs-041) |
| Software decoding worst cases | Measured | Five 1080p videos (all decoded in software) and three animated sources at once. Software decoding costs measurable CPU with three sources (+0.5 pp more than the previous build) and removes the skipped frames. See [Worst cases](#software-decoding-worst-cases-041) |
| Gaming impact | Measured with a stand-in game | See [Gaming impact](#gaming-impact-041). Not measured in a real game |
| Hidden source while a track plays | Measured | After more than a minute hidden, the decoder is closed (confirmed in the log). The source then adds about 24 MB of memory and 3 MB of video memory to OBS, 8 MB more than a still overlay; the previous build kept about 395 MB and 226 MB. Showing the source again resumes the artwork |
| Official MSVC build in native OBS | Verified | The pull request's CI build, two repeats: one animated overlay added about 142 MB of memory, 9 MB of video memory and +0.35 pp CPU with no skipped frames; hidden over a minute, about 23 MB and 3 MB; still artwork about 14 MB. The log showed the hardware switch for the 2160p clip and the idle decoder release. Every session shut down cleanly. This matches the llvm-mingw builds used for the A/B tables |
| 6-hour native soak | Ran on the reliability changes, not repeated for the performance changes | See [the soak below](#6-hour-native-soak-of-the-041-reliability-changes-2026-12-03). The performance changes were checked with the targeted runs on this page instead. A new long soak is planned before the next feature release |
| Real Apple Music (live SMTC session), online animated artwork, a real game | Not checked for 0.4.1 | Native runs use the scripted player and local fixtures. Online artwork stays off by default |

### Animated artwork cost in native OBS (0.4.1)

One animated overlay (Smart quality) with a mixed library: 720p to 2160p, H.264, HEVC and VP9, 30 and 60 fps, changing album at 0, 18, 25, 30 and 41 seconds of a repeating 48-second script. Every condition ran in its own fresh OBS process, three repeats in alternating order, 30 s warm-up and a 180 s measure window. Values are medians, as differences from OBS with no plugin in the same run. A difference counts only if it is larger than twice the larger standard deviation. Both builds were compiled with the same toolchain (llvm-mingw, SMTC provider stubbed) so only the code differs.

| Condition | Memory | Video memory | CPU (whole machine) | GPU 3D | Frames OBS skipped (render lag) |
|---|---|---|---|---|---|
| Still artwork, either build | +16 MB | +2.5 MB | +0.05 pp | about 0 | 0% |
| Animated, before | +495 MB | +260 MB | +0.26 pp | +3.9 pp (noisy) | 0.47% |
| Animated, 0.4.1 | +139 MB | +9 MB | +0.39 pp | +0.34 pp | 0% |
| Hidden over a minute, before | +395 MB | +226 MB | about 0 | about 0 | 0% |
| Hidden over a minute, 0.4.1 | +24 MB | +3 MB | about 0 | about 0 | about 0% |

The CPU difference between the two animated builds (+0.13 pp) is within noise. The 2160p HEVC clip in the library still decodes in hardware, so peak memory while it plays is unchanged (about 1 GB for the whole OBS process).

### Software decoding worst cases (0.4.1)

Same method as above, three repeats each.

| Condition | Memory | Video memory | CPU (whole machine) | GPU 3D | Frames OBS skipped | Recording frames skipped |
|---|---|---|---|---|---|---|
| Five 1080p videos, before | +450 MB | +260 MB | +0.08 pp | +10.7 pp | 0.17% | 0.18% |
| Five 1080p videos, 0.4.1 | +112 MB | +10 MB | +0.18 pp | +0.35 pp | 0% | 0% |
| Three animated sources, mixed library, before | +1311 MB | +777 MB | +0.24 pp | +30.6 pp | 1.36% | 1.47% |
| Three animated sources, mixed library, 0.4.1 | +419 MB | +29 MB | +0.76 pp | +1.1 pp | 0% | 0% |

With five 1080p videos the CPU difference between the builds is within noise. With three animated sources at once, 0.4.1 uses about 0.5 pp more of the whole processor than the previous build. That is the cost of decoding in software, in exchange for much lower memory, video memory and GPU use and no skipped frames. On a processor with fewer cores the same work is a larger share.

### Gaming impact (0.4.1)

No real game was run. A stand-in game (`gamesim`, in the test harness) renders a heavy shader at 1600×900 with tearing allowed, plus six CPU threads of fixed work per frame. It stays GPU-bound at about 117 FPS, under the display's frame cap. It ran for 180 s while OBS recorded, five conditions, three repeats each, and kept focus throughout. An earlier run of the stand-in was discarded: it hit the driver's 237 FPS cap, so it could not show any overlay cost.

| Condition | Average FPS | Change from OBS alone | 1% low FPS |
|---|---|---|---|
| OBS, no plugin | 117.4 | | 97.5 |
| Still artwork | 117.7 | within noise | 98.1 |
| Animated Smart, 0.4.1 | 117.2 | −0.2% (within noise) | 97.3 |
| Animated Maximum, 0.4.1 | 117.0 | −0.3% (within noise) | 96.8 |
| Animated Smart, before | 116.0 | −1.3% | 95.5 |

During these runs OBS skipped no frames with 0.4.1, and 0.23% with the previous build. Results in your own games depend on the game, its settings and your hardware.

### 6-hour native soak of the 0.4.1 reliability changes (2026-12-03)

The reliability candidate (`tonearm.dll` build `559c773e`, official MSVC CI build) ran for 360 minutes in one OBS process, with the same setup as the 0.4.0 soak below. The verdict was **conditional**, for the same reasons as 0.4.0 and with no regression:

| Area | Result | Notes |
|---|---|---|
| Stability | Passed | No crash or hang, clean shutdown, settings restored after a restart |
| Hidden source and idle gaps | Passed | In targeted runs on the same build: hidden, GPU decode 0% and no artwork loads, and it resumes when shown again. Idle gaps: decode 0% |
| Animated render cost | Not met (known) | About 1.3% of frames lagged with animated artwork, against 1.6% in 0.4.0. The performance changes in 0.4.1 address this (0% in the A/B above) |
| Memory, threads and handles | Not met as specified | The same warm-up plateau and baseline-relative growth as 0.4.0, which isolation runs traced to OBS itself |
| Visual checks | Partial | A harness defect stopped screenshots after 2 h 8 min. They were restored by a targeted rerun on the same build |

### 6-hour native soak of 0.4.0 (2026-12-02)

Published 0.4.0 (`tonearm.dll` build `edb6bc4f`) in a portable, isolated OBS 33.0.1 (D3D11) on Windows 11, i9-14900F, RTX 4070 Ti SUPER, 1080p60 with local NVENC recordings, the scripted player and synthetic local motion clips. The verdict was **conditional**, not a pass.

| Area | Result | Notes |
|---|---|---|
| Stability | Passed | 360 minutes in one OBS process, no crash or hang, clean exit in 0.7 s, settings restored on restart, shutdown leak count equal to OBS without the plugin |
| Scenarios | Passed with a caveat | All 36 preset and layout combinations, 12 animated-artwork fault types (all fell back to the still cover), 34 lifecycle batches, shared and nested sources kept showing. 63 visual checks could not be judged because the scripted loop drifted |
| Hidden source while a track plays | Failed (F1) | Kept resolving and decoding. Fixed in the 0.4.1 candidate, pending native confirmation |
| Album changes with animated artwork | Failed the render gate (F2) | About 3 render-lagged frames per animated source per album change, 1.4 to 1.6% with three sources changing album every 10 s. OBS's own media sources switching files showed 2.4% under the same load, so most of it is OBS reopening the file. At real track lengths the average is far lower, but each change can be a brief hitch |
| Memory, threads and handles | Not met as specified (F3) | Matched-state growth was traced to OBS itself in isolation probes (plain media sources and NVENC recordings retain memory without Tonearm). Removing an animated Tonearm source released its memory. Not a claim that nothing is retained |
| One graphics-thread stall | Unattributed (F4) | One 456 ms `tick_sources` maximum at minute 130, during a system load spike |
| One static overlay | Measured | No lagged frames, render time p95 0.32 ms |
| One animated overlay (Smart) | Measured | Graphics-thread p99 +0.37 ms, about +480 MB private memory and +265 MB video memory for the whole OBS process, GPU decode about 2% |

## Status for 0.4.0

0.4.0 adds Apex, Halo, Frequency and Chromatic, the new long-title scrolling and the Brand Kit v1.0 identity.

| Area | Status | How |
|---|---|---|
| Unit tests (Linux) | Verified | 143 tests, 30 of them new (`tests/test_spectrum.cpp`, `tests/test_collection.cpp`, `tests/test_marquee.cpp`, `tests/test_transition.cpp`); the earlier 133 were also run under AddressSanitizer and ThreadSanitizer |
| Existing five presets | Verified, one intended change | 40 deterministic stills (every layout, two tracks) compared with 0.3.1. Editorial is byte-identical. In the other presets the only differences are the soft fade at the right edge of a title that overflows, which now scales with the font size as part of the shared scrolling fix below |
| Whole cover in Apex Square | Verified in tests, CPU renders and on Windows | Square used a wide band that cut the top and bottom off the cover, so titles and faces near the edges were lost. Apex Square now shows the whole cover in front of the seam on a soft bleed of its own light. Editorial Square keeps its full-bleed band by choice. Checked against covers with titles at the top and bottom, detail on the edges and corners, and a face. Every other preset and layout renders byte-identical to the previous build (`tests/test_collection.cpp`) |
| Windows fixes after the first candidate run | Verified in tests and on Windows | DirectWrite lists the bundled EB Garamond as "EB Garamond 12", so Halo and Editorial titles fell back to the system sans on Windows; the family is now resolved by its typographic name (`tests/test_text.cpp`). A layout or size change no longer draws the old layout cropped into the new canvas, and a restyle fades out a differently shaped card instead of leaving its edge to pop off (`tests/test_transition.cpp`, all nine presets and four layouts) |
| Scrolling long titles (all presets) | Verified in tests and recorded frames | `tests/test_marquee.cpp`: one copy of the line on screen, the cycle ends on the last character and resets, speed is in logical pixels, a title that fits never moves, italic ink is not clipped. Recorded with the long Christmas title, Japanese, accented and Arabic titles |
| Frequency audio tap against real libobs | Verified on Linux, headless | `tonearm-audio-tap-smoke` plays a generated tone through a test source: attach, sharing, band placement, mute, quiet, removal, 200 subscribe/unsubscribe cycles. A 60-minute soak with constant subscribe/unsubscribe, mute, pause and source deletion kept memory flat and shut down cleanly |
| All 16 new combinations, backgrounds, difficult palettes, no artwork, unknown duration, Reduce motion | Inspected in CPU reference renders | `tonearm-render` with `--fixture`, `--unknown-duration`, `--audio synth` |
| Unit tests on Windows (DirectWrite) | Verified in CI | The Windows job builds the plugin with MSVC and runs every test with DirectWrite |
| Plugin loaded in OBS on Windows | Verified by the author before release | The 0.4.0 candidate installed over an existing setup with Apple Music: version in the log, existing sources unchanged, all nine presets in every layout on the GPU, Apex Square with difficult covers, Editorial and Halo in EB Garamond, layout changes, animated artwork lined up with the still cover, Frequency following an Application Audio Capture and resting when paused, muted or set to None, and 10 to 15 minutes of skipping, seeking and pausing |
| Performance | Partly measured | Audio callback about 1.6 µs per 1024-frame block and analysis about 20 µs at 50 Hz on Linux; no OBS measurements yet |

## Status for 0.3.1

0.3.1 is a stability and security release based on an external code audit; what changed for each finding is in [the audit disposition](audit/v0.3.1.md).

| Area | Status | How |
|---|---|---|
| Core, layout and rasterizer at the extremes of the size range | Verified | Every preset and layout at 10 extreme sizes (64×32 to 4096×32 and 64×4096), with and without artwork, doubled text and 1-pixel artwork. Run under AddressSanitizer and UndefinedBehaviorSanitizer; this caught a real out-of-bounds read in 0.3.0 that is now fixed |
| URL policy, redirects, outage backoff, cache budget | Verified in unit tests | `tests/test_net_cache.cpp`, also under ThreadSanitizer |
| Unit tests on Windows (DirectWrite) | Run by CI | Same suite on the Windows runner with MSVC |
| Windows package | Produced by CI | Same packaging as 0.3.0 |
| **Plugin loaded in OBS on Windows** | **Not yet checked for 0.3.1** | The changes to WinHTTP, the motion player, settings and the SMTC loop compile and package in CI but have not run inside OBS. A planned 12-hour soak test on the author's PC did not start |
| Performance against 0.3.0 | Not measured | No benchmark numbers yet |

## Status for 0.2.0

| Area | Status | How |
|---|---|---|
| Plugin loads and renders in OBS Studio on Windows 11 | Verified | Tested by the author on his own PC before approving the release candidate |
| SMTC media connection with Apple Music | Verified | Real playback: title, artist and album split correctly, artwork, progress, track changes |
| Online Apple Music motion artwork | Verified | Real playback across many albums, including SOS, Wonder, Merry Christmas, Positions and 143, which were also recorded for the README showcase in four Tonearm sources at once |
| Motion cache and replay | Verified | Windows CI downloads real motion videos and checks that replaying an album reuses the local cache |
| Spotify, TIDAL, Deezer and other SMTC players | Expected to work, not individually checked | They publish to the same Windows media controls; Apple Music is the player that was exercised |
| Hardware decoding cost on other GPUs | Depends on the PC | Check OBS's *Stats* window on your own setup; see [Animated artwork](animated-artwork.md#performance) |

### Earlier checks (0.1.0 development, mostly Linux)

| Area | Status | How |
|---|---|---|
| Core: color, imaging, layout, rasterizer, scene | Verified | 48 unit tests, also run under AddressSanitizer and UndefinedBehaviorSanitizer with no findings in Tonearm code |
| Layout across presets, layouts, sizes and missing content | Verified | Geometry invariants checked for 4 presets × 4 layouts × 8 content combinations × several sizes and aspect ratios |
| Plugin loads, renders and shuts down in OBS | Verified on Linux | OBS Studio 30.0.2 on Linux (software OpenGL), screenshots through obs-websocket; shutdown log reports `Number of memory leaks: 0` |
| Settings window, live preview, every group | Verified on Linux | Opened in OBS 30.0.2 and inspected |
| Transitions, seek, pause/resume, long titles, missing artwork, player hand-off, idle | Verified on Linux with a scripted player | `TONEARM_SCRIPTED_MEDIA=1`, see below |
| Preset or layout changes through obs-websocket | Verified on Linux | All 16 combinations switched live during the gallery capture |
| DirectWrite text backend | Verified in unit tests on Windows | The 48 unit tests pass on the Windows CI runner (MSVC 19.44), where text shaping and rasterization go through DirectWrite with the bundled fonts. Since seen inside OBS on Windows |
| WIC artwork decoding | Verified on Windows | Apple Music artwork decoded in OBS on Windows 11 |
| SMTC media connection (Apple Music, Spotify, others) | Verified on Windows with Apple Music | Other players use the same interface |
| Windows package layout | Produced by CI | The Windows job installs `obs-plugins\64bit\tonearm.dll` and `data\obs-plugins\tonearm\` and zips them, with debug symbols in a separate zip. |
| High-DPI | By design | OBS sources render in canvas pixels, not screen pixels. Tonearm scales everything from the source's width and height, so a larger source is rendered sharper rather than stretched. |


## Animated artwork

Detailed checks behind the animated artwork in 0.2.0.

| Area | Status | How |
|---|---|---|
| Release matching (editions, singles, remasters, similar titles, featured artists, ambiguity) | Verified | Unit tests in `tests/test_motion.cpp` |
| Resolver: cache, negative cache, cancellation on rapid track changes, duplicate suppression, failing source, prompt shutdown | Verified | Unit tests; also run under ThreadSanitizer (no reports in Tonearm code) |
| Masking in all 4 presets × 4 layouts: nothing outside the artwork changes, corners masked, Editorial feather, still cover when no frame | Verified | Unit tests with the CPU reference compositor |
| Fade in, track change, decode loss, pause tint, Reduce motion, static mode, placeholders | Verified | Unit tests driving the real scene |
| Playback inside OBS: MP4 (square), MP4 (portrait, cropped), fragmented-MP4 HLS with a Unicode file name | Verified on Linux | OBS 30.0.2, scripted player, screenshots through obs-websocket |
| Fallback inside OBS: no file, corrupt file | Verified on Linux | Still cover shown; OBS logs `MP: Failed to open media` |
| Seamless loop | Verified on Linux | 1,655 screenshots at about 28 per second over 60 s (around 10 loops of 4 s videos): no dark or dropped frames while a track played |
| Hide and show, scene switches, 30 rapid create/delete cycles, switching the feature off, clean shutdown | Verified on Linux | No growth in threads; open video files close when the feature is switched off; `Number of memory leaks: 0` |
| CPU cost | Measured on Linux, software rendering only | See [Animated artwork](animated-artwork.md#performance) |
| Windows: build, unit tests, package | Run by CI | Also tested in OBS on Windows by the author |
| Windows: hardware decoding, GPU load, encoder impact while gaming | Varies by PC | Smart quality and adaptive workload keep it modest; measure on your own setup |
| Apple Music motion artwork retrieval | Verified on Windows | Through the optional third-party lookup described in [Animated artwork](animated-artwork.md) |

### Windows check for animated artwork

1. Make a folder with a short H.264 MP4 named after an album you play, such as `Artist - Album.mp4`, and a `[tall]` version if you want to try portrait.
2. Set **Artwork** to *Animated artwork when available* and choose the folder. Play that album in Apple Music: the video fades in over the cover within about a second.
3. Play an album without a file: the still cover stays. Skip between tracks quickly: no wrong video ever appears.
4. Pause: the video dims and freezes. Turn on Reduce motion: the still cover returns.
5. Check each preset (Glass, Minimal, Neon, Editorial) in a horizontal and a vertical layout.
6. With a game running, compare OBS's *Stats* window (render time, skipped frames) and Task Manager GPU "Video Decode" with the feature on and off.

## Windows test plan

Run in a portable OBS so an existing installation and its plugins stay untouched.

1. **Load**: the log shows `[tonearm] loaded version …` and `system media provider started`; no warnings from `tonearm`.
2. **Apple Music**: play, pause, resume, skip, seek by dragging the scrubber. Title, artist and album appear separately (the combined field is split). Artwork appears, also when it arrives a moment after the text. Progress stays within a second of Apple Music's own display for a whole track.
3. **Spotify**: same as above, plus an ad or a podcast episode if available.
4. **Switching players**: pause Apple Music and start Spotify; the overlay follows. With *Prefer the apps below* and Apple Music first, start both; Apple Music wins.
5. **Browsers**: play a YouTube video in Edge. Nothing shows until **Include web browsers** is ticked.
6. **No artwork**: a local file without embedded art in Media Player shows the generated cover.
7. **Closing the player** with each idle behavior: hide, and show a message.
8. **Long and non-Latin titles**: a long title scrolls; a Japanese or Korean title renders with the Windows fallback font.
9. **Resizing and scaling**: change width and height, switch every preset and layout, try 125% and 200% Windows display scaling.
10. **Load**: with the overlay visible, OBS's CPU usage and render time (Stats dock) change by less than a percent and well under a millisecond respectively. With the source in a hidden scene, also while a track plays, Tonearm adds no measurable CPU or GPU decode load (a source with animated artwork closes its paused decoder after a minute).
11. **Shutdown and restart**: close OBS while music plays; it exits promptly, the log shows `media provider stopped` and the same `Number of memory leaks` as OBS without Tonearm. Restart and the overlay comes back with its settings.
12. **Hung player**: suspend the player process in Task Manager's details view (or Resource Monitor); OBS keeps rendering, and closes normally.

## In-OBS scenario run

The scripted player replays a fixed sequence in a loop. This contact sheet shows one loop captured once per second from OBS 30.0.2 on Linux, with the Glass preset:

![Scenario run in OBS](media/obs-scenario-run.webp)

| Time | Event | What to look for |
|---|---|---|
| 0 s | Apple Music starts playing | Card fades in |
| 6 s | Seek forward | Bar glides to the new position; times update |
| 10 s | Pause | Art and text dim, time stops |
| 14 s | Resume | Dimming lifts, time continues from where it stopped |
| 18 s | Next track with a long title | Crossfade with the Glass choreography, then the title scrolls with soft edges |
| 25 s | Track without artwork | Generated cover, palette from the track |
| 30 s | Spotify starts while Apple Music pauses | Hand-off to the playing player |
| 36 s | Both players close | Card fades out |
| 41 s | Playing again | Card fades back in with the new track |

## Running the tests

```sh
ctest --test-dir build --output-on-failure
./build/tonearm-tests layout      # only tests whose name contains "layout"
```

To run them with sanitizers on Linux:

```sh
cmake -S . -B build-asan -DCMAKE_BUILD_TYPE=Debug -DTONEARM_BUILD_PLUGIN=OFF \
  -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer"
cmake --build build-asan --target tonearm-tests && ./build-asan/tonearm-tests
```

LeakSanitizer reports allocations made by fontconfig when fonts are registered; those belong to fontconfig's process-wide cache.
