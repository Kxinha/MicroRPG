// The minimap (top right) and the big map (M). port: main.gd _map_px, _update_map_tex,
// _draw_map_marks, _draw_minimap, _draw_big_map. One pixel per tile, repainted only when the sight
// or the map changed.
#pragma once
#include "render.h"

struct MiniMap {
    Image img{};
    Texture2D tex{};
    int w = 0, h = 0, vis_rev = -1, map_rev = -1;
    void update(const World& w);
    void unload();
};
void draw_minimap(const World& w, MiniMap& m, int sw, int sh);
void draw_big_map(const World& w, MiniMap& m, const std::string& map_key, int sw, int sh); // map_key: the key that closes it
