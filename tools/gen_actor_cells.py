#!/usr/bin/env python3
# Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
# SPDX-License-Identifier: GPL-3.0-or-later

"""Reads actors.gd of the Godot MicroRPG and writes src/game/actor_cells.h.
   tools/gen_actor_cells.py ~/Projects/micro-rpg/actors.gd
The sprite sheet assets/actors.png comes from the same build (tools/build_actors.py there)."""
import re, sys, os
src = open(sys.argv[1]).read()
cols = int(re.search(r"const COLS := (\d+)", src).group(1))
px = int(re.search(r"const PX := (\d+)", src).group(1))
cells = re.findall(r'"([^"]+)": (\d+)', re.search(r"const CELL := \{(.*)\}", src).group(1))
out = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "src/game/actor_cells.h")
with open(out, "w") as f:
    f.write("// Made by tools/gen_actor_cells.py, do not edit. Where every sprite is in assets/actors.png\n#pragma once\n\n")
    f.write(f"constexpr int ACTOR_COLS = {cols};\nconstexpr int ACTOR_PX = {px};\n\n")
    f.write("struct ActorCell { const char* name; int idx; };\n")
    f.write("inline constexpr ActorCell ACTOR_CELLS[] = {\n")
    for k, v in cells: f.write(f'    {{"{k}", {v}}},\n')
    f.write("};\n")
print(f"{len(cells)} cells -> {out}")
