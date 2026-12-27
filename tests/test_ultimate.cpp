// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Class passives and the ultimate (port of world.gd _class_passive, _charge_ult, cast_ult).
#include "../src/core/world.h"
#include "check.h"

static World room(const char* cls) {
    World w;
    w.init_game(3, cls, 1);
    w.enemies.clear();
    w.items.clear();
    w.map.reset(25, 11, tile::WALL);
    for (int y = 1; y < 10; y++) for (int x = 1; x < 24; x++) w.map.set(x, y, tile::FLOOR);
    w.hero.x = 5.5f; w.hero.y = 5.5f; w.hero.fx = 1; w.hero.fy = 0;
    w.hero.hp = w.hero.max_hp = 100;
    w.need_kills = 99;
    w.flow.clear();
    return w;
}

static Enemy dummy(float x, float y, int hp = 100000) {
    Enemy e; e.k = 'S'; e.name = "Slime"; e.ai = Ai::Chase; e.x = e.hx = x; e.y = e.hy = y;
    e.hp = e.max_hp = hp; e.atk = 0; e.spd = 0; e.cd = 99; e.stun_t = 99; e.id = 100 + (int)(x * 10); e.chase = true;
    return e;
}

static int blow(World& w) {
    int hp = w.enemies[0].hp;
    w.hero.cd = 0;
    Input in; in.attack = true;
    w.tick(in);
    return w.enemies.empty() ? hp : hp - w.enemies[0].hp;
}

TEST(hits_and_kills_charge_the_ultimate) {
    World w = room("Warrior");
    w.enemies.push_back(dummy(6.3f, 5.5f));
    blow(w);
    CHECK(w.hero.ult == 1);
    w.enemies.push_back(dummy(6.3f, 6.0f, 1));
    w.enemies[1].stun_t = 0;
    w.hero.cd = 0;
    int before = w.hero.ult;
    blow(w);
    CHECK(w.hero.ult >= before + 7);
}

TEST(burning_ground_charges_a_fifth) {
    World w = room("Mage");
    w.enemies.push_back(dummy(9.5f, 5.5f));
    w.add_ground(GroundKind::Fire, {9.5f, 5.5f}, 2.6f, 5, 1.0f);
    for (int t = 0; t < 150; t++) w.tick(Input{});
    CHECK(w.hero.ult == 1); // 5 ticks x 0.2
}

TEST(warrior_blood_rage_grows_with_lost_life) {
    World a = room("Warrior"), b = room("Warrior");
    a.enemies.push_back(dummy(6.3f, 5.5f)); b.enemies.push_back(dummy(6.3f, 5.5f));
    b.hero.hp = 10;
    a.rng.seed(7); b.rng.seed(7);
    CHECK(blow(b) > blow(a));
}

TEST(rogue_backstabs_the_unaware) {
    World a = room("Rogue"), b = room("Rogue");
    a.enemies.push_back(dummy(6.3f, 5.5f)); b.enemies.push_back(dummy(6.3f, 5.5f));
    b.enemies[0].chase = false; b.enemies[0].stun_t = 0; a.enemies[0].stun_t = 0;
    a.rng.seed(7); b.rng.seed(7);
    CHECK(blow(b) > blow(a));
}

TEST(paladin_fourth_hit_doubles_and_heals) {
    World w = room("Paladin");
    w.enemies.push_back(dummy(6.3f, 5.5f));
    w.enemies[0].nokb = true; // stays in reach
    w.hero.hp = 50; w.hero.crit = -1; // no critical blows here
    int d[4];
    for (int& x : d) x = blow(w);
    CHECK(d[3] > d[0] * 3 / 2);
    CHECK(w.hero.hp > 50);
}

TEST(summoner_kill_gives_mana) {
    World w = room("Summoner");
    w.hero.mp = 0;
    w.enemies.push_back(dummy(6.3f, 5.5f, 1));
    blow(w);
    w.tick(Input{});
    CHECK(w.hero.mp > 1.0f);
}

TEST(ultimate_needs_a_full_bar_and_empties_it) {
    World w = room("Warrior");
    w.enemies.push_back(dummy(7.0f, 5.5f));
    w.hero.ult = 99;
    Input in; in.ult = true;
    w.tick(in);
    CHECK(w.enemies[0].hp == 100000);
    w.hero.ult = 100;
    w.tick(in);
    CHECK(w.enemies[0].hp < 100000);
    CHECK(w.hero.ult == 0);
}

TEST(summoner_bone_army) {
    World w = room("Summoner");
    w.hero.ult = 100;
    Input in; in.ult = true;
    w.tick(in);
    int army = 0;
    for (const Minion& t : w.minions) army += t.army;
    CHECK(army == 6);
}

TEST(mage_meteor_shower_burns) {
    World w = room("Mage");
    w.enemies.push_back(dummy(8.5f, 5.5f));
    w.enemies.push_back(dummy(10.5f, 6.5f));
    w.hero.ult = 100;
    Input in; in.ult = true;
    w.tick(in);
    CHECK(w.enemies[0].hp < 100000 && w.enemies[1].hp < 100000);
    CHECK(w.grounds.size() == 2);
}

TEST(cleric_resurrection_heals_full) {
    World w = room("Cleric");
    w.hero.hp = 5; w.hero.poison_t = 3;
    w.hero.ult = 100;
    Input in; in.ult = true;
    w.tick(in);
    CHECK(w.hero.hp >= 99 && w.hero.poison_t == 0);
}
