// Arsenal (arms.gd), Dual Wield (dual.gd), Damage Types & Resistances (foes.gd), Rare Events (events.gd).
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
