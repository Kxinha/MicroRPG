// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Class & character audit regression tests: party passives (Paladin Righteous Blow, Cleric Grace),
// Shaman Static kill credit & Fetish totem duration, Lasting Empower scaling on stuns/dots,
// Shadow Dance rank scaling, Club Ancestral Mend party heal, Bow Ricochet credit, Poleaxe vs Ai::Shield.
#include "../src/core/world.h"
#include "check.h"

namespace {
World open_room(const char* cls, int lv = 30) {
    World w;
    w.init_game(17, cls, 1);
    w.enemies.clear();
    w.items.clear();
    w.grounds.clear();
    w.minions.clear();
    w.shots.clear();
    w.map.reset(25, 13, tile::WALL);
    for (int y = 1; y < 12; y++) for (int x = 1; x < 24; x++) w.map.set(x, y, tile::FLOOR);
    w.hero.x = 6.5f; w.hero.y = 6.5f; w.hero.fx = 1.0f; w.hero.fy = 0.0f;
    w.hero.lv = lv;
    w.hero.hp = w.hero.max_hp = 200;
    w.hero.mp = w.hero.max_mp = 200;
    w.hero.crit = 0.0f;
    w.need_kills = 99;
    w.flow.clear();
    return w;
}

Enemy dummy_at(int id, float x, float y, int hp = 5000, char k = 'S', Ai ai = Ai::Chase) {
    Enemy e;
    e.id = id; e.k = k; e.name = "Dummy"; e.ai = ai;
    e.x = e.hx = x; e.y = e.hy = y;
    e.hp = e.max_hp = hp; e.atk = 0; e.spd = 0; e.cd = 99;
    e.chase = true;
    return e;
}
} // namespace

TEST(paladin_righteous_blow_heals_nearby_party_ally) {
    World w = open_room("Paladin");
    w.party_join(2, "Ally", "Mage");
    w.party[0].x = w.party[0].full.x = 7.5f;
    w.party[0].y = w.party[0].full.y = 6.5f;
    w.party[0].hp = w.party[0].full.hp = 50;
    w.party[0].max_hp = w.party[0].full.max_hp = 200;
    w.enemies.push_back(dummy_at(1, 7.2f, 6.5f));
    w.hero.hits = 3; // next hit is the 4th (Righteous Blow)
    w.class_passive(w.enemies[0], 10);
    CHECK(w.party[0].full.hp > 50);
}

TEST(cleric_grace_heals_most_hurt_ally_even_when_cleric_full) {
    World w = open_room("Cleric");
    w.hero.hp = w.hero.max_hp = 200; // Cleric is at 100% HP
    w.party_join(2, "Tank", "Warrior");
    w.party[0].x = w.party[0].full.x = 8.0f;
    w.party[0].y = w.party[0].full.y = 6.5f;
    w.party[0].hp = w.party[0].full.hp = 40;
    w.party[0].max_hp = w.party[0].full.max_hp = 200;
    w.enemies.push_back(dummy_at(1, 7.5f, 6.5f));
    w.hero.hits = 2; // next hit is the 3rd (Grace)
    w.class_passive(w.enemies[0], 10);
    CHECK(w.party[0].full.hp > 40);
}

TEST(shaman_static_sets_last_pid_and_wakes_enemies) {
    World w = open_room("Shaman");
    w.enemies.push_back(dummy_at(1, 7.2f, 6.5f));
    Enemy sleepy = dummy_at(2, 8.5f, 6.5f);
    sleepy.chase = false; sleepy.asleep = true; sleepy.last_pid = 1;
    w.enemies.push_back(sleepy);
    w.active_pid = 2;
    w.hero.hits = 4; // 5th hit triggers Static
    w.class_passive(w.enemies[0], 20);
    CHECK(w.enemies[1].hp < 5000);
    CHECK(w.enemies[1].last_pid == 2);
    CHECK(w.enemies[1].chase);
    CHECK(!w.enemies[1].asleep);
}

TEST(shaman_fetish_extends_storm_totem_and_spirit_surge) {
    World w = open_room("Shaman");
    Gear fet; fet.kind = "Fetish"; fet.slot = OFF; fet.tier = 5; // Legendary+ (+30%/50%/80%)
    w.hero.gear[OFF] = fet;
    float mult = 1.0f + w.gpow("Fetish") / 100.0f;
    CHECK(mult > 1.2f);
    CHECK(w.cast_spell(4)); // Storm Totem (channels 1.0s)
    for (int i = 0; i < 80; i++) w.tick(Input{});
    bool found_storm = false;
    for (const Ground& g : w.grounds)
        if (g.kind == GroundKind::StormTotem) { found_storm = true; CHECK(g.life > 12.0f * 1.2f); }
    CHECK(found_storm);

    w.hero.ult = 100;
    CHECK(w.cast_ult()); // Spirit Surge (4 totems)
    int totems = 0;
    for (const Minion& m : w.minions)
        if (m.mk == "totem" && m.army) { totems++; CHECK(m.life > 10.0f * 1.2f); }
    CHECK(totems == 4);
}

TEST(lasting_empower_scales_stuns_and_dots) {
    // Warrior Shield Bash stun scales with Lasting
    World w1 = open_room("Warrior");
    w1.enemies.push_back(dummy_at(1, 7.4f, 6.5f));
    w1.cast_spell(0); // Shield Bash
    float base_stun = w1.enemies[0].stun_t;

    World w2 = open_room("Warrior");
    w2.hero.aug[1][AUG_LONG] = 2; // +80% time on spell 1 (Shield Bash)
    w2.enemies.push_back(dummy_at(1, 7.4f, 6.5f));
    w2.cast_spell(0);
    CHECK(w2.enemies[0].stun_t > base_stun * 1.5f);

    // Mage Frost Nova freeze scales with Lasting
    World m1 = open_room("Mage");
    m1.enemies.push_back(dummy_at(1, 8.0f, 6.5f));
    m1.cast_spell(0); // Frost Nova
    float base_freeze = m1.enemies[0].stun_t;

    World m2 = open_room("Mage");
    m2.hero.aug[1][AUG_LONG] = 2;
    m2.enemies.push_back(dummy_at(1, 8.0f, 6.5f));
    m2.cast_spell(0);
    CHECK(m2.enemies[0].stun_t > base_freeze * 1.5f);

    // Rogue Shadowstep poison scales with Lasting
    World r1 = open_room("Rogue");
    r1.enemies.push_back(dummy_at(1, 7.5f, 6.5f));
    r1.cast_class_skill();
    float base_psn = r1.enemies[0].psn_t;

    World r2 = open_room("Rogue");
    r2.hero.aug[0][AUG_LONG] = 2;
    r2.enemies.push_back(dummy_at(1, 7.5f, 6.5f));
    r2.cast_class_skill();
    CHECK(r2.enemies[0].psn_t > base_psn * 1.5f);
}

TEST(rogue_shadow_dance_scales_jumps_with_rank) {
    World w = open_room("Rogue");
    w.hero.ab[4] = 9; // rank 10 -> more = 2 -> 7 jumps
    for (int i = 0; i < 7; i++) w.enemies.push_back(dummy_at(10 + i, 8.0f + (float)i * 1.0f, 6.5f));
    w.cast_spell(3); // Shadow Dance
    int hit_count = 0;
    for (const Enemy& e : w.enemies) if (e.hp < 5000) hit_count++;
    CHECK(hit_count == 7);
}

TEST(club_ancestral_mend_heals_most_hurt_ally_and_poleaxe_hits_shield_ai) {
    World w = open_room("Shaman");
    w.hero.hp = w.hero.max_hp = 200;
    w.party_join(2, "Ally", "Rogue");
    w.party[0].x = w.party[0].full.x = 7.5f;
    w.party[0].y = w.party[0].full.y = 6.5f;
    w.party[0].hp = w.party[0].full.hp = 50;
    w.party[0].max_hp = w.party[0].full.max_hp = 200;
    w.enemies.push_back(dummy_at(1, 7.2f, 6.5f));
    w.weapon_power(w.enemies[0], "Club", 3, 20, false);
    CHECK(w.party[0].full.hp > 50);

    // Poleaxe Sunder works on Hell Knight ('Y', Ai::Shield) too
    World wp = open_room("Warrior");
    Enemy hk = dummy_at(1, 7.2f, 6.5f, 5000, 'Y', Ai::Shield);
    int d = wp.weapon_power(hk, "Poleaxe", 55, 100, false);
    CHECK(d == 155);
}
