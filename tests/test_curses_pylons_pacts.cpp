// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Curse Sigils (curses.gd), Pylons (pylons.gd), and Altars of Pact (pacts.gd).
#include "../src/core/save.h"
#include "../src/core/world.h"
#include "check.h"

TEST(curses_place_bind_effects_and_tribute) {
    World w;
    w.init_game(501, "Warrior", 10, "ENDLESS"); // Sanctuary F10
    int sigils = 0;
    const Item* first_sig = nullptr;
    for (const Item& it : w.items) if (it.k == 'K') { sigils++; if (!first_sig) first_sig = &it; }
    CHECK(sigils == 7); // 5 curse sigils + 2 dark wishes in Endless
    CHECK(first_sig != nullptr);

    // Bind 2 regular curses manually to test effects & Tribute
    w.curses = {"famine", "gloom"};
    CHECK(w.curse_heat() == 2);
    w.floor_num = 11;
    w.gen_floor();
    CHECK(w.dark);
    CHECK(w.sight() == 1);
    CHECK(w.curse_no_potions());
    CHECK(w.curse_no_map());

    // Potion is blocked under Famine
    w.hero.hp = 5;
    int pot0 = w.hero.pot;
    Input in{}; in.potion = true;
    w.tick(in);
    CHECK(w.hero.pot == pot0);

    // Reaching next sanctuary (F20) pays Tribute: gold + gear + 1 Soul Ember for 2 curses
    int g0 = w.hero.gold;
    w.floor_num = 20;
    w.gen_floor();
    CHECK(w.curses.empty());
    CHECK(w.curse_won == 2);
    CHECK(w.hero.gold > g0);
    CHECK(w.embers_waiting() == 1);
}

TEST(pylons_activate_buffs_and_conduit_zaps) {
    World w;
    w.init_game(502, "Mage", 5);
    Item p{}; p.k = 'Y'; p.mk = "arcane"; p.x = w.hero.x; p.y = w.hero.y;
    w.items.push_back(p);
    w.tick(Input{});
    CHECK(w.pylon_active() == "arcane");
    CHECK(w.pylon_free_cast());
    CHECK(w.skill_cost() == 0.0f);
    CHECK(w.stat("pylons") == 1);

    // Conduit pylon damages nearby enemy
    w.hero.pyl = "conduit";
    w.hero.pyl_t = 10.0f;
    w.hero.zap_t = 0.69f;
    w.enemies.clear();
    Enemy e{}; e.id = 999; e.hp = e.max_hp = 500; e.x = w.hero.x + 1.0f; e.y = w.hero.y;
    w.enemies.push_back(e);
    w.tick(Input{});
    CHECK(w.enemies[0].hp < 500);
}

TEST(pacts_seal_modify_floor_pay_on_stairs_and_save) {
    World w;
    w.init_game(503, "Warrior", 12);
    Item a{}; a.k = 'A'; a.mk = "glass"; a.x = w.hero.x; a.y = w.hero.y;
    w.items.push_back(a);
    CHECK(w.use_pact());
    CHECK(w.pact == "glass");
    CHECK(w.pact_hurt_mult() == 0.5f);
    CHECK(w.stat("pacts") == 1);

    // Save/load preserves pact & curses
    w.curses = {"sloth"};
    std::string txt = save_text(w);
    World w2;
    CHECK(load_text(txt, w2));
    CHECK(w2.pact == "glass");
    CHECK(w2.curse_has("sloth"));

    // Taking stairs pays Glass pact and clears pact
    size_t inv0 = w.hero.inv.size();
    w.next_floor();
    CHECK(w.pact.empty());
    CHECK(w.hero.inv.size() >= inv0);
}

// port: Curses.hell_chance / void_chance, each dark wish adds 10% to the roll of every later stretch (cap 95%)
TEST(dark_wishes_raise_the_odds_of_hell_and_the_void) {
    auto count = [](bool hell, int wishes) {
        int n = 0;
        for (uint64_t s = 1; s <= 400; s++) {
            World w; w.init_game(s, "Warrior", 1, "ENDLESS");
            (hell ? w.hell_wish : w.void_wish) = wishes;
            if (hell ? w.is_hell(61) : w.is_void(91)) n++;
        }
        return n;
    };
    int h0 = count(true, 0), h3 = count(true, 3), h20 = count(true, 20);
    CHECK(h0 < 30);                   // 3% base
    CHECK(h3 > 100 && h3 < 160);      // 33%
    CHECK(h20 > 360 && h20 < 400);    // capped at 95%, never certain
    int v0 = count(false, 0), v5 = count(false, 5);
    CHECK(v0 < 15);                   // 1% base
    CHECK(v5 > 170 && v5 < 240);      // 51%
}

// The bosses a wish brings: Hellbound for Death Wish, Voidbound for Lifeless Void, alternating with both
TEST(wish_bosses_are_hellbound_or_voidbound) {
    auto bosses = [](std::vector<std::string> c) {
        World w; w.init_game(77, "Warrior", 11, "ENDLESS");
        w.curses = c;
        w.enemies.clear();
        for (int i = 0; i < 4; i++) {
            Enemy e; e.k = 'S'; e.name = "Slime King"; e.boss = true; e.hp = e.max_hp = 50; e.atk = 5;
            w.curse_on_spawn(e, true);
            w.enemies.push_back(e);
        }
        return w.enemies;
    };
    for (const Enemy& e : bosses({"deathwish"})) { CHECK(e.dw); CHECK(e.dwk == 'h'); CHECK(e.name == "Hellbound Slime King"); }
    for (const Enemy& e : bosses({"lifeless"})) { CHECK(e.dw); CHECK(e.dwk == 'v'); CHECK(e.name == "Voidbound Slime King"); }
    int h = 0, v = 0;
    for (const Enemy& e : bosses({"deathwish", "lifeless"})) { h += e.dwk == 'h'; v += e.dwk == 'v'; }
    CHECK(h == 2 && v == 2);
    for (const Enemy& e : bosses({"famine"})) CHECK(!e.dw);
}

// port: _pierce, a Deathbound blow skips armor, dodge and block; a normal one does not
TEST(deathbound_blows_ignore_armor_dodge_and_block) {
    auto hit = [](bool dw) {
        World w; w.init_game(5, "Warrior", 11, "ENDLESS");
        w.enemies.clear();
        w.hero.def = 400; w.hero.max_hp = w.hero.hp = 100000; w.hero.invuln = 0;
        w.pierce_next = dw;
        int hp0 = w.hero.hp;
        w.damage_hero(1000, "Hellbound Slime King");
        return hp0 - w.hero.hp;
    };
    CHECK(hit(true) == 1000);
    CHECK(hit(false) < 700);
    World w; w.init_game(5, "Warrior", 11, "ENDLESS");
    w.pierce_next = true; w.hero.invuln = 1.0f;
    w.damage_hero(10, "x");
    CHECK(!w.pierce_next); // the mark never leaks into the next blow
}
