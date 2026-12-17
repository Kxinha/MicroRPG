// Deep creatures (deep.gd), Hell stretches, and Void realm (voidrealm.gd).
#include "../src/core/save.h"
#include "../src/core/world.h"
#include "check.h"

TEST(hell_and_void_stretches_follow_mode_rules) {
    // Hard mode has 50% Hell chance past floor 50
    int hell_n = 0;
    for (uint64_t s = 1; s <= 40; s++) {
        World w; w.init_game(s, "Warrior", 51, "HARD");
        if (w.is_hell(51)) hell_n++;
    }
    CHECK(hell_n >= 10 && hell_n <= 30);

    // Find a seed where floor 51 is Hell in TRIAL: goal extends to 60
    uint64_t hseed = 0;
    for (uint64_t s = 1; s <= 500; s++) {
        World w; w.init_game(s, "Warrior", 51, "TRIAL");
        if (w.is_hell(51)) { hseed = s; break; }
    }
    CHECK(hseed > 0);
    World wt; wt.init_game(hseed, "Warrior", 51, "TRIAL");
    CHECK(wt.biome_idx() == HELL_BIOME);
    CHECK(wt.goal_floor() == 60);
    CHECK(wt.biome_hp() > 1.5f);
    CHECK(wt.biome_pay() == 2.0f);

    // Find a seed where floor 81 is Void in ENDLESS
    uint64_t vseed = 0;
    for (uint64_t s = 1; s <= 1000; s++) {
        World w; w.init_game(s, "Warrior", 81, "ENDLESS");
        if (w.is_void(81)) { vseed = s; break; }
    }
    CHECK(vseed > 0);
    World wv; wv.init_game(vseed, "Warrior", 81, "ENDLESS");
    CHECK(wv.biome_idx() == VOID_BIOME);
    CHECK(wv.dark);
    CHECK(wv.biome_pay() == 3.0f);
}

TEST(undying_knight_cheats_death_once) {
    World w; w.init_game(7, "Warrior", 1);
    Enemy m; m.id = 1; m.k = 'm'; m.name = "Undying Knight"; m.hp = 0; m.max_hp = 100;
    CHECK(w.deep_cheats_death(m));
    CHECK(m.risen);
    CHECK(m.hp == 50);
    m.hp = 0;
    CHECK(!w.deep_cheats_death(m));
}

TEST(elder_boss_and_void_essence_drops_and_save) {
    CHECK(is_elder_floor(195));
    CHECK(elder_boss_kind(195) == 12);
    CHECK(elder_boss_kind(295) == 13);

    World w; w.init_game(7, "Warrior", 1);
    Enemy serv; serv.k = 'y'; serv.x = 5.5f; serv.y = 5.5f;
    // Run enough rolls that Hollow Ash (index 0) drops
    for (int i = 0; i < 30; i++) w.void_on_kill(serv);
    CHECK(w.hero.ve[0] > 0);

    std::string txt = save_text(w);
    World w2;
    CHECK(load_text(txt, w2));
    CHECK(w2.hero.ve[0] == w.hero.ve[0]);
}

TEST(void_dark_pulse_hurts_unless_near_lit_brazier) {
    uint64_t vseed = 0;
    for (uint64_t s = 1; s <= 1000; s++) {
        World w; w.init_game(s, "Warrior", 81, "ENDLESS");
        if (w.is_void(81)) { vseed = s; break; }
    }
    CHECK(vseed > 0);
    World w; w.init_game(vseed, "Warrior", 81, "ENDLESS");
    w.enemies.clear();
    w.lit.clear();
    w.hero.hp = w.hero.max_hp = 200;
    w.void_t = 0.01f;
    w.tick_void_pulse();
    CHECK(w.hero.hp < 200);

    // Near a lit brazier: sheltered!
    int hp1 = w.hero.hp;
    w.lit.push_back({(int)w.hero.x, (int)w.hero.y});
    w.void_t = 0.01f;
    w.tick_void_pulse();
    CHECK(w.hero.hp == hp1);
}
