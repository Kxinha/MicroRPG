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
