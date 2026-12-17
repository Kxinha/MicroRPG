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
