// Eternal Talents (eternal.gd) and Daily Challenge (daily.gd).
#include <cstdio>
#include "../src/core/world.h"
#include "check.h"

TEST(eternal_tree_prereqs_gates_and_keystones) {
    EternalTree et;
    et.grant(100);
    // Cannot buy tier 1 before root
    CHECK(!et.can_buy("0_a"));
    CHECK(et.buy("root"));
    CHECK(et.spent() == 1);
    CHECK(et.can_buy("0_a"));
    CHECK(et.buy("0_a"));
    CHECK(et.buy("0_a"));
    CHECK(et.buy("0_a"));
    CHECK(!et.can_buy("0_a")); // max rank 3
    CHECK(et.bonuses().dmg >= 9.0f); // root 3 + 0_a 3*2

    // Keystone mutual exclusion: give spent >= 90 and unlock both paths
    et.ranks["0_eL"] = 1;
    et.ranks["0_eR"] = 1;
    et.ranks["0_h"] = 3; et.ranks["0_G"] = 1; // push spent past gate 90
    et.grant(100);
    CHECK(et.can_buy("0_kA"));
    CHECK(et.can_buy("0_kB"));
    CHECK(et.buy("0_kA"));
    CHECK(!et.unlocked("0_kB")); // mutually exclusive
}

TEST(eternal_bonuses_apply_to_world_and_shop) {
    EternalBonuses b;
    b.hp = 20;
    b.pot = 3;
    b.shop = 25;
    b.dmg = 50;

    World w0; w0.init_game(5, "Warrior", 1);
    World w1; w1.set_eternal(b); w1.init_game(5, "Warrior", 1);
    CHECK(w1.hero.max_hp == w0.hero.max_hp + 20);
    CHECK(w1.hero.pot == w0.hero.pot + 3);
    CHECK(w1.shop_cost(1) < w0.shop_cost(1));

    // Trial completion pays +1 Soul Ember
    World wt; wt.init_game(1, "Warrior", 49, "TRIAL");
    if (wt.goal_floor() == 50) {
        wt.next_floor();
        CHECK(wt.won);
        CHECK(wt.ember_out == 1);
    }
}

TEST(daily_challenge_seed_scaling_and_persistence) {
    uint64_t s1 = daily_seed("2026-12-17");
    uint64_t s2 = daily_seed("2026-12-17");
    uint64_t s3 = daily_seed("2026-12-18");
    CHECK(s1 == s2);
    CHECK(s1 != s3);

    World wd; wd.init_game(s1, "Warrior", 1, "DAILY");
    CHECK(wd.goal_floor() == 30);
    CHECK(wd.mode_pay() == 2);
    CHECK(!wd.is_hell(51));
    CHECK(!wd.is_void(81));

    const std::string p = "/tmp/mrpg7_test_daily.json";
    std::remove(p.c_str());
    DailyState ds;
    CHECK(ds.begin(p, "2026-12-17", "Mage"));   // first try is ranked
    CHECK(!ds.begin(p, "2026-12-17", "Rogue")); // second try is practice
    DailyState ds2;
    CHECK(ds2.load_day(p, "2026-12-17"));
    CHECK(ds2.tries == 2 && ds2.cls == "Mage");
    std::remove(p.c_str());

    const std::string ep = "/tmp/mrpg7_test_eternal.json";
    std::remove(ep.c_str());
    EternalTree et; et.grant(10); et.buy("root");
    CHECK(save_eternal(ep, et));
    EternalTree et2;
    CHECK(load_eternal(ep, et2));
    CHECK(et2.embers == 9 && et2.rank("root") == 1);
    std::remove(ep.c_str());
}
