// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Spike traps, liquid pools, braziers, shrines and arcane springs (port of world.gd _tick_players tiles).
#include "../src/core/world.h"
#include "check.h"

static World room(const char* cls, int fl = 4) {
    World w;
    w.init_game(3, cls, fl);
    w.enemies.clear();
    w.items.clear();
    w.map.reset(12, 7, tile::WALL);
    for (int y = 1; y < 6; y++) for (int x = 1; x < 11; x++) w.map.set(x, y, tile::FLOOR);
    w.hero.x = 3.5f; w.hero.y = 3.5f;
    w.hero.hp = w.hero.max_hp = 500;
    w.need_kills = 99;
    w.flow.clear();
    return w;
}

TEST(spike_trap_hurts_then_waits_for_invulnerability) {
    World w = room("Warrior");
    w.map.set(3, 3, tile::TRAP);
    w.hero.def = 0;
    w.tick(Input{});
    CHECK(w.hero.hp < 500);
    int hp = w.hero.hp;
    w.tick(Input{});           // 0.3 s without damage after a hit
    CHECK(w.hero.hp == hp);
}

TEST(pool_burns_every_half_second_and_a_dash_jumps_it) {
    World w = room("Warrior", 12);
    w.map.set(3, 3, tile::POOL);
    for (int t = 0; t < 60; t++) w.tick(Input{});
    CHECK(w.hero.hp == 500 - 2 * (1 + 12 / 6)); // two burns in one second
    World d = room("Warrior", 12);
    d.map.set(3, 3, tile::POOL);
    d.hero.dash_t = 1.0f;
    for (int t = 0; t < 30; t++) { d.hero.dash_t = 1.0f; d.tick(Input{}); }
    CHECK(d.hero.hp == 500);
}

TEST(pool_can_kill) {
    World w = room("Warrior", 12);
    w.map.set(3, 3, tile::POOL);
    w.hero.hp = 2;
    for (int t = 0; t < 31; t++) w.tick(Input{});
    CHECK(!w.hero.alive);
}

TEST(brazier_lights_when_walked_on) {
    World w = room("Warrior");
    w.map.set(3, 3, tile::BRAZIER);
    w.tick(Input{});
    CHECK(w.map.at(3, 3) == tile::BRAZIER_LIT);
}

TEST(shrine_blesses_once) {
    World w = room("Warrior");
    w.map.set(3, 3, tile::SHRINE);
    int atk = w.hero.atk, mhp = w.hero.max_hp, xp = w.hero.xp, lv = w.hero.lv;
    w.tick(Input{});
    CHECK(w.map.at(3, 3) == tile::FLOOR);
    CHECK(w.hero.atk == atk + 1 || w.hero.max_hp == mhp + 4 || w.hero.xp > xp || w.hero.lv > lv);
}

TEST(spring_fills_mana_or_gives_rage) {
    World m = room("Mage");
    m.map.set(3, 3, tile::SPRING);
    m.hero.mp = 0;
    m.tick(Input{});
    CHECK(m.hero.mp >= m.hero.max_mp - 0.5f && m.map.at(3, 3) == tile::FLOOR);
    World w = room("Warrior");
    w.map.set(3, 3, tile::SPRING);
    w.tick(Input{});
    CHECK(w.hero.rage_t > 11.0f);
}
