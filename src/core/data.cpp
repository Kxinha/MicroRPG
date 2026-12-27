// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later

#include "data.h"

#include <algorithm>

namespace {
const ClassDef CLASSES[] = {
    {"Warrior",  24, 100, 4, 2, 3.5f, 0.10f, 0.05f, 5, false, "Whirlwind", 20},
    {"Rogue",    16, 100, 4, 0, 4.3f, 0.28f, 0.10f, 6, false, "Shadowstep", 20},
    {"Mage",     14,  32, 3, 0, 3.6f, 0.15f, 0.00f, 6, true, "Arcane Nova", 8},
    {"Paladin",  22,  18, 3, 2, 3.4f, 0.10f, 0.08f, 5, false, "Holy Aegis", 7},
    {"Ranger",   18, 100, 4, 1, 4.1f, 0.22f, 0.05f, 7, true, "Volley", 20},
    {"Shaman",   18,  20, 3, 1, 3.7f, 0.12f, 0.04f, 6, true, "Spirit Totem", 7},
    {"Summoner", 15,  22, 3, 0, 3.7f, 0.10f, 0.03f, 6, true, "Raise Skeleton", 12},
    {"Cleric",   17,  26, 3, 1, 3.7f, 0.08f, 0.00f, 6, true, "Mass Heal", 7},
};

// port: world.gd WEAPONS, all of them
const WeaponDef WEAPONS[] = {
    {"Sword", 0.42f, 0.85f, 1.05f, 1.00f, false, 0.00f, 0.0f, 0.0f},
    {"Axe", 0.60f, 0.80f, 1.45f, 1.35f, false, 0.00f, 0.0f, 0.0f},
    {"Spear", 0.52f, 1.65f, 0.85f, 1.12f, false, 0.03f, 0.0f, 0.0f},
    {"Dagger", 0.26f, 0.70f, 0.85f, 0.70f, false, 0.12f, 0.0f, 0.0f},
    {"Hammer", 0.75f, 0.85f, 1.30f, 1.65f, false, 0.00f, 0.0f, 0.0f},
    {"Bow", 0.45f, 0.0f, 0.0f, 1.00f, true, 0.04f, 7.5f, 1.3f},
    {"Staff", 0.55f, 0.0f, 0.0f, 1.25f, true, 0.00f, 5.5f, 1.3f},
    {"Crossbow", 0.85f, 0.0f, 0.0f, 1.75f, true, 0.06f, 10.0f, 1.1f},
    {"Greatsword", 0.68f, 0.95f, 1.50f, 1.55f, false, 0.02f, 0.0f, 0.0f},
    {"Katana", 0.34f, 0.85f, 0.95f, 0.85f, false, 0.15f, 0.0f, 0.0f},
    {"Wand", 0.32f, 0.0f, 0.0f, 0.75f, true, 0.05f, 8.0f, 1.1f},
    {"Flail", 0.62f, 0.90f, 1.40f, 1.40f, false, 0.00f, 0.0f, 0.0f},
    {"Longbow", 0.60f, 0.0f, 0.0f, 1.35f, true, 0.08f, 9.5f, 1.5f},
    {"Club", 0.55f, 0.85f, 1.20f, 1.25f, false, 0.00f, 0.0f, 0.0f},
    {"Scythe", 0.58f, 1.20f, 1.35f, 1.20f, false, 0.02f, 0.0f, 0.0f},
    {"Scepter", 0.50f, 0.0f, 0.0f, 1.10f, true, 0.00f, 6.0f, 1.3f},
    {"Battleaxe", 0.74f, 0.95f, 1.55f, 1.62f, false, 0.00f, 0.0f, 0.0f},
    {"Maul", 0.98f, 0.95f, 1.45f, 2.15f, false, 0.00f, 0.0f, 0.0f},
    {"Poleaxe", 0.80f, 1.50f, 1.20f, 1.62f, false, 0.02f, 0.0f, 0.0f},
    {"Halberd", 0.84f, 1.80f, 1.10f, 1.62f, false, 0.02f, 0.0f, 0.0f},
    {"Mace", 0.56f, 0.85f, 1.15f, 1.30f, false, 0.00f, 0.0f, 0.0f},
    {"Knuckles", 0.22f, 0.55f, 0.75f, 0.56f, false, 0.06f, 0.0f, 0.0f},
    {"Shortsword", 0.32f, 0.72f, 0.92f, 0.80f, false, 0.06f, 0.0f, 0.0f},
    {"Throwing", 0.30f, 0.0f, 0.0f, 0.66f, true, 0.08f, 9.0f, 0.9f},
};

const EnemyDef ENEMIES[] = {
    {'S', "Slime",           6,  1, 1.4f, Ai::Chase,   false},
    {'G', "Goblin",          5,  1, 2.3f, Ai::Flank,   false},
    {'O', "Orc Brute",       12, 3, 1.3f, Ai::Charger, true},
    {'A', "Skeleton Archer", 5,  2, 1.7f, Ai::Kiter,   false},
    {'W', "Dark Mage",       6,  3, 1.5f, Ai::Kiter,   false},
    {'K', "Shadow Assassin", 7,  3, 2.6f, Ai::Ambush,  false},
    {'H', "Necromancer",     9,  2, 1.4f, Ai::Necro,   false},
    {'V', "Vampire",         10, 3, 2.2f, Ai::Vamp,    false},
    {'R', "Wraith",          7,  2, 1.5f, Ai::Phase,   false},
    {'T', "Stone Golem",     18, 4, 1.0f, Ai::Tank,    false},
    {'L', "Lich",            14, 4, 1.5f, Ai::Lich,    false},
    {'D', "Demon",           18, 5, 2.0f, Ai::Boss,    false},
    {'X', "Frost Wyrm",      22, 5, 1.6f, Ai::Kiter,   false},
    {'Z', "Void Stalker",    16, 6, 2.8f, Ai::Ambush,  false},
    {'E', "Ember Imp",       4,  4, 3.0f, Ai::Bomber,  false},
    {'J', "Splitter Jelly",  10, 2, 1.3f, Ai::Chase,   false},
    {'N', "Shield Knight",   14, 3, 1.6f, Ai::Shield,  false},
    {'F', "Hellhound",       12, 5, 3.0f, Ai::Flank,   false},
    {'U', "Tormentor",       12, 6, 1.7f, Ai::Kiter,   false},
    {'Y', "Hell Knight",     22, 6, 1.7f, Ai::Shield,  false},
    {'B', "Dungeon Boss",    26, 4, 1.8f, Ai::Boss,    false},
    // Deep creatures (deep.gd DEFS, floor 61+)
    {'a', "Dread Eye",        8, 4, 1.5f, Ai::Kiter,   false},
    {'c', "Plague Hulk",     20, 4, 1.2f, Ai::Chase,   false},
    {'d', "Banshee",          9, 4, 1.9f, Ai::Phase,   false},
    {'e', "Storm Elemental", 10, 5, 2.0f, Ai::Kiter,   false},
    {'f', "Blood Priest",     9, 3, 1.7f, Ai::Kiter,   false},
    {'g', "Dread Centaur",   14, 5, 2.3f, Ai::Charger, false},
    {'h', "Rift Stalker",    12, 6, 2.6f, Ai::Chase,   false},
    {'i', "Hydra",           26, 5, 1.5f, Ai::Chase,   true},
    {'j', "Juggernaut",      30, 6, 1.4f, Ai::Tank,    true},
    {'l', "Elder Dragon",    30, 6, 1.7f, Ai::Chase,   true},
    {'m', "Undying Knight",  22, 6, 2.0f, Ai::Shield,  false},
    {'n', "Fallen Seraph",   18, 6, 2.2f, Ai::Kiter,   false},
    {'o', "Devourer",        30, 7, 1.5f, Ai::Tank,    true},
    {'p', "Time Warden",     20, 6, 2.0f, Ai::Kiter,   false},
    {'q', "Star Spawn",      26, 7, 1.8f, Ai::Chase,   true},
    {'r', "World Ender",     40, 8, 2.0f, Ai::Charger, true},
    // Void creatures & servants (voidrealm.gd DEFS)
    {'b', "Wretched Star",    9, 5, 1.8f, Ai::Kiter,   false},
    {'k', "Starcursed Mass", 20, 4, 1.3f, Ai::Chase,   false},
    {'s', "Lurking Horror",  11, 6, 2.7f, Ai::Ambush,  false},
    {'t', "Apocalypse Crab", 18, 6, 2.2f, Ai::Charger, false},
    {'u', "Ancient Zyme",    10, 5, 1.5f, Ai::Kiter,   false},
    {'v', "The Watching Mass",24,5, 1.1f, Ai::Tank,    true},
    {'w', "Macabre Mass",    14, 5, 2.6f, Ai::Chase,   false},
    {'x', "The Unborn",      12, 6, 1.8f, Ai::Phase,   false},
    {'y', "Hollow Thrall",   12, 6, 2.4f, Ai::Flank,   false},
    {'z', "The Unmade",      14, 6, 2.0f, Ai::Phase,   false},
    {'C', "Singing Mouth",   10, 5, 1.7f, Ai::Kiter,   false},
    {'I', "Starving Star",    9, 7, 3.0f, Ai::Bomber,  false},
    {'M', "Upside-down Pilgrim",16,6,1.6f,Ai::Shield,  false},
    {'P', "Static Child",     9, 6, 2.8f, Ai::Flank,   false},
};

const BiomeDef BIOMES[] = {
    {"Damp Crypt",       "AS",  "",      0.35f},
    {"Goblin Warren",    "GGO", "",      0.30f},
    {"Drowned Mire",     "SJR", "ACID",  0.45f},
    {"Sunken Tomb",      "ANH", "TAR",   0.40f},
    {"Frozen Catacombs", "XR",  "FROST", 0.30f},
    {"Crystal Caverns",  "TKW", "ACID",  0.40f},
    {"Obsidian Vault",   "NTK", "LAVA",  0.45f},
    {"Volcanic Core",    "EDO", "LAVA",  0.35f},
    {"Flesh Pits",       "VJD", "ACID",  0.50f},
    {"Abyssal Depths",   "ZLR", "VOID",  0.60f},
    {"Infernal Rift",    "FUYDE", "LAVA", 0.0f},
    {"The Void",         "ZRLK", "VOID", 1.0f},
};

const BossDef BOSSES[] = { // port: BOSS_KINDS (the Deep and Void lords come with those floors)
    {"Bone Tyrant", 'A', "summon", "rain"},           {"Goblin Warlord", 'G', "charge", "line"},
    {"Rot Mother", 'J', "summon", "meteor"},          {"Buried King", 'N', "spiral", "cross"},
    {"Frost Matriarch", 'R', "nova", "ring"},         {"Prism Widow", 'K', "blink", "ring"},
    {"Obsidian Colossus", 'T', "shock", "slam"},      {"Magma Lord", 'W', "spiral", "meteor"},
    {"Flesh Titan", 'V', "charge", "slam"},           {"Abyss Herald", 'Z', "blink", "cross"},
    {"Gatekeeper of Hell", 'F', "spiral", "meteor"},  {"Archdemon Malgoroth", 'Y', "inferno", "slam"},
    // the elders take turns on floors 195, 295, 395... (deep.gd)
    {"Ysgarth the World Serpent", 'i', "coils", "wave"}, {"Mother of Eyes", 'a', "gaze", "cross"},
    {"Kharvath, Storm King", 'e', "storm", "rain"},      {"The Last Star", 'n', "gravity", "wave"},
    // the Void (VOID_WARDEN, VOID_LORD), voidrealm.gd LORDS
    {"Warden of Nothing", 'y', "hollow", "cross"},       {"Nhal'Zeth the Unmaker", 'z', "unmake", "wave"},
    {"The Choir Without Throats", 'C', "choir", "ring"}, {"Gnaw, Eater of Stars", 'I', "devour", "meteor"},
    {"The Inverted Saint", 'M', "invert", "slam"},       {"Mother of Static", 'P', "static", "rain"},
};
} // namespace

const ClassDef* class_def(std::string_view name) {
    for (const auto& c : CLASSES) if (c.name == name) return &c;
    return nullptr;
}
const WeaponDef* weapon_def(std::string_view name) {
    for (const auto& w : WEAPONS) if (w.name == name) return &w;
    return nullptr;
}
const EnemyDef* enemy_def(char k) {
    for (const auto& e : ENEMIES) if (e.k == k) return &e;
    return nullptr;
}
const BiomeDef& biome_def(int idx) { return BIOMES[idx]; }
static_assert(sizeof(BOSSES) / sizeof(BOSSES[0]) == BOSS_KINDS_N);
const BossDef& boss_def(int idx) { return BOSSES[std::clamp(idx, 0, BOSS_KINDS_N - 1)]; }
int biome_count() { return (int)(sizeof(BIOMES) / sizeof(BIOMES[0])); }
int class_count() { return (int)(sizeof(CLASSES) / sizeof(CLASSES[0])); }
const ClassDef& class_at(int i) { return CLASSES[i]; }
