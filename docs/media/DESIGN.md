# Media design

The rules behind the images in the README and docs, so new media stays consistent. Every script mentioned here lives in [`tools/media`](../../tools/media).

## Idea

Tonearm's cards are the subject, so the page around them stays dark, quiet and neutral, like a stage with the lights down. Colour comes from the record that's playing: every stage takes a faint tint from the artwork it shows. Outside the Turntable preset itself, the only record-player references are a set of wide, almost invisible rings in the corner of each stage and the turntable emblem in the logo.

## Tokens

| Token | Value | Use |
|---|---|---|
| Groove | `#18161D` (24, 22, 29) | Stage base, MP4 background |
| Lacquer | `#24212B` (36, 33, 43) | Top of the stage gradient |
| Paper | `#F2EEE8` (242, 238, 232) | Captions on a stage |
| Muted | `#A49EAC` (164, 158, 172) | Secondary captions |
| Ink Light | `#1F1D24` | Logo on light backgrounds |
| Ink Dark | `#ECE8F0` | Logo on dark backgrounds |
| Badge | `#4A4458` | Shields.io badge colour |

Stage tints used so far: hero `(226, 128, 84)` (Turntable at the center since 0.3.0), presets `(76, 178, 150)`, layouts `(80, 170, 150)`, frequency `(80, 150, 170)`, preset sheets `(170, 80, 200)`, collection `(150, 120, 190)`, animated artwork collection `(120, 132, 170)`. Per-album clips take the median colour of their own cover.

## Type

- **Logo:** Tonearm Brand Kit v1.0, the approved Compact identity: a turntable emblem on a 90-unit grid with the Young Serif "tonearm" wordmark (−0.02 em tracking), outlined to single-path SVGs. The files in `docs/media/brand` are copied unchanged from the kit; never redraw, recolor or rearrange them. Use the `light` files (Ink Light) on light backgrounds and the `dark` files (Ink Dark) on dark ones, swapped with `<picture>` on GitHub.
- **Endorsement:** Tonearm always leads. Vatari appears only as the quiet "by vatari" lockup (`tonearm-by-vatari-inline-*.svg`), in the same ink as the Tonearm logo and never in Vatari's own palette. Where a logo isn't appropriate, use the text "A Vatari project, created by Carlos". The public footer is "Created by Carlos · A Vatari project".
- **App icon:** `cmake/tonearm.ico` (16 to 256 px, from the kit) is embedded in `tonearm.dll`.
- **Social preview:** `docs/media/brand/social-preview.png` (1280 × 640, from the kit). GitHub only accepts it through the repository's Settings page, under Social preview.
- **Captions inside images:** Inter Medium and SemiBold, Paper and Muted on the stage.
- Everything inside a card is Tonearm's own typography for that preset; media never restyles it.

## Dimensions

- Full-width images are **1760 px** wide (about 2× GitHub's 880 px README column) and shown with `width="880"`.
- Stage corner radius 24 px at 2× (12 px displayed), baked into the image with transparency, because GitHub doesn't round images.
- Card corner radius in OBS recordings measures 33 px at the recorded size; `artwork.py` masks with that value.
- Spacing on stages is in multiples of 8 px at 2×; card gaps are 40–60 px.
- MP4 dimensions are always even.

## Motion

- 30 fps, seamless loops. Rendered loops are closed by seeking the timeline back to its start; recorded loops are closed with a 0.6 s crossfade.
- One thing moves at a time where possible: the hero changes one card's track (Turntable, beside still Apex, Glass and Chromatic cards, so both the original five and the 0.4.0 presets are in the first image), the preset loop changes one style every 3 s across all nine presets, the layouts loop changes track every 4 s.
- No invented motion. Rendered media comes from Tonearm's real scene, rasterizer and compositor (`tonearm-render`, `tonearm-sequence`). Animated artwork comes only from recordings of the plugin in OBS.

## Formats

| Format | Where | Settings |
|---|---|---|
| Animated WebP | Shown inline in the README and docs | `libwebp_anim`, yuva420p, quality 65–82 (the hero uses 72: it is the first and longest animation on the page, and at display size it can't be told apart from 82 while being a third smaller) |
| GIF | Fallback link | 20 fps, 200-colour palette, ordered dither |
| MP4 | Linked for full quality | H.264, CRF 18, yuv420p, BT.709 tags, faststart, no audio |
| SVG | Logo (from the Brand Kit), download button | Outlined paths, `role="img"` with a title |

Keep a README image under about 6 MB. Every image gets alt text that says what is happening, not just what it is.

## Regenerating

```sh
cmake -S . -B build -DTONEARM_BUILD_PLUGIN=OFF && cmake --build build   # tonearm-render
tools/media/build-sequence.sh                                            # tonearm-sequence
python3 tools/media/download_button.py
python3 tools/media/hero.py
python3 tools/media/collection.py
python3 tools/media/cycles.py
python3 tools/media/family.py      # layouts, frequency, sheets
python3 tools/media/artwork.py RECORDING.mp4 docs/media/artwork
```

`artwork.py` needs an OBS recording made with the four-source scene described at the top of the script. The recording itself is not kept in the repository.

## Download button

The README's main action is a pill under the tagline that links to `releases/latest`. `download_button.py` draws it in Inter SemiBold, outlined to paths, with an arrow-into-tray icon: a Paper pill with Groove text for GitHub's dark theme and an Ink pill with Paper text for the light theme, swapped with `<picture>`. It is the only filled shape in the header, so nothing else there should compete with it; release, OBS and licence facts sit beneath it as small text rather than badges. The file name in that line has to match the current release asset.

## Attribution

Tonearm is a product. Carlos is the person who created it, and Vatari is the name of Carlos's independent creative software studio. Vatari is an umbrella brand, not a company or a team. Its only approved mark on Tonearm is the "by vatari" endorsement from Tonearm Brand Kit v1.0; there is no Vatari site, so don't invent one.

- Public footer, exactly: `Created by Carlos · A Vatari project`, with "Carlos" linking to https://carlosk.me. Small, centred, at the end of the README and of release notes.
- Where creator attribution already exists as metadata, the equivalent wording is "A Vatari project, created by Carlos".
- One plain sentence of explanation is fine ("Tonearm is an independent project created by Carlos under Vatari"). Don't write "Made by Vatari" on its own, "Made by Carlos at Vatari", a surname, or stream links.
- Vatari stays a quiet endorsement: only the kit's "by vatari" lockup, in Tonearm's ink, and never Vatari's colours or gradients. In the README it sits above the footer. The product keeps its own identity.
- Attribution sits next to, never in place of, the GPL notice, the font licences and the note that album artwork belongs to its artists and labels. The copyright line stays "Tonearm contributors".
- The plugin's compiled metadata carries the attribution: `cmake/tonearm.rc.in` (the DLL's Comments field) and `obs_module_description`.

The same structure applies to Carlos's other products under Vatari, each with its own visual identity.
