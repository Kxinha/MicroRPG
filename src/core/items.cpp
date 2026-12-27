// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// port of the Godot items.gd functions and small tables (the big ones are in items_data.cpp)
#include "items.h"
#include <cmath>

namespace {
struct KV { std::string_view k, v; };
const KV SLOT_OF[] = {{"armor", "armor"}, {"Leather", "armor"}, {"Robe", "armor"}, {"Helm", "head"}, {"Hood", "head"}, {"Hat", "head"},
                      {"Boots", "feet"}, {"Cloak", "back"}, {"ring", "ring"}, {"Amulet", "neck"}, {"Talisman", "neck"},
                      {"Shield", "off"}, {"Buckler", "off"}, {"Quiver", "off"}, {"Tome", "off"}, {"Fetish", "off"},
                      {"Phylactery", "off"}, {"Relic", "off"}};
const KV STAT[] = {{"armor", "def"}, {"Leather", "def"}, {"Robe", "def"}, {"Helm", "def"}, {"Hood", "def"}, {"Hat", "def"},
                   {"Shield", "def"}, {"Buckler", "def"}, {"Fetish", "def"}, {"Quiver", "atk"}, {"Tome", "atk"},
                   {"Phylactery", "atk"}, {"Relic", "atk"}, {"ring", "crit"}, {"Amulet", "xp"}, {"Talisman", "gold"},
                   {"Cloak", "mana"}, {"Boots", "spd"}};
const KV KIND_NAME[] = {{"armor", "Plate"}, {"ring", "Ring"}, {"Club", "War Club"}, {"Fetish", "Spirit Rune"}, {"Relic", "Holy Relic"},
                        {"Sword", "Longsword"}, {"Bow", "Light Bow"}, {"Greatsword", "Claymore"}, {"Battleaxe", "Battle Axe"},
                        {"Shortsword", "Short Sword"}, {"Throwing", "Throwing Knives"}};
// USERS: who finds a kind (every class when missing)
const KV USERS[] = {
    {"Sword", "Warrior Rogue Paladin"}, {"Axe", "Warrior Paladin"}, {"Spear", "Warrior Rogue Ranger Shaman Summoner"},
    {"Dagger", "Rogue Summoner"}, {"Hammer", "Warrior Paladin Shaman Cleric"}, {"Bow", "Ranger"}, {"Crossbow", "Ranger"},
    {"Staff", "Mage Shaman Summoner Cleric"}, {"Greatsword", "Warrior"}, {"Katana", "Rogue"}, {"Wand", "Mage"}, {"Flail", "Paladin"},
    {"Longbow", "Ranger"}, {"Club", "Shaman"}, {"Scythe", "Summoner"}, {"Scepter", "Cleric"},
    {"armor", "Warrior Paladin"}, {"Leather", "Rogue Ranger Shaman"}, {"Robe", "Mage Summoner Cleric"},
    {"Helm", "Warrior Paladin"}, {"Hood", "Rogue Ranger Shaman"}, {"Hat", "Mage Summoner Cleric"},
    {"Shield", "Warrior Paladin"}, {"Buckler", "Rogue"}, {"Quiver", "Ranger"}, {"Tome", "Mage"}, {"Fetish", "Shaman"},
    {"Phylactery", "Summoner"}, {"Relic", "Cleric"}, {"Battleaxe", "Warrior"}, {"Maul", "Warrior Paladin"},
    {"Poleaxe", "Warrior Paladin"}, {"Halberd", "Warrior"}, {"Mace", "Paladin Shaman Cleric"}, {"Knuckles", "Rogue Shaman"},
    {"Shortsword", "Rogue Ranger"}, {"Throwing", "Rogue Ranger"}};
// world.gd CLASS_WEAPONS, the first one is the starter
const KV CLASS_WEAPONS[] = {
    {"Warrior", "Sword Axe Hammer Spear Greatsword Battleaxe Maul Poleaxe Halberd"},
    {"Rogue", "Dagger Sword Spear Katana Shortsword Knuckles Throwing"},
    {"Mage", "Staff Wand"},
    {"Paladin", "Hammer Sword Axe Flail Mace Maul Poleaxe"},
    {"Ranger", "Bow Crossbow Spear Longbow Shortsword Throwing"},
    {"Shaman", "Staff Hammer Spear Club Mace Knuckles"},
    {"Summoner", "Staff Dagger Spear Scythe"},
    {"Cleric", "Staff Hammer Scepter Mace"}};
constexpr int FIRST_FLOOR[RARITY_N] = {1, 1, 1, 3, 10, 25, 45, 51};
constexpr float WEIGHT[RARITY_N] = {1000.0f, 320.0f, 60.0f, 9.0f, 1.8f, 0.3f, 0.05f, 0.0f};
struct SourceDef { float chance, luck; int min; };
constexpr SourceDef SOURCES[] = {{0.025f, 1.0f, 0}, {0.07f, 1.3f, 0}, {0.35f, 1.25f, 0}, {0.60f, 1.5f, 0},
                                 {1.0f, 1.7f, 1}, {1.0f, 2.0f, 1}, {1.0f, 2.4f, 2}};
constexpr float SLOT_SCALE[SLOT_N] = {1.0f, 1.0f, 0.5f, 0.5f, 1.0f, 0.6f, 0.6f, 0.3f};
constexpr int SLOT_WEIGHT[SLOT_N] = {3, 2, 1, 1, 1, 1, 1, 1};

std::string_view find(const KV* t, size_t n, std::string_view k, std::string_view def) {
    for (size_t i = 0; i < n; i++) if (t[i].k == k) return t[i].v;
    return def;
}
#define FIND(table, k, def) find(table, sizeof(table) / sizeof(table[0]), k, def)

bool word_in(std::string_view list, std::string_view w) {
    size_t p = 0;
    while (p <= list.size()) {
        size_t e = list.find(' ', p);
        if (e == std::string_view::npos) e = list.size();
        if (list.substr(p, e - p) == w) return true;
        p = e + 1;
    }
    return false;
}
std::vector<std::string_view> words(std::string_view list) {
    std::vector<std::string_view> out;
    size_t p = 0;
    while (p < list.size()) {
        size_t e = list.find(' ', p);
        if (e == std::string_view::npos) e = list.size();
        out.push_back(list.substr(p, e - p));
        p = e + 1;
    }
    return out;
}
} // namespace

namespace items {
int slot_of(std::string_view kind) {
    std::string_view s = FIND(SLOT_OF, kind, "weapon");
    for (int i = 0; i < SLOT_N; i++) if (SLOT_KEYS[i] == s) return i;
    return WEAPON;
}
std::string_view stat_of(std::string_view kind) { return FIND(STAT, kind, ""); }
std::string_view kind_name(std::string_view kind) { return FIND(KIND_NAME, kind, kind); }
bool is_open(std::string_view kind) {
    int s = slot_of(kind);
    return s == WEAPON || s == ARMOR || s == HEAD || kind == "Shield" || kind == "Buckler";
}
bool favors(std::string_view kind, std::string_view cls) {
    std::string_view u = FIND(USERS, kind, "");
    return u.empty() || word_in(u, cls);
}
bool can_use(std::string_view kind, std::string_view cls) { return favors(kind, cls) || is_open(kind); }

std::vector<std::string_view> kinds_for(int slot, std::string_view cls) {
    std::vector<std::string_view> out;
    for (int i = 0; i < items_data::NAMES_N; i++) {
        std::string_view k = items_data::NAMES[i].kind;
        if (slot_of(k) == slot && (cls.empty() || favors(k, cls))) out.push_back(k);
    }
    return out;
}
std::vector<std::string_view> open_kinds(int slot) {
    std::vector<std::string_view> out;
    for (int i = 0; i < items_data::NAMES_N; i++) {
        std::string_view k = items_data::NAMES[i].kind;
        if (slot_of(k) == slot && is_open(k)) out.push_back(k);
    }
    return out;
}
std::vector<std::string_view> class_weapons(std::string_view cls) {
    std::vector<std::string_view> w = words(FIND(CLASS_WEAPONS, cls, "Sword"));
    return w.empty() ? std::vector<std::string_view>{"Sword"} : w;
}
std::string_view base_name(std::string_view kind, int tier) {
    for (int i = 0; i < items_data::NAMES_N; i++)
        if (items_data::NAMES[i].kind == kind) return items_data::NAMES[i].names[tier];
    return kind;
}
const PowerDef* power_def(std::string_view kind) {
    for (int i = 0; i < items_data::POWERS_N; i++)
        if (items_data::POWERS[i].kind == kind) return &items_data::POWERS[i];
    return nullptr;
}
int first_power(std::string_view kind) {
    const PowerDef* p = power_def(kind);
    return p ? 7 - p->n : 99;
}
int power(std::string_view kind, int tier) {
    const PowerDef* p = power_def(kind);
    if (!p || tier < first_power(kind)) return 0;
    int v = p->vals[std::min(tier, 6) - first_power(kind)];
    return tier >= VOID_T ? (int)std::lround(v * 1.5) : v;
}
// port: odds, chance of each rarity once something drops there. Hell and the Void bring the best gear
constexpr float HELL_LUCK = 2.6f, HELL_DROPS = 3.0f, VOID_LUCK = 3.4f, VOID_DROPS = 4.0f;
std::array<float, RARITY_N> odds(Source s, int fl, float extra, bool cursed, bool hell, bool void_) {
    const SourceDef& d = SOURCES[(int)s];
    float luck = d.luck * (1.0f + 0.5f * std::min((float)fl, 100.0f) / 100.0f) * (cursed ? 1.25f : 1.0f) *
                 (void_ ? VOID_LUCK : hell ? HELL_LUCK : 1.0f) * extra;
    std::array<float, RARITY_N> out{};
    float total = 0;
    for (int i = 0; i < RARITY_N; i++) {
        bool open = i >= d.min && fl >= FIRST_FLOOR[i];
        out[(size_t)i] = open ? WEIGHT[i] * std::pow(luck, (float)i) : 0.0f;
        total += out[(size_t)i];
    }
    for (float& o : out) o /= total;
    return out;
}
float drop_chance(Source s, bool cursed, bool hell, bool void_) {
    return std::min(1.0f, SOURCES[(int)s].chance * (cursed ? 2.0f : 1.0f) * (void_ ? VOID_DROPS : hell ? HELL_DROPS : 1.0f));
}
int pick(const std::array<float, RARITY_N>& list, float roll) {
    for (int i = 0; i < RARITY_N; i++) {
        roll -= list[(size_t)i];
        if (roll < 0 && list[(size_t)i] > 0) return i;
    }
    for (int i = RARITY_N - 1; i >= 0; i--) if (list[(size_t)i] > 0) return i;
    return 0;
}
int base_value(int fl, int tier) { return std::max(1, (int)std::lround((1.0 + fl * 0.4) * (1.0 + tier * 0.65))); }
float slot_scale(int slot) { return SLOT_SCALE[slot]; }
int slot_weight(int slot) { return SLOT_WEIGHT[slot]; }
float score(const Gear& g) {
    float sc = (float)g.v;
    for (int m : g.mods) sc += (float)m * 0.25f;
    return sc;
}
int sell_value(const Gear& g) { return std::max(2, (int)std::lround((double)score(g) * 2.0 * (1.0 + g.tier * 0.5))); }
const std::string_view CAT_KINDS[CAT_KIND_N] = {
    "Sword", "Axe", "Spear", "Dagger", "Hammer", "Bow", "Crossbow", "Staff",
    "Greatsword", "Katana", "Wand", "Flail", "Longbow", "Club", "Scythe", "Scepter",
    "armor", "Leather", "Robe", "Helm", "Hood", "Hat", "Boots", "Cloak",
    "ring", "Amulet", "Talisman", "Shield", "Buckler", "Quiver", "Tome", "Fetish", "Phylactery", "Relic",
    "Battleaxe", "Maul", "Poleaxe", "Halberd", "Mace", "Knuckles", "Shortsword", "Throwing"};
const CatGroup CAT_GROUPS[CAT_GROUP_N] = {{"Weapons", 0, 8}, {"Class weapons", 8, 16}, {"Armor", 16, 24}, {"Jewels, off hand", 24, 34}, {"Arsenal", 34, 42}};
int cat_group_of(int idx) {
    for (int g = 0; g < CAT_GROUP_N; g++)
        if (idx < CAT_GROUPS[g].to) return g;
    return 0;
}
std::string users_text(std::string_view kind) {
    std::string_view u = FIND(USERS, kind, "");
    if (u.empty()) return "Every class";
    std::string list;
    for (std::string_view w : words(u)) list += (list.empty() ? "" : ", ") + std::string(w);
    return is_open(kind) ? "Every class, found most by " + list : list;
}
std::string_view stat_text(std::string_view stat) {
    static const KV TXT[] = {{"atk", "Its strength is added to your damage."}, {"def", "Its strength is added to your defense."},
                             {"crit", "Every point of strength is worth 1.5% crit."}, {"xp", "Every point is worth 1% more XP, up to 100%."},
                             {"gold", "Every point is worth 1% more gold, up to 100%."},
                             {"mana", "Every point is worth 2% faster mana, up to 300%. Fury classes gain 1% more fury, up to 100%."},
                             {"spd", "Every point is worth 1% speed, up to 35%."}};
    return FIND(TXT, stat, "");
}
const char* source_name(Source s) {
    static const char* const N[] = {"Enemy", "Elite", "Chest", "Hidden chest", "Goblin, mimic, trial", "Boss", "Boss of floor 25, 50..."};
    return N[(int)s];
}
int icon_row(std::string_view kind) {
    struct R { std::string_view k; int r; };
    static const R ROWS[] = {{"Sword", 0}, {"Axe", 1}, {"Spear", 2}, {"Dagger", 3}, {"Hammer", 4}, {"Bow", 5}, {"Crossbow", 6}, {"Staff", 7}, {"armor", 8}, {"ring", 9}, {"Leather", 10}, {"Robe", 11}, {"Helm", 12}, {"Hood", 13}, {"Hat", 14}, {"Boots", 15}, {"Amulet", 16}, {"Talisman", 17}, {"Greatsword", 18}, {"Katana", 19}, {"Wand", 20}, {"Flail", 21}, {"Longbow", 22}, {"Club", 23}, {"Scythe", 24}, {"Scepter", 25}, {"Buckler", 26}, {"Cloak", 27}, {"Tome", 28}, {"Shield", 29}, {"Quiver", 30}, {"Fetish", 31}, {"Phylactery", 32}, {"Relic", 33}, {"Battleaxe", 36}, {"Maul", 37}, {"Poleaxe", 38}, {"Halberd", 39}, {"Mace", 40}, {"Knuckles", 41}, {"Shortsword", 42}, {"Throwing", 43}};
    for (const R& r : ROWS) if (r.k == kind) return r.r;
    return 0;
}
} // namespace items
