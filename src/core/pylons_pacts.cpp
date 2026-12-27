// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Pylons (pylons.gd) and Altars of Pact (pacts.gd). No Raylib here.
#include "world.h"

#include <algorithm>
#include <cmath>

namespace {
constexpr float PYLON_TIME = 30.0f;
constexpr float PYLON_ZAP_EVERY = 0.7f;
constexpr float PYLON_ZAP_R = 5.0f;
const char* PYLON_KINDS[5] = {"power", "fortune", "aegis", "conduit", "arcane"};

const char* pylon_name(const std::string& k) {
    if (k == "power")   return "Pylon of Power";
    if (k == "fortune") return "Pylon of Fortune";
    if (k == "aegis")   return "Pylon of the Aegis";
    if (k == "conduit") return "Conduit Pylon";
    if (k == "arcane")  return "Arcane Pylon";
    return "Pylon";
}
const char* pylon_info(const std::string& k) {
    if (k == "power")   return "+50% damage";
    if (k == "fortune") return "double drops, +100% gold";
    if (k == "aegis")   return "40% less damage taken";
    if (k == "conduit") return "lightning strikes the foes around you";
    if (k == "arcane")  return "skills and spells cost nothing";
    return "";
}

const char* PACT_KINDS[5] = {"blood", "flesh", "swarm", "glass", "greed"};
const char* PACT_AFFIXES[11] = {"Vampiric", "Swift", "Armored", "Berserk", "Arcane", "Relentless", "Molten", "Frozen", "Teleporter", "Splitter", "Shielded"};

const char* pact_name(const std::string& k) {
    if (k == "blood") return "Pact of Blood";
    if (k == "flesh") return "Pact of Flesh";
    if (k == "swarm") return "Pact of the Swarm";
    if (k == "glass") return "Pact of Glass";
    if (k == "greed") return "Pact of Greed";
    return "Pact";
}
} // namespace

// ---------- Pylons (pylons.gd) ----------

std::string World::pylon_active() const {
    return hero.pyl_t > 0.0f ? hero.pyl : std::string();
}
float World::pylon_dmg_bonus() const { return pylon_active() == "power" ? 0.5f : 0.0f; }
float World::pylon_drop_mult() const { return pylon_active() == "fortune" ? 2.0f : 1.0f; }
float World::pylon_gold_mult() const { return pylon_active() == "fortune" ? 2.0f : 1.0f; }
float World::pylon_guard() const     { return pylon_active() == "aegis" ? 0.4f : 0.0f; }
bool World::pylon_free_cast() const  { return pylon_active() == "arcane"; }

void World::place_pylons() {
    if (floor_num < 3 || is_safe || (mode == "DAILY" && floor_num < 5) || rooms.size() < 3) return;
    Rng lr(map_seed * 9341 + (uint64_t)floor_num * 577);
    float ch = 0.30f + std::min(0.25f, (float)floor_num / 400.0f);
    int n = (lr.randf() < ch) ? 1 : 0;
    if (floor_num >= 100 && lr.randf() < 0.35f) n++;
    if (n <= 0) return;

    Rng pr(map_seed * 7919 + (uint64_t)floor_num * 313);
    for (int i = 0; i < n; i++) {
        for (int tries = 0; tries < 30; tries++) {
            const Rect& r = rooms[(size_t)pr.range(1, (int)rooms.size() - 1)];
            if (r.w < 3 || r.h < 3) continue;
            int cx = pr.range(r.x + 1, r.ex() - 2);
            int cy = pr.range(r.y + 1, r.ey() - 2);
            if (map.at(cx, cy) != tile::FLOOR) continue;
            if (std::hypot((cx + 0.5f) - (stairs.x + 0.5f), (cy + 0.5f) - (stairs.y + 0.5f)) < 1.5f) continue;
            if (std::hypot((float)(cx - spawn.x), (float)(cy - spawn.y)) < 6.0f) continue;
            bool busy = false;
            for (const Item& it : items) if ((int)it.x == cx && (int)it.y == cy) { busy = true; break; }
            if (busy) continue;
            Item it{};
            it.k = 'Y';
            it.mk = PYLON_KINDS[pr.below(5)];
            it.x = cx + 0.5f;
            it.y = cy + 0.5f;
            items.push_back(it);
            break;
        }
    }
}

void World::activate_pylon(const Item& it) {
    std::string k = it.mk.empty() ? "power" : it.mk;
    std::string up = pylon_name(k);
    for (char& ch : up) if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 32);
    for_each_hero_pid([&](int) {
        if (!hero.alive) return;
        hero.pyl = k;
        hero.pyl_t = PYLON_TIME;
        hero.zap_t = 0.0f;
        spawn_float(hero.x, hero.y - 1.0f, up, 4);
    });
    stat_add("pylons", 1);
    log_line = std::string(pylon_name(k)) + ". " + pylon_info(k) + " for 30 s";
}

void World::tick_pylons() {
    if (hero.pyl_t <= 0.0f) return;
    hero.pyl_t = std::max(0.0f, hero.pyl_t - TICK_DT);
    if (hero.pyl != "conduit" || !hero.alive) return;
    hero.zap_t += TICK_DT;
    if (hero.zap_t < PYLON_ZAP_EVERY) return;
    hero.zap_t = 0.0f;
    int left = 3;
    int hurt = std::max(1, (int)((float)hero.atk * 0.8f + (float)gear_stat("atk") * 0.8f));
    for (Enemy& e : enemies) {
        if (left <= 0) break;
        if (e.hp <= 0 || std::hypot(e.x - hero.x, e.y - hero.y) > PYLON_ZAP_R || !has_los(hero.x, hero.y, e.x, e.y)) continue;
        left--;
        int h = e.boss ? std::max(1, hurt / 2) : hurt;
        e.hp -= h;
        e.flash = 0.14f;
        slashes.push_back({e.x, e.y, 0.5f, 0.25f, true});
        spawn_float(e.x, e.y, "-" + std::to_string(h), 1);
    }
    sweep_dead();
}

// ---------- Altars of Pact (pacts.gd) ----------

float World::pact_drop_mult() const { return pact == "blood" ? 2.0f : 1.0f; }
float World::pact_gold_mult() const { return pact == "greed" ? 2.5f : (pact == "flesh" ? 1.5f : 1.0f); }
float World::pact_xp_mult() const   { return pact == "flesh" ? 2.0f : 1.0f; }
float World::pact_hurt_mult() const { return pact == "glass" ? 0.5f : 0.0f; }
bool World::pact_no_potions() const { return pact == "greed"; }

void World::place_pact() {
    if (floor_num < 8 || is_safe || mode == "DAILY" || rooms.size() < 3) return;
    Rng lr(map_seed * 6007 + (uint64_t)floor_num * 991);
    if (lr.randf() >= 0.22f) return;
    const char* k = PACT_KINDS[lr.below(5)];
    for (int tries = 0; tries < 40; tries++) {
        const Rect& r = rooms[(size_t)lr.range(1, (int)rooms.size() - 1)];
        if (r.w < 3 || r.h < 3) continue;
        int cx = lr.range(r.x + 1, r.ex() - 2);
        int cy = lr.range(r.y + 1, r.ey() - 2);
        if (map.at(cx, cy) != tile::FLOOR) continue;
        if (std::hypot((cx + 0.5f) - (stairs.x + 0.5f), (cy + 0.5f) - (stairs.y + 0.5f)) < 2.0f) continue;
        if (std::hypot((float)(cx - spawn.x), (float)(cy - spawn.y)) < 6.0f) continue;
        bool busy = false;
        for (const Item& it : items) if ((int)it.x == cx && (int)it.y == cy) { busy = true; break; }
        if (busy) continue;
        Item it{};
        it.k = 'A';
        it.mk = k;
        it.x = cx + 0.5f;
        it.y = cy + 0.5f;
        items.push_back(it);
        return;
    }
}

const Item* World::pact_near() const {
    for (const Item& it : items)
        if (it.k == 'A' && std::hypot(it.x - hero.x, it.y - hero.y) < 1.4f) return &it;
    return nullptr;
}

bool World::use_pact() {
    for (size_t i = 0; i < items.size(); i++) {
        if (items[i].k != 'A' || std::hypot(items[i].x - hero.x, items[i].y - hero.y) >= 1.4f) continue;
        if (!pact.empty()) {
            spawn_float(hero.x, hero.y - 0.6f, "ONE PACT PER FLOOR", 3);
            return true;
        }
        std::string k = items[i].mk.empty() ? "blood" : items[i].mk;
        V2i at{(int)items[i].x, (int)items[i].y};
        items.erase(items.begin() + (ptrdiff_t)i);
        pact = k;
        if (k == "blood") {
            for (Enemy& e : enemies) e.atk = std::max(1, (int)std::lround((float)e.atk * 1.6f));
        } else if (k == "flesh") {
            for (Enemy& e : enemies) {
                e.max_hp = std::max(1, (int)((float)e.max_hp * 1.8f));
                e.hp = std::max(1, (int)((float)e.hp * 1.8f));
            }
        } else if (k == "swarm") {
            int n = 3 + std::min(5, floor_num / 40);
            for (int j = 0; j < n; j++) {
                V2i spot = find_free_near(at, j % 4);
                size_t before = enemies.size();
                spawn_enemy(spot, false);
                if (enemies.size() > before) {
                    Enemy& e = enemies.back();
                    if (e.affix.empty()) {
                        e.elite = true;
                        e.affix = PACT_AFFIXES[rng.below(11)];
                        e.name = e.affix + " " + e.name;
                        e.max_hp = std::max(1, (int)((float)e.max_hp * 1.8f));
                        e.hp = e.max_hp;
                        e.atk = std::max(1, (int)std::lround((float)e.atk * 1.35f));
                    }
                    e.pk_drop = true; e.chase = true; e.hunt_t = 20.0f; e.minion = true;
                }
            }
        }
        stat_add("pacts", 1);
        std::string up = pact_name(k);
        for (char& ch : up) if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 32);
        spawn_float(hero.x, hero.y - 1.0f, up, 3);
        log_line = std::string(pact_name(k)) + " sealed";
        return true;
    }
    return false;
}

void World::pact_on_kill(const Enemy& e) {
    if (!e.pk_drop) return;
    for_each_hero_pid([&](int) {
        if (hero.alive) roll_gear_drop(Source::Elite, {e.x, e.y});
    });
}

void World::pact_on_stairs() {
    if (pact == "glass") {
        for_each_hero_pid([&](int pid) {
            if (!hero.alive) return;
            int r = std::min(6, 4 + (rng.randf() < 0.25f ? 1 : 0) + (rng.randf() < 0.05f ? 1 : 0));
            Gear g = make_item(rng.below(SLOT_N), r);
            if (!give_gear(g)) {
                Item drop{}; drop.k = 'G'; drop.x = hero.x; drop.y = hero.y; drop.gear = g; drop.owner_pid = pid;
                items.push_back(drop);
            }
            spawn_float(hero.x, hero.y - 1.0f, "GLASS PACT PAID", 1);
        });
    }
    pact.clear();
}
