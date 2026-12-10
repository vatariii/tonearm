# SPDX-License-Identifier: GPL-2.0-or-later
"""collection.webp: all ten presets at a glance, as square cards in two rows.

The first row is the original five and the second the four added in 0.4.0 plus
Arcade from 0.4.2, each with its name beneath and a sample track that differs
from its neighbours, so the collection reads in one look before the per-preset
sheets.
"""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from common import *  # noqa: E402,F403

OUT = ROOT / "docs" / "media"
ROWS = [
    [("Glass", 1), ("Minimal", 4), ("Neon", 2), ("Editorial", 0), ("Turntable", 0)],
    [("Apex", 2), ("Halo", 1), ("Frequency", 4), ("Chromatic", 0), ("Arcade", 1)],
]
W, SIDE, GAP, CAPTION, ROWGAP, PADY = 1760, 288, 40, 64, 36, 64

H = PADY * 2 + len(ROWS) * (SIDE + CAPTION) + (len(ROWS) - 1) * ROWGAP
bg = stage((W, H), tint=(150, 120, 190), glow_at=(0.5, -0.15))
d = ImageDraw.Draw(bg)
f = font("Inter-Medium.otf", 28)
y = PADY
for row in ROWS:
    x = (W - (len(row) * SIDE + (len(row) - 1) * GAP)) / 2
    for name, track in row:
        preset = name.lower()
        cw, ch = card_size(preset, "square")
        s = SIDE / max(cw, ch)
        shot = Shot(preset, "square", track, scale=s, audio="synth" if preset == "frequency" else "none")
        place_card(bg, render_still(shot), x + (SIDE - cw * s) / 2, y + (SIDE - ch * s) / 2)
        d.text((x + SIDE / 2, y + SIDE + 36), name, font=f, fill=PAPER + (235,), anchor="mm")
        x += SIDE + GAP
    y += SIDE + CAPTION + ROWGAP
save_webp(bg, OUT / "collection.webp", quality=90)
save_png(bg, Path(sys.argv[1] if len(sys.argv) > 1 else "/tmp/tonearm-media") / "collection.png")
print(bg.size)
