// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Fog of war: what the hero sees now (visible) and what it has seen on this floor (explored).
// port: world.gd refresh_visibility, update_visibility, _see_all, _see_from, _cast (recursive shadow
// casting, every tile looked at about once), _find_lit, BRAZIER_RAD. The sanctuary is seen whole.
#include "world.h"

#include <cstdlib>

namespace {
constexpr int BRAZIER_RAD = 5;
constexpr int OCTANTS[8][4] = {{1, 0, 0, 1}, {0, 1, 1, 0}, {0, -1, 1, 0}, {-1, 0, 0, 1},
                               {-1, 0, 0, -1}, {0, -1, -1, 0}, {0, 1, -1, 0}, {1, 0, 0, -1}};
} // namespace

bool World::is_visible(int x, int y) const {
    return map.inside(x, y) && (size_t)(y * map.w + x) < visible.size() && visible[(size_t)(y * map.w + x)];
}
bool World::is_explored(int x, int y) const {
    return map.inside(x, y) && (size_t)(y * map.w + x) < explored.size() && explored[(size_t)(y * map.w + x)];
}

// port: every lit brazier and fallen star on the map
void World::find_lit() {
    lit.clear();
    for (int y = 0; y < map.h; y++)
        for (int x = 0; x < map.w; x++)
            if (map.at(x, y) == tile::BRAZIER_LIT || map.at(x, y) == tile::STAR) lit.push_back({x, y});
    lit_rev = map.rev;
}

// port: recomputes only when the hero or any party hero enters another tile, sight changed or a tile changed
void World::refresh_visibility() {
    uint64_t phash = 14695981039346656037ull ^ (uint64_t)party.size();
    auto mix = [&](uint64_t v) { phash ^= v; phash *= 1099511628211ull; };
    for (const PartyHero& ph : party) {
        mix((uint64_t)ph.pid);
        mix((uint64_t)(int)ph.x);
        mix((uint64_t)(int)ph.y);
        mix((uint64_t)(ph.alive ? 1 : 0));
        if (ph.full_init) mix((uint64_t)ph.full.vis);
    }
    VisKey key{map.w, map.h, map.rev, (int)hero.x, (int)hero.y, sight(), hero.alive, phash};
    if (key == vis_key) return;
    vis_key = key;
    update_visibility();
}

// port
void World::update_visibility() {
    vis_rev++;
    size_t n = (size_t)(map.w * map.h);
    if (explored.size() != n) explored.assign(n, 0);
    if (is_safe) {
        explored.assign(n, 1);
        visible.assign(n, 1);
        vis_cells.clear();
        return;
    }
    if (visible.size() != n || vis_cells.empty()) {
        visible.assign(n, 0);
        vis_cells.clear();
    } else {
        for (int idx : vis_cells)
            if ((size_t)idx < n) visible[(size_t)idx] = 0;
        vis_cells.clear();
    }
    if (lit_rev != map.rev) find_lit();
    int srad = sight();
    int hx = (int)hero.x, hy = (int)hero.y;
    if (hero.alive) see_from(hx, hy, srad);
    for (const PartyHero& ph : party) {
        if (!ph.alive) continue;
        int prad = srad;
        if (ph.full_init) {
            int pv = dark ? std::max(3, ph.full.vis - 2) : std::min(14, ph.full.vis + 5);
            prad = (!is_safe && curse_has("gloom")) ? std::min(pv, 1) : pv;
        }
        see_from((int)ph.x, (int)ph.y, prad);
    }
    for (V2i q : lit) { // braziers near the host or any alive party hero (30 x 24 tiles around)
        bool near = (hero.alive && std::abs(q.x - hx) < 30 && std::abs(q.y - hy) < 24);
        if (!near) {
            for (const PartyHero& ph : party) {
                if (ph.alive && std::abs(q.x - (int)ph.x) < 30 && std::abs(q.y - (int)ph.y) < 24) {
                    near = true;
                    break;
                }
            }
        }
        if (near) see_from(q.x, q.y, BRAZIER_RAD);
    }
}

// port: _see_from, marks what one eye sees as visible and explored
void World::see_from(int cx, int cy, int rad) {
    if (!map.inside(cx, cy)) return;
    size_t i = (size_t)(cy * map.w + cx);
    if (!visible[i]) { visible[i] = 1; vis_cells.push_back((int)i); }
    explored[i] = 1;
    for (const auto& o : OCTANTS) cast_light(cx, cy, rad, 1, 1.0f, 0.0f, o);
}

// port: _cast, one octant of recursive shadow casting
void World::cast_light(int cx, int cy, int rad, int row, float start, float end, const int o[4]) {
    if (start < end) return;
    bool stop = false;
    float next = start;
    for (int d = row; d <= rad; d++) {
        if (stop) return;
        for (int dx = -d; dx <= 0; dx++) {
            float l = (dx - 0.5f) / (-d + 0.5f), r = (dx + 0.5f) / (-d - 0.5f);
            if (start < r) continue;
            if (end > l) break;
            int x = cx + dx * o[0] - d * o[1], y = cy + dx * o[2] - d * o[3];
            bool out = !map.inside(x, y);
            if (!out && dx * dx + d * d <= rad * rad + rad) {
                size_t i = (size_t)(y * map.w + x);
                if (!visible[i]) { visible[i] = 1; vis_cells.push_back((int)i); }
                explored[i] = 1;
            }
            bool wall = out || map.solid(x, y);
            if (stop) {
                if (wall) next = r;
                else { stop = false; start = next; }
            } else if (wall && d < rad) {
                stop = true;
                cast_light(cx, cy, rad, d + 1, start, l, o);
                next = r;
            }
        }
    }
}
