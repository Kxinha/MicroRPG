// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Bat Familiar pet (port of loot.gd): perch in sanctuary F10+, flies over walls to fetch loot,
// and rescues Legendary+ gear left on the floor when taking the stairs. No Raylib here.
#include "world.h"

#include <algorithm>
#include <cmath>

namespace {
constexpr int PET_FROM = 10;
constexpr int PET_BASE = 6000;
constexpr int PET_SQ = 30;
constexpr float PET_R = 9.0f;
constexpr float PET_SPD = 7.5f;
constexpr int PET_RESCUE = 4; // Legendary+
} // namespace

int World::pet_cost() const {
    return PET_BASE + PET_SQ * floor_num * floor_num;
}

void World::place_pet_perch() {
    if (!is_safe || floor_num < PET_FROM) return;
    bool all_have = hero.has_pet;
    if (all_have) {
        for (const PartyHero& ph : party)
            if (!ph.full_init || !ph.full.has_pet) { all_have = false; break; }
    }
    if (all_have) return;
    int cx = sanct_cx() + 6;
    int cy = map.h / 2;
    for (int d = 0; d < 5; d++) {
        V2i cand[3] = {{cx + d, cy}, {cx, cy + d}, {cx, cy - d}};
        for (V2i c : cand) {
            if (map.at(c.x, c.y) != tile::FLOOR) continue;
            if (std::hypot((c.x + 0.5f) - (stairs.x + 0.5f), (c.y + 0.5f) - (stairs.y + 0.5f)) > 1.5f) {
                Item it{};
                it.k = 'T';
                it.x = c.x + 0.5f;
                it.y = c.y + 0.5f;
                items.push_back(it);
                return;
            }
        }
    }
}

const Item* World::pet_perch_near() const {
    for (const Item& it : items)
        if (it.k == 'T' && std::hypot(it.x - hero.x, it.y - hero.y) < 1.4f) return &it;
    return nullptr;
}

bool World::buy_pet() {
    for (size_t i = 0; i < items.size(); i++) {
        if (items[i].k != 'T' || std::hypot(items[i].x - hero.x, items[i].y - hero.y) >= 1.4f) continue;
        if (hero.has_pet) return true;
        int c = pet_cost();
        if (hero.gold < c) {
            spawn_float(hero.x, hero.y - 0.6f, "NEED " + std::to_string(c) + "G", 3);
            log_line = "Not enough gold, " + std::to_string(c) + "G needed";
            return true;
        }
        hero.gold -= c;
        hero.has_pet = true;
        hero.pet_x = hero.x - 0.7f;
        hero.pet_y = hero.y - 0.7f;
        bool all_have = true;
        for_each_hero_pid([&](int) { if (!hero.has_pet) all_have = false; });
        if (all_have) items.erase(items.begin() + (ptrdiff_t)i);
        stat_add("pets", 1);
        spawn_float(hero.x, hero.y - 0.8f, "BAT FAMILIAR!", 1);
        log_line = "The Bat Familiar follows you now";
        return true;
    }
    return false;
}

void World::tick_pet() {
    if (!hero.has_pet || (!is_safe && curse_has("betrayal"))) return;
    V2 at{hero.pet_x, hero.pet_y};
    V2 home{hero.x - 0.75f + std::cos(time_s * 1.7f) * 0.18f, hero.y - 0.85f + std::sin(time_s * 2.3f) * 0.18f};
    V2 goal = home;

    if (hero.pet_has_carry) {
        goal = {hero.x, hero.y};
        if (V2{hero.x - at.x, hero.y - at.y}.len() < 0.7f) {
            if (hero.pet_carry_gold > 0) {
                hero.gold += hero.pet_carry_gold;
                spawn_float(hero.x, hero.y, "+" + std::to_string(hero.pet_carry_gold) + "G", 4);
                stat_add("pet", 1);
            } else if (!hero.pet_carry_gear.empty()) {
                if (give_gear(hero.pet_carry_gear)) stat_add("pet", 1);
                else {
                    Item back{}; back.k = 'G'; back.x = hero.x; back.y = hero.y; back.gear = hero.pet_carry_gear;
                    back.owner_pid = active_pid;
                    items.push_back(back);
                }
            }
            hero.pet_has_carry = false;
            hero.pet_carry_gold = 0;
            hero.pet_carry_gear = Gear{};
        }
    } else if (hero.alive) {
        int best = -1;
        float bd = PET_R;
        for (size_t i = 0; i < items.size(); i++) {
            const Item& it = items[i];
            if (it.k != '$' && it.k != 'G') continue;
            if (it.gift_pid > 0) continue; // never snatch a player's dropped gift
            if (it.owner_pid > 0 && it.owner_pid != active_pid) continue;
            if (it.owner_pid == 0 && item_taken(it, active_pid)) continue;
            if (it.k == 'G' && !gear_fits(it.gear)) continue;
            float d = std::hypot(it.x - hero.x, it.y - hero.y);
            if (d < bd) { bd = d; best = (int)i; }
        }
        if (best >= 0) {
            Item& it = items[(size_t)best];
            goal = {it.x, it.y};
            if (V2{goal.x - at.x, goal.y - at.y}.len() < 0.35f) {
                hero.pet_has_carry = true;
                if (it.k == '$') { hero.pet_carry_gold = it.v; hero.pet_carry_gear = Gear{}; }
                else { hero.pet_carry_gold = 0; hero.pet_carry_gear = it.gear; }
                if (it.owner_pid > 0) {
                    items.erase(items.begin() + (ptrdiff_t)best);
                } else {
                    mark_item_taken(it, active_pid);
                    if (all_party_took(it)) items.erase(items.begin() + (ptrdiff_t)best);
                }
            }
        }
    }

    float step = PET_SPD * TICK_DT * (hero.pet_has_carry ? 1.6f : 1.0f);
    V2 to{goal.x - at.x, goal.y - at.y};
    float len = to.len();
    if (len > 12.0f || len <= step) at = goal;
    else at = {at.x + to.x / len * step, at.y + to.y / len * step};
    hero.pet_x = at.x;
    hero.pet_y = at.y;
}

void World::pet_rescue_floor() {
    if (!hero.has_pet || !hero.alive) return;
    if (hero.pet_has_carry) {
        if (hero.pet_carry_gold > 0) hero.gold += hero.pet_carry_gold;
        else if (!hero.pet_carry_gear.empty()) give_gear(hero.pet_carry_gear);
        hero.pet_has_carry = false;
        hero.pet_carry_gold = 0;
        hero.pet_carry_gear = Gear{};
    }
    for (Item& it : items) {
        if (it.k != 'G' || it.gift_pid > 0 || it.gear.tier < PET_RESCUE) continue;
        if (it.owner_pid > 0 && it.owner_pid != active_pid) continue;
        if (it.owner_pid == 0 && item_taken(it, active_pid)) continue;
        if (give_gear(it.gear)) {
            stat_add("pet", 1);
            if (it.owner_pid == 0) mark_item_taken(it, active_pid);
        }
    }
}
