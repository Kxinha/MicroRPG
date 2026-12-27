// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Floor events: Runes & Wardens (F25+), Portals (F40+), Mimics (F15+), Depth Milestones.
#include <cmath>
#include "../src/core/save.h"
#include "../src/core/world.h"
#include "check.h"

static World event_room(int floor = 25) {
    World w;
    w.init_game(19, "Warrior", floor);
    w.enemies.clear();
    w.items.clear();
    w.runes.clear();
    w.portals.clear();
    w.map.reset(35, 15, tile::WALL);
    for (int y = 1; y < 14; y++) for (int x = 1; x < 34; x++) w.map.set(x, y, tile::FLOOR);
    w.hero.x = 5.5f; w.hero.y = 5.5f; w.hero.fx = 1; w.hero.fy = 0;
    w.hero.hp = w.hero.max_hp = 200;
    w.hero.atk = 30;
    w.need_kills = 0;
    w.floor_kills = 0;
    w.mutator.clear();
    w.reaper = Reaper{};
    w.flow.clear();
    return w;
}

TEST(runes_lock_stairs_wake_wardens_and_light) {
    World w = event_room(25);
    w.runes.push_back(Rune{5.5f, 5.5f, 0, 0.0f});
    CHECK(w.runes_left() == 1);
    CHECK(!w.stairs_unlocked());

    // Stand on rune for 1.5 s (90 ticks) -> wakes Wardens
    for (int t = 0; t < 95; t++) w.tick(Input{});
    CHECK(w.runes[0].st == 1);
    CHECK(!w.enemies.empty());
    bool has_warden = false;
    for (const Enemy& e : w.enemies) if (e.rune == 0 && e.elite) has_warden = true;
    CHECK(has_warden);

    // Slay all wardens -> rune lights, chest drops, stairs unlock
    w.enemies.clear();
    w.tick(Input{});
    CHECK(w.runes[0].st == 2);
    CHECK(w.runes_left() == 0);
    CHECK(w.stairs_unlocked());
    CHECK(!w.items.empty());
}

TEST(portals_warp_hero_without_looping) {
    World w = event_room(40);
    w.portals.push_back(Portal{5.5f, 5.5f, 0});
    w.portals.push_back(Portal{25.5f, 5.5f, 0});
    w.tick(Input{});
    CHECK(std::fabs(w.hero.x - 25.5f) < 0.1f);
    CHECK(w.hero.ported);
    // Standing still does not bounce back
    w.tick(Input{});
    CHECK(std::fabs(w.hero.x - 25.5f) < 0.1f);
    // Stepping away clears ported
    w.hero.x = 27.0f;
    w.tick(Input{});
    CHECK(!w.hero.ported);
}

TEST(mimic_wakes_when_picked_up) {
    World w = event_room(18);
    w.items.push_back(Item{'C', 5.5f, 5.5f, 50, false, true, {}});
    w.tick(Input{});
    CHECK(w.items.empty());
    CHECK(w.enemies.size() == 1);
    CHECK(w.enemies[0].mim);
    CHECK(w.enemies[0].name == "Mimic");
}

TEST(depth_milestone_grants_once_and_saves) {
    World w;
    w.init_game(21, "Warrior", 49, "ENDLESS");
    int hp0 = w.hero.max_hp, atk0 = w.hero.atk, pot0 = w.hero.pot, tp0 = w.hero.tp;
    w.next_floor(); // floor 50 milestone!
    CHECK(w.floor_num == 50);
    CHECK(w.hero.max_hp > hp0);
    CHECK(w.hero.atk > atk0);
    CHECK(w.hero.pot == pot0 + 3);
    CHECK(w.hero.tp == tp0 + 3);
    CHECK(w.hero.ms.size() == 1 && w.hero.ms[0] == 50);

    // Calling check_milestone again does not double-grant
    int pot1 = w.hero.pot;
    w.check_milestone();
    CHECK(w.hero.pot == pot1);

    // Save/load preserves runes, portals, milestones
    w.runes.push_back(Rune{10.5f, 5.5f, 0, 0.5f});
    w.portals.push_back(Portal{12.5f, 5.5f, 0});
    std::string txt = save_text(w);
    World w2;
    CHECK(load_text(txt, w2));
    CHECK(w2.hero.ms.size() == 1 && w2.hero.ms[0] == 50);
    CHECK(w2.runes.size() == 1 && w2.portals.size() == 1);
}
