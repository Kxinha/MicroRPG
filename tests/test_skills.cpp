// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Dash, stamina, mana, Fury and class skills (port of stamina.gd and world.gd _class_skill).
#include "../src/core/world.h"
#include "check.h"

static World room(const char* cls) {
    World w;
    w.init_game(3, cls, 1);
    w.enemies.clear();
    w.items.clear();
    w.map.reset(21, 9, tile::WALL);
    for (int y = 1; y < 8; y++) for (int x = 1; x < 20; x++) w.map.set(x, y, tile::FLOOR);
    w.hero.x = 5.5f; w.hero.y = 4.5f; w.hero.fx = 1; w.hero.fy = 0;
    w.need_kills = 99;
    w.flow.clear();
    return w;
}

static Enemy dummy(float x, float y, int hp = 1000) {
    Enemy e; e.k = 'S'; e.name = "Slime"; e.ai = Ai::Chase; e.x = e.hx = x; e.y = e.hy = y;
    e.hp = e.max_hp = hp; e.atk = 0; e.spd = 0; e.cd = 99; e.stun_t = 99; e.id = 7;
    return e;
}

TEST(fury_starts_empty_mana_starts_full) {
    World w = room("Warrior");
    CHECK(w.uses_fury() && w.hero.mp == 0);
    World m = room("Mage");
    CHECK(!m.uses_fury() && m.hero.mp == 32);
}

TEST(melee_hit_fills_fury) {
    World w = room("Warrior");
    w.enemies.push_back(dummy(6.3f, 4.5f));
    Input in; in.attack = true;
    w.tick(in);
    CHECK(w.hero.mp > 5 && w.hero.mp < 20); // 15.5 x weapon cooldown
}

TEST(full_fury_attacks_faster) {
    World w = room("Warrior");
    Input in; in.attack = true;
    w.tick(in);
    float slow = w.hero.cd;
    w.hero.cd = 0; w.hero.mp = 100;
    w.tick(in);
    CHECK(w.hero.cd < slow * 0.85f);
}

TEST(dash_is_fast_costs_stamina_and_waits) {
    World w = room("Warrior");
    Input in; in.dx = 1; in.dash = true;
    w.tick(in);
    CHECK(w.hero.sta < 70);
    CHECK(w.hero.invuln > 0.15f);
    CHECK(w.hero.dash_cd > 0.7f);
    Input walk; walk.dx = 1;
    for (int t = 0; t < 9; t++) w.tick(walk);
    CHECK(w.hero.x > 6.6f); // 0.16 s at x2.5 speed (a walk gets to 6.1)
    float sta = w.hero.sta;
    w.tick(in);             // still waiting: no second dash
    CHECK(w.hero.sta >= sta - 0.01f);
}

TEST(no_stamina_no_dash) {
    World w = room("Warrior");
    w.hero.sta = 20;
    Input in; in.dash = true;
    w.tick(in);
    CHECK(w.hero.dash_t == 0);
    CHECK(w.hero.dash_cd == 0);
}

TEST(running_is_faster_and_winds) {
    World a = room("Warrior"), b = room("Warrior");
    Input walk; walk.dx = 1;
    Input run = walk; run.run = true;
    for (int t = 0; t < 60; t++) { a.tick(walk); b.tick(run); }
    CHECK(b.hero.x > a.hero.x + 0.8f);
    CHECK(b.hero.sta < 85);
    b.hero.sta = 0.1f; b.hero.x = 3.5f;
    b.tick(run);
    CHECK(b.hero.winded);
    b.tick(run);
    CHECK(b.hero.sta == 0); // winded: no running, and the bar waits 0.4 s
}

TEST(stamina_refills_after_a_pause) {
    World w = room("Warrior");
    w.hero.sta = 10; w.hero.sta_t = 0.4f;
    for (int t = 0; t < 24; t++) w.tick(Input{});
    CHECK(w.hero.sta == 10);
    for (int t = 0; t < 60; t++) w.tick(Input{});
    CHECK(w.hero.sta > 35);
}

TEST(whirlwind_hits_all_around_for_fury) {
    World w = room("Warrior");
    w.hero.mp = 30;
    w.enemies.push_back(dummy(6.5f, 4.5f));
    w.enemies.push_back(dummy(4.5f, 4.5f));
    w.enemies.push_back(dummy(9.5f, 4.5f)); // too far
    Input in; in.skill = true;
    w.tick(in);
    CHECK(w.enemies[0].hp < 1000 && w.enemies[1].hp < 1000);
    CHECK(w.enemies[2].hp == 1000);
    CHECK(w.hero.mp == 10);
    CHECK(w.hero.skill_cd > 2.7f);
}

TEST(no_fury_no_skill) {
    World w = room("Warrior");
    Input in; in.skill = true;
    w.tick(in);
    CHECK(w.hero.skill_cd > 0.2f && w.hero.skill_cd < 0.31f);
}

TEST(mage_nova_six_bolts_and_mana_flows_back) {
    World w = room("Mage");
    Input in; in.skill = true;
    w.tick(in);
    CHECK(w.shots.size() == 6);
    float mp = w.hero.mp;
    CHECK(mp < 25);
    for (int t = 0; t < 60; t++) w.tick(Input{});
    CHECK(w.hero.mp > mp + 4); // (1.2 + 32 x 1.2%) x 3.2 a second
}

TEST(paladin_aegis_heals_and_shields) {
    World w = room("Paladin");
    w.hero.hp = 5;
    Input in; in.skill = true;
    w.tick(in);
    CHECK(w.hero.hp == 13); // max(6 + 2 LV, 15% life) = 8
    CHECK(w.hero.invuln > 1.9f);
}

TEST(rogue_shadowstep_poisons) {
    World w = room("Rogue");
    w.hero.mp = 20;
    w.enemies.push_back(dummy(6.8f, 4.5f));
    Input in; in.skill = true;
    w.tick(in);
    CHECK(w.enemies[0].psn_t > 3.9f);
    int hp = w.enemies[0].hp;
    for (int t = 0; t < 50; t++) w.tick(Input{});
    CHECK(w.enemies[0].hp < hp);
}

TEST(ranger_volley_three_arrows) {
    World w = room("Ranger");
    w.hero.mp = 20;
    Input in; in.skill = true;
    w.tick(in);
    CHECK(w.shots.size() == 3);
}

TEST(ranged_hit_fills_fury) {
    World w = room("Ranger");
    w.enemies.push_back(dummy(8.5f, 4.5f));
    Input in; in.attack = true;
    for (int t = 0; t < 40; t++) { w.tick(in); in.attack = false; }
    CHECK(w.hero.mp > 3);
}

TEST(cleric_heal_cures) {
    World w = room("Cleric");
    w.hero.hp = 3; w.hero.poison_t = 3; w.hero.slow_t = 2;
    Input in; in.skill = true;
    w.tick(in);
    CHECK(w.hero.hp > 9);
    CHECK(w.hero.poison_t == 0 && w.hero.slow_t == 0);
}

TEST(level_up_refills_mana) {
    World w = room("Mage");
    w.hero.mp = 1;
    w.grant_xp(w.xp_for_next(1));
    CHECK(w.hero.max_mp == 34);
    CHECK(w.hero.mp == 34);
}

TEST(double_tap_movement_triggers_dash_once_and_ignores_zigzags) {
    DoubleTapDash tap;
    // Double-tap D (3) within 0.25s triggers dash once; triple-tap does not double-trigger
    CHECK(!tap.press(3, 1.00));
    CHECK(tap.press(3, 1.15));
    CHECK(!tap.press(3, 1.25));
    // All four directions work (W=0, S=1, A=2, D=3)
    for (int d = 0; d < 4; d++) {
        tap.reset();
        CHECK(!tap.press(d, 2.00));
        CHECK(tap.press(d, 2.20));
    }
    // Slow taps (> 0.25s apart) do not dash
    tap.reset();
    CHECK(!tap.press(2, 5.00));
    CHECK(!tap.press(2, 5.30));
    // Zig-zag (A -> D -> A) never dashes
    tap.reset();
    CHECK(!tap.press(2, 6.00));
    CHECK(!tap.press(3, 6.08));
    CHECK(!tap.press(2, 6.16));
    // Reset clears pending tap (e.g. menu opened)
    tap.reset();
    CHECK(!tap.press(0, 7.00));
    tap.reset();
    CHECK(!tap.press(0, 7.05));
}
