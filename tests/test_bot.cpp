// The bot that plays the simulations: bugs found in long runs.
#include "../src/core/bot.h"
#include "../src/core/world.h"
#include "check.h"

static World empty_world(const char* cls, int w_, int h_) {
    World w;
    w.init_game(3, cls, 1);
    w.enemies.clear();
    w.items.clear();
    w.map.reset(w_, h_, tile::WALL);
    w.need_kills = 99;
    w.flow.clear();
    return w;
}

static Enemy still(float x, float y) {
    Enemy e; e.k = 'S'; e.name = "Slime"; e.ai = Ai::Chase; e.x = e.hx = x; e.y = e.hy = y;
    e.hp = e.max_hp = 1000; e.atk = 0; e.spd = 0; e.cd = 99; e.id = 7;
    return e;
}

// seed 2 Mage: the center line cleared a wall corner by 0.03, the bolt died on it for 3 minutes
TEST(bot_never_shoots_a_bolt_along_a_wall_corner) {
    World w = empty_world("Mage", 14, 9);
    for (int y = 1; y < 8; y++) for (int x = 1; x < 13; x++) w.map.set(x, y, tile::FLOOR);
    w.map.set(7, 5, tile::WALL);
    CHECK(w.weapon_type() == "Staff");
    w.hero.x = 5.5f; w.hero.y = 4.5f;
    w.enemies.push_back(still(9.5f, 5.252f)); // the line passes 0.03 above the corner (8,5)
    Bot bot;
    Input in = bot.think(w);
    CHECK(!in.attack);
    w.enemies[0].y = 4.5f;                    // a clean line: it shoots
    CHECK(bot.think(w).attack);
}

// seed 1 Rogue floor 28: a Lich on the edge of a trap tile, the trap free way was a long detour
TEST(bot_takes_the_short_way_over_a_trap_not_a_long_detour) {
    World w = empty_world("Warrior", 15, 10);
    for (int y = 1; y <= 7; y++) w.map.set(2, y, tile::FLOOR);   // the short way down
    for (int x = 2; x <= 12; x++) { w.map.set(x, 1, tile::FLOOR); w.map.set(x, 7, tile::FLOOR); }
    for (int y = 1; y <= 7; y++) w.map.set(12, y, tile::FLOOR);  // and a long way around
    w.map.set(2, 4, tile::TRAP);
    w.hero.x = 2.5f; w.hero.y = 1.5f;
    w.enemies.push_back(still(2.5f, 6.5f));
    Bot bot;
    Input in = bot.think(w);
    CHECK_MSG(in.dy > 0.5f && in.dx < 0.5f, "mv %.2f %.2f", (double)in.dx, (double)in.dy);
}
