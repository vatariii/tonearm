<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/media/brand/readme-wordmark-dark.svg">
    <img src="docs/media/brand/readme-wordmark-light.svg" alt="Tonearm" width="300">
  </picture>
</p>

<p align="center">
  <b>Your music, beautifully presented.</b><br>
  A native now-playing source for OBS Studio: thirty presets with colors drawn from the artwork,
  optional animated album art, a living vinyl turntable and visuals that follow your real audio.
</p>

<p align="center">
  <a href="https://github.com/vatariii/tonearm/releases/latest">
    <picture>
      <source media="(prefers-color-scheme: dark)" srcset="docs/media/brand/download-dark.svg">
      <img src="docs/media/brand/download-light.svg" alt="Download Tonearm for Windows" width="263" height="48">
    </picture>
  </a>
</p>

<p align="center">
  <sub>Windows 10 and 11, 64-bit &nbsp;·&nbsp; OBS Studio 30.2 or newer<br>
  Version 0.5.0 &nbsp;·&nbsp; A&nbsp;zip, no&nbsp;installer &nbsp;·&nbsp; <a href="LICENSE">Free&nbsp;and&nbsp;open&nbsp;source</a></sub>
</p>

<p align="center">
  <a href="#thirty-presets">Presets</a> &nbsp;·&nbsp;
  <a href="#four-layouts">Layouts</a> &nbsp;·&nbsp;
  <a href="#the-collection">Gallery</a> &nbsp;·&nbsp;
  <a href="#animated-album-artwork">Animated&nbsp;artwork</a> &nbsp;·&nbsp;
  <a href="#frequency-and-oscillo">Frequency</a> &nbsp;·&nbsp;
  <a href="#turntable">Turntable</a> &nbsp;·&nbsp;
  <a href="#features">Features</a> &nbsp;·&nbsp;
  <a href="#install">Install</a> &nbsp;·&nbsp;
  <a href="docs/troubleshooting.md">Help</a>
</p>

<br>

<p align="center">
  <img src="docs/media/hero.webp" width="880" alt="Four Tonearm overlays on a dark stage. The large Turntable card spins a copper record in front of its sleeve, changes to a song with a long title that scrolls, then returns. Below it sit an Apex bar with its diagonal cut and segmented progress and a Glass bar; beside it stands a tall Chromatic card with sleeves fanned behind the cover.">
</p>

Tonearm reads the track Windows already knows about, from Apple Music, Spotify or any other player in the volume flyout, and draws it inside OBS as a real source: title, artist, album, artwork and a progress bar that keeps moving between the player's updates. There's no browser source to host, no account to link and no API key to paste. Thirty presets and four layouts range from a slim bar along the bottom of the screen to a tall card beside your camera.

## Thirty presets

<p align="center">
  <img src="docs/media/presets.webp" width="880" alt="One expanded Tonearm card changing through the ten presets in turn, Glass, Minimal, Neon, Editorial, Turntable, Apex, Halo, Frequency, Chromatic and Arcade, with the active name underlined below. Frequency's bars move with audio, and Arcade redraws the cover as pixel art.">
</p>

Each preset is its own idea of what a now-playing card should be, with its own type, surface and transitions, and each one takes its colors from the cover that's playing.

| | |
|---|---|
| **Glass** | Frosts a blurred copy of the artwork into the card itself. |
| **Minimal** | Flat and quiet, showing only the time remaining. |
| **Neon** | Dark glass with a glowing edge and progress line. |
| **Editorial** | Sets the title in a serif over full-bleed artwork. |
| **Turntable** | Puts the sleeve on the deck and the record on the platter. [More below.](#turntable) |
| **Apex** | Cuts the cover on a diagonal behind a luminous seam, with a heavy italic title and a segmented progress strip. |
| **Halo** | Sets a round cover inside a fine progress ring. |
| **Frequency** | Adds eight bars that follow the real audio of an OBS source you choose. [More below.](#frequency-and-oscillo) |
| **Chromatic** | Fans palette-colored sleeves behind the cover over a field of the album's colors. |
| **Arcade** | Turns the cover into live pixel art inside a plum panel with stepped corners and a segmented progress bar. Animated covers are pixelated frame by frame. |
| **Capsule** | An island that opens for a new track, then rests as a slim pill. |
| **Mosaic** | Separate tiles with clear gutters: the cover, a cover-toned details tile and an inset rail. |
| **Aura** | A crisp cover overlapping a panel made from a softened crop of the cover itself. |
| **Gallery** | A plaster wall, a dark frame with a mat, and a wall label. |
| **Index** | An archival catalogue card with a ruled grid, field labels and a registration stripe. |
| **Column** | A slim color spine with the cover and the type on one axis. |
| **Cassette** | A tape shell with screws and a window where the reels turn as the song plays. |
| **Jewel** | A clear CD case with a silver disc turning under fixed iridescent light. |
| **Radio** | A brushed-aluminium receiver with a smoked-glass display and a tuning scale. |
| **Terminal** | A character-cell screen with a key column, a prompt and cell progress. |
| **Broadcast** | A stepped lower third: a dark title plate over a light band. |
| **Metro** | A route line whose stop moves with the song; the terminals carry the times. |
| **Paper** | Warm newsprint with a printed photograph, a masthead rule and ink type. |
| **Kinetic** | Type as the hero, with the artist set on an accent block. |
| **Oscillo** | Cover and type beside a scope that draws the real waveform of an OBS audio source. [More below.](#frequency-and-oscillo) |
| **Duotone** | Two solid fields: the cover in one, the type in the other, progress on the seam. |
| **Parallax** | Three planes: a back plate, the raised cover with its shadow, and a text plane. |
| **Cutout** | No card at all: cover, type and progress float on your scene with a dark outline. |
| **Cinema** | The whole cover in a letterbox with a credits-style title card. |
| **Ticket** | Printed stock with a body and a stub on either side of a punched perforation. |

The twenty presets from Capsule to Ticket are new in 0.5.0. Arcade is new in 0.4.2. Apex, Halo, Frequency and Chromatic are new in 0.4.0. The animation above cycles the first ten; [the collection](#the-collection) shows all thirty.

## Four layouts

<p align="center">
  <img src="docs/media/layouts.webp" width="880" alt="The Editorial preset in all four layouts at once, vertical, square, expanded and compact, changing track together.">
</p>

Every preset comes in four shapes: compact and expanded bars, a square card and a tall vertical card. Each layout rearranges its content for the size you give it, and everything is drawn at the source's real size, so a bigger source gets sharper instead of stretching.

## The collection

<p align="center">
  <img src="docs/media/collection.webp" width="880" alt="All thirty presets as square cards in six rows of five, each with its name beneath: Glass, Minimal, Neon, Editorial, Turntable; Apex, Halo, Frequency, Chromatic, Arcade; Capsule, Mosaic, Aura, Gallery, Index; Column, Cassette, Jewel, Radio, Terminal; Broadcast, Metro, Paper, Kinetic, Oscillo; Duotone, Parallax, Cutout, Cinema and Ticket.">
</p>

Thirty presets in four layouts make 120 overlays. Open a preset to see it in its vertical, square, expanded and compact layouts.

<details>
<summary><b>Glass</b></summary>
<br>
<img src="docs/media/presets/glass.webp" width="880" alt="Glass preset in its vertical, square, expanded and compact layouts">
</details>

<details>
<summary><b>Minimal</b></summary>
<br>
<img src="docs/media/presets/minimal.webp" width="880" alt="Minimal preset in its vertical, square, expanded and compact layouts">
</details>

<details>
<summary><b>Neon</b></summary>
<br>
<img src="docs/media/presets/neon.webp" width="880" alt="Neon preset in its vertical, square, expanded and compact layouts">
</details>

<details>
<summary><b>Editorial</b></summary>
<br>
<img src="docs/media/presets/editorial.webp" width="880" alt="Editorial preset in its vertical, square, expanded and compact layouts">
</details>

<details>
<summary><b>Turntable</b></summary>
<br>
<img src="docs/media/presets/turntable.webp" width="880" alt="Turntable preset in its vertical, square, expanded and compact layouts">
</details>

<details>
<summary><b>Apex</b></summary>
<br>
<img src="docs/media/presets/apex.webp" width="880" alt="Apex preset in its vertical, square, expanded and compact layouts">
</details>

<details>
<summary><b>Halo</b></summary>
<br>
<img src="docs/media/presets/halo.webp" width="880" alt="Halo preset in its vertical, square, expanded and compact layouts">
</details>

<details>
<summary><b>Frequency</b></summary>
<br>
<img src="docs/media/presets/frequency.webp" width="880" alt="Frequency preset in its vertical, square, expanded and compact layouts">
</details>

<details>
<summary><b>Chromatic</b></summary>
<br>
<img src="docs/media/presets/chromatic.webp" width="880" alt="Chromatic preset in its vertical, square, expanded and compact layouts">
</details>

<details>
<summary><b>Arcade</b></summary>
<br>
<img src="docs/media/presets/arcade.webp" width="880" alt="Arcade preset in its vertical, square, expanded and compact layouts: plum pixel-art panels with stepped corners, a pixelated neon-ring cover and a segmented progress bar">
</details>

<details>
<summary><b>Capsule</b></summary>
<br>
<img src="docs/media/presets/capsule.webp" width="880" alt="Capsule preset in its vertical, square, expanded and compact layouts">
</details>

<details>
<summary><b>Mosaic</b></summary>
<br>
<img src="docs/media/presets/mosaic.webp" width="880" alt="Mosaic preset in its vertical, square, expanded and compact layouts">
</details>

<details>
<summary><b>Aura</b></summary>
<br>
<img src="docs/media/presets/aura.webp" width="880" alt="Aura preset in its vertical, square, expanded and compact layouts">
</details>

<details>
<summary><b>Gallery</b></summary>
<br>
<img src="docs/media/presets/gallery.webp" width="880" alt="Gallery preset in its vertical, square, expanded and compact layouts">
</details>

<details>
<summary><b>Index</b></summary>
<br>
<img src="docs/media/presets/index.webp" width="880" alt="Index preset in its vertical, square, expanded and compact layouts">
</details>

<details>
<summary><b>Column</b></summary>
<br>
<img src="docs/media/presets/column.webp" width="880" alt="Column preset in its vertical, square, expanded and compact layouts">
</details>

<details>
<summary><b>Cassette</b></summary>
<br>
<img src="docs/media/presets/cassette.webp" width="880" alt="Cassette preset in its vertical, square, expanded and compact layouts">
</details>

<details>
<summary><b>Jewel</b></summary>
<br>
<img src="docs/media/presets/jewel.webp" width="880" alt="Jewel preset in its vertical, square, expanded and compact layouts">
</details>

<details>
<summary><b>Radio</b></summary>
<br>
<img src="docs/media/presets/radio.webp" width="880" alt="Radio preset in its vertical, square, expanded and compact layouts">
</details>

<details>
<summary><b>Terminal</b></summary>
<br>
<img src="docs/media/presets/terminal.webp" width="880" alt="Terminal preset in its vertical, square, expanded and compact layouts">
</details>

<details>
<summary><b>Broadcast</b></summary>
<br>
<img src="docs/media/presets/broadcast.webp" width="880" alt="Broadcast preset in its vertical, square, expanded and compact layouts">
</details>

<details>
<summary><b>Metro</b></summary>
<br>
<img src="docs/media/presets/metro.webp" width="880" alt="Metro preset in its vertical, square, expanded and compact layouts">
</details>

<details>
<summary><b>Paper</b></summary>
<br>
<img src="docs/media/presets/paper.webp" width="880" alt="Paper preset in its vertical, square, expanded and compact layouts">
</details>

<details>
<summary><b>Kinetic</b></summary>
<br>
<img src="docs/media/presets/kinetic.webp" width="880" alt="Kinetic preset in its vertical, square, expanded and compact layouts">
</details>

<details>
<summary><b>Oscillo</b></summary>
<br>
<img src="docs/media/presets/oscillo.webp" width="880" alt="Oscillo preset in its vertical, square, expanded and compact layouts">
</details>

<details>
<summary><b>Duotone</b></summary>
<br>
<img src="docs/media/presets/duotone.webp" width="880" alt="Duotone preset in its vertical, square, expanded and compact layouts">
</details>

<details>
<summary><b>Parallax</b></summary>
<br>
<img src="docs/media/presets/parallax.webp" width="880" alt="Parallax preset in its vertical, square, expanded and compact layouts">
</details>

<details>
<summary><b>Cutout</b></summary>
<br>
<img src="docs/media/presets/cutout.webp" width="880" alt="Cutout preset in its vertical, square, expanded and compact layouts">
</details>

<details>
<summary><b>Cinema</b></summary>
<br>
<img src="docs/media/presets/cinema.webp" width="880" alt="Cinema preset in its vertical, square, expanded and compact layouts">
</details>

<details>
<summary><b>Ticket</b></summary>
<br>
<img src="docs/media/presets/ticket.webp" width="880" alt="Ticket preset in its vertical, square, expanded and compact layouts">
</details>

## Animated album artwork

<p align="center">
  <a href="docs/media/artwork/artwork.mp4"><img src="docs/media/artwork/artwork.webp" width="880" alt="Five Tonearm overlays recorded in OBS, each playing an album's Apple Music motion artwork: SZA's SOS (waves around a figure on a diving board), Mariah Carey's Merry Christmas (falling snow), Ariana Grande's Positions, Shawn Mendes's Wonder and Katy Perry's 143 (a swirling pink vortex)."></a>
</p>

Many albums on Apple Music have a moving cover. Turn on **Animated artwork** and Tonearm finds that video for the album you're playing and plays it in place of the still cover, masked into whichever preset and layout you use. The clip above is a screen recording of Tonearm in OBS Studio on Windows 11 with Apple Music, edited only to crop it. ([MP4](docs/media/artwork/artwork.mp4), [GIF](docs/media/artwork/artwork.gif))

- **Off unless you turn it on.** Track details always come from Windows on your PC. Only with this setting on does Tonearm send the artist and album name to an independent artwork lookup service to find the video.
- **Cached on your PC.** Each video is downloaded once to `%LOCALAPPDATA%\Tonearm\MotionCache`. The next time the album plays, it starts instantly with no lookup.
- **Light on the GPU and memory.** *Smart* quality picks a resolution that matches the card's size on screen, instead of decoding 4K for a small overlay. Videos up to 1080p are decoded on the CPU, which uses far less memory and video memory than OBS's hardware decoder for a little more CPU, and changing albums no longer makes OBS skip frames in our tests. A source that's hidden or has nothing playing for a minute closes its video and frees the memory.
- **Never a blank card.** When an album has no motion artwork, or the lookup fails, the still cover stays exactly as it was.

You can also skip the online lookup and point Tonearm at a folder of your own videos. [Animated artwork](docs/animated-artwork.md) explains matching, quality, the cache and privacy.

## Frequency and Oscillo

<p align="center">
  <img src="docs/media/frequency.webp" width="880" alt="The Frequency preset in its vertical, square, expanded and compact layouts. Eight bars rise and fall with the music while the track plays.">
</p>

Frequency and Oscillo are the two presets that listen. Pick an OBS audio source, ideally an **Application Audio Capture** of your music player, and eight bars follow what that source actually plays, from bass on the left to treble on the right. Sensitivity, smoothing and peak markers are adjustable. Oscillo draws the same source as a live waveform trace in a small scope instead of bars.

- **Real audio or nothing.** With no source, a muted player or silence, the bars or trace rest in its finished, unlit state. It never animates on its own, never guesses from the track's progress and never falls back to your microphone or desktop audio.
- **Stays on your PC.** The audio is analyzed in memory 50 times a second and then discarded. Nothing is recorded, stored or sent anywhere.
- **Calmer under Reduce motion,** without peak markers.

The clip above is rendered by Tonearm's own analyzer and renderer from generated test audio. [Frequency audio](docs/frequency-audio.md) explains what it measures and how to pick a source.

## Turntable

<p align="center">
  <img src="docs/media/turntable/palettes.webp" width="880" alt="Five Turntable cards in the square layout, each with a real album: SZA's SOS on blue vinyl, Shawn Mendes's Wonder on black, Mariah Carey's Merry Christmas on red, Ariana Grande's Positions on black and Katy Perry's 143 on deep pink.">
</p>

The album sleeve stands at the back of the deck, and the record turns in front of it under a fixed light, so you can see it spin. When you pause, the tonearm lifts to its rest and the platter coasts to a stop. When the next song starts, a fresh record settles onto the platter and the arm sets down on the lead-in.

- **A pressing for every album.** The vinyl takes its color from the cover but never blends into the sleeve. Dark covers get bright records and light covers get deep ones. Black-and-white covers get classic black vinyl.
- **Labels with character.** Each album gets its own center label in one of five understated styles, so a whole album plays on the same record.
- **The arm follows the song.** It tracks inward from the outer grooves as the song plays.
- **Motion artwork on the sleeve.** With animated artwork on, the cover moves on the sleeve, never on the vinyl.

## Features

- **Finds your music automatically.** Anything that shows up in the Windows media flyout works. Apple Music, Spotify, TIDAL, Deezer, Amazon Music, foobar2000, MusicBee, VLC and Media Player are recognised by name.
- **Picks the right player.** Automatic, a preferred order, or a strict allow list. Browsers are left out unless you include them, because they also report videos and ads.
- **Colors from the artwork, kept readable.** Accent and tint come from the cover, and text is checked against the real background to meet WCAG AA contrast.
- **Smooth progress.** Players report their position only now and then, so Tonearm counts forward between reports and glides across seeks.
- **Considered motion.** Track changes, late-arriving artwork, pause and resume each have their own transition. Long titles scroll with soft edges. *Reduce motion* swaps everything for short crossfades and keeps the still cover.
- **Handles silence.** Paused (dim, keep or hide after a delay), nothing playing (hide or show a message) and player closed are all covered.
- **Presets as files.** Export your settings to JSON and import them into another scene or PC.
- **Cheap to run.** Text and surfaces are drawn on a background thread only when something changes; each frame the GPU composites a few textures. A source that isn't visible in any scene does no work at all.

## Install

1. Download `tonearm-v0.5.0-windows-x64.zip` from the [latest release](https://github.com/vatariii/tonearm/releases/latest). Not the `-pdb` zip, and not the source code archives.
2. Close OBS completely, including from the system tray.
3. Extract the zip into your OBS folder, usually `C:\Program Files\obs-studio`. It contains an `obs-plugins` and a `data` folder that **merge** into the ones already there; if Windows asks, choose to merge, never to replace.
4. Start OBS, click **+** under Sources and add **Tonearm Now Playing**.

You'll end up with `obs-plugins\64bit\tonearm.dll` and `data\obs-plugins\tonearm\`. To uninstall, close OBS and delete just those two; leave the rest of the `obs-plugins` and `data` folders alone. [Getting started](docs/getting-started.md) covers the details, the alternative `C:\ProgramData` location, and first-time setup. The separate `-pdb` zip holds debug symbols and is only needed for crash reports.

### Requirements

| | |
|---|---|
| Windows | Windows 10 version 1809 or newer, or Windows 11, 64-bit |
| OBS Studio | 30.2 or newer, 64-bit |
| Players | Anything in the Windows media flyout |
| Animated artwork | Optional. Needs an internet connection the first time each album is played |
| Linux, macOS | Builds and runs with sample tracks only; there is no media connection yet |

## Privacy and limitations

### Privacy

Without animated artwork, Tonearm makes no network requests: everything it shows comes from Windows on your PC. With the online animated artwork turned on, it sends the current artist and album name to the third-party lookup service [artwork.m8tec.top](https://artwork.m8tec.top), may ask Apple's public iTunes Search API about the same album to confirm the right edition, and downloads the video from Apple's CDN. Albums already in the cache need no requests at all. It never sends your Apple ID, credentials or listening history. Setting a local artwork folder turns the online lookup off entirely.

### Limitations

- **The motion artwork lookup is unofficial.** It relies on an independent service that isn't run by Apple or by Tonearm. It can change or go away, and not every album has motion artwork.
- **Frequency needs an audio source.** Windows media controls carry metadata, not audio, so the Frequency meter listens to an OBS audio source you pick. Without one it rests; it never animates on its own.
- **Position is extrapolated** between the player's reports and is accurate to about a second.
- **Artwork resolution is up to the player.** Some players hand Windows a small thumbnail, which looks soft on large layouts.
- **No playback controls.** Tonearm shows what's playing; it doesn't play, pause or skip.
- **Live data on Windows only** for now.

More in [Troubleshooting](docs/troubleshooting.md).

## Documentation

[Getting started](docs/getting-started.md) · [Settings reference](docs/settings.md) · [Animated artwork](docs/animated-artwork.md) · [Frequency audio](docs/frequency-audio.md) · [Troubleshooting](docs/troubleshooting.md) · [Architecture](docs/architecture.md) · [Building](docs/building.md) · [Testing](docs/testing.md) · [Changelog](CHANGELOG.md) · [Media design](docs/media/DESIGN.md)

## Building from source

```sh
cmake -S . -B build -DTONEARM_BUILD_TESTS=ON
cmake --build build --config RelWithDebInfo
ctest --test-dir build -C RelWithDebInfo
```

Windows needs Visual Studio 2022, the Windows SDK and a libobs SDK; Linux needs `libobs-dev` and `libpango1.0-dev`. See [Building](docs/building.md). Every image on this page except the animated-artwork recording is rendered by Tonearm's own scene and rasterizer code, using the tools in [`tools/media`](tools/media).

## License and credits

Tonearm is free software under the GNU General Public License, version 2 or any later version. See [LICENSE](LICENSE). Tonearm is an independent software project created by Carlos under Vatari.

It bundles Inter, IBM Plex Sans, IBM Plex Mono and EB Garamond under the SIL Open Font License 1.1 ([NOTICE.md](NOTICE.md)). Thanks to lingeriegoat for [OBSSpotifyPlugin](https://github.com/lingeriegoat/OBSSpotifyPlugin), which showed that a native SMTC overlay for OBS was worth doing well, and to [CoverPy](https://github.com/matteing/coverpy) for documenting how Apple Music motion artwork is structured.

The album artwork in the Turntable examples and the animated-artwork recording belongs to the artists and their labels, and is shown only to demonstrate what Tonearm displays; see [NOTICE.md](NOTICE.md#media-in-this-repository). The sample tracks in every other image are invented. Apple Music, Spotify and other product names belong to their owners. Tonearm is not affiliated with or endorsed by any of them, or by the OBS Project.

<br>

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/media/brand/tonearm-by-vatari-inline-dark.svg">
    <img src="docs/media/brand/tonearm-by-vatari-inline-light.svg" alt="Tonearm by Vatari" width="270">
  </picture>
</p>

<p align="center"><sub>Created by <a href="https://carlosk.me">Carlos</a> · A Vatari project</sub></p>
