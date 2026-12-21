# Changelog

All notable changes to Tonearm are listed here. The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/) and versions follow [Semantic Versioning](https://semver.org/).

## [Unreleased]

### Added

- **Mosaic** has a settings group with **Details tile size** and **Time tile size** (50% to 150%), to slim down or enlarge the details and time tiles. In Square and Vertical the cover takes the space smaller tiles free. Both default to 100%, which keeps the layout as before.

## [0.5.0] - 2026-12-16

Twenty new presets, for thirty in all and 120 preset and layout combinations.

### Added

- **Twenty studio presets**, each with Compact, Expanded, Square and Vertical layouts and colors taken from the cover:
  - **Capsule**: an island that opens for a new track or on resume, then rests as a slim pill after about 4 s.
  - **Mosaic**: separate tiles with transparent gutters, a cover-toned details tile and an inset rail.
  - **Aura**: a crisp cover overlapping a panel made from a softened crop of the cover.
  - **Gallery**: a plaster wall, a dark frame with a mat, and a wall label.
  - **Index**: an archival catalogue card with a ruled data grid, field labels and a registration stripe.
  - **Column**: a slim color spine with the cover and the type on one axis.
  - **Cassette**: a tape shell with bevels and screws, and reels that turn at constant tape speed as the song plays.
  - **Jewel**: a clear case with a silver disc turning under fixed iridescent light.
  - **Radio**: a brushed-aluminium receiver with a smoked-glass display and a calibrated scale.
  - **Terminal**: a character-cell screen with a key column, a prompt and cell progress.
  - **Broadcast**: a stepped lower third, a dark title plate over a light band.
  - **Metro**: a route line whose stop is the real elapsed fraction, with the times at the terminals.
  - **Paper**: warm newsprint with a printed photograph, a masthead rule and ink type.
  - **Kinetic**: type as the hero, with the artist on an accent block.
  - **Oscillo**: cover and type beside a scope showing the real waveform of an OBS audio source you choose.
  - **Duotone**: two solid fields, the cover in one and the type in the other, with progress on the seam.
  - **Parallax**: a back plate, the raised cover with its cast shadow, and a text plane crossing the plate's edge.
  - **Cutout**: no card; cover, type and progress float on the scene, with a thin dark outline on the text.
  - **Cinema**: the whole cover in a letterbox (a matted poster in Vertical) with a credits-style title card.
  - **Ticket**: printed stock with a body and a stub on either side of a punched perforation.
- Oscillo uses the existing audio tap. It shares the **Audio source** and **Sensitivity** settings with Frequency, now in a settings group called **Audio**. The default source stays **None**.

### Changed

- The ten existing presets look the same as in 0.4.2 in every layout. Saved scenes and preset files load as before.
- The audio tap computes the spectrum only for Frequency and the waveform only for Oscillo, and only while one of them is shown.

## [0.4.2] - 2026-12-09

### Added

- **Arcade**, a tenth preset, with Compact, Expanded, Square and Vertical layouts. It has a plum and charcoal panel with crimson and violet light, stepped pixel corners, an inset frame, two fixed gold motes and a segmented progress bar with a gold head. A new **Arcade** settings group has:
  - **Theme**: Scarlet, From artwork or Custom accent.
  - **Artwork style**: Pixelated, Pixelated with limited palette, or Original.
  - **Pixel detail**: Fine, Classic or Chunky.
  - **Ordered dither**: optional, off by default.
  - **Animation cadence**: Native or 12 fps.
- Live pixel-art covers. In Arcade, the GPU redraws every displayed frame of the cover as square cells on a grid fixed to the art, whether the cover is still or animated. This happens in the existing compositor shader:
  - no pixels are read back to the CPU;
  - nothing is allocated or uploaded per frame;
  - no second decoder is used;
  - nothing is sent anywhere.
- A track change in Arcade dissolves the old cover into the new one cell by cell in about 0.3 s. Reduce motion makes it a plain crossfade.
- Arcade's time readout uses Tonearm's own pixel numerals (digits, colon, minus), drawn in code with no font file.

### Changed

- Text is slightly larger in every preset: about 6% in Expanded, Square and Vertical, and 5% in Compact. Each layout keeps the lines it showed before at its default size; where space was tight (Glass and Frequency Expanded, Chromatic Compact), the gap above the progress bar closes by a few pixels instead. **Text size** still scales on top of this.
- Apart from the text size, other presets look the same. Saved scenes and preset files from earlier versions load as before. Files that name Arcade settings Tonearm doesn't know fall back to the defaults.

## [0.4.1] - 2026-12-04

Lighter animated artwork, smooth album changes, hidden sources that really go idle, and fixes from an external code audit.

### Changed

- Animated artwork uses much less memory, and album changes no longer made OBS skip frames in our tests. Videos up to 1080p are decoded in software, which on the test machine cut OBS's added memory from about 495 MB to about 140 MB and its added video memory from about 260 MB to about 10 MB, for a small amount of CPU. Videos larger than 1080p still use hardware decoding, so their peak memory is unchanged.
- Opening and closing an artwork video now happens off OBS's video thread. Before, every album change made the video thread wait for the old decoder to shut down, which showed up as skipped frames in the stream and recording.
- A source that has been hidden, or has had nothing playing, for a minute closes its artwork decoder and frees its memory.

### Fixed

- A source hidden while music is playing now really goes idle. It used to keep looking up and decoding animated artwork, rasterizing and listening to its Frequency audio source until the player stopped, because it waited for a fade-out that a hidden source never shows. Hidden sources now pause decoding, make no new artwork lookups and release the audio tap after its two-second grace period, as documented. A decoder that stays paused for a minute is closed and its memory freed; showing the source again reopens the file off OBS's video thread.
- When a hidden source is shown again it is up to date at once. If the same track is still playing, the card stays where it was with its progress, platter and dimming current. If anything changed while it was hidden (another track, new settings, the player closed), the old card is never drawn: the current one appears as a newly shown card would. Frequency bars rise from rest.
- Surface Opacity now fades the Editorial and Turntable backgrounds too. Before, both presets ignored values between 1% and 99% and only reacted at 0%. Turntable keeps the tonearm's bearing solid while the plinth fades.
- Editorial no longer loses its album art at 0% Surface Opacity. The background disappears and the cover stays.
- Showing or hiding a Frequency source, or changing its audio source, no longer makes OBS's video thread wait. Attaching and detaching the audio listener now happens entirely on its own worker.
- A source with no player, or with a stopped player, no longer keeps decoding its last animated artwork in the background.
- With online animated artwork turned on, a lookup stuck on a slow or unresponsive server is now cancelled promptly when the track changes, the source is removed or OBS closes, and no lookup can take longer than 15 seconds in total.
- Corner radius values set above 100% in older scenes (or edited by hand) are applied as set, up to the slider's 200% limit. Opacity, shadow, blur, border and glow values outside 0–100% are clamped.
- Extremely large or malformed artwork and track titles can no longer use excessive memory: artwork larger than 8192 px a side is ignored, and titles longer than about 4 KB are shortened with an ellipsis. Real covers and long titles are unaffected.
- Media sessions are no longer refreshed every two seconds while no Tonearm source exists, and a refresh that finds no change no longer reaches the sources.

## [0.4.0] - 2026-12-01

Four new presets, a meter that follows your real audio, better long-title scrolling and the new Tonearm identity.

### Added

- Four new presets, each with its own Compact, Expanded, Square and Vertical layouts:
  - **Apex**: a graphite panel with a diagonal cut through the cover (still and animated artwork are masked the same way), a luminous seam, a heavy italic title, a segmented progress strip and a directional wipe between songs. In Square the whole cover stands in front of the seam on a soft bleed of its own light, so titles and faces near the edges of a cover are never cropped away.
  - **Halo**: a round cover inside a fine elapsed ring with a marked start, a bead at the playhead and a soft glow, with the title in EB Garamond.
  - **Frequency**: eight bars driven by the real audio of an OBS source you pick (default None), in an anodized housing that rests in a finished, unlit state when there is no audio. Sensitivity, smoothing and peak markers can be adjusted. See [docs/frequency-audio.md](docs/frequency-audio.md) for what it measures and its privacy guarantees.
  - **Chromatic**: a color field built from the cover's palette, physical palette sleeves fanned behind the cover, bold type and a thin progress line with a playhead.
- Under Reduce motion, Apex's wipe becomes a crossfade, Chromatic's sleeves stay still and Frequency's bars are calmer without peak markers.
- The Tonearm Brand Kit v1.0 identity: the Compact turntable emblem with the Young Serif wordmark in the README, the "by vatari" endorsement, and the app icon embedded in `tonearm.dll`. The plugin's description now reads "A Vatari project, created by Carlos".

### Changed

- Long titles in every preset now read through once instead of looping: they hold at the start, glide to the last character, hold on the ending, then fade back to the start. Only one copy is ever on screen, the soft edge appears only where more text is hidden, and heavy italics are no longer clipped. A title that fits never moves, and Reduce motion still shortens it with an ellipsis.
- Existing presets and saved scenes are unchanged apart from that scrolling: the new preset IDs are appended, and an unknown preset ID falls back to Glass.

### Fixed

- On Windows, the bundled EB Garamond (used by Editorial and Halo) could fall back to a sans-serif font, because DirectWrite lists it as "EB Garamond 12". Fonts are now also matched by their typographic family name.
- Changing a source's layout or size could briefly draw the old layout cut off inside the new canvas, and a restyle between differently shaped cards could leave the old card's edge visible until the end of the fade. The new layout now replaces the old one at once, and OBS gets the new size only when it is on screen.

## [0.3.1] - 2026-11-26

Stability and security fixes from an external code audit of 0.3.0. No new features, and every preset looks as it did. Per-finding details are in [docs/audit/v0.3.1.md](docs/audit/v0.3.1.md).

### Fixed

- Very short or narrow cards could read outside the artwork image while rendering (for example a 300×80 Editorial card in the Square layout). Layout sizes are now clamped and the rasterizer samples only the image it actually has.
- A data race between the settings and render threads in animated artwork playback.
- DirectWrite text rendering returned a COM reference it didn't own when OBS had initialized the thread differently, and ignored some Direct2D failures.
- Reset size, Export and Import could dereference a missing source.
- **Refresh** under Sources now actually updates the list of detected players.
- A motion video that failed to download could be downloaded again by the fallback lookup.
- Possible NaN on pure black pixels when converting high-precision video to sRGB.
- Small fixes: seeded noise, color clamping in fills, a needless 60 ms delay in the Windows media session loop.

### Changed

- Animated artwork cache is kept to 1 GiB. The least recently played videos are removed first; videos that are downloading or on screen are never removed, and only folders Tonearm created are touched. Abandoned downloads and stale index entries are cleaned up.
- Network requests no longer follow redirects automatically. A redirect is followed only to the same lookup host, or for videos to Apple's media servers, after the same checks as the original URL.
- When the artwork service is unreachable, rate-limits or fails, all Tonearm sources pause lookups (30 seconds, doubling to 15 minutes, or as long as the service asks) instead of retrying on every track change. Cached and local artwork keep working.
- Large motion videos are written to disk as they download instead of being held in memory.
- The animated artwork capture texture is released when the feature is switched off, and a paused video is no longer copied every frame.
- Bundled fonts are registered in one pass, so the font collection is built once at startup.
- Scene collections saved without a record of the applied preset keep their custom colors and fonts when loaded. Preset import checks the file's format version, preset, layout and value types before changing anything.
- The User-Agent reports the actual Tonearm version.

### Not yet verified

- This release has not been loaded in OBS on Windows yet; its unit tests pass on Linux and Windows and the package is built by CI. See [docs/testing.md](docs/testing.md).

## [0.3.0] - 2026-11-25

### Added

- Turntable preset: a vinyl deck with the album sleeve behind a spinning record and a tonearm that follows the song. Animated artwork plays on the sleeve only.
- `tonearm-render --tracks` renders documentation images from real covers and track info, and `tools/media/read-covers.ps1` saves them from Apple Music through the Windows media session.

### Changed

- Turntable preset redesigned. The record now sits on a machined platter in front of its sleeve, with a full tonearm assembly (bearing housing, counterweight, offset headshell and a cartridge in the cover's accent color) and an arm rest. The pressing is colored from the artwork but kept apart from the sleeve: luminous on dark covers, deep on light ones, a second cover hue when the main one matches the sleeve, and classic black vinyl for monochrome covers. Grooves, track gaps, run-out and a printed label are rendered once per track; the light stays fixed while the record turns under it.
- Turntable motion: the platter spins up to 33 1/3 RPM and coasts to a stop on pause, the arm lifts to its rest for pauses and track changes and sets down on the lead-in, then tracks inward with the song. The hardware is no longer dimmed on pause, and a new record settles over the old one instead of cross-fading through it.
- Turntable layouts: each of Compact, Expanded, Square and Vertical fits its own deck composition to the space; Square and Vertical anchor the text to the bottom so the deck fills the rest. Compact is the distilled version: just the record and its arm, filling the bar's height, with no sleeve.
- Turntable labels are designed per album: one of five understated styles (paper, split, band, foil, mark), colored from the cover and shared by every track of an album.

## [0.2.0] - 2026-11-19

First public release. Tested by the author with real Apple Music playback and genuine motion artwork in OBS Studio on Windows 11.

### Added

- Animated artwork (experimental, off by default). It plays a looping video in place of the still cover, masked into all four presets and every layout. Videos come from a local folder named `Artist - Album.mp4` (add ` [tall]` for portrait). MP4, MOV, WebM, MKV and HLS, including fragmented-MP4 HLS, all decode through OBS's own media source. It falls back to the still cover whenever no video matches, the match is uncertain, or decoding fails. Reduce motion turns it off. See [docs/animated-artwork.md](docs/animated-artwork.md).
- Settings: Artwork (static or animated), preferred orientation, behavior when music pauses, optional local artwork folder, and Smart / Maximum / Balanced online motion quality.
- Genuine Apple Music animated-artwork lookup through an opt-in unofficial third-party metadata API (no user credentials), with complete local MP4 caching and per-album persistent replay index.
- Robust matching across albums and compatible edition aliases, album-ID fallback, verified soundtrack composer/performer credits, stalled-decoder recovery, and adaptive rendering workload.

### Fixed

- Stop over-brightening already-sRGB animated video frames. OBS FFmpeg can deliver either ordinary 8-bit sRGB or higher-precision linear video; Tonearm now uses the child source's actual reported color space to apply transfer encoding only when required.
- Explicit sRGB framebuffer-state handling while capturing the media source, so the transfer is not applied unpredictably across OBS rendering configurations.
- Fix an artificial 30 FPS animated artwork capture throttle; use a tested 60 FPS ceiling so 24 FPS source video frames are not lost on a 60 FPS OBS canvas.
- Match soundtrack albums credited to composers even when Windows SMTC identifies the current singer, but only after Apple's public album and track catalog verify the exact album edition, track title, and performer.

### Known limitations

- The third-party motion-artwork service and its album catalog are unofficial; not every Apple Music album is guaranteed to return a video.
- Playback performance on a particular Windows GPU and OBS configuration requires on-device validation. No claim of universal, zero-stutter playback is made.

## [0.1.0] - 2026-11-19

Internal preview, never published as a GitHub release. Everything below ships in 0.2.0.

### Added

- Tonearm Now Playing source for OBS Studio 30.2 and newer.
- Media from the Windows System Media Transport Controls: Apple Music, Spotify, TIDAL, Deezer, Amazon Music, foobar2000, MusicBee, VLC, Media Player and other players that publish there. Browsers are opt-in.
- Player selection: automatic, preferred order, or allow list.
- Four presets (Glass, Minimal, Neon, Editorial), each with compact, expanded, square and vertical layouts.
- Accent and surface colors from the artwork, with automatic contrast adjustment to WCAG AA.
- Extrapolated progress with smooth seeking, elapsed and remaining time.
- Per-preset transitions for track changes, late artwork and style changes; scrolling for long text; reduced-motion mode.
- Paused, idle and closed-player behaviors, including hide-after-delay and an idle message.
- Sample tracks for designing scenes without music playing.
- Preset export and import as JSON.
- Bundled Inter, IBM Plex and EB Garamond fonts (SIL OFL 1.1).
- `tonearm-render`, a headless renderer for documentation images, and a scripted test player (`TONEARM_SCRIPTED_MEDIA=1`).

[Unreleased]: https://github.com/vatariii/tonearm/compare/v0.5.0...HEAD
[0.5.0]: https://github.com/vatariii/tonearm/releases/tag/v0.5.0
[0.4.2]: https://github.com/vatariii/tonearm/releases/tag/v0.4.2
[0.4.1]: https://github.com/vatariii/tonearm/releases/tag/v0.4.1
[0.4.0]: https://github.com/vatariii/tonearm/releases/tag/v0.4.0
[0.3.1]: https://github.com/vatariii/tonearm/releases/tag/v0.3.1
[0.3.0]: https://github.com/vatariii/tonearm/releases/tag/v0.3.0
[0.2.0]: https://github.com/vatariii/tonearm/releases/tag/v0.2.0
