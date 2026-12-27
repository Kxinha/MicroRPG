// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Bounties (bounties.gd), Nemesis (nemesis.gd), Run Goals (goals.gd), Sanctuary Market (market.gd).
#include <cstdio>
#include "../src/core/goals.h"
#include "../src/core/save.h"
#include "../src/core/world.h"
#include "check.h"

TEST(bounty_wanted_sober_and_cache_payout) {
    World w;
    w.init_game(601, "Warrior", 6);
    w.bounty = Bounty{"wanted", 1, 0, 99, 0.0f, 0.0f, false, false};
    Enemy e{}; e.id = 99; e.hp = 0; e.wanted = true; e.x = w.hero.x; e.y = w.hero.y;
    int g0 = w.hero.gold;
    w.bounty_on_kill(e);
    CHECK(w.bounty.done);
    CHECK(w.stat("bounties") == 1);
    CHECK(w.hero.gold > g0);

    // Sober bounty fails when drinking a potion
    w.bounty = Bounty{"sober", 1, 0, 0, 0.0f, 0.0f, false, false};
    w.bounty_on_potion();
    CHECK(w.bounty.fail);
}

TEST(nemesis_borns_returns_two_floors_later_and_pays) {
    World w;
    w.init_game(602, "Warrior", 6);
    w.enemies.clear();
    Enemy e{};
    e.id = 77; e.k = 'S'; e.name = "Swift Skeleton"; e.affix = "Swift"; e.elite = true;
    e.hp = e.max_hp = 50; e.x = w.hero.x + 1.0f; e.y = w.hero.y;
    w.enemies.push_back(e);

    w.nemesis_on_down("Swift Skeleton");
    CHECK(w.nemesis.active);
    CHECK(w.nemesis.due == 8);
    CHECK(w.nemesis.lv == 1);

    // Move to floor 8: nemesis spawns
    w.floor_num = 8;
    w.gen_floor();
    Enemy* nem = nullptr;
    for (Enemy& x : w.enemies) if (x.nem > 0) { nem = &x; break; }
    CHECK(nem != nullptr);

    // Slaying it pays boss drops & gold and clears nemesis
    Enemy copy = *nem;
    w.nemesis_on_kill(copy);
    CHECK(!w.nemesis.active);
    CHECK(w.stat("nemesis") == 1);
    CHECK(w.stat("nemesis_lv") == 1);
}

TEST(run_goals_roll_pay_embers_with_bonus_and_persist) {
    World w;
    w.init_game(603, "Warrior", 1);
    RunGoals g;
    EternalTree et;
    std::string p = "/tmp/mrpg7_test_goals.json";
    std::remove(p.c_str());
    g.path = p;

    g.sync(w.map_seed);
    CHECK(g.rolled);
    CHECK(g.check(w, &et) == 0);

    // Satisfy all 3 goals
    w.hero.kills = 99999; w.hero.boss_kills = 999; w.hero.lv = 2000;
    w.floor_num = 2000; w.curse_won = 50;
    for (const char* k : {"bounties", "gamble", "nemesis", "gems", "pylons", "pacts"}) w.stat_add(k, 500);
    int paid = g.check(w, &et);
    CHECK(paid == 3 + GOAL_BONUS_EMBERS);
    CHECK(et.embers == 5);
    CHECK(g.total == 3);

    RunGoals g2;
    CHECK(g2.load(p));
    CHECK(g2.total == 3);
    CHECK(g2.rank() == 1);
    std::remove(p.c_str());
}

TEST(sanctuary_market_hall_pedestals_buy_gear_and_scrolls) {
    World w;
    w.init_game(604, "Warrior", 10);
    CHECK(w.is_safe);
    CHECK(w.mkt_w == 16);
    int peds = 0, scrolls = 0;
    const Item* gear_ped = nullptr;
    const Item* scroll_ped = nullptr;
    for (const Item& it : w.items) {
        if (it.k == 'M') {
            peds++;
            if (!it.mk.empty()) { scrolls++; if (!scroll_ped) scroll_ped = &it; }
            else if (!gear_ped) gear_ped = &it;
        }
    }
    CHECK(peds == 20);
    CHECK(scrolls == 2);
    CHECK(gear_ped != nullptr && scroll_ped != nullptr);

    w.hero.gold = 999999;
    w.hero.x = scroll_ped->x; w.hero.y = scroll_ped->y;
    std::string sp_id = scroll_ped->mk;
    CHECK(w.use_market());
    CHECK(w.knows_school_spell(sp_id));
    CHECK(w.stat("market") == 1);

    // Save/load preserves market hall
    std::string txt = save_text(w);
    World w2;
    CHECK(load_text(txt, w2));
    CHECK(w2.mkt_w == 16);
}
