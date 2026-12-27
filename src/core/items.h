/* Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE. */
/* SPDX-License-Identifier: GPL-3.0-or-later */

// Gear: rarities, kinds, slots, names, powers and drop odds. Port of the Godot items.gd (data and
// pure functions, no state). The names and powers tables live in items_data.cpp, generated from items.gd.
#pragma once
#include <array>
#include <string>
#include <string_view>
#include <vector>

constexpr int RARITY_N = 8;
constexpr int VOID_T = 7;          // the Void rarity never drops by luck
constexpr int SLOT_N = 8;
constexpr int MOD_N = 6;
constexpr std::string_view RARITIES[RARITY_N] = {"Common", "Uncommon", "Rare", "Epic", "Legendary", "Mythic", "Ancient", "Void"};
// order of the slots a hero wears
enum Slot { WEAPON, ARMOR, HEAD, OFF, RING, NECK, BACK, FEET };
constexpr std::string_view SLOT_KEYS[SLOT_N] = {"weapon", "armor", "head", "off", "ring", "neck", "back", "feet"};
constexpr std::string_view SLOT_NAMES[SLOT_N] = {"Weapon", "Armor", "Head", "Off hand", "Ring", "Neck", "Back", "Feet"};
// bonus mods rolled on Rare+ gear (percent, thorns is flat)
enum Mod { M_CRIT, M_LS, M_GOLD, M_XP, M_SPD, M_THORNS };
constexpr std::string_view MOD_KEYS[MOD_N] = {"crit", "ls", "gold", "xp", "spd", "thorns"};
constexpr int MOD_COUNT[RARITY_N] = {0, 0, 1, 1, 2, 2, 3, 4};

struct Gear {
    int slot = WEAPON;
    std::string kind;              // "Sword", "armor", "Helm"...; "" = empty slot
    int tier = 0;                  // index in RARITIES
    int v = 0;                     // strength; 0 = starter rags or empty
    int up = 0, v0 = 0;            // forge upgrade level (0..10) and base strength before upgrades
    std::array<int, MOD_N> mods{};
    std::vector<std::string> so;   // sockets ("" = empty, "k_t" = gem code)
    std::string asp;               // Legendary+ aspect key (aspects.gd)
    std::string set_k;             // Epic+ set key (sets.gd)
    std::string rs;                // armor/head resistance: "p" physical, "m" magic, "b" balanced (foes.gd)
    std::vector<std::string> sps;  // Staff/Wand/Scepter 3 school spells (magic.gd)
    std::string name = "Empty";
    bool lk = false;               // locked: never sold, never replaced by a drop
    bool empty() const { return v == 0 && kind.empty(); }
};

struct KindNames { std::string_view kind; std::string_view names[RARITY_N]; };
struct PowerDef { std::string_view kind; std::string_view name; std::string_view text; int vals[5]; int n; };
namespace items_data {
extern const KindNames NAMES[];
extern const PowerDef POWERS[];
extern const int NAMES_N, POWERS_N;
} // namespace items_data

enum class Source { Enemy, Elite, Chest, Vault, Prize, Boss, Ancient };

namespace items {
int slot_of(std::string_view kind);               // SLOT_OF, weapons by default
std::string_view stat_of(std::string_view kind);  // STAT: "def", "atk", "crit", "xp", "gold", "mana", "spd" or ""
std::string_view kind_name(std::string_view kind);
bool is_open(std::string_view kind);
bool favors(std::string_view kind, std::string_view cls);
bool can_use(std::string_view kind, std::string_view cls);
std::vector<std::string_view> kinds_for(int slot, std::string_view cls); // cls "" = all
std::vector<std::string_view> open_kinds(int slot);
std::vector<std::string_view> class_weapons(std::string_view cls);
std::string_view base_name(std::string_view kind, int tier);
const PowerDef* power_def(std::string_view kind);
int first_power(std::string_view kind);
int power(std::string_view kind, int tier);       // 0 when that rarity has none
// chance of each rarity once something drops; cursed = the Cursed floor, hell and void_ = those biomes
std::array<float, RARITY_N> odds(Source s, int fl, float extra = 1.0f, bool cursed = false, bool hell = false, bool void_ = false);
float drop_chance(Source s, bool cursed = false, bool hell = false, bool void_ = false);
int pick(const std::array<float, RARITY_N>& list, float roll);
int base_value(int fl, int tier);
float slot_scale(int slot);
int slot_weight(int slot);
float score(const Gear& g);                        // item_score
int sell_value(const Gear& g);
int icon_row(std::string_view kind);              // row in assets/items.png (column = rarity)
// port: KINDS and GROUPS, the 42 kinds in the order the catalog shows them, in 5 groups
constexpr int CAT_KIND_N = 42, CAT_GROUP_N = 5;
extern const std::string_view CAT_KINDS[CAT_KIND_N];
struct CatGroup { const char* name; int from, to; };
extern const CatGroup CAT_GROUPS[CAT_GROUP_N];
int cat_group_of(int idx);
std::string users_text(std::string_view kind);    // "Ranger", "Every class, found most by Warrior, Paladin"
std::string_view stat_text(std::string_view stat); // STAT_TEXT, what the strength of a non weapon does
const char* source_name(Source s);                 // SOURCES name
constexpr int MISC_ROW = 34;                       // potion, gold, chest
} // namespace items
