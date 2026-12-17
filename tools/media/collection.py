# SPDX-License-Identifier: GPL-2.0-or-later
"""collection.webp: all thirty presets at a glance, as square cards in rows of five.

The first row is the original five, the second the four added in 0.4.0 plus
Arcade from 0.4.2, and the last four the twenty studio presets from 0.5.0, each
with its name beneath and a sample track that differs from its neighbours, so
the collection reads in one look before the per-preset sheets.
"""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from common import *  # noqa: E402,F403

OUT = ROOT / "docs" / "media"
ROWS = [
    [("Glass", 1), ("Minimal", 4), ("Neon", 2), ("Editorial", 0), ("Turntable", 0)],
    [("Apex", 2), ("Halo", 1), ("Frequency", 4), ("Chromatic", 0), ("Arcade", 1)],
    [("Capsule", 2), ("Mosaic", 0), ("Aura", 1), ("Gallery", 4), ("Index", 2)],
    [("Column", 1), ("Cassette", 2), ("Jewel", 0), ("Radio", 4), ("Terminal", 1)],
    [("Broadcast", 0), ("Metro", 2), ("Paper", 4), ("Kinetic", 1), ("Oscillo", 2)],
    [("Duotone", 4), ("Parallax", 1), ("Cutout", 0), ("Cinema", 2), ("Ticket", 4)],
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
        shot = Shot(preset, "square", track, scale=s, audio="synth" if preset in ("frequency", "oscillo") else "none")
        place_card(bg, render_still(shot), x + (SIDE - cw * s) / 2, y + (SIDE - ch * s) / 2)
        d.text((x + SIDE / 2, y + SIDE + 36), name, font=f, fill=PAPER + (235,), anchor="mm")
        x += SIDE + GAP
    y += SIDE + CAPTION + ROWGAP
save_webp(bg, OUT / "collection.webp", quality=90)
save_png(bg, Path(sys.argv[1] if len(sys.argv) > 1 else "/tmp/tonearm-media") / "collection.png")
print(bg.size)
