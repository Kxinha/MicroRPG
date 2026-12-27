// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Deep creatures (deep.gd), Hell stretches, and Void realm (voidrealm.gd).
#include <algorithm>
#include <cmath>
#include "../src/core/data.h"
#include "../src/core/save.h"
#include "../src/core/world.h"
#include "check.h"

TEST(hell_and_void_stretches_follow_mode_rules) {
    // Hard mode has 50% Hell chance past floor 50
    int hell_n = 0;
    for (uint64_t s = 1; s <= 40; s++) {
        World w; w.init_game(s, "Warrior", 51, "HARD");
        if (w.is_hell(51)) hell_n++;
    }
    CHECK(hell_n >= 10 && hell_n <= 30);

    // Find a seed where floor 51 is Hell in TRIAL: goal extends to 60
    uint64_t hseed = 0;
    for (uint64_t s = 1; s <= 500; s++) {
        World w; w.init_game(s, "Warrior", 51, "TRIAL");
        if (w.is_hell(51)) { hseed = s; break; }
    }
    CHECK(hseed > 0);
    World wt; wt.init_game(hseed, "Warrior", 51, "TRIAL");
    CHECK(wt.biome_idx() == HELL_BIOME);
    CHECK(wt.goal_floor() == 60);
    CHECK(wt.biome_hp() > 1.5f);
    CHECK(wt.biome_pay() == 2.0f);

    // Find a seed where floor 81 is Void in ENDLESS
    uint64_t vseed = 0;
    for (uint64_t s = 1; s <= 1000; s++) {
        World w; w.init_game(s, "Warrior", 81, "ENDLESS");
        if (w.is_void(81)) { vseed = s; break; }
    }
    CHECK(vseed > 0);
    World wv; wv.init_game(vseed, "Warrior", 81, "ENDLESS");
    CHECK(wv.biome_idx() == VOID_BIOME);
    CHECK(wv.dark);
    CHECK(wv.biome_pay() == 3.0f);
}

TEST(undying_knight_cheats_death_once) {
    World w; w.init_game(7, "Warrior", 1);
    Enemy m; m.id = 1; m.k = 'm'; m.name = "Undying Knight"; m.hp = 0; m.max_hp = 100;
    CHECK(w.deep_cheats_death(m));
    CHECK(m.risen);
    CHECK(m.hp == 50);
    m.hp = 0;
    CHECK(!w.deep_cheats_death(m));
}

TEST(elder_boss_and_void_essence_drops_and_save) {
    CHECK(is_elder_floor(195));
    CHECK(elder_boss_kind(195) == 12);
    CHECK(elder_boss_kind(295) == 13);

    World w; w.init_game(7, "Warrior", 1);
    Enemy serv; serv.k = 'y'; serv.x = 5.5f; serv.y = 5.5f;
    // Run enough rolls that Hollow Ash (index 0) drops
    for (int i = 0; i < 30; i++) w.void_on_kill(serv);
    CHECK(w.hero.ve[0] > 0);

    std::string txt = save_text(w);
    World w2;
    CHECK(load_text(txt, w2));
    CHECK(w2.hero.ve[0] == w.hero.ve[0]);
}

TEST(void_dark_pulse_hurts_unless_near_lit_brazier) {
    uint64_t vseed = 0;
    for (uint64_t s = 1; s <= 1000; s++) {
        World w; w.init_game(s, "Warrior", 81, "ENDLESS");
        if (w.is_void(81)) { vseed = s; break; }
    }
    CHECK(vseed > 0);
    World w; w.init_game(vseed, "Warrior", 81, "ENDLESS");
    w.enemies.clear();
    w.lit.clear();
    w.hero.hp = w.hero.max_hp = 200;
    w.void_t = 0.01f;
    w.tick_void_pulse();
    CHECK(w.hero.hp < 200);

    // Near a lit brazier: sheltered!
    int hp1 = w.hero.hp;
    w.lit.push_back({(int)w.hero.x, (int)w.hero.y});
    w.void_t = 0.01f;
    w.tick_void_pulse();
    CHECK(w.hero.hp == hp1);
}

namespace {
uint64_t void_seed() { // a run whose floors 81 to 89 are the Void
    for (uint64_t s = 1; s <= 3000; s++) {
        World w; w.init_game(s, "Warrior", 81, "ENDLESS");
        if (w.is_void(81)) return s;
    }
    return 0;
}

// a lone boss of kind bk next to the hero, awake, its special due on the next tick
Enemy& lone_boss(World& w, int bk) {
    w.enemies.clear(); w.shots.clear(); w.zones.clear();
    w.hero.hp = w.hero.max_hp = 100000;
    for (int y = (int)w.hero.y - 6; y <= (int)w.hero.y + 6; y++) // an open hall, so no mark falls on a wall
        for (int x = (int)w.hero.x - 6; x <= (int)w.hero.x + 6; x++)
            if (x > 0 && y > 0 && x < w.map.w - 1 && y < w.map.h - 1) w.map.set(x, y, tile::FLOOR);
    Enemy b; b.id = 999; b.k = 'B'; b.boss = true; b.boss_kind = bk; b.ai = Ai::Boss; b.name = std::string(boss_def(bk).name);
    b.hp = b.max_hp = 100000; b.atk = 10; b.spd = 0.0f;
    b.x = w.hero.x + 1.5f; b.y = w.hero.y; b.chase = true;
    b.sp_t = 0.01f; b.zn_t = 0.01f; b.mech_t = 999.0f;
    w.enemies.push_back(b);
    return w.enemies.back();
}
} // namespace

// bug: Godot puts lords on every floor of the Void (2 on x5 and x9), each with two servants and
// an arena lit by fallen stars; the port only had one random lord on x5 and x9 and no stars
TEST(every_floor_of_the_void_has_its_lords_servants_and_stars) {
    uint64_t vs = void_seed();
    CHECK(vs > 0);
    for (int fl : {81, 85, 89}) {
        World w; w.init_game(vs, "Warrior", fl, "ENDLESS");
        CHECK(w.is_void(fl) && w.is_boss_floor(fl));
        std::vector<int> lords;
        const Enemy* nhal = nullptr; const Enemy* other = nullptr;
        for (const Enemy& e : w.enemies)
            if (e.k == 'B') {
                lords.push_back(e.boss_kind);
                if (e.boss_kind == VOID_LORD) nhal = &e; else other = &e;
            }
        CHECK((int)lords.size() == void_boss_count(1, fl % 10 == 5 || fl % 10 == 9));
        for (int bk : lords) CHECK(bk >= VOID_WARDEN && bk < VOID_WARDEN + VOID_LORDS_N);
        CHECK((nhal != nullptr) == (fl == 89)); // Nhal'Zeth only rules the end of the Void
        if (nhal && other) CHECK(nhal->max_hp > other->max_hp * 18 / 10);
        std::vector<int> sorted = lords;
        std::sort(sorted.begin(), sorted.end());
        CHECK(std::adjacent_find(sorted.begin(), sorted.end()) == sorted.end()); // all different
        for (int bk : lords) {
            int servants = 0;
            for (const Enemy& e : w.enemies) servants += e.k == boss_def(bk).minion;
            CHECK(servants >= 2);
        }
        int stars = 0;
        for (int y = 0; y < w.map.h; y++)
            for (int x = 0; x < w.map.w; x++) stars += w.map.at(x, y) == tile::STAR;
        CHECK(stars >= 6);
        CHECK(w.lit.size() >= (size_t)stars); // stars light the dark like braziers
    }
}

// bug: the Void pulse came every 18 s on lord floors (Godot 25.2) and never warned
TEST(void_pulse_warns_and_waits_longer_on_lord_floors) {
    uint64_t vs = void_seed();
    World w; w.init_game(vs, "Warrior", 82, "ENDLESS");
    w.lit.clear();
    w.void_t = 3.01f;
    w.tick_void_pulse();
    CHECK(w.log_line == "The Void stirs. Get to the light");
    int hp0 = w.hero.hp = w.hero.max_hp;
    w.void_t = 0.001f;
    w.tick_void_pulse();
    CHECK(w.hero.hp < hp0);
    CHECK(std::abs(w.void_t - 18.0f * 1.4f) < 0.05f);
}

// bug: every boss deeper than Hell used the Archdemon's attacks and knights, and the elders and
// lords had made up names and attacks; Godot gives each its own
TEST(deep_bosses_fight_with_their_own_kind) {
    CHECK(std::string(boss_def(FIRST_ELDER).name) == "Ysgarth the World Serpent");
    CHECK(std::string(boss_def(FIRST_ELDER + 3).special) == "gravity");
    CHECK(std::string(boss_def(VOID_LORD).name) == "Nhal'Zeth the Unmaker");
    CHECK(std::string(boss_def(VOID_WARDEN + 5).name) == "Mother of Static");
    World w; w.init_game(7, "Warrior", 1);
    lone_boss(w, FIRST_ELDER); // coils: 12 scales, no knights
    for (int i = 0; i < 3; i++) w.tick(Input{});
    int shots = 0, knights = 0;
    for (const Shot& s : w.shots) shots += !s.from_hero;
    for (const Enemy& e : w.enemies) knights += e.k == 'Y';
    CHECK(shots >= 12);
    CHECK(knights == 0);
    CHECK(w.zones.size() >= 20); // the wave: three rings of marks

    World v; v.init_game(7, "Warrior", 1);
    lone_boss(v, VOID_WARDEN + 2); // The Choir Without Throats calls its Singing Mouths
    for (int i = 0; i < 3; i++) v.tick(Input{});
    int mouths = 0;
    for (const Enemy& e : v.enemies) mouths += e.k == 'C';
    CHECK(mouths >= 1);
}

// bug: the Archdemon and the elders had the life of a plain boss (Godot 1.7x and 1.5x)
TEST(the_archdemon_and_the_elders_are_tougher_bosses) {
    auto plain_boss_hp = [](const World& w) {
        float grow = 1.0f + 0.65f * std::clamp((float)(w.floor_num - 1) / 24.0f, 0.0f, 1.0f);
        return (9.0f + (float)w.floor_num * 2.5f) * w.hp_scale() * grow * w.boss_life() * w.depth_hp();
    };
    auto boss_of = [](const World& w) -> const Enemy* {
        for (const Enemy& e : w.enemies) if (e.k == 'B') return &e;
        return nullptr;
    };
    bool hell_done = false, elder_done = false;
    for (uint64_t s = 1; s <= 400 && !(hell_done && elder_done); s++) {
        if (!hell_done) {
            World w; w.init_game(s, "Warrior", 59, "ENDLESS");
            if (w.is_hell_end(59)) {
                const Enemy* b = boss_of(w);
                CHECK(b && b->boss_kind == ARCHDEMON);
                if (b) CHECK(std::abs((float)b->max_hp / (plain_boss_hp(w) * 1.7f * 1.6f) - 1.0f) < 0.02f);
                hell_done = true;
            }
        }
        if (!elder_done) {
            World w; w.init_game(s, "Warrior", 195, "ENDLESS");
            if (!w.cursed_stretch()) {
                const Enemy* b = boss_of(w);
                CHECK(b && b->boss_kind == FIRST_ELDER);
                if (b) CHECK(std::abs((float)b->max_hp / (plain_boss_hp(w) * 1.5f) - 1.0f) < 0.02f);
                elder_done = true;
            }
        }
    }
    CHECK(hell_done && elder_done);
}

// bug: the toughness of the deep kinds and the veteran ranks came after the cap, so deep down a
// plain monster could have more life than the boss of its floor (Godot caps them at half)
TEST(no_plain_monster_has_more_than_half_a_boss_life) {
    World w; w.init_game(11, "Warrior", 1505, "ENDLESS");
    const Enemy* boss = nullptr;
    for (const Enemy& e : w.enemies) if (e.k == 'B' && (!boss || e.max_hp < boss->max_hp)) boss = &e;
    CHECK(boss != nullptr);
    if (!boss) return;
    int veterans = 0;
    for (const Enemy& e : w.enemies) {
        if (e.boss || e.k == 'Q' || e.nem > 0 || e.mim) continue;
        veterans += e.rk > 0;
        CHECK(e.max_hp <= boss->max_hp / 2 + 2);
    }
    CHECK(veterans > 0);
}
