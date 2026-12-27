// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Fog of war and shadow cast sight (port of world.gd _see_all, _see_from, _cast).
#include "../src/core/world.h"
#include "check.h"

static World room(bool dark) {
    World w;
    w.init_game(3, "Warrior", 4);
    w.enemies.clear();
    w.items.clear();
    w.map.reset(30, 11, tile::WALL);
    for (int y = 1; y < 10; y++) for (int x = 1; x < 29; x++) w.map.set(x, y, tile::FLOOR);
    w.hero.x = 5.5f; w.hero.y = 5.5f;
    w.dark = dark;
    w.is_safe = false;
    w.explored.clear();
    w.vis_key.clear();
    w.refresh_visibility();
    return w;
}

TEST(sight_reaches_its_radius_and_no_farther) {
    World w = room(true); // dark: max(3, vis - 2)
    int s = w.sight();
    CHECK(w.is_visible(5 + s, 5));
    CHECK(!w.is_visible(5 + s + 1, 5));
    CHECK(w.is_visible(5, 5));
}

TEST(walls_cast_shadows) {
    World w = room(false);
    for (int y = 3; y <= 7; y++) w.map.set(8, y, tile::WALL); // a wall in front of the hero
    w.refresh_visibility();
    CHECK(w.is_visible(8, 5));   // the wall itself is seen
    CHECK(!w.is_visible(10, 5)); // what hides behind it is not
    CHECK(w.is_visible(5, 9));
}

TEST(explored_tiles_are_remembered_and_a_new_floor_forgets) {
    World w = room(true);
    CHECK(w.is_explored(7, 5));
    w.hero.x = 25.5f;
    w.tick(Input{});
    CHECK(!w.is_visible(7, 5) && w.is_explored(7, 5));
    w.next_floor();
    int seen = 0;
    for (uint8_t e : w.explored) seen += e;
    CHECK(seen < (int)w.explored.size() / 2);
}

TEST(lit_brazier_lights_the_dark_around_it) {
    World w = room(true);
    CHECK(!w.is_visible(20, 5));
    w.map.set(20, 5, tile::BRAZIER_LIT);
    w.refresh_visibility();
    CHECK(w.is_visible(20, 5) && w.is_visible(23, 5));
    CHECK(!w.is_visible(26, 5)); // 5 tiles of light
}

TEST(walking_on_a_brazier_lights_it_and_the_sight_follows) {
    World w = room(true);
    w.map.set(5, 5, tile::BRAZIER);
    w.tick(Input{});
    CHECK(w.lit.size() == 1);
}

TEST(sanctuary_is_seen_whole) {
    World w;
    w.init_game(3, "Warrior", 10);
    CHECK(w.is_safe);
    CHECK(w.is_visible(1, 1) && w.is_explored(w.map.w - 2, w.map.h - 2));
}

TEST(the_sight_is_reused_while_the_hero_stays_on_its_tile) {
    World w = room(false);
    int rev = w.vis_rev;
    w.hero.x = 5.9f; w.refresh_visibility();
    CHECK(w.vis_rev == rev);
    w.hero.x = 6.1f; w.refresh_visibility();
    CHECK(w.vis_rev == rev + 1);
}

TEST(party_heroes_reveal_fog_of_war) {
    World w = room(true);
    // Far right end of the dark room is completely unseen by the host at x=5.5
    CHECK(!w.is_visible(24, 5) && !w.is_explored(24, 5));
    CHECK(w.party_join(2, "Kxinha", "Shaman") == 2);
    w.party[0].x = 24.5f; w.party[0].y = 5.5f;
    int rev0 = w.vis_rev;
    w.refresh_visibility();
    CHECK(w.vis_rev == rev0 + 1);
    CHECK(w.is_visible(24, 5) && w.is_explored(24, 5));
    CHECK(w.is_visible(26, 5) && w.is_explored(26, 5));
    // Moving the guest to a new tile refreshes visibility and explores ahead
    w.party[0].x = 26.5f;
    w.refresh_visibility();
    CHECK(w.vis_rev == rev0 + 2);
    CHECK(w.is_visible(28, 5) && w.is_explored(28, 5));
}
