// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Spells on keys 1 to 5, spell ground and buffs (port of spells.gd and world.gd _tick_ground).
#include "../src/core/world.h"
#include "check.h"

static World room(const char* cls, int lv = 30) {
    World w;
    w.init_game(3, cls, 1);
    w.enemies.clear();
    w.items.clear();
    w.map.reset(25, 11, tile::WALL);
    for (int y = 1; y < 10; y++) for (int x = 1; x < 24; x++) w.map.set(x, y, tile::FLOOR);
    w.hero.x = 5.5f; w.hero.y = 5.5f; w.hero.fx = 1; w.hero.fy = 0;
    w.hero.lv = lv;
    w.hero.mp = w.hero.max_mp = 200;
    w.hero.hp = w.hero.max_hp = 100;
    w.need_kills = 99;
    w.flow.clear();
    return w;
}

static Enemy dummy(float x, float y, int hp = 100000) {
    Enemy e; e.k = 'S'; e.name = "Slime"; e.ai = Ai::Chase; e.x = e.hx = x; e.y = e.hy = y;
    e.hp = e.max_hp = hp; e.atk = 0; e.spd = 0; e.cd = 99; e.stun_t = 99; e.id = 100 + (int)(x * 10);
    return e;
}

static Input key(int n) { Input in; in.spell = n; return in; }
static void run(World& w, float secs) { for (int t = 0; t < (int)(secs * 60); t++) w.tick(Input{}); }

TEST(spells_need_their_level) {
    World w = room("Mage", 5);
    w.tick(key(1)); // Frost Nova, level 3
    CHECK(w.hero.sp_cd[0] > 0);
    w.tick(key(2)); // Flame Wave, level 6
    CHECK(w.hero.sp_cd[1] == 0);
}

TEST(spell_costs_mana_and_waits) {
    World w = room("Mage");
    float mp = w.hero.mp;
    w.tick(key(1));
    CHECK(w.hero.mp < mp - 6);
    CHECK(w.hero.sp_cd[0] > 8.9f);
    mp = w.hero.mp;
    w.tick(key(1)); // still recharging
    CHECK(w.hero.mp >= mp);
}

TEST(no_mana_no_spell) {
    World w = room("Mage");
    w.hero.mp = 1;
    w.tick(key(1));
    CHECK(w.hero.sp_cd[0] == 0);
}

TEST(frost_nova_freezes_around) {
    World w = room("Mage");
    Enemy e = dummy(7.0f, 5.5f); e.stun_t = 0;
    w.enemies.push_back(e);
    w.tick(key(1));
    CHECK(w.enemies[0].stun_t > 2.0f);
    CHECK(w.enemies[0].hp < 100000);
}

TEST(meteor_channels_then_falls) {
    World w = room("Mage");
    w.enemies.push_back(dummy(10.5f, 5.5f));
    w.tick(key(4));
    CHECK(w.hero.chan_t > 0.6f);
    CHECK(w.enemies[0].hp == 100000);
    run(w, 0.8f);
    CHECK(w.hero.chan_t == 0);
    CHECK(w.enemies[0].hp < 100000);
    CHECK(!w.grounds.empty()); // the crater burns
}

TEST(channel_slows_the_feet) {
    World a = room("Mage"), b = room("Mage");
    b.tick(key(5)); // Blizzard, 1.2 s cast
    a.tick(Input{});
    Input walk; walk.dx = 1;
    for (int t = 0; t < 30; t++) { a.tick(walk); b.tick(walk); }
    CHECK(b.hero.x < a.hero.x - 0.5f);
}

TEST(fire_ground_burns_over_time) {
    World w = room("Mage");
    w.enemies.push_back(dummy(9.5f, 5.5f));
    w.add_ground(GroundKind::Fire, {9.5f, 5.5f}, 2.0f, 10, 1.0f);
    run(w, 1.1f);
    CHECK(w.enemies[0].hp < 100000 - 20);
    run(w, 1.5f);
    CHECK(w.grounds.empty());
}

TEST(snare_trap_springs_on_the_first) {
    World w = room("Ranger");
    w.tick(key(1));
    CHECK(w.grounds.size() == 1 && w.grounds[0].kind == GroundKind::Trap);
    Enemy e = dummy(w.grounds[0].x, w.grounds[0].y); e.stun_t = 0;
    w.enemies.push_back(e);
    w.tick(Input{});
    CHECK(w.grounds.empty());
    CHECK(w.enemies[0].stun_t > 2.0f);
}

TEST(piercing_shot_goes_through) {
    World w = room("Ranger");
    w.enemies.push_back(dummy(8.5f, 5.5f));
    w.enemies.push_back(dummy(11.5f, 5.5f));
    w.tick(key(2));
    run(w, 1.0f);
    CHECK(w.enemies[0].hp < 100000 && w.enemies[1].hp < 100000);
}

TEST(explosive_arrow_blasts_and_burns) {
    World w = room("Ranger");
    w.enemies.push_back(dummy(9.5f, 5.5f));
    w.enemies.push_back(dummy(9.5f, 6.8f));
    w.tick(key(4));
    run(w, 1.0f);
    CHECK(w.enemies[1].hp < 100000);
    bool fire = false;
    for (const Ground& g : w.grounds) fire = fire || g.kind == GroundKind::Fire;
    CHECK(fire);
}

TEST(fury_spell_costs_fury) {
    World w = room("Warrior");
    w.hero.mp = 30;
    w.tick(key(1)); // Shield Bash, 20 Fury
    CHECK(w.hero.mp == 10);
    CHECK(w.hero.sp_cd[0] > 4.1f && w.hero.sp_cd[0] < 4.3f); // 6 s x 0.7
}

TEST(avatar_halves_damage_and_rage_hits_harder) {
    World w = room("Warrior");
    w.hero.def = 0;
    w.hero.guard_t = 5;
    int hp = w.hero.hp;
    w.damage_hero(20, "test");
    int guarded = hp - w.hero.hp;
    World b = room("Warrior");
    b.hero.def = 0;
    hp = b.hero.hp;
    b.damage_hero(20, "test");
    CHECK(guarded < hp - b.hero.hp);
    World r = room("Warrior");
    r.enemies.push_back(dummy(6.3f, 5.5f));
    r.hero.rage_t = 5;
    Input atk; atk.attack = true;
    r.tick(atk);
    World n = room("Warrior");
    n.enemies.push_back(dummy(6.3f, 5.5f));
    n.tick(atk);
    CHECK(100000 - r.enemies[0].hp >= 100000 - n.enemies[0].hp);
}

TEST(guardian_angel_saves_once) {
    World w = room("Cleric");
    w.hero.angel_t = 5;
    w.hero.hp = 3;
    w.damage_hero(500, "test");
    CHECK(w.hero.alive && w.hero.hp == 1);
    CHECK(w.hero.angel_t == 0);
}

TEST(bone_shield_soaks) {
    World w = room("Summoner");
    w.tick(key(2));
    CHECK(w.hero.bone >= 35);
    int hp = w.hero.hp;
    w.damage_hero(10, "test");
    CHECK(w.hero.hp == hp);
}

TEST(smoke_bomb_hides) {
    World w = room("Rogue");
    w.hero.mp = 100;
    Enemy e = dummy(8.5f, 5.5f); e.stun_t = 0; e.spd = 1;
    w.enemies.push_back(e);
    w.tick(key(2));
    CHECK(w.hero.hide_t > 2.5f);
    run(w, 0.5f);
    CHECK(!w.enemies[0].chase || w.enemies[0].hunt_t <= 0);
}

TEST(poison_blade_poisons_the_next_hits) {
    World w = room("Rogue");
    w.hero.mp = 100;
    w.enemies.push_back(dummy(6.3f, 5.5f));
    w.tick(key(1));
    CHECK(w.hero.venom == 14);
    Input atk; atk.attack = true;
    w.tick(atk);
    CHECK(w.hero.venom == 13);
    CHECK(w.enemies[0].psn_t > 3.5f);
}

TEST(cleric_aura_heals_slowly) {
    World w = room("Cleric");
    w.hero.hp = 50;
    run(w, 4.0f);
    CHECK(w.hero.hp >= 53); // 1% a second
}

TEST(holy_circle_follows_and_heals) {
    World w = room("Paladin");
    w.hero.hp = 50;
    w.tick(key(2)); // Consecrate
    CHECK(w.grounds.size() == 1);
    Input walk; walk.dx = 1;
    for (int t = 0; t < 60; t++) w.tick(walk);
    CHECK(std::fabs(w.grounds[0].x - w.hero.x) < 0.01f);
    CHECK(w.hero.hp > 50);
}

TEST(spell_cast_and_fx_seq_increment) {
    World w = room("Mage", 10);
    CHECK(w.hero.spell_n == 0);
    w.tick(key(1)); // Frost Nova
    CHECK(w.hero.spell_n == 1);
    CHECK(w.hero.spell_last == 0);
    uint32_t max_seq = 0;
    for (const Float& f : w.floats) { CHECK(f.seq > 0); max_seq = std::max(max_seq, f.seq); }
    for (const Slash& s : w.slashes) { CHECK(s.seq > 0); max_seq = std::max(max_seq, s.seq); }
    CHECK(max_seq > 0);
    w.tick(key(2)); // Flame Wave
    CHECK(w.hero.spell_n == 2);
    CHECK(w.hero.spell_last == 1);
}
