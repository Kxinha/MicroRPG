// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later

#include "bot.h"
#include <cstring>
#include "data.h"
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

// a shot from a to b flies without touching a wall (has_los is kinder at corners)
static bool clear_shot(const World& w, V2 a, V2 b) {
    V2 d = b - a;
    int n = (int)(d.len() / 0.05f);
    for (int i = 1; i < n; i++) {
        V2 p = a + d * ((float)i / (float)n);
        if (w.map.solid((int)p.x, (int)p.y)) return false;
    }
    return true;
}

// a shot with a little margin on both sides: a bolt that grazes a wall corner dies there (seed 2 Mage
// shot the same corner for 3 minutes)
static bool clear_bolt(const World& w, V2 a, V2 b) {
    V2 side = V2{-(b.y - a.y), b.x - a.x}.norm() * 0.1f;
    return clear_shot(w, a, b) && clear_shot(w, a + side, b + side) && clear_shot(w, a - side, b - side);
}

// the body fits along the line: the center and both sides clear the walls
static bool clear_walk(const World& w, V2 a, V2 b) {
    V2 side = V2{-(b.y - a.y), b.x - a.x}.norm() * 0.3f;
    return clear_shot(w, a, b) && clear_shot(w, a + side, b + side) && clear_shot(w, a - side, b - side);
}

template <class F>
static V2i step_to(const World& w, V2i from, F goal, int* len = nullptr) {
    // around pools and traps, unless that is a long detour: a Lich on the edge of a trap tile made the
    // bot flip between the short way and a far one every time it moved a little (seed 1 Rogue, floor 28)
    int la = 0, lp = 0;
    V2i a = first_step_to(w, from, goal, true, &la);
    V2i p = first_step_to(w, from, goal, false, &lp);
    bool use_a = a.x >= 0 && la <= lp + 6;
    if (len) *len = use_a ? la : lp;
    return use_a ? a : p;
}

Input Bot::think(const World& w) {
    Input in;
    const Hero& h = w.hero;
    if (!h.alive) return in;
    V2i at{(int)h.x, (int)h.y};

    if (h.hp < h.max_hp * 0.4f && h.pot > 0) in.potion = true;

    // ranks: an Empower waiting is picked first (Fierce, Quick on the ultimate), then the point goes to the
    // lowest ranked known ability, skill first, then the ultimate, then the spells from the strongest
    for (int i = 0; i < AB_N; i++)
        if (w.ab_known(i) && w.aug_pending(i) > 0) { in.aug_pick = i * 10 + (i == 6 ? AUG_QUICK : AUG_FIERCE) + 1; break; }
    if (!in.aug_pick) {
        int best = -1;
        for (int i : {0, 6, 5, 4, 3, 2, 1})
            if (w.ab_can(i) && (best < 0 || w.ab_up(i) < w.ab_up(best))) best = i;
        if (best >= 0) in.rank_up = best + 1;
    }
    if (h.tp > 0) {
        // spread attribute points across core survivability + damage for the class
        bool caster = (h.cls == "Mage" || h.cls == "Summoner" || h.cls == "Cleric" || h.cls == "Shaman");
        bool ranged = (h.cls == "Ranger" || caster);
        const int prefs[6] = {AT_VIT, caster ? AT_MDMG : (ranged ? AT_RANGED : AT_PHYS), AT_RPHYS, AT_RMAG,
                              caster ? AT_CAST : (ranged ? AT_RSPD : AT_MSPD), AT_CRIT};
        int best = -1;
        for (int s : prefs)
            if (w.attr_can(s) && (best < 0 || w.attr_rank(s) < w.attr_rank(best))) best = s;
        if (best >= 0) in.attr_up = best + 1;
    }

    // sanctuary: sell the junk, keep 5 potions, then the cheapest of attack, life and defense
    if (w.is_safe) {
        bool junk = false;
        for (const Gear& g : h.inv) if (g.tier < 4 && items::score(g) <= items::score(h.gear[(size_t)g.slot])) junk = true;
        if (junk) { in.sell_junk = true; return in; }
        if (h.pot < 5 && h.gold >= w.shop_cost(5)) { in.buy = 5; return in; }
        int best = 0;
        for (int s : {1, 2, 3})
            if (h.gold >= w.shop_cost(s) && (best == 0 || w.shop_cost(s) < w.shop_cost(best))) best = s;
        if (best) { in.buy = best; return in; }
    }

    // class skill: heals when hurt, the others when two monsters are close (or a boss)
    if (!w.is_safe && h.skill_cd <= 0 && h.mp >= w.skill_cost()) {
        int close = 0; bool boss_near = false;
        for (const Enemy& e : w.enemies) {
            float d = V2{e.x - h.x, e.y - h.y}.len();
            if (d < 3.0f && w.has_los(h.x, h.y, e.x, e.y)) { close++; boss_near = boss_near || e.boss; }
        }
        bool healer = h.cls == "Paladin" || h.cls == "Cleric" || h.cls == "Shaman" || h.cls == "Summoner";
        if (healer ? h.hp < h.max_hp * 0.6f : (close >= 2 || boss_near)) in.skill = true;
    }
    // spells: the strongest ready one when a monster is close, pure heals only when hurt
    if (!w.is_safe && h.chan_t <= 0) {
        const Enemy* near = nullptr; float nd = 4.5f;
        for (const Enemy& e : w.enemies) {
            float d = V2{e.x - h.x, e.y - h.y}.len();
            if (d < nd && w.has_los(h.x, h.y, e.x, e.y)) { nd = d; near = &e; }
        }
        for (int i = 4; i >= 0; i--) {
            if (!w.spell_known(i) || h.sp_cd[(size_t)i] > 0 || h.mp < w.spell_cost(i)) continue;
            std::string n = spell_name(h.cls, i);
            bool heal = n == "Lay on Hands" || n == "Healing Wave" || n == "Chain Heal" || n == "Last Stand" || n == "Divine Hymn";
            if (heal ? h.hp < h.max_hp * 0.5f : near != nullptr) {
                in.spell = i + 1;
                if (near) { in.aim_x = near->x - h.x; in.aim_y = near->y - h.y; }
                break;
            }
        }
    }
    // the ultimate: on a boss or when three monsters are close
    if (!w.is_safe && h.ult >= 100) {
        int close = 0; bool boss = false;
        for (const Enemy& e : w.enemies)
            if (V2{e.x - h.x, e.y - h.y}.len() < 4.0f) { close++; boss = boss || e.boss; }
        if (close >= 3 || boss) in.ult = true;
    }
    // an enemy shot about to land: dash sideways
    for (const Shot& s : w.shots) {
        if (s.from_hero) continue;
        V2 to{h.x - s.x, h.y - s.y};
        V2 v{s.vx, s.vy};
        if (to.len() < 1.6f && to.dot(v) > 0 && h.dash_cd <= 0 && h.sta >= 40) {
            V2 side = V2{-v.y, v.x}.norm();
            in.dx = side.x; in.dy = side.y; in.dash = true;
            return in;
        }
    }

    // boss ground attacks: walk out of a red circle, into the golden Burden one, swinging on the way
    if (h.doom_t > 0 && h.hp < h.max_hp && h.pot > 0) in.potion = true;
    for (const Zone& z : w.zones) {
        V2 off{h.x - z.x, h.y - z.y};
        float d = off.len();
        V2 g{0, 0};
        if (z.soak && d > z.rad * 0.6f) g = off * -1.0f;
        else if (!z.soak && d < z.rad + 0.4f && z.t < 0.9f) g = d > 0.01f ? off : V2{1, 0};
        if (g.len() == 0) continue;
        in.dx = g.x; in.dy = g.y;
        if (!z.soak && z.t < 0.35f) in.dash = true; // about to land: dash out
        for (const Enemy& e : w.enemies)
            if (V2{e.x - h.x, e.y - h.y}.len() < 1.4f) { in.aim_x = e.x - h.x; in.aim_y = e.y - h.y; in.attack = true; break; }
        return in;
    }

    // fight the nearest enemy in reach
    const Enemy* target = nullptr;
    float best = 1e9f;
    for (const Enemy& e : w.enemies) {
        float d = V2{e.x - h.x, e.y - h.y}.len();
        if (d < best) { best = d; target = &e; }
    }
    // Crush wind up: walk to the nearest tile the boss cannot see (or 9.5 tiles away), drink if it would kill
    for (const Enemy& e : w.enemies)
        if (e.cr_t > 0) {
            if (h.hp < h.max_hp * 0.7f && h.pot > 0) in.potion = true;
            auto hidden = [&](int x, int y) {
                float cx = x + 0.5f, cy = y + 0.5f;
                return V2{cx - e.x, cy - e.y}.len() > 9.5f || !w.has_los(e.x, e.y, cx, cy);
            };
            if (hidden(at.x, at.y)) return in;
            V2i st = step_to(w, at, hidden);
            if (st.x >= 0) { in.dx = st.x + 0.5f - h.x; in.dy = st.y + 0.5f - h.y; }
            in.run = true;
            return in;
        }
    // a ranged weapon shoots from afar and backs off when they come close
    const WeaponDef* wd = weapon_def(w.weapon_type());
    if (wd && wd->ranged && target && best < 5.5f && clear_bolt(w, {h.x, h.y}, {target->x, target->y})) {
        in.aim_x = target->x - h.x;
        in.aim_y = target->y - h.y;
        in.attack = true;
        if (best < 2.2f) {
            V2 back = V2{-in.aim_x, -in.aim_y}.norm();
            if (w.can_stand(h.x + back.x * 0.6f, h.y + back.y * 0.6f)) { in.dx = back.x; in.dy = back.y; }
        }
        return in;
    }
    if (target && best < 1.4f && w.has_los(h.x, h.y, target->x, target->y)) {
        in.aim_x = target->x - h.x;
        in.aim_y = target->y - h.y;
        in.attack = true;
        if (best > 0.7f) { in.dx = in.aim_x; in.dy = in.aim_y; }
        return in;
    }

    // a monster close and in sight (and the stairs still shut): straight at it, pools or not
    if (target && best < 4.0f && !w.stairs_unlocked() && clear_walk(w, {h.x, h.y}, {target->x, target->y})) {
        in.dx = target->x - h.x;
        in.dy = target->y - h.y;
        return in;
    }

    // where to go: the stairs once open, otherwise the nearest enemy, then loot
    V2i step{-1, -1};
    auto wanted = [&](const Item& it) {
        // the Gambler, mercs, sigils, altars, market, Ghost Merchant and pet perch are used with R, never picked up
        if (it.k && std::strchr("JHKAMPT", it.k)) return false;
        if (it.k == 'S') return !w.knows_school_spell(it.mk); // a known scroll stays on the floor
        return it.k != 'G' || w.gear_fits(it.gear);           // a full bag cannot take it
    };
    auto on_item = [&](int x, int y) {
        for (const Item& it : w.items) if ((int)it.x == x && (int)it.y == y && wanted(it)) return true;
        return false;
    };
    for (const Item& it : w.items) { // loot on this very tile: walk onto it, it may lie off center
        if (wanted(it) && (int)it.x == at.x && (int)it.y == at.y) { in.dx = it.x - h.x; in.dy = it.y - h.y; return in; }
    }
    if (w.stairs_unlocked() && !w.items.empty()) { // loot close by first
        int len = 0;
        V2i s = step_to(w, at, on_item, &len);
        if (s.x >= 0 && len <= 14) step = s;
    }
    if (step.x < 0 && w.stairs_unlocked()) {
        step = step_to(w, at, [&](int x, int y) { return x == w.stairs.x && y == w.stairs.y; });
    }
    if (step.x < 0 && w.runes_left() > 0 && (w.enemies.empty() || w.floor_kills >= w.need_kills)) {
        for (const Rune& ru : w.runes) {
            if (ru.st == 0 && std::hypot(h.x - ru.x, h.y - ru.y) < 0.7f) return in; // stand still to charge rune
        }
        step = step_to(w, at, [&](int x, int y) {
            for (const Rune& ru : w.runes) if (ru.st == 0 && (int)ru.x == x && (int)ru.y == y) return true;
            return false;
        });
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
