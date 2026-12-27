// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Ability ranks, Empowers and the taunt (port of world.gd ab_*, aug_*, taunt_area).
#include "../src/core/world.h"
#include "check.h"

#include <cmath>

static World room(const char* cls, int lv = 1) {
    World w;
    w.init_game(3, cls, 1);
    w.enemies.clear();
    w.items.clear();
    w.map.reset(31, 9, tile::WALL);
    for (int y = 1; y < 8; y++) for (int x = 1; x < 30; x++) w.map.set(x, y, tile::FLOOR);
    w.hero.x = 5.5f; w.hero.y = 4.5f; w.hero.fx = 1; w.hero.fy = 0;
    w.hero.lv = lv;
    w.need_kills = 99;
    w.flow.clear();
    return w;
}

static Enemy dummy(float x, float y, int hp = 100000, int id = 7) {
    Enemy e; e.k = 'S'; e.name = "Slime"; e.ai = Ai::Chase; e.x = e.hx = x; e.y = e.hy = y;
    e.hp = e.max_hp = hp; e.atk = 0; e.spd = 0; e.cd = 99; e.stun_t = 99; e.id = id;
    return e;
}

TEST(rank_points_one_per_level_two_from_rank_5) {
    World w = room("Warrior", 9); // 8 points
    CHECK(w.ab_points() == 8);
    for (int k = 0; k < 4; k++) CHECK(w.upgrade_ability(0)); // ranks 2 to 5 cost 1 each
    CHECK(w.ab_points() == 4 && w.ab_up(0) == 4);
    CHECK(w.upgrade_ability(0));                             // rank 6 costs 2
    CHECK(w.ab_points() == 2);
    CHECK(w.upgrade_ability(6) && w.ab_points() == 1);       // the ultimate is always known
}

TEST(rank_needs_the_spell_learned_and_stops_at_10) {
    World w = room("Mage", 2);
    CHECK(!w.ab_can(1));                 // first spell comes at level 3
    w.hero.lv = 3;
    CHECK(w.ab_can(1) && !w.ab_can(2));
    w.hero.lv = 99;
    for (int k = 0; k < 20; k++) w.upgrade_ability(0);
    CHECK(w.ab_up(0) == AB_MAX);
}

TEST(rank_up_through_input) {
    World w = room("Warrior", 2);
    Input in; in.rank_up = 1;
    w.tick(in);
    CHECK(w.ab_up(0) == 1 && w.ab_points() == 0);
}

TEST(rank_numbers_match_godot) {
    CHECK(std::fabs(ab_pow_of(9) - 2.08f) < 1e-4f);
    CHECK(std::fabs(ab_area_of(9) - 1.45f) < 1e-4f);
    CHECK(std::fabs(ab_wait_of(9) - 0.685f) < 1e-4f);
    CHECK(std::fabs(ab_cost_of(9) - 0.73f) < 1e-4f);
    CHECK(ab_more_of(3) == 0 && ab_more_of(4) == 1 && ab_more_of(9) == 2);
}

TEST(empower_opens_at_ranks_4_7_10_and_stacks) {
    World w = room("Warrior", 99);
    for (int k = 0; k < 3; k++) w.upgrade_ability(0);
    CHECK(w.aug_pending(0) == 1 && w.aug_any());
    CHECK(w.pick_aug(0 * 10 + AUG_FIERCE));
    CHECK(w.aug_pending(0) == 0 && !w.pick_aug(AUG_FIERCE)); // nothing left to pick
    for (int k = 0; k < 6; k++) w.upgrade_ability(0);
    CHECK(w.aug_pending(0) == 2);
    Input in; in.aug_pick = AUG_FIERCE + 1;
    w.tick(in);
    CHECK(w.aug_n(0, AUG_FIERCE) == 2);
    CHECK(std::fabs(w.ab_m(0) - 2.08f * 1.6f) < 1e-3f);
}

TEST(ultimate_has_no_thrifty) {
    World w = room("Warrior", 99);
    for (int k = 0; k < 3; k++) w.upgrade_ability(6);
    CHECK(!w.pick_aug(60 + AUG_CHEAP));
    CHECK(w.pick_aug(60 + AUG_QUICK));
}

TEST(skill_rank_hits_harder_costs_less_waits_less) {
    World a = room("Warrior", 99), b = room("Warrior", 99);
    for (int k = 0; k < 4; k++) b.upgrade_ability(0);
    CHECK(b.skill_cost() < a.skill_cost() && b.skill_wait() < a.skill_wait());
    a.enemies.push_back(dummy(6.5f, 4.5f)); b.enemies.push_back(dummy(6.5f, 4.5f));
    a.hero.mp = b.hero.mp = 100;
    a.hero.crit = b.hero.crit = 0;
    a.cast_class_skill(); b.cast_class_skill();
    int da = 100000 - a.enemies[0].hp, db = 100000 - b.enemies[0].hp;
    CHECK_MSG(db > da * 1.3f, "rank 1 %d, rank 5 %d", da, db);
}

TEST(arcane_nova_gets_a_bolt_per_rank) {
    World w = room("Mage", 99);
    for (int k = 0; k < 2; k++) w.upgrade_ability(0);
    w.cast_class_skill();
    CHECK(w.shots.size() == 8);
}

TEST(spell_rank_cuts_cost_and_wait_and_thrifty_more) {
    World w = room("Mage", 99);
    float c0 = w.spell_cost(0), w0 = w.spell_wait(0);
    for (int k = 0; k < 3; k++) w.upgrade_ability(1);
    CHECK(w.spell_cost(0) < c0 && w.spell_wait(0) < w0);
    float c3 = w.spell_cost(0);
    w.pick_aug(10 + AUG_CHEAP);
    CHECK(std::fabs(w.spell_cost(0) - c3 * 0.65f) < 1e-3f);
}

TEST(wide_empower_reaches_farther) {
    World a = room("Mage", 99), b = room("Mage", 99);
    for (World* w : {&a, &b}) { w->enemies.push_back(dummy(8.9f, 4.5f)); w->hero.mp = 999; }
    for (int k = 0; k < 9; k++) b.upgrade_ability(1);
    b.pick_aug(10 + AUG_WIDE);
    a.spell_effect(0); b.spell_effect(0); // Frost Nova, radius 3
    CHECK(a.enemies[0].hp == 100000);
    CHECK(b.enemies[0].hp < 100000);
}

TEST(taunt_pulls_monsters_from_far_and_wakes_them) {
    World w = room("Warrior", 1);
    Enemy e = dummy(15.0f, 4.5f); // 9.5 tiles: farther than sight 7.5 (x0.6 for tanks = 5.7)
    e.stun_t = 0; e.spd = 2; e.cd = 0; e.asleep = true;
    w.enemies.push_back(e);
    w.enemies.push_back(dummy(25.0f, 4.5f, 100000, 8)); // too far for the taunt
    w.enemies.back().stun_t = 0;
    int n = w.taunt_area(9, 4.0f); // rank 10: 5 + 5.4 tiles
    CHECK(n == 1);
    CHECK(w.enemies[0].tnt_t > 3.9f && w.enemies[0].chase && !w.enemies[0].asleep);
    CHECK(w.enemies[1].tnt_t == 0);
    float x0 = w.enemies[0].x;
    Input idle;
    for (int t = 0; t < 60; t++) w.tick(idle);
    CHECK_MSG(w.enemies[0].x < x0 - 1.0f, "x %.2f -> %.2f", (double)x0, (double)w.enemies[0].x);
}

TEST(taunt_reach_grows_with_rank_and_shield) {
    World w = room("Paladin", 1);
    float r0 = w.taunt_reach(0);
    CHECK(std::fabs(r0 - (5.0f + 0.5f * w.hero.gear[OFF].tier * !w.hero.gear[OFF].empty())) < 1e-4f);
    CHECK(std::fabs(w.taunt_reach(5) - r0 - 3.0f) < 1e-4f);
}

TEST(whirlwind_taunts_monsters_around) {
    World w = room("Warrior", 1);
    w.enemies.push_back(dummy(9.0f, 4.5f));
    w.hero.mp = 100;
    w.cast_class_skill();
    CHECK(w.enemies[0].tnt_t > 3.9f);
}

TEST(support_heals_wider_with_rank) {
    World c = room("Cleric", 1), r = room("Rogue", 1);
    CHECK(std::fabs(r.heal_area(9) - 1.45f) < 1e-4f);              // others: plain area rank
    CHECK(c.heal_area(9) >= 1.72f - 1e-4f);                       // supports: +8% a rank
    CHECK(c.heal_pow(9) >= 2.08f * 1.45f - 1e-3f);
}
