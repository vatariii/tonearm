# Settings reference

Every setting applies immediately and shows in the preview at the top of the properties window. Percentages are relative to the preset's own value, so 100% always means "as designed".

## Look

| Setting | What it does |
|---|---|
| **Preset** | Glass, Minimal, Neon, Editorial, Turntable, Apex, Halo, Frequency, Chromatic, Arcade, Capsule, Mosaic, Aura, Gallery, Index, Column, Cassette, Jewel, Radio, Terminal, Broadcast, Metro, Paper, Kinetic, Oscillo, Duotone, Parallax, Cutout, Cinema or Ticket. Changing the preset resets the visual settings below to that preset's values but keeps your width and height. |
| **Layout** | Compact, Expanded, Square or Vertical. Changing the layout also resets the size to the layout's recommended size. |
| **Width / Height** | The source's size in pixels. Type, spacing and radii scale with it, so a 1200 × 392 expanded card looks like a sharper 600 × 196 one. Horizontal layouts may grow wider without the text growing. |
| **Reset size for this layout** | Restores the recommended size for the current preset and layout. |
| **Show album artwork** | Hides the cover and lets the text use the space. |
| **Show album name** | The album line. Layouts drop it automatically when there isn't room, before anything else is squeezed. |
| **Show progress bar** | The bar and, depending on **Time**, the time labels. |
| **Time** | Elapsed and remaining, elapsed only, remaining only, or hidden. Compact layouts never show times. |
| **Show the player's name** | A small label such as APPLE MUSIC above the title. It is the first thing to go when space runs out. |

### Preset sizes

| Preset | Compact | Expanded | Square | Vertical |
|---|---|---|---|---|
| Glass | 460 × 100 | 600 × 196 | 360 × 360 | 300 × 460 |
| Minimal | 420 × 88 | 600 × 164 | 360 × 360 | 300 × 460 |
| Neon | 460 × 100 | 600 × 196 | 360 × 360 | 300 × 460 |
| Editorial | 480 × 108 | 600 × 212 | 360 × 360 | 300 × 500 |
| Turntable | 540 × 132 | 650 × 220 | 400 × 400 | 340 × 540 |
| Apex | 500 × 104 | 640 × 184 | 380 × 380 | 320 × 480 |
| Halo | 500 × 100 | 640 × 180 | 380 × 380 | 320 × 500 |
| Frequency | 520 × 100 | 680 × 188 | 380 × 380 | 320 × 500 |
| Chromatic | 520 × 116 | 640 × 200 | 380 × 380 | 320 × 500 |
| Arcade | 500 × 112 | 640 × 196 | 380 × 380 | 320 × 500 |
| Capsule | 520 × 120 | 640 × 212 | 380 × 380 | 320 × 440 |
| Mosaic | 520 × 120 | 660 × 196 | 380 × 380 | 320 × 520 |
| Aura | 520 × 124 | 660 × 204 | 380 × 380 | 320 × 470 |
| Gallery | 520 × 124 | 660 × 212 | 380 × 380 | 320 × 450 |
| Index | 520 × 112 | 640 × 188 | 380 × 380 | 320 × 450 |
| Column | 520 × 116 | 660 × 200 | 400 × 400 | 320 × 460 |
| Cassette | 520 × 128 | 640 × 232 | 380 × 380 | 320 × 520 |
| Jewel | 520 × 124 | 660 × 212 | 380 × 380 | 320 × 420 |
| Radio | 540 × 124 | 680 × 212 | 380 × 380 | 320 × 520 |
| Terminal | 520 × 112 | 660 × 196 | 380 × 380 | 320 × 450 |
| Broadcast | 540 × 112 | 680 × 176 | 380 × 380 | 320 × 500 |
| Metro | 520 × 120 | 660 × 196 | 380 × 380 | 320 × 450 |
| Paper | 520 × 124 | 660 × 212 | 380 × 380 | 320 × 460 |
| Kinetic | 540 × 120 | 680 × 204 | 380 × 380 | 320 × 520 |
| Oscillo | 540 × 112 | 700 × 196 | 380 × 380 | 320 × 520 |
| Duotone | 520 × 120 | 660 × 200 | 380 × 380 | 320 × 520 |
| Parallax | 520 × 128 | 660 × 212 | 380 × 380 | 320 × 480 |
| Cutout | 520 × 120 | 660 × 200 | 380 × 380 | 320 × 500 |
| Cinema | 540 × 124 | 700 × 212 | 380 × 380 | 320 × 490 |
| Ticket | 540 × 124 | 680 × 212 | 380 × 380 | 320 × 480 |

The source includes room for the drop shadow, so the visible card is slightly smaller than these numbers.

## Surface

| Setting | What it does |
|---|---|
| **Corner roundness** | 0% gives square corners, 200% doubles the preset's radius. |
| **Background opacity** | Transparency of the card. Text, artwork and the progress bar stay fully opaque. |
| **Shadow** | Strength of the card and artwork shadows. |
| **Artwork blur** | Glass and Editorial only. How much of the blurred artwork shows through the surface. |
| **Edge highlight** | The thin light line along the card's edge. In Neon it is the colored border. |
| **Glow** | Neon only. Strength of the glow around the card. |

## Color

| Setting | What it does |
|---|---|
| **Accent color** | *Match the album artwork* picks a vivid color from the cover for the progress bar and highlights. *Custom* uses the color you choose. |
| **Tint the background with the artwork** | When off, the card uses **Background color** instead of colors from the cover. |
| **Keep text readable** | Checks text against the pixels actually behind it and adjusts transparency or lightness when needed. Titles, artists and times are kept at 4.5:1 contrast (WCAG AA); the album line and accent at 3:1. Leave this on unless you have a specific reason. |
| **Use custom text colors** | Set your own title, artist and album colors, including transparency. **Keep text readable** still applies on top unless you switch it off. |

## Typography

| Setting | What it does |
|---|---|
| **Title typeface / Text typeface** | *Preset default* or one of the bundled families: Inter, Inter Display, IBM Plex Sans, IBM Plex Mono, EB Garamond. Titles in Chinese, Japanese, Korean and other scripts fall back to fonts installed with Windows. |
| **Text size** | 50% to 200% of the preset's sizes. Layouts re-flow; if text no longer fits it scrolls or is shortened. |

## Motion

| Setting | What it does |
|---|---|
| **Animation speed** | 25% to 300%. Higher is faster. |
| **Movement** | How far things travel during transitions. 0% leaves only fades. |
| **Reduce motion** | Replaces slides, scaling and scrolling with short crossfades, and shortens long titles with an ellipsis. Progress jumps straight to the new position after a seek. |
| **Scroll long titles** | When a title, artist or album doesn't fit, it holds for a moment so it can be read, glides to its last character, holds again, then fades back to the start. Only the edge that has more text beyond it is faded, and text that fits never moves. When off, or with **Reduce motion**, it is shortened with an ellipsis. |
| **Scroll speed** | In pixels per second at 1× size. |

## Playback states

| Setting | What it does |
|---|---|
| **When paused** | *Dim the overlay* lowers the artwork and text and fades the progress bar. *Keep it as it is* changes nothing. *Hide after a delay* fades the overlay out after **Hide after** seconds. |
| **When nothing is playing** | *Hide the overlay* fades it out when the player stops or closes. *Show a message* keeps the card up with your **Message**. |
| **Show sample tracks when nothing is playing** | Shows invented sample tracks so you can design the scene without music playing. They rotate every 12 seconds to show the transitions. Turn this off before going live. |

## Animated artwork (Experimental)

Off by default. The full description is in [Animated artwork](animated-artwork.md).

| Setting | Key | What it does |
|---|---|---|
| **Artwork** | `artwork_mode` | `static` (default) or `animated`: plays a matching video from the folder in place of the cover. |
| **Preferred orientation** | `motion_orientation` | `auto`, `square` or `portrait`. |
| **When music pauses** | `motion_pause` | `with_music` pauses the animation; `loop` keeps it looping. |
| **Animated artwork folder** | `motion_folder` | Folder of `Artist - Album.mp4` files (` [tall]` for portrait). |

These settings belong to the source, not to the look, so preset files don't include them. Reduce motion always shows the still cover.

## Audio

Shown only for the Frequency and Oscillo presets. They are the only presets that react to audio; every other preset ignores it and never subscribes to a source. Frequency draws spectrum bars; Oscillo draws the waveform of the same source as a trace. Smoothing and Peak markers apply to Frequency only.

| Setting | What it does |
|---|---|
| **Audio source** | The OBS source whose audio moves the bars or the trace. The default is **None**, and the bars stay at rest until you pick one. The list shows every source that has audio. If the chosen source is deleted, the list shows **Missing source** with its old name until you pick another; a renamed source keeps working. |
| **Sensitivity** | How tall the bars or the trace get for the same loudness, from 25% to 400%. |
| **Smoothing** | How quickly the bars rise and fall. Higher is calmer. |
| **Peak markers** | Small caps that hold each band's recent peak, then fall. |

Below the source, a status line says whether Tonearm is listening, ready (the source exists but nothing is playing), or can't find the source. More detail, including exactly what the bars measure, is in [Frequency audio](frequency-audio.md).

## Arcade

Shown only for the Arcade preset. Arcade draws a plum panel with stepped pixel corners, an inset frame and a segmented progress bar, and redraws the cover as pixel art. With the Animated artwork setting on, the animated cover gets the same treatment, frame by frame. In Arcade, **Theme** replaces the Color group's Accent and Surface settings.

| Setting | What it does |
|---|---|
| **Theme** | **Scarlet** (default) is crimson and violet light on plum, with rose and gold highlights. **From artwork** takes the panel tint and accent from the cover, kept dark and muted. **Custom accent** uses the Accent color you pick; the panel stays plum. |
| **Artwork style** | **Pixelated** (default) redraws every displayed frame of the cover, still or animated, as square cells on a grid fixed to the cover. Each cell is the average color of the cover underneath it. **Pixelated, limited palette** also rounds each cell to 8 levels per channel (512 colors); alpha is unchanged. **Original** shows the cover as it is. The frame and its stepped corners stay in every style. |
| **Pixel detail** | About 96 (**Fine**), 64 (**Classic**, default) or 40 (**Chunky**) cells across the cover. A cell is a whole number of screen pixels and never smaller than 2. Below about 130 px of cover, Fine and Classic therefore look the same. Chunky is always coarser. |
| **Ordered dither** | Limited palette only, and off by default. Adds a fixed 4 × 4 Bayer pattern between palette steps. The pattern is tied to the cells, so it never crawls when the cover moves. |
| **Animation cadence** | **Native** (default) shows every frame of an animated cover. **12 fps** holds each frame for exactly 1/12 s on a fixed clock, like sprite animation, and copies fewer frames. |

Titles, artist and album use IBM Plex at full resolution. Only the time readout uses Tonearm's own pixel numerals, which are digits, colon and minus drawn as whole pixels. A track change dissolves the old cover into the new one cell by cell over about 0.3 s, and the text fades in a few flat steps. **Reduce motion** turns the dissolve into a short plain crossfade.

For the sharpest cells, set the size with the source's own **Width** and **Height** rather than scaling the source in the scene. OBS scaling resamples the whole overlay.

## Mosaic

Shown only for the Mosaic preset.

| Setting | What it does |
|---|---|
| **Details tile size** | Height of the tile with the title, artist and album, from 50% to 150% of its designed size. It never gets too small for its lines. In Square and Vertical the cover grows into the space a smaller tile frees, as far as the width allows; any space left over stays clear at the bottom of the source, so you can shorten the source to match. Compact and Expanded keep their designed details tile. |
| **Time tile size** | Size of the tile with the progress bar and times, from 50% to 150%: its height in Compact, Expanded and Vertical, its width in Square. It never gets too small for the bar and times. |

Both are 100% by default, which is the designed layout. They are saved in preset files.

## Music sources

| Setting | What it does |
|---|---|
| **Choose a player** | *Automatically*, *Prefer the apps below, in order* or *Only the apps below*. See [Getting started](getting-started.md#choosing-the-player). |
| **Apps** | App names, one per line, for example Apple Music, Spotify, TIDAL. Matching ignores case and spaces. |
| **Include web browsers** | Allows Chrome, Edge, Firefox, Opera, Brave, Vivaldi and Arc. Off by default. |
| **Detected now** | Read-only list of what Windows is reporting at the moment, with **Refresh**. |

## Preset files

| Setting | What it does |
|---|---|
| **Export to / Export preset** | Saves the visual, motion and playback-state settings to a JSON file. |
| **Import from / Import preset** | Loads such a file into this source. Music source settings are not part of preset files. |

The file format is:

```json
{
  "format": "tonearm-preset",
  "version": 1,
  "settings": { "preset": "glass", "layout": "expanded", "width": 600, "height": 196, "...": "..." }
}
```

## Controlling Tonearm from scripts

Settings use the keys shown in exported preset files, so they can be changed with obs-websocket's `SetInputSettings` or an OBS script. Changing `preset` or `layout` this way applies the preset exactly as the properties window would.
