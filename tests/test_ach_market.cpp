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
