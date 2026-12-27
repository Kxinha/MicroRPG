// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Attributes (port of attrs.gd): costs, spending, Vitality, damage, speed, resists, regen, dash, spells, save.
#include <cmath>
#include "../src/core/save.h"
#include "../src/core/world.h"
#include "check.h"

static World attr_room(const char* cls = "Warrior") {
    World w;
    w.init_game(7, cls, 1);
    w.enemies.clear();
    w.items.clear();
    w.map.reset(25, 11, tile::WALL);
    for (int y = 1; y < 10; y++) for (int x = 1; x < 24; x++) w.map.set(x, y, tile::FLOOR);
    w.hero.x = 5.5f; w.hero.y = 5.5f; w.hero.fx = 1; w.hero.fy = 0;
    w.hero.hp = w.hero.max_hp = 100;
    w.hero.atk = 20;
    w.hero.def = 0;
    w.need_kills = 99;
    w.flow.clear();
    return w;
}

TEST(attr_cost_curve_matches_godot) {
    // 1, 1, 1, 1, 2, 2, 2, 2, 3, 3
    const int exp[10] = {1, 1, 1, 1, 2, 2, 2, 2, 3, 3};
    for (int r = 0; r < 10; r++) CHECK(attr_cost(r) == exp[r]);
    CHECK(attr_spent_to(0) == 0);
    CHECK(attr_spent_to(4) == 4);
    CHECK(attr_spent_to(8) == 12);
    CHECK(attr_spent_to(10) == 18);
}

TEST(attr_spend_and_vitality_scales_max_hp) {
    World w = attr_room();
    w.hero.tp = 20;
    CHECK(w.hero.max_hp == 100);
    CHECK(w.spend_attr(AT_VIT));
    CHECK(w.attr_rank(AT_VIT) == 1);
    CHECK(w.hero.tp == 19);
    CHECK(w.hero.max_hp == 104);
    CHECK(w.hero.hp == 104);
    // Spend up to rank 5 (+20% -> 120)
    for (int i = 0; i < 4; i++) CHECK(w.spend_attr(AT_VIT));
    CHECK(w.attr_rank(AT_VIT) == 5);
    CHECK(w.hero.max_hp == 120);
    CHECK(w.attr_points_in(3) == 6); // 1+1+1+1+2
    // Level up adds 4 base HP -> 104 * 1.20 = 125
    w.grant_xp(w.xp_for_next(w.hero.lv));
    CHECK(w.hero.max_hp == 125);
}

TEST(attr_strength_damage_and_cleave) {
    World w = attr_room("Warrior");
    w.hero.crit = 0;
    // Place 5 slimes in front
    for (int i = 0; i < 5; i++) {
        Enemy e; e.id = 10 + i; e.k = 'S'; e.name = "Slime"; e.x = e.hx = 6.3f; e.y = e.hy = 5.5f + (i - 2) * 0.1f;
        e.hp = e.max_hp = 500; e.atk = 0; e.spd = 0; e.cd = 99; e.stun_t = 99;
        w.enemies.push_back(e);
    }
    CHECK(w.blow_targets() == 3);
    Input atk; atk.attack = true;
    w.tick(atk);
    int hit0 = 0;
    for (const Enemy& e : w.enemies) if (e.hp < 500) hit0++;
    CHECK(hit0 == 3);
    int dmg0 = 500 - w.enemies[0].hp;

    // Raise Cleave to 4 (+2 targets -> 5) and Physical Damage to 5 (+20%)
    w.hero.tp = 40;
    for (int i = 0; i < 4; i++) CHECK(w.spend_attr(AT_CLEAVE));
    for (int i = 0; i < 5; i++) CHECK(w.spend_attr(AT_PHYS));
    CHECK(w.blow_targets() == 5);
    for (Enemy& e : w.enemies) e.hp = 500;
    w.hero.cd = 0;
    w.tick(atk);
    int hit1 = 0;
    for (const Enemy& e : w.enemies) if (e.hp < 500) hit1++;
    CHECK(hit1 == 5);
    int dmg1 = 500 - w.enemies[0].hp;
    CHECK(dmg1 > dmg0);
}

TEST(attr_resists_and_regen) {
    World w = attr_room("Mage"); // not a tank
    w.hero.tp = 40;
    for (int i = 0; i < 10; i++) CHECK(w.spend_attr(AT_RPHYS)); // -20% physical
    for (int i = 0; i < 10; i++) CHECK(w.spend_attr(AT_RMAG));  // -25% magic
    CHECK(w.attr_taken(100, false) == 80);
    CHECK(w.attr_taken(100, true) == 75);

    // Regeneration heals over time
    w.hero.tp = 20;
    for (int i = 0; i < 10; i++) CHECK(w.spend_attr(AT_REGEN)); // 0.4% max_hp/s -> 0.4 hp/s on 100 hp
    w.hero.hp = 50;
    for (int t = 0; t < 305; t++) w.tick(Input{}); // 5+ seconds -> +2 HP
    CHECK(w.hero.hp >= 52);
}

TEST(attr_agility_dash_and_int_spells) {
    World w = attr_room("Mage");
    float cd0 = w.dash_cd_full();
    float cost0 = w.dash_cost();
    float abm0 = w.ab_m(0);
    float aba0 = w.ab_a(0);
    float sw0 = w.spell_wait(0);

    w.hero.tp = 50;
    for (int i = 0; i < 5; i++) {
        CHECK(w.spend_attr(AT_DASHCD));
        CHECK(w.spend_attr(AT_DASHST));
        CHECK(w.spend_attr(AT_MDMG));
        CHECK(w.spend_attr(AT_SIZE));
        CHECK(w.spend_attr(AT_CAST));
    }
    CHECK(w.dash_cd_full() < cd0);
    CHECK(w.dash_cost() < cost0);
    CHECK(w.ab_m(0) > abm0);
    CHECK(w.ab_a(0) > aba0);
    CHECK(w.spell_wait(0) < sw0);
}

TEST(attr_ranks_survive_save_and_load) {
    World w = attr_room("Rogue");
    w.hero.tp = 10;
    CHECK(w.spend_attr(AT_VIT));
    CHECK(w.spend_attr(AT_CRIT));
    CHECK(w.spend_attr(AT_WALK));
    std::string text = save_text(w);
    World w2;
    CHECK(load_text(text, w2));
    CHECK(w2.attr_rank(AT_VIT) == 1);
    CHECK(w2.attr_rank(AT_CRIT) == 1);
    CHECK(w2.attr_rank(AT_WALK) == 1);
    CHECK(w2.hero.arm_hp == w.hero.arm_hp);
    CHECK(w2.hero.max_hp == w.hero.max_hp);
}
