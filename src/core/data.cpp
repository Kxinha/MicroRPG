#include "data.h"

namespace {
const ClassDef CLASSES[] = {
    {"Warrior",  24, 100, 4, 2, 3.5f, 0.10f, 0.05f, 5, false, "Sword"},
    {"Rogue",    16, 100, 4, 0, 4.3f, 0.28f, 0.10f, 6, false, "Dagger"},
    {"Mage",     14,  32, 3, 0, 3.6f, 0.15f, 0.00f, 6, true,  "Staff"},
    {"Paladin",  22,  18, 3, 2, 3.4f, 0.10f, 0.08f, 5, false, "Hammer"},
    {"Ranger",   18, 100, 4, 1, 4.1f, 0.22f, 0.05f, 7, true,  "Bow"},
    {"Shaman",   18,  20, 3, 1, 3.7f, 0.12f, 0.04f, 6, true,  "Staff"},
    {"Summoner", 15,  22, 3, 0, 3.7f, 0.10f, 0.03f, 6, true,  "Staff"},
    {"Cleric",   17,  26, 3, 1, 3.7f, 0.08f, 0.00f, 6, true,  "Staff"},
};

const WeaponDef WEAPONS[] = {
    {"Sword",  0.42f, 0.85f, 1.05f, 1.00f, false, 0.00f},
    {"Axe",    0.60f, 0.80f, 1.45f, 1.35f, false, 0.00f},
    {"Spear",  0.52f, 1.65f, 0.85f, 1.12f, false, 0.03f},
    {"Dagger", 0.26f, 0.70f, 0.85f, 0.70f, false, 0.12f},
    {"Hammer", 0.75f, 0.85f, 1.30f, 1.65f, false, 0.00f},
    // ranged weapons: reach/rad unused, projectiles come in a later step
    {"Bow",    0.45f, 0.0f, 0.0f, 1.00f, true, 0.04f},
    {"Staff",  0.55f, 0.0f, 0.0f, 1.25f, true, 0.00f},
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

const BossDef BOSSES[] = {
    {"Bone Tyrant", 'A'}, {"Goblin Warlord", 'G'}, {"Rot Mother", 'J'}, {"Buried King", 'N'},
    {"Frost Matriarch", 'R'}, {"Prism Widow", 'K'}, {"Obsidian Colossus", 'T'}, {"Magma Lord", 'W'},
    {"Flesh Titan", 'V'}, {"Abyss Herald", 'Z'}, {"Gatekeeper of Hell", 'F'}, {"Archdemon Malgoroth", 'Y'},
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
const BossDef& boss_def(int idx) { return BOSSES[idx]; }
int biome_count() { return (int)(sizeof(BIOMES) / sizeof(BIOMES[0])); }
int class_count() { return (int)(sizeof(CLASSES) / sizeof(CLASSES[0])); }
const ClassDef& class_at(int i) { return CLASSES[i]; }
