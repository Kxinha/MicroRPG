// Curse Sigils (curses.gd), Pylons (pylons.gd), and Altars of Pact (pacts.gd).
#include "../src/core/save.h"
#include "../src/core/world.h"
#include "check.h"

TEST(curses_place_bind_effects_and_tribute) {
    World w;
    w.init_game(501, "Warrior", 10, "ENDLESS"); // Sanctuary F10
    int sigils = 0;
    const Item* first_sig = nullptr;
    for (const Item& it : w.items) if (it.k == 'K') { sigils++; if (!first_sig) first_sig = &it; }
    CHECK(sigils == 7); // 5 curse sigils + 2 dark wishes in Endless
    CHECK(first_sig != nullptr);

    // Bind 2 regular curses manually to test effects & Tribute
    w.curses = {"famine", "gloom"};
    CHECK(w.curse_heat() == 2);
    w.floor_num = 11;
    w.gen_floor();
    CHECK(w.dark);
    CHECK(w.sight() == 1);
    CHECK(w.curse_no_potions());
    CHECK(w.curse_no_map());

    // Potion is blocked under Famine
    w.hero.hp = 5;
    int pot0 = w.hero.pot;
    Input in{}; in.potion = true;
    w.tick(in);
    CHECK(w.hero.pot == pot0);

    // Reaching next sanctuary (F20) pays Tribute: gold + gear + 1 Soul Ember for 2 curses
    int g0 = w.hero.gold;
    w.floor_num = 20;
    w.gen_floor();
    CHECK(w.curses.empty());
    CHECK(w.curse_won == 2);
    CHECK(w.hero.gold > g0);
    CHECK(w.embers_waiting() == 1);
}

TEST(pylons_activate_buffs_and_conduit_zaps) {
    World w;
    w.init_game(502, "Mage", 5);
    Item p{}; p.k = 'Y'; p.mk = "arcane"; p.x = w.hero.x; p.y = w.hero.y;
    w.items.push_back(p);
    w.tick(Input{});
    CHECK(w.pylon_active() == "arcane");
    CHECK(w.pylon_free_cast());
    CHECK(w.skill_cost() == 0.0f);
    CHECK(w.stat("pylons") == 1);

    // Conduit pylon damages nearby enemy
    w.hero.pyl = "conduit";
    w.hero.pyl_t = 10.0f;
    w.hero.zap_t = 0.69f;
    w.enemies.clear();
    Enemy e{}; e.id = 999; e.hp = e.max_hp = 500; e.x = w.hero.x + 1.0f; e.y = w.hero.y;
    w.enemies.push_back(e);
    w.tick(Input{});
    CHECK(w.enemies[0].hp < 500);
}

TEST(pacts_seal_modify_floor_pay_on_stairs_and_save) {
    World w;
    w.init_game(503, "Warrior", 12);
    Item a{}; a.k = 'A'; a.mk = "glass"; a.x = w.hero.x; a.y = w.hero.y;
    w.items.push_back(a);
    CHECK(w.use_pact());
    CHECK(w.pact == "glass");
    CHECK(w.pact_hurt_mult() == 0.5f);
    CHECK(w.stat("pacts") == 1);

    // Save/load preserves pact & curses
    w.curses = {"sloth"};
    std::string txt = save_text(w);
    World w2;
    CHECK(load_text(txt, w2));
    CHECK(w2.pact == "glass");
    CHECK(w2.curse_has("sloth"));

    // Taking stairs pays Glass pact and clears pact
    size_t inv0 = w.hero.inv.size();
    w.next_floor();
    CHECK(w.pact.empty());
    CHECK(w.hero.inv.size() >= inv0);
}
