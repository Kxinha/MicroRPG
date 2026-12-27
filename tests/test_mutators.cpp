// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Mutators (base + deadly mutators.gd) and The Reaper.
#include <cmath>
#include "../src/core/save.h"
#include "../src/core/world.h"
#include "check.h"

static World mut_room(const char* mut = "") {
    World w;
    w.init_game(13, "Mage", 12);
    w.enemies.clear();
    w.items.clear();
    w.zones.clear();
    w.shots.clear();
    w.map.reset(25, 11, tile::WALL);
    for (int y = 1; y < 10; y++) for (int x = 1; x < 24; x++) w.map.set(x, y, tile::FLOOR);
    w.hero.x = 5.5f; w.hero.y = 5.5f; w.hero.fx = 1; w.hero.fy = 0;
    w.hero.lv = 12;
    w.hero.hp = w.hero.max_hp = 200;
    w.hero.mp = w.hero.max_mp = 100;
    w.hero.atk = 20;
    w.hero.crit = 0;
    w.mutator = mut;
    w.mut_sub[0].clear(); w.mut_sub[1].clear();
    w.reaper = Reaper{};
    w.need_kills = 99;
    w.flow.clear();
    return w;
}

TEST(silence_blocks_skill_spells_and_ult) {
    World w = mut_room("Silence");
    w.hero.ult = 100;
    CHECK(!w.cast_spell(0));
    CHECK(!w.cast_ult());
    float mp0 = w.hero.mp;
    w.cast_class_skill();
    CHECK(w.hero.mp == mp0);
    CHECK(w.hero.skill_cd == 0.0f);
}

TEST(drought_stops_mana_and_fury_regen) {
    World w = mut_room("Drought");
    w.hero.mp = 20;
    for (int t = 0; t < 120; t++) w.tick(Input{});
    CHECK(w.hero.mp == 20.0f);
}

TEST(glass_cannon_and_thorns_and_bloodmoon) {
    World w = mut_room("Glass Cannon");
    Enemy e; e.id = 1; e.k = 'O'; e.name = "Orc"; e.x = e.hx = 6.3f; e.y = e.hy = 5.5f;
    e.hp = e.max_hp = 300; e.atk = 10; e.spd = 0; e.cd = 99; e.stun_t = 99;
    w.mut_on_spawn(e);
    CHECK(e.atk == 20);
    CHECK(w.mut_xp_mult() > 1.6f);

    World wt = mut_room("Thorns");
    wt.hero.hp = wt.hero.max_hp = 200;
    wt.mut_on_player_hit(100);
    CHECK(wt.hero.hp < 200);

    World wb = mut_room("Bloodmoon");
    Enemy eb = e; eb.hp = 100; eb.max_hp = 300;
    wb.mut_on_enemy_melee(eb);
    CHECK(eb.hp == 160);
}

TEST(bleeding_drains_but_never_kills_and_kill_heals) {
    World w = mut_room("Bleeding");
    w.hero.hp = 2;
    for (int t = 0; t < 180; t++) w.tick(Input{}); // 3 seconds
    CHECK(w.hero.alive);
    CHECK(w.hero.hp == 1);
    Enemy dead; dead.k = 'S';
    w.mut_on_kill(dead);
    CHECK(w.hero.hp > 1);
}

TEST(leech_floor_drains_when_still) {
    World w = mut_room("Leech Floor");
    w.hero.hp = 200;
    for (int t = 0; t < 120; t++) w.tick(Input{}); // 2 seconds standing still
    CHECK(w.hero.hp < 200);
}

TEST(pandemonium_combines_two_and_reaper_arrives_on_doom_clock) {
    World w = mut_room("Doom Clock");
    w.mut_after_spawn();
    CHECK(w.reaper.active);
    CHECK(!w.reaper.on);
    CHECK(w.reaper.left <= 40.1f);
    w.reaper.left = 0.01f;
    w.tick(Input{});
    CHECK(w.reaper.on);

    // Save/load preserves mutator and Reaper state
    w.mutator = "Pandemonium";
    w.mut_sub[0] = "Bloodmoon";
    w.mut_sub[1] = "Thorns";
    CHECK(w.has_mut("Bloodmoon") && w.has_mut("Thorns") && !w.has_mut("Silence"));
    std::string txt = save_text(w);
    World w2;
    CHECK(load_text(txt, w2));
    CHECK(w2.mutator == "Pandemonium");
    CHECK(w2.has_mut("Bloodmoon") && w2.has_mut("Thorns"));
    CHECK(w2.reaper.active && w2.reaper.on);
}

// the floor banner said "Leech Floor. Leech Floor": the text of a mutator is what it does (world.gd MUTATORS)
TEST(mutator_text_tells_what_the_floor_does) {
    World w;
    w.init_game(3, "Warrior", 1);
    w.mutator = "Leech Floor";
    CHECK(w.mutator_text() == "Stand still and the floor drains your life. +40% XP");
    w.mutator = "Darkness";
    CHECK(w.mutator_text() == "Torches burn low, 2 less sight. +30% XP");
    w.mutator = "Pandemonium"; w.mut_sub[0] = "Thorns"; w.mut_sub[1] = "Mirror";
    CHECK(w.mutator_text().rfind("Thorns and Mirror at once. Monsters hurt you back", 0) == 0);
    w.mutator.clear();
    CHECK(w.mutator_text().empty());
}

// bug: every floor of the Daily has one of its five mutators in Godot, the port rolled the normal ones
TEST(daily_floors_always_have_a_daily_mutator) {
    const std::string DAILY[5] = {"Darkness", "Frenzy", "Cursed", "Brittle", "Ironhide"};
    for (int fl : {1, 2, 5, 9, 13}) {
        World w; w.init_game(2024, "Warrior", fl, "DAILY");
        bool ok = false;
        for (const std::string& m : DAILY) ok = ok || w.mutator == m;
        CHECK(ok);
    }
    World s; s.init_game(2024, "Warrior", 10, "DAILY");
    CHECK(s.mutator.empty()); // never in the sanctuary
}

// bug: Elite Pack promised three elites in every room and did nothing
TEST(elite_pack_puts_three_elites_in_every_room) {
    bool seen = false;
    for (uint64_t s = 1; s <= 600 && !seen; s++) {
        World w; w.init_game(s, "Warrior", 14, "ENDLESS");
        if (w.mutator != "Elite Pack") continue;
        seen = true;
        int elites = 0;
        for (const Enemy& e : w.enemies) elites += e.elite && !e.boss;
        CHECK(elites >= 3 * ((int)w.rooms.size() - 1));
    }
    CHECK(seen);
}

// bug: the Sigil of the Horde promised ten times as many monsters, the floors kept their count
TEST(sigil_of_the_horde_brings_ten_times_the_monsters) {
    World a; a.init_game(321, "Warrior", 11, "ENDLESS");
    World b; b.init_game(321, "Warrior", 11, "ENDLESS");
    b.curses = {"horde"};
    b.gen_floor();
    a.gen_floor();
    CHECK(b.enemies.size() > a.enemies.size() * 5);
    CHECK(b.enemies.size() <= 900 + 40); // the cap, plus what comes after the rooms
}

TEST(every_mutator_has_tooltip_rule_text) {
    const char* all[] = {
        "Darkness", "Swarm", "Gold Rush", "Frenzy", "Cursed", "Brittle", "Ironhide",
        "Bloodmoon", "Vengeful", "Splitter", "Thorns", "Silence", "Drought", "Bleeding", "Glass Cannon",
        "Hunted", "Collapse", "Doom Clock", "Leech Floor", "Mirror", "No Retreat", "Elite Pack", "Pandemonium"
    };
    for (const char* m : all) CHECK(!mutator_rule_text(m).empty());
}
