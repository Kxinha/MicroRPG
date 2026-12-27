/* Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE. */
/* SPDX-License-Identifier: GPL-3.0-or-later */

// The minimap (top right) and the big map (M). port: main.gd _map_px, _update_map_tex,
// _draw_map_marks, _draw_minimap, _draw_big_map. One pixel per tile, repainted only when the sight
// or the map changed.
#pragma once
#include "render.h"

struct MiniMap {
    Image img{};
    Texture2D tex{};
    int w = 0, h = 0, vis_rev = -1, map_rev = -1, floor_num = -1;
    int last_hx = -999, last_hy = -999;
    std::vector<V2i> last_party;
    std::vector<Color> sub;
    void update(const World& w);
    void unload();
};
void draw_minimap(const World& w, MiniMap& m, int sw, int sh, int local_pid = 1);
void draw_big_map(const World& w, MiniMap& m, const std::string& map_key, const std::string& ping_key, int sw, int sh, int local_pid = 1); // map_key closes it
Rectangle big_map_rect(const World& w, int sw, int sh); // port: _big_map_rect (pings on the big map)
