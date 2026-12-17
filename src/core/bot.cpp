#include "bot.h"
#include <cmath>
#include <deque>
#include <vector>

template <class F>
static V2i first_step_to(const World& w, V2i from, F goal, bool avoid, int* out_len = nullptr) {
    const Map& m = w.map;
    std::vector<int> prev((size_t)(m.w * m.h), -2);
    std::deque<V2i> q;
    prev[(size_t)(from.y * m.w + from.x)] = -1;
    q.push_back(from);
    const V2i n4[4] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    while (!q.empty()) {
        V2i c = q.front();
        q.pop_front();
        if (c != from && goal(c.x, c.y)) {
            int len = 0;
            V2i s = c;
            while (true) {
                int p = prev[(size_t)(s.y * m.w + s.x)];
                len++;
                V2i ps{p % m.w, p / m.w};
                if (ps == from) break;
                s = ps;
            }
            if (out_len) *out_len = len;
            return s;
        }
        for (V2i n : n4) {
            int nx = c.x + n.x, ny = c.y + n.y;
            if (!m.inside(nx, ny) || !tile::passable(m.at(nx, ny))) continue;
            // the bot avoids pools and traps, unless the goal is on one or there is no other way
            if (avoid && (m.at(nx, ny) == tile::POOL || m.at(nx, ny) == tile::TRAP) && !goal(nx, ny)) continue;
            int& p = prev[(size_t)(ny * m.w + nx)];
            if (p != -2) continue;
            p = c.y * m.w + c.x;
            q.push_back({nx, ny});
        }
    }
    return {-1, -1};
}

template <class F>
static V2i step_to(const World& w, V2i from, F goal, int* len = nullptr) {
    V2i s = first_step_to(w, from, goal, true, len);
    return s.x >= 0 ? s : first_step_to(w, from, goal, false, len);
}

Input Bot::think(const World& w) {
    Input in;
    const Hero& h = w.hero;
    if (!h.alive) return in;
    V2i at{(int)h.x, (int)h.y};

    if (h.hp < h.max_hp * 0.4f && h.pot > 0) in.potion = true;

    // fight the nearest enemy in reach
    const Enemy* target = nullptr;
    float best = 1e9f;
    for (const Enemy& e : w.enemies) {
        float d = V2{e.x - h.x, e.y - h.y}.len();
        if (d < best) { best = d; target = &e; }
    }
    if (target && best < 1.4f && w.has_los(h.x, h.y, target->x, target->y)) {
        in.aim_x = target->x - h.x;
        in.aim_y = target->y - h.y;
        in.attack = true;
        if (best > 0.7f) { in.dx = in.aim_x; in.dy = in.aim_y; }
        return in;
    }

    // where to go: the stairs once open, otherwise the nearest enemy, then loot
    V2i step{-1, -1};
    auto on_item = [&](int x, int y) {
        for (const Item& it : w.items) if ((int)it.x == x && (int)it.y == y) return true;
        return false;
    };
    for (const Item& it : w.items) { // loot on this very tile: walk onto it, it may lie off center
        if ((int)it.x == at.x && (int)it.y == at.y) { in.dx = it.x - h.x; in.dy = it.y - h.y; return in; }
    }
    if (w.stairs_unlocked() && !w.items.empty()) { // loot close by first
        int len = 0;
        V2i s = step_to(w, at, on_item, &len);
        if (s.x >= 0 && len <= 14) step = s;
    }
    if (step.x < 0 && w.stairs_unlocked()) {
        step = step_to(w, at, [&](int x, int y) { return x == w.stairs.x && y == w.stairs.y; });
    }
    if (step.x < 0 && !w.enemies.empty()) {
        step = step_to(w, at, [&](int x, int y) {
            for (const Enemy& e : w.enemies) if ((int)e.x == x && (int)e.y == y) return true;
            return false;
        });
    }
    if (step.x < 0 && !w.items.empty()) {
        step = step_to(w, at, on_item);
    }
    if (step.x < 0) return in;
    in.dx = step.x + 0.5f - h.x;
    in.dy = step.y + 0.5f - h.y;
    if (w.map.at(step.x, step.y) == tile::DOOR) in.door = true; // open it and keep walking

    // unstick: wiggle sideways when a corner holds the body
    if (std::fabs(h.x - last_x) + std::fabs(h.y - last_y) < 0.001f) stuck_ticks++;
    else stuck_ticks = 0;
    last_x = h.x; last_y = h.y;
    if (stuck_ticks > 20) { in.dx += (float)((stuck_ticks / 10) % 2 ? 1 : -1) * 0.7f; }
    return in;
}
