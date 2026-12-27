// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Gear: tables, odds, rolling pieces, drops, equipping, the bag and what worn gear adds (port of items.gd / world.gd).
#include <cmath>
#include "../src/core/world.h"
#include "check.h"

static World arena(const char* cls = "Warrior", int fl = 1) {
    World w;
    w.init_game(1, cls, fl);
    w.enemies.clear();
    w.items.clear();
    w.map.reset(9, 5, tile::WALL);
    for (int y = 1; y < 4; y++) for (int x = 1; x < 8; x++) w.map.set(x, y, tile::FLOOR);
    w.hero.x = 2.5f; w.hero.y = 2.5f;
    w.need_kills = 99;
    w.flow_from = {-1, -1};
    return w;
}

TEST(item_tables_match_godot) {
    CHECK(items::base_name("Sword", 0) == "Worn Sword");
    CHECK(items::base_name("Throwing", 7) == "Knives That Never Land");
    CHECK(items::kind_name("armor") == "Plate");
    CHECK(items::slot_of("Boots") == FEET);
    CHECK(items::slot_of("Katana") == WEAPON);
    CHECK(items::stat_of("ring") == "crit");
    CHECK(items::icon_row("Throwing") == 43);
    CHECK(items::class_weapons("Mage")[0] == "Staff");
}

TEST(base_value_and_power) {
    CHECK(items::base_value(1, 0) == 1);   // round(1.4 * 1)
    CHECK(items::base_value(10, 4) == 18); // round(5 * 3.6)
    CHECK(items::power("Sword", 3) == 0);
    CHECK(items::power("Sword", 4) == 25);
    CHECK(items::power("Sword", 6) == 60);
    CHECK(items::power("Sword", 7) == 90);  // Void: half again
    CHECK(items::first_power("Amulet") == 2); // five numbers
}

TEST(odds_add_up_and_respect_floors) {
    for (int s = 0; s <= (int)Source::Ancient; s++)
        for (int fl : {1, 5, 30, 60, 200}) {
            auto o = items::odds((Source)s, fl);
            float sum = 0;
            for (float v : o) sum += v;
            CHECK(std::fabs(sum - 1.0f) < 1e-4f);
            CHECK(o[VOID_T] == 0.0f);   // never by luck
        }
    auto f1 = items::odds(Source::Enemy, 1);
    CHECK(f1[3] == 0.0f);               // Epic from floor 3
    auto b = items::odds(Source::Boss, 30);
    CHECK(b[0] == 0.0f);                // a boss never gives Common
    CHECK(items::odds(Source::Ancient, 50)[1] == 0.0f);
}

TEST(classes_find_their_own_gear) {
    CHECK(items::can_use("Quiver", "Ranger"));
    CHECK(!items::can_use("Quiver", "Warrior")); // off hand of a class mechanic stays with it
    CHECK(items::can_use("Robe", "Warrior"));    // armor is open to every class (6.0.0)
    CHECK(!items::favors("Robe", "Warrior"));
}

TEST(make_item_rolls_godot_strength) {
    World w = arena("Warrior", 20);
    for (int i = 0; i < 200; i++) {
        Gear g = w.make_item(WEAPON, 3);
        CHECK(g.v == items::base_value(20, 3));
        CHECK(items::can_use(g.kind, "Warrior"));
        int mods = 0;
        for (int m : g.mods) mods += m != 0;
        CHECK(mods <= MOD_COUNT[3]);
    }
    Gear feet = w.make_item(FEET, 0, "Boots");
    CHECK(feet.v == std::max(1, (int)std::lround(items::base_value(20, 0) * 0.3)));
    CHECK(feet.name == "Sandals");
}

TEST(same_seed_same_drops) {
    World a = arena(), b = arena();
    for (int i = 0; i < 30; i++) {
        a.roll_gear_drop(Source::Boss, {3, 2});
        b.roll_gear_drop(Source::Boss, {3, 2});
    }
    CHECK(a.items.size() == b.items.size());
    for (size_t i = 0; i < a.items.size(); i++) CHECK(a.items[i].gear.name == b.items[i].gear.name);
}

TEST(better_piece_is_equipped) {
    World w = arena();
    Gear g = w.make_item(WEAPON, 2, "Sword");
    CHECK(w.give_gear(g));
    CHECK(w.hero.gear[WEAPON].name == g.name);
    CHECK(w.hero.inv.empty()); // the rusty starter is thrown away
}

TEST(other_weapon_type_waits_in_the_bag) {
    World w = arena();
    w.give_gear(w.make_item(WEAPON, 1, "Sword"));
    Gear axe = w.make_item(WEAPON, 5, "Axe");
    CHECK(w.give_gear(axe));
    CHECK(w.weapon_type() == "Sword");
    CHECK(w.hero.inv.size() == 1 && w.hero.inv[0].kind == "Axe");
}

TEST(old_piece_goes_to_the_bag) {
    World w = arena();
    Gear a = w.make_item(ARMOR, 1, "armor"), b = w.make_item(ARMOR, 3, "armor");
    w.give_gear(a);
    w.give_gear(b);
    CHECK(w.hero.gear[ARMOR].name == b.name);
    CHECK(w.hero.inv.size() == 1 && w.hero.inv[0].name == a.name);
}

TEST(full_bag_leaves_gear_on_the_floor) {
    World w = arena();
    w.give_gear(w.make_item(WEAPON, 1, "Sword")); // now an Axe is another weapon type: it would go to the bag
    for (int i = 0; i < 10; i++) w.hero.inv.push_back(w.make_item(RING, 0, "ring"));
    Item it; it.k = 'G'; it.x = w.hero.x; it.y = w.hero.y; it.gear = w.make_item(WEAPON, 2, "Axe");
    w.items.push_back(it);
    w.tick(Input{});
    CHECK(w.items.size() == 1);
    w.hero.sell_full = true;
    int g0 = w.hero.gold;
    w.tick(Input{});
    CHECK(w.items.empty());
    CHECK(w.hero.gold > g0);
}

TEST(gear_attack_adds_to_every_hit) {
    World w = arena();
    // a Hellhound (fire): neither weak nor hard against slash or pierce, so the blow is not scaled (foes.gd);
    // stunned so it stays in front of the blade
    Enemy e; e.k = 'F'; e.name = "Hellhound"; e.x = 3.3f; e.y = 2.5f; e.hp = e.max_hp = 1000; e.nokb = true; e.stun_t = 1000;
    w.enemies.push_back(e);
    w.hero.crit = 0;
    Input in; in.attack = true; in.aim_x = 1;
    w.tick(in);
    int plain = 1000 - w.enemies[0].hp;
    Gear sword = w.make_item(WEAPON, 0, "Sword");
    sword.v = 10;
    w.hero.gear[WEAPON] = sword;
    w.enemies[0].hp = 1000;
    w.enemies[0].shred_t = 0; w.enemies[0].bld_t = 0;
    for (int t = 0; t < 60; t++) w.tick(Input{});
    w.enemies[0].hp = 1000;
    w.tick(in);
    CHECK((1000 - w.enemies[0].hp) == plain + 10);
}

TEST(gear_defense_softens_hits) {
    World a = arena(), b = arena();
    b.hero.gear[ARMOR] = b.make_item(ARMOR, 0, "armor");
    b.hero.gear[ARMOR].v = 3;
    Enemy e; e.k = 'O'; e.name = "O"; e.x = 3.0f; e.y = 2.5f; e.hp = e.max_hp = 1000; e.atk = 10; e.spd = 1;
    a.enemies.push_back(e); b.enemies.push_back(e);
    for (int t = 0; t < 40; t++) { a.tick(Input{}); b.tick(Input{}); }
    CHECK(b.hero.hp > a.hero.hp);
}

// the rusty starter is never worth a bag slot, so any weapon of the class replaces it even with a full bag
TEST(full_bag_still_swaps_the_rusty_starter) {
    World w = arena();
    for (int i = 0; i < 10; i++) w.hero.inv.push_back(w.make_item(RING, 0, "ring"));
    CHECK(w.give_gear(w.make_item(WEAPON, 0, "Axe")));
    CHECK(w.weapon_type() == "Axe");
}

TEST(chest_pays_gold) {
    World w = arena();
    w.items.push_back({'C', w.hero.x, w.hero.y, 50, false, {}});
    w.tick(Input{});
    CHECK(w.hero.gold == 50);
}

TEST(drop_rates_near_godot) {
    // enemy 2.5% x early_loot on floor 40 (1.0); count over many rolls
    World w = arena("Warrior", 40);
    int n = 0, tries = 40000;
    for (int i = 0; i < tries; i++) if (w.try_gear_drop(Source::Enemy, {3, 2})) n++;
    float rate = (float)n / (float)tries;
    CHECK_MSG(rate > 0.020f && rate < 0.030f, "rate %.4f", (double)rate);
}

TEST(swap_worst_replaces_weakest_unlocked_and_protects_locked_and_gemmed) {
    World w = arena("Warrior", 10);
    w.hero.auto_equip = false;
    w.hero.swap_worst = true;
    w.hero.sell_full = false;
    w.hero.inv.clear();

    auto make_ring = [&](int v, int tier, bool lk = false, const char* gem = "") {
        Gear g{};
        g.slot = RING; g.kind = "ring"; g.tier = tier; g.v = v; g.lk = lk;
        g.name = "Ring" + std::to_string(v);
        if (gem[0]) g.so = {gem};
        return g;
    };
    // Fill bag (10/10): slot 0 locked (score 1), slot 1 gemmed (score 2), slot 2 weakest unprotected (score 3), slots 3..9 strong (score 20)
    w.hero.inv.push_back(make_ring(1, 0, true));
    w.hero.inv.push_back(make_ring(2, 0, false, "0_1"));
    w.hero.inv.push_back(make_ring(3, 0));
    for (int i = 3; i < 10; i++) w.hero.inv.push_back(make_ring(20, 3));

    CHECK(w.worst_bag_idx() == 2);
    CHECK(w.beats_worst(make_ring(10, 2)));
    CHECK(!w.beats_worst(make_ring(2, 0)));

    // Better floor item swaps slot 2, sells old slot 2 for gold, and NEVER touches locked slot 0 or gemmed slot 1!
    Item drop{}; drop.k = 'G'; drop.x = w.hero.x; drop.y = w.hero.y; drop.gear = make_ring(10, 2);
    int expected_gold = items::sell_value(w.hero.inv[2]);
    int g0 = w.hero.gold;
    w.items.push_back(drop);
    w.tick(Input{});
    CHECK(w.items.empty());
    CHECK(w.hero.gold == g0 + expected_gold);
    CHECK(w.hero.inv[0].v == 1 && w.hero.inv[0].lk);
    CHECK(w.hero.inv[1].v == 2 && World::gear_has_gems(w.hero.inv[1]));
    CHECK(w.hero.inv[2].v == 10);

    // Worse floor item stays on floor when only Swap the worst is ON (Sell when full is OFF)
    Item junk{}; junk.k = 'G'; junk.x = w.hero.x; junk.y = w.hero.y; junk.gear = make_ring(5, 0);
    w.items.push_back(junk);
    w.tick(Input{});
    CHECK(w.items.size() == 1);

    // Enabling Sell when full sells that worse floor item automatically for gold
    w.hero.sell_full = true;
    int g1 = w.hero.gold;
    int junk_val = items::sell_value(junk.gear);
    w.tick(Input{});
    CHECK(w.items.empty());
    CHECK(w.hero.gold == g1 + junk_val);

    // With BOTH Swap the worst AND Sell when full ON, a better drop still SWAPS (never sold!)
    Item great{}; great.k = 'G'; great.x = w.hero.x; great.y = w.hero.y; great.gear = make_ring(50, 4);
    int g2 = w.hero.gold;
    int slot2_val = items::sell_value(w.hero.inv[2]);
    w.items.push_back(great);
    w.tick(Input{});
    CHECK(w.items.empty());
    CHECK(w.hero.inv[2].v == 50);
    CHECK(w.hero.gold == g2 + slot2_val);
}

TEST(auto_equip_respects_locks_gems_sets_and_full_bag_rules) {
    World w = arena("Warrior", 10);
    w.hero.auto_equip = true;
    auto mk = [&](int slot, const char* kind, int v, int tier) {
        Gear g{}; g.slot = slot; g.kind = kind; g.v = v; g.tier = tier;
        g.name = std::string(kind) + std::to_string(v);
        return g;
    };

    // 1. Auto Equip OFF keeps better drop in bag
    w.hero.gear[WEAPON] = mk(WEAPON, "Sword", 5, 1);
    w.hero.auto_equip = false;
    CHECK(w.give_gear(mk(WEAPON, "Sword", 15, 3)));
    CHECK(w.hero.gear[WEAPON].v == 5 && w.hero.inv.size() == 1 && w.hero.inv[0].v == 15);
    w.hero.inv.clear();
    w.hero.auto_equip = true;

    // 2. Worn piece with socketed gem is NEVER auto-replaced
    w.hero.gear[ARMOR] = mk(ARMOR, "armor", 6, 1);
    w.hero.gear[ARMOR].so = {"1_2"};
    CHECK(w.give_gear(mk(ARMOR, "armor", 25, 4)));
    CHECK(w.hero.gear[ARMOR].v == 6 && w.hero.inv.size() == 1 && w.hero.inv[0].v == 25);
    w.hero.inv.clear();

    // 3. Worn piece part of an active 2-piece set is NEVER auto-replaced by non-set gear
    w.hero.gear[ARMOR] = mk(ARMOR, "armor", 6, 2); w.hero.gear[ARMOR].set_k = "king";
    w.hero.gear[HEAD]  = mk(HEAD,  "Helm",  4, 2); w.hero.gear[HEAD].set_k  = "king";
    CHECK(w.give_gear(mk(ARMOR, "armor", 30, 4)));
    CHECK(w.hero.gear[ARMOR].v == 6 && w.hero.inv.size() == 1 && w.hero.inv[0].v == 30);
    w.hero.inv.clear();

    // 4. Full bag + Auto Equip + Swap the worst: equips better Sword and replaces weaker bag piece with old Sword
    w.hero.gear[WEAPON] = mk(WEAPON, "Sword", 12, 2);
    w.hero.swap_worst = true;
    w.hero.sell_full = false;
    w.hero.inv.push_back(mk(RING, "ring", 2, 0)); // weakest in bag (score 2)
    for (int i = 1; i < 10; i++) w.hero.inv.push_back(mk(RING, "ring", 20, 3));
    CHECK(w.give_gear(mk(WEAPON, "Sword", 30, 4)));
    CHECK(w.hero.gear[WEAPON].v == 30);
    CHECK(w.hero.inv[0].kind == "Sword" && w.hero.inv[0].v == 12);

    // 5. Full bag + Auto Equip + Sell when full: equips better Sword and sells old Sword
    w.hero.swap_worst = false;
    w.hero.sell_full = true;
    int g0 = w.hero.gold;
    int old_val = items::sell_value(w.hero.gear[WEAPON]);
    CHECK(w.give_gear(mk(WEAPON, "Sword", 45, 5)));
    CHECK(w.hero.gear[WEAPON].v == 45);
    CHECK(w.hero.gold == g0 + old_val);
}

TEST(sell_junk_and_sell_all_protect_gemmed_pieces) {
    World w = arena("Warrior", 10);
    Gear gemmed{}; gemmed.slot = RING; gemmed.kind = "ring"; gemmed.v = 1; gemmed.tier = 0; gemmed.name = "GemRing"; gemmed.so = {"0_1"};
    Gear quiver{}; quiver.slot = OFF; quiver.kind = "Quiver"; quiver.v = 10; quiver.tier = 2; quiver.name = "Quiver";
    Gear plain{};  plain.slot = RING; plain.kind = "ring"; plain.v = 1; plain.tier = 0; plain.name = "JunkRing";
    w.hero.gear[RING] = w.make_item(RING, 3, "ring");
    w.hero.inv = {gemmed, quiver, plain};

    CHECK(w.sell_junk() > 0);
    // Gemmed piece is kept; unusable off-class Quiver & worse plain Ring are sold!
    CHECK(w.hero.inv.size() == 1 && w.hero.inv[0].name == "GemRing");

    w.hero.inv.push_back(plain);
    w.sell_all_inv();
    // Sell all keeps gemmed piece too!
    CHECK(w.hero.inv.size() == 1 && w.hero.inv[0].name == "GemRing");
}
