// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Arsenal (arms.gd), Dual Wield (dual.gd), Damage Types & Resistances (foes.gd), Rare Events (events.gd).
#include <cmath>
#include "../src/core/arms.h"
#include "../src/core/save.h"
#include "../src/core/world.h"
#include "check.h"

TEST(arms_bleed_weight_and_dual_wield) {
    World w;
    w.init_game(701, "Warrior", 5);
    // Light armor gives dodge & speed; Heavy armor gives hp & dr
    w.hero.gear[ARMOR] = w.make_item(ARMOR, 2, "Robe");
    w.hero.gear[HEAD]  = w.make_item(HEAD, 2, "Hat");
    CHECK(w.armor_weight_fx("dodge") > 6.5f);
    CHECK(w.armor_weight_fx("spd") > 4.5f);

    w.hero.gear[ARMOR] = w.make_item(ARMOR, 2, "armor");
    w.hero.gear[HEAD]  = w.make_item(HEAD, 2, "Helm");
    CHECK(w.armor_weight_fx("dr") > 7.5f);
    CHECK(w.armor_weight_fx("hp") > 13.5f);

    // Dual wield: equip a Dagger in OFF hand alongside Sword in WEAPON
    Gear dag = w.make_item(WEAPON, 2, "Dagger");
    CHECK(dual_fits_off(dag));
    w.hero.inv.push_back(dag);
    CHECK(w.equip_offhand((int)w.hero.inv.size() - 1));
    CHECK(w.dual_active());
    CHECK(w.dual_off_mult() > 0.0f);

    // Bleed ticks damage on enemy every 0.5 s
    w.enemies.clear();
    Enemy e{}; e.id = 1; e.hp = e.max_hp = 100; e.x = w.hero.x + 2.0f; e.y = w.hero.y;
    w.enemies.push_back(e);
    w.arms_bleed(w.enemies[0], 4.0f, 0.5f);
    for (int i = 0; i < 32; i++) w.arms_tick_bleed(w.enemies[0]);
    CHECK(w.enemies[0].hp < 100);
}

TEST(foes_weaknesses_resistances_and_afflictions) {
    World w;
    w.init_game(702, "Mage", 5);
    Enemy undead{}; undead.k = 'H'; undead.name = "Skeleton";
    CHECK(foe_type(undead) == "necro");
    CHECK(foe_vs(undead, "holy") == 1.25f);
    CHECK(foe_vs(undead, "necro") == 0.75f);

    // Armor resistance cuts damage
    Gear plate = w.make_item(ARMOR, 6, "armor"); // Ancient = 23%
    plate.rs = "p";
    w.hero.gear[ARMOR] = plate;
    w.hero.gear[HEAD] = Gear{};
    CHECK(w.foe_gear_cut("slash", 100) == 77);
    CHECK(w.foe_gear_cut("fire", 100) == 100);

    // Hero afflictions tick and potion cures them
    w.hero.hp = w.hero.max_hp = 100;
    w.foe_afflict_hero("pierce", 20, 1.0f);
    CHECK(w.hero.sun_t > 0.0f);
    w.foe_cure_hero();
    CHECK(w.hero.sun_t == 0.0f);
}

// a lone foe with a lot of life in a small open room, the hero next to it and facing it
static World duel(char k) {
    World w;
    w.init_game(1, "Warrior", 1);
    w.enemies.clear();
    w.items.clear();
    w.map.reset(9, 5, tile::WALL);
    for (int y = 1; y < 4; y++) for (int x = 1; x < 8; x++) w.map.set(x, y, tile::FLOOR);
    w.hero.x = 2.5f; w.hero.y = 2.5f; w.hero.crit = 0;
    w.hero.atk = 100;
    w.hero.gear[WEAPON] = w.make_item(WEAPON, 0, "Sword");
    w.hero.gear[WEAPON].v = 0;
    w.need_kills = 99;
    w.flow_from = {-1, -1};
    Enemy e; e.k = k; e.name = "Foe"; e.x = 3.3f; e.y = 2.5f; e.hp = e.max_hp = 1000000; e.nokb = true; e.stun_t = 1000;
    w.enemies.push_back(e);
    return w;
}
static int blow(World& w) { // one basic attack
    int before = w.enemies[0].hp;
    Input in; in.attack = true; in.aim_x = 1;
    w.tick(in);
    return before - w.enemies[0].hp;
}
static int spell_hit(World& w, const char* school, int dmg) { // one hit of a spell of that school ("" an ability)
    int before = w.enemies[0].hp;
    w.hit_el = school;
    w.hit_enemy(w.enemies[0], dmg, false, {0.0f, 0.0f});
    w.hit_el.clear();
    return before - w.enemies[0].hp;
}

// port: _attr_hit + foes.gd hit_mult, 7.0 had the weakness table but never used it on a hit
TEST(monsters_weak_or_hard_against_the_blow_take_more_or_less) {
    World fire = duel('F'), slash = duel('G'), blunt = duel('O'); // Hellhound, Goblin, Orc Brute
    CHECK(foe_type(fire.enemies[0]) == "fire" && foe_type(slash.enemies[0]) == "slash" && foe_type(blunt.enemies[0]) == "blunt");
    int plain = blow(fire);
    CHECK(plain == 100);                 // a Sword is 60% slash and 40% pierce, a fire creature minds neither
    CHECK(blow(slash) == 110);           // slash creatures are weak to pierce: 0.6 + 0.4 x 1.25
    CHECK(blow(blunt) == 95);            // blunt ones are hard against slash, weak to pierce: 0.6 x 0.75 + 0.4 x 1.25
    // a spell goes by its school: fire burns ice creatures for 1.25, a fire creature shrugs off fire (0.75)
    World ice = duel('R'), f2 = duel('F'); // Wraith, Hellhound
    CHECK(spell_hit(ice, "fire", 100) == 125);
    CHECK(spell_hit(f2, "fire", 100) == 75);
    CHECK(spell_hit(f2, "ice", 100) == 125);
    CHECK(spell_hit(f2, "", 100) == 100);
}

// port: Arms.on_hit runs for basic attacks only (_blow_wt); 7.0 let spells and minions bleed and shred too
TEST(only_basic_attacks_bleed_shred_and_stagger) {
    World w = duel('F');
    for (int i = 0; i < 200; i++) spell_hit(w, "fire", 10);
    CHECK(w.enemies[0].bld_t <= 0.0f && w.enemies[0].shred_t <= 0.0f && w.enemies[0].slow_t <= 0.0f);
    bool bled = false;
    for (int i = 0; i < 200 && !bled; i++) {
        w.blow_wt = "Sword";
        w.hit_enemy(w.enemies[0], 10, false, {0.0f, 0.0f});
        w.blow_wt.clear();
        bled = w.enemies[0].bld_t > 0.0f || w.enemies[0].shred_t > 0.0f;
    }
    CHECK(bled);
}

// port: Muts.dmg_mult, Glass Cannon doubles every hit of the hero, spells too (7.0 doubled only blows)
TEST(glass_cannon_doubles_spells_too) {
    World w = duel('F');
    w.mutator = "Glass Cannon";
    CHECK(spell_hit(w, "", 100) == 200);
    CHECK(blow(w) == 200);
}

// port: world.gd masteries m_atk / m_def (7.0 had none): blows landed and blows taken make the hero stronger
TEST(masteries_grow_with_blows_given_and_taken) {
    World w = duel('F');
    CHECK(w.hero.m_atk == 1 && w.hero.m_def == 1);
    for (int i = 0; i < 14; i++) spell_hit(w, "", 100);
    CHECK(w.hero.m_atk == 1 && w.hero.m_atk_xp == 14);
    CHECK(spell_hit(w, "", 100) == 100); // the 15th blow lands at the old level, then the level goes up
    CHECK(w.hero.m_atk == 2 && w.hero.m_atk_xp == 0);
    CHECK(spell_hit(w, "", 100) == 101); // +1 damage on every blow per level past 1
    w.ground_src = 1;                    // fire on the floor teaches nothing
    spell_hit(w, "", 100);
    CHECK(w.hero.m_atk_xp == 1);
    w.ground_src = 0;
    // defense: m_def x 12 blows taken a level, +1 defense each
    w.hero.hp = w.hero.max_hp = 100000;
    w.hero.def = 0;
    auto taken = [&](int raw) { int b = w.hero.hp; w.hero.invuln = 0; w.damage_hero(raw, "test"); return b - w.hero.hp; };
    int first = taken(50);
    for (int i = 0; i < 11; i++) taken(50);
    CHECK(w.hero.m_def == 2 && w.hero.m_def_xp == 0);
    CHECK(taken(50) < first); // one point of defense more
    // the masteries are kept in the save
    World back;
    CHECK(load_text(save_text(w), back));
    CHECK(back.hero.m_atk == 2 && back.hero.m_def == 2 && back.hero.m_atk_xp == 1 && back.hero.m_def_xp == 1);
}

TEST(rare_events_ghost_merchant_and_horde) {
    World w;
    w.init_game(703, "Warrior", 8);
    // Ghost Merchant
    w.event = FloorEvent{};
    w.event.k = "merchant";
    w.event.x = w.hero.x;
    w.event.y = w.hero.y;
    w.hero.gold = 999999;
    CHECK(w.use_ghost_merchant());
    CHECK(w.event.offer_sold);
    CHECK(w.stat("ghost") == 1);

    // The Horde completion spawns secret chest & records stat
    w.event = FloorEvent{};
    w.event.k = "horde";
    w.event.wave = 3;
    w.event.left = 0;
    w.event.done = false;
    w.tick_floor_event();
    CHECK(w.event.done);
    CHECK(w.stat("horde") == 1);
}

// port: 6.3.0 world.gd _tick_players, the off hand is a second _melee_blow with its own reach and circle
// (7.1.0 landed it on the targets of the main blow only, so a long off hand never reached farther)
TEST(dual_off_hand_swings_with_its_own_reach) {
    World w;
    w.init_game(733, "Warrior", 1);
    w.enemies.clear();
    w.hero.gear[WEAPON] = w.make_item(WEAPON, 2, "Knuckles"); // reach 0.55
    Gear spear = w.make_item(WEAPON, 2, "Spear");              // reach 1.65
    w.hero.inv.push_back(spear);
    CHECK(w.equip_offhand((int)w.hero.inv.size() - 1));
    CHECK(w.dual_active());
    // a free line of 3 tiles from the hero
    float dx = 0, dy = 0;
    for (int d = 0; d < 8 && dx == 0 && dy == 0; d++) {
        float ax = std::cos((float)d * 0.785398f), ay = std::sin((float)d * 0.785398f);
        bool ok = true;
        for (float s = 0.2f; s <= 3.0f; s += 0.2f) ok = ok && w.can_stand(w.hero.x + ax * s, w.hero.y + ay * s);
        if (ok) { dx = ax; dy = ay; }
    }
    CHECK(dx != 0 || dy != 0);
    w.hero.fx = dx; w.hero.fy = dy;
    Enemy far{}; far.id = 1; far.k = 'r'; far.name = "Rat"; far.hp = far.max_hp = 100000;
    far.x = w.hero.x + dx * 2.2f; far.y = w.hero.y + dy * 2.2f; // past the fist, inside the spear
    w.enemies.push_back(far);
    w.slashes.clear();
    w.hero.cd = 0;
    Input in;
    in.attack = true; in.aim_x = dx; in.aim_y = dy;
    w.tick(in);
    CHECK(w.enemies.size() == 1);
    CHECK(w.enemies[0].hp < 100000); // only the spear in the off hand reaches it
    CHECK(w.slashes.size() == 2);
    CHECK(w.slashes[0].n == 0 && w.slashes[1].n == 1);
    CHECK(w.slashes[1].rad > w.slashes[0].rad); // the off hand blade is drawn with its own circle
    // with the fist alone nothing is hit
    World s;
    s.init_game(733, "Warrior", 1);
    s.enemies.clear();
    s.hero.gear[WEAPON] = s.make_item(WEAPON, 2, "Knuckles");
    s.hero.fx = dx; s.hero.fy = dy;
    s.enemies.push_back(far);
    s.hero.cd = 0;
    s.tick(in);
    CHECK(s.enemies[0].hp == 100000);
}
