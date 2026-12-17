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
