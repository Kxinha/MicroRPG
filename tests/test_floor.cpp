// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Floor generation: same seed same map, everything reachable, sizes follow the Godot curve.
#include <deque>
#include "../src/core/world.h"
#include "check.h"

static std::vector<int> reach_from(const World& w, V2i s) {
    std::vector<int> seen((size_t)(w.map.w * w.map.h), 0);
    std::deque<V2i> q{s};
    seen[(size_t)(s.y * w.map.w + s.x)] = 1;
    const V2i n4[4] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    while (!q.empty()) {
        V2i c = q.front(); q.pop_front();
        for (V2i n : n4) {
            int x = c.x + n.x, y = c.y + n.y;
            if (!w.map.inside(x, y) || !tile::passable(w.map.at(x, y))) continue;
            int& v = seen[(size_t)(y * w.map.w + x)];
            if (v) continue;
            v = 1; q.push_back({x, y});
        }
    }
    return seen;
}

TEST(same_seed_same_floor) {
    for (int fl : {1, 3, 7, 15, 42, 61, 99, 150}) {
        World a, b;
        a.init_game(777, "Warrior", fl);
        b.init_game(777, "Warrior", fl);
        CHECK_MSG(a.map.t == b.map.t, "floor %d differs", fl);
        CHECK(a.enemies.size() == b.enemies.size());
        CHECK(a.items.size() == b.items.size());
    }
}

TEST(other_seed_other_floor) {
    World a, b;
    a.init_game(1, "Warrior", 5);
    b.init_game(2, "Warrior", 5);
    CHECK(a.map.t != b.map.t);
}

TEST(everything_reachable) {
    for (uint64_t seed : {1ull, 1337ull, 99ull, 4242ull, 31337ull}) {
        for (int fl = 1; fl <= 120; fl++) {
            World w;
            w.init_game(seed, "Warrior", fl);
            V2i h{(int)w.hero.x, (int)w.hero.y};
            CHECK_MSG(!w.map.solid(h.x, h.y), "seed %llu F%d hero spawns in a wall", (unsigned long long)seed, fl);
            auto seen = reach_from(w, h);
            CHECK_MSG(seen[(size_t)(w.stairs.y * w.map.w + w.stairs.x)], "seed %llu F%d stairs unreachable", (unsigned long long)seed, fl);
            for (const Enemy& e : w.enemies) {
                int x = (int)e.x, y = (int)e.y;
                CHECK_MSG(!w.map.solid(x, y), "seed %llu F%d enemy in a wall", (unsigned long long)seed, fl);
                CHECK_MSG(seen[(size_t)(y * w.map.w + x)], "seed %llu F%d enemy %c unreachable at %d,%d", (unsigned long long)seed, fl, e.k, x, y);
            }
        }
    }
}

TEST(sizes_follow_godot_curve) {
    World w;
    w.init_game(1, "Warrior", 1);
    CHECK(w.floor_size(1).x == 22 && w.floor_size(1).y == 16);  // 22 + round(0.4), 16 + round(0.28)
    CHECK(w.floor_size(49).x == 42 && w.floor_size(49).y == 30); // 22 + round(19.6), 16 + round(13.72)
    CHECK(w.floor_size(10).x == 40 && w.floor_size(10).y == 14); // sanctuary (24) + market hall (16) // sanctuary
    CHECK(w.floor_size(101).x == 125); // 27 + int((100^0.75 + 1.1 (sqrt 6 - sqrt 5)) * 3.1)
    CHECK(w.floor_size(5000).x <= 320 && w.floor_size(5000).y <= 220);
}

TEST(boss_floors_have_a_boss) {
    for (int fl : {5, 9, 15, 19, 25, 49}) {
        World w;
        w.init_game(1337, "Warrior", fl);
        CHECK_MSG(w.boss_alive(), "no boss on F%d", fl);
    }
    World w;
    w.init_game(1337, "Warrior", 4);
    CHECK(!w.boss_alive());
}

TEST(sanctuary_is_safe) {
    World w;
    w.init_game(1337, "Warrior", 10);
    CHECK(w.is_safe);
    CHECK(w.enemies.empty());
    CHECK(w.stairs_unlocked());
}

TEST(stairs_open_after_quota) {
    World w;
    w.init_game(5, "Warrior", 2);
    CHECK(!w.stairs_unlocked());
    CHECK(w.need_kills > 0 && w.need_kills <= (int)w.enemies.size());
}
