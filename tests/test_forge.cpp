// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Forge (+1..+10, Reforge, Void Infusion), Gems (gems.gd), Aspects (aspects.gd), Sets (sets.gd).
#include "../src/core/save.h"
#include "../src/core/world.h"
#include "check.h"

static World forge_room() {
    World w;
    w.init_game(23, "Warrior", 30);
    w.enemies.clear();
    w.items.clear();
    w.hero.gold = 100000;
    w.hero.hp = w.hero.max_hp = 200;
    return w;
}

TEST(forge_upgrade_to_10_reforge_and_void_infuse) {
    World w = forge_room();
    Gear g = w.make_item(WEAPON, 6, "Sword"); // Ancient Sword
    g.v = 100; g.v0 = 0; g.up = 0;
    w.hero.gear[WEAPON] = g;

    for (int i = 1; i <= UP_MAX; i++) CHECK(w.upgrade_item(100 + WEAPON));
    CHECK(w.hero.gear[WEAPON].up == 10);
    CHECK(w.hero.gear[WEAPON].v == 160);
    CHECK(!w.upgrade_item(100 + WEAPON)); // maxed

    CHECK(w.reforge_item(100 + WEAPON));

    // Void infusion needs 5 essences of one kind
    CHECK(!w.infuse_void(100 + WEAPON, 1));
    w.hero.ve[1] = 5;
    CHECK(w.infuse_void(100 + WEAPON, 1));
    CHECK(w.hero.gear[WEAPON].tier == VOID_T);
    CHECK(w.hero.ve[1] == 0);
    CHECK(w.hero.gear[WEAPON].v > 160);
}

TEST(gems_drill_socket_unsocket_fuse_and_bonuses) {
    World w = forge_room();
    Gear g = w.make_item(RING, 4, "Ring"); // Legendary (max 3 sockets)
    g.so.clear();
    w.hero.gear[RING] = g;

    CHECK(w.drill_socket(100 + RING));
    CHECK(w.hero.gear[RING].so.size() == 1);

    // Fuse 3 Chipped Topaz (3_1) -> 1 Flawed Topaz (3_2, +2% crit)
    w.hero.gems["3_1"] = 3;
    CHECK(w.fuse_gems("3_1"));
    CHECK(w.hero.gems.count("3_1") == 0);
    CHECK(w.hero.gems["3_2"] == 1);

    int c0 = w.gear_mod(M_CRIT);
    CHECK(w.socket_gem(100 + RING, "3_2"));
    CHECK(w.gear_mod(M_CRIT) == c0 + 2);
    CHECK(w.unsocket_gem(100 + RING, 0));
    CHECK(w.gear_mod(M_CRIT) == c0);
    CHECK(w.hero.gems["3_2"] == 1);
}

TEST(aspects_extract_imprint_and_combat_effects) {
    World w = forge_room();
    Gear leg = w.make_item(ARMOR, 4, "Plate");
    leg.asp = "stone"; leg.lk = false;
    w.hero.inv.push_back(leg);

    CHECK(w.extract_aspect(0));
    CHECK(w.hero.inv.empty());
    CHECK(w.hero.aspb.size() == 1 && w.hero.aspb[0] == "stone");

    Gear target = w.make_item(HEAD, 5, "Helm"); // Mythic
    target.asp.clear();
    w.hero.gear[HEAD] = target;
    CHECK(w.imprint_aspect(100 + HEAD, "stone"));
    CHECK(w.asp("stone") == 7); // Mythic Stoneskin = 7%

    // Culling Edge executes non-boss below threshold
    Gear wpn = w.make_item(WEAPON, 4, "Sword");
    wpn.asp = "cull"; // 8%
    w.hero.gear[WEAPON] = wpn;
    w.hero.atk = 1; w.hero.crit = 0;
    Enemy e; e.id = 1; e.k = 'O'; e.name = "Orc"; e.x = 6.2f; e.y = 5.5f;
    e.hp = 60; e.max_hp = 1000; e.atk = 0; e.spd = 0; e.cd = 99; e.stun_t = 99;
    w.hero.x = 5.5f; w.hero.y = 5.5f; w.hero.fx = 1; w.hero.fy = 0;
    w.enemies.push_back(e);
    Input atk; atk.attack = true;
    w.tick(atk);
    CHECK(w.enemies.empty()); // culled!
}

TEST(sets_2pc_4pc_6pc_attune_and_save) {
    World w = forge_room();
    // Equip 6 pieces of Storm Herald ("herald": 2pc +8% crit, 4pc storm Mythic, 6pc +25% dmg -10% dr)
    for (int s = 0; s < 6; s++) {
        Gear g = w.make_item(s, 3);
        g.set_k = "herald";
        w.hero.gear[(size_t)s] = g;
        w.learn_set(g);
    }
    CHECK(w.set_worn("herald") == 6);
    CHECK(w.gear_extra_mod("crit") >= 8);
    CHECK(w.gear_extra_mod("dmg") >= 25);
    CHECK(w.gear_extra_mod("dr") >= 10);
    CHECK(w.asp("storm") == 12); // Mythic Thunderstruck = 12%

    // Attune another Epic piece
    Gear b = w.make_item(FEET, 3);
    b.set_k.clear();
    w.hero.gear[FEET] = b;
    CHECK(w.attune_set(100 + FEET, "herald"));
    CHECK(w.set_worn("herald") == 7);

    // Save/load preserves forge, sockets, aspects, sets, gem bag
    w.hero.gems["0_2"] = 2;
    w.hero.aspb.push_back("cull");
    std::string txt = save_text(w);
    World w2;
    CHECK(load_text(txt, w2));
    CHECK(w2.set_worn("herald") == 7);
    CHECK(w2.hero.gems["0_2"] == 2);
    CHECK(w2.hero.aspb.size() == 1 && w2.hero.aspb[0] == "cull");
    CHECK(w2.hero.setb.size() == 1 && w2.hero.setb[0] == "herald");
}
