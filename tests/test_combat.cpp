// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Combat and rules: hits, armor, potions, doors, death, and the bot clearing early floors.
#include "../src/core/bot.h"
#include "../src/core/world.h"
#include "check.h"

// An empty 9x5 room with the hero in the middle
static World arena() {
    World w;
    w.init_game(1, "Warrior", 1);
    w.enemies.clear();
    w.items.clear();
    w.map.reset(9, 5, tile::WALL);
    for (int y = 1; y < 4; y++) for (int x = 1; x < 8; x++) w.map.set(x, y, tile::FLOOR);
    w.hero.x = 2.5f; w.hero.y = 2.5f;
    w.stairs = {7, 3};
    w.need_kills = 1;
    w.flow_from = {-1, -1};
    return w;
}

static Enemy slime(float x, float y, int hp) {
    Enemy e; e.k = 'S'; e.name = "Slime"; e.x = x; e.y = y; e.hp = e.max_hp = hp; e.atk = 2; e.spd = 1.4f;
    return e;
}

TEST(sword_hits_enemy_in_front) {
    World w = arena();
    w.enemies.push_back(slime(3.3f, 2.5f, 100));
    Input in; in.attack = true; in.aim_x = 1;
    w.tick(in);
    CHECK(w.enemies.size() == 1 && w.enemies[0].hp < 100);
}

TEST(sword_misses_enemy_behind) {
    World w = arena();
    w.enemies.push_back(slime(5.5f, 2.5f, 100));
    Input in; in.attack = true; in.aim_x = -1;
    w.tick(in);
    CHECK(w.enemies[0].hp == 100);
}

TEST(kill_counts_and_opens_stairs) {
    World w = arena();
    w.enemies.push_back(slime(3.3f, 2.5f, 1));
    Input in; in.attack = true; in.aim_x = 1;
    w.tick(in);
    CHECK(w.enemies.empty());
    CHECK(w.hero.kills == 1);
    CHECK(w.stairs_unlocked());
}

TEST(enemy_hunts_and_hurts_hero) {
    World w = arena();
    w.enemies.push_back(slime(6.5f, 2.5f, 100));
    int hp0 = w.hero.hp;
    for (int i = 0; i < 60 * 6; i++) w.tick(Input{});
    CHECK(w.hero.hp < hp0);
}

TEST(armor_never_blocks_everything) {
    World w = arena();
    w.hero.def = 50;
    w.enemies.push_back(slime(3.0f, 2.5f, 100));
    int hp0 = w.hero.hp;
    for (int i = 0; i < 90; i++) w.tick(Input{});
    CHECK(w.hero.hp < hp0); // chip damage
}

TEST(potion_heals_and_is_used_up) {
    World w = arena();
    w.hero.hp = 5;
    int pots = w.hero.pot;
    Input in; in.potion = true;
    w.tick(in);
    CHECK(w.hero.hp > 5);
    CHECK(w.hero.pot == pots - 1);
}

TEST(closed_door_blocks_monsters) {
    World w = arena();
    for (int y = 1; y < 4; y++) w.map.set(4, y, tile::WALL);
    w.map.set(4, 2, tile::DOOR);
    w.enemies.push_back(slime(6.5f, 2.5f, 100));
    w.enemies[0].hunt_t = 100;
    for (int i = 0; i < 60 * 8; i++) w.tick(Input{});
    CHECK(w.enemies[0].x > 4.5f);
    Input in; in.door = true;
    w.hero.x = 3.5f;
    w.tick(in);
    CHECK(w.map.at(4, 2) == tile::DOOR_OPEN);
}

TEST(hero_dies_at_zero) {
    World w = arena();
    w.hero.hp = 1;
    w.enemies.push_back(slime(3.0f, 2.5f, 100));
    for (int i = 0; i < 120; i++) w.tick(Input{});
    CHECK(!w.hero.alive);
}

TEST(bot_clears_first_floors) {
    for (uint64_t seed : {1ull, 2ull, 3ull}) {
        World w;
        w.init_game(seed, "Warrior", 1);
        Bot bot;
        for (int t = 0; t < 60 * 60 * 6 && w.floor_num < 3 && w.hero.alive; t++) w.tick(bot.think(w));
        CHECK_MSG(w.floor_num >= 3, "seed %llu stopped on F%d alive=%d: %s", (unsigned long long)seed, w.floor_num,
                  (int)w.hero.alive, w.status_line().c_str());
    }
}

// bug 2026-12-17: gold dropped off the tile center was never picked, the bot walked to the center forever
TEST(bot_picks_off_center_gold) {
    World w = arena();
    w.items.push_back({'$', 3.95f, 2.1f, 7});
    Bot bot;
    for (int t = 0; t < 600 && !w.items.empty(); t++) w.tick(bot.think(w));
    CHECK(w.items.empty());
    CHECK(w.hero.gold == 7);
}

// bug 2026-12-17: with a full bag the bot stood on a piece it could not take, forever (stuck on floor 44)
TEST(bot_leaves_loot_a_full_bag_cannot_take) {
    World w = arena();
    w.give_gear(w.make_item(WEAPON, 1, "Sword"));
    for (int i = 0; i < 10; i++) w.hero.inv.push_back(w.make_item(RING, 0, "ring"));
    Item it; it.k = 'G'; it.x = w.hero.x + 0.3f; it.y = w.hero.y; it.gear = w.make_item(WEAPON, 2, "Axe");
    CHECK(!w.gear_fits(it.gear));
    w.items.push_back(it);
    w.map.set(w.stairs.x, w.stairs.y, tile::STAIRS);
    Bot bot;
    int fl = w.floor_num;
    for (int t = 0; t < 1200 && w.floor_num == fl; t++) w.tick(bot.think(w));
    CHECK(w.floor_num == fl + 1);
}
