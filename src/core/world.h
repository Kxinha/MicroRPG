// The game state of one run and the rules that move it. No Raylib here: this compiles and runs
// without a window, so tests and the headless simulation use exactly the same code as the game.
#pragma once
#include <array>
#include <string>
#include <vector>
#include "data.h"
#include "items.h"
#include "geom.h"
#include "map.h"
#include "rng.h"

constexpr float P_RAD = 0.26f;   // radius of a body, in tiles
constexpr float TICK_DT = 1.0f / 60.0f;

struct Hero {
    std::string cls = "Warrior";
    std::array<Gear, SLOT_N> gear{};  // what the hero wears, by Slot
    std::vector<Gear> inv;          // the bag
    int bag = 10;                   // bag size (BAG_START 10, up to 50 bought later)
    bool auto_equip = true;         // aeq: better pieces of the same weapon type go on at once
    bool sell_full = false;         // sfl: a full bag sells the new piece
    bool swap_worst = false;        // swp: a full bag sells its weakest piece for a better one
    float x = 0, y = 0;
    float fx = 1, fy = 0;        // facing
    int hp = 1, max_hp = 1;
    int atk = 1, def = 0;
    float spd = 3.5f, crit = 0.1f, ls = 0;  // ls = life steal share of damage dealt
    int vis = 5;
    int pot = 2, gold = 0, kills = 0, xp = 0, lv = 1;
    int tp = 0;                  // points to spend (talents come later)
    int combo = 0;               // kills in a row, up to 5: +10% XP each
    float combo_t = 0;           // the combo ends when this runs out
    int relics = 0, boss_kills = 0;
    float cd = 0;                // weapon cooldown
    float invuln = 0;            // short time without damage after a hit
    float flash = 0;
    bool alive = true;
};

struct Enemy {
    int id = 0;
    char k = 'S';
    std::string name;
    Ai ai = Ai::Chase;
    float x = 0, y = 0;
    float hx = 0, hy = 0;        // home, where it was born
    int hp = 1, max_hp = 1, atk = 1;
    float spd = 1;
    float cd = 0.5f;
    float flash = 0;
    float hunt_t = 0;            // keeps hunting this long after losing sight
    bool boss = false;
    bool elite = false;
    bool asleep = true;
    bool nokb = false;           // knockback does not move it
    int boss_kind = -1;
};

struct Item {
    char k = '$';                // '$' gold, '!' potion, 'C' chest, 'G' gear
    float x = 0, y = 0;
    int v = 0;
    bool sec = false;            // a hidden chest (vault odds)
    Gear gear{};                 // the piece, when k is 'G'
};

struct Slash { float x, y, rad, t; bool crit; };

struct Float { float x, y, t; std::string text; int kind; }; // kind 0 hit, 1 crit, 2 heal, 3 hurt, 4 info

struct Input {
    float dx = 0, dy = 0;        // wanted movement, any length up to 1
    float aim_x = 0, aim_y = 0;  // where the attack goes (0,0 = keep facing)
    bool attack = false;
    bool potion = false;
    bool door = false;
};

struct World {
    uint64_t map_seed = 1337;
    int floor_num = 1;
    std::string layout;          // "", "Cavern", "Pillar Hall", "Catacombs"
    bool dark = false;
    bool is_safe = false;
    Map map;
    Rng rng;
    Hero hero;
    std::vector<Enemy> enemies;
    std::vector<Item> items;
    std::vector<Slash> slashes;
    std::vector<Float> floats;
    std::vector<Rect> rooms;     // kept for tests and the debug view
    V2i spawn{3, 8};
    V2i stairs{0, 0};
    int need_kills = 0, floor_kills = 0;
    long tick_n = 0;
    float time_s = 0;
    int next_eid = 1;
    std::string log_line = "Welcome to MicroRPG 7.0";

    // flow field toward the hero, rebuilt when the hero changes tile
    std::vector<int> flow;
    V2i flow_from{-1, -1};

    // --- run and floors (floor_gen.cpp) ---
    void init_game(uint64_t seed, const std::string& cls = "Warrior", int start_floor = 1);
    void gen_floor();
    void next_floor();
    V2i floor_size(int fl) const;
    int room_count(int fl) const;
    float room_enemies(int fl) const;
    float kill_quota(int fl) const;
    int biome_idx() const;
    std::string biome_name() const;
    bool is_safe_floor(int fl) const { return fl > 0 && fl % 10 == 0; }
    bool is_boss_floor(int fl) const { return fl % 10 == 5 || fl % 10 == 9; }

    // --- rules (world.cpp) ---
    void tick(const Input& in);
    bool stairs_unlocked() const;
    int enemies_left() const;
    bool boss_alive() const;
    bool can_stand(float x, float y) const;
    bool has_los(float ax, float ay, float bx, float by) const;
    int sight() const;
    std::string status_line() const; // one line of text that tells everything important

    // enemy numbers (world.cpp), ported from world.gd
    float hp_scale() const;
    float depth_hp() const;
    float depth_atk() const;
    float deep_atk(float base, float per_floor, float growth) const;
    float boss_life() const;
    float boss_might() const;
    float chip_damage() const;
    float deep_heal() const;
    float early01(int fl) const;
    float early_loot(int fl) const;
    int xp_for_next(int lv) const;
    int req_level_for_next() const;
    int potion_heal() const;
    void grant_xp(int amount);

    // --- gear (gear.cpp) ---
    std::string weapon_type() const;      // kind of the worn weapon
    int gear_stat(std::string_view stat) const; // strength of worn pieces with that stat ("atk" counts the weapon)
    int gear_mod(int mod) const;          // sum of a bonus mod on worn pieces
    float eff_crit() const;
    Gear make_item(int slot, int tier, std::string kind = "");
    Gear default_gear(int slot) const;
    bool try_gear_drop(Source src, V2 at);  // rolls the drop chance first
    void roll_gear_drop(Source src, V2 at); // always drops a piece
    bool give_gear(const Gear& g);        // equip or bag; false when there was no room
    std::string bag_room(const Gear& g, bool taken_off) const;

private:
    // floor_gen.cpp
    void carve_room(const Rect& r);
    void carve_corridor(V2i a, V2i b);
    void widen();
    void place_doors();
    void try_door(int x, int y);
    std::string pick_layout() const;
    bool pick_dark() const;
    void carve_layout();
    void carve_catacombs(Rng& lr);
    void try_rock(int x, int y);
    void place_braziers();
    Rect nearest_room(const Rect& r) const;
    V2i rand_floor_in(const Rect& r);
    V2i find_free_near(V2i c, int offset) const;
    std::vector<char> enemy_pool() const;
    void spawn_enemy(V2i ep, bool boss);

    // world.cpp
    void move_body(float& x, float& y, float dx, float dy);
    void hero_attack();
    void hit_enemy(Enemy& e, int dmg, bool crit, V2 kb);
    void award_kill(const Enemy& e);
    void award_boss_relic();
    void damage_hero(int raw, const std::string& src);
    void tick_enemies();
    void build_flow();
    void pickup();
    void use_door();
    void spawn_float(float x, float y, std::string text, int kind);
};
