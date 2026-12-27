// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Elite and boss affixes (port of elites.gd).
// Vampiric, Swift, Armored, Berserk, Arcane, Relentless, Molten, Frozen, Teleporter, Splitter, Shielded.
#include "world.h"

#include <algorithm>
#include <cmath>

namespace {
constexpr const char* AFFIXES[11] = {
    "Vampiric", "Swift", "Armored", "Berserk", "Arcane", "Relentless",
    "Molten", "Frozen", "Teleporter", "Splitter", "Shielded"
};
constexpr const char* BOSS_POOL[6] = {
    "Shielded", "Berserk", "Frozen", "Arcane", "Vampiric", "Armored"
};
constexpr int DOUBLE_FROM = 60;
constexpr int BOSS_FROM = 30;
constexpr int BOSS_TWO = 100;
constexpr float ORB_EVERY = 3.2f;
constexpr float BLINK_EVERY = 6.0f;
} // namespace

bool enemy_has_affix(const Enemy& e, const char* a) {
    return e.affix == a || e.affix2 == a;
}

std::string enemy_affix_tag(const Enemy& e) {
    if (e.affix.empty()) return "";
    if (e.affix2.empty()) return e.affix;
    return e.affix + ", " + e.affix2;
}

// port: elites.gd on_spawn (plus Swift/Relentless from world.gd)
void World::elites_on_spawn(Enemy& e) {
    if (!e.elite) return;
    if (e.affix.empty()) e.affix = AFFIXES[rng.below(11)];
    if (floor_num >= DOUBLE_FROM && rng.randf() < std::min(0.45f, 0.15f + (floor_num - DOUBLE_FROM) * 0.002f)) {
        const char* a2 = AFFIXES[rng.below(11)];
        if (e.affix != a2) e.affix2 = a2;
    }
    if (enemy_has_affix(e, "Swift")) e.spd *= 1.25f;
    if (enemy_has_affix(e, "Relentless")) { e.spd *= 1.12f; e.nokb = true; }
    if (enemy_has_affix(e, "Shielded")) e.shd = std::max(1, (int)(e.max_hp * 0.3f));
    // Prefix name with affixes
    std::string base = e.name;
    if (base.rfind("Elite ", 0) == 0) base = base.substr(6);
    e.name = (e.affix2.empty() ? "" : e.affix2 + " ") + e.affix + " " + base;
}

// port: elites.gd on_boss
void World::elites_on_boss(Enemy& e) {
    if (floor_num < BOSS_FROM) return;
    int i1 = rng.below(6);
    e.affix = BOSS_POOL[i1];
    if (floor_num >= BOSS_TWO) {
        int i2 = (i1 + 1 + rng.below(5)) % 6;
        e.affix2 = BOSS_POOL[i2];
    }
    if (enemy_has_affix(e, "Shielded")) e.shd = std::max(1, (int)(e.max_hp * 0.3f));
}

// port: elites.gd absorb (Shielded)
int World::elites_absorb(Enemy& e, int dmg) {
    if (e.shd <= 0 || dmg <= 0) return dmg;
    int take = std::min(e.shd, dmg);
    e.shd -= take;
    if (e.shd <= 0) spawn_float(e.x, e.y - 0.6f, "SHIELD BROKEN", 1);
    return dmg - take;
}

// port: elites.gd melee_atk
int elites_melee_atk(const Enemy& e) {
    int a = e.atk;
    if (enemy_has_affix(e, "Berserk") && (float)e.hp < (float)e.max_hp * 0.5f) a = (int)(a * 1.6f);
    return a;
}

// port: elites.gd on_melee
void World::elites_on_melee(Enemy& e) {
    if (enemy_has_affix(e, "Frozen")) hero.slow_t = std::max(hero.slow_t, 2.0f);
    if (enemy_has_affix(e, "Berserk") && (float)e.hp < (float)e.max_hp * 0.5f) e.cd *= 0.6f;
    if (enemy_has_affix(e, "Vampiric")) {
        e.hp = std::min(e.max_hp, e.hp + std::max(1, e.atk / 2));
        spawn_float(e.x, e.y, "+HP", 2);
    }
}

// port: elites.gd tick (Arcane orb, Teleporter blink)
void World::elites_tick(Enemy& e, V2 dir, float dist) {
    if (enemy_has_affix(e, "Arcane")) {
        e.orb_t -= TICK_DT;
        if (e.orb_t <= 0.0f && dist < 7.0f) {
            e.orb_t = ORB_EVERY;
            shots.push_back(Shot{e.x, e.y, dir.x * 3.2f, dir.y * 3.2f, 2.6f, e.atk, false, false});
        }
    }
    if (enemy_has_affix(e, "Teleporter")) {
        e.blink_t -= TICK_DT;
        if (e.blink_t <= 0.0f && dist > 2.5f && dist < 9.0f) {
            e.blink_t = BLINK_EVERY;
            float cx = std::floor(hero.x - dir.x * 1.2f) + 0.5f;
            float cy = std::floor(hero.y - dir.y * 1.2f) + 0.5f;
            if (can_stand(cx, cy)) {
                slashes.push_back({e.x, e.y, 0.6f, 0.25f, false});
                e.x = cx; e.y = cy;
                e.cd = std::max(e.cd, 0.5f);
                spawn_float(e.x, e.y - 0.5f, "BLINK", 3);
            }
        }
    }
}

// port: elites.gd on_death (Molten zone, Splitter copies)
void World::elites_on_death(const Enemy& e) {
    if (e.affix.empty() || e.split) return;
    if (enemy_has_affix(e, "Molten")) {
        add_zone({e.x, e.y}, 1.3f, 3.5f, std::max(1, e.atk / 2));
    }
    if (enemy_has_affix(e, "Splitter") && !e.minion) {
        for (int i = 0; i < 2; i++) {
            spawn_minion(e.k, e.x, e.y);
            Enemy& s = enemies.back();
            s.max_hp = std::max(1, (int)(e.max_hp * 0.3f));
            s.hp = s.max_hp;
            s.atk = std::max(1, (int)(e.atk * 0.6f));
            s.split = true;
            s.name = "Split " + s.name;
        }
        spawn_float(e.x, e.y - 0.5f, "SPLIT!", 3);
    }
}
