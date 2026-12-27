// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Save and load (port of save_mgr.gd and world.gd to_dict / from_dict).
#include "../src/core/bot.h"
#include "../src/core/daily.h"
#include "../src/core/save.h"
#include "check.h"

#include <cstdio>
#include <unistd.h>

static World played(const char* cls, uint64_t seed, int ticks, Bot& bot) {
    World w;
    w.init_game(seed, cls, 1);
    for (int t = 0; t < ticks; t++) w.tick(bot.think(w));
    return w;
}

TEST(json_reads_back_what_it_writes) {
    Json j = Json::object();
    j.o["n"] = Json::num(0.1f);
    j.o["s"] = Json::str("a \"quote\" and \\ and\nline");
    j.o["a"] = Json::array();
    j.o["a"].a.push_back(Json::boolean(true));
    j.o["a"].a.push_back(Json::num(-12345678));
    Json back;
    CHECK(Json::parse(j.dump(), back));
    CHECK((float)back.get("n")->n == 0.1f);
    CHECK(back.get("s")->s == j.o["s"].s);
    CHECK(back.get("a")->a.size() == 2 && back.get("a")->a[1].n == -12345678);
    Json bad;
    CHECK(!Json::parse("{\"x\": [1, 2", bad));
    CHECK(!Json::parse("", bad));
}

TEST(save_then_load_plays_exactly_the_same) {
    for (const char* cls : {"Warrior", "Summoner", "Mage"}) {
        Bot bot;
        World a = played(cls, 7, 9000, bot);
        std::string text = save_text(a);
        World b;
        CHECK(load_text(text, b));
        CHECK(save_text(b) == text); // nothing lost on the way
        Bot bot_b = bot;
        for (int t = 0; t < 6000; t++) { a.tick(bot.think(a)); b.tick(bot_b.think(b)); }
        CHECK_MSG(a.status_line() == b.status_line(), "%s\n  %s\n  %s", cls, a.status_line().c_str(), b.status_line().c_str());
        CHECK(save_text(a) == save_text(b));
    }
}

TEST(load_keeps_gear_ranks_and_explored_map) {
    Bot bot;
    World a = played("Rogue", 3, 20000, bot);
    a.hero.ab[0] = 3; a.hero.aug[0][AUG_WIDE] = 1;
    World b;
    CHECK(load_text(save_text(a), b));
    CHECK(b.hero.ab[0] == 3 && b.hero.aug[0][AUG_WIDE] == 1);
    CHECK(b.hero.gear[WEAPON].name == a.hero.gear[WEAPON].name && b.hero.inv.size() == a.hero.inv.size());
    CHECK(b.explored == a.explored && b.map.t == a.map.t);
    CHECK(b.floor_num == a.floor_num && b.enemies.size() == a.enemies.size());
}

TEST(broken_save_is_refused_and_world_untouched) {
    World w;
    w.init_game(5, "Warrior", 2);
    std::string before = save_text(w);
    CHECK(!load_text("not json", w));
    CHECK(!load_text("{\"world\": {\"map_w\": 10, \"map_h\": 10, \"tiles\": \"###\"}}", w));
    CHECK(!load_text("{\"meta\": {}}", w));
    CHECK(save_text(w) == before);
}

TEST(save_file_slot_and_meta) {
    char dir[] = "/tmp/mrpg7_save_XXXXXX";
    CHECK(mkdtemp(dir) != nullptr);
    World w;
    w.init_game(9, "Cleric", 4);
    std::string path = slot_path(dir, 2);
    CHECK(save_file(w, path));
    std::string text;
    CHECK(read_file(path, text));
    SaveMeta m = read_meta(text);
    CHECK(m.ok && m.floor == 4 && m.cls == "Cleric" && m.lv == 1);
    World b;
    CHECK(load_file(path, b) && b.floor_num == 4);
    CHECK(!load_file(slot_path(dir, 3), b)); // empty slot
    std::remove(path.c_str());
    rmdir(dir);
}

// port: the Daily Challenge has its own save (SaveMgr.DAILY_SLOT) that knows its day and whether it is the ranked run
TEST(daily_run_saves_its_day_and_ranked_flag) {
    char dir[] = "/tmp/mrpg7_daily_XXXXXX";
    CHECK(mkdtemp(dir) != nullptr);
    World w;
    w.init_game(daily_seed("2026-12-18"), "Rogue", 1, "DAILY");
    w.daily_day = "2026-12-18";
    w.daily_ranked = true;
    std::string path = daily_save_path(dir);
    CHECK(path != slot_path(dir, 1) && path != slot_path(dir, 2) && path != slot_path(dir, 3)); // never a solo slot
    CHECK(save_file(w, path));
    std::string text;
    CHECK(read_file(path, text));
    SaveMeta m = read_meta(text);
    CHECK(m.ok && m.mode == "DAILY" && m.day == "2026-12-18" && !m.won); // the slot screen resumes it on the same day
    World b;
    CHECK(load_file(path, b));
    CHECK(b.mode == "DAILY" && b.daily_day == "2026-12-18" && b.daily_ranked);
    // a run of another mode never carries a day or a ranked flag
    World e;
    e.init_game(5, "Mage", 1, "ENDLESS");
    e.daily_day = "2026-12-18";
    e.daily_ranked = true;
    CHECK(save_file(e, slot_path(dir, 1)));
    World eb;
    CHECK(load_file(slot_path(dir, 1), eb));
    CHECK(eb.daily_day.empty() && !eb.daily_ranked);
    std::remove(path.c_str());
    std::remove(slot_path(dir, 1).c_str());
    rmdir(dir);
}

TEST(dead_or_won_save_is_not_resumable) {
    World w;
    w.init_game(11, "Warrior", 5);
    SaveMeta alive_m = read_meta(save_text(w));
    CHECK(alive_m.ok && alive_m.alive && !alive_m.won && alive_m.resumable());

    w.hero.alive = false;
    SaveMeta dead_m = read_meta(save_text(w));
    CHECK(dead_m.ok && !dead_m.alive && !dead_m.resumable());

    w.hero.alive = true;
    w.won = true;
    SaveMeta won_m = read_meta(save_text(w));
    CHECK(won_m.ok && won_m.won && !won_m.resumable());
}
