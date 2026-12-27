// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Dash, stamina, mana, Fury and the class skill (E).
// port: stamina.gd (dash cost, running, regen), world.gd uses_fury, fury_full, _refill, _gain_fury,
// skill_cost, skill_wait, dash_cd_full, _cast_class_skill, _class_skill, envenom.
// Ranks and Empowers come from talents.cpp. Eternal, attributes and armor weight are at their base value (1.0).
#include "world.h"

#include <cmath>

namespace {
constexpr float TAU = 6.2831853f;
constexpr float FURY_MAX = 100.0f;
constexpr float FURY_HIT = 15.5f;   // fury per second of weapon cooldown spent on a hit
// stamina.gd
constexpr float STA_REGEN = 30.0f, STA_DELAY = 0.4f, DASH_CD = 0.8f; // STA_MAX and DASH_COST are in world.h
constexpr float RUN_COST = 18.0f, RUN_MULT = 1.3f, WINDED = 30.0f;
} // namespace

bool World::uses_fury() const { return hero.cls == "Warrior" || hero.cls == "Rogue" || hero.cls == "Ranger"; }
bool World::fury_full() const { return uses_fury() && hero.mp >= FURY_MAX - 0.5f; }
void World::refill() { if (!uses_fury()) hero.mp = hero.max_mp; }

// port: one swing or shot that landed on n enemies
void World::gain_fury(float secs, int n, bool crit) {
    if (n <= 0 || !uses_fury() || has_mut("Drought")) return;
    bool was_full = fury_full();
    float g = FURY_HIT * secs * (1.0f + 0.25f * std::min(4, n - 1)) * (crit ? 1.5f : 1.0f);
    g *= 1.0f + std::min(100.0f, (float)gear_stat("mana")) / 100.0f + (et.mana + (float)gear_extra_mod("mana")) / 100.0f;
    hero.mp = std::min(FURY_MAX, hero.mp + g);
    if (fury_full() && !was_full) spawn_float(hero.x, hero.y - 0.8f, "FURY FULL!", 1);
}

// port
float World::skill_cost() const {
    const ClassDef* c = class_def(hero.cls);
    if (pylon_free_cast()) return 0.0f;
    float lvc = hero.cls == "Summoner" ? 1.0f + hero.lv * 0.02f : 1.0f; // raising the dead stays costly
    return (float)(c ? c->mp_cost : 20) * lvc * (1.0f - gpow("Hat") / 100.0f) * (1.0f - et.mpcost / 100.0f) * ab_c(0);
}
float World::skill_wait() const { return 2.8f * ab_w(0) * (1.0f - gpow("Tome") / 100.0f) * (1.0f - et.cdr / 100.0f) * attr_cut(AT_CAST); }
float World::dash_cd_full() const {
    return DASH_CD * (1.0f - gpow("Boots") / 100.0f) * (1.0f - et.dash / 100.0f) * (1.0f + armor_weight_fx("dash") / 100.0f) * attr_cut(AT_DASHCD);
}
float World::dash_cost() const { return DASH_COST * attr_cut(AT_DASHST); }

// port: stamina.gd tick, once per hero tick before the move
float World::tick_stamina(bool running) {
    float mult = 1.0f;
    if (running) {
        hero.sta = std::max(0.0f, hero.sta - RUN_COST * attr_cut(AT_RUNST) * TICK_DT);
        hero.sta_t = STA_DELAY;
        mult = RUN_MULT * attr_mult(AT_RUN);
        if (hero.sta <= 0) {
            hero.winded = true;
            spawn_float(hero.x, hero.y - 0.6f, "WINDED", 3);
        }
    } else if (hero.sta_t > 0) {
        hero.sta_t = std::max(0.0f, hero.sta_t - TICK_DT);
    } else if (hero.sta < STA_MAX) {
        hero.sta = std::min(STA_MAX, hero.sta + STA_REGEN * TICK_DT);
    }
    if (hero.winded && hero.sta >= WINDED) hero.winded = false;
    return mult;
}

// port: the dash follows the feet, not the mouse; costs a third of the bar
void World::try_dash(V2 feet) {
    if (hero.dash_cd > 0 || curse_no_dash()) return;
    float cost = dash_cost();
    if (hero.sta < cost) {
        spawn_float(hero.x, hero.y - 0.6f, "NO STAMINA", 3);
        return;
    }
    hero.sta -= cost;
    hero.sta_t = STA_DELAY;
    hero.dash_cd = dash_cd_full();
    hero.dash_t = 0.16f;
    hero.invuln = std::max(hero.invuln, 0.22f + et.phase); // Phantom
    V2 go = feet.len() < 0.1f ? V2{hero.fx, hero.fy} : feet;
    go = go.norm();
    hero.ddx = go.x; hero.ddy = go.y;
}

// port
void World::envenom(Enemy& e, float secs, float mult) {
    int d = std::max(1, (int)(dot_power() * mult * attr_mult(AT_ELEMX)));
    if (e.psn_t <= 0 || d > e.psn_d) e.psn_d = d;
    e.psn_t = std::max(e.psn_t, secs);
    e.last_pid = active_pid;
}

// port: _cast_class_skill + _class_skill
void World::cast_class_skill() {
    if (mut_silenced()) return;
    float cost = skill_cost();
    if (hero.mp < cost) {
        if (uses_fury()) { spawn_float(hero.x, hero.y - 0.6f, "NO FURY", 3); hero.skill_cd = 0.3f; }
        return;
    }
    bool echo = cost > 0.0f && asp("echo") > 0 && rng.below(100) < asp("echo");
    if (!echo) hero.mp -= cost;
    else spawn_float(hero.x, hero.y - 0.9f, "ECHO!", 4);
    hero.skill_cd = skill_wait();
    const std::string& c = hero.cls;
    int up = ab_up(0);
    float m = ab_m(0), area = ab_a(0), lng = ab_t(0);
    int more = ab_more_of(up);
    float hwide = 1.0f + 0.3f * aug_n(0, AUG_WIDE), hfierce = 1.0f + 0.3f * aug_n(0, AUG_FIERCE); // Empowers on healers
    if (c == "Warrior") { // Whirlwind: everything around takes 2.2x, then a taunt
        slashes.push_back({hero.x, hero.y, 1.85f * area, 0.22f, true});
        for (Enemy& e : enemies) {
            V2 d{e.x - hero.x, e.y - hero.y};
            if (e.hp > 0 && d.len() <= 1.85f * area && has_los(hero.x, hero.y, e.x, e.y)) hit_enemy(e, (int)(hero.atk * 2.2f * m), true, d.norm());
        }
        taunt_area(up, 4.0f * lng);
    } else if (c == "Rogue") { // Shadowstep: a short dash and a poisoned stab in front
        hero.dash_t = 0.22f; hero.invuln = std::max(hero.invuln, 0.35f); hero.ddx = hero.fx; hero.ddy = hero.fy;
        V2 f = V2{hero.fx, hero.fy}.norm();
        float hx = hero.x, hy = hero.y; // Spells._reach: stops before a wall
        for (float s = 0.1f; s <= 1.1f + 1e-4f; s += 0.1f) {
            float nx = hero.x + f.x * s, ny = hero.y + f.y * s;
            if (map.solid((int)std::floor(nx), (int)std::floor(ny))) break;
            hx = nx; hy = ny;
        }
        slashes.push_back({hx, hy, 1.3f * area, 0.18f, true});
        for (Enemy& e : enemies)
            if (e.hp > 0 && V2{e.x - hx, e.y - hy}.len() <= 1.3f * area && has_los(hero.x, hero.y, e.x, e.y)) {
                envenom(e, 4.0f * lng, 0.6f * m);
                hit_enemy(e, (int)(hero.atk * 4 * m), true, f);
            }
    } else if (c == "Mage") { // Arcane Nova: 6 bolts all around, one more per rank
        int bolts = 6 + up;
        for (int k = 0; k < bolts; k++) {
            float a = k * TAU / bolts;
            shots.push_back({hero.x, hero.y, std::cos(a) * 6.0f, std::sin(a) * 6.0f, 1.1f, (int)(hero.atk * 1.8f * m) + 2, true, false, 0});
            shots.back().look = 'r';
            shots.back().owner_pid = active_pid;
        }
    } else if (c == "Paladin") { // Holy Aegis: heal and 2 s without damage (shared with nearby allies)
        V2 origin{hero.x, hero.y};
        float rad = 6.0f * area;
        int base_lv = hero.lv;
        for_each_ally_near(origin, rad, true, true, [&](int) {
            int heal = (int)(std::max(6 + base_lv * 2, (int)(hero.max_hp * 0.15f)) * m);
            heal_hero(heal, true);
            hero.invuln = std::max(hero.invuln, 2.0f * lng);
        });
        taunt_area(up, 4.0f * lng);
        slashes.push_back({.x = hero.x, .y = hero.y, .rad = rad, .t = 0.4f, .crit = false, .fx = 'h'});
        spawn_float(hero.x, hero.y - 0.5f, "AEGIS!", 2);
    } else if (c == "Ranger") { // Volley: three strong arrows
        float base = std::atan2(hero.fy, hero.fx);
        std::vector<float> fan = up < 4 ? std::vector<float>{-0.22f, 0.0f, 0.22f} : std::vector<float>{-0.36f, -0.18f, 0.0f, 0.18f, 0.36f};
        for (float s : fan) {
            float a = base + s;
            shots.push_back({hero.x, hero.y, std::cos(a) * 7.8f, std::sin(a) * 7.8f, 1.3f, (int)(hero.atk * 2.4f * m) + 2, true, false, 0});
            shots.back().look = 'a';
            shots.back().owner_pid = active_pid;
        }
    } else if (c == "Cleric") { // Mass Heal: heals and cures nearby allies
        V2 origin{hero.x, hero.y};
        float rad = 8.0f * heal_area(up) * hwide;
        int base_lv = hero.lv;
        float hp_mult = heal_pow(up) * hfierce * (1.0f + gpow("Relic") / 100.0f);
        for_each_ally_near(origin, rad, true, true, [&](int) {
            int heal = (int)(std::max(6 + base_lv * 2, (int)(hero.max_hp * 0.22f)) * hp_mult);
            heal_hero(heal, true);
            hero.poison_t = 0; hero.slow_t = 0;
            hero.renew_t = std::max(hero.renew_t, 4.0f * lng);
        });
        slashes.push_back({.x = hero.x, .y = hero.y, .rad = rad, .t = 0.45f, .crit = false, .fx = 'h'});
    } else if (c == "Shaman") { // Spirit Totem
        plant_totem(m, lng, more, heal_area(up) * hwide, heal_pow(up) * hfierce);
    } else { // Summoner: Raise Skeleton, six at most
        V2 at{hero.x + hero.fx * 0.6f, hero.y + hero.fy * 0.6f};
        raise_minion("skel", at, 30.0f * lng, std::max(2, (int)(hero.atk * 0.7f * m * (1.0f + gpow("Phylactery") / 100.0f))), 6 + more, m, area, lng);
        spawn_float(at.x, at.y, "RISE!", 2);
    }
}
