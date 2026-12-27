// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Magic schools (magic.gd): learning via attributes/scrolls, custom slots, staff extra spells, casting, save/load.
#include "../src/core/save.h"
#include "../src/core/world.h"
#include "check.h"

TEST(magic_learn_via_school_rank_and_scroll_pickup) {
    World w;
    w.init_game(10, "Warrior", 2);
    CHECK(!w.knows_school_spell("fire_bolt"));
    CHECK(!w.knows_school_spell("fire_nova"));

    // Rank 1 of Fire teaches fire_bolt; rank 4 teaches fire_nova
    w.hero.at[AT_S_FIRE] = 1;
    CHECK(w.knows_school_spell("fire_bolt"));
    CHECK(!w.knows_school_spell("fire_nova"));
    w.hero.at[AT_S_FIRE] = 4;
    CHECK(w.knows_school_spell("fire_nova"));

    // Drop a scroll of ice_shard at hero feet; pickup learns and consumes it
    w.drop_scroll({w.hero.x, w.hero.y}, "ice_shard");
    w.tick(Input{});
    CHECK(w.knows_school_spell("ice_shard"));
    CHECK(w.stat("scrolls") == 1);
    bool has_scroll = false;
    for (const Item& it : w.items) if (it.k == 'S' && it.mk == "ice_shard") has_scroll = true;
    CHECK(!has_scroll);

    // Dropping an already-known scroll leaves it on the floor
    w.drop_scroll({w.hero.x, w.hero.y}, "ice_shard");
    w.tick(Input{});
    for (const Item& it : w.items) if (it.k == 'S' && it.mk == "ice_shard") has_scroll = true;
    CHECK(has_scroll);
}

TEST(magic_custom_slots_and_staff_extra_spells) {
    World w;
    w.init_game(20, "Mage", 2);
    w.hero.mp = w.hero.max_mp = 100.0f;
    w.learn_school_spell("fire_bolt");
    int fb_idx = magic_find("fire_bolt");
    CHECK(fb_idx >= 0);

    // Equip fire_bolt on key 1 (slot 0)
    CHECK(w.set_spell_slot(0 * 64 + fb_idx));
    CHECK(w.hero.sl[0] == "fire_bolt");
    CHECK(w.cast_spell(0));
    CHECK(w.school_spell_cd("fire_bolt") > 0.0f);
    CHECK(!w.shots.empty());
    CHECK(w.shots.back().el == 0); // Fire bolt

    // Restore class spell on key 1
    CHECK(w.set_spell_slot(0 * 64 + MAGIC_CLASS_SPELL));
    CHECK(w.hero.sl[0].empty());

    // Staff imbuing: 3 spells of one school, +20% power, cast via Input::staff_spell
    Gear st = w.make_item(WEAPON, 3, "Staff");
    CHECK(st.sps.size() == 3);
    w.hero.gear[WEAPON] = st;
    std::string sp0 = st.sps[0];
    CHECK(w.school_spell_power(sp0, true) > w.school_spell_power(sp0, false));
    w.hero.mcd.clear();
    Input in{};
    in.staff_spell = 1;
    w.tick(in);
    CHECK(w.school_spell_cd(sp0) > 0.0f);
}

TEST(magic_summon_fades_and_save_preserves_book_and_slots) {
    World w;
    w.init_game(30, "Summoner", 2);
    w.hero.mp = w.hero.max_mp = 100.0f;
    w.learn_school_spell("fire_golem");
    w.set_spell_slot(1 * 64 + magic_find("fire_golem"));
    CHECK(w.cast_school_spell("fire_golem", false));
    CHECK(w.minions.size() == 1);
    CHECK(w.minions[0].mk == "fgolem");
    CHECK(w.minions[0].fade);

    // School summons fade even for Summoner
    float t0 = w.minions[0].t;
    w.tick(Input{});
    CHECK(w.minions[0].t < t0);

    // Save/load preserves book, custom slots, cooldowns, and staff spells
    Gear st = w.make_item(WEAPON, 4, "Staff");
    w.hero.gear[WEAPON] = st;
    std::string txt = save_text(w);
    World w2;
    CHECK(load_text(txt, w2));
    CHECK(w2.knows_school_spell("fire_golem"));
    CHECK(w2.hero.sl[1] == "fire_golem");
    CHECK(w2.school_spell_cd("fire_golem") > 0.0f);
    CHECK(w2.hero.gear[WEAPON].sps == st.sps);
}
