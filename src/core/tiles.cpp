// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// What the tile under the hero does: spike traps, liquid pools, braziers, shrines and arcane springs.
// port: the tile part of world.gd _tick_players, _activate_shrine, liquid.
// Secret vault shrines (cracked walls, floor 50+) come with the secrets.
#include "world.h"

#include <cmath>

// port: the name of the pool liquid of this biome (lava when it has none)
std::string World::liquid() const {
    std::string_view l = biome_def(biome_idx()).liquid;
    return l.empty() ? "LAVA" : std::string(l);
}

// port: Shrine of Power, Vitality or Wisdom, one at random (blesses every living hero in the party)
void World::activate_shrine() {
    int r = rng.below(3);
    int bonus = 15 + floor_num * 5;
    for_each_hero_pid([&](int) {
        if (!hero.alive) return;
        if (r == 0) {
            hero.atk += 1; spawn_float(hero.x, hero.y, "+1 ATK", 1);
        } else if (r == 1) {
            hero.max_hp += 4; hero.hp = hero.max_hp; spawn_float(hero.x, hero.y, "+4 LIFE", 2);
        } else {
            grant_xp(bonus); spawn_float(hero.x, hero.y, "+" + std::to_string(bonus) + " XP", 2);
        }
    });
    if (r == 0) log_line = "Shrine of Power. Attack +1";
    else if (r == 1) log_line = "Shrine of Vitality. Life +4";
    else log_line = "Shrine of Wisdom. " + std::to_string(bonus) + " XP";
}

// port: once per hero tick, after the pickups
void World::tile_effects() {
    int tx = (int)std::floor(hero.x), ty = (int)std::floor(hero.y);
    char t = map.at(tx, ty);
    if (t == tile::TRAP && hero.invuln <= 0) {
        damage_hero(2 + floor_num / 2, "Spike Trap");
    } else if (t == tile::POOL && hero.dash_t <= 0 && tick_n % 30 == 0) { // every half second, a dash jumps over
        int dmg = 1 + floor_num / 6;
        hero.hp -= dmg; hero.flash = 0.12f;
        spawn_float(hero.x, hero.y, "-" + std::to_string(dmg) + " " + liquid(), 3);
        if (hero.hp <= 0) {
            hero.hp = 0; hero.alive = false;
            log_line = "Fell into the " + liquid() + " on floor " + std::to_string(floor_num);
        }
    } else if (t == tile::BRAZIER) {
        bool tracked = (lit_rev == map.rev);
        map.set(tx, ty, tile::BRAZIER_LIT);
        if (tracked) { lit.push_back({tx, ty}); lit_rev = map.rev; }
        spawn_float(hero.x, hero.y, "BRAZIER LIT", 1);
    } else if (t == tile::SHRINE) {
        map.set(tx, ty, tile::FLOOR);
        activate_shrine();
    } else if (t == tile::SPRING) {
        map.set(tx, ty, tile::FLOOR);
        bool any_fury = false;
        for_each_hero_pid([&](int) {
            if (!hero.alive) return;
            if (uses_fury()) { // a spring cannot give fury, so it gives strength
                hero.rage_t = 12.0f;
                spawn_float(hero.x, hero.y, "RAGE!", 1);
                any_fury = true;
            } else {
                hero.mp = hero.max_mp;
                spawn_float(hero.x, hero.y, "FULL MP!", 2);
            }
        });
        log_line = (uses_fury() || (party.empty() && any_fury)) ? "Arcane Spring. Damage +30% for 12 s" : "Arcane Spring. Mana restored";
    }
}
