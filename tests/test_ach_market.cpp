// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Achievements (achievements.gd), Gambler (gamble.gd), Mercenaries (mercs.gd), Catalog (catalog.gd).
#include <cstdio>
#include "../src/core/achievements.h"
#include "../src/core/catalog.h"
#include "../src/core/save.h"
#include "../src/core/world.h"
#include "check.h"

TEST(achievements_unlock_embers_and_save) {
    World w;
    w.init_game(101, "Warrior", 1);
    Achievements a;
    EternalTree et;
    std::string p = "/tmp/mrpg7_test_ach.json";
    std::remove(p.c_str());
    a.path = p;

    CHECK(a.check(w, &et, "2026-12-17").empty());
    w.hero.kills = 1;
    w.floor_num = 100;
    w.hero.gold = 1000000;
    auto got = a.check(w, &et, "2026-12-17");
    CHECK(got.size() >= 6); // first_blood, f10, f25, f50, f100, rich
    CHECK(a.has("first_blood"));
    CHECK(a.has("f100"));
    CHECK(a.has("rich"));
    CHECK(et.embers >= 2); // f100 (+1) + rich (+1)

    // No double grant on second check
    int emb_before = et.embers;
    CHECK(a.check(w, &et, "2026-12-17").empty());
    CHECK(et.embers == emb_before);

    // Reload from disk
    Achievements b;
    CHECK(b.load(p));
    CHECK(b.has("first_blood"));
    CHECK(b.has("rich"));
    CHECK(b.got["rich"] == "2026-12-17");
    std::remove(p.c_str());
}

TEST(gambler_places_wagers_scales_and_tracks_stat) {
    World w;
    w.init_game(202, "Warrior", 10); // Sanctuary F10
    CHECK(w.is_safe);
    const Item* idol = nullptr;
    for (const Item& it : w.items) if (it.k == 'J') { idol = &it; break; }
    CHECK(idol != nullptr);
    w.hero.x = idol->x;
    w.hero.y = idol->y;
    CHECK(w.gambler_near() != nullptr);

    int c0 = w.gambler_cost();
    CHECK(c0 == 150 + 10 * 30);
    w.hero.gold = c0 - 1;
    CHECK(w.use_gambler()); // handled, insufficient gold
    CHECK(w.gambles == 0);

    w.hero.gold = 50000;
    CHECK(w.use_gambler());
    CHECK(w.gambles == 1);
    CHECK(w.stat("gamble") == 1);
    CHECK(w.gambler_cost() > c0); // 1.6x scaling
}

TEST(mercenaries_hire_persist_refresh_and_expire) {
    World w;
    w.init_game(303, "Warrior", 20); // Sanctuary F20
    CHECK(w.is_safe);
    int posts = 0;
    const Item* post = nullptr;
    for (const Item& it : w.items) if (it.k == 'H') { posts++; if (!post) post = &it; }
    CHECK(posts == 3);
    CHECK(post != nullptr);

    w.hero.x = post->x;
    w.hero.y = post->y;
    int cost = w.merc_cost();
    CHECK(cost == 3000 + 22 * 20 * 20);
    w.hero.gold = cost * 2;
    CHECK(w.use_merc());
    CHECK(w.stat("mercs") == 1);
    CHECK(w.minions.size() == 1);
    CHECK(w.minions[0].merc);
    CHECK(w.minions[0].until == 29);

    // Persists to F21..F29
    w.floor_num = 21;
    w.gen_floor();
    CHECK(w.minions.size() == 1);
    CHECK(w.minions[0].merc);

    // Save/load preserves merc
    std::string saved = save_text(w);
    World w2;
    CHECK(load_text(saved, w2));
    CHECK(w2.minions.size() == 1);
    CHECK(w2.minions[0].merc);
    CHECK(w2.minions[0].until == 29);

    // Expires at F30 (past yy9 = 29)
    w.floor_num = 30;
    w.gen_floor();
    bool any_merc = false;
    for (const Minion& m : w.minions) if (m.merc) any_merc = true;
    CHECK(!any_merc);
}

TEST(mercenaries_are_solo_only_and_dismissed_in_multiplayer) {
    // Multiplayer session never spawns sanctuary mercenary posts
    World mp;
    mp.is_multiplayer = true;
    mp.init_game(304, "Warrior", 20);
    int mp_posts = 0;
    for (const Item& it : mp.items) if (it.k == 'H') mp_posts++;
    CHECK(mp_posts == 0);

    // Solo sanctuary spawns 3 posts, hiring works, then a friend joining removes posts & active mercenary
    World w;
    w.init_game(305, "Warrior", 20);
    const Item* post = nullptr;
    for (const Item& it : w.items) if (it.k == 'H') { post = &it; break; }
    CHECK(post != nullptr);
    w.hero.x = post->x; w.hero.y = post->y;
    w.hero.gold = w.merc_cost() * 2;
    CHECK(w.use_merc());
    CHECK(w.minions.size() == 1 && w.minions[0].merc);

    CHECK(w.party_join(2, "Lyra", "Mage") == 2);
    int posts_after = 0, mercs_after = 0;
    for (const Item& it : w.items) if (it.k == 'H') posts_after++;
    for (const Minion& m : w.minions) if (m.merc) mercs_after++;
    CHECK(posts_after == 0 && mercs_after == 0);

    // Next sanctuary with party (or party_away) still spawns 0 mercenary posts
    w.party_leave(2, true); // kept in party_away
    w.floor_num = 30;
    w.gen_floor();
    int f30_posts = 0;
    for (const Item& it : w.items) if (it.k == 'H') f30_posts++;
    CHECK(f30_posts == 0);
}

TEST(mercenaries_are_tanky_useful_scale_with_gear_and_sustain) {
    World w;
    w.init_game(306, "Warrior", 20);
    w.hero.def = 12;
    Gear wpn = w.make_item(WEAPON, 4, "Sword");
    wpn.v = 30;
    w.hero.gear[WEAPON] = wpn;

    // Hire Sellsword Guard (guard)
    const Item* guard_post = nullptr;
    for (const Item& it : w.items) if (it.k == 'H' && it.mk == "guard") { guard_post = &it; break; }
    CHECK(guard_post != nullptr);
    w.hero.x = guard_post->x; w.hero.y = guard_post->y;
    w.hero.gold = w.merc_cost() * 3;
    CHECK(w.use_merc());
    CHECK(w.minions.size() == 1);
    Minion& g = w.minions[0];
    CHECK(g.mn == "guard");
    CHECK(g.mhp >= w.hero.max_hp * 4);  // 4.5x hero max HP
    CHECK(g.dmg > w.hero.atk);          // scales with hero's weapon + mastery, not just base atk!

    // Damage mitigation & per-hit cap: even a huge 500-raw boss slam takes <= 18% of Guard's max HP
    int hp0 = g.hp;
    w.hurt_minion(g, 500);
    int dmg_taken = hp0 - g.hp;
    CHECK(dmg_taken > 0 && dmg_taken <= (int)(g.mhp * 0.20f) + 1);

    // Move to combat arena to verify Guard Taunt, Guard Aura (-10% dmg taken), out-of-combat regen, and potion share
    w.is_safe = false;
    w.enemies.clear();
    w.map.reset(15, 11, tile::WALL);
    for (int y = 1; y < 10; y++) for (int x = 1; x < 14; x++) w.map.set(x, y, tile::FLOOR);
    w.hero.x = 5.5f; w.hero.y = 5.5f;
    g.x = 6.5f; g.y = 5.5f; g.roar = 0.0f;
    w.spawn_minion('O', 9.0f, 5.5f);
    w.enemies[0].hp = w.enemies[0].max_hp = 500;
    w.hero.prot_t = 0.0f;
    w.tick(Input{});
    CHECK(w.hero.prot_t > 0.0f);         // Guard Aura shields the hero!
    CHECK(w.enemies[0].dtn_t > 0.0f);    // Guard actually TAUNTS nearby enemies!

    // Potion heals hero AND heals injured mercenary
    w.enemies.clear();
    w.hero.hp = std::max(1, w.hero.max_hp - 10);
    w.hero.pot = 2;
    g.hp = g.mhp / 2;
    int mhp_before = g.hp;
    Input pot_in{}; pot_in.potion = true;
    w.tick(pot_in);
    CHECK(g.hp > mhp_before);

    // Out-of-combat regen heals injured mercenary over 1 second
    int mhp_regen0 = g.hp;
    for (int i = 0; i < 65; i++) w.tick(Input{});
    CHECK(g.hp > mhp_regen0);

    // Hired Archer fires piercing arrow sprites and fires a 2nd arrow when 2 enemies are visible
    World wa;
    wa.init_game(307, "Warrior", 20);
    const Item* arch_post = nullptr;
    for (const Item& it : wa.items) if (it.k == 'H' && it.mk == "archer") { arch_post = &it; break; }
    CHECK(arch_post != nullptr);
    wa.hero.x = arch_post->x; wa.hero.y = arch_post->y;
    wa.hero.gold = wa.merc_cost() * 2;
    CHECK(wa.use_merc());
    CHECK(wa.minions[0].mhp >= wa.hero.max_hp * 2); // 2.4x HP
    wa.is_safe = false;
    wa.enemies.clear();
    wa.map.reset(15, 11, tile::WALL);
    for (int y = 1; y < 10; y++) for (int x = 1; x < 14; x++) wa.map.set(x, y, tile::FLOOR);
    wa.hero.x = 4.5f; wa.hero.y = 5.5f;
    wa.minions[0].x = 5.5f; wa.minions[0].y = 5.5f; wa.minions[0].cd = 0.0f;
    wa.spawn_minion('O', 9.5f, 4.5f);
    wa.spawn_minion('O', 9.5f, 6.5f);
    wa.tick(Input{});
    CHECK(wa.shots.size() == 2);
    CHECK(wa.shots[0].look == 'a' && wa.shots[0].pierce);
}

TEST(catalog_tracks_gear_void_and_persists) {
    World w;
    w.init_game(404, "Mage", 1);
    Catalog cat;
    std::string p = "/tmp/mrpg7_test_codex.json";
    std::remove(p.c_str());
    cat.path = p;

    // Initial scan registers starter gear without popping a card
    cat.watch(0.5f, w);
    CHECK(!cat.has_card);

    // Give a new Epic Sword
    Gear g = w.make_item(WEAPON, 3, "Sword");
    w.hero.inv.push_back(g);
    w.hero.ve[0] = 2; // Void Essence 0
    cat.watch(0.5f, w);
    CHECK(cat.has("Sword:3"));
    CHECK(cat.has("ve:0"));
    CHECK(!cat.queue.empty() || cat.has_card);

    Catalog cat2;
    CHECK(cat2.load(p));
    CHECK(cat2.has("Sword:3"));
    CHECK(cat2.has("ve:0"));
    std::remove(p.c_str());
}

// bug: the catalog knew the Void by a wrong letter list (M N O P Q R), so the servants
// y z C I never showed on page 3 and N O Q R (not Void creatures) could. Godot: VoidR.DEFS.
TEST(catalog_remembers_every_void_creature_seen) {
    uint64_t vseed = 0;
    for (uint64_t s = 1; s <= 1000 && !vseed; s++) {
        World w; w.init_game(s, "Warrior", 81, "ENDLESS");
        if (w.is_void(81)) vseed = s;
    }
    CHECK(vseed > 0);
    World w; w.init_game(vseed, "Warrior", 81, "ENDLESS");
    CHECK(w.is_visible((int)w.hero.x, (int)w.hero.y));
    w.enemies.clear();
    for (char k : std::string("bkstuvwxyzCIMPNOQR")) {
        Enemy e; e.k = k; e.x = w.hero.x; e.y = w.hero.y; e.hp = e.max_hp = 10;
        w.enemies.push_back(e);
    }
    Enemy lord; lord.k = 'B'; lord.boss = true; lord.boss_kind = VOID_WARDEN + 2; lord.x = w.hero.x; lord.y = w.hero.y; lord.hp = lord.max_hp = 99;
    w.enemies.push_back(lord);
    Catalog cat;
    cat.watch(0.5f, w);
    for (char k : std::string("bkstuvwxyzCIMP")) CHECK(cat.has(std::string("v:") + k));
    for (char k : std::string("NOQR")) CHECK(!cat.has(std::string("v:") + k));
    CHECK(cat.has("v:B" + std::to_string(VOID_WARDEN + 2)));
}
