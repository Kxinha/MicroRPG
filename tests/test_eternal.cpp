// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Eternal Talents (eternal.gd) and Daily Challenge (daily.gd).
#include <cmath>
#include <cstdio>
#include "../src/core/world.h"
#include "check.h"

TEST(eternal_tree_prereqs_gates_and_keystones) {
    EternalTree et;
    et.add(100, "test", "test");
    CHECK(et.why_not("0a") == "Tier I opens after 1 embers spent in the tree (0 now)");
    CHECK(et.learn("root"));
    CHECK(et.spent() == 1);
    CHECK(et.why_not("0a").empty());
    CHECK(et.learn("0a") && et.learn("0a") && et.learn("0a"));
    CHECK(et.why_not("0a") == "Mastered"); // 3 ranks
    CHECK(et.bonuses().dmg == 9.0f);       // root 3 + Sharpened Will 3 x 2

    // the two keystones of a branch shut each other
    et.ranks["0eL"] = 1;
    et.ranks["0eR"] = 1;
    et.ranks["0h"] = 3; et.ranks["0G"] = 1; // spent past the gate of tier VI (90)
    et.add(100, "test", "test");
    CHECK(et.why_not("0kA").empty());
    CHECK(et.why_not("0kB").empty());
    CHECK(et.learn("0kA"));
    CHECK(et.why_not("0kB") == "You walk the path of Executioner. Reset to change");
    int before = et.embers + et.spent();
    et.reset();
    CHECK(et.spent() == 0 && et.embers == before);
}

// port: eternal.gd _build, the whole tree of 6.8.0 (root, 6 branches of 13, 10 bridges, the crown)
TEST(eternal_tree_is_the_godot_tree) {
    CHECK(et_nodes().size() == 90);
    CHECK(et_full_cost() == 1506); // "Spent 0 of 1506" on the Godot screen
    const EtNode* root = et_find("root");
    CHECK(root && root->name == "Spark of Eternity" && et_node_text(*root, 1) == "+3% damage, +10 life, +1 potions when a run starts");
    const EtNode* ga = et_find("3kA");
    CHECK(ga && ga->name == "Guardian Angel" && ga->kind == EtKind::Key && ga->ex == "3kB");
    CHECK(et_find("3G") && et_find("3G")->name == "Undying");
    CHECK(et_find("4cR")->max == 1); // Eagle Eye, one rank
    const EtNode* br = et_find("x8_2");
    CHECK(br && br->name == "Lifeweaver" && br->need.size() == 2 && br->need[0] == "2gR" && br->need[1] == "3gL");
    CHECK(et_find("crown")->need.size() == 6 && et_find("crown")->cost == 100);
    CHECK(et_fx_text("exec", 60) == "+60% damage to enemies under 25% life");
    CHECK(et_fx_text("regen", 0.5f) == "Regenerate 0.5% of your life every 10 s");
    CHECK(et_fx_text("phase", 0.35f) == "Dashing keeps you untouchable 0.35 s longer");
    CHECK(et_short_text("undying", 1) == "Undying once per floor");
}

TEST(eternal_bridges_need_both_sides_and_caps_hold) {
    EternalTree et;
    for (const EtNode& d : et_nodes()) // two whole branches, no bridges
        if ((d.b == 0 || d.b == 1) && d.kind != EtKind::Bridge) et.ranks[d.id] = d.max;
    et.ranks.erase("0kB"); et.ranks.erase("1kB");
    et.ranks.erase("1cL");
    et.add(500, "test", "test");
    CHECK(et.why_not("x4_0") == "Needs Stone Blood");
    et.ranks["1cL"] = 1;
    CHECK(et.why_not("x4_0").empty());
    CHECK(et.why_not("crown") == "Tier CROWN opens after 1200 embers spent in the tree (406 now)");
    EternalTree big;
    big.ranks = {{"1b", 3}, {"1d", 3}, {"1gR", 2}, {"1h", 3}, {"1G", 1}, {"x4_0", 2}, {"x4_1", 2}, {"x8_0", 1}, {"x8_1", 1}, {"crown", 1}};
    CHECK(big.bonuses().dr == 40.0f); // port: CAPS
}

TEST(eternal_old_ids_and_two_keystones_are_cleaned_on_load) {
    const std::string ep = "/tmp/mrpg7_test_eternal_old.json";
    {
        FILE* f = std::fopen(ep.c_str(), "w");
        std::fputs("{\"embers\": 4, \"earned\": 9, \"ranks\": {\"root\": 1, \"0_a\": 2, \"0_kA\": 1, \"0_kB\": 1, \"bogus\": 3, \"1_b\": 9}}", f);
        std::fclose(f);
    }
    EternalTree et;
    CHECK(load_eternal(ep, et));
    CHECK(et.rank("0a") == 2);
    CHECK(et.rank("0kA") + et.rank("0kB") == 1); // one path only
    CHECK(et.rank("1b") == 3);                    // never past its ranks
    CHECK(et.rank("bogus") == 0);
    std::remove(ep.c_str());
}

TEST(eternal_history_keeps_why_and_kind) {
    EternalTree et;
    et.add(1, "Trial complete, floors 1 to 50", "trial");
    et.add(3, "Hard complete, floors 1 to 100", "hard");
    et.add(1, "Archdemon Malgoroth dropped it on floor 99", "boss");
    et.add(0, "nothing", "boss");
    CHECK(et.embers == 5 && et.earned == 5);
    CHECK(et.st_trial == 1 && et.st_hard == 3 && et.st_boss == 1);
    CHECK(et.history.size() == 3 && et.history[0].why == "Archdemon Malgoroth dropped it on floor 99");
    const std::string ep = "/tmp/mrpg7_test_eternal_hist.json";
    CHECK(save_eternal(ep, et));
    EternalTree back;
    CHECK(load_eternal(ep, back));
    CHECK(back.history.size() == 3 && back.history[2].n == 1 && back.st_hard == 3);
    std::remove(ep.c_str());
}

TEST(eternal_bonuses_apply_to_world_and_shop) {
    EternalBonuses b;
    b.hp = 20;
    b.pot = 3;
    b.shop = 25;
    b.dmg = 50;

    World w0; w0.init_game(5, "Warrior", 1);
    World w1; w1.set_eternal(b); w1.init_game(5, "Warrior", 1);
    CHECK(w1.hero.max_hp == w0.hero.max_hp + 20);
    CHECK(w1.hero.pot == w0.hero.pot + 3);
    CHECK(w1.shop_cost(1) < w0.shop_cost(1));

    // Trial completion pays +1 Soul Ember
    World wt; wt.init_game(1, "Warrior", 49, "TRIAL");
    if (wt.goal_floor() == 50) {
        wt.next_floor();
        CHECK(wt.won);
        CHECK(wt.embers_waiting() == 1);
    }
}

TEST(daily_challenge_seed_scaling_and_persistence) {
    uint64_t s1 = daily_seed("2026-12-17");
    uint64_t s2 = daily_seed("2026-12-17");
    uint64_t s3 = daily_seed("2026-12-18");
    CHECK(s1 == s2);
    CHECK(s1 != s3);

    World wd; wd.init_game(s1, "Warrior", 1, "DAILY");
    CHECK(wd.goal_floor() == 30);
    CHECK(wd.mode_pay() == 2);
    CHECK(!wd.is_hell(51));
    CHECK(!wd.is_void(81));

    const std::string p = "/tmp/mrpg7_test_daily.json";
    std::remove(p.c_str());
    DailyState ds;
    CHECK(ds.begin(p, "2026-12-17", "Mage"));   // first try is ranked
    CHECK(!ds.begin(p, "2026-12-17", "Rogue")); // second try is practice
    DailyState ds2;
    CHECK(ds2.load_day(p, "2026-12-17"));
    CHECK(ds2.tries == 2 && ds2.cls == "Mage");
    std::remove(p.c_str());

    const std::string ep = "/tmp/mrpg7_test_eternal.json";
    std::remove(ep.c_str());
    EternalTree et; et.add(10, "test", "test"); et.learn("root");
    CHECK(save_eternal(ep, et));
    EternalTree et2;
    CHECK(load_eternal(ep, et2));
    CHECK(et2.embers == 9 && et2.rank("root") == 1);
    std::remove(ep.c_str());
}

// port: main.gd _pick_daily, the Daily Challenge stays shut until 25 Soul Embers went into Eternal Talents
TEST(daily_challenge_opens_after_25_embers_in_talents) {
    EternalTree et;
    CHECK(et.spent() == 0 && !daily_unlocked(et.spent()));
    CHECK(daily_locked_text(et.spent()) == "Spend 25 Soul Embers on Eternal Talents (0/25)");
    CHECK(!daily_unlocked(24) && daily_unlocked(25) && daily_unlocked(90));
    CHECK(daily_locked_text(7) == "Spend 25 Soul Embers on Eternal Talents (7/25)");
}

// Every Eternal bonus reaches the rule Godot gives it (7.0 left most of them doing nothing)
TEST(eternal_bonuses_reach_the_game_rules) {
    EternalBonuses b;
    b.crit = 5; b.ls = 2; b.critd = 30; b.cdr = 20; b.mpcost = 20; b.dash = 50; b.ult = 100; b.spell = 50;
    World w0; w0.init_game(9, "Mage", 1);
    World w; w.set_eternal(b); w.init_game(9, "Mage", 1);
    CHECK(std::fabs(w.hero.crit - (w0.hero.crit + 0.05f)) < 1e-5f);
    CHECK(std::fabs(w.hero.ls - (w0.hero.ls + 0.02f)) < 1e-5f);
    CHECK(std::fabs(w.crit_mult() - 2.05f) < 1e-5f);
    CHECK(std::fabs(w.skill_wait() - w0.skill_wait() * 0.8f) < 1e-4f);
    CHECK(std::fabs(w.skill_cost() - w0.skill_cost() * 0.8f) < 1e-4f);
    CHECK(std::fabs(w.dash_cd_full() - w0.dash_cd_full() * 0.5f) < 1e-4f);
    CHECK(std::fabs(w.spell_wait(0) - w0.spell_wait(0) * 0.8f) < 1e-4f);
    CHECK(std::fabs(w.spell_cost(0) - w0.spell_cost(0) * 0.8f) < 1e-4f);
    w.hero.ult = 0;
    w.charge_ult(10);
    CHECK(w.hero.ult == 20); // Gathering Storm and Astral Tide: +100% charge
}

TEST(eternal_second_wind_unbreakable_and_undying_hold_the_hero) {
    EternalBonuses b;
    b.maxhit = 30;
    World w; w.set_eternal(b); w.init_game(9, "Mage", 1);
    w.enemies.clear();
    w.hero.max_hp = w.hero.hp = 1000;
    w.hero.invuln = 0;
    w.damage_hero(5000, "test");
    CHECK(w.hero.hp >= 700); // Unbreakable: no blow takes more than 30%

    EternalBonuses c;
    c.cheat = 30; c.undying = 1;
    World v; v.set_eternal(c); v.init_game(9, "Mage", 1);
    v.enemies.clear();
    v.hero.max_hp = v.hero.hp = 100;
    v.true_damage(2.0f, "test");
    CHECK(v.hero.alive && v.hero.hp == 30); // Second Wind first
    v.hero.invuln = 0;
    v.true_damage(2.0f, "test");
    CHECK(v.hero.alive && v.hero.hp == 100); // then Undying, a full heal
    v.hero.invuln = 0;
    v.true_damage(2.0f, "test");
    CHECK(!v.hero.alive); // once per floor each
}

TEST(hell_void_and_cursed_floors_bring_more_and_better_gear) {
    CHECK(std::fabs(items::drop_chance(Source::Enemy, false, true, false) - 0.025f * 3.0f) < 1e-6f);
    CHECK(std::fabs(items::drop_chance(Source::Enemy, false, false, true) - 0.025f * 4.0f) < 1e-6f);
    CHECK(std::fabs(items::drop_chance(Source::Enemy, true, false, false) - 0.05f) < 1e-6f);
    auto plain = items::odds(Source::Enemy, 30), hell = items::odds(Source::Enemy, 30, 1.0f, false, true, false);
    CHECK(hell[4] > plain[4] * 10); // Legendary
    World w; w.init_game(9, "Mage", 3);
    CHECK(w.mut_drop_mult() == (w.has_mut("Silence") ? 2.0f : 1.0f));
    w.mutator = "Silence";
    CHECK(w.mut_drop_mult() == 2.0f);
    w.mutator = "Doom Clock";
    CHECK(w.mut_luck() == 60.0f);
}
