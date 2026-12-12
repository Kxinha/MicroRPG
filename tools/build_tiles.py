#!/usr/bin/env python3
"""Builds tiles.png, the art of the dungeon floors.

  tools/build_tiles.py "SRC_DIR/Dungeon Crawl Stone Soup Full"

The source is the CC0 tile set of Dungeon Crawl Stone Soup, by its many tile
artists (https://opengameart.org/content/dungeon-crawl-32x32-tiles). The tiles
are only levelled, so the heroes and monsters stand out on every floor.

Every cell is 32 px with a 1 px border of its own edge, so scaling never bleeds.
One row per biome (world.gd order, then the sanctuary): 6 floors, 4 walls.
Last row: door, open door, stairs, shut stairs, acid, tar, frost, lava, void, torch.
"""
import os, sys
from PIL import Image

SRC = os.path.join(sys.argv[1], "dungeon")
OUT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "tiles.png")


def n(stem, idx): return [stem % i for i in idx]
# floors (the first three are the common ones), walls, tint, saturation, [brightness of the floor, of the wall]
B = [
    (n("grey_dirt_%d_new", [0, 1, 2]) + n("cobble_blood_%d_new", [7, 8, 9]), n("catacombs_%d", [0, 1, 2, 3]), (0.88, 1.0, 1.22), 0.6, 0.13, 0.27),
    (n("pebble_brown_%d_new", [0, 1, 2, 3]) + n("orc_%d", [5, 7]), n("orc_%d", [0, 1, 2, 3]), (1.05, 1.0, 0.85), 0.8, 0.14, 0.28),
    (["bog_green_0_new", "moss_0", "bog_green_0_new", "moss_1", "bog_green_2_new", "bog_green_1_new"], n("wall_vines_%d", [1, 2, 4, 6]), (0.85, 1.0, 0.85), 0.5, 0.12, 0.28),
    (n("sandstone_floor_%d", [0, 1, 2, 5, 7, 9]), n("sandstone_wall_%d", [0, 2, 5]) + ["tomb_0"], (1.1, 0.98, 0.78), 0.62, 0.17, 0.36),
    (n("ice_%d_new", [0, 1, 2]) + n("frozen_%d", [2, 5, 9]), n("marble_wall_%d", [1, 5, 6, 8]), (0.8, 1.0, 1.25), 0.75, 0.19, 0.42),
    (n("crystal_floor_%d", [0, 1, 2, 3, 4, 5]), n("crystal_wall_%d", [1, 3, 7, 10][:3]) + ["crystal_wall_11"], (1.25, 0.6, 1.5), 0.0, 0.13, 0.34),
    (n("rect_gray_%d_new", [0, 1, 2, 3]) + n("mesh_%d_new", [0, 2]), n("stone_2_dark_%d", [0, 1]) + ["stone_2_dark0", "stone_black_marked_3"], (0.98, 0.92, 1.2), 0.8, 0.12, 0.21),
    (n("grey_dirt_b_%d", [0, 1, 3, 4, 5, 7]), n("lab-rock_%d", [0, 1, 2, 3]), (1.3, 0.95, 0.75), 0.75, 0.12, 0.25),
    (n("demonic_red_%d", [1, 1, 7, 2, 5, 9]), n("wall_flesh_%d", [0, 2, 3, 6]), (1.25, 0.68, 0.72), 0.6, 0.14, 0.30),
    (n("black_cobalt_%d", [5, 9, 10, 6, 2, 12]), n("zot_blue_%d_new", [0, 1, 2, 3]), (0.95, 0.62, 1.35), 0.45, 0.11, 0.24),
    (n("volcanic_floor_%d", [0, 1, 2, 3, 4, 6]), n("hell_%d", [1, 2, 4, 7]), (1.2, 0.85, 0.75), 0.38, 0.11, 0.24),
    (n("etched_%d", [0, 1, 2, 3, 4, 5]), n("abyss/abyss_darkgray_%d", [0, 2, 4, 6]), (0.8, 0.55, 1.45), 0.35, 0.08, 0.17),
    (n("limestone_%d", [0, 1, 2, 4, 6, 9]), n("church_%d", [0, 1, 2, 4]), (0.85, 1.08, 1.1), 0.5, 0.24, 0.44),
]
SPECIAL = [("doors/closed_door", None), ("doors/open_door", None), ("gateways/stone_stairs_down", None), ("gateways/stone_stairs_down", ((0.8, 0.9, 1.1), 0.0, 0.18)),
    ("floor/acidic_floor_0", ((1, 1, 1), 1.0, 0.30)), ("water/deep_water_murky", ((1.0, 0.8, 0.6), 0.2, 0.17)), ("water/deep_water", ((0.75, 1.1, 1.3), 0.7, 0.36)),
    ("floor/lava_1", ((1, 1, 1), 1.0, 0.42)), ("floor/mesh_3_new", ((1.0, 0.4, 1.6), 0.3, 0.16)), ("wall/torches/torch_1", None)]

def level(im, tint, sat, bright):
    """Same picture, at the wanted brightness and colour."""
    im = im.convert("RGB")
    px = [im.getpixel((x, y)) for y in range(32) for x in range(32)]
    lum = [0.3 * r + 0.59 * g + 0.11 * b for r, g, b in px]
    gain = bright * 255.0 / max(1.0, sum(lum) / len(lum))
    out = [tuple(min(255, int((l + (c - l) * sat) * t * gain)) for c, t in zip(p, tint)) for p, l in zip(px, lum)]
    im.putdata(out)
    return im

sheet = Image.new("RGBA", (340, 34 * (len(B) + 1)))
def put(path, col, row, how):
    im = Image.open(os.path.join(SRC, path + ".png")).convert("RGBA").crop((0, 0, 32, 32))
    if how: im = level(im, *how)
    cell = Image.new("RGBA", (34, 34))
    for dx, dy in [(0, 0), (2, 0), (0, 2), (2, 2), (1, 0), (0, 1), (2, 1), (1, 2), (1, 1)]: cell.paste(im, (dx, dy)) if how else None
    cell.paste(im, (1, 1))
    sheet.paste(cell, (col * 34, row * 34))

for row, (floors, walls, tint, sat, fb, wb) in enumerate(B):
    for i, name in enumerate(floors): put("floor/" + name, i, row, (tint, sat, fb))
    for i, name in enumerate(walls): put("wall/" + name, 6 + i, row, (tint, sat, wb))
for i, (name, how) in enumerate(SPECIAL): put(name, i, len(B), how)
sheet.save(OUT, optimize=True)
print(OUT, sheet.size, os.path.getsize(OUT))
