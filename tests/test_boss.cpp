// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Bosses: enrage, specials, ground zones, Crush, Doom and Burden (port of world.gd _boss_phase and friends).
#include "../src/core/world.h"
#include "check.h"

static World arena() {
    World w;
    w.init_game(3, "Warrior", 1);
    w.enemies.clear();
    w.items.clear();
    w.map.reset(25, 11, tile::WALL);
    for (int y = 1; y < 10; y++) for (int x = 1; x < 24; x++) w.map.set(x, y, tile::FLOOR);
    w.hero.x = 3.5f; w.hero.y = 5.5f;
    w.need_kills = 99;
    w.flow.clear();
    w.hero.hp = w.hero.max_hp = 100000;
    return w;
}

// a quiet boss: every timer far away unless the test sets it
static Enemy boss(int kind, float x, float y) {
    Enemy e; e.k = 'B'; e.name = std::string(boss_def(kind).name); e.ai = Ai::Boss; e.boss = true; e.boss_kind = kind;
    e.x = e.hx = x; e.y = e.hy = y; e.hp = e.max_hp = 1000; e.atk = 10; e.spd = 1.8f; e.id = 50;
    e.cd = 99; e.sp_t = 99; e.zn_t = 99; e.mech_t = 99;
    return e;
}

static void run(World& w, float secs) { for (int t = 0; t < (int)(secs * 60); t++) w.tick(Input{}); }

TEST(boss_enrages_at_half_life) {
    World w = arena();
    Enemy b = boss(0, 9.5f, 5.5f); b.hp = 500;
    w.enemies.push_back(b);
    w.tick(Input{});
    CHECK(w.enemies[0].enr);
    CHECK(w.enemies[0].spd > 2.3f);
    CHECK(w.enemies[0].atk == 12);
    CHECK(w.enemies.size() == 3); // two minions of its kind
    CHECK(w.enemies[1].k == 'A' && w.enemies[1].minion);
}

TEST(frost_matriarch_nova_fires_twelve) {
    World w = arena();
    Enemy b = boss(4, 9.5f, 5.5f); b.sp_t = 0;
    w.enemies.push_back(b);
    w.tick(Input{});
    CHECK(w.shots.size() == 12);
    CHECK(w.enemies[0].sp_t > 4.9f);
}

TEST(colossus_slam_zone_hits_only_inside) {
    World w = arena();
    Enemy b = boss(6, 9.5f, 5.5f); b.zn_t = 0;
    w.enemies.push_back(b);
    w.tick(Input{});
    CHECK(w.zones.size() == 1 && w.zones[0].rad == 2.5f);
    // the hero far away is safe
    int hp = w.hero.hp;
    w.enemies[0].stun_t = 5;
    run(w, 1.3f);
    CHECK(w.zones.empty());
    CHECK(w.hero.hp == hp);
    // standing inside hurts
    w.add_zone({3.5f, 5.5f}, 1.0f, 0.5f, 40);
    run(w, 0.6f);
    CHECK(w.hero.hp < hp);
}

TEST(zone_never_lands_in_a_wall) {
    World w = arena();
    w.add_zone({0.5f, 0.5f}, 1.0f, 1.0f, 10);
    CHECK(w.zones.empty());
}

TEST(frozen_ring_slows) {
    World w = arena();
    w.add_zone({3.5f, 5.5f}, 1.0f, 0.2f, 5, true);
    run(w, 0.3f);
    CHECK(w.hero.slow_t > 1.5f);
}

TEST(crush_hits_in_sight) {
    World w = arena();
    w.floor_num = 30;
    Enemy b = boss(0, 9.5f, 5.5f); b.mech_t = 0;
    w.enemies.push_back(b);
    w.tick(Input{});
    CHECK(w.enemies[0].cr_t > 2.5f);
    w.enemies[0].stun_t = 10; // it stays put, the wind up keeps running
    int hp = w.hero.hp;
    run(w, 2.7f);
    CHECK(w.enemies[0].cr_t == 0);
    CHECK(hp - w.hero.hp == 25000); // a tank takes 25% of its life at floor 30
}

TEST(crush_misses_behind_a_wall) {
    World w = arena();
    w.floor_num = 30;
    for (int y = 1; y < 10; y++) w.map.set(6, y, tile::WALL);
    Enemy b = boss(0, 9.5f, 5.5f); b.cr_t = 0.1f; b.stun_t = 10;
    w.enemies.push_back(b);
    int hp = w.hero.hp;
    run(w, 0.3f);
    CHECK(w.hero.hp == hp);
}

TEST(doom_bleeds_and_a_potion_cleanses) {
    World w = arena();
    w.floor_num = 45;
    Enemy b = boss(0, 9.5f, 5.5f); b.mech_t = 0; b.mech_n = 1; // the second mechanic is Doom
    w.enemies.push_back(b);
    w.tick(Input{});
    CHECK(w.hero.doom_t > 5.9f);
    w.enemies[0].stun_t = 10;
    int hp = w.hero.hp;
    run(w, 1.05f);
    CHECK(hp - w.hero.hp == 4842); // (7% + 5% x depth 15/70) x 0.6 solo, one tick
    w.hero.doom = 10; w.hero.pot = 1;
    Input in; in.potion = true;
    w.tick(in);
    CHECK(w.hero.doom_t == 0);
}

TEST(doom_ends_with_the_boss) {
    World w = arena();
    w.hero.doom_t = 5; w.hero.doom = 99999;
    w.tick(Input{});
    CHECK(w.hero.doom_t == 0);
}

TEST(burden_inside_is_lighter_than_outside) {
    World w = arena();
    w.zones.push_back({3.5f, 5.5f, 1.9f, 0.1f, 3.2f, 0, false, true});
    int hp = w.hero.hp;
    run(w, 0.2f);
    CHECK(hp - w.hero.hp == 17500); // 35% shared by a tank, who counts as two
    w.zones.push_back({12.5f, 5.5f, 1.9f, 0.1f, 3.2f, 0, false, true});
    hp = w.hero.hp;
    run(w, 0.2f);
    CHECK(hp - w.hero.hp == 55000);
}

TEST(boss_death_clears_the_zones) {
    World w = arena();
    Enemy b = boss(6, 9.5f, 5.5f); b.hp = 0;
    w.enemies.push_back(b);
    w.add_zone({3.5f, 5.5f}, 1.0f, 1.0f, 40);
    w.tick(Input{});
    CHECK(w.zones.empty());
}

TEST(warlord_special_is_a_charge) {
    World w = arena();
    Enemy b = boss(1, 9.5f, 5.5f); b.sp_t = 0;
    w.enemies.push_back(b);
    w.tick(Input{});
    CHECK(w.enemies[0].tele_t > 0);
    CHECK(w.enemies[0].chg_dx < -0.9f);
}

static int gear_on_ground(const World& w) {
    int n = 0;
    for (const Item& it : w.items) n += it.k == 'G' ? 1 : 0;
    return n;
}

// a boss of that kind dies on the next tick
static World slay(int kind) {
    World w = arena();
    Enemy b = boss(kind, 9.5f, 5.5f); b.hp = 0;
    w.enemies.push_back(b);
    w.tick(Input{});
    return w;
}

// port: world.gd boss kinds (ARCHDEMON 11, elders 12 to 15, VOID_LORD 17). 7.0 counted the Gatekeeper of Hell
// as the Archdemon and never counted Nhal'Zeth, and every boss left one piece
TEST(the_lords_count_for_their_achievements_and_pay_their_loot) {
    World w = slay(ARCHDEMON);
    CHECK(w.stat("arch") == 1);
    CHECK(w.stat("elder") == 0);
    CHECK(gear_on_ground(w) == 5); // the lord of Hell pays five times
    World g = slay(10);            // the Gatekeeper of Hell is no lord
    CHECK(g.stat("arch") == 0);
    CHECK(gear_on_ground(g) == 1);
    World e = slay(15);            // The Last Star, the fourth elder
    CHECK(e.stat("elder") == 1);
    CHECK(gear_on_ground(e) == 2);
    World v = slay(VOID_LORD);
    CHECK(v.stat("unmaker") == 1);
    CHECK(gear_on_ground(v) == 7);
    CHECK(v.embers_waiting() == 1); // Nhal'Zeth always leaves a Soul Ember
    CHECK(!v.ember_out.empty() && v.ember_out[0].kind == "boss" && v.ember_out[0].why == "Nhal'Zeth the Unmaker fell on floor 1");
}

// port: world.gd _heal_hero, the Eternal "heal" raises every heal, "care" only the hero's own, Wither halves them
TEST(heals_follow_wither_and_the_eternal_healing_bonuses) {
    World w = arena();
    w.hero.hp = 100;
    w.heal_hero(40);
    CHECK(w.hero.hp == 140);
    w.hero.wit_t = 3;
    w.heal_hero(40);
    CHECK(w.hero.hp == 160); // withered: half
    w.hero.wit_t = 0;
    w.et.heal = 50;
    w.et.care = 50;
    w.heal_hero(40);
    CHECK(w.hero.hp == 220); // +50% healing taken
    w.heal_hero(40, true);
    CHECK(w.hero.hp == 300); // and +50% given, from the hero's own spell
}

TEST(boss_arenas_are_large_packed_and_bosses_use_multi_pattern_attacks) {
    // 1. Boss arenas on xx5 and xx9 floors are spacious, open, and packed with arena guards + honor guards
    for (int fl : {5, 9, 15, 25, 49}) {
        World w;
        w.init_game(1337, "Warrior", fl);
        CHECK(w.rooms.size() >= 2);
        const Rect& arena_r = w.rooms.back();
        CHECK_MSG(arena_r.area() >= 100, "F%d boss arena too small (%dx%d)", fl, arena_r.w, arena_r.h);
        auto in_rect = [&](const Rect& r, V2i p) { return p.x >= r.x && p.x < r.ex() && p.y >= r.y && p.y < r.ey(); };
        // Hero spawn room is separate from the boss arena
        CHECK(!in_rect(arena_r, w.spawn));
        // Boss arena interior is completely clean and open (no stray pillars or pools from overlapped rooms)
        int blocked = 0;
        for (int y = arena_r.y; y < arena_r.ey(); y++)
            for (int x = arena_r.x; x < arena_r.ex(); x++) {
                char t = w.map.at(x, y);
                if (t == tile::WALL || t == tile::POOL) blocked++;
            }
        CHECK_MSG(blocked == 0, "F%d boss arena has %d stray wall/pool tiles inside", fl, blocked);
        // Boss arena has the boss plus multiple guards inside
        int in_arena = 0, bosses_in = 0;
        for (const Enemy& e : w.enemies) {
            if (in_rect(arena_r, {(int)e.x, (int)e.y})) {
                in_arena++;
                if (e.boss) bosses_in++;
            }
        }
        CHECK(bosses_in >= 1);
        CHECK_MSG(in_arena >= 5, "F%d boss arena has only %d enemies", fl, in_arena);
    }

    // 2. Bosses rotate through all 3 special moves (signature, heavy AoE combo, reinforcements+zoning)
    World w = arena();
    Enemy b = boss(1, 12.5f, 5.5f); // Goblin Warlord (charge boss)
    w.enemies.push_back(b);

    // Move 0: Charge
    w.enemies[0].sp_t = 0;
    w.tick(Input{});
    CHECK(w.enemies[0].tele_t > 0.0f);
    w.enemies[0].tele_t = 0.0f; w.enemies[0].chg_t = 0.0f;

    // Move 1: Warcry (shockwave ring + slam zone + adds)
    w.shots.clear(); w.zones.clear();
    w.enemies[0].sp_t = 0;
    w.tick(Input{});
    CHECK(w.shots.size() >= 8);
    CHECK(!w.zones.empty());
    CHECK(w.enemies.size() >= 3); // summoned vanguard adds!

    // Move 2: Reinforcements + aimed barrage + AoE zones
    w.shots.clear(); w.zones.clear();
    size_t before_m2 = w.enemies.size();
    w.enemies[0].sp_t = 0;
    w.tick(Input{});
    CHECK(w.enemies.size() > before_m2); // called more reinforcements
    CHECK(w.shots.size() >= 5);          // aimed fan barrage
    CHECK(!w.zones.empty());             // AoE zoning

    // 3. Bosses also rotate through multiple AoE zone patterns (signature, barrage, fissure/cross, wave)
    World wz = arena();
    wz.party_join(2, "Lyra", "Mage");
    wz.party[0].x = 18.5f; wz.party[0].y = 5.5f;
    Enemy bz = boss(6, 11.5f, 5.5f); // Obsidian Colossus
    wz.enemies.push_back(bz);

    // Pattern 0: signature slam (1 big circle)
    wz.enemies[0].zn_t = 0;
    wz.tick(Input{});
    CHECK(wz.zones.size() == 1 && wz.zones[0].rad == 2.5f);

    // Pattern 1: multi-hero barrage (hits both host and party ally + extra blasts)
    wz.zones.clear();
    wz.enemies[0].zn_t = 0;
    wz.tick(Input{});
    CHECK(wz.zones.size() >= 4);

    // Pattern 2: triple fissure / cross (many AoE circles radiating across arena)
    wz.zones.clear();
    wz.enemies[0].zn_t = 0;
    wz.tick(Input{});
    CHECK(wz.zones.size() >= 6);

    // Pattern 3: expanding staggered wave rings
    wz.zones.clear();
    wz.enemies[0].zn_t = 0;
    wz.tick(Input{});
    CHECK(wz.zones.size() >= 10);
}
