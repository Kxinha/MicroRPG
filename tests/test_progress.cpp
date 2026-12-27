// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Experience, levels, combo, kill rewards, relics, potions, life steal and knockback (numbers from world.gd).
#include "../src/core/world.h"
#include "check.h"

static World arena(const char* cls = "Warrior", int fl = 1) {
    World w;
    w.init_game(1, cls, fl);
    w.enemies.clear();
    w.items.clear();
    w.map.reset(9, 5, tile::WALL);
    for (int y = 1; y < 4; y++) for (int x = 1; x < 8; x++) w.map.set(x, y, tile::FLOOR);
    w.hero.x = 2.5f; w.hero.y = 2.5f;
    w.stairs = {7, 3};
    w.need_kills = 99;
    w.flow_from = {-1, -1};
    return w;
}

static Enemy foe(char k, float x, float y, int hp, bool boss = false) {
    Enemy e; e.k = k; e.name = "Foe"; e.x = x; e.y = y; e.hp = e.max_hp = hp; e.atk = 1; e.spd = 1; e.boss = boss;
    e.nokb = enemy_def(k)->nokb;
    return e;
}

static void swing(World& w) { Input in; in.attack = true; in.aim_x = 1; w.tick(in); }

TEST(xp_curve_matches_godot) {
    World w = arena();
    CHECK(w.xp_for_next(1) == 25);
    CHECK(w.xp_for_next(2) == 90);   // int(25 * 2^1.85) = int(90.12)
    CHECK(w.xp_for_next(10) == 1769); // int(25 * 10^1.85) = int(1769.7)
}

TEST(level_up_gives_life_attack_point) {
    World w = arena();
    w.hero.hp = 3;
    int hp0 = w.hero.max_hp, atk0 = w.hero.atk;
    w.grant_xp(25);
    CHECK(w.hero.lv == 2);
    CHECK(w.hero.max_hp == hp0 + 4);
    CHECK(w.hero.hp == w.hero.max_hp);
    CHECK(w.hero.atk == atk0 + 1);
    CHECK(w.hero.tp == 1);
    CHECK(w.hero.xp == 0);
}

TEST(big_xp_gives_several_levels) {
    World w = arena();
    w.grant_xp(25 + 90 + 5);
    CHECK(w.hero.lv == 3);
    CHECK(w.hero.xp == 5);
}

TEST(kill_on_floor_1_pays_godot_numbers) {
    World w = arena();
    w.enemies.push_back(foe('S', 3.3f, 2.5f, 1));
    swing(w);
    CHECK(w.hero.kills == 1);
    CHECK(w.hero.xp == 5); // round(round(8.5) * 0.6) = round(5.4)
    bool gold = false;
    for (const Item& it : w.items) if (it.k == '$' && it.v == 2) gold = true; // round(5 * 0.35)
    CHECK(gold);
}

TEST(combo_grows_and_fades) {
    World w = arena();
    for (int i = 0; i < 3; i++) {
        w.enemies.push_back(foe('S', 3.3f, 2.5f, 1));
        swing(w);
        for (int t = 0; t < 30; t++) w.tick(Input{});
    }
    CHECK(w.hero.combo == 3);
    for (int t = 0; t < 60 * 6; t++) w.tick(Input{});
    CHECK(w.hero.combo == 0);
}

TEST(boss_kill_gives_a_relic) {
    World w = arena();
    w.enemies.push_back(foe('B', 3.3f, 2.5f, 1, true));
    swing(w);
    CHECK(w.hero.relics == 1);
    CHECK(w.hero.boss_kills == 1);
    CHECK(!w.boss_alive());
}

TEST(potion_heals_godot_amount) {
    World w = arena();
    w.hero.hp = 1;
    Input in; in.potion = true;
    w.tick(in);
    CHECK(w.hero.hp == 1 + 10); // max(8 + 2 * 1, 24 * 0.3)
}

TEST(rogue_steals_life) {
    World w = arena("Rogue");
    w.hero.hp = 5;
    w.enemies.push_back(foe('S', 3.2f, 2.5f, 1000));
    swing(w);
    CHECK(w.hero.hp > 5);
}

TEST(knockback_pushes_but_not_orcs) {
    World w = arena();
    w.enemies.push_back(foe('S', 3.3f, 2.5f, 1000));
    w.enemies.push_back(foe('O', 3.3f, 2.6f, 1000));
    for (Enemy& e : w.enemies) e.stun_t = 5; // the AI stands still, only the blow moves them
    swing(w);
    CHECK(w.enemies[0].x > 3.3f);
    CHECK(w.enemies[1].x == 3.3f);
}
