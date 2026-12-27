// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Local Ranking (ranking.gd), Online Outbox (online.gd), and Character Roster (chars.gd).
#include <cstdio>
#include "../src/core/chars.h"
#include "../src/core/ranking.h"
#include "../src/core/world.h"
#include "check.h"

TEST(ranking_submit_sort_update_and_persist) {
    Ranking rk;
    std::string p = "/tmp/mrpg7_test_rank.json";
    std::remove(p.c_str());
    rk.path = p;

    RankEntry a{"r1", "Hero", "Warrior", 20, 15, 200, 3, 0, "ENDLESS", false, ""};
    RankEntry b{"r2", "Hero", "Mage", 10, 12, 100, 1, 1, "ENDLESS", false, ""}; // asc 1 -> score 110 > 20
    CHECK(rk.submit(a, "2026-12-17") == 1);
    CHECK(rk.submit(b, "2026-12-17") == 1);
    CHECK(rk.top.size() == 2);
    CHECK(rk.top[0].run == "r2");

    // Updating same run with higher floor improves its row without duplicating
    a.floor = 120;
    CHECK(rk.submit(a, "2026-12-17") == 1);
    CHECK(rk.top.size() == 2);
    CHECK(rk.top[0].run == "r1");

    Ranking rk2;
    CHECK(rk2.load(p));
    CHECK(rk2.top.size() == 2);
    CHECK(rk2.top[0].floor == 120);
    std::remove(p.c_str());
}

TEST(online_outbox_dedup_and_ack) {
    OnlineOutbox ob;
    std::string p = "/tmp/mrpg7_test_outbox.json";
    std::remove(p.c_str());
    ob.load(p, "https://rank.example.com/");
    CHECK(ob.enabled());

    OnlineScore s{"endless", "0123456789abcdef", "kxinha", "Hero", "Rogue", 30, 30, 500, 22};
    CHECK(ob.enqueue(s));
    s.score = 20;
    CHECK(!ob.enqueue(s)); // worse score ignored
    s.score = 45;
    CHECK(ob.enqueue(s));

    OnlineOutbox ob2;
    CHECK(ob2.load(p, "https://rank.example.com"));
    CHECK(ob2.queue["endless"].score == 45);
    ob2.ack("endless");
    CHECK(ob2.queue.empty());
    std::remove(p.c_str());
}

TEST(char_roster_create_store_restore_and_delete) {
    CharRoster cr;
    std::string p = "/tmp/mrpg7_test_chars.json";
    std::remove(p.c_str());
    cr.path = p;
    cr.user = CharRoster::clean_user("kxinha!@#");
    CHECK(cr.user == "kxinha");

    std::string cid = cr.create("Aldric", "Paladin");
    CHECK(!cid.empty());
    CHECK(cr.create("aldric", "Warrior").empty()); // duplicate name rejected

    World w;
    w.init_game(901, "Paladin", 14);
    w.hero.lv = 12;
    w.hero.gold = 1234;
    CHECK(cr.store(cid, w));

    CharRoster cr2;
    CHECK(cr2.load(p));
    CHECK(cr2.list.size() == 1);
    CHECK(cr2.list[0].lv == 12);
    World w2;
    CHECK(cr2.restore(cid, w2));
    CHECK(w2.hero.lv == 12);
    CHECK(w2.hero.gold == 1234);

    CHECK(cr2.remove(cid));
    CHECK(cr2.list.empty());
    std::remove(p.c_str());
}

// port: chars.gd clean_user, what the online ranking takes as a player name (worker.js user rule)
TEST(user_name_keeps_accents_and_counts_letters) {
    CHECK(CharRoster::clean_user("João_Zé.") == "João_Zé.");
    CHECK(CharRoster::clean_user("ana maria!") == "anamaria");
    CHECK(CharRoster::clean_user("a😀b€c") == "abc"); // emoji and other scripts go
    CHECK(CharRoster::clean_user("ÁÁÁÁÁÁÁÁÁÁÁÁÁÁÁÁÁÁ") == "ÁÁÁÁÁÁÁÁÁÁÁÁÁÁÁÁ"); // 16 letters, 32 bytes
}
