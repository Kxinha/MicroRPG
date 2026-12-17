#include "minimap.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace {
// port: LIQUIDS colors, darkened 35% on the map
Color liquid_col(const std::string& l) {
    Color c{255, 140, 38, 255};
    if (l == "ACID") c = {102, 255, 77, 255};
    else if (l == "TAR") c = {191, 153, 89, 255};
    else if (l == "FROST") c = {128, 217, 255, 255};
    else if (l == "VOID") c = {153, 89, 255, 255};
    return {(unsigned char)(c.r * 0.65f), (unsigned char)(c.g * 0.65f), (unsigned char)(c.b * 0.65f), 255};
}

// port: _map_px
Color map_px(const World& w, int x, int y, Color liquid) {
    if (!w.is_explored(x, y)) return {0, 0, 0, 0};
    switch (w.map.at(x, y)) {
    case tile::WALL: case '%': return {0, 0, 0, 0};
    case tile::DOOR: return {153, 97, 46, 255};
    case tile::SHRINE: return {64, 230, 242, 255};
    case tile::POOL: return liquid;
    case tile::BRAZIER: return {191, 128, 51, 255};
    case tile::BRAZIER_LIT: return {255, 191, 64, 255};
    default: return w.is_visible(x, y) ? Color{77, 94, 122, 255} : Color{41, 48, 66, 255};
    }
}

struct Mark { float x, y, size; Color c; };
// port: _draw_map_marks (the marks of systems this port has: stairs, chests, monsters in sight, the hero)
void draw_marks(const World& w, Vector2 o, Rectangle view, float s, float m) {
    std::vector<Mark> marks;
    if (w.is_explored(w.stairs.x, w.stairs.y))
        marks.push_back({w.stairs.x + 0.5f, w.stairs.y + 0.5f, 2.2f, w.stairs_unlocked() ? Color{242, 204, 64, 255} : Color{153, 153, 166, 255}});
    for (const Item& it : w.items)
        if (it.k == 'C' && w.is_explored((int)it.x, (int)it.y)) marks.push_back({it.x, it.y, 1.6f, {255, 217, 51, 255}});
    for (const Enemy& e : w.enemies)
        if (e.hp > 0 && w.is_visible((int)e.x, (int)e.y)) marks.push_back({e.x, e.y, 1.6f, {242, 64, 77, 255}});
    marks.push_back({w.hero.x, w.hero.y, 2.2f, {77, 191, 255, 255}});
    for (const Mark& k : marks) {
        if (k.x < view.x || k.y < view.y || k.x >= view.x + view.width || k.y >= view.y + view.height) continue;
        float cx = o.x + (k.x - view.x) * s, cy = o.y + (k.y - view.y) * s, hs = k.size * m;
        DrawRectangleV({cx - hs, cy - hs}, {hs * 2, hs * 2}, k.c);
    }
}
} // namespace

void MiniMap::update(const World& wd) {
    if (wd.map.w <= 0) return;
    if (wd.map.w != w || wd.map.h != h || tex.id == 0) {
        unload();
        w = wd.map.w; h = wd.map.h;
        img = GenImageColor(w, h, BLANK);
        tex = LoadTextureFromImage(img);
        SetTextureFilter(tex, TEXTURE_FILTER_POINT);
        vis_rev = map_rev = -1;
    }
    if (wd.vis_rev == vis_rev && wd.map.rev == map_rev) return;
    vis_rev = wd.vis_rev; map_rev = wd.map.rev;
    Color liquid = liquid_col(wd.liquid());
    Color* px = (Color*)img.data;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) px[y * w + x] = map_px(wd, x, y, liquid);
    UpdateTexture(tex, img.data);
}

void MiniMap::unload() {
    if (tex.id) UnloadTexture(tex);
    if (img.data) UnloadImage(img);
    tex = {}; img = {};
}

// port: _draw_minimap, 60 x 42 tiles around the hero, 3 px a tile
void draw_minimap(const World& w, MiniMap& m, int sw, int) {
    m.update(w);
    if (m.tex.id == 0) return;
    float s = 3;
    Rectangle view{0, 0, (float)std::min(w.map.w, 60), (float)std::min(w.map.h, 42)};
    view.x = std::clamp(std::floor(w.hero.x - view.width / 2), 0.0f, (float)w.map.w - view.width);
    view.y = std::clamp(std::floor(w.hero.y - view.height / 2), 0.0f, (float)w.map.h - view.height);
    Vector2 sz{view.width * s, view.height * s};
    Vector2 o{sw - sz.x - 12, 12};
    DrawRectangleV({o.x - 4, o.y - 4}, {sz.x + 8, sz.y + 8}, Color{8, 10, 18, 217});
    DrawTexturePro(m.tex, view, {o.x, o.y, sz.x, sz.y}, {0, 0}, 0, WHITE);
    draw_marks(w, o, view, s, 1.0f);
}

// port: _draw_big_map (M)
void draw_big_map(const World& w, MiniMap& m, int sw, int sh) {
    m.update(w);
    if (m.tex.id == 0) return;
    float scale = std::min((sw - 120.0f) / w.map.w, (sh - 140.0f) / w.map.h);
    float mw = w.map.w * scale, mh = w.map.h * scale, ox = (sw - mw) / 2, oy = (sh - mh) / 2;
    DrawRectangleV({ox - 12, oy - 30}, {mw + 24, mh + 44}, Color{8, 10, 18, 240});
    DrawRectangleLinesEx({ox - 12, oy - 30, mw + 24, mh + 44}, 2, Color{77, 115, 166, 255});
    DrawText(("FLOOR " + std::to_string(w.floor_num) + "  |  M to close").c_str(), (int)ox, (int)oy - 24, 16, Color{102, 209, 255, 255});
    DrawTexturePro(m.tex, {0, 0, (float)w.map.w, (float)w.map.h}, {ox, oy, mw, mh}, {0, 0}, 0, WHITE);
    draw_marks(w, {ox, oy}, {0, 0, (float)w.map.w, (float)w.map.h}, scale, std::clamp(scale * 0.35f, 1.0f, 2.2f));
}
