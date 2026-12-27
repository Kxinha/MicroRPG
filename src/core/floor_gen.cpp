// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Floor generation, ported from world.gd gen_floor() and its helpers.
// Not ported yet (see PROGRESS.md): Hell, Void, sanctuary market, mutators, runes, portals,
// secret vaults, trial altar, pylons, pacts, bounties, nemesis, events, mimics, treasure goblin.
#include <algorithm>
#include <cctype>
#include <cmath>
#include "world.h"

namespace {
constexpr float VOID_CROWD = 2.6f;      // port: how many more things crawl on a floor of the Void
constexpr float VOID_LORD_PARTY = 0.5f; // each extra hero gives the lords of the Void half their life again
constexpr float HORDE_X = 10.0f;        // Sigil of the Horde: ten times as many monsters
constexpr int HORDE_CAP = 900;          // but never more than this on a floor
constexpr int ELITE_PACK = 3;           // Elite Pack: every room owes three elites
} // namespace

void World::init_game(uint64_t seed, const std::string& cls, int start_floor, const std::string& run_mode) {
    map_seed = seed;
    mode = (run_mode == "TRIAL" || run_mode == "HARD" || run_mode == "ENDLESS" || run_mode == "DAILY") ? run_mode : "ENDLESS";
    won = false;
    ember_out.clear();
    floor_num = std::max(1, start_floor);
    time_s = 0;
    tick_n = 0;
    const ClassDef* c = class_def(cls);
    if (!c) c = class_def("Warrior");
    hero = Hero{};
    hero.cls = std::string(c->name);

    hero.hp = hero.max_hp = c->hp;
    hero.atk = c->atk;
    hero.def = c->def;
    hero.spd = c->spd;
    hero.crit = c->crit;
    hero.max_mp = (float)c->mp;
    hero.mp = uses_fury() ? 0.0f : hero.max_mp; // Fury starts empty
    hero.ls = c->ls;
    for (int sl = 0; sl < SLOT_N; sl++) hero.gear[(size_t)sl] = default_gear(sl);
    hero.vis = c->vis + (int)et.vis;
    hero.max_hp += (int)et.hp + (int)et.hplv * hero.lv;
    hero.hp = hero.max_hp;
    hero.def += (int)et.def;
    hero.crit += et.crit / 100.0f; // port: set_eternal, Keen Eye, Cruelty, Deadeye
    hero.ls += et.ls / 100.0f;     // Vampiric Soul
    hero.pot += (int)et.pot;
    last_sanctuary = is_safe_floor(floor_num) ? floor_num : (floor_num >= 10 ? (floor_num / 10) * 10 : 1);
    curse_vote = CurseVote{};
    vote_out = VoteOut{};
    gen_floor();
}

void World::set_eternal(const EternalBonuses& b) { et = b; }

int World::goal_floor() const {
    if (mode == "TRIAL") return is_hell(51) ? 60 : 50;
    if (mode == "HARD") return 100;
    if (mode == "DAILY") return 30;
    return 0;
}

std::string World::mode_name() const {
    if (mode == "TRIAL") return "Trial";
    if (mode == "HARD") return "Hard";
    if (mode == "DAILY") return "Daily";
    return "Endless";
}

int World::mode_pay() const {
    if (mode == "TRIAL") return 1;
    if (mode == "HARD") return 3;
    if (mode == "DAILY") return 2;
    return 0;
}

void World::next_floor() {
    for_each_hero_pid([&](int) { pet_rescue_floor(); });
    return_unclaimed_gifts();
    pact_on_stairs();
    bounty_on_stairs();
    bool was_hell = is_hell(floor_num);
    if (is_hell_end(floor_num) && !hell_pot) stat_add("hell_clean", 1);
    floor_num++;
    if (is_hell(floor_num) && !was_hell) hell_pot = false;
    for_each_hero_pid([&](int) {
        if (et.potfloor > 0) hero.pot += (int)et.potfloor;
        if (et.ult0 > 0) hero.ult = std::max(hero.ult, (int)et.ult0);
    });
    gen_floor();
    int g = goal_floor();
    if (g > 0 && floor_num >= g && !won) {
        won = true;
        int pay = mode_pay();
        std::string kind = mode, big = mode_name();
        for (char& c : kind) c = (char)std::tolower((unsigned char)c);
        for (char& c : big) c = (char)std::toupper((unsigned char)c);
        if (pay > 0) ember_out.push_back({pay, mode_name() + " complete, floors 1 to " + std::to_string(floor_num), kind});
        spawn_float(hero.x, hero.y - 0.8f, big + " COMPLETE!", 1);
        log_line = mode_name() + " complete. Every hero earns " + std::to_string(pay) + " Soul Ember" + (pay > 1 ? "s" : "");
    }
    for_each_hero_pid([&](int) { check_milestone(); });
}

int World::restart_floor() const {
    if (last_sanctuary >= 10) return last_sanctuary;
    return floor_num >= 10 ? (floor_num / 10) * 10 : 1;
}

void World::restart_at_sanctuary() {
    int target = restart_floor();
    // Clear failed floor curses without paying Tribute so dying cannot farm rewards
    curses.clear();
    curse_q.clear();
    curse_vote = CurseVote{};
    vote_out = VoteOut{};
    for (Minion& t : betrayed) {
        if (target <= t.until) minions.push_back(t);
    }
    betrayed.clear();
    pact.clear();
    bounty = {};
    event = {};
    reaper = {};
    trial = {};
    zones.clear();
    shots.clear();
    slashes.clear();
    grounds.clear();
    won = false;
    if (mode == "DAILY") daily_ranked = false;

    auto revive_hero_full = [&]() {
        hero.alive = true;
        hero.hp = hero.max_hp;
        if (!uses_fury()) hero.mp = hero.max_mp;
        hero.sta = STA_MAX;
        hero.winded = false;
        hero.rev_t = 0.0f;
        hero.invuln = 1.5f;
        hero.poison_t = 0.0f; hero.slow_t = 0.0f; hero.doom_t = 0.0f; hero.psn_d = 1;
        hero.bld_t = 0.0f; hero.bld_d = 0.0f; hero.bld_acc = 0.0f;
        hero.chan_t = 0.0f; hero.cd = 0.0f; hero.skill_cd = 0.0f;
        for (float& sc : hero.sp_cd) sc = 0.0f;
        foe_cure_hero();
    };
    for_each_hero_pid([&](int) { revive_hero_full(); });

    floor_num = target;
    gen_floor();
    // Ensure everyone stays full HP/MP even when retrying from Floor 1 (before first Sanctuary)
    for_each_hero_pid([&](int) {
        hero.alive = true;
        hero.hp = hero.max_hp;
        if (!uses_fury()) hero.mp = hero.max_mp;
        hero.sta = STA_MAX;
        hero.invuln = 1.5f;
    });
    for (Minion& t : minions) {
        if (t.mhp > 0 && !t.merc && !t.fade) t.hp = t.mhp;
    }
    log_line = is_safe ? ("Returned to Sanctuary (Floor " + std::to_string(target) + ")")
                       : ("Returned to Floor " + std::to_string(target));
}

int World::biome_idx() const {
    if (is_void(floor_num)) return VOID_BIOME;
    if (is_hell(floor_num)) return HELL_BIOME;
    return ((floor_num - 1) / 10) % ROTATION;
}

std::string World::biome_name() const {
    int tier = 1 + (floor_num - 1) / 100;
    std::string t = tier > 1 ? "T" + std::to_string(tier) + " " : "";
    if (is_safe) return t + "Sanctuary";
    return t + std::string(biome_def(biome_idx()).name);
}

static V2i small_size(int fl) { return {22 + round_i(fl * 0.4), 16 + round_i(fl * 0.28)}; }

V2i World::floor_size(int fl) const {
    if (is_safe_floor(fl)) return {24 + (fl >= 10 ? 16 : 0), 14};
    if (fl <= 50) return small_size(fl);
    double g = std::pow(std::clamp((double)fl, 1.0, 100.0), 0.75);
    if (fl > 100) g += 1.1 * (std::sqrt(fl - 95.0) - std::sqrt(5.0));
    V2i big{std::min(320, 27 + (int)(g * 3.1)), std::min(220, 20 + (int)(g * 2.1))};
    if (fl >= 100) return big;
    float t = (float)(fl - 50) / 50.0f;
    V2i sm = small_size(50);
    return {round_i(lerpf((float)sm.x, (float)big.x, t)), round_i(lerpf((float)sm.y, (float)big.y, t))};
}

int World::room_count(int fl) const {
    V2i sz = floor_size(fl);
    return std::max(4, round_i(2.0 + sz.x * sz.y / 190.0));
}

float World::room_enemies(int fl) const {
    float base = 1.0f + 1.3f * (1.0f - std::exp(-(float)(fl - 1) / 30.0f));
    float packed = 2.5f + (float)std::min(fl, 50) * 0.08f;
    return base + packed * clampf((float)(100 - fl) / 50.0f, 0.0f, 1.0f);
}

float World::kill_quota(int fl) const { return clampf(1.0f - (float)(fl - 20) * 0.005f, 0.55f, 1.0f); }

void World::carve_room(const Rect& r) {
    for (int y = r.y; y < r.ey(); y++)
        for (int x = r.x; x < r.ex(); x++) map.set(x, y, tile::FLOOR);
}

void World::carve_corridor(V2i a, V2i b) {
    int x = a.x;
    while (x != b.x) { map.set(x, a.y, tile::FLOOR); x += sign_i(b.x - x); }
    int y = a.y;
    while (y != b.y) { map.set(b.x, y, tile::FLOOR); y += sign_i(b.y - y); }
    map.set(b.x, b.y, tile::FLOOR);
}

Rect World::nearest_room(const Rect& r) const {
    V2i c = r.center();
    Rect best = rooms[0];
    for (const Rect& o : rooms)
        if (o.center().dist2(c) < best.center().dist2(c)) best = o;
    return best;
}

// Some corridors are two tiles wide, so the floor feels less like a maze of pipes
void World::widen() {
    std::vector<V2i> add;
    for (int y = 2; y < map.h - 2; y++) {
        for (int x = 2; x < map.w - 2; x++) {
            if (map.at(x, y) != '.') continue;
            if (((x / 9) * 7 + (y / 9) * 13 + (long long)map_seed + floor_num) % 2 == 0) continue;
            if (map.at(x - 1, y) == '#' && map.at(x + 1, y) == '#' && map.at(x, y - 1) == '.' && map.at(x, y + 1) == '.')
                add.push_back({x + 1, y});
            else if (map.at(x, y - 1) == '#' && map.at(x, y + 1) == '#' && map.at(x - 1, y) == '.' && map.at(x + 1, y) == '.')
                add.push_back({x, y + 1});
        }
    }
    for (V2i q : add) map.set(q.x, q.y, tile::FLOOR);
}

void World::try_door(int x, int y) {
    if (map.at(x, y) != '.') return;
    bool h_walls = map.at(x - 1, y) == '#' && map.at(x + 1, y) == '#';
    bool v_walls = map.at(x, y - 1) == '#' && map.at(x, y + 1) == '#';
    if (h_walls == v_walls) return;
    const V2i n4[4] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    for (V2i n : n4) {
        char c = map.at(x + n.x, y + n.y);
        if (c == tile::DOOR || c == tile::DOOR_OPEN) return; // never two doors in a row
    }
    map.set(x, y, tile::DOOR);
}

void World::place_doors() {
    for (const Rect& r : rooms) {
        for (int x = r.x; x < r.ex(); x++) { try_door(x, r.y - 1); try_door(x, r.ey()); }
        for (int y = r.y; y < r.ey(); y++) { try_door(r.x - 1, y); try_door(r.ex(), y); }
    }
}

// Own generator, so choosing a layout never shifts the other random rolls of the floor
std::string World::pick_layout() const {
    if (floor_num < 3 || is_boss_floor(floor_num)) return "";
    Rng lr(map_seed * 31 + (uint64_t)floor_num * 7919);
    float roll = lr.randf();
    if (floor_num >= 60 && roll > 0.80f) return "Catacombs";
    return roll < 0.30f ? "Cavern" : (roll < 0.45f ? "Pillar Hall" : "");
}

bool World::pick_dark() const {
    if (is_safe || floor_num < 3 || is_boss_floor(floor_num)) return false;
    if (floor_num == 3) return true;
    Rng lr(map_seed * 43 + (uint64_t)floor_num * 32452843);
    return lr.randf() < biome_def(biome_idx()).dark;
}

// A rock needs open floor on all 8 sides: it can never close a path
void World::try_rock(int x, int y) {
    for (int oy = -1; oy <= 1; oy++)
        for (int ox = -1; ox <= 1; ox++)
            if (map.at(x + ox, y + oy) != '.') return;
    for (const Rect& r : rooms)
        if (r.center().dist({x, y}) < 1.5f) return;
    map.set(x, y, tile::WALL);
}

void World::carve_catacombs(Rng& lr) {
    const V2i dirs[4] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
    for (const Rect& r : rooms) {
        for (int k = 0; k < 2; k++) {
            V2i q = r.center();
            V2i d = dirs[lr.below(4)];
            int dug = 0;
            int steps = 40 + std::min(60, floor_num / 20);
            for (int s = 0; s < steps; s++) {
                if (lr.randf() < 0.25f) d = dirs[lr.below(4)];
                V2i n{q.x + d.x, q.y + d.y};
                if (n.x < 2 || n.y < 2 || n.x > map.w - 3 || n.y > map.h - 3) { d = dirs[lr.below(4)]; continue; }
                q = n;
                if (map.at(q.x, q.y) == '#') { map.set(q.x, q.y, '.'); dug++; }
            }
            if (dug >= 12 && map.at(q.x, q.y) == '.' && lr.randf() < 0.35f)
                items.push_back({'C', q.x + 0.5f, q.y + 0.5f, 15 + floor_num * 4, true, {}});
        }
    }
}

// Layouts only dig extra floor (so everything stays connected) and then add lone rocks
void World::carve_layout() {
    Rng lr(map_seed * 37 + (uint64_t)floor_num * 104729);
    if (layout == "Pillar Hall") {
        Rect box = rooms[0];
        for (const Rect& r : rooms) box = box.merge(r);
        for (int y = box.y; y < box.ey(); y++)
            for (int x = box.x; x < box.ex(); x++)
                if (map.at(x, y) == '#') map.set(x, y, '.');
        for (int y = box.y + 2; y < box.ey() - 2; y += 4)
            for (int x = box.x + 2; x < box.ex() - 2; x += 4) try_rock(x, y);
        return;
    }
    if (layout == "Catacombs") { carve_catacombs(lr); return; }
    const V2i dirs[4] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
    for (const Rect& r : rooms) {
        for (int k = 0; k < 5; k++) { // short random walks chew the walls into cave shapes
            V2i q = r.center();
            for (int s = 0; s < 26; s++) {
                V2i d = dirs[lr.below(4)];
                q.x = std::clamp(q.x + d.x, 1, map.w - 2);
                q.y = std::clamp(q.y + d.y, 1, map.h - 2);
                if (map.at(q.x, q.y) == '#') map.set(q.x, q.y, '.');
                if (q.x + 1 <= map.w - 2 && map.at(q.x + 1, q.y) == '#') map.set(q.x + 1, q.y, '.');
            }
        }
        for (int k = 0; k < 3; k++) {
            int rx = lr.range(r.x, r.ex() - 1);
            int ry = lr.range(r.y, r.ey() - 1);
            try_rock(rx, ry);
        }
    }
}

void World::place_braziers() {
    if (!dark) return;
    Rng lr(map_seed * 53 + (uint64_t)floor_num * 49979687);
    bool boss_fl = is_boss_floor(floor_num) && !is_safe;
    for (size_t i = 1; i < rooms.size(); i++) {
        bool arena = boss_fl && i + 1 == rooms.size();
        if (!arena && lr.randf() < 0.3f) continue;
        int want = arena ? 3 : 1;
        for (int b = 0; b < want; b++) {
            for (int t = 0; t < 10; t++) {
                int qx = lr.range(rooms[i].x, rooms[i].ex() - 1);
                int qy = lr.range(rooms[i].y, rooms[i].ey() - 1);
                if (map.at(qx, qy) == '.' && V2i{qx, qy} != rooms[i].center()) { map.set(qx, qy, tile::BRAZIER); break; }
            }
        }
    }
}

V2i World::rand_floor_in(const Rect& r) {
    for (int t = 0; t < 12; t++) {
        int qx = rng.range(r.x, r.ex() - 1);
        int qy = rng.range(r.y, r.ey() - 1);
        if (map.at(qx, qy) == '.') return {qx, qy};
    }
    return r.center();
}

V2i World::find_free_near(V2i c, int offset) const {
    for (int r = 0; r < 5; r++)
        for (int dy = -r; dy <= r; dy++)
            for (int dx = -r; dx <= r; dx++) {
                if (std::max(std::abs(dx), std::abs(dy)) != r) continue;
                if (!map.solid(c.x + dx, c.y + dy)) {
                    if (offset == 0) return {c.x + dx, c.y + dy};
                    offset--;
                }
            }
    return c;
}

std::vector<char> World::enemy_pool() const {
    int fl = floor_num;
    std::vector<char> pool{'S', 'G'};
    const std::pair<int, char> unlock[] = {{2, 'A'}, {3, 'O'}, {4, 'W'}, {5, 'K'}, {6, 'H'}, {7, 'V'}, {8, 'R'},
                                           {9, 'T'}, {12, 'L'}, {15, 'D'}, {18, 'X'}, {22, 'Z'}, {6, 'E'}, {8, 'J'}, {14, 'N'}};
    for (auto [f, k] : unlock) if (fl >= f) pool.push_back(k);
    if (fl > 150) {
        std::erase_if(pool, [](char k) { return k == 'S' || k == 'G' || k == 'A' || k == 'O'; });
    }
    // Half of the enemies are natives of the biome
    std::vector<char> home;
    for (char k : biome_def(biome_idx()).natives)
        if (std::find(pool.begin(), pool.end(), k) != pool.end()) home.push_back(k);
    size_t n = pool.size();
    for (size_t i = 0; i < n; i++)
        if (!home.empty()) pool.push_back(home[i % home.size()]);
    return pool;
}

// port: _spawn_enemy. force: a kind that must come (the servants each lord of the Void brings)
void World::spawn_enemy(V2i ep, bool boss, char force) {
    int fl = floor_num;
    char k = boss ? 'B' : force;
    if (!boss && !force) {
        int bi = biome_idx();
        if (bi == VOID_BIOME) {
            const char vpool[11] = {'b', 'k', 's', 't', 'u', 'v', 'w', 'x', 'b', 's', 'w'};
            k = vpool[(size_t)rng.below(11)];
        } else if (bi == HELL_BIOME) {
            const char hpool[6] = {'F', 'U', 'Y', 'D', 'E', 'Z'};
            k = hpool[(size_t)rng.below(6)];
        } else if (fl >= 61 && rng.randf() < deep_share(fl)) {
            k = deep_pick(fl);
        } else {
            std::vector<char> pool = enemy_pool();
            k = pool[(size_t)rng.below((int)pool.size())];
        }
    }
    const EnemyDef* d = enemy_def(k);
    float scale = hp_scale();
    float grow = 1.0f + 0.65f * clampf((float)(fl - 1) / 24.0f, 0.0f, 1.0f);
    float elite_odds = fl <= 100 ? std::min(0.45f, (fl - 3) * 0.009f) : std::min(0.75f, 0.45f + (fl - 100) * 0.0005f);
    bool elite = !boss && fl >= 8 && rng.randf() < elite_odds;
    if (!boss && !elite && force_elite > 0) elite = true; // Elite Pack
    if (elite && force_elite > 0) force_elite--;
    int hp = round_i((d->hp + fl * 2.5) * (double)scale * (double)grow * (elite ? 1.8 : 1.0) * (double)party_hp());
    int atk = round_i(deep_atk((float)d->atk, 1.1f, 0.025f) * (elite ? 1.35f : 1.0f) * party_atk());
    hp = round_i(hp * depth_hp());
    atk = round_i(atk * depth_atk());
    if (fl < 20 && mode != "DAILY") { // many monsters on the first floors, but soft ones (EASY_FLOORS)
        float soft = clampf((float)(fl - 1) / 20.0f, 0.0f, 1.0f);
        atk = std::max(1, round_i(atk * (0.6f + 0.4f * soft)));
        if (!boss) hp = std::max(1, round_i(hp * (0.65f + 0.35f * soft)));
    }
    // the kinds of the Deep and the Void, then the veterans of the deep: before the cap, as in Godot
    hp = std::max(1, (int)(hp * deep_hm(k)));
    atk = round_i(atk * deep_am(k));
    int rk = boss ? 0 : deep_roll_rank();
    if (rk > 0) { hp = (int)(hp * deep_rank_hm(rk)); atk = round_i(atk * deep_rank_am(rk)); }
    // Bosses are measured against a plain enemy of their floor; nothing else has more than half their life
    float boss_hp = (9.0f + fl * 2.5f) * scale * grow * party_hp() * boss_life() * depth_hp();
    if (!boss) hp = std::min(hp, (int)(boss_hp * 0.5f));
    Enemy e;
    e.id = next_eid++;
    e.k = k;
    e.ai = d->ai;
    e.spd = d->spd;
    e.nokb = d->nokb || d->ai == Ai::Tank; // port: no_knockback (Relentless elites come later)
    e.elite = elite;
    e.rk = rk;
    e.name = elite ? "Elite " + std::string(d->name) : std::string(d->name);
    if (boss) {
        hp = (int)boss_hp;
        atk = round_i(atk * boss_might());
        e.boss = true;
        e.sp_t = 4.0f; // port: first special after 4 s
        e.boss_kind = biome_idx();
        if (biome_idx() == VOID_BIOME) { // the lords of the floor take turns
            int n_l = 0;
            for (const Enemy& o : enemies) if (o.k == 'B') n_l++;
            e.boss_kind = void_lords.empty() ? VOID_WARDEN : void_lords[(size_t)n_l % void_lords.size()];
            hp = (int)(hp * 2.0f * (1.0f + VOID_LORD_PARTY * (float)party.size())); // a lot of life, more for a party
            if (e.boss_kind == VOID_LORD) { hp = (int)(hp * 1.9f); atk = round_i(atk * 1.2f); }
            if (fl % 10 == 9) { hp = (int)(hp * 1.4f); atk = round_i(atk * 1.15f); } // the end of the Void is the cruelest
        } else if (is_hell_end(fl)) {
            e.boss_kind = ARCHDEMON;
            hp = (int)(hp * 1.7f); atk = round_i(atk * 1.15f);
        } else if (is_elder_floor(fl) && !cursed_stretch()) {
            e.boss_kind = elder_boss_kind(fl);
            hp = (int)(hp * 1.5f); atk = round_i(atk * 1.1f);
        }
        e.name = std::string(boss_def(e.boss_kind).name);
        if (fl % 25 == 0) {
            if (e.name.rfind("The ", 0) == 0) e.name = e.name.substr(4);
            e.name = "Ancient " + e.name; hp = (int)(hp * 1.25f); atk = round_i(atk * 1.1f);
        }
    }
    if (cursed_stretch()) { hp = std::max(1, (int)(hp * biome_hp())); atk = std::max(1, (int)(atk * biome_atk())); }
    if (mode == "DAILY") { hp = std::max(1, (int)(hp * 2.6f)); atk = std::max(1, (int)(atk * 2.4f)); }
    e.hp = e.max_hp = std::max(1, hp);
    e.atk = std::max(1, atk);
    e.x = e.hx = ep.x + 0.5f;
    e.y = e.hy = ep.y + 0.5f;
    deep_scale_enemy(e);
    if (boss) elites_on_boss(e);
    else if (elite) elites_on_spawn(e);
    if (rk > 0) e.name = deep_rank_title(rk) + e.name; // "Dread Swift Goblin"
    mut_on_spawn(e);
    curse_on_spawn(e, boss);
    if (pact == "blood") e.atk = std::max(1, (int)std::lround((float)e.atk * 1.6f)); // the pact holds for what comes later too
    else if (pact == "flesh") { e.max_hp = std::max(1, (int)((float)e.max_hp * 1.8f)); e.hp = e.max_hp; }
    enemies.push_back(e);
}

// port: _place_stars, fallen stars light the arena of the Void (own generator, the floor rolls stay the same)
void World::place_stars(const Rect& r, V2i stairs_at) {
    int n = std::max(6, r.area() / 16);
    Rng lr;
    lr.seed(map_seed * 61 + (uint64_t)floor_num * 7727);
    for (int i = 0; i < n; i++)
        for (int t = 0; t < 10; t++) {
            V2i q{lr.range(r.x, r.ex() - 1), lr.range(r.y, r.ey() - 1)};
            if (map.at(q.x, q.y) == tile::FLOOR && q != stairs_at) { map.set(q.x, q.y, tile::STAR); break; }
        }
    find_lit();
}

void World::gen_floor() {
    floor_gen_seq++;
    is_safe = is_safe_floor(floor_num);
    if (is_safe && any_hero_alive()) last_sanctuary = floor_num;
    curse_vote = CurseVote{};
    mkt_w = (is_safe && floor_num >= 10) ? 16 : 0;
    V2i fsz = floor_size(floor_num);
    int w = fsz.x, h = fsz.y;
    map.reset(w, h, tile::WALL);
    rng.seed(map_seed + (uint64_t)floor_num * 997);
    enemies.clear();
    items.clear();
    slashes.clear();
    pings.clear();
    shots.clear();
    zones.clear();
    runes.clear();
    portals.clear();
    std::erase_if(minions, [](const Minion& t) { return t.mk == "totem"; }); // what walks with the hero comes along
    expire_mercs();
    if (!is_safe) refresh_mercs(false);
    for (Minion& t : minions) { t.x = -99; t.y = -99; } // and appears next to the hero
    gambles = 0;
    std::erase_if(grounds, [](const Ground& g) { return g.kind != GroundKind::Holy && g.kind != GroundKind::Storm; });
    hero.doom_t = 0;
    floats.clear();
    rooms.clear();
    flow.clear();
    flow_from = {-1, -1};
    flow_time = -99;
    need_kills = 999999;
    floor_kills = 0;
    layout = "";
    dark = false;
    void_t = 18.0f;
    roll_mutator();

    V2i spawn_c{mkt_w + 3, h / 2};
    V2i st{w - 3, h / 2};

    if (is_safe) {
        carve_room({mkt_w + 2, 2, w - mkt_w - 4, h - 4});
        rooms.push_back({mkt_w + 2, 2, w - mkt_w - 4, h - 4});
        map.set(st.x, st.y, tile::STAIRS);
        hero.hp = hero.max_hp;
        hero.alive = true;
        refill();
        stairs = st;
        build_market();
        curse_tribute();
        place_gambler();
        place_mercs();
        place_curses();
        place_pet_perch();
        refresh_mercs(true);
        for (Minion& t : minions) {
            if (t.mhp > 0 && !t.merc && !t.fade) t.hp = t.mhp; // Sanctuary restores Summoner minions too
        }
        log_line = "Sanctuary. Life and mana restored";
    } else {
        int max_rooms = room_count(floor_num);
        float hall = clampf((float)(floor_num - 8) * 0.015f, 0.0f, 0.3f); // chance of a large hall
        for (int i = 0; i < max_rooms * 8; i++) {
            int rw_max = rng.randf() < hall ? 15 : std::min(11, 8 + floor_num / 5);
            int rw = rng.range(5, rw_max);
            int rh_max = rng.randf() < hall ? 11 : std::min(8, 6 + floor_num / 8);
            int rh = rng.range(4, rh_max);
            int rx = rng.range(1, w - rw - 2);
            int ry = rng.range(1, h - rh - 2);
            Rect r{rx, ry, rw, rh};
            bool ok = true;
            for (const Rect& o : rooms)
                if (r.grow(1).intersects(o)) { ok = false; break; }
            if (ok) {
                carve_room(r);
                if (!rooms.empty()) carve_corridor(nearest_room(r).center(), r.center());
                rooms.push_back(r);
            }
            if ((int)rooms.size() >= max_rooms) break;
        }
        if (rooms.empty()) {
            Rect fb{2, 2, w - 4, h - 4};
            carve_room(fb);
            rooms.push_back(fb);
        }
        bool lord_floor = is_boss_floor(floor_num);
        if (rooms.size() > 2) { // the stairs go to the room farthest from the start
            size_t far = 1;
            for (size_t i = 1; i < rooms.size(); i++)
                if (rooms[i].center().dist2(rooms[0].center()) > rooms[far].center().dist2(rooms[0].center())) far = i;
            Rect fr = rooms[far];
            rooms.erase(rooms.begin() + (long)far);
            rooms.push_back(fr);
        }
        if (lord_floor && rooms.size() > 1) { // boss arena: carve a grand open fighting hall
            int want_w = std::min(w - 4, std::clamp(14 + floor_num / 10, 14, 24));
            int want_h = std::min(h - 4, std::clamp(10 + floor_num / 12, 10, 18));
            Rect cur = rooms.back();
            int aw = std::max(cur.w, want_w);
            int ah = std::max(cur.h, want_h);
            V2i bc = cur.center();
            int bx = std::clamp(bc.x - aw / 2, 1, std::max(1, w - aw - 1));
            int by = std::clamp(bc.y - ah / 2, 1, std::max(1, h - ah - 1));
            Rect big{bx, by, std::min(aw, w - 2), std::min(ah, h - 2)};
            // Keep the hero's starting room separate so players enter the boss arena deliberately
            Rect keep_out = rooms[0].grow(1);
            if (big.intersects(keep_out)) {
                if (bc.x >= rooms[0].center().x) {
                    int cut = keep_out.ex();
                    if (big.ex() - cut >= cur.w) { big.w = big.ex() - cut; big.x = cut; }
                } else {
                    int cut = keep_out.x;
                    if (cut - big.x >= cur.w) { big.w = cut - big.x; }
                }
            }
            if (big.intersects(keep_out)) {
                if (bc.y >= rooms[0].center().y) {
                    int cut = keep_out.ey();
                    if (big.ey() - cut >= cur.h) { big.h = big.ey() - cut; big.y = cut; }
                } else {
                    int cut = keep_out.y;
                    if (cut - big.y >= cur.h) { big.h = cut - big.y; }
                }
            }
            if (big.intersects(keep_out)) big = cur.grow(2).intersection({1, 1, w - 2, h - 2});
            carve_room(big);
            rooms.back() = big;
        }
        for (size_t l = 0; l < rooms.size() / 3; l++) { // extra loops so the map is not a single line
            Rect a = rooms[(size_t)rng.below((int)rooms.size())];
            Rect b = rooms[(size_t)rng.below((int)rooms.size())];
            if (a.center().dist(b.center()) > 40.0f) continue;
            if (a != b) carve_corridor(a.center(), b.center());
        }
        widen();

        spawn_c = rooms[0].center();
        st = rooms.back().center();
        map.set(st.x, st.y, tile::STAIRS);
        dark = pick_dark();
        layout = pick_layout();
        if (layout.empty()) place_doors();
        else carve_layout();

        // Room shapes: pillars and pools (never on room centers, never blocking, never inside the boss arena)
        bool pools = !biome_def(biome_idx()).liquid.empty();
        Rect boss_arena = (lord_floor && rooms.size() > 1) ? rooms.back() : Rect{};
        auto in_boss_arena = [&](int x, int y) {
            return boss_arena.w > 0 && x >= boss_arena.x && x < boss_arena.ex() && y >= boss_arena.y && y < boss_arena.ey();
        };
        for (size_t i = 1; i < rooms.size(); i++) {
            const Rect& r = rooms[i];
            V2i c = r.center();
            float roll_s = rng.randf();
            if (layout.empty() && roll_s < 0.25f && r.w >= 5 && r.h >= 5 && !(lord_floor && i == rooms.size() - 1)) {
                for (int py = r.y + 1; py < r.ey() - 1; py += 2)
                    for (int px = r.x + 1; px < r.ex() - 1; px += 2)
                        if (V2i{px, py}.dist(c) >= 1.5f && !in_boss_arena(px, py) && map.at(px, py) == '.') map.set(px, py, tile::WALL);
            } else if (pools && roll_s < 0.6f && r.w >= 4 && r.h >= 4 && !(lord_floor && i == rooms.size() - 1)) {
                int lx = rng.range(r.x, r.ex() - 3);
                int ly = rng.range(r.y, r.ey() - 2);
                for (int oy = 0; oy < 2; oy++)
                    for (int ox = 0; ox < 3; ox++) {
                        V2i q{lx + ox, ly + oy};
                        if (q.dist(c) >= 1.5f && !in_boss_arena(q.x, q.y) && map.at(q.x, q.y) == '.') map.set(q.x, q.y, tile::POOL);
                    }
            }
        }

        // port: the Void picks its lords, and crawls even in the first room, just not on top of the hero
        bool vd = biome_idx() == VOID_BIOME;
        void_lords.clear();
        if (vd) {
            void_lords = void_pick_lords(void_boss_count(1 + (int)party.size(), floor_num % 10 == 5 || floor_num % 10 == 9), is_void_end(floor_num));
            int crawl = (int)(room_enemies(floor_num) * VOID_CROWD + (float)rooms[0].area() / 40.0f);
            for (int c = 0; c < crawl; c++) {
                V2i ep = rand_floor_in(rooms[0]);
                if (ep.dist(spawn_c) >= 5.0f) spawn_enemy(ep, false);
            }
        }
        for (size_t i = 1; i < rooms.size(); i++) {
            const Rect& r = rooms[i];
            int count = (int)((room_enemies(floor_num) + rng.randf()) * (curse_has("horde") ? HORDE_X : 1.0f)) +
                        (mutator == "Swarm" ? 1 : 0) + r.area() / 60;
            if (vd) count = (int)((float)count * VOID_CROWD) + 1;
            if (curse_has("horde")) count = std::min(count, std::max(0, HORDE_CAP - (int)enemies.size()));
            // Boss floors: one boss, two after floor 100, three after floor 200. The Void: two to four lords
            bool last = i == rooms.size() - 1;
            int lords = (lord_floor && last) ? (vd ? (int)void_lords.size() : std::min(3, 1 + floor_num / 100)) : 0;
            if (!vd && last) lords = std::max(lords, curse_bosses()); // the Tyrant: three bosses on every floor
            if (vd && lords > 0) count += 10 + 3 * (1 + (int)party.size()) + r.area() / 25; // the arena is full of servants
            else if (lord_floor && last && lords > 0) count += 3 + std::min(7, floor_num / 10) + (int)party.size() * 2; // packed boss court
            force_elite = has_mut("Elite Pack") ? ELITE_PACK : 0;
            size_t before_e = enemies.size();
            for (int c = 0; c < std::max(count, lords); c++) {
                V2i ep = (c == 0 && lords > 0) ? st : rand_floor_in(r);
                if (ep != st || c < lords) spawn_enemy(ep, c < lords);
            }
            if (!vd && lord_floor && last && lords > 0) {
                // Spawn 2 themed honor guards matching the boss's own kind around the arena
                int bk = -1;
                for (size_t ei = before_e; ei < enemies.size(); ei++)
                    if (enemies[ei].boss && enemies[ei].boss_kind >= 0) { bk = enemies[ei].boss_kind; break; }
                if (bk >= 0) {
                    char guard_k = boss_def(bk).minion;
                    for (int g = 0; g < 2; g++) spawn_enemy(rand_floor_in(r), false, guard_k);
                }
            }
            if (vd && lords > 0) {
                for (int l : void_lords) // each lord brings two of its own servants
                    for (int m = 0; m < 2; m++) spawn_enemy(rand_floor_in(r), false, boss_def(l).minion);
                place_stars(r, st);
            }
            if (floor_num >= 3 && rng.randf() < 0.035f) spawn_treasure_goblin(rand_floor_in(r));
            if (rng.randf() < 0.55f) {
                V2i ip = rand_floor_in(r);
                if (ip != st) {
                    float roll = rng.randf();
                    if (roll < 0.12f) items.push_back({'C', ip.x + 0.5f, ip.y + 0.5f, 10 + floor_num * 4});
                    else if (roll < 0.46f) items.push_back({'!', ip.x + 0.5f, ip.y + 0.5f, 8});
                    else items.push_back({'$', ip.x + 0.5f, ip.y + 0.5f, 4 + floor_num * 3});
                }
            }
            if (floor_num >= 2 && rng.randf() < 0.45f) {
                V2i tp = rand_floor_in(r);
                if (tp != st && map.at(tp.x, tp.y) == '.') map.set(tp.x, tp.y, tile::TRAP);
            }
            if (i == 1 && rng.randf() < 0.55f) {
                V2i sp = r.center();
                if (sp != st && map.at(sp.x, sp.y) == '.') map.set(sp.x, sp.y, tile::SHRINE);
            } else if (i == 2 && rng.randf() < 0.5f) {
                V2i mp = r.center();
                if (mp != st && map.at(mp.x, mp.y) == '.') map.set(mp.x, mp.y, tile::SPRING);
            }
        }
        place_braziers();
        place_runes();
        place_portals();
        place_mimics();
        place_secrets();
        place_trial();
        place_pylons();
        place_pact();
        need_kills = (int)std::ceil(enemies.size() * kill_quota(floor_num));
        place_bounty();
        place_nemesis();
        roll_floor_event();
        mut_after_spawn();
        if (mutator == "Darkness" || biome_idx() == VOID_BIOME || curse_has("gloom")) dark = true;
        log_line = biome_name() + " F" + std::to_string(floor_num) + (dark ? " - It is dark" : " - Search the rooms") + ", reach LV " + std::to_string(req_level_for_next());
    }

    spawn = spawn_c;
    stairs = st;
    V2i pos = find_free_near(spawn_c, 0);
    hero.x = pos.x + 0.5f;
    hero.y = pos.y + 0.5f;
    party_sync_floor();
    if (!hero.alive) { hero.alive = true; hero.hp = std::max(1, hero.max_hp / 2); }
    hero.rev_t = 0.0f;
    hero.best_fl = std::max(hero.best_fl, floor_num);
    explored.clear(); // a new floor starts unexplored
    vis_key.clear();
    refresh_visibility();
}
