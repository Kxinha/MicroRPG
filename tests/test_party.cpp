// Party marks (world.gd add_ping, net.gd callouts) and friends kept in a multiplayer save (net.gd roster).
#include "../src/core/save.h"
#include "../src/core/world.h"
#include "check.h"

TEST(pings_three_each_fade_and_follow_the_floor) {
    World w;
    w.init_game(4401, "Warrior", 1);
    w.party_join(2, "Lyra", "Mage");
    w.add_ping(1, 5.04f, 6.0f, "go");
    CHECK(w.pings.size() == 1);
    CHECK(w.pings[0].x == 5.0f); // snapped to 0.1
    CHECK(w.pings[0].nm == w.hero.name);
    w.add_ping(1, 6, 6, "foe");
    w.add_ping(1, 7, 6, "loot");
    w.add_ping(1, 8, 6, "help"); // a fourth one: the oldest of this hero goes
    CHECK(w.pings.size() == 3);
    CHECK(w.pings[0].k == "foe");
    w.add_ping(2, 9, 9, "go");     // a guest has its own three
    CHECK(w.pings.size() == 4);
    CHECK(w.pings.back().nm == "Lyra");
    w.add_ping(7, 9, 9, "go");     // nobody with that id
    w.add_ping(1, 9, 9, "dance");  // not a ping kind
    CHECK(w.pings.size() == 4);
    w.add_ping(1, -50, 1e9f, "go"); // kept inside the map
    CHECK(w.pings.back().x == 0.0f && w.pings.back().y == (float)w.map.h);
    // saved and sent to guests with the world
    World back;
    CHECK(load_text(save_text(w), back));
    CHECK(back.pings.size() == w.pings.size() && back.pings[0].k == w.pings[0].k);
    // 6 seconds
    Input none;
    for (int i = 0; i < 300; i++) w.tick(none);
    CHECK(!w.pings.empty());
    for (int i = 0; i < 80; i++) w.tick(none);
    CHECK(w.pings.empty());
    w.add_ping(1, 5, 5, "go");
    w.next_floor();
    CHECK(w.pings.empty());
    // a guest who leaves takes its marks along
    w.add_ping(2, 5, 5, "go");
    w.party_leave(2);
    CHECK(w.pings.empty());
}

TEST(shout_shows_over_the_hero) {
    World w;
    w.init_game(4402, "Cleric", 1);
    w.party_join(3, "Bram", "Paladin");
    w.shout(3, "Need healing");
    CHECK(w.log_line == "[Bram]: Need healing");
    CHECK(!w.floats.empty() && w.floats.back().text == "Need healing");
    size_t n = w.floats.size();
    w.shout(9, "nobody");
    CHECK(w.floats.size() == n);
}

TEST(friends_stay_in_the_multiplayer_save) {
    World w;
    w.init_game(4403, "Warrior", 1);
    w.hero.name = "Host";
    w.party_join(2, "Lyra", "Mage");
    w.party[0].lv = 9; w.party[0].max_hp = 77;
    w.party_join(3, "Bram", "Paladin");
    w.party_leave(3); // Bram's link dropped: kept for later
    CHECK(w.party.size() == 1 && w.party_away.size() == 1 && w.party_away[0].name == "Bram");
    SaveMeta m = read_meta(save_text(w));
    CHECK(m.name == "Host");
    CHECK(m.friends.size() == 2);
    CHECK(m.friends[0] == "Lyra Mage 9");
    // the host opens the save again: every friend waits until they join
    World back;
    CHECK(load_text(save_text(w), back));
    back.party_to_away();
    CHECK(back.party.empty() && back.party_away.size() == 2);
    // same name and class: the same hero comes back, with a new link id
    CHECK(back.party_join(5, "Lyra", "Mage") == 5);
    CHECK(back.party.size() == 1 && back.party[0].lv == 9 && back.party[0].max_hp == 77 && back.party[0].pid == 5);
    CHECK(back.party_away.size() == 1);
    // another class under the same name is a new hero
    back.party_join(6, "Bram", "Rogue");
    CHECK(back.party.back().cls == "Rogue" && back.party_away.size() == 1);
    // the first "Ally" placeholder of a link is replaced without being kept
    back.party_join(7, "Ally7", "Warrior");
    back.party_leave(7, false);
    for (const PartyHero& a : back.party_away) CHECK(a.name != "Ally7");
}
