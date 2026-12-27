// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later

#include "forge.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include "world.h"

// port: gems.gd KINDS
const GemKindDef GEM_KINDS[GEM_KIND_N] = {
    {"Ruby",        "ls",     {1, 2, 3, 4, 6},      "%s%% life steal"},
    {"Emerald",     "gold",   {6, 12, 18, 26, 36},  "+%s%% gold"},
    {"Sapphire",    "xp",     {6, 12, 18, 26, 36},  "+%s%% experience"},
    {"Topaz",       "crit",   {1, 2, 3, 4, 6},      "+%s%% critical chance"},
    {"Frost Shard", "spd",    {1, 2, 3, 4, 5},      "+%s%% move speed"},
    {"Amethyst",    "mana",   {6, 12, 18, 26, 36},  "+%s%% mana and fury"},
    {"Obsidian",    "dr",     {1, 2, 3, 4, 6},      "%s%% less damage taken"},
    {"Starstone",   "dmg",    {2, 4, 6, 9, 12},     "+%s%% damage"},
    {"Bloodstone",  "thornp", {10, 20, 30, 45, 60}, "Foes that hit you take %s%% of your attack"},
    {"Onyx",        "luck",   {4, 8, 12, 18, 25},   "+%s%% better loot"},
};

// port: aspects.gd LIST
const AspectDef ASPECTS[ASP_N] = {
    {"storm",      "Thunderstruck",  "Thundering",  "%s%% of hits call lightning on a nearby foe for 2x damage", {8, 12, 16, 22}},
    {"chain",      "Chain Reaction", "Volatile",    "Slain foes burst for %s%% of their life on nearby foes", {15, 22, 30, 40}},
    {"momentum",   "Momentum",       "Surging",     "Every kill gives +%s%% damage for 5 s, up to 10 times", {2, 3, 4, 5}},
    {"glass",      "Glass Cannon",   "Reckless",    "+%s%% damage, but you take a third of that more damage", {20, 28, 36, 48}},
    {"berserk",    "Bloodlust",      "Bloodthirsty","+%s%% damage while below half life", {25, 35, 45, 60}},
    {"cull",       "Culling Edge",   "Culling",     "Non-boss foes die at once below %s%% life", {8, 11, 14, 18}},
    {"bloodbath",  "Bloodbath",      "Butcher's",   "Every kill heals %s%% of your life", {1, 2, 3, 4}},
    {"ember",      "Burning Aura",   "Smoldering",  "Foes within 2 steps burn for %s%% of your attack/s", {15, 22, 30, 40}},
    {"frost",      "Frost Skin",     "Frozen",      "When hit, %s%% chance to freeze every foe next to you", {15, 20, 25, 35}},
    {"bulwark",    "Bulwark",        "Steadfast",   "After 4 s without a hit, barrier absorbs up to %s%% life", {10, 15, 20, 28}},
    {"echo",       "Echo",           "Echoing",     "%s%% of your spells and skills cost nothing", {12, 18, 24, 32}},
    {"stone",      "Stoneskin",      "Stoneborn",   "You take %s%% less damage", {5, 7, 9, 12}},
    {"midas",      "Midas Touch",    "Midas'",      "Kills have %s%% chance to leave a pile of gold", {10, 15, 20, 28}},
    {"jeweler",    "Jeweler",        "Faceted",     "+%s%% chance to find gems", {30, 45, 60, 90}},
    {"swift",      "Swift Kill",     "Swift",       "Kills have %s%% chance to reset your dash", {20, 30, 40, 55}},
    {"arc",        "Arc Crit",       "Sparking",    "Critical hits jump to %s nearby foes for half damage", {1, 2, 2, 3}},
    {"elixir",     "Elixir",         "Alchemist's", "Potions also give +%s%% damage for 8 s", {20, 30, 40, 55}},
    {"guardian",   "Guardian Spirit","Guardian's",  "Friends within 5 steps take %s%% less damage", {6, 9, 12, 16}},
    {"starfall",   "Starfall",       "Starborn",    "Every 12th hit drops a star for %s%% attack around", {150, 220, 300, 420}},
    {"siphon",     "Soul Siphon",    "Siphoning",   "Every kill gives back %s%% of your mana or fury", {4, 6, 8, 11}},
    {"warlord",    "Warlord",        "Warlord's",   "Your minions and totems hit %s%% harder", {20, 30, 45, 65}},
    {"predator",   "Predator",       "Predatory",   "+%s%% damage to frozen, stunned, slowed or burning foes", {15, 22, 30, 40}},
    {"kingslayer", "Kingslayer",     "Kingslayer's","+%s%% damage to bosses and lords", {10, 15, 20, 28}},
    {"thorncoat",  "Thorncoat",      "Thorned",     "Foes that hit you take %s%% of the damage back", {40, 60, 80, 110}},
};

// port: sets.gd LIST
const SetDef SETS[SET_N] = {
    {"herald", "Storm Herald", "Herald's",   "crit",   8,  "",       0,  "storm"},
    {"warden", "Grave Warden", "Warden's",   "dr",     8,  "thorns", 20, "guardian"},
    {"moon",   "Bloodmoon",    "Bloodmoon",  "ls",     6,  "",       0,  "bloodbath"},
    {"king",   "Gilded King",  "Gilded",     "gold",   40, "luck",   15, "midas"},
    {"frost",  "Frostbound",   "Frostbound", "spd",    8,  "",       0,  "frost"},
    {"seer",   "Starseer",     "Starseer's", "mana",   30, "",       0,  "starfall"},
    {"wolf",   "Warmonger",    "Warmonger's","dmg",    12, "",       0,  "berserk"},
    {"thorn",  "Thornheart",   "Thornheart", "thornp", 30, "",       0,  "thorncoat"},
    {"legion", "Black Legion", "Legion",     "xp",     25, "mana",   15, "warlord"},
};

namespace {
std::string fmt_val(const char* fmt, int val) {
    std::string vs = std::to_string(val), out;
    for (size_t i = 0; fmt[i]; i++) {
        if (fmt[i] == '%' && fmt[i + 1] == 's') { out += vs; i++; }
        else if (fmt[i] == '%' && fmt[i + 1] == '%') { out += '%'; i++; }
        else out += fmt[i];
    }
    return out;
}
constexpr const char* GEM_TIER_NAME[GEM_TIER_N] = {"Chipped", "Flawed", "", "Flawless", "Perfect"};
constexpr int SOCKET_MAX[RARITY_N] = {1, 1, 2, 2, 3, 3, 3, 3};
constexpr float SOCKET_ODDS[RARITY_N] = {0.0f, 0.10f, 0.35f, 0.50f, 0.65f, 0.80f, 1.0f, 1.0f};
constexpr float ASP_CHANCE[4] = {0.40f, 0.65f, 1.0f, 1.0f};
constexpr float SET_CHANCE[RARITY_N] = {0.0f, 0.0f, 0.0f, 0.07f, 0.11f, 0.13f, 0.15f, 0.15f};
} // namespace

// --- Gems ---
std::string gem_code(int kind, int tier) {
    return std::to_string(std::clamp(kind, 0, GEM_KIND_N - 1)) + "_" + std::to_string(std::clamp(tier, 1, GEM_TIER_N));
}
bool gem_parse(const std::string& code, int& kind, int& tier) {
    size_t u = code.find('_');
    if (u == std::string::npos || u == 0 || u + 1 >= code.size()) return false;
    int k = std::atoi(code.c_str()), t = std::atoi(code.c_str() + u + 1);
    if (k < 0 || k >= GEM_KIND_N || t < 1 || t > GEM_TIER_N) return false;
    kind = k; tier = t;
    return true;
}
std::string gem_name(const std::string& code) {
    int k = 0, t = 0;
    if (!gem_parse(code, k, t)) return "?";
    std::string tn = GEM_TIER_NAME[t - 1];
    return (tn.empty() ? "" : tn + " ") + GEM_KINDS[k].name;
}
const char* gem_stat(const std::string& code) {
    int k = 0, t = 0;
    return gem_parse(code, k, t) ? GEM_KINDS[k].stat : "";
}
int gem_value(const std::string& code) {
    int k = 0, t = 0;
    return gem_parse(code, k, t) ? GEM_KINDS[k].vals[t - 1] : 0;
}
std::string gem_text(const std::string& code) {
    int k = 0, t = 0;
    if (!gem_parse(code, k, t)) return "";
    return fmt_val(GEM_KINDS[k].fmt, GEM_KINDS[k].vals[t - 1]);
}
int gem_socket_max(int tier) { return SOCKET_MAX[std::clamp(tier, 0, RARITY_N - 1)]; }
std::vector<std::string> gem_roll_sockets(int tier, Rng& rng) {
    int t = std::clamp(tier, 0, RARITY_N - 1);
    std::vector<std::string> out;
    for (int i = 0; i < SOCKET_MAX[t]; i++) {
        if (rng.randf() < SOCKET_ODDS[t]) out.push_back("");
        else break;
    }
    return out;
}
int gem_fuse_cost(int tier, int fl) { return (int)std::lround(40.0 * tier * tier * (1.0 + (double)fl / 15.0)); }
int gem_drill_cost(const Gear& g, int fl) {
    return (int)std::lround((60.0 + (double)std::max(1, g.v) * 6.0) * std::pow(2.5, (double)g.so.size()) * (1.0 + (double)fl / 40.0));
}
int gem_unsocket_cost(const std::string& code, int fl) {
    int k = 0, t = 1; gem_parse(code, k, t);
    return (int)std::lround(15.0 * t * (1.0 + (double)fl / 20.0));
}
int gem_item_bonus(const Gear& g, const std::string& stat) {
    int sum = 0;
    for (const std::string& s : g.so)
        if (!s.empty() && stat == gem_stat(s)) sum += gem_value(s);
    return sum;
}

// --- Aspects ---
const AspectDef* asp_def(const std::string& key) {
    for (const AspectDef& a : ASPECTS) if (key == a.key) return &a;
    return nullptr;
}
int asp_value(const std::string& key, int tier) {
    const AspectDef* a = asp_def(key);
    if (!a || tier < 4) return 0;
    return a->vals[std::clamp(tier - 4, 0, 3)];
}
std::string asp_text(const std::string& key, int tier) {
    const AspectDef* a = asp_def(key);
    return a ? fmt_val(a->fmt, asp_value(key, tier)) : "";
}
std::string asp_roll(int tier, Rng& rng) {
    if (tier < 4) return "";
    if (rng.randf() >= ASP_CHANCE[std::clamp(tier - 4, 0, 3)]) return "";
    return ASPECTS[rng.below(ASP_N)].key;
}
int asp_extract_cost(int tier, int fl) { return (int)((300.0 + fl * 12.0) * (1.0 + 0.5 * std::max(0, tier - 4))); }
int asp_imprint_cost(int tier, int fl) { return (int)((500.0 + fl * 25.0) * (1.0 + 0.6 * std::max(0, tier - 4))); }

// --- Sets ---
const SetDef* set_def(const std::string& key) {
    for (const SetDef& s : SETS) if (key == s.key) return &s;
    return nullptr;
}
std::string set_roll(int tier, int fl, Rng& rng) {
    if (fl < 15 || tier < 0 || tier >= RARITY_N) return "";
    if (rng.randf() >= SET_CHANCE[tier]) return "";
    return SETS[rng.below(SET_N)].key;
}
int set_attune_cost(int tier, int fl) { return (int)((400.0 + fl * 25.0) * (1.0 + 0.6 * std::max(0, tier - 3))); }

// --- Forge math ---
int forge_upgrade_cost(const Gear& g) {
    float rar = 1.0f + (float)g.tier * 0.5f;
    int base = g.v0 > 0 ? g.v0 : g.v;
    return (int)((15.0f + (float)base * rar) * (1.0f + 0.5f * (float)g.up));
}
int forge_upgraded_value(const Gear& g, int up) {
    int base = g.v0 > 0 ? g.v0 : g.v;
    return std::max(base + up, (int)std::lround((float)base * (1.0f + 0.06f * (float)up)));
}
int forge_reforge_cost(const Gear& g) {
    int base = g.v0 > 0 ? g.v0 : g.v;
    return (int)(40.0f + (float)base * 2.0f * (1.0f + (float)g.tier * 0.5f));
}

// --- World methods ---
Gear* World::item_at(int idx) {
    if (idx >= 100 && idx < 100 + SLOT_N) return &hero.gear[(size_t)(idx - 100)];
    if (idx >= 0 && idx < (int)hero.inv.size()) return &hero.inv[(size_t)idx];
    return nullptr;
}

bool World::pay_gold(int cost) {
    if (hero.gold < cost) { log_line = "Not enough gold, " + std::to_string(cost) + "G needed"; return false; }
    hero.gold -= cost;
    return true;
}

void World::roll_one_mod(Gear& g) {
    int mk = rng.below(MOD_N);
    int mv = (mk == M_THORNS) ? (1 + g.tier + floor_num / 8) : (3 + rng.below(4) + g.tier * 2 + floor_num / 15);
    g.mods[(size_t)mk] += mv;
}

bool World::upgrade_item(int idx) {
    Gear* g = item_at(idx);
    if (!g || g->v <= 0 || g->up >= UP_MAX) return false;
    if (!pay_gold(forge_upgrade_cost(*g))) return false;
    if (g->v0 <= 0) g->v0 = g->v;
    g->up++;
    g->v = forge_upgraded_value(*g, g->up);
    if (g->up == 5 || g->up == UP_MAX) roll_one_mod(*g);
    spawn_float(hero.x, hero.y - 0.5f, "+" + std::to_string(g->up), 1);
    log_line = g->name + " upgraded to +" + std::to_string(g->up);
    return true;
}

bool World::reforge_item(int idx) {
    Gear* g = item_at(idx);
    if (!g || g->v <= 0) return false;
    int cnt = MOD_COUNT[std::clamp(g->tier, 0, RARITY_N - 1)] + (g->up >= 5) + (g->up >= UP_MAX);
    if (cnt <= 0 || !pay_gold(forge_reforge_cost(*g))) return false;
    g->mods.fill(0);
    for (int i = 0; i < cnt; i++) roll_one_mod(*g);
    spawn_float(hero.x, hero.y - 0.5f, "REFORGED", 1);
    log_line = g->name + " reforged";
    return true;
}

bool World::infuse_void(int idx, int ess) {
    Gear* g = item_at(idx);
    if (!g || g->tier != 6 || ess < 0 || ess >= VOID_LORDS_N) return false; // Ancient -> Void
    if (hero.ve[(size_t)ess] < VOID_INFUSE_COST) return false;
    hero.ve[(size_t)ess] -= VOID_INFUSE_COST;
    g->tier = VOID_T;
    int base = g->v0 > 0 ? g->v0 : g->v;
    g->v0 = (int)std::lround((float)base * 1.25f);
    g->v = forge_upgraded_value(*g, g->up);
    // Void Lord bonus mod: 0 ls, 1 crit, 2 xp, 3 thorns, 4 gold, 5 spd
    const int mks[VOID_LORDS_N] = {M_LS, M_CRIT, M_XP, M_THORNS, M_GOLD, M_SPD};
    g->mods[(size_t)mks[ess]] += (mks[ess] == M_THORNS) ? (12 + floor_num / 4) : 10;
    g->name = "Void " + g->name;
    spawn_float(hero.x, hero.y - 0.6f, "VOID INFUSED!", 1);
    log_line = g->name + " infused with Void Essence";
    return true;
}

bool World::socket_gem(int idx, const std::string& code) {
    Gear* g = item_at(idx);
    int k = 0, t = 0;
    if (!g || !gem_parse(code, k, t)) return false;
    auto it = hero.gems.find(code);
    if (it == hero.gems.end() || it->second <= 0) return false;
    for (std::string& s : g->so) {
        if (s.empty()) {
            s = code;
            if (--it->second <= 0) hero.gems.erase(it);
            int filled = 0;
            for (const std::string& x : g->so) if (!x.empty()) filled++;
            stat_max("full_so", filled);
            log_line = "Socketed " + gem_name(code) + " into " + g->name;
            return true;
        }
    }
    return false;
}

bool World::unsocket_gem(int idx, int sock) {
    Gear* g = item_at(idx);
    if (!g || sock < 0 || sock >= (int)g->so.size() || g->so[(size_t)sock].empty()) return false;
    std::string code = g->so[(size_t)sock];
    if (!pay_gold(gem_unsocket_cost(code, floor_num))) return false;
    g->so[(size_t)sock].clear();
    hero.gems[code]++;
    log_line = "Removed " + gem_name(code);
    return true;
}

bool World::drill_socket(int idx) {
    Gear* g = item_at(idx);
    if (!g || g->v <= 0 || (int)g->so.size() >= gem_socket_max(g->tier)) return false;
    if (!pay_gold(gem_drill_cost(*g, floor_num))) return false;
    g->so.push_back("");
    log_line = "Drilled a socket in " + g->name;
    return true;
}

bool World::fuse_gems(const std::string& code) {
    int k = 0, t = 0;
    if (!gem_parse(code, k, t) || t >= GEM_TIER_N) return false;
    auto it = hero.gems.find(code);
    if (it == hero.gems.end() || it->second < 3) return false;
    if (!pay_gold(gem_fuse_cost(t, floor_num))) return false;
    it->second -= 3;
    if (it->second <= 0) hero.gems.erase(it);
    std::string next = gem_code(k, t + 1);
    hero.gems[next]++;
    stat_max("gem_tier", t + 1);
    log_line = "Fused " + gem_name(next);
    return true;
}

bool World::extract_aspect(int bag_idx) {
    if (bag_idx < 0 || bag_idx >= (int)hero.inv.size()) return false;
    Gear& g = hero.inv[(size_t)bag_idx];
    const AspectDef* ad = asp_def(g.asp);
    if (g.lk || !ad) return false;
    if (!pay_gold(asp_extract_cost(g.tier, floor_num))) return false;
    std::string key = g.asp;
    if (std::find(hero.aspb.begin(), hero.aspb.end(), key) == hero.aspb.end()) hero.aspb.push_back(key);
    hero.inv.erase(hero.inv.begin() + (ptrdiff_t)bag_idx);
    log_line = "Extracted " + std::string(ad->name);
    return true;
}

bool World::imprint_aspect(int idx, const std::string& key) {
    Gear* g = item_at(idx);
    const AspectDef* ad = asp_def(key);
    if (!g || g->v <= 0 || g->tier < 4 || !ad) return false;
    if (std::find(hero.aspb.begin(), hero.aspb.end(), key) == hero.aspb.end()) return false;
    if (!pay_gold(asp_imprint_cost(g->tier, floor_num))) return false;
    g->asp = key;
    log_line = "Imprinted " + std::string(ad->name) + " on " + g->name;
    return true;
}

void World::learn_set(const Gear& g) {
    if (g.set_k.empty() || !set_def(g.set_k)) return;
    if (std::find(hero.setb.begin(), hero.setb.end(), g.set_k) == hero.setb.end()) hero.setb.push_back(g.set_k);
}

int World::set_worn(const std::string& key) const {
    int n = 0;
    for (const Gear& g : hero.gear) if (g.set_k == key) n++;
    return n;
}

bool World::attune_set(int idx, const std::string& key) {
    Gear* g = item_at(idx);
    const SetDef* sd = set_def(key);
    if (!g || g->v <= 0 || g->tier < 3 || !sd) return false;
    if (std::find(hero.setb.begin(), hero.setb.end(), key) == hero.setb.end()) return false;
    if (!pay_gold(set_attune_cost(g->tier, floor_num))) return false;
    g->set_k = key;
    log_line = "Attuned " + g->name + " to " + sd->name;
    return true;
}

int World::gear_extra_mod(const std::string& stat) const {
    int sum = 0;
    for (const Gear& g : hero.gear) sum += gem_item_bonus(g, stat);
    for (const SetDef& s : SETS) {
        int n = set_worn(s.key);
        if (n >= 2) {
            if (stat == s.m1) sum += s.v1;
            if (s.v2 > 0 && stat == s.m2) sum += s.v2;
        }
        if (n >= 6) {
            if (stat == "dmg") sum += 25;
            else if (stat == "dr") sum += 10;
        }
    }
    return sum;
}

int World::asp(const std::string& key) const {
    int sum = 0;
    for (const Gear& g : hero.gear)
        if (g.asp == key) sum += asp_value(key, g.tier);
    for (const SetDef& s : SETS)
        if (key == s.aspect && set_worn(s.key) >= 4) sum += asp_value(key, 5); // 4pc = Mythic strength
    return sum;
}

void World::try_gem_drop(Source src) {
    float odds = 0.006f;
    if (src == Source::Elite) odds = 0.03f;
    else if (src == Source::Chest) odds = 0.10f;
    else if (src == Source::Vault) odds = 0.30f;
    else if (src == Source::Boss) odds = 0.45f;
    else if (src == Source::Ancient) odds = 0.80f;
    else if (src == Source::Prize) odds = 0.25f;
    odds *= (biome_idx() == VOID_BIOME ? 3.0f : biome_idx() == HELL_BIOME ? 2.0f : 1.0f) * (1.0f + (et.drop + (float)gear_extra_mod("luck")) / 100.0f);
    if (event.k == "moon") odds *= 2.0f;
    odds *= (1.0f + (float)asp("jeweler") / 100.0f) * pact_drop_mult() * curse_drop_mult();
    if (rng.randf() >= odds) return;
    int bi = biome_idx();
    int kind = (bi >= 0 && bi < GEM_KIND_N) ? bi : rng.below(GEM_KIND_N);
    int tier = 1;
    float up = std::clamp((float)(floor_num - 20) / 100.0f, 0.0f, 0.7f) +
               ((src == Source::Boss || src == Source::Ancient || src == Source::Vault) ? 0.25f : 0.0f);
    while (tier < 3 && rng.randf() < up) { tier++; up *= 0.5f; }
    std::string c = gem_code(kind, tier);
    hero.gems[c]++;
    stat_add("gems", 1);
    stat_max("gem_tier", tier);
    spawn_float(hero.x, hero.y - 0.6f, "+1 " + gem_name(c), 4);
}
