// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Bat Familiar pet (loot.gd), Secret Vaults, Trial Altar, and Ascension (world.gd).
#include "../src/core/save.h"
#include "../src/core/world.h"
#include "check.h"

TEST(pet_buy_fetch_and_rescue_legendary) {
    World w;
    w.init_game(801, "Warrior", 10); // Sanctuary F10
    const Item* perch = nullptr;
    for (const Item& it : w.items) if (it.k == 'T') { perch = &it; break; }
    CHECK(perch != nullptr);

    w.hero.x = perch->x; w.hero.y = perch->y;
    w.hero.gold = w.pet_cost();
    CHECK(w.buy_pet());
    CHECK(w.hero.has_pet);
    CHECK(w.stat("pets") == 1);

    // Move to combat floor, drop gold nearby, pet fetches and delivers it
    w.floor_num = 11;
    w.gen_floor();
    w.enemies.clear();
    w.items.clear();
    Item coin{}; coin.k = '$'; coin.x = w.hero.x + 2.0f; coin.y = w.hero.y; coin.v = 77;
    w.items.push_back(coin);
    int g0 = w.hero.gold;
    for (int i = 0; i < 120; i++) w.tick_pet();
    CHECK(w.hero.gold == g0 + 77);
    CHECK(w.stat("pet") == 1);

    // Legendary gear left far on floor is rescued on next_floor()
    Item leg{}; leg.k = 'G'; leg.x = w.hero.x + 20.0f; leg.y = w.hero.y;
    leg.gear = w.make_item(RING, 4, "ring");
    w.items.push_back(leg);
    w.next_floor();
    CHECK(w.stat("pet") >= 2);
}

TEST(trial_altar_charges_waves_and_finishes) {
    World w;
    w.init_game(802, "Warrior", 10);
    w.is_safe = false;
    w.enemies.clear();
    w.trial = TrialAltar{true, w.hero.x, w.hero.y, 0.0f, 0, 0};
    for (int i = 0; i < 95; i++) w.tick_trial(); // 1.5 s charge
    CHECK(w.trial.wave == 1);
    CHECK(!w.enemies.empty());

    // Clear all 3 waves
    for (int wave = 1; wave <= 3; wave++) {
        w.enemies.clear();
        w.tick_trial();
    }
    CHECK(!w.trial.present);
    CHECK(w.stat("trial") == 1);
}

TEST(ascension_at_floor_100_endless_and_secret_door) {
    World w;
    w.init_game(803, "Warrior", 100, "ENDLESS");
    CHECK(w.is_safe);
    int atk0 = w.hero.atk;
    CHECK(w.buy_upgrade(7)); // Ascend
    CHECK(w.hero.asc == 1);
    CHECK(w.hero.atk == atk0 + 5);
    CHECK(w.floor_num == 1);

    // Opening a secret wall '%' turns it into floor '.'
    int sx = (int)w.hero.x + 1, sy = (int)w.hero.y;
    w.map.set(sx, sy, tile::SECRET);
    Input in{}; in.door = true;
    w.tick(in);
    CHECK(w.map.at(sx, sy) == tile::FLOOR);

    // Save/load preserves asc & has_pet
    w.hero.has_pet = true;
    std::string txt = save_text(w);
    World w2;
    CHECK(load_text(txt, w2));
    CHECK(w2.hero.asc == 1);
    CHECK(w2.hero.has_pet);
}
