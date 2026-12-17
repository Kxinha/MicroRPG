// MicroRPG without a window: the bot plays and every N ticks one line of text tells how it goes.
//   microrpg_sim --seed 1337 --floor 1 --class Warrior --ticks 36000 --every 600
// Exit code 0 = ran to the end (alive or dead), 2 = the bot got stuck on a floor too long.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include "../core/bot.h"
#include "../core/world.h"

// Where everything is: the hero, every enemy and the map around the hero ('@' hero, letters enemies)
// What the hero wears and carries, one line per piece
static void dump_gear(const World& w) {
    for (int s = 0; s < SLOT_N; s++) {
        const Gear& g = w.hero.gear[(size_t)s];
        if (g.empty()) continue;
        std::printf("  %-8s %-28s %-9s v %d\n", std::string(SLOT_NAMES[s]).c_str(), g.name.c_str(),
                    std::string(RARITIES[g.tier]).c_str(), g.v);
    }
    std::printf("  bag %zu/%d\n", w.hero.inv.size(), w.hero.bag);
}

static void dump_state(const World& w) {
    std::printf("hero at %.2f,%.2f facing %.2f,%.2f\n", w.hero.x, w.hero.y, w.hero.fx, w.hero.fy);
    for (const Enemy& e : w.enemies)
        std::printf("  %c %-16s at %.2f,%.2f hp %d/%d hunt %.1f%s\n", e.k, e.name.c_str(), e.x, e.y, e.hp, e.max_hp,
                    e.hunt_t, e.asleep ? " asleep" : "");
    Map m = w.map;
    for (const Enemy& e : w.enemies) m.set((int)e.x, (int)e.y, e.k);
    m.set((int)w.hero.x, (int)w.hero.y, '@');
    for (int y = 0; y < m.h; y++) std::printf("  %s\n", m.row(y).c_str());
}

int main(int argc, char** argv) {
    uint64_t seed = 1337;
    int floor = 1;
    long ticks = 36000, every = 600;
    std::string cls = "Warrior";
    bool map_dump = false;
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        auto next = [&]() { return i + 1 < argc ? std::string(argv[++i]) : std::string(); };
        if (a == "--seed") seed = std::strtoull(next().c_str(), nullptr, 10);
        else if (a == "--floor") floor = std::atoi(next().c_str());
        else if (a == "--ticks") ticks = std::atol(next().c_str());
        else if (a == "--every") every = std::atol(next().c_str());
        else if (a == "--class") cls = next();
        else if (a == "--map") map_dump = true;
        else { std::fprintf(stderr, "unknown option %s\n", a.c_str()); return 1; }
    }
    World w;
    w.init_game(seed, cls, floor);
    Bot bot;
    std::printf("seed %llu class %s start floor %d\n", (unsigned long long)seed, w.hero.cls.c_str(), floor);
    if (map_dump) for (int y = 0; y < w.map.h; y++) std::printf("%s\n", w.map.row(y).c_str());
    int last_floor = w.floor_num;
    long floor_start = 0;
    for (long t = 1; t <= ticks; t++) {
        w.tick(bot.think(w));
        if (w.floor_num != last_floor) {
            std::printf("tick %ld | reached F%d %s (%zu enemies, layout %s)\n", t, w.floor_num, w.biome_name().c_str(),
                        w.enemies.size(), w.layout.empty() ? "rooms" : w.layout.c_str());
            last_floor = w.floor_num;
            floor_start = t;
        }
        if (every > 0 && t % every == 0) std::printf("%s\n", w.status_line().c_str());
        if (!w.hero.alive) {
            std::printf("%s\nDEAD: %s\n", w.status_line().c_str(), w.log_line.c_str());
            dump_gear(w);
            return 0;
        }
        if (t - floor_start > 60L * 60 * 5) { // five minutes of game time on one floor
            std::printf("%s\nSTUCK on floor %d\n", w.status_line().c_str(), w.floor_num);
            dump_state(w);
            return 2;
        }
    }
    std::printf("%s\nEND alive\n", w.status_line().c_str());
    dump_gear(w);
    if (map_dump) dump_state(w);
    return 0;
}
