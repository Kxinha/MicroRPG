// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Sanctuary shop and bag actions (port of world.gd shop_cost, buy_upgrade, sell_*, equip_inv_item, sort_inv).
#include "../src/core/bot.h"
#include "../src/core/world.h"
#include "check.h"

static World sanctuary(const char* cls = "Warrior") {
    World w;
    w.init_game(1, cls, 10);
    return w;
}

TEST(shop_costs_match_godot) {
    World w = sanctuary();
    CHECK(w.shop_cost(1) == 15);
    CHECK(w.shop_cost(2) == 15);
    CHECK(w.shop_cost(3) == 20);
    CHECK(w.shop_cost(4) == 30);
    CHECK(w.shop_cost(5) == 20);   // 10 + floor 10
    CHECK(w.shop_cost(6) == 600);  // 600 * 1^1.7
    w.hero.u_atk = 2; w.hero.u_def = 3; w.hero.bag = 15;
    CHECK(w.shop_cost(1) == 39);
    CHECK(w.shop_cost(3) == 65);
    CHECK(w.shop_cost(6) == 1950); // ceil(600 * 2^1.7) = ceil(1949.6)
}

TEST(buying_gives_godot_upgrades) {
    World w = sanctuary();
    w.hero.gold = 10000;
    int atk = w.hero.atk, hp = w.hero.max_hp, def = w.hero.def, pot = w.hero.pot, vis = w.hero.vis;
    CHECK(w.buy_upgrade(1)); CHECK(w.hero.atk == atk + 2);
    CHECK(w.buy_upgrade(2)); CHECK(w.hero.max_hp == hp + 6 && w.hero.hp == w.hero.max_hp);
    CHECK(w.buy_upgrade(3)); CHECK(w.hero.def == def + 1);
    CHECK(w.buy_upgrade(4)); CHECK(w.hero.vis == vis + 1);
    CHECK(w.buy_upgrade(5)); CHECK(w.hero.pot == pot + 1);
    CHECK(w.buy_upgrade(6)); CHECK(w.hero.bag == 15);
    CHECK(w.hero.gold == 10000 - 15 - 15 - 20 - 30 - 20 - 600);
}

TEST(no_shop_outside_the_sanctuary) {
    World w;
    w.init_game(1, "Warrior", 3);
    w.hero.gold = 1000;
    CHECK(!w.buy_upgrade(1));
    CHECK(w.hero.gold == 1000);
}

TEST(not_enough_gold) {
    World w = sanctuary();
    w.hero.gold = 14;
    CHECK(!w.buy_upgrade(1));
    CHECK(w.hero.gold == 14);
}

TEST(speed_stops_at_class_cap) {
    World w = sanctuary("Paladin"); // 3.4 + 0.15
    w.hero.gold = 1000000;
    for (int i = 0; i < 10; i++) w.buy_upgrade(4);
    CHECK(w.hero.spd <= 3.55f + 1e-4f);
    CHECK(w.hero.vis == 9);
    int g = w.hero.gold;
    CHECK(!w.buy_upgrade(4)); // both at the limit
    CHECK(w.hero.gold == g);
}

TEST(selling_and_junk) {
    World w = sanctuary();
    w.hero.gear[ARMOR] = w.make_item(ARMOR, 3, "armor");
    w.hero.inv.push_back(w.make_item(ARMOR, 0, "armor"));      // worse than worn: junk
    w.hero.inv.push_back(w.make_item(ARMOR, 5, "armor"));      // better: kept
    w.hero.inv.push_back(w.make_item(RING, 4, "ring"));        // Legendary: never junk
    int g0 = w.hero.gold;
    CHECK(w.sell_junk() > 0);
    CHECK(w.hero.inv.size() == 2);
    int v = items::sell_value(w.hero.inv[0]);
    CHECK(w.sell_inv_item(0) == v);
    CHECK(w.hero.inv.size() == 1);
    CHECK(w.hero.gold > g0);
}

TEST(equip_from_bag_swaps) {
    World w = sanctuary();
    Gear axe = w.make_item(WEAPON, 2, "Axe");
    w.hero.inv.push_back(axe);
    CHECK(w.equip_inv_item(0));
    CHECK(w.weapon_type() == "Axe");
    CHECK(w.hero.inv.size() == 1 && w.hero.inv[0].name == "Rusty Sword"); // the old one comes back to the bag
    w.hero.inv.push_back(w.make_item(OFF, 1, "Quiver"));
    CHECK(!w.equip_inv_item(1)); // not for a Warrior
}

TEST(sort_puts_best_first) {
    World w = sanctuary();
    w.hero.inv.push_back(w.make_item(RING, 0, "ring"));
    w.hero.inv.push_back(w.make_item(RING, 5, "ring"));
    w.hero.inv.push_back(w.make_item(RING, 2, "ring"));
    w.sort_inv();
    CHECK(w.hero.inv[0].tier == 5 && w.hero.inv[2].tier == 0);
}

TEST(bot_shops_in_the_sanctuary) {
    World w = sanctuary();
    w.hero.gold = 300;
    w.hero.pot = 0;
    Bot bot;
    for (int t = 0; t < 120; t++) w.tick(bot.think(w));
    CHECK(w.hero.pot >= 5);
    CHECK(w.hero.u_atk + w.hero.u_hp + w.hero.u_def > 0);
}

// ---- bag actions of the inventory screen (port of world.gd lock_item, unequip_item, sell_all_inv, toggles)
static World bag_world() {
    World w;
    w.init_game(11, "Warrior", 1);
    for (int i = 0; i < 4; i++) w.hero.inv.push_back(w.make_item(RING, 1));
    return w;
}

TEST(locked_piece_is_never_sold) {
    World w = bag_world();
    CHECK(w.lock_item(0) && w.hero.inv[0].lk);
    CHECK(w.sell_inv_item(0) == 0 && w.hero.inv.size() == 4);
    int g = w.hero.gold;
    w.sell_all_inv();
    CHECK(w.hero.inv.size() == 1 && w.hero.inv[0].lk && w.hero.gold > g);
    w.hero.inv[0].tier = 0;
    w.sell_junk();
    CHECK(w.hero.inv.size() == 1);
    CHECK(w.lock_item(0) && !w.hero.inv[0].lk); // unlocks
}

TEST(locked_worn_piece_is_not_replaced_by_a_drop) {
    World w = bag_world();
    w.hero.inv.clear();
    Gear better = w.make_item(RING, 6);
    w.hero.gear[RING] = w.make_item(RING, 0);
    w.hero.gear[RING].lk = true;
    std::string worn = w.hero.gear[RING].name;
    CHECK(w.give_gear(better));
    CHECK(w.hero.gear[RING].name == worn && w.hero.inv.size() == 1);
}

TEST(unequip_moves_a_piece_to_the_bag_but_never_the_weapon) {
    World w = bag_world();
    w.hero.gear[NECK] = w.make_item(NECK, 2);
    CHECK(w.unequip_item(NECK));
    CHECK(w.hero.gear[NECK].empty() && w.hero.inv.size() == 5);
    CHECK(!w.unequip_item(WEAPON));
    w.hero.gear[NECK] = w.make_item(NECK, 2);
    while ((int)w.hero.inv.size() < w.hero.bag) w.hero.inv.push_back(w.make_item(RING, 1));
    CHECK(!w.unequip_item(NECK)); // full bag
}

TEST(bag_switches_toggle) {
    World w = bag_world();
    bool a = w.hero.auto_equip;
    w.toggle_auto_equip();
    CHECK(w.hero.auto_equip != a);
    w.toggle_bag_rule(true);
    w.toggle_bag_rule(false);
    CHECK(w.hero.sell_full && w.hero.swap_worst);
}
