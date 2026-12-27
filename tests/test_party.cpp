// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Party marks (world.gd add_ping, net.gd callouts) and friends kept in a multiplayer save (net.gd roster).
#include "../src/core/save.h"
#include "../src/core/world.h"
#include "check.h"

TEST(pings_three_each_fade_and_follow_the_floor) {
    World w;
    w.init_game(4401, "Warrior", 1);
    w.party_join(2, "Lyra", "Mage");
    w.add_ping(1, 5.04f, 6.0f, "go");
    CHECK(w.pings.size() == 1);
    CHECK(w.pings[0].x == 5.0f); // snapped to 0.1
    CHECK(w.pings[0].nm == w.hero.name);
    w.add_ping(1, 6, 6, "foe");
    w.add_ping(1, 7, 6, "loot");
    w.add_ping(1, 8, 6, "help"); // a fourth one: the oldest of this hero goes
    CHECK(w.pings.size() == 3);
    CHECK(w.pings[0].k == "foe");
    w.add_ping(2, 9, 9, "go");     // a guest has its own three
    CHECK(w.pings.size() == 4);
    CHECK(w.pings.back().nm == "Lyra");
    w.add_ping(7, 9, 9, "go");     // nobody with that id
    w.add_ping(1, 9, 9, "dance");  // not a ping kind
    CHECK(w.pings.size() == 4);
    w.add_ping(1, -50, 1e9f, "go"); // kept inside the map
    CHECK(w.pings.back().x == 0.0f && w.pings.back().y == (float)w.map.h);
    // saved and sent to guests with the world
    World back;
    CHECK(load_text(save_text(w), back));
    CHECK(back.pings.size() == w.pings.size() && back.pings[0].k == w.pings[0].k);
    // 6 seconds
    Input none;
    for (int i = 0; i < 300; i++) w.tick(none);
    CHECK(!w.pings.empty());
    for (int i = 0; i < 80; i++) w.tick(none);
    CHECK(w.pings.empty());
    w.add_ping(1, 5, 5, "go");
    w.next_floor();
    CHECK(w.pings.empty());
    // a guest who leaves takes its marks along
    w.add_ping(2, 5, 5, "go");
    w.party_leave(2);
    CHECK(w.pings.empty());
}

TEST(shout_shows_over_the_hero) {
    World w;
    w.init_game(4402, "Cleric", 1);
    w.party_join(3, "Bram", "Paladin");
    w.shout(3, "Need healing");
    CHECK(w.log_line == "[Bram]: Need healing");
    CHECK(!w.floats.empty() && w.floats.back().text == "Need healing");
    size_t n = w.floats.size();
    w.shout(9, "nobody");
    CHECK(w.floats.size() == n);
}

TEST(friends_stay_in_the_multiplayer_save) {
    World w;
    w.init_game(4403, "Warrior", 1);
    w.hero.name = "Host";
    w.party_join(2, "Lyra", "Mage");
    w.party[0].lv = 9; w.party[0].max_hp = 77;
    w.party_join(3, "Bram", "Paladin");
    w.party_leave(3); // Bram's link dropped: kept for later
    CHECK(w.party.size() == 1 && w.party_away.size() == 1 && w.party_away[0].name == "Bram");
    SaveMeta m = read_meta(save_text(w));
    CHECK(m.name == "Host");
    CHECK(m.friends.size() == 2);
    CHECK(m.friends[0] == "Lyra Mage 9");
    // the host opens the save again: every friend waits until they join
    World back;
    CHECK(load_text(save_text(w), back));
    back.party_to_away();
    CHECK(back.party.empty() && back.party_away.size() == 2);
    // same name and class: the same hero comes back, with a new link id
    CHECK(back.party_join(5, "Lyra", "Mage") == 5);
    CHECK(back.party.size() == 1 && back.party[0].lv == 9 && back.party[0].max_hp == 77 && back.party[0].pid == 5);
    CHECK(back.party_away.size() == 1);
    // another class under the same name is a new hero
    back.party_join(6, "Bram", "Rogue");
    CHECK(back.party.back().cls == "Rogue" && back.party_away.size() == 1);
    // the first "Ally" placeholder of a link is replaced without being kept
    back.party_join(7, "Ally7", "Warrior");
    back.party_leave(7, false);
    for (const PartyHero& a : back.party_away) CHECK(a.name != "Ally7");
}

TEST(party_drops_are_for_everyone_and_never_stolen) {
    World w;
    w.init_game(4409, "Warrior", 5);
    w.enemies.clear();
    w.items.clear();
    w.map.reset(24, 14, tile::WALL);
    for (int y = 1; y < 13; y++) for (int x = 1; x < 23; x++) w.map.set(x, y, tile::FLOOR);
    w.hero.x = 5.5f; w.hero.y = 6.5f;
    w.hero.gold = 0; w.hero.pot = 0; w.hero.inv.clear();
    w.party_join(2, "Lyra", "Mage");
    w.party[0].x = 12.5f; w.party[0].y = 6.5f;
    w.party[0].gold = 0; w.party[0].pot = 0;
    w.party_ensure_full(w.party[0]);
    w.party[0].full.gold = 0; w.party[0].full.pot = 0; w.party[0].full.inv.clear();

    // 1. Boss kill drops separate gold, gear, and boss relics for BOTH Host and Guest
    Enemy boss{};
    boss.id = 99; boss.k = 'B'; boss.name = "Test Boss"; boss.boss = true; boss.boss_kind = 0;
    boss.x = 8.5f; boss.y = 6.5f; boss.hp = 1; boss.max_hp = 100;
    w.enemies.push_back(boss);
    w.hero.x = 7.8f; w.hero.y = 6.5f; w.hero.fx = 1.0f; w.hero.fy = 0.0f; w.hero.atk = 500;
    Input atk{}; atk.attack = true;
    w.tick(atk);
    CHECK(w.enemies.empty());
    CHECK(w.hero.relics == 1);
    CHECK(w.party[0].full.relics == 1);
    int host_g = 0, guest_g = 0, host_c = 0, guest_c = 0;
    for (const Item& it : w.items) {
        if (it.k == 'G' && it.owner_pid == 1) host_g++;
        if (it.k == 'G' && it.owner_pid == 2) guest_g++;
        if (it.k == '$' && it.owner_pid == 1) host_c++;
        if (it.k == '$' && it.owner_pid == 2) guest_c++;
    }
    CHECK(host_g >= 1 && guest_g >= 1);
    CHECK(host_c == 1 && guest_c == 1);

    // Host walks directly over boss drop spot: picks up ONLY Host's drops, Guest's stay untouched!
    Input idle{};
    w.hero.x = 8.5f; w.hero.y = 6.5f;
    w.tick(idle);
    CHECK(w.hero.gold > 0);
    int guest_left_g = 0, guest_left_c = 0;
    for (const Item& it : w.items) {
        if (it.k == 'G' && it.owner_pid == 2) guest_left_g++;
        if (it.k == '$' && it.owner_pid == 2) guest_left_c++;
    }
    CHECK(guest_left_g == guest_g && guest_left_c == 1);

    // Guest walks over the same spot: picks up Guest's own gold & gear!
    w.party[0].x = 8.5f; w.party[0].y = 6.5f;
    w.party_input(2, idle);
    CHECK(w.party[0].gold > 0);
    CHECK(w.items.empty());

    // 2. Shared floor pickups (gold, potion, chest, scroll): Host taking them does NOT steal them from Guest!
    w.hero.gold = 0; w.hero.pot = 0;
    w.party[0].gold = 0; w.party[0].pot = 0; w.party_ensure_full(w.party[0]);
    w.items.push_back(Item{'$', 10.5f, 6.5f, 50});
    w.items.push_back(Item{'!', 10.5f, 6.5f, 8});
    w.items.push_back(Item{'C', 10.5f, 6.5f, 75});
    Item scr{}; scr.k = 'S'; scr.x = 10.5f; scr.y = 6.5f; scr.mk = MAGIC_SPELLS[0].id;
    w.items.push_back(scr);

    w.hero.x = 10.5f; w.hero.y = 6.5f;
    w.tick(idle);
    CHECK(w.hero.gold == 125);
    CHECK(w.hero.pot == 1);
    CHECK(w.knows_school_spell(MAGIC_SPELLS[0].id));
    // All 4 shared items remain for Guest!
    int still_for_guest = 0;
    for (const Item& it : w.items)
        if (it.owner_pid == 0 && !w.item_taken(it, 2)) still_for_guest++;
    CHECK(still_for_guest >= 4);

    // Guest walks over the same tile: gets gold, potion, chest gold, and learns the scroll!
    w.party[0].x = 10.5f; w.party[0].y = 6.5f;
    w.party_input(2, idle);
    w.with_hero_pid(2, [&]() { CHECK(w.knows_school_spell(MAGIC_SPELLS[0].id)); });
    CHECK(w.party[0].gold == 125);
    CHECK(w.party[0].pot == 1);

    // 3. Secret Vault Shrine ('B') & Pylon ('Y') buff BOTH Host and Guest immediately!
    w.items.clear();
    w.hero.hp = 1; w.hero.pot = 0;
    w.party[0].hp = 1; w.party[0].pot = 0; w.party_ensure_full(w.party[0]);
    Item sh{}; sh.k = 'B'; sh.x = 6.5f; sh.y = 6.5f;
    Item py{}; py.k = 'Y'; py.x = 6.5f; py.y = 6.5f; py.mk = "power";
    w.items.push_back(sh);
    w.items.push_back(py);
    w.hero.x = 6.5f; w.hero.y = 6.5f;
    w.tick(idle);
    CHECK(w.hero.hp == w.hero.max_hp && w.hero.pot == 1 && w.hero.pyl == "power");
    CHECK(w.party[0].hp == w.party[0].max_hp && w.party[0].pot == 1 && w.party[0].full.pyl == "power");

    // 4. Bat Familiar never steals Guest's private gold drop
    w.items.clear();
    w.hero.has_pet = true; w.hero.pet_x = 14.5f; w.hero.pet_y = 6.5f;
    w.hero.x = 14.0f; w.hero.y = 6.5f;
    w.drop_gold({14.5f, 6.5f}, 99, 2); // Guest's private gold
    w.active_pid = 1;
    for (int i = 0; i < 30; i++) w.tick_pet();
    CHECK(!w.hero.pet_has_carry);
    CHECK(w.items.size() == 1 && w.items[0].owner_pid == 2 && w.items[0].v == 99);
}
