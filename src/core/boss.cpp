// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Bosses: enrage, specials, ground zones and the deep mechanics (Crush, Doom, Burden).
// port: world.gd _boss_phase, _boss_mech, _boss_zones, _add_zone, _tick_zones, _tick_crush,
// _tick_doom, _burst_soak, _true_damage, _soothe, _depth01.
// Single player for now: Crush always aims at the hero (no tank in the way to intercept),
// Doom and Doom ticks use the solo numbers.
#include "world.h"

#include <cmath>

namespace {
constexpr float TAU = 6.2831853f;
constexpr float PI = 3.1415927f;
constexpr float CRUSH_T = 2.6f;
constexpr float DOOM_T = 10.0f;

V2 from_angle(float a) { return {std::cos(a), std::sin(a)}; }
bool is_tank(const Hero& h) { return h.cls == "Warrior" || h.cls == "Paladin"; }
} // namespace

// port: 0 at floor 30, 1 from floor 100 on
float World::depth01() const { return clampf((floor_num - 30) / 70.0f, 0.0f, 1.0f); }

// port: damage that ignores armor, a share of the hero's own life
void World::true_damage(float frac, const std::string& src) {
    if (!hero.alive) return;
    int dmg = std::max(1, (int)(hero.max_hp * frac));
    hero.hp -= dmg;
    hero.flash = 0.16f;
    spawn_float(hero.x, hero.y, "-" + std::to_string(dmg), 3);
    if (hero.hp <= 0 && eternal_save()) return;
    if (hero.hp <= 0) {
        hero.hp = 0;
        hero.alive = false;
        log_line = "Slain by " + src + " on floor " + std::to_string(floor_num);
    }
}

// port: healing also washes the Doom mark away
void World::soothe(int amount) {
    if (hero.doom_t <= 0) return;
    hero.doom -= (float)amount;
    if (hero.doom <= 0) {
        hero.doom_t = 0;
        spawn_float(hero.x, hero.y - 0.4f, "DOOM CLEANSED", 2);
    }
}

// port: multi-pattern boss overhaul — rotating 3-move specials, 4-pattern AoEs, summons & arena control
// Takes index `idx` into `enemies` because summoning minions pushes to `enemies` (can reallocate).
void World::boss_phase(size_t idx, V2 dir) {
    auto self = [&]() -> Enemy& { return enemies[idx]; };
    const BossDef& kind = boss_def(std::clamp(self().boss_kind, 0, BOSS_KINDS_N - 1));
    if (!self().enr && self().hp <= self().max_hp / 2) {
        self().enr = true;
        self().spd *= 1.3f;
        self().atk = round_i(self().atk * 1.2f);
        self().sp_t = 0.5f;
        log_line = self().name + " is enraged";
        float ex = self().x, ey = self().y;
        spawn_float(ex, ey - 0.6f, "ENRAGED!", 3);
        for (int m = 0; m < 2; m++) spawn_minion(kind.minion, ex, ey);
    }
    boss_mech(self());
    self().zn_t -= TICK_DT;
    if (self().zn_t <= 0) {
        self().zn_t = self().enr ? 3.1f : 4.4f;
        int zpat = self().zn_n++ % 4;
        if (zpat == 0) boss_zones(self(), kind.zone, dir);
        else if (zpat == 1) boss_zones(self(), "barrage", dir);
        else if (zpat == 2) boss_zones(self(), (self().zn_n % 8 < 4) ? "fissure" : "cross", dir);
        else boss_zones(self(), "wave", dir);
    }
    self().sp_t -= TICK_DT;
    if (self().sp_t > 0) return;
    self().sp_t = self().enr ? 3.2f : 5.0f;
    const bool enr = self().enr;
    const int dmg = self().atk;
    const int bkind = self().boss_kind;
    const int min_cap = (enr ? 8 : 6) + (int)party.size() * 2;
    auto minion_n = [&]() { int n = 0; for (const Enemy& o : enemies) n += o.minion && o.hp > 0; return n; };
    auto summon_adds = [&](int want, const char* tag) {
        int cur = minion_n();
        int spawned = 0;
        float sx = self().x, sy = self().y;
        for (int m = 0; m < want && cur + spawned < min_cap; m++) {
            spawn_minion(kind.minion, sx, sy);
            spawned++;
        }
        if (spawned > 0) {
            slashes.push_back({.x = sx, .y = sy, .rad = 2.0f, .t = 0.35f, .crit = false, .fx = 'f'});
            if (tag && tag[0]) spawn_float(sx, sy - 0.7f, tag, 3);
        }
        return spawned;
    };
    if (bkind >= VOID_WARDEN) { // the lords of the Void keep calling their servants
        int mine = 0;
        for (const Enemy& o : enemies) mine += o.minion && o.hp > 0 && o.k == kind.minion;
        float sx = self().x, sy = self().y;
        if (mine < 6)
            for (int m = 0; m < (enr ? 2 : 1); m++) spawn_minion(kind.minion, sx, sy);
    }
    auto ring = [&](int n, float base, float sp, float life, int d) {
        float sx = self().x, sy = self().y;
        for (int k = 0; k < n; k++) {
            V2 v = from_angle(base + (float)k * TAU / (float)n) * sp;
            shots.push_back({sx, sy, v.x, v.y, life, d, false, false});
        }
    };
    auto aimed_fan = [&](int n, float spread, float sp, float life, int d) {
        float sx = self().x, sy = self().y;
        float a0 = std::atan2(dir.y, dir.x);
        for (int k = 0; k < n; k++) {
            float off = n > 1 ? (-spread * 0.5f + spread * (float)k / (float)(n - 1)) : 0.0f;
            V2 v = from_angle(a0 + off) * sp;
            shots.push_back({sx, sy, v.x, v.y, life, d, false, false});
        }
    };

    int move = self().sp_n++ % 3;
    if (move == 0) {
        // Move 0: Signature primary special (matches each boss identity & preserves test invariants)
        if (kind.special == "summon") {
            summon_adds(enr ? 3 : 2, "SUMMON!");
            aimed_fan(enr ? 5 : 3, 0.75f, 4.6f, 1.8f, dmg);
        } else if (kind.special == "charge") {
            self().tele_t = 0.4f; self().chg_dx = dir.x; self().chg_dy = dir.y;
        } else if (kind.special == "nova") {
            ring(12, 0, 4.0f, 2.0f, dmg);
        } else if (kind.special == "shock") {
            ring(16, 0, 3.2f, 1.4f, dmg + 1);
        } else if (kind.special == "spiral") {
            ring(8, time_s * 1.7f, 4.6f, 2.0f, dmg);
        } else if (kind.special == "inferno") { // a double spiral of fire and its knights
            float base = time_s * 2.1f;
            float sx = self().x, sy = self().y;
            for (int k = 0; k < 14; k++) {
                V2 v = from_angle(base + (float)k * TAU / 14.0f) * (k % 2 == 0 ? 4.2f : 3.0f);
                shots.push_back({sx, sy, v.x, v.y, 2.4f, dmg, false, false});
            }
            summon_adds(enr ? 2 : 1, "");
        } else if (kind.special == "blink") {
            float ang = rng.randf() * TAU;
            float bx = hero.x + std::cos(ang) * 2.5f, by = hero.y + std::sin(ang) * 2.5f;
            if (can_stand(bx, by)) {
                self().x = bx; self().y = by;
                spawn_float(bx, by, "BLINK", 3);
            }
            float sx = self().x, sy = self().y;
            float a0 = std::atan2(hero.y - sy, hero.x - sx);
            for (float s2 : {-0.3f, 0.0f, 0.3f}) {
                V2 v = from_angle(a0 + s2) * 5.0f;
                shots.push_back({sx, sy, v.x, v.y, 1.6f, dmg, false, false});
            }
        } else if (kind.special == "coils" || kind.special == "gaze" || kind.special == "storm" || kind.special == "gravity") {
            elder_boss_special(self(), std::string(kind.special), dir);
        } else {
            void_boss_special(self(), std::string(kind.special), dir);
        }
    } else if (move == 1) {
        // Move 1: Heavy signature combo / AoE barrage tailored to boss archetype
        if (kind.special == "summon") {
            spawn_float(self().x, self().y - 0.7f, "DARK VOLLEY!", 3);
            aimed_fan(enr ? 7 : 5, 1.1f, 4.8f, 1.9f, dmg);
            boss_zones(self(), "barrage", dir);
        } else if (kind.special == "charge") {
            spawn_float(self().x, self().y - 0.7f, "WARCRY!", 3);
            ring(enr ? 12 : 8, time_s, 4.2f, 1.7f, dmg);
            boss_zones(self(), "slam", dir);
            summon_adds(2, "");
        } else if (kind.special == "nova") {
            spawn_float(self().x, self().y - 0.7f, "BLIZZARD!", 3);
            ring(enr ? 14 : 10, time_s * 1.5f, 4.4f, 2.0f, dmg);
            boss_zones(self(), "ring", dir);
        } else if (kind.special == "shock") {
            spawn_float(self().x, self().y - 0.7f, "SHATTER!", 3);
            boss_zones(self(), "fissure", dir);
            summon_adds(enr ? 2 : 1, "");
        } else if (kind.special == "spiral" || kind.special == "inferno") {
            spawn_float(self().x, self().y - 0.7f, kind.special == "inferno" ? "HELLFIRE!" : "ARCANE STORM!", 3);
            aimed_fan(enr ? 7 : 5, 1.0f, 5.2f, 2.0f, dmg);
            boss_zones(self(), "cross", dir);
        } else if (kind.special == "blink") {
            V2 old_p{self().x, self().y};
            float ang = rng.randf() * TAU;
            float bx = hero.x + std::cos(ang) * 2.4f, by = hero.y + std::sin(ang) * 2.4f;
            if (can_stand(bx, by)) { self().x = bx; self().y = by; }
            float sx = self().x, sy = self().y;
            spawn_float(sx, sy - 0.7f, "AMBUSH!", 3);
            int zdmg = round_i((float)dmg * 1.25f) + 1;
            add_zone(old_p, 1.5f, 1.0f, zdmg);
            add_zone({sx, sy}, 1.5f, 1.05f, zdmg);
            ring(enr ? 10 : 6, time_s, 4.8f, 1.6f, dmg);
            summon_adds(2, "");
        } else if (kind.special == "coils" || kind.special == "gaze" || kind.special == "storm" || kind.special == "gravity") {
            spawn_float(self().x, self().y - 0.7f, "CATACLYSM!", 3);
            ring(12, time_s * 2.0f, 4.5f, 2.1f, dmg);
            boss_zones(self(), "fissure", dir);
            summon_adds(2, "");
        } else {
            spawn_float(self().x, self().y - 0.7f, "VOID RUPTURE!", 3);
            ring(14, time_s * 1.8f, 4.4f, 2.1f, dmg);
            boss_zones(self(), "wave", dir);
            summon_adds(2, "");
        }
    } else {
        // Move 2: Reinforcements + Arena Control (every boss rallies adds and pressures the whole arena)
        int called = summon_adds(enr ? 3 : 2, "REINFORCEMENTS!");
        if (called == 0) spawn_float(self().x, self().y - 0.7f, "ONSLAUGHT!", 3);
        aimed_fan(enr ? 7 : 5, 1.05f, 4.8f, 1.9f, dmg);
        boss_zones(self(), enr ? "wave" : "barrage", dir);
    }
}

// port: deep bosses test the team. F30 Crush, F45 Doom, F60 Burden.
void World::boss_mech(Enemy& e) {
    if (e.cr_t > 0) return;
    e.mech_t -= TICK_DT;
    if (e.mech_t > 0) return;
    e.mech_t = e.enr ? 8.0f : 11.0f;
    std::vector<int> pool; // 0 crush, 1 doom, 2 soak
    if (floor_num >= 30) pool.push_back(0);
    if (floor_num >= 45) pool.push_back(1);
    if (floor_num >= 60) pool.push_back(2);
    if (pool.empty() || !hero.alive) return;
    int n = e.mech_n++;
    switch (pool[(size_t)n % pool.size()]) {
    case 0:
        e.cr_t = CRUSH_T;
        e.cr_pid = active_pid;
        log_line = e.name + " readies Crush. Break line of sight or get away";
        break;
    case 1:
        hero.doom_t = DOOM_T * 0.6f; // solo
        hero.doom = hero.max_hp * (0.22f + 0.13f * depth01());
        log_line = "You are doomed. Heal before it ends";
        spawn_float(hero.x, hero.y - 0.4f, "DOOMED!", 3);
        break;
    default:
        zones.push_back({hero.x, hero.y, 1.9f, 3.2f, 3.2f, 0, false, true});
        log_line = "Burden. Get into the golden circle";
    }
}

// port: runs for every boss, even when its victim hides
void World::tick_crush(Enemy& e) {
    if (e.cr_t <= 0) return;
    with_hero_pid(e.cr_pid, [&]() {
        if (!hero.alive) { e.cr_t = 0; return; }
        e.cr_t = std::max(0.0f, e.cr_t - TICK_DT);
        if (e.cr_t > 0) return;
        if (V2{hero.x - e.x, hero.y - e.y}.len() > 9.0f || !has_los(e.x, e.y, hero.x, hero.y)) {
            spawn_float(hero.x, hero.y, "ESCAPED", 2);
            return;
        }
        if (hero.invuln > 0.5f) { spawn_float(hero.x, hero.y, "BLOCKED", 2); return; }
        slashes.push_back({hero.x, hero.y, 1.6f, 0.25f, true});
        float dmg = is_tank(hero) ? 0.25f + 0.10f * depth01() : 0.60f + 0.32f * depth01();
        if (!is_tank(hero) && party_tank_intercept()) dmg *= 0.5f;
        true_damage(dmg, "a CRUSH");
    });
}

// port
void World::tick_doom() {
    hero.doom_t = std::max(0.0f, hero.doom_t - TICK_DT);
    if (!boss_alive()) { hero.doom_t = 0; return; }
    hero.doom_tick += TICK_DT;
    if (hero.doom_tick >= 1.0f) {
        hero.doom_tick = 0;
        true_damage((0.07f + 0.05f * depth01()) * 0.6f, "Doom"); // solo
    }
}

// port: the fewer shoulders, the heavier. A tank counts as two. Nobody inside: everybody pays.
void World::burst_soak(const Zone& z) {
    if (!any_hero_alive()) return;
    int heads = 0;
    for_each_hero_pid([&](int) {
        if (hero.alive && V2{hero.x - z.x, hero.y - z.y}.len() <= z.rad)
            heads += is_tank(hero) ? 2 : 1;
    });
    if (heads <= 0) {
        for_each_hero_pid([&](int) {
            if (hero.alive) true_damage(0.55f, "the Burden");
        });
        return;
    }
    float share = clampf(0.35f / (float)heads, 0.12f, 0.9f);
    for_each_hero_pid([&](int) {
        if (hero.alive && V2{hero.x - z.x, hero.y - z.y}.len() <= z.rad)
            true_damage(share, "the Burden");
    });
}

// port: red circles warn first, then hit the hero if still inside
void World::boss_zones(Enemy& e, std::string_view style, V2 dir) {
    float warn = e.enr ? 0.9f : 1.1f;
    int dmg = round_i(e.atk * 1.3f) + 1;
    V2 c{e.x, e.y};
    auto put = [&](V2 pos, float rad, float t, int d, bool slow = false) {
        if (zones.size() < 48) add_zone(pos, rad, t, d, slow);
    };
    if (style == "slam") { // huge hit around the boss
        put(c, 2.5f, warn, dmg);
    } else if (style == "line") { // cracks run from the boss toward the hero
        for (int k = 0; k < 5; k++) put(c + dir * (1.2f + (float)k * 1.3f), 0.8f, warn * 0.7f + (float)k * 0.14f, dmg);
    } else if (style == "fissure") { // three diverging shockwave lines across the arena
        float a0 = std::atan2(dir.y, dir.x);
        for (float off : {-0.45f, 0.0f, 0.45f}) {
            V2 d2 = from_angle(a0 + off);
            for (int k = 0; k < 4; k++)
                put(c + d2 * (1.3f + (float)k * 1.35f), 0.8f, warn * 0.75f + (float)k * 0.14f, dmg);
        }
    } else if (style == "ring") { // frozen ring: safe close to the boss or far away
        for (int k = 0; k < 10; k++) put(c + from_angle((float)k * TAU / 10.0f) * 2.8f, 0.85f, warn, dmg, true);
    } else if (style == "wave") { // rings that open one after the other: dash through the gap behind each
        for (int r = 0; r < 3; r++) {
            int n = 6 + r * 4;
            for (int k = 0; k < n; k++)
                deep_zone(c + from_angle((float)k * TAU / (float)n + (float)r * 0.3f) * (1.4f + (float)r * 1.5f), 0.65f, warn + (float)r * 0.42f, (float)dmg);
        }
    } else if (style == "cross") { // a wide cross through the boss, the diagonals are safe
        float tilt = rng.randf() < 0.5f ? 0.0f : PI * 0.25f;
        for (int k = 0; k < 4; k++)
            for (int step = 0; step < 4; step++)
                put(c + from_angle(tilt + (float)k * PI * 0.5f) * (1.1f + (float)step * 1.4f), 0.8f, warn + (float)step * 0.12f, dmg);
    } else if (style == "barrage") { // targets every living hero in the arena plus flanking blasts
        int targeted = 0;
        for_each_hero_pid([&](int) {
            if (!hero.alive || targeted >= 4) return;
            if (V2{hero.x - c.x, hero.y - c.y}.len() > 14.0f) return;
            put({hero.x, hero.y}, 1.15f, warn, dmg);
            targeted++;
        });
        if (hero.alive) {
            V2 hp{hero.x, hero.y};
            int extra = e.enr ? 4 : 2;
            for (int k = 0; k < extra; k++) {
                float a = rng.randf() * TAU;
                float r = 1.6f + rng.randf() * 1.8f;
                put(hp + from_angle(a) * r, 0.95f, warn + 0.15f + rng.randf() * 0.45f, dmg);
            }
        }
    } else { // "rain" / "meteor": a circle over the hero plus some around
        if (!hero.alive) return;
        V2 hp{hero.x, hero.y};
        put(hp, 1.2f, warn, dmg);
        int extra = style == "meteor" ? 4 : 2;
        for (int k = 0; k < extra; k++) {
            float a = rng.randf() * TAU;
            float r = 1.6f + rng.randf() * 1.6f; // randf_range(1.6, 3.2)
            float w = warn + rng.randf() * 0.5f;
            put(hp + from_angle(a) * r, 0.9f, w, dmg);
        }
    }
}

// port
void World::add_zone(V2 pos, float rad, float t, int dmg, bool slow) {
    if (map.at((int)std::floor(pos.x), (int)std::floor(pos.y)) == tile::WALL) return;
    zones.push_back({pos.x, pos.y, rad, t, t, dmg, slow, false});
}

// port
void World::tick_zones() {
    for (Enemy& e : enemies)
        if (e.boss) tick_crush(e);
    for (size_t i = zones.size(); i-- > 0;) {
        Zone z = zones[i];
        zones[i].t -= TICK_DT;
        if (zones[i].t > 0) continue;
        zones.erase(zones.begin() + (long)i);
        if (z.soak) { burst_soak(z); continue; }
        slashes.push_back({z.x, z.y, z.rad * 1.4f, 0.2f, true});
        for_each_hero_pid([&](int) {
            if (!hero.alive || hero.invuln > 0) return;
            if (V2{hero.x - z.x, hero.y - z.y}.len() <= z.rad) {
                pierce_next = z.dw;
                damage_hero(z.dmg, "Boss attack");
                if (z.slow) hero.slow_t = 2.0f;
            }
        });
    }
}
