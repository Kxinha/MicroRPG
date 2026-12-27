// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Powers of Legendary+ gear (port of world.gd _weapon_power, _damage_player and friends).
#include <vector>
#include "../src/core/world.h"
#include "check.h"

static World arena(const char* cls = "Warrior") {
    World w;
    w.init_game(7, cls, 1);
    w.enemies.clear();
    w.items.clear();
    w.map.reset(11, 7, tile::WALL);
    for (int y = 1; y < 6; y++) for (int x = 1; x < 10; x++) w.map.set(x, y, tile::FLOOR);
    w.hero.x = 3.5f; w.hero.y = 3.5f;
    w.need_kills = 99;
    w.flow_from = {-1, -1};
    w.hero.crit = 0;
    return w;
}

static Enemy dummy(float x, float y, int hp, char k = 'S') {
    Enemy e; e.k = k; e.name = "Dummy"; e.x = x; e.y = y; e.hp = e.max_hp = hp; e.atk = 1; e.spd = 0; e.nokb = true;
    e.id = 100 + (int)(x * 10);
    return e;
}

static void wear(World& w, int slot, const char* kind, int tier, int v = 0) {
    Gear g = w.make_item(slot, tier, kind);
    g.v = v;
    g.mods = {};
    w.hero.gear[(size_t)slot] = g;
}

// one blow to the right, then wait out the cooldown; returns the damage dealt to enemy 0
static int blow(World& w) {
    int before = w.enemies.empty() ? 0 : w.enemies[0].hp;
    Input in; in.attack = true; in.aim_x = 1;
    w.tick(in);
    int dealt = w.enemies.empty() ? before : before - w.enemies[0].hp;
    for (int t = 0; t < 60; t++) w.tick(Input{});
    return dealt;
}

TEST(power_only_from_legendary) {
    World w = arena();
    wear(w, WEAPON, "Axe", 3);
    CHECK(w.gpow("Axe") == 0);
    wear(w, WEAPON, "Axe", 4);
    CHECK(w.gpow("Axe") == 30);
    CHECK(w.gpow("Sword") == 0);
}

TEST(executioner_hits_the_wounded_harder) {
    World a = arena(), b = arena();
    wear(a, WEAPON, "Axe", 3); wear(b, WEAPON, "Axe", 6); // 70%
    a.enemies.push_back(dummy(4.3f, 3.5f, 1000)); b.enemies.push_back(dummy(4.3f, 3.5f, 1000));
    a.enemies[0].hp = b.enemies[0].hp = 300; // below 40%
    int da = blow(a), db = blow(b);
    CHECK(db > da);
}

TEST(katana_strikes_twice_sometimes) {
    World w = arena();
    wear(w, WEAPON, "Katana", 6); // 40%
    w.enemies.push_back(dummy(4.3f, 3.5f, 100000));
    std::vector<int> seen;
    int lo = 1 << 30;
    for (int i = 0; i < 80; i++) { int d = blow(w); seen.push_back(d); lo = std::min(lo, d); }
    bool twice = false; // the Katana also has 15% weapon crit, so look for exactly double the plain blow
    for (int d : seen) twice = twice || d == lo * 2;
    CHECK(twice);
}

TEST(wildfire_burns_and_burns_kill) {
    World w = arena();
    wear(w, WEAPON, "Sword", 6); // 60%
    w.enemies.push_back(dummy(4.3f, 3.5f, 100000));
    bool burned = false;
    for (int i = 0; i < 30 && !burned; i++) { blow(w); burned = w.enemies[0].burn_t > 0; }
    CHECK(burned);
    w.enemies[0].hp = 1;
    w.enemies[0].burn_t = 2;
    int kills = w.hero.kills;
    for (int t = 0; t < 60; t++) w.tick(Input{});
    CHECK(w.enemies.empty());
    CHECK(w.hero.kills == kills + 1); // a burn kill is paid like a blow
}

TEST(maul_quake_stuns_the_crowd) {
    World w = arena();
    wear(w, WEAPON, "Maul", 6); // 26%
    w.enemies.push_back(dummy(4.3f, 3.5f, 100000));
    w.enemies.push_back(dummy(5.3f, 3.5f, 100000));
    bool stunned = false;
    for (int i = 0; i < 60 && !stunned; i++) {
        Input in; in.attack = true; in.aim_x = 1;
        w.tick(in);
        stunned = w.enemies[1].stun_t > 0;
        for (int t = 0; t < 60; t++) w.tick(Input{});
    }
    CHECK(stunned);
}

TEST(stunned_enemy_does_not_move) {
    World w = arena();
    Enemy e = dummy(7.5f, 3.5f, 100); e.spd = 2; e.hunt_t = 10; e.stun_t = 1.0f;
    w.enemies.push_back(e);
    for (int t = 0; t < 30; t++) w.tick(Input{});
    CHECK(w.enemies[0].x == 7.5f);
    for (int t = 0; t < 90; t++) w.tick(Input{});
    CHECK(w.enemies[0].x < 7.5f);
}

// Godot bug found in the port: Knuckles counted its hits in the kill combo. Here they are apart.
TEST(knuckles_every_fifth_hit_and_kill_combo_untouched) {
    World w = arena("Rogue");
    wear(w, WEAPON, "Knuckles", 6); // +250%
    Enemy e = dummy(4.0f, 3.5f, 100000); e.chase = true; // already saw the hero: no Backstab
    w.enemies.push_back(e);
    w.hero.combo = 3; w.hero.combo_t = 100;
    int d[5];
    for (int& x : d) x = blow(w);
    CHECK(d[4] > d[0] * 3);
    CHECK(w.hero.combo == 3);
}

TEST(ricochet_kill_is_paid) {
    World w = arena();
    wear(w, WEAPON, "Bow", 6); // 65% to a second enemy
    w.enemies.push_back(dummy(4.3f, 3.5f, 100000));
    w.enemies.push_back(dummy(6.3f, 3.5f, 1)); // out of the swing, in ricochet range
    blow(w);
    CHECK(w.enemies.size() == 1);
    CHECK(w.hero.kills == 1);
}

TEST(leather_dodges_and_shield_blocks) {
    World w = arena("Rogue");
    wear(w, ARMOR, "Leather", 6);   // 18% dodge
    wear(w, OFF, "Shield", 6);      // 22% block
    int dodged = 0;
    for (int i = 0; i < 400; i++) {
        int hp = w.hero.hp = 1000; w.hero.max_hp = 1000; w.hero.invuln = 0;
        w.damage_hero(50, "test");
        if (w.hero.hp == hp) dodged++;
    }
    CHECK(dodged > 40 && dodged < 120);
}

TEST(phoenix_saves_once_per_floor) {
    World w = arena();
    wear(w, ARMOR, "armor", 6); // 50%
    w.hero.hp = 5;
    w.damage_hero(1000, "test");
    CHECK(w.hero.alive);
    CHECK(w.hero.hp == w.hero.max_hp / 2);
    w.hero.invuln = 0;
    w.damage_hero(100000, "test");
    CHECK(!w.hero.alive);
}

TEST(thorns_hurt_the_attacker) {
    World w = arena();
    w.hero.gear[RING].mods[M_THORNS] = 7;
    w.enemies.push_back(dummy(4.0f, 3.5f, 100));
    w.damage_hero(5, "test");
    CHECK(w.enemies[0].hp == 93);
}

TEST(talisman_hood_cloak) {
    World w = arena();
    int heal = w.potion_heal();
    float crit = w.eff_crit();
    wear(w, NECK, "Talisman", 6); // +60% potions
    wear(w, HEAD, "Hood", 6);     // +12% crit
    CHECK(w.potion_heal() == (int)(10 * 1.6f));
    CHECK(heal == 10);
    CHECK(w.eff_crit() > crit + 0.11f);
}

TEST(robe_scythe_quiver_throwing_powers) {
    World w = arena();
    w.hero.cls = "Mage";
    w.hero.max_hp = 100; w.hero.hp = 100;
    w.hero.max_mp = 100; w.hero.mp = 100;
    wear(w, ARMOR, "Robe", 6); // 60% damage paid with mana
    w.damage_hero(50, "hit");
    CHECK(w.hero.mp < 100.0f);
    CHECK(w.hero.hp > 50);

    World ws = arena();
    ws.hero.cls = "Summoner";
    ws.hero.max_hp = ws.hero.hp = 100;
    wear(ws, WEAPON, "Scythe", 6); // +25% per skeleton
    Enemy e{}; e.id = 1; e.k = 'S'; e.x = ws.hero.x + 1; e.y = ws.hero.y; e.hp = 100; e.max_hp = 100;
    int d0 = ws.weapon_power(e, "Scythe", 25, 100, false);
    // Raise real skeletons (mk == "skel" and mk == "archer"), NOT fake merc mn!
    ws.raise_minion("skel", {ws.hero.x + 0.5f, ws.hero.y}, 30, 5, 6);
    ws.raise_minion("archer", {ws.hero.x - 0.5f, ws.hero.y}, 30, 5, 3);
    int d2 = ws.weapon_power(e, "Scythe", 25, 100, false);
    CHECK(d0 == 100);
    CHECK(d2 == 150);
    // Another player's skeleton in multiplayer must NOT count for this hero's Scythe
    Minion ally_skel = ws.minions[0];
    ally_skel.owner_pid = 2;
    ws.minions.push_back(ally_skel);
    CHECK(ws.weapon_power(e, "Scythe", 25, 100, false) == 150);

    World wr = arena();
    wr.hero.cls = "Ranger";
    wear(wr, WEAPON, "Throwing", 6);
    wear(wr, OFF, "Quiver", 6);
    bool multi = false;
    for (int i = 0; i < 40; i++) {
        wr.shots.clear(); wr.hero.cd = 0;
        Input in{}; in.attack = true;
        wr.tick(in);
        if (wr.shots.size() >= 2) { multi = true; break; }
    }
    CHECK(multi);
}
