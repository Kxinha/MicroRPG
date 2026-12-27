// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later

#include "ui.h"
#include "minimap.h"
#include "render_util.h"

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
    case tile::STAR: return {191, 242, 255, 255};
    default: return w.is_visible(x, y) ? Color{77, 94, 122, 255} : Color{41, 48, 66, 255};
    }
}

struct Mark { float x, y, size; Color c; };
// port: _draw_map_marks
void draw_marks(const World& w, Vector2 o, Rectangle view, float s, float m, int local_pid) {
    std::vector<Mark> marks;
    auto in_view = [&](float x, float y) {
        return x >= view.x && y >= view.y && x < view.x + view.width && y < view.y + view.height;
    };
    auto explored = [&](float x, float y) { return in_view(x, y) && w.is_explored((int)x, (int)y); };
    if (w.is_explored(w.stairs.x, w.stairs.y))
        marks.push_back({w.stairs.x + 0.5f, w.stairs.y + 0.5f, 2.2f, w.stairs_unlocked() ? gcol(0.95f, 0.8f, 0.25f) : gcol(0.6f, 0.6f, 0.65f)});
    for (const Item& it : w.items) {
        if (!explored(it.x, it.y)) continue;
        if (it.owner_pid > 0 && it.owner_pid != local_pid) continue;
        if (it.k == 'C' && (it.owner_pid == 0 && it.gift_pid == 0 && w.item_taken(it, local_pid))) continue;
        if (it.k == 'C') marks.push_back({it.x, it.y, 1.6f, gcol(1.0f, 0.85f, 0.2f)});
        if (it.k == 'Y') { // a pylon, in its own color
            Color pc = WHITE;
            if (it.mk == "power") pc = gcol(1.0f, 0.35f, 0.25f);
            else if (it.mk == "fortune") pc = gcol(1.0f, 0.85f, 0.25f);
            else if (it.mk == "aegis") pc = gcol(0.45f, 0.75f, 1.0f);
            else if (it.mk == "conduit") pc = gcol(0.7f, 0.85f, 1.0f);
            else if (it.mk == "arcane") pc = gcol(0.8f, 0.45f, 1.0f);
            marks.push_back({it.x, it.y, 2.0f, pc});
        } else if (it.k == 'B') marks.push_back({it.x, it.y, 2.2f, ui::UI_VIOLET}); // the vault shrine
        else if (it.k == 'A') marks.push_back({it.x, it.y, 2.2f, gcol(0.85f, 0.15f, 0.25f)}); // an altar of pact
    }
    for (const Enemy& e : w.enemies) // the nemesis is always on the map
        if (e.nem > 0) marks.push_back({e.x, e.y, 2.6f, gcol(1.0f, 0.3f, 0.25f)});
    if (w.bounty_active() && w.bounty.k == "wanted") // and so is the bounty target
        for (const Enemy& e : w.enemies)
            if (e.wanted) marks.push_back({e.x, e.y, 2.4f, gcol(1.0f, 0.25f, 0.2f)});
    const Color PORTAL[3] = {gcol(0.3f, 0.8f, 1.0f), gcol(1.0f, 0.6f, 0.2f), gcol(0.85f, 0.4f, 1.0f)};
    for (const Portal& po : w.portals)
        if (explored(po.x, po.y)) marks.push_back({po.x, po.y, 2.0f, PORTAL[std::abs(po.pair) % 3]});
    if (w.reaper.on) { marks.push_back({w.reaper.x, w.reaper.y, 3.0f, BLACK}); marks.push_back({w.reaper.x, w.reaper.y, 1.8f, gcol(1, 0, 0)}); }
    for (const Rune& ru : w.runes)
        if (explored(ru.x, ru.y)) marks.push_back({ru.x, ru.y, 2.2f, ru.st == 2 ? gcol(0.35f, 1.0f, 0.85f) : gcol(0.5f, 0.7f, 1.0f)});
    if (w.trial.present && explored(w.trial.x, w.trial.y)) marks.push_back({w.trial.x, w.trial.y, 2.0f, gcol(0.78f, 0.5f, 1.0f)});
    int amulets = w.gpow("Amulet");
    if (local_pid > 1) {
        for (const PartyHero& ph : w.party) {
            if (ph.pid == local_pid) {
                amulets = items::power(ph.gear[NECK].kind, ph.gear[NECK].tier);
                if (ph.gear[NECK].kind != "Amulet") amulets = 0;
                break;
            }
        }
    }
    int left = w.enemies_left(); // Hunter's Eye: the last foes show anywhere
    bool radar = !w.is_safe && !w.enemies.empty() && amulets > 0 && ((int)w.enemies.size() <= amulets || (left > 0 && left <= amulets));
    for (const Enemy& e : w.enemies) {
        if (e.hp <= 0 || !in_view(e.x, e.y) || w.hunter_hidden(e)) continue; // Hunted: seen only up close
        if (radar || w.is_visible((int)e.x, (int)e.y)) marks.push_back({e.x, e.y, 1.6f, gcol(0.95f, 0.25f, 0.3f)});
    }
    for (const Item& it : w.items) { // gear lying on the floor (only this hero's own drops or gifts)
        if (it.k != 'G' || !explored(it.x, it.y)) continue;
        if (it.owner_pid > 0 && it.owner_pid != local_pid) continue;
        if (it.owner_pid == 0 && it.gift_pid == 0 && w.item_taken(it, local_pid)) continue;
        marks.push_back({it.x, it.y, 1.5f, gcol(0.8f, 0.55f, 1.0f)});
    }
    for (const Item& it : w.items) // the ghost merchant
        if (it.k == 'P' && explored(it.x, it.y)) marks.push_back({it.x, it.y, 2.4f, gcol(0.6f, 0.95f, 1.0f)});
    for (const Ping& g : w.pings) { // the party's marks pulse
        float pulse = 2.4f + std::sin(w.time_s * 8.0f) * 0.8f;
        marks.push_back({g.x, g.y, pulse + 1.0f, BLACK});
        marks.push_back({g.x, g.y, pulse, ping_color(g.k)});
    }
    for (const PartyHero& ph : w.party) {
        if (ph.pid == local_pid) continue;
        marks.push_back({ph.x, ph.y, 2.2f, ph.alive ? gcol(0.35f, 1.0f, 0.55f) : gcol(0.6f, 0.6f, 0.6f)});
    }
    if (local_pid > 1) {
        marks.push_back({w.hero.x, w.hero.y, 2.2f, w.hero.alive ? gcol(0.35f, 1.0f, 0.55f) : gcol(0.6f, 0.6f, 0.6f)});
        for (const PartyHero& ph : w.party)
            if (ph.pid == local_pid) { marks.push_back({ph.x, ph.y, 2.4f, gcol(0.3f, 0.75f, 1.0f)}); break; }
    } else {
        marks.push_back({w.hero.x, w.hero.y, 2.2f, gcol(0.3f, 0.75f, 1.0f)});
    }
    for (const Mark& k : marks) {
        if (k.x < view.x || k.y < view.y || k.x >= view.x + view.width || k.y >= view.y + view.height) continue;
        float cx = o.x + (k.x - view.x) * s, cy = o.y + (k.y - view.y) * s, hs = k.size * m;
        DrawRectangleV({cx - hs, cy - hs}, {hs * 2, hs * 2}, k.c);
    }
}
} // namespace

void MiniMap::update(const World& wd) {
    if (wd.map.w <= 0) return;
    bool full = false;
    if (wd.map.w != w || wd.map.h != h || tex.id == 0) {
        unload();
        w = wd.map.w; h = wd.map.h;
        img = GenImageColor(w, h, BLANK);
        tex = LoadTextureFromImage(img);
        SetTextureFilter(tex, TEXTURE_FILTER_POINT);
        vis_rev = map_rev = floor_num = -1;
        last_hx = last_hy = -999;
        last_party.clear();
        full = true;
    }
    if (wd.floor_num != floor_num) full = true;
    if (!full && wd.vis_rev == vis_rev && wd.map.rev == map_rev) return;
    if (wd.map.rev != map_rev || last_hx < 0) full = true;
    vis_rev = wd.vis_rev; map_rev = wd.map.rev; floor_num = wd.floor_num;
    Color liquid = liquid_col(wd.liquid());
    Color* px = (Color*)img.data;
    int hx = (int)wd.hero.x, hy = (int)wd.hero.y;
    if (full || wd.is_safe) {
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) px[y * w + x] = map_px(wd, x, y, liquid);
        UpdateTexture(tex, img.data);
    } else {
        // Repaint & upload dirty boxes around the host and every party hero (old & new positions).
        int r = std::max(wd.sight() + 6, 36);
        auto repaint_box = [&](int x0, int y0, int x1, int y1) {
            x0 = std::clamp(x0, 0, w - 1); y0 = std::clamp(y0, 0, h - 1);
            x1 = std::clamp(x1, 0, w - 1); y1 = std::clamp(y1, 0, h - 1);
            int rw = x1 - x0 + 1, rh = y1 - y0 + 1;
            sub.resize((size_t)(rw * rh));
            for (int y = y0; y <= y1; y++) {
                for (int x = x0; x <= x1; x++) {
                    Color c = map_px(wd, x, y, liquid);
                    px[y * w + x] = c;
                    sub[(size_t)((y - y0) * rw + (x - x0))] = c;
                }
            }
            UpdateTextureRec(tex, {(float)x0, (float)y0, (float)rw, (float)rh}, sub.data());
        };
        repaint_box(std::min(hx, last_hx) - r, std::min(hy, last_hy) - r,
                    std::max(hx, last_hx) + r, std::max(hy, last_hy) + r);
        for (size_t i = 0; i < wd.party.size(); i++) {
            int px0 = (int)wd.party[i].x, py0 = (int)wd.party[i].y;
            int ox = i < last_party.size() ? last_party[i].x : px0;
            int oy = i < last_party.size() ? last_party[i].y : py0;
            repaint_box(std::min(px0, ox) - r, std::min(py0, oy) - r,
                        std::max(px0, ox) + r, std::max(py0, oy) + r);
        }
        for (size_t i = wd.party.size(); i < last_party.size(); i++) {
            repaint_box(last_party[i].x - r, last_party[i].y - r, last_party[i].x + r, last_party[i].y + r);
        }
    }
    last_hx = hx; last_hy = hy;
    last_party.resize(wd.party.size());
    for (size_t i = 0; i < wd.party.size(); i++) last_party[i] = {(int)wd.party[i].x, (int)wd.party[i].y};
}

void MiniMap::unload() {
    if (tex.id) UnloadTexture(tex);
    if (img.data) UnloadImage(img);
    tex = {}; img = {};
    last_party.clear();
}

// port: _draw_minimap, 60 x 42 tiles around the local hero, 3 px a tile
void draw_minimap(const World& w, MiniMap& m, int sw, int, int local_pid) {
    m.update(w);
    if (m.tex.id == 0) return;
    float cx = w.hero.x, cy = w.hero.y;
    if (local_pid > 1) {
        for (const PartyHero& ph : w.party) if (ph.pid == local_pid) { cx = ph.x; cy = ph.y; break; }
    }
    float s = 3;
    Rectangle view{0, 0, (float)std::min(w.map.w, 60), (float)std::min(w.map.h, 42)};
    view.x = std::clamp(std::floor(cx - view.width / 2), 0.0f, (float)w.map.w - view.width);
    view.y = std::clamp(std::floor(cy - view.height / 2), 0.0f, (float)w.map.h - view.height);
    Vector2 sz{view.width * s, view.height * s};
    Vector2 o{sw - sz.x - 12, 12};
    DrawRectangleV({o.x - 4, o.y - 4}, {sz.x + 8, sz.y + 8}, Color{8, 10, 18, 217});
    DrawTexturePro(m.tex, view, {o.x, o.y, sz.x, sz.y}, {0, 0}, 0, WHITE);
    draw_marks(w, o, view, s, 1.0f, local_pid);
}

// port: _big_map_rect, where the big map lies on the canvas
Rectangle big_map_rect(const World& w, int sw, int sh) {
    float scale = std::min((sw - 120.0f) / (float)std::max(1, w.map.w), (sh - 140.0f) / (float)std::max(1, w.map.h));
    float mw = (float)w.map.w * scale, mh = (float)w.map.h * scale;
    return {((float)sw - mw) / 2, ((float)sh - mh) / 2, mw, mh};
}

// port: _draw_big_map (M)
void draw_big_map(const World& w, MiniMap& m, const std::string& map_key, const std::string& ping_key, int sw, int sh, int local_pid) {
    m.update(w);
    if (m.tex.id == 0) return;
    Rectangle b = big_map_rect(w, sw, sh);
    float scale = b.width / (float)w.map.w, mw = b.width, mh = b.height, ox = b.x, oy = b.y;
    DrawRectangleV({ox - 12, oy - 30}, {mw + 24, mh + 44}, gcol(0.03f, 0.04f, 0.07f, 0.94f));
    DrawRectangleLinesEx({ox - 12, oy - 30, mw + 24, mh + 44}, 2, gcol(0.3f, 0.45f, 0.65f));
    ui::t({ox, oy - 10}, "FLOOR " + std::to_string(w.floor_num) + "  |  " + map_key + " to close  |  " + ping_key + " or middle mouse to ping", 16, gcol(0.4f, 0.82f, 1.0f));
    DrawTexturePro(m.tex, {0, 0, (float)w.map.w, (float)w.map.h}, {ox, oy, mw, mh}, {0, 0}, 0, WHITE);
    draw_marks(w, {ox, oy}, {0, 0, (float)w.map.w, (float)w.map.h}, scale, std::clamp(scale * 0.35f, 1.0f, 2.2f), local_pid);
}
