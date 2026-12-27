// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Arsenal (arms.gd), Dual Wield (dual.gd), and Monster Damage Types / Armor Resistances (foes.gd).
#include "arms.h"
#include "world.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace {
struct WeaponDT { const char* wt; float s, p, b; };
const WeaponDT WEAPON_DT[] = {
    {"Sword",      0.6f, 0.4f, 0.0f}, {"Axe",       1.0f, 0.0f, 0.0f}, {"Battleaxe", 0.8f, 0.0f, 0.2f},
    {"Spear",      0.0f, 1.0f, 0.0f}, {"Halberd",   0.6f, 0.4f, 0.0f}, {"Poleaxe",   0.5f, 0.0f, 0.5f},
    {"Dagger",     0.4f, 0.6f, 0.0f}, {"Shortsword",0.5f, 0.5f, 0.0f}, {"Hammer",    0.0f, 0.0f, 1.0f},
    {"Maul",       0.0f, 0.0f, 1.0f}, {"Mace",      0.0f, 0.2f, 0.8f}, {"Flail",     0.0f, 0.0f, 1.0f},
    {"Club",       0.0f, 0.0f, 1.0f}, {"Knuckles",  0.0f, 0.0f, 1.0f}, {"Greatsword",1.0f, 0.0f, 0.0f},
    {"Katana",     1.0f, 0.0f, 0.0f}, {"Scythe",    1.0f, 0.0f, 0.0f}, {"Bow",       0.0f, 1.0f, 0.0f},
    {"Longbow",    0.0f, 1.0f, 0.0f}, {"Crossbow",  0.0f, 1.0f, 0.0f}, {"Throwing",  0.4f, 0.6f, 0.0f},
};
const WeaponDT* dt_of(std::string_view wt) {
    for (const auto& d : WEAPON_DT) if (wt == d.wt) return &d;
    return nullptr;
}

const float RES_T[RARITY_N] = {4, 6, 9, 12, 15, 19, 23, 28};
const float RES_ODDS[3][3] = {
    {0.2f, 0.5f, 0.3f}, // Light (Robe/Hat) leans magic
    {0.3f, 0.3f, 0.4f}, // Medium (Leather/Hood) balanced
    {0.5f, 0.2f, 0.3f}, // Heavy (Plate/Helm) leans physical
};
} // namespace

bool arms_two_handed(std::string_view wt) {
    static const char* TH[] = {"Greatsword", "Maul", "Poleaxe", "Halberd", "Battleaxe", "Scythe", "Longbow", "Crossbow", "Staff", "Spear"};
    for (const char* s : TH) if (wt == s) return true;
    return false;
}

int arms_weight_of(std::string_view kind) {
    if (kind == "Robe" || kind == "Hat") return 0;
    if (kind == "Leather" || kind == "Hood") return 1;
    if (kind == "armor" || kind == "Helm") return 2;
    return -1;
}

bool dual_fits_off(const Gear& g) {
    if (g.empty() || g.slot != WEAPON) return false;
    const WeaponDef* wd = weapon_def(g.kind);
    return wd && !wd->ranged;
}

std::string foe_type(const Enemy& e) {
    switch (e.k) {
    case 'S': case 'J': case 'c': case 'i': return "poison";
    case 'G': case 'N': case 'Y': case 'Q': case 'h': case 'm': return "slash";
    case 'O': case 'T': case 'j': case 'r': return "blunt";
    case 'A': case 'K': case 'g': return "pierce";
    case 'W': case 'D': case 'E': case 'F': case 'l': return "fire";
    case 'H': case 'V': case 'Z': case 'U': case 'a': case 'd': case 'f': case 'o': return "necro";
    case 'R': case 'L': case 'X': return "ice";
    case 'e': case 'p': case 'q': return "storm";
    case 'n': return "holy";
    default: break;
    }
    const std::string& nm = e.name;
    auto has_any = [&](std::initializer_list<const char*> ws) {
        for (const char* w : ws) if (nm.find(w) != std::string::npos) return true;
        return false;
    };
    if (has_any({"Fire", "Ember", "Magma", "Hell", "Demon", "Infern", "Flame", "Dragon", "Malgoroth"})) return "fire";
    if (has_any({"Frost", "Ice", "Wyrm", "Winter", "Lich"})) return "ice";
    if (has_any({"Storm", "Thunder", "Star", "Time", "Prism", "Singing"})) return "storm";
    if (has_any({"Rot", "Plague", "Slime", "Jelly", "Venom", "Zyme", "Mass", "Widow"})) return "poison";
    if (has_any({"Bone", "Buried", "Skeleton", "Necro", "Wraith", "Void", "Abyss", "Shadow", "Unborn", "Unmade", "Hollow", "Horror", "Vampire", "Flesh", "Reaper", "Grave"})) return "necro";
    if (has_any({"Seraph", "Holy", "Angel"})) return "holy";
    if (has_any({"Archer", "Centaur", "Spear", "Crab"})) return "pierce";
    if (has_any({"Golem", "Brute", "Colossus", "Titan", "Juggernaut", "Giant", "Ogre"})) return "blunt";
    return "slash";
}

bool foe_is_magic(std::string_view t) {
    return t == "fire" || t == "ice" || t == "storm" || t == "poison" || t == "necro" || t == "holy";
}

float foe_vs(const Enemy& e, std::string_view t) {
    if (t.empty()) return 1.0f;
    std::string me = foe_type(e);
    if ((me == "fire" && t == "ice") || (me == "ice" && (t == "fire" || t == "blunt")) ||
        (me == "storm" && t == "poison") || (me == "poison" && (t == "fire" || t == "slash")) ||
        (me == "necro" && (t == "holy" || t == "blunt")) || (me == "holy" && t == "necro") ||
        (me == "slash" && t == "pierce") || (me == "pierce" && t == "slash") ||
        (me == "blunt" && (t == "pierce" || t == "storm"))) return 1.25f;
    if ((me == "fire" && t == "fire") || (me == "ice" && t == "ice") || (me == "storm" && t == "storm") ||
        (me == "poison" && (t == "poison" || t == "pierce")) || (me == "necro" && (t == "necro" || t == "poison")) ||
        (me == "holy" && t == "holy") || (me == "blunt" && t == "slash")) return 0.75f;
    return 1.0f;
}

float foe_hit_mult(const Enemy& e, std::string_view wt, std::string_view el) {
    if (!el.empty()) return foe_vs(e, el);
    const WeaponDT* d = dt_of(wt);
    if (!d) return 1.0f;
    return d->s * foe_vs(e, "slash") + d->p * foe_vs(e, "pierce") + d->b * foe_vs(e, "blunt");
}

float foe_afflict_chance(const Enemy& e) {
    if (e.boss) return 0.22f * 1.5f;
    if (!e.affix.empty()) return 0.22f * 1.3f;
    return 0.22f;
}

void foe_roll_res(Rng& rng, Gear& g) {
    int wgt = arms_weight_of(g.kind);
    if (wgt < 0 || (g.slot != ARMOR && g.slot != HEAD)) return;
    float f = rng.randf();
    if (f < RES_ODDS[wgt][0]) g.rs = "p";
    else if (f < RES_ODDS[wgt][0] + RES_ODDS[wgt][1]) g.rs = "m";
    else g.rs = "b";
}

std::pair<float, float> foe_res_of(const Gear& g) {
    if (g.v <= 0 || g.rs.empty() || (g.slot != ARMOR && g.slot != HEAD)) return {0.0f, 0.0f};
    float base = RES_T[std::clamp(g.tier, 0, RARITY_N - 1)];
    if (g.slot == HEAD) base *= 0.5f;
    if (g.rs == "p") return {base, 0.0f};
    if (g.rs == "m") return {0.0f, base};
    return {base * 0.6f, base * 0.6f};
}

// ---------- World methods ----------

void World::arms_bleed(Enemy& e, float secs, float mult) {
    int dd = std::max(1, (int)((float)dot_power() * mult));
    if (e.bld_t <= 0.0f || dd > e.bld_d) e.bld_d = dd;
    e.bld_t = std::max(e.bld_t, secs);
    e.last_pid = active_pid;
}

int World::arms_on_hit(Enemy& e, const std::string& wt, int dmg, bool crit) {
    const WeaponDT* d = dt_of(wt);
    if (!d) return dmg;
    float luck = crit ? 1.5f : 1.0f;
    auto roll = [&](float share, int dex_sub) {
        return share > 0.0f && rng.randf() < (0.16f + attr_val(dex_sub) / 100.0f) * share * luck;
    };
    if (roll(d->s, AT_BLEEDC)) {
        float bm = 0.22f * attr_mult(AT_BLEEDX);
        if (wt == "Battleaxe" && gpow("Battleaxe") > 0 && rng.below(100) < gpow("Battleaxe")) bm *= 3.0f;
        arms_bleed(e, 4.0f, bm);
    }
    if (roll(d->p, AT_APENC)) {
        float m = 0.15f * attr_mult(AT_APEN);
        e.shred_m = std::max(e.shred_t > 0.0f ? e.shred_m : 0.0f, m);
        e.shred_t = std::max(e.shred_t, 4.0f);
    }
    if (roll(d->b, AT_IMPACTC)) {
        float im = attr_mult(AT_IMPACT);
        e.slow_t = std::max(e.slow_t, 1.6f * im);
        if (!e.boss && rng.randf() < 0.35f) {
            stun_enemy(e, 0.55f * im);
            spawn_float(e.x, e.y - 0.4f, "STUN", 0);
        }
    }
    return dmg;
}

void World::arms_tick_bleed(Enemy& e) {
    if (e.bld_t <= 0.0f) return;
    e.bld_t = std::max(0.0f, e.bld_t - TICK_DT);
    e.bld_tick += TICK_DT;
    if (e.bld_tick >= 0.5f) {
        e.bld_tick = 0.0f;
        int dd = std::max(1, e.bld_d);
        e.hp -= dd;
        spawn_float(e.x, e.y, "-" + std::to_string(dd) + " BLD", 3);
    }
}

float World::armor_weight_fx(const char* key) const {
    float ws[3] = {0.0f, 0.0f, 0.0f};
    const std::pair<int, float> slots[2] = {{ARMOR, 2.0f / 3.0f}, {HEAD, 1.0f / 3.0f}};
    for (auto [sl, w] : slots) {
        const Gear& g = hero.gear[(size_t)sl];
        if (g.v <= 0) continue;
        int wgt = arms_weight_of(g.kind);
        if (wgt >= 0) ws[wgt] += w;
    }
    if (std::strcmp(key, "dodge") == 0) return ws[0] * 7.0f + ws[1] * 3.0f;
    if (std::strcmp(key, "hp") == 0)    return ws[1] * 6.0f + ws[2] * 14.0f;
    if (std::strcmp(key, "dr") == 0)    return ws[1] * 3.0f + ws[2] * 8.0f;
    if (std::strcmp(key, "spd") == 0)   return ws[0] * 5.0f - ws[2] * 6.0f;
    if (std::strcmp(key, "dash") == 0)  return -ws[0] * 10.0f + ws[2] * 15.0f;
    if (std::strcmp(key, "st") == 0)    return ws[0] * 20.0f - ws[2] * 20.0f;
    return 0.0f;
}

bool World::dual_active() const {
    if (!dual_fits_off(hero.gear[OFF])) return false;
    const WeaponDef* mw = weapon_def(weapon_type());
    return mw && !mw->ranged;
}

float World::dual_cd_mult() const {
    if (!dual_active()) return 1.0f;
    const WeaponDef* mw = weapon_def(weapon_type());
    const WeaponDef* ow = weapon_def(hero.gear[OFF].kind);
    if (!mw || !ow) return 1.0f;
    int str = attr_rank(AT_HEAVY) * 2 + attr_rank(AT_DUAL);
    float clumsy = std::clamp(1.0f - (float)str / 20.0f, 0.0f, 1.0f);
    int n = (arms_two_handed(mw->name) ? 1 : 0) + (arms_two_handed(ow->name) ? 1 : 0);
    return (std::max(mw->cd, ow->cd) / mw->cd) * (1.0f + 0.15f * (float)n * clumsy);
}

float World::dual_main_mult() const {
    if (!dual_active() || !arms_two_handed(weapon_type())) return 1.0f;
    float clumsy = std::clamp(1.0f - (float)(attr_rank(AT_HEAVY) * 2 + attr_rank(AT_DUAL)) / 20.0f, 0.0f, 1.0f);
    return 1.0f - 0.25f * clumsy;
}

float World::dual_off_mult() const {
    if (!dual_active()) return 0.0f;
    const WeaponDef* ow = weapon_def(hero.gear[OFF].kind);
    if (!ow) return 0.0f;
    float clumsy = std::clamp(1.0f - (float)(attr_rank(AT_HEAVY) * 2 + attr_rank(AT_DUAL)) / 20.0f, 0.0f, 1.0f);
    return ow->mult * 0.45f * attr_mult(AT_DUAL) * (arms_two_handed(ow->name) ? (1.0f - 0.35f * clumsy) : 1.0f);
}

bool World::equip_offhand(int inv_idx) {
    if (inv_idx < 0 || inv_idx >= (int)hero.inv.size()) return false;
    Gear g = hero.inv[(size_t)inv_idx];
    if (!dual_fits_off(g)) return false;
    Gear old = hero.gear[OFF];
    hero.inv.erase(hero.inv.begin() + (ptrdiff_t)inv_idx);
    hero.gear[OFF] = g;
    if (!old.empty() && old.v > 0) hero.inv.push_back(old);
    log_line = "Equipped " + g.name + " in off hand";
    return true;
}

void World::foe_afflict_hero(const std::string& t, int dmg, float odds) {
    if (dmg <= 0 || !hero.alive || rng.randf() >= odds) return;
    int per = std::max(1, (int)std::lround((float)dmg * 0.3f / 3.0f));
    if (t == "slash") {
        hero.hbl_d = std::max(hero.hbl_t > 0.0f ? hero.hbl_d : 0, per);
        hero.hbl_t = 3.0f;
    } else if (t == "fire" || t == "holy") {
        hero.hbu_d = std::max(hero.hbu_t > 0.0f ? hero.hbu_d : 0, per);
        hero.hbu_t = 3.0f;
    } else if (t == "poison") {
        hero.poison_t = std::max(hero.poison_t, 3.5f);
        hero.psn_d = std::max(hero.psn_d, std::max(1, (int)std::lround((float)dmg * 0.25f / 3.5f)));
    } else if (t == "pierce") {
        hero.sun_t = 4.0f;
    } else if (t == "blunt") {
        hero.daz_t = 3.0f;
    } else if (t == "ice") {
        hero.slow_t = std::max(hero.slow_t, 2.0f);
    } else if (t == "necro") {
        hero.wit_t = 4.0f;
    } else if (t == "storm") {
        float loss = uses_fury() ? 8.0f : hero.max_mp * 0.08f;
        hero.mp = std::max(0.0f, hero.mp - loss);
        spawn_float(hero.x, hero.y - 0.5f, "SHOCKED", 3);
    }
}

void World::foe_tick_hero() {
    if (hero.sun_t > 0.0f) hero.sun_t = std::max(0.0f, hero.sun_t - TICK_DT);
    if (hero.daz_t > 0.0f) hero.daz_t = std::max(0.0f, hero.daz_t - TICK_DT);
    if (hero.wit_t > 0.0f) hero.wit_t = std::max(0.0f, hero.wit_t - TICK_DT);
    auto tick_dot = [&](float& t, float& k, int& d, const char* tag) {
        if (t <= 0.0f) return;
        t = std::max(0.0f, t - TICK_DT);
        k += TICK_DT;
        if (k >= 1.0f || t <= 0.0f) {
            k = 0.0f;
            if (d > 0 && hero.hp > 1) {
                hero.hp = std::max(1, hero.hp - d);
                spawn_float(hero.x, hero.y, "-" + std::to_string(d) + " " + tag, 3);
            }
        }
        if (t <= 0.0f) d = 0;
    };
    tick_dot(hero.hbl_t, hero.hbl_k, hero.hbl_d, "BLD");
    tick_dot(hero.hbu_t, hero.hbu_k, hero.hbu_d, "BRN");
}

void World::foe_cure_hero() {
    hero.hbl_t = hero.hbu_t = hero.sun_t = hero.daz_t = hero.wit_t = 0.0f;
    hero.hbl_d = hero.hbu_d = 0;
    hero.psn_d = 1;
}

int World::foe_gear_cut(const std::string& t, int dmg) const {
    auto [p0, m0] = foe_res_of(hero.gear[ARMOR]);
    auto [p1, m1] = foe_res_of(hero.gear[HEAD]);
    float pc = foe_is_magic(t) ? std::min(45.0f, m0 + m1) : std::min(45.0f, p0 + p1);
    return pc <= 0.0f ? dmg : std::max(1, (int)std::lround((float)dmg * (1.0f - pc / 100.0f)));
}

std::string arms_dt_text(std::string_view wt) {
    const WeaponDT* d = dt_of(wt);
    if (!d) return "";
    std::string out;
    auto part = [&](const char* name, float v) {
        if (v <= 0) return;
        out += (out.empty() ? "" : ", ") + std::string(name) + " " + std::to_string((int)std::lround(v * 100.0f)) + "%";
    };
    part("Slash", d->s); part("Pierce", d->p); part("Blunt", d->b);
    return out;
}

std::string arms_dt_fx(std::string_view wt) {
    const WeaponDT* d = dt_of(wt);
    if (!d) return "";
    std::string out;
    auto part = [&](const char* fx, float v) { if (v > 0) out += (out.empty() ? "" : ", ") + std::string(fx); };
    part("bleeding", d->s); part("opens armor", d->p); part("slows, may stun", d->b);
    return out;
}
