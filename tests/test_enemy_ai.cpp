// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Monster behaviour and shots (port of world.gd _tick_enemies and the projectile loop).
#include "../src/core/world.h"
#include "check.h"

static World field(int w_ = 21, int h_ = 9) {
    World w;
    w.init_game(3, "Warrior", 1);
    w.enemies.clear();
    w.items.clear();
    w.map.reset(w_, h_, tile::WALL);
    for (int y = 1; y < h_ - 1; y++) for (int x = 1; x < w_ - 1; x++) w.map.set(x, y, tile::FLOOR);
    w.hero.x = 3.5f; w.hero.y = 4.5f;
    w.need_kills = 99;
    w.flow.clear();
    w.hero.hp = w.hero.max_hp = 100000; // the hero survives every test here
    return w;
}

static Enemy make(char k, float x, float y, int hp = 1000) {
    const EnemyDef* d = enemy_def(k);
    Enemy e; e.k = k; e.name = std::string(d->name); e.ai = d->ai; e.spd = d->spd; e.x = e.hx = x; e.y = e.hy = y;
    e.hp = e.max_hp = hp; e.atk = 5; e.id = 10 + (int)x; e.nokb = d->nokb;
    e.cd = 0; // ready at once (a new monster waits 0.5 s, like in Godot)
    return e;
}

static void run(World& w, float secs) { for (int t = 0; t < (int)(secs * 60); t++) w.tick(Input{}); }

TEST(kiter_keeps_away_and_shoots) {
    World w = field();
    w.enemies.push_back(make('A', 5.0f, 4.5f)); // too close: it backs off
    bool shot = false;
    for (int t = 0; t < 120; t++) { w.tick(Input{}); shot = shot || !w.shots.empty(); }
    CHECK(shot);
    CHECK(w.enemies[0].x > 5.6f);
}

TEST(lich_fires_four_ways) {
    World w = field();
    w.enemies.push_back(make('L', 9.5f, 4.5f));
    w.tick(Input{});
    CHECK(w.shots.size() == 4);
}

TEST(necromancer_fires_three) {
    World w = field();
    w.enemies.push_back(make('H', 9.5f, 4.5f));
    w.tick(Input{});
    CHECK(w.shots.size() == 3);
}

TEST(enemy_shot_hurts_and_wall_stops_it) {
    World w = field();
    w.shots.push_back({6.0f, 4.5f, -4.6f, 0, 1.8f, 50, false, false});
    int hp = w.hero.hp;
    run(w, 1.0f);
    CHECK(w.hero.hp < hp);
    w.map.set(8, 4, tile::WALL);
    w.shots.push_back({10.0f, 4.5f, -4.6f, 0, 1.8f, 50, false, false});
    w.hero.invuln = 0; hp = w.hero.hp;
    run(w, 1.5f);
    CHECK(w.hero.hp == hp);
}

TEST(charger_telegraphs_then_charges) {
    World w = field();
    w.enemies.push_back(make('O', 5.75f, 4.5f)); // 2.25 tiles: charge range starts at 2.2, the rush covers ~1.5
    w.tick(Input{});
    CHECK(w.enemies[0].tele_t > 0);
    float x0 = w.enemies[0].x;
    run(w, 0.5f);
    CHECK(w.enemies[0].x == x0); // waits while it telegraphs
    int hp = w.hero.hp;
    run(w, 0.5f);
    CHECK(w.enemies[0].x < x0 - 1.0f); // then rushes into the hero
    CHECK(w.hero.hp < hp);
}

TEST(ember_imp_blows_up_and_pays_nothing) {
    World w = field();
    w.enemies.push_back(make('E', 4.6f, 4.5f));
    int hp = w.hero.hp, gold_items = 0;
    run(w, 1.0f);
    CHECK(w.enemies.empty());
    CHECK(w.hero.hp < hp);
    CHECK(w.hero.kills == 0);
    for (const Item& it : w.items) gold_items += it.k == '$';
    CHECK(gold_items == 0);
}

TEST(shield_knight_blocks_from_the_front) {
    World w = field();
    w.enemies.push_back(make('N', 4.4f, 4.5f, 100000));
    w.enemies[0].stun_t = 0; w.enemies[0].face_x = -1; w.enemies[0].face_y = 0; // faces the hero
    w.enemies[0].spd = 0;
    Input in; in.attack = true; in.aim_x = 1;
    int hp0 = w.enemies[0].hp;
    w.tick(in);
    int front = hp0 - w.enemies[0].hp;
    World b = field();
    b.enemies.push_back(make('S', 4.4f, 4.5f, 100000));
    b.enemies[0].spd = 0;
    b.tick(in);
    int plain = 100000 - b.enemies[0].hp;
    CHECK(front < plain);
}

TEST(jelly_splits_in_two_slimes) {
    World w = field();
    w.enemies.push_back(make('J', 4.3f, 4.5f, 1));
    Input in; in.attack = true; in.aim_x = 1;
    w.tick(in);
    int slimes = 0;
    for (const Enemy& e : w.enemies) slimes += e.k == 'S' && e.minion;
    CHECK(slimes == 2);
    CHECK(w.floor_kills == 1); // minions never count for the stairs
}

TEST(goblin_flees_and_escapes) {
    World w = field();
    w.spawn_treasure_goblin({6, 4});
    float x0 = w.enemies[0].x;
    run(w, 1.0f);
    CHECK(w.enemies[0].x > x0); // runs away
    run(w, 13.0f);
    CHECK(w.enemies.empty());
    CHECK(w.hero.kills == 0);
    CHECK(w.floor_kills == 1);
}

TEST(goblin_kill_pays_a_prize) {
    World w = field();
    w.spawn_treasure_goblin({4, 4});
    w.enemies[0].x = 4.3f; w.enemies[0].y = 4.5f; w.enemies[0].hp = 1;
    Input in; in.attack = true; in.aim_x = 1;
    w.tick(in);
    bool gear = false;
    for (const Item& it : w.items) gear = gear || it.k == 'G';
    CHECK(gear);
}

TEST(poison_never_kills_and_potion_cures) {
    World w = field();
    w.hero.hp = 3; w.hero.max_hp = 50;
    w.hero.poison_t = 10;
    run(w, 5.0f);
    CHECK(w.hero.alive && w.hero.hp == 1);
    Input in; in.potion = true;
    w.tick(in);
    CHECK(w.hero.poison_t == 0);
}

TEST(slow_hero_walks_slower) {
    World a = field(), b = field();
    b.hero.slow_t = 5;
    Input in; in.dx = 1;
    for (int t = 0; t < 30; t++) { a.tick(in); b.tick(in); }
    CHECK(b.hero.x < a.hero.x);
}

TEST(wraith_walks_through_walls) {
    World w = field();
    for (int y = 1; y < 8; y++) w.map.set(6, y, tile::WALL);
    w.enemies.push_back(make('R', 8.5f, 4.5f));
    w.enemies[0].hunt_t = 10; w.enemies[0].chase = true;
    run(w, 3.0f);
    CHECK(w.enemies[0].x < 6.0f);
}

TEST(hunter_goes_around_a_wall) {
    World w = field(21, 9);
    for (int y = 1; y < 7; y++) w.map.set(8, y, tile::WALL); // open only at the bottom row
    w.enemies.push_back(make('S', 12.5f, 2.5f));
    w.enemies[0].spd = 3; w.enemies[0].hunt_t = 30;
    run(w, 8.0f);
    CHECK(w.enemies[0].x < 8.0f);
}

TEST(ranged_weapon_fires_a_shot_that_hits) {
    World w = field();
    w.hero.gear[WEAPON] = w.make_item(WEAPON, 2, "Bow"); // a Warrior never auto equips a bow, it is not a class weapon
    CHECK(w.weapon_type() == "Bow");
    w.enemies.push_back(make('S', 9.5f, 4.5f, 100000));
    w.enemies[0].spd = 0;
    Input in; in.attack = true; in.aim_x = 1;
    w.tick(in);
    CHECK(w.shots.size() == 1 && w.shots[0].from_hero);
    run(w, 1.5f);
    CHECK(w.enemies[0].hp < 100000);
}

TEST(sleeping_far_enemies_do_nothing) {
    World w = field(60, 9);
    w.enemies.push_back(make('S', 50.5f, 4.5f));
    run(w, 1.0f);
    CHECK(w.enemies[0].asleep);
}
