// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Ability ranks and Empowers: 0 is the class skill (E), 1 to 5 the spells, 6 the ultimate (F).
// port: world.gd ab_up, ab_cost, ab_points, ab_known, ab_can, upgrade_ability, ab_name, ab_*_of,
// AUG_AT, AUGS, augs_of, aug_n, aug_choices, aug_pending, aug_any, pick_aug, ab_m/a/t/w/c,
// heal_tier, heal_area, heal_pow, taunt_reach, taunt_area.
// Every level gives a point (levels the hero already had too), so only the ranks are kept.
// Attributes (Attrs "size") and Eternal Talents are not ported yet: they count as 1.0.
#include "world.h"

#include <algorithm>
#include <cmath>

namespace {
constexpr int AUG_AT[3] = {3, 6, 9};   // upgrades that open a pick (ranks 4, 7 and 10)
constexpr float HEAL_AREA_RANK = 0.08f, HEAL_POW_RANK = 0.05f, HEAL_ITEM_AREA = 0.05f, HEAL_ITEM_POW = 0.06f;
constexpr float TAUNT_R = 5.0f, TAUNT_R_RANK = 0.6f, TAUNT_R_SHIELD = 0.5f;
} // namespace

const AugDef AUGS[AUG_N] = {
    {"Fierce", "+30% damage and healing, minions hit harder and live longer"},
    {"Wide", "+30% area"},
    {"Lasting", "+40% time: fire, clouds, rains, buffs, stuns and timed summons; +25% life on permanent minions"},
    {"Quick", "25% less wait. On the ultimate: it charges 30% faster"},
    {"Thrifty", "35% less mana or fury"},
};

float ab_pow_of(int up) { return 1.0f + 0.12f * up; }   // rank 10 = +108%
float ab_area_of(int up) { return 1.0f + 0.05f * up; }  // rank 10 = +45%
float ab_time_of(int up) { return 1.0f + 0.06f * up; }
float ab_wait_of(int up) { return 1.0f - 0.035f * up; } // rank 10 = 31.5% less wait
float ab_cost_of(int up) { return 1.0f - 0.03f * up; }  // rank 10 = 27% less mana or fury
int ab_more_of(int up) { return (up >= 4) + (up >= AB_MAX); } // more minions, more jumps
int ab_cost(int up) { return up < 4 ? 1 : 2; }          // points from this rank to the next one
int aug_choices(int i) { return i == 6 ? 4 : AUG_N; }    // the ultimate costs nothing, so no Thrifty

int World::ab_up(int i) const { return i >= 0 && i < AB_N ? std::clamp(hero.ab[(size_t)i], 0, AB_MAX) : 0; }

int World::ab_points() const {
    int n = hero.lv - 1;
    for (int i = 0; i < AB_N; i++)
        for (int k = 0; k < ab_up(i); k++) n -= ab_cost(k);
    return n;
}

bool World::ab_known(int i) const { return i == 0 || i == 6 || (i >= 1 && i <= 5 && spell_known(i - 1)); }

bool World::ab_can(int i) const {
    return i >= 0 && i < AB_N && ab_known(i) && ab_up(i) < AB_MAX && ab_points() >= ab_cost(ab_up(i));
}

std::string World::ab_name(int i) const {
    if (i == 0) { const ClassDef* c = class_def(hero.cls); return c ? std::string(c->skill) : "Skill"; }
    if (i == 6) return ult_name(hero.cls);
    return spell_name(hero.cls, i - 1);
}

static std::string upper(std::string s) {
    for (char& ch : s) ch = (char)std::toupper((unsigned char)ch);
    return s;
}

// port
bool World::upgrade_ability(int i) {
    if (!ab_can(i)) return false;
    int r = ++hero.ab[(size_t)i];
    spawn_float(hero.x, hero.y - 0.6f, upper(ab_name(i)) + " RANK " + std::to_string(r + 1) + "!", 4);
    for (int k : AUG_AT)
        if (r == k) spawn_float(hero.x, hero.y - 1.1f, "EMPOWER READY!", 1);
    return true;
}

int World::aug_n(int i, int key) const {
    return i >= 0 && i < AB_N && key >= 0 && key < AUG_N ? hero.aug[(size_t)i][(size_t)key] : 0;
}

int World::aug_count(int i) const {
    int n = 0;
    for (int k = 0; k < AUG_N; k++) n += aug_n(i, k);
    return n;
}

int World::aug_pending(int i) const {
    int up = ab_up(i), n = 0;
    for (int k : AUG_AT) n += up >= k;
    return std::max(0, n - aug_count(i));
}

bool World::aug_any() const {
    for (int i = 0; i < AB_N; i++)
        if (ab_known(i) && aug_pending(i) > 0) return true;
    return false;
}

// port: code = ability index * 10 + choice index
bool World::pick_aug(int code) {
    int i = code / 10, c = code % 10;
    if (code < 0 || i >= AB_N || !ab_known(i) || aug_pending(i) <= 0) return false;
    if (c >= aug_choices(i)) return false;
    hero.aug[(size_t)i][(size_t)c]++;
    spawn_float(hero.x, hero.y - 0.6f, upper(ab_name(i)) + ": " + upper(AUGS[c].name) + "!", 4);
    return true;
}

// port: rank, Empowers and Intelligence attributes together, for ability i
float World::ab_m(int i) const { return ab_pow_of(ab_up(i)) * (1.0f + 0.3f * aug_n(i, AUG_FIERCE)) * attr_mult(AT_MDMG); }
float World::ab_a(int i) const { return ab_area_of(ab_up(i)) * (1.0f + 0.3f * aug_n(i, AUG_WIDE)) * attr_mult(AT_SIZE); }
float World::ab_t(int i) const { return ab_time_of(ab_up(i)) * (1.0f + 0.4f * aug_n(i, AUG_LONG)); }
float World::ab_w(int i) const { return ab_wait_of(ab_up(i)) * std::pow(0.75f, (float)aug_n(i, AUG_QUICK)); }
float World::ab_c(int i) const { return ab_cost_of(ab_up(i)) * std::pow(0.65f, (float)aug_n(i, AUG_CHEAP)); }

// port: healers and supports (Cleric, Shaman) spread and strengthen healing with rank and their off hand
bool World::is_support() const { return hero.cls == "Cleric" || hero.cls == "Shaman"; }
int World::heal_tier() const { return is_support() && !hero.gear[OFF].empty() ? hero.gear[OFF].tier : 0; }
float World::heal_area(int up) const {
    if (!is_support()) return ab_area_of(up);
    return 1.0f + HEAL_AREA_RANK * up + HEAL_ITEM_AREA * heal_tier();
}
float World::heal_pow(int up) const {
    if (!is_support()) return ab_pow_of(up);
    return ab_pow_of(up) * (1.0f + HEAL_POW_RANK * up) * (1.0f + HEAL_ITEM_POW * heal_tier());
}

// port: the reach grows with the rank and the rarity of the shield
float World::taunt_reach(int up) const {
    const Gear& sh = hero.gear[OFF];
    return TAUNT_R + TAUNT_R_RANK * up + (!sh.empty() ? TAUNT_R_SHIELD * sh.tier : 0.0f);
}

// port: every monster around turns on the tank for dur seconds (Void lords: half, once they exist)
int World::taunt_area(int up, float dur) {
    float r = taunt_reach(up);
    int n = 0;
    hero.taunt_t = std::max(hero.taunt_t, dur);
    for (Enemy& e : enemies) {
        if (e.hp <= 0 || e.ai == Ai::Flee || V2{e.x - hero.x, e.y - hero.y}.len() > r) continue;
        e.asleep = false; e.chase = true; e.mem_t = 0;
        e.tnt_t = dur;
        e.hunt_t = std::max(e.hunt_t, HUNT_T);
        n++;
    }
    slashes.push_back({hero.x, hero.y, r, 0.5f, false});
    spawn_float(hero.x, hero.y - 0.6f, n > 0 ? "TAUNT! x" + std::to_string(n) : "TAUNT!", 4);
    return n;
}
