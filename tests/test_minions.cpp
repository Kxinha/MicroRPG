// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Minions of the hero (port of world.gd _tick_skeleton, minion_body, _demon_roar, Spirit Totem).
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
    w.hero.mp = w.hero.max_mp = 300;
    w.hero.hp = w.hero.max_hp = 100;
    w.need_kills = 99;
    w.flow.clear();
    return w;
}

static Enemy foe(float x, float y, int hp = 100000) {
    Enemy e; e.k = 'S'; e.name = "Slime"; e.ai = Ai::Chase; e.x = e.hx = x; e.y = e.hy = y;
    e.hp = e.max_hp = hp; e.atk = 10; e.spd = 1.4f; e.cd = 0; e.id = 100 + (int)(x * 10);
    return e;
}

static void run(World& w, float secs) { for (int t = 0; t < (int)(secs * 60); t++) w.tick(Input{}); }

TEST(summoner_raises_skeletons_with_life) {
    World w = room("Summoner");
    Input in; in.skill = true;
    w.tick(in);
    CHECK(w.minions.size() == 1 && w.minions[0].mk == "skel");
    CHECK(w.minions[0].mhp == 45); // 45% of the summoner's life
}

TEST(six_skeletons_at_most) {
    World w = room("Summoner");
    for (int k = 0; k < 8; k++) { w.raise_minion("skel", {6.5f, 5.5f}, 30, 3, 6); }
    CHECK(w.minions.size() == 6);
}

TEST(skeleton_fights_the_nearest_monster) {
    World w = room("Summoner");
    w.raise_minion("skel", {6.5f, 5.5f}, 30, 5, 6);
    Enemy e = foe(9.5f, 5.5f); e.stun_t = 99;
    w.enemies.push_back(e);
    run(w, 2.0f);
    CHECK(w.enemies[0].hp < 100000);
}

TEST(monster_hits_the_minion_in_the_way) {
    World w = room("Summoner");
    w.raise_minion("skel", {8.5f, 5.5f}, 30, 1, 6);
    w.minions[0].cd = 99; // it does not hit back here
    w.enemies.push_back(foe(9.0f, 5.5f));
    int hp = w.minions[0].hp;
    w.tick(Input{});
    CHECK(w.minions[0].hp < hp);
}

TEST(other_classes_minions_fade) {
    World w = room("Ranger");
    w.raise_minion("wolf", {6.5f, 5.5f}, 1.0f, 3, 3);
    CHECK(w.minions[0].mhp == 0);
    run(w, 1.1f);
    CHECK(w.minions.empty());
}

TEST(call_of_the_wild_three_wolves) {
    World w = room("Ranger");
    w.hero.mp = 100;
    Input in; in.spell = 5;
    w.tick(in);
    CHECK(w.hero.chan_t > 0);
    run(w, 1.1f);
    CHECK(w.minions.size() == 3 && w.minions[0].mk == "wolf");
}

TEST(spirit_totem_shoots_and_mends) {
    World w = room("Shaman");
    w.hero.hp = 50;
    Input in; in.skill = true;
    w.tick(in);
    CHECK(w.minions.size() == 1 && w.minions[0].mk == "totem");
    Enemy e = foe(9.5f, 5.5f); e.stun_t = 99;
    w.enemies.push_back(e);
    int hp = w.hero.hp;
    run(w, 1.0f);
    CHECK(w.enemies[0].hp < 100000);
    CHECK(w.hero.hp > hp);
    CHECK(w.hero.spirit_t > 0);
}

TEST(demon_roars_and_draws_the_monsters) {
    World w = room("Summoner");
    w.raise_minion("demon", {7.5f, 5.5f}, 20, 30, 1);
    w.minions[0].roar = 0;
    w.enemies.push_back(foe(11.5f, 5.5f));
    w.tick(Input{});
    CHECK(w.enemies[0].dtn_t > 3.0f);
}

TEST(minions_follow_to_the_next_floor_totems_do_not) {
    World w = room("Summoner");
    w.raise_minion("skel", {6.5f, 5.5f}, 30, 3, 6);
    w.minions.push_back(Minion{"totem"});
    w.next_floor();
    CHECK(w.minions.size() == 1);
    w.tick(Input{});
    CHECK(std::fabs(w.minions[0].x - w.hero.x) < 1.5f);
}

TEST(summoner_phylactery_warlord_echo_demon_and_empowers_work) {
    // 1. Phylactery Bone Lord boosts damage of Raise Skeleton, Raise Archer, AND Bone Army
    World a = room("Summoner", 30), b = room("Summoner", 30);
    Gear ph{}; ph.slot = OFF; ph.kind = "Phylactery"; ph.tier = 6; ph.v = 10; ph.name = "Phantom Mirror"; // +80%
    b.hero.gear[OFF] = ph;
    a.hero.ult = b.hero.ult = 100;
    a.cast_class_skill(); b.cast_class_skill(); // Raise Skeleton
    a.spell_effect(0); b.spell_effect(0);       // Raise Archer
    a.cast_ult(); b.cast_ult();                 // Bone Army
    auto dmg_of = [](const World& w, const char* mk, bool army) {
        for (const Minion& m : w.minions) if (m.mk == mk && m.army == army) return m.dmg;
        return 0;
    };
    CHECK(dmg_of(b, "skel", false) > dmg_of(a, "skel", false));
    CHECK(dmg_of(b, "archer", false) > dmg_of(a, "archer", false));
    CHECK(dmg_of(b, "skel", true) > dmg_of(a, "skel", true));

    // 2. Warlord aspect / 4pc Black Legion boosts minion damage on hit
    World w0 = room("Summoner", 30), w1 = room("Summoner", 30);
    w0.hero.crit = w1.hero.crit = 0;
    w0.hero.atk = w1.hero.atk = 30;
    Gear wl{}; wl.slot = ARMOR; wl.kind = "Robe"; wl.tier = 7; wl.v = 1; wl.asp = "warlord"; // +65%
    w1.hero.gear[ARMOR] = wl;
    w0.raise_minion("skel", {7.0f, 5.5f}, 30, 40, 6);
    w1.raise_minion("skel", {7.0f, 5.5f}, 30, 40, 6);
    w0.minions[0].cd = w1.minions[0].cd = 0;
    Enemy e0 = foe(7.5f, 5.5f, 10000); e0.stun_t = 99;
    w0.enemies.push_back(e0); w1.enemies.push_back(e0);
    w0.tick(Input{}); w1.tick(Input{});
    int d0 = 10000 - w0.enemies[0].hp, d1 = 10000 - w1.enemies[0].hp;
    CHECK_MSG(d1 > d0 + 15, "warlord should boost minion hit (%d vs %d)", d1, d0);

    // 3. Bone Golem and Summon Demon scale cap at Rank 5 (2) and Rank 10 (3), plus Wide/Lasting
    World wg = room("Summoner", 99);
    wg.hero.mp = wg.hero.max_mp = 9999;
    for (int k = 0; k < 4; k++) { wg.upgrade_ability(4); wg.upgrade_ability(5); } // Rank 5
    wg.pick_aug(4 * 10 + AUG_WIDE);
    wg.pick_aug(5 * 10 + AUG_LONG);
    wg.spell_effect(3); wg.spell_effect(3); wg.spell_effect(3); // 3 casts -> cap 2 at Rank 5
    wg.spell_effect(4); wg.spell_effect(4); wg.spell_effect(4); // 3 casts -> cap 2 at Rank 5
    int golems = 0, demons = 0;
    for (const Minion& m : wg.minions) {
        if (m.mk == "golem") { golems++; CHECK(m.area > 1.3f); }
        if (m.mk == "demon") { demons++; CHECK(m.dur > 1.4f); }
    }
    CHECK(golems == 2 && demons == 2);
    // Summon Demon fireball ignites enemies on hit!
    World wd = room("Summoner", 30);
    wd.raise_minion("demon", {7.5f, 5.5f}, 20, 20, 1);
    wd.minions[0].cd = 0;
    Enemy ed = foe(11.0f, 5.5f, 5000); ed.stun_t = 99;
    wd.enemies.push_back(ed);
    run(wd, 0.8f);
    CHECK(wd.enemies[0].burn_t > 0.0f);

    // 4. Sanctuary restores wounded Summoner minions to full HP
    World ws;
    ws.init_game(11, "Summoner", 9);
    ws.raise_minion("golem", {ws.hero.x, ws.hero.y}, 30, 10, 1);
    ws.minions[0].hp = 5;
    CHECK(ws.minions[0].hp < ws.minions[0].mhp);
    ws.next_floor(); // Floor 10 = Sanctuary
    CHECK(ws.is_safe && ws.minions.size() == 1 && ws.minions[0].hp == ws.minions[0].mhp);

    // 5. Thorns mutator does NOT drain the Summoner's HP when minions hit
    World wt = room("Summoner", 30);
    wt.mutator = "Thorns";
    wt.hero.hp = wt.hero.max_hp = 200;
    wt.raise_minion("skel", {7.0f, 5.5f}, 30, 50, 6);
    wt.minions[0].cd = 0;
    Enemy et = foe(7.5f, 5.5f, 10000); et.stun_t = 99;
    wt.enemies.push_back(et);
    wt.tick(Input{});
    CHECK(wt.enemies[0].hp < 10000);
    CHECK(wt.hero.hp == 200);

    // 6. Echo aspect grants free casts and Multicast (AT_COUNT) fires double school bolts
    World we = room("Summoner", 30);
    Gear ec{}; ec.slot = ARMOR; ec.kind = "Robe"; ec.tier = 7; ec.v = 1; ec.asp = "echo"; // 32%
    Gear ec2{}; ec2.slot = HEAD; ec2.kind = "Hat"; ec2.tier = 7; ec2.v = 1; ec2.asp = "echo"; // +32% = 64%
    Gear ec3{}; ec3.slot = RING; ec3.kind = "ring"; ec3.tier = 7; ec3.v = 1; ec3.asp = "echo"; // +32% = 96%
    Gear ec4{}; ec4.slot = BACK; ec4.kind = "Cloak"; ec4.tier = 7; ec4.v = 1; ec4.asp = "echo"; // >100%
    we.hero.gear[ARMOR] = ec; we.hero.gear[HEAD] = ec2; we.hero.gear[RING] = ec3; we.hero.gear[BACK] = ec4;
    we.hero.mp = we.hero.max_mp = 200.0f;
    we.cast_class_skill();
    CHECK(we.hero.mp == 200.0f); // Echo made Raise Skeleton free!

    World wm = room("Summoner", 30);
    wm.learn_school_spell("bone_spear");
    wm.hero.at[AT_COUNT] = 10; // 50% multicast chance
    bool doubled = false;
    for (int i = 0; i < 30; i++) {
        wm.shots.clear(); wm.hero.mcd.clear(); wm.hero.mp = 200.0f;
        wm.cast_school_spell("bone_spear", false);
        if (wm.shots.size() >= 2) { doubled = true; break; }
    }
    CHECK(doubled);
}

TEST(guest_summoner_soul_eater_minion_kills_and_leave_cleanup) {
    World w = room("Warrior", 30); // Host = Warrior
    w.party_join(2, "NecroAlly", "Summoner");
    w.party[0].x = 12.0f; w.party[0].y = 5.5f;
    w.party_ensure_full(w.party[0]);
    w.party[0].full.mp = 10.0f;
    w.party[0].full.max_mp = 100.0f;
    w.party[0].full.ult = 0;
    w.party[0].full.kills = 0;
    w.hero.kills = 0;
    w.hero.ult = 0;

    // Guest Summoner raises a skeleton and casts Bone Shield
    w.with_hero_pid(2, [&]() {
        w.raise_minion("skel", {13.0f, 5.5f}, 30, 50, 6);
        w.spell_effect(1); // Bone Shield
    });
    w.minions[0].cd = 0;
    Enemy e = foe(13.4f, 5.5f, 5); e.stun_t = 99;
    w.enemies.push_back(e);

    w.tick(Input{}); // Guest's skeleton kills enemy -> Guest gets Soul Eater (+6% MP), kill, ult!
    CHECK(w.enemies.empty());
    CHECK(w.party[0].full.kills == 1);
    CHECK(w.party[0].full.mp > 15.0f); // gained 6% of 100 = +6 mana + regen
    CHECK(w.party[0].full.ult > 0);
    CHECK(w.hero.kills == 0); // Host did NOT steal the kill!

    // When Guest leaves, their minions and Bone Shield ground are cleaned up
    CHECK(!w.minions.empty() && !w.grounds.empty());
    w.party_leave(2, true);
    CHECK(w.minions.empty());
    CHECK(w.grounds.empty());
}
