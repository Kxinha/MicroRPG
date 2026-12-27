/* Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE. */
/* SPDX-License-Identifier: GPL-3.0-or-later */

// Tables copied from the Godot world.gd (CLASSES, WEAPONS, ENEMY_DEFS, BIOMES, BOSS_KINDS).
// Only data here, no logic. Keep the same numbers as Godot until a change is decided on purpose.
#pragma once
#include <string_view>

struct ClassDef {
    std::string_view name;
    int hp; int mp; int atk; int def; float spd; float crit; float ls; int vis; bool ranged;
    std::string_view skill; int mp_cost;
};

struct WeaponDef {
    std::string_view name;
    float cd, reach, rad, mult; bool ranged; float crit;
    float pspd, life; // ranged: projectile speed and life
};

enum class Ai { Chase, Flank, Charger, Kiter, Ambush, Necro, Vamp, Phase, Tank, Lich, Boss, Bomber, Shield, Flee };

struct EnemyDef {
    char k; std::string_view name; int hp; int atk; float spd; Ai ai; bool nokb;
};

struct BiomeDef {
    std::string_view name; std::string_view natives; std::string_view liquid; float dark;
};

struct BossDef { std::string_view name; char minion; std::string_view special, zone; };

const ClassDef* class_def(std::string_view name);
const WeaponDef* weapon_def(std::string_view name);
const EnemyDef* enemy_def(char k);
const BiomeDef& biome_def(int idx);
const BossDef& boss_def(int idx);
int biome_count();
int class_count();
const ClassDef& class_at(int i);

constexpr int ROTATION = 10; // biomes that take turns, every 10 floors
constexpr int HELL_BIOME = 10;
constexpr int VOID_BIOME = 11;
constexpr int SANCTUARY_ROW = 12; // tiles.png row of the sanctuary
constexpr int VOID_LORDS_N = 6;
constexpr int BOSS_KINDS_N = 22; // 10 biomes, Hell, the Archdemon, 4 elders, 6 lords of the Void
// port: world.gd / deep.gd boss kinds, indices in BOSSES
constexpr int ARCHDEMON = 11;   // the lord at the end of Hell
constexpr int FIRST_ELDER = 12; // elders rule floors 195, 295, 395... (12 to 15)
constexpr int VOID_WARDEN = 16; // the first lord of the Void (16 to 21)
constexpr int VOID_LORD = 17;   // Nhal'Zeth the Unmaker
constexpr float EMBER_CHANCE = 0.01f; // port: Soul Ember from a boss of a floor ending in 9
