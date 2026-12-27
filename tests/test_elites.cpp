// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Elite affixes (port of elites.gd) and Run Modes (TRIAL / HARD / ENDLESS).
#include <cmath>
#include "../src/core/save.h"
#include "../src/core/world.h"
#include "check.h"

static World elite_room(int floor = 10) {
    World w;
    w.init_game(11, "Warrior", floor);
    w.enemies.clear();
    w.items.clear();
    w.zones.clear();
    w.shots.clear();
    w.map.reset(25, 11, tile::WALL);
    for (int y = 1; y < 10; y++) for (int x = 1; x < 24; x++) w.map.set(x, y, tile::FLOOR);
    w.hero.x = 5.5f; w.hero.y = 5.5f; w.hero.fx = 1; w.hero.fy = 0;
    w.hero.hp = w.hero.max_hp = 200;
    w.hero.atk = 20;
    w.hero.crit = 0;
    w.need_kills = 99;
    w.flow.clear();
    return w;
}

static Enemy make_elite(const char* affix, float x = 6.3f, float y = 5.5f, int hp = 100) {
    Enemy e; e.id = 42; e.k = 'O'; e.name = "Orc"; e.ai = Ai::Chase;
    e.x = e.hx = x; e.y = e.hy = y;
    e.hp = e.max_hp = hp; e.atk = 10; e.spd = 2.0f; e.cd = 0;
    e.elite = true; e.affix = affix;
    return e;
}

TEST(shielded_absorbs_before_hp_and_breaks) {
    World w = elite_room();
    Enemy e = make_elite("Shielded", 6.3f, 5.5f, 100);
    w.elites_on_spawn(e);
    CHECK(e.shd == 30);
    int rem = w.elites_absorb(e, 20);
    CHECK(rem == 0);
    CHECK(e.shd == 10);
    rem = w.elites_absorb(e, 25);
    CHECK(rem == 15);
    CHECK(e.shd == 0);
}

TEST(armored_takes_thirty_percent_less) {
    World w = elite_room();
    Enemy plain = make_elite("", 6.3f, 5.5f, 200);
    plain.elite = false; plain.stun_t = 99;
    w.enemies.push_back(plain);
    Input atk; atk.attack = true;
    w.tick(atk);
    int d_plain = 200 - w.enemies[0].hp;

    World w2 = elite_room();
    Enemy arm = make_elite("Armored", 6.3f, 5.5f, 200);
    arm.stun_t = 99;
    w2.enemies.push_back(arm);
    w2.tick(atk);
    int d_arm = 200 - w2.enemies[0].hp;
    CHECK(d_arm < d_plain);
    CHECK(d_arm == std::max(1, (int)(d_plain * 0.7f)));
}

TEST(berserk_frozen_vampiric_melee_affixes) {
    World w = elite_room();
    Enemy b = make_elite("Berserk");
    CHECK(elites_melee_atk(b) == 10);
    b.hp = 40; // below half
    CHECK(elites_melee_atk(b) == 16);
    b.cd = 1.0f;
    w.elites_on_melee(b);
    CHECK(b.cd < 0.7f);

    Enemy f = make_elite("Frozen");
    w.hero.slow_t = 0;
    w.elites_on_melee(f);
    CHECK(w.hero.slow_t >= 2.0f);

    Enemy v = make_elite("Vampiric");
    v.hp = 50;
    w.elites_on_melee(v);
    CHECK(v.hp == 55);
}

TEST(arcane_fires_orb_and_teleporter_blinks) {
    World w = elite_room();
    Enemy a = make_elite("Arcane", 9.5f, 5.5f);
    a.orb_t = 0.01f;
    w.elites_tick(a, {-1, 0}, 4.0f);
    CHECK(w.shots.size() == 1);
    CHECK(!w.shots[0].from_hero);

    Enemy t = make_elite("Teleporter", 10.5f, 5.5f);
    t.blink_t = 0.01f;
    w.elites_tick(t, {-1, 0}, 5.0f);
    CHECK(std::fabs(t.x - w.hero.x) < 2.5f);
    CHECK(t.cd >= 0.5f);
}

TEST(molten_leaves_zone_and_splitter_splits_once) {
    World w = elite_room();
    Enemy m = make_elite("Molten", 7.5f, 5.5f);
    w.elites_on_death(m);
    CHECK(w.zones.size() == 1);

    Enemy s = make_elite("Splitter", 7.5f, 5.5f, 100);
    w.elites_on_death(s);
    CHECK(w.enemies.size() == 2);
    CHECK(w.enemies[0].split);
    CHECK(w.enemies[0].max_hp == 30);
    // Split children do not split again
    Enemy child = w.enemies[0];
    w.elites_on_death(child);
    CHECK(w.enemies.size() == 2);
}

TEST(boss_rolls_affix_from_floor_30_and_two_from_100) {
    World w25; w25.init_game(5, "Warrior", 25);
    for (const Enemy& e : w25.enemies) if (e.boss) CHECK(e.affix.empty());

    World w35; w35.init_game(5, "Warrior", 35);
    bool found35 = false;
    for (const Enemy& e : w35.enemies) if (e.boss) { found35 = true; CHECK(!e.affix.empty()); CHECK(e.affix2.empty()); }
    CHECK(found35);

    World w105; w105.init_game(5, "Warrior", 105);
    bool found105 = false;
    for (const Enemy& e : w105.enemies) if (e.boss) { found105 = true; CHECK(!e.affix.empty()); CHECK(!e.affix2.empty()); CHECK(e.affix != e.affix2); }
    CHECK(found105);
}

TEST(modes_goal_and_victory_saved) {
    World w;
    w.init_game(9, "Mage", 49, "TRIAL");
    CHECK(w.goal_floor() == 50);
    CHECK(!w.won);
    w.next_floor();
    CHECK(w.floor_num == 50);
    CHECK(w.won);

    std::string txt = save_text(w);
    SaveMeta m = read_meta(txt);
    CHECK(m.ok && m.mode == "TRIAL" && m.goal == 50 && m.won);
    World w2;
    CHECK(load_text(txt, w2));
    CHECK(w2.mode == "TRIAL" && w2.won);

    World wh; wh.init_game(9, "Warrior", 1, "HARD");
    CHECK(wh.goal_floor() == 100);
    World we; we.init_game(9, "Warrior", 1, "ENDLESS");
    CHECK(we.goal_floor() == 0);
}
