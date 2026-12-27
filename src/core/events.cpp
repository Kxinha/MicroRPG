// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Floor events: Runes & Wardens (floor 25+), Portals (floor 40+), Mimics (floor 15+), Depth Milestones.
// port: world.gd _place_runes, _tick_runes, _wake_rune, _light_rune, _place_portals, _tick_portal, _place_mimics, _wake_mimic, _milestone.
#include "world.h"

#include <algorithm>
#include <cmath>

namespace {
constexpr int RUNE_FLOOR = 25;
constexpr float RUNE_CHARGE = 1.5f;
constexpr int MILESTONES[9] = {50, 100, 200, 300, 500, 750, 1000, 1500, 2000};
} // namespace

int rune_count(int fl, bool safe) {
    if (fl < RUNE_FLOOR || safe) return 0;
    return std::clamp(fl / 25, 1, 6);
}

int portal_pairs(int fl) { return std::clamp(fl / 40, 0, 3); }

int World::runes_left() const {
    int n = 0;
    for (const Rune& ru : runes) if (ru.st < 2) n++;
    return n;
}

bool World::rune_at(int x, int y) const {
    for (const Rune& ru : runes)
        if ((int)ru.x == x && (int)ru.y == y) return true;
    return false;
}

void World::place_runes() {
    runes.clear();
    int want = rune_count(floor_num, is_safe);
    if (want == 0 || rooms.size() < 3) return;
    std::vector<V2i> taken = {rooms.front().center(), rooms.back().center()};
    for (int n = 0; n < want; n++) {
        V2i best{-1, -1};
        float best_d = 4.0f;
        for (size_t i = 1; i + 1 < rooms.size(); i++) {
            V2i c = rooms[i].center();
            if (map.at(c.x, c.y) != tile::FLOOR) continue;
            float d = 1e9f;
            for (const V2i& t : taken) d = std::min(d, std::hypot((float)(c.x - t.x), (float)(c.y - t.y)));
            if (d > best_d) { best_d = d; best = c; }
        }
        if (best.x < 0) return;
        taken.push_back(best);
        runes.push_back(Rune{(float)best.x + 0.5f, (float)best.y + 0.5f, 0, 0.0f});
    }
}

void World::wake_rune(int i) {
    Rune& ru = runes[(size_t)i];
    ru.st = 1;
    std::vector<char> pool = enemy_pool();
    int count = std::min(9, 2 + floor_num / 60);
    for (int n = 0; n < count; n++) {
        char k = pool[(size_t)rng.below((int)pool.size())];
        spawn_minion(k, ru.x, ru.y);
        Enemy& e = enemies.back();
        e.rune = i;
        if (n == 0) {
            e.elite = true;
            e.max_hp *= 3; e.hp = e.max_hp;
            elites_on_spawn(e);
            e.name = "Warden " + e.name;
        }
    }
    spawn_float(ru.x, ru.y - 0.6f, "THE WARDENS WAKE!", 3);
    log_line = "The Wardens wake! Slay them to light the rune";
}

void World::light_rune(int i) {
    Rune& ru = runes[(size_t)i];
    ru.st = 2;
    spawn_float(ru.x, ru.y - 0.6f, "RUNE LIT!", 1);
    items.push_back(Item{'C', ru.x, ru.y, 15 + floor_num * 5, false, false, 0, {}, {}});
    for_each_hero_pid([&](int) { if (hero.alive) refill(); });
    int left = runes_left();
    log_line = left == 0 ? "All runes lit" : "Rune lit, " + std::to_string(left) + " left";
}

void World::tick_runes() {
    for (size_t i = 0; i < runes.size(); i++) {
        Rune& ru = runes[i];
        if (ru.st == 0) {
            bool on_it = hero.alive && std::hypot(hero.x - ru.x, hero.y - ru.y) < 0.8f;
            if (!on_it) {
                for (const PartyHero& ph : party)
                    if (ph.alive && std::hypot(ph.x - ru.x, ph.y - ru.y) < 0.8f) { on_it = true; break; }
            }
            ru.chg = on_it ? std::min(RUNE_CHARGE, ru.chg + TICK_DT) : 0.0f;
            if (ru.chg >= RUNE_CHARGE) wake_rune((int)i);
        } else if (ru.st == 1) {
            bool fighting = false;
            for (const Enemy& e : enemies)
                if (e.rune == (int)i && e.hp > 0) { fighting = true; break; }
            if (!fighting) light_rune((int)i);
        }
    }
}

void World::place_portals() {
    portals.clear();
    int want = portal_pairs(floor_num);
    if (want == 0 || is_safe || rooms.size() < 4) return;
    Rng lr;
    lr.seed(map_seed * 53ULL + (uint64_t)floor_num * 32452843ULL);
    std::vector<V2i> free;
    for (size_t i = 1; i + 1 < rooms.size(); i++) {
        V2i c = rooms[i].center();
        if (map.at(c.x, c.y) != tile::FLOOR || rune_at(c.x, c.y)) continue;
        bool dup = false;
        for (const V2i& f : free) if (f == c) { dup = true; break; }
        if (!dup) free.push_back(c);
    }
    for (int n = 0; n < want; n++) {
        for (int tries = 0; tries < 30 && free.size() >= 2; tries++) {
            size_t ia = (size_t)lr.below((int)free.size());
            size_t ib = (size_t)lr.below((int)free.size());
            if (ia == ib) continue;
            V2i a = free[ia], b = free[ib];
            if (std::hypot((float)(a.x - b.x), (float)(a.y - b.y)) < 25.0f) continue;
            if (ia > ib) std::swap(ia, ib);
            free.erase(free.begin() + (ptrdiff_t)ib);
            free.erase(free.begin() + (ptrdiff_t)ia);
            portals.push_back(Portal{(float)a.x + 0.5f, (float)a.y + 0.5f, n});
            portals.push_back(Portal{(float)b.x + 0.5f, (float)b.y + 0.5f, n});
            break;
        }
    }
}

void World::tick_portals() {
    if (portals.empty() || !hero.alive) return;
    int here = -1;
    for (size_t i = 0; i < portals.size(); i++)
        if (std::hypot(hero.x - portals[i].x, hero.y - portals[i].y) < 0.55f) here = (int)i;
    if (here < 0) { hero.ported = false; return; }
    if (hero.ported) return;
    int pair = portals[(size_t)here].pair;
    for (size_t j = 0; j < portals.size(); j++) {
        if ((int)j != here && portals[j].pair == pair) {
            hero.x = portals[j].x;
            hero.y = portals[j].y;
            hero.ported = true;
            spawn_float(hero.x, hero.y, "WARP", 2);
            return;
        }
    }
}

void World::place_mimics() {
    if (floor_num < 15 || is_safe) return;
    Rng lr;
    lr.seed(map_seed * 59ULL + (uint64_t)floor_num * 49979687ULL);
    for (Item& it : items)
        if (it.k == 'C' && !it.sec && lr.randf() < 0.2f) it.mim = true;
}

void World::wake_mimic(const Item& it) {
    std::vector<char> pool = enemy_pool();
    char k = pool[(size_t)rng.below((int)pool.size())];
    spawn_minion(k, it.x, it.y);
    Enemy& e = enemies.back();
    e.x = it.x; e.y = it.y;
    e.mim = true;
    e.elite = true;
    e.max_hp *= 4; e.hp = e.max_hp;
    elites_on_spawn(e);
    e.name = "Mimic";
    spawn_float(it.x, it.y - 0.4f, "MIMIC!", 3);
    log_line = "It was a mimic";
}

void World::check_milestone() {
    bool is_ms = false;
    for (int m : MILESTONES) if (m == floor_num) { is_ms = true; break; }
    if (!is_ms) return;
    for (int got : hero.ms) if (got == floor_num) return;
    hero.ms.push_back(floor_num);
    int base_hp = std::max(1, hero.max_hp - hero.arm_hp);
    hero.max_hp = std::max(1, (int)(base_hp * 1.08f)) + hero.arm_hp;
    armor_life();
    hero.hp = hero.max_hp;
    hero.atk = (int)(hero.atk * 1.06f) + 1;
    hero.pot += 3;
    hero.tp += 3;
    spawn_float(hero.x, hero.y - 0.8f, "DEPTH MILESTONE!", 1);
    log_line = "Depth milestone F" + std::to_string(floor_num) + ": +8% life, +6% ATK, +3 potions, +3 attr pts";
}

// ---------- Rare Floor Events (events.gd) ----------

void World::roll_floor_event() {
    event = FloorEvent{};
    if (is_safe || floor_num < 6 || is_boss_floor(floor_num) || cursed_stretch()) return;
    Rng lr(map_seed * 7177 + (uint64_t)floor_num * 131);
    if (lr.randf() >= 0.08f) return;
    static const char* KINDS[4] = {"rain", "moon", "horde", "merchant"};
    std::string k = KINDS[lr.below(4)];
    event.k = k;
    if (k == "moon") {
        for (Enemy& e : enemies) {
            e.max_hp = std::max(1, (int)((float)e.max_hp * 1.35f));
            e.hp = e.max_hp;
            e.atk = std::max(1, (int)std::lround((float)e.atk * 1.3f));
        }
        log_line = "BLOOD MOON. Foes stronger, double loot";
    } else if (k == "horde") {
        event.next = 15.0f;
        log_line = "THE HORDE. Three waves are coming";
    } else if (k == "merchant") {
        V2i spot{-1, -1};
        for (int tries = 0; tries < 300; tries++) {
            int rx = lr.range(1, map.w - 2), ry = lr.range(1, map.h - 2);
            if (map.at(rx, ry) == tile::FLOOR &&
                std::hypot((float)(rx - spawn.x), (float)(ry - spawn.y)) >= 8.0f &&
                std::hypot((float)(rx - stairs.x), (float)(ry - stairs.y)) > 2.0f) {
                spot = {rx, ry}; break;
            }
        }
        if (spot.x < 0) { event = FloorEvent{}; return; }
        Item it{}; it.k = 'P'; it.x = spot.x + 0.5f; it.y = spot.y + 0.5f;
        items.push_back(it);
        event.x = it.x; event.y = it.y;
        log_line = "GHOST MERCHANT. A rare piece for sale, find him";
    } else {
        log_line = "GOLD RAIN. Gold falls from the ceiling for 45 s";
    }
}

void World::tick_floor_event() {
    if (event.k.empty() || !any_hero_alive()) return;
    V2 anchor{hero.x, hero.y};
    if (!hero.alive) {
        for (const PartyHero& ph : party) if (ph.alive) { anchor = {ph.x, ph.y}; break; }
    }
    event.t += TICK_DT;
    if (event.k == "rain") {
        if (event.t > 45.0f) return;
        event.acc += TICK_DT;
        while (event.acc >= 0.55f) {
            event.acc -= 0.55f;
            V2 base = anchor;
            if (!party.empty()) {
                std::vector<V2> alive_pos;
                if (hero.alive) alive_pos.push_back({hero.x, hero.y});
                for (const PartyHero& ph : party) if (ph.alive) alive_pos.push_back({ph.x, ph.y});
                if (!alive_pos.empty()) base = alive_pos[(size_t)rng.below((int)alive_pos.size())];
            }
            for (int tries = 0; tries < 8; tries++) {
                int cx = (int)std::floor(base.x + (rng.randf() * 10.0f - 5.0f));
                int cy = (int)std::floor(base.y + (rng.randf() * 10.0f - 5.0f));
                if (map.at(cx, cy) == tile::FLOOR && is_visible(cx, cy)) {
                    Item coin{}; coin.k = '$'; coin.x = cx + 0.5f; coin.y = cy + 0.5f; coin.v = 3 + floor_num * 2;
                    items.push_back(coin);
                    break;
                }
            }
        }
    } else if (event.k == "horde") {
        if (event.wave < 3 && event.t >= event.next) {
            event.wave++;
            event.next = event.t + 25.0f;
            auto pool = enemy_pool();
            int count = 3 + event.wave;
            Rng lr(map_seed * 31 + (uint64_t)floor_num * 17 + (uint64_t)event.wave);
            for (int i = 0; i < count; i++) {
                V2 at{-1.0f, -1.0f};
                for (int tries = 0; tries < 40; tries++) {
                    float a = lr.randf() * 6.2831853f;
                    float r = 9.0f + lr.randf() * 5.0f;
                    int cx = (int)std::floor(anchor.x + std::cos(a) * r);
                    int cy = (int)std::floor(anchor.y + std::sin(a) * r);
                    if (map.at(cx, cy) == tile::FLOOR && !is_visible(cx, cy)) { at = {cx + 0.5f, cy + 0.5f}; break; }
                }
                if (at.x < 0.0f) continue;
                spawn_minion(pool[(size_t)lr.below((int)pool.size())], at.x, at.y);
                if (!enemies.empty()) {
                    Enemy& e = enemies.back();
                    e.hd = true; e.chase = true; e.hunt_t = 30.0f;
                    e.max_hp = std::max(1, (int)((float)e.max_hp * 1.3f)); e.hp = e.max_hp;
                    event.left++;
                }
            }
            spawn_float(anchor.x, anchor.y - 1.0f, "HORDE WAVE " + std::to_string(event.wave), 3);
            log_line = "The horde, wave " + std::to_string(event.wave) + " of 3";
        } else if (event.wave >= 3 && event.left <= 0 && !event.done) {
            event.done = true;
            for_each_hero_pid([&](int pid) {
                if (!hero.alive) return;
                Item chest{}; chest.k = 'C'; chest.x = hero.x + 0.6f; chest.y = hero.y; chest.v = 20 + floor_num * 6; chest.sec = true;
                chest.owner_pid = pid;
                items.push_back(chest);
                stat_add("horde", 1);
            });
            log_line = "The horde is broken. A chest for every hero";
        }
    } else if (event.k == "merchant") {
        if (!event.has_offer) {
            bool near_m = hero.alive && std::hypot(hero.x - event.x, hero.y - event.y) < 4.0f;
            if (!near_m) {
                for (const PartyHero& ph : party)
                    if (ph.alive && std::hypot(ph.x - event.x, ph.y - event.y) < 4.0f) { near_m = true; break; }
            }
            if (near_m) {
                event.has_offer = true;
                float roll = rng.randf();
                int r_idx = (roll < 0.10f) ? 5 : (roll < 0.45f ? 4 : 3);
                event.offer_gear = make_item(rng.below(SLOT_N), r_idx);
                event.offer_price = std::max(10, (int)std::lround((float)items::sell_value(event.offer_gear) * 5.0f + (float)floor_num * 25.0f));
            }
        }
    }
}

void World::event_on_kill(const Enemy& e) {
    if (e.hd && event.k == "horde") {
        event.left = std::max(0, event.left - 1);
        hero.gold += 2 + floor_num;
    }
}

bool World::use_ghost_merchant() {
    if (event.k != "merchant" || std::hypot(hero.x - event.x, hero.y - event.y) > 1.8f) return false;
    if (!event.has_offer) {
        event.has_offer = true;
        float roll = rng.randf();
        int r_idx = (roll < 0.10f) ? 5 : (roll < 0.45f ? 4 : 3);
        event.offer_gear = make_item(rng.below(SLOT_N), r_idx);
        event.offer_price = std::max(10, (int)std::lround((float)items::sell_value(event.offer_gear) * 5.0f + (float)floor_num * 25.0f));
    }
    uint32_t bit = 1u << ((uint32_t)(std::max(1, active_pid) - 1) & 31u);
    if ((event.offer_mask & bit) != 0 || (active_pid == 1 && event.offer_sold)) {
        log_line = "The Ghost Merchant has nothing more for you";
        return true;
    }
    if (hero.gold < event.offer_price) {
        spawn_float(hero.x, hero.y - 0.6f, "NEED " + std::to_string(event.offer_price) + "G", 3);
        log_line = "Not enough gold, " + std::to_string(event.offer_price) + "G needed";
        return true;
    }
    hero.gold -= event.offer_price;
    event.offer_mask |= bit;
    if (active_pid == 1) event.offer_sold = true;
    if (!give_gear(event.offer_gear)) {
        Item drop{}; drop.k = 'G'; drop.x = hero.x; drop.y = hero.y; drop.gear = event.offer_gear; drop.owner_pid = active_pid;
        items.push_back(drop);
    }
    stat_add("ghost", 1);
    log_line = "Bought " + event.offer_gear.name;
    return true;
}

// ---------- Secret Vaults & Secret Shrine (world.gd _place_secrets) ----------

void World::place_secrets() {
    if (is_safe || floor_num < 2 || rooms.empty()) return;
    Rng lr(map_seed * 41 + (uint64_t)floor_num * 15485863);
    int want = std::min(12, 1 + floor_num / 25);
    if (floor_num < 25 && lr.randf() < 0.35f) return;
    bool shrine_placed = false;
    const V2i dirs[4] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
    for (int tries = 0; tries < want * 40 && want > 0; tries++) {
        const Rect& r = rooms[(size_t)lr.below((int)rooms.size())];
        V2i dir = dirs[lr.below(4)];
        V2i q{lr.range(r.x, r.ex() - 1), lr.range(r.y, r.ey() - 1)};
        int steps = 0;
        while (map.inside(q.x, q.y) && map.at(q.x, q.y) != tile::WALL && steps++ < 40) { q.x += dir.x; q.y += dir.y; }
        if (!map.inside(q.x, q.y) || map.at(q.x, q.y) != tile::WALL) continue;
        V2i door = q;
        V2i front{door.x - dir.x, door.y - dir.y};
        if (map.at(front.x, front.y) != tile::FLOOR) continue;
        Rect vault{door.x + dir.x * 2 - 1, door.y + dir.y * 2 - 1, 3, 3};
        Rect area = vault.grow(1);
        if (area.x < 1 || area.y < 1 || area.ex() > map.w - 1 || area.ey() > map.h - 1) continue;
        bool solid = true;
        for (int y = area.y; y < area.ey() && solid; y++)
            for (int x = area.x; x < area.ex(); x++)
                if (map.at(x, y) != tile::WALL) { solid = false; break; }
        if (!solid) continue;
        carve_room(vault);
        map.set(door.x, door.y, tile::SECRET);
        V2i c = vault.center();
        int nchests = 1 + (lr.randf() < 0.5f ? 1 : 0);
        for (int k = 0; k < nchests; k++) {
            Item ch{}; ch.k = 'C'; ch.x = c.x + 0.5f + (float)k; ch.y = c.y + 0.5f; ch.v = 20 + floor_num * 6; ch.sec = true;
            items.push_back(ch);
        }
        Item pot{}; pot.k = '!'; pot.x = c.x - 0.5f; pot.y = c.y + 0.5f; pot.v = 8; pot.sec = true;
        items.push_back(pot);
        if (floor_num >= 50 && !shrine_placed) {
            shrine_placed = true;
            Item sh{}; sh.k = 'B'; sh.x = c.x + 0.5f; sh.y = c.y - 0.5f; sh.sec = true;
            items.push_back(sh);
        }
        want--;
    }
}

// ---------- Trial Altar (world.gd _tick_trial) ----------

void World::place_trial() {
    trial = TrialAltar{};
    if (is_safe || floor_num < 4 || is_boss_floor(floor_num) || rooms.size() < 3) return;
    Rng lr(map_seed * 4099 + (uint64_t)floor_num * 8191);
    if (lr.randf() >= 0.20f) return;
    const Rect& r = rooms[(size_t)lr.range(1, (int)rooms.size() - 2)];
    V2i c = r.center();
    if (c == stairs || map.at(c.x, c.y) != tile::FLOOR) return;
    trial.present = true;
    trial.x = c.x + 0.5f;
    trial.y = c.y + 0.5f;
}

int World::trial_waves() const {
    if (floor_num < 30) return 3;
    if (floor_num <= 50) return 5;
    if (floor_num <= 100) return (int)lerpf(5.0f, 20.0f, (float)(floor_num - 50) / 50.0f);
    if (floor_num <= 200) return (int)lerpf(20.0f, 30.0f, (float)(floor_num - 100) / 100.0f);
    return std::min(50, 30 + (floor_num - 200) / 25);
}

void World::tick_trial() {
    if (!trial.present || !any_hero_alive()) return;
    auto start_wave = [&](int n) {
        trial.wave = n;
        int waves = trial_waves();
        auto pool = enemy_pool();
        int top = (waves <= 5) ? 6 : 8 + std::min(4, floor_num / 100);
        int count = (waves > 3) ? (int)lerpf(waves <= 5 ? 4.0f : 6.0f, (float)top, (float)n / (float)waves)
                                : (n + 1 + floor_num / 15);
        count = std::min(top, std::max(1, count));
        float grow = (waves > 3) ? (float)(n - 1) * 0.02f : 0.0f;
        for (int i = 0; i < count; i++) {
            char k = pool[(size_t)rng.below((int)pool.size())];
            if (floor_num > 60 && !cursed_stretch() && rng.randf() < deep_share(floor_num)) k = deep_pick(floor_num);
            spawn_minion(k, trial.x, trial.y);
            if (!enemies.empty()) {
                Enemy& e = enemies.back();
                e.trial_e = true; e.chase = true; e.hunt_t = HUNT_T;
                float life = 1.0f + grow;
                e.atk = std::max(1, (int)std::lround((float)e.atk * (1.0f + grow * 0.6f)));
                if (i == 0 && (n == waves || (waves > 3 && n % 5 == 0))) {
                    e.elite = true;
                    elites_on_spawn(e);
                    e.name = "Champion " + e.name;
                    life *= (waves == 3) ? 2.0f : (n == waves ? 6.0f : 3.0f);
                }
                e.max_hp = std::max(1, (int)((float)e.max_hp * life));
                e.hp = e.max_hp;
            }
        }
        trial.left = count;
        spawn_float(trial.x, trial.y - 0.6f, "WAVE " + std::to_string(n) + "/" + std::to_string(waves), 3);
        log_line = "Trial wave " + std::to_string(n) + " of " + std::to_string(waves);
    };

    if (trial.wave == 0) {
        bool on = hero.alive && std::hypot(hero.x - trial.x, hero.y - trial.y) < 0.6f;
        if (!on) {
            for (const PartyHero& ph : party)
                if (ph.alive && std::hypot(ph.x - trial.x, ph.y - trial.y) < 0.6f) { on = true; break; }
        }
        trial.chg = on ? std::min(1.5f, trial.chg + TICK_DT) : 0.0f;
        if (trial.chg >= 1.5f) start_wave(1);
        return;
    }
    int left = 0;
    for (Enemy& e : enemies) {
        if (!e.trial_e || e.hp <= 0) continue;
        left++;
        if (e.hunt_t <= 0.0f) { e.chase = true; e.hunt_t = HUNT_T; }
    }
    trial.left = left;
    if (left > 0) return;
    int waves = trial_waves();
    if (trial.wave >= waves) { finish_trial(); return; }
    if (trial.wave % 5 == 0) {
        for_each_hero_pid([&](int) { if (hero.alive) heal_hero((int)((float)hero.max_hp * 0.25f)); });
    }
    start_wave(trial.wave + 1);
}

void World::finish_trial() {
    float tx = trial.x, ty = trial.y;
    trial = TrialAltar{};
    int waves = trial_waves();
    int prizes = std::max(1, waves / 4);
    int gold = (20 + floor_num * 6) * waves / 3;
    spawn_float(tx, ty - 0.6f, "TRIAL WON", 4);
    for_each_hero_pid([&](int) {
        if (!hero.alive) return;
        stat_add("trial", 1);
        hero.gold += gold;
        hero.hp = std::min(hero.max_hp, hero.hp + (int)((float)hero.max_hp * 0.4f));
        for (int i = 0; i < prizes; i++) roll_gear_drop(Source::Prize, {hero.x, hero.y});
    });
    log_line = "Trial complete. " + std::to_string(prizes) + (prizes == 1 ? " prize" : " prizes");
}
