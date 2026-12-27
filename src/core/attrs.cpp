// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later

#include "attrs.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include "arms.h"
#include "world.h"

// port: attrs.gd LIST
const AttrGroupDef ATTR_GROUPS[ATTR_GROUP_N] = {
    {"str", "Strength",       "Force of every blow",        242, 102,  89, AT_PHYS,    9},
    {"cag", "Combat Agility", "Speed of the hands",         255, 158,  64, AT_MSPD,    3},
    {"dex", "Dexterity",      "Chance of hit effects",      115, 230, 115, AT_BLEEDC,  6},
    {"res", "Resilience",     "Life and resistances",       128, 179, 255, AT_VIT,     5},
    {"pre", "Precision",      "Critical blows",             255, 217,  77, AT_CRIT,    2},
    {"agi", "Agility",        "Dash, run and walk",         102, 242, 242, AT_WALK,    5},
    {"int", "Intelligence",   "Power of the spells",        191, 128, 255, AT_MDMG,    6},
    {"sch", "Schools",        "Intelligence: magic schools",242, 140, 217, AT_S_FIRE,  7},
};

const AttrSubDef ATTR_SUBS[ATTR_SUB_N] = {
    // Strength (0)
    {"phys",    "Physical Damage", 4.0f,  "+%s%% melee attack damage", 0},
    {"ranged",  "Ranged Damage",   4.0f,  "+%s%% bow, crossbow, thrown and staff shot damage", 0},
    {"single",  "Single Weapon",   3.0f,  "+%s%% attack damage with no weapon in the off hand", 0},
    {"heavy",   "Heavy Handling",  10.0f, "%s%% less penalty for a two handed weapon in one hand", 0},
    {"dual",    "Dual Wield",      4.0f,  "+%s%% off hand blow, lighter dual penalties too", 0},
    {"bleedx",  "Bleed Power",     8.0f,  "+%s%% bleeding damage", 0},
    {"impact",  "Impact",          7.0f,  "+%s%% longer slow and stun from blunt blows", 0},
    {"apen",    "Armor Break",     6.0f,  "+%s%% stronger opened armor (pierce)", 0},
    {"cleave",  "Cleave",          0.5f,  "+%s enemies per melee blow, whole ones count (base 3)", 0},
    // Combat Agility (1)
    {"mspd",    "Melee Speed",     2.5f,  "+%s%% melee attack speed", 1},
    {"rspd",    "Ranged Speed",    2.5f,  "+%s%% ranged attack speed", 1},
    {"dodge",   "Evasion",         1.2f,  "+%s%% chance to dodge a blow (more in light armor, less in heavy)", 1},
    // Dexterity (2)
    {"bleedc",  "Bleed Chance",    1.5f,  "+%s points of bleed chance on slashing blows", 2},
    {"impactc", "Impact Chance",   1.5f,  "+%s points of slow and stun chance on blunt blows", 2},
    {"apenc",   "Pierce Chance",   1.5f,  "+%s points of armor opening chance on piercing blows", 2},
    {"poison",  "Poison Edge",     1.2f,  "%s%% of your attacks poison", 2},
    {"elem",    "Elemental Edge",  1.2f,  "%s%% of your attacks set the target on fire", 2},
    {"elemx",   "Effect Power",    6.0f,  "+%s%% burning and poison damage", 2},
    // Resilience (3)
    {"vit",     "Vitality",        4.0f,  "+%s%% max life", 3},
    {"rphys",   "Physical Resist", 2.0f,  "%s%% less damage from blows, charges and traps", 3},
    {"rmag",    "Magic Resist",    2.5f,  "%s%% less damage from bolts, blasts and boss spells", 3},
    {"regen",   "Regeneration",    0.04f, "Heals %s%% of max life every second", 3},
    {"aggro",   "Threat",          4.0f,  "Enemies prefer you %s%% more (for tanks)", 3},
    // Precision (4)
    {"crit",    "Critical Chance", 1.5f,  "+%s%% crit chance (attacks and spells)", 4},
    {"critd",   "Critical Damage", 8.0f,  "+%s%% crit damage (attacks and spells)", 4},
    // Agility (5)
    {"walk",    "Walk Speed",      1.5f,  "+%s%% move speed", 5},
    {"run",     "Run Speed",       2.5f,  "+%s%% running speed", 5},
    {"runst",   "Endurance",       6.0f,  "%s%% less stamina to run", 5},
    {"dashst",  "Light Step",      5.0f,  "%s%% less stamina per dash", 5},
    {"dashcd",  "Quick Dash",      4.0f,  "%s%% faster dash recharge", 5},
    // Intelligence (6)
    {"mdmg",    "Magic Damage",    4.0f,  "+%s%% spell and ability damage", 6},
    {"cast",    "Cast Speed",      2.5f,  "%s%% shorter spell waits and cast times", 6},
    {"size",    "Spell Size",      3.0f,  "+%s%% spell area", 6},
    {"count",   "Multicast",       5.0f,  "%s%% chance for a spell bolt to fire twice", 6},
    {"pspd",    "Bolt Speed",      5.0f,  "+%s%% spell bolt speed", 6},
    {"mpierce", "Magic Pierce",    6.0f,  "%s%% chance for a spell bolt to pass through", 6},
    // Schools (7)
    {"s_fire",  "Fire School",     6.0f,  "+%s%% Fire spells. Teaches one at ranks 1, 4, 7, 10", 7},
    {"s_ice",   "Ice School",      6.0f,  "+%s%% Ice spells. Teaches one at ranks 1, 4, 7, 10", 7},
    {"s_storm", "Storm School",    6.0f,  "+%s%% Storm spells. Teaches one at ranks 1, 4, 7, 10", 7},
    {"s_poison","Poison School",   6.0f,  "+%s%% Poison spells. Teaches one at ranks 1, 4, 7, 10", 7},
    {"s_necro", "Necro School",    6.0f,  "+%s%% Necro spells. Teaches one at ranks 1, 4, 7, 10", 7},
    {"s_demon", "Demonic School",  6.0f,  "+%s%% Demonic spells. Teaches one at ranks 1, 4, 7, 10", 7},
    {"s_holy",  "Divine School",   6.0f,  "+%s%% Divine spells. Teaches one at ranks 1, 4, 7, 10", 7},
};

// port: attrs.gd cost: 1, 1, 1, 1, 2, 2, 2, 2, 3, 3
int attr_cost(int r) { return 1 + r / 4; }

int attr_spent_to(int r) {
    int n = 0;
    for (int k = 0; k < r; k++) n += attr_cost(k);
    return n;
}

int attr_find(const std::string& key) {
    for (int i = 0; i < ATTR_SUB_N; i++)
        if (key == ATTR_SUBS[i].key) return i;
    return -1;
}

std::string attr_words(int sub, int r) {
    if (sub < 0 || sub >= ATTR_SUB_N) return "";
    float v = ATTR_SUBS[sub].per_rank * (float)r;
    char vs[32];
    if (std::fabs(v - std::round(v)) < 0.001f) std::snprintf(vs, sizeof vs, "%d", (int)std::lround(v));
    else {
        std::snprintf(vs, sizeof vs, "%.2f", (double)v);
        // trim trailing zeros
        size_t len = std::char_traits<char>::length(vs);
        while (len > 0 && vs[len - 1] == '0') vs[--len] = '\0';
        if (len > 0 && vs[len - 1] == '.') vs[--len] = '\0';
    }
    std::string out;
    const char* fmt = ATTR_SUBS[sub].fmt;
    for (size_t i = 0; fmt[i]; i++) {
        if (fmt[i] == '%' && fmt[i + 1] == 's') { out += vs; i++; }
        else if (fmt[i] == '%' && fmt[i + 1] == '%') { out += '%'; i++; }
        else out += fmt[i];
    }
    return out;
}

// --- World methods for Attributes ---

int World::attr_rank(int sub) const {
    return (sub >= 0 && sub < ATTR_SUB_N) ? hero.at[(size_t)sub] : 0;
}

float World::attr_val(int sub) const {
    int r = attr_rank(sub);
    return r <= 0 ? 0.0f : (float)r * ATTR_SUBS[sub].per_rank;
}

float World::attr_mult(int sub) const { return 1.0f + attr_val(sub) / 100.0f; }
float World::attr_cut(int sub) const { return std::max(0.05f, 1.0f - attr_val(sub) / 100.0f); }

int World::attr_points_in(int group) const {
    if (group < 0 || group >= ATTR_GROUP_N) return 0;
    const AttrGroupDef& g = ATTR_GROUPS[group];
    int n = 0;
    for (int i = 0; i < g.count; i++) n += attr_spent_to(hero.at[(size_t)(g.first + i)]);
    return n;
}

bool World::attr_can(int sub) const {
    if (sub < 0 || sub >= ATTR_SUB_N) return false;
    int r = hero.at[(size_t)sub];
    return r < ATTR_MAX && hero.tp >= attr_cost(r);
}

// port: world.gd _armor_life (Vitality + future heavy armor bonus)
void World::armor_life() {
    int had = hero.arm_hp;
    int base = std::max(1, hero.max_hp - had);
    int want = (int)std::lround((float)base * attr_val(AT_VIT) / 100.0f);
    if (want == had) return;
    hero.max_hp = std::max(1, hero.max_hp + want - had);
    if (hero.alive) hero.hp = std::clamp(hero.hp + std::max(0, want - had), 1, hero.max_hp);
    else hero.hp = std::min(hero.hp, hero.max_hp);
    hero.arm_hp = want;
}

bool World::spend_attr(int sub) {
    if (!attr_can(sub)) return false;
    int r = hero.at[(size_t)sub];
    hero.tp -= attr_cost(r);
    hero.at[(size_t)sub] = r + 1;
    std::string up = ATTR_SUBS[sub].name;
    for (char& ch : up) ch = (char)std::toupper((unsigned char)ch);
    spawn_float(hero.x, hero.y - 0.6f, up + " " + std::to_string(r + 1) + "!", 1);
    armor_life();
    return true;
}

int World::blow_targets() const { return 3 + attr_rank(AT_CLEAVE) / 2; }

float World::attr_attack_mult(bool ranged) const {
    // Dual wield is not ported yet, so single-weapon bonus always applies when holding a weapon
    return 1.0f + (attr_val(ranged ? AT_RANGED : AT_PHYS) + attr_val(AT_SINGLE)) / 100.0f;
}

float World::attr_speed_mult(bool ranged) const {
    return 1.0f + attr_val(ranged ? AT_RSPD : AT_MSPD) / 100.0f;
}

float World::attr_dodge() const {
    float v = attr_val(AT_DODGE);
    if (v <= 0.0f) return 0.0f;
    // armor weight: light (Cloth/Leather) 1.4x, medium (Mail/Scale) 1.0x, heavy (Plate) 0.5x, bare 1.2x
    const std::string& ak = hero.gear[ARMOR].kind;
    float w = 1.2f;
    if (ak == "Cloth" || ak == "Leather" || ak == "Robe") w = 1.4f;
    else if (ak == "Mail" || ak == "Scale") w = 1.0f;
    else if (ak == "Plate") w = 0.5f;
    return v * w / 100.0f;
}

int World::attr_taken(int dmg, bool magic) const {
    float c = attr_cut(magic ? AT_RMAG : AT_RPHYS);
    return c >= 1.0f ? dmg : std::max(1, (int)std::lround((float)dmg * c));
}

float World::attr_threat() const {
    return std::max(0.4f, 1.0f - attr_val(AT_AGGRO) / 100.0f);
}

// port: _attr_hit. A basic attack (blow_wt) gets Strength or Agility and the monster's weakness to its
// slash / pierce / blunt shares, plus Dexterity's poison and fire edges; a spell, ability or ground gets
// its school's weakness and may crit with Precision (Intelligence is already in the spell's power)
int World::attr_hit(Enemy& e, int dmg) {
    if (!blow_wt.empty()) {
        const WeaponDef* wd = weapon_def(blow_wt);
        float m = attr_attack_mult(wd && wd->ranged) * weak_mult(e, foe_hit_mult(e, blow_wt, ""));
        if (attr_rank(AT_POISON) > 0 && rng.randf() * 100.0f < attr_val(AT_POISON)) envenom(e, 4.0f, 0.5f);
        if (attr_rank(AT_ELEM) > 0 && rng.randf() * 100.0f < attr_val(AT_ELEM)) ignite(e, 3.0f, 0.3f);
        return m == 1.0f ? dmg : std::max(1, (int)std::lround((float)dmg * m));
    }
    float sm = hit_el.empty() ? 1.0f : weak_mult(e, foe_vs(e, hit_el));
    if (ground_src == 0 && attr_rank(AT_CRIT) > 0 && !curse_no_crit() && rng.randf() < attr_val(AT_CRIT) / 100.0f) {
        sm *= crit_mult() - 0.25f; // spells crit for 1.5x, Critical Damage adds on top
        spawn_float(e.x, e.y - 0.5f, "CRIT", 1);
    }
    return sm == 1.0f ? dmg : std::max(1, (int)std::lround((float)dmg * sm));
}

float World::weak_mult(const Enemy& e, float m) {
    if (m > 1.01f && rng.randf() < 0.06f) spawn_float(e.x, e.y - 0.7f, "WEAK", 4);
    else if (m < 0.99f && rng.randf() < 0.06f) spawn_float(e.x, e.y - 0.7f, "RESISTS", 3);
    return m;
}
