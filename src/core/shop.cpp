// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The sanctuary shop and what a hero does with the bag.
// port of world.gd spd_cap, spd_full, shop_cost, buy_upgrade, sell_inv_item, sell_junk,
// equip_inv_item, sort_inv (no Eternal discounts, item locks or ascension yet).
#include <algorithm>
#include <cmath>
#include "world.h"

constexpr int BAG_START = 10, BAG_MAX = 50, BAG_STEP = 5;

static float spd_room(const std::string& cls) {
    if (cls == "Warrior") return 0.25f;
    if (cls == "Paladin") return 0.15f;
    if (cls == "Rogue") return 0.9f;
    if (cls == "Ranger") return 0.7f;
    return 0.35f;
}

float World::spd_cap() const {
    const ClassDef* c = class_def(hero.cls);
    return (c ? c->spd : 3.5f) + spd_room(hero.cls);
}

bool World::spd_full() const { return hero.spd >= spd_cap() - 0.001f; }

int World::shop_cost(int slot) const {
    int bag = std::clamp(hero.bag, BAG_START, BAG_MAX);
    int base = 999;
    switch (slot) {
    case 1: base = 15 + hero.u_atk * 12; break;
    case 2: base = 15 + hero.u_hp * 12; break;
    case 3: base = 20 + hero.u_def * 15; break;
    case 4: if (spd_full() && hero.vis >= 9) return 999999; base = 30 + hero.u_spd * 30; break;
    case 5: base = 10 + floor_num; break;
    case 6: if (bag >= BAG_MAX) return 999999; base = (int)std::ceil(600.0 * std::pow((bag - BAG_START) / BAG_STEP + 1.0, 1.7)); break;
    default: return 999;
    }
    return std::max(1, (int)std::lround((float)base * (1.0f - et.shop / 100.0f)));
}

bool World::buy_upgrade(int slot) {
    if (slot == 7) return ascend();
    if (!is_safe || !hero.alive) return false;
    int cost = shop_cost(slot);
    if (slot < 1 || slot > 6) return false;
    if (hero.gold < cost) { log_line = "Not enough gold, " + std::to_string(cost) + "G needed"; return false; }
    if (slot == 4 && spd_full() && hero.vis >= 9) { log_line = "Boots and torch are at their limit"; return false; }
    if (slot == 6 && hero.bag >= BAG_MAX) { log_line = "The bag is at its largest"; return false; }
    hero.gold -= cost;
    switch (slot) {
    case 1: hero.u_atk++; hero.atk += 2; spawn_float(hero.x, hero.y, "+2 ATK", 2); break;
    case 2: hero.u_hp++; hero.max_hp += 6; armor_life(); hero.hp = hero.max_hp; spawn_float(hero.x, hero.y, "+6 HP", 2); break;
    case 3: hero.u_def++; hero.def += 1; spawn_float(hero.x, hero.y, "+1 DEF", 2); break;
    case 4:
        hero.u_spd++;
        hero.spd = std::min(spd_cap(), hero.spd + 0.1f);
        hero.vis = std::min(9, hero.vis + 1);
        spawn_float(hero.x, hero.y, spd_full() ? "+VIS" : "+SPD +VIS", 2);
        break;
    case 5: hero.pot++; spawn_float(hero.x, hero.y, "+1 POT", 2); break;
    case 6:
        hero.bag = std::clamp(hero.bag, BAG_START, BAG_MAX) + BAG_STEP;
        spawn_float(hero.x, hero.y, "BAG " + std::to_string(hero.bag) + " SLOTS", 2);
        break;
    }
    return true;
}

bool World::ascend() {
    if (!is_safe || floor_num < 100 || mode != "ENDLESS" || !hero.alive) return false;
    hero.asc++;
    hero.atk += 5;
    hero.def += 3;
    hero.max_hp += 20;
    armor_life();
    hero.hp = hero.max_hp;
    floor_num = 1;
    gen_floor();
    log_line = "Ascended to tier " + std::to_string(hero.asc) + ". XP and gold +15% for good";
    return true;
}

int World::sell_inv_item(int idx) {
    if (idx < 0 || idx >= (int)hero.inv.size()) return 0;
    if (hero.inv[(size_t)idx].lk) { log_line = hero.inv[(size_t)idx].name + " is locked"; return 0; }
    int g = items::sell_value(hero.inv[(size_t)idx]);
    hero.inv.erase(hero.inv.begin() + idx);
    hero.gold += g;
    spawn_float(hero.x, hero.y, "+" + std::to_string(g) + "G", 4);
    return g;
}

// Sells every unlocked, ungemmed bag piece below Legendary that is unusable or not better than worn
int World::sell_junk() {
    int total = 0;
    for (int i = (int)hero.inv.size() - 1; i >= 0; i--) {
        const Gear& it = hero.inv[(size_t)i];
        bool junk = !items::can_use(it.kind, hero.cls) || items::score(it) <= items::score(hero.gear[(size_t)it.slot]);
        if (!it.lk && !gear_has_gems(it) && junk && it.tier < 4) {
            total += items::sell_value(it);
            hero.inv.erase(hero.inv.begin() + i);
        }
    }
    hero.gold += total;
    if (total > 0) {
        spawn_float(hero.x, hero.y, "+" + std::to_string(total) + "G", 4);
        log_line = "Junk sold for " + std::to_string(total) + "G";
    }
    return total;
}

bool World::equip_inv_item(int idx) {
    if (idx < 0 || idx >= (int)hero.inv.size()) return false;
    Gear it = hero.inv[(size_t)idx];
    if (!items::can_use(it.kind, hero.cls)) { log_line = "Your class cannot use " + it.name; return false; }
    Gear old = hero.gear[(size_t)it.slot];
    hero.gear[(size_t)it.slot] = it;
    if (old.name == "Empty") hero.inv.erase(hero.inv.begin() + idx); // an empty slot goes nowhere
    else hero.inv[(size_t)idx] = old;
    return true;
}

void World::sort_inv() {
    std::stable_sort(hero.inv.begin(), hero.inv.end(), [](const Gear& a, const Gear& b) { return items::score(a) > items::score(b); });
}

// port: sell_all_inv, every piece of the bag except locked or gemmed pieces
int World::sell_all_inv() {
    int total = 0;
    for (const Gear& it : hero.inv) if (!it.lk && !gear_has_gems(it)) total += items::sell_value(it);
    std::erase_if(hero.inv, [](const Gear& it) { return !it.lk && !gear_has_gems(it); });
    hero.gold += total;
    if (total > 0) {
        spawn_float(hero.x, hero.y, "+" + std::to_string(total) + "G", 4);
        log_line = "Spare gear sold for " + std::to_string(total) + "G";
    }
    return total;
}

// port: unequip_item, a worn piece back to the bag (the weapon always stays in hand)
bool World::unequip_item(int slot) {
    if (slot <= WEAPON || slot >= SLOT_N) return false;
    Gear& it = hero.gear[(size_t)slot];
    if (it.empty() || it.name == "Empty" || (int)hero.inv.size() >= std::clamp(hero.bag, BAG_START, BAG_MAX)) return false;
    hero.inv.push_back(it);
    it = Gear{};
    it.slot = slot;
    return true;
}

// port: lock_item. idx < 100 is the bag, 100 + slot a worn piece
bool World::lock_item(int idx) {
    Gear* it = idx >= 100 ? (idx - 100 < SLOT_N ? &hero.gear[(size_t)(idx - 100)] : nullptr)
                          : (idx >= 0 && idx < (int)hero.inv.size() ? &hero.inv[(size_t)idx] : nullptr);
    if (!it || it->empty() || it->name == "Empty") return false;
    it->lk = !it->lk;
    return true;
}

// port: toggle_auto_equip, toggle_bag_rule
void World::toggle_auto_equip() {
    hero.auto_equip = !hero.auto_equip;
    log_line = std::string("Auto Equip ") + (hero.auto_equip ? "on" : "off");
}
void World::toggle_bag_rule(bool sell) {
    bool& v = sell ? hero.sell_full : hero.swap_worst;
    v = !v;
    log_line = std::string(sell ? "Sell when full" : "Swap the worst") + (v ? " on" : " off");
}
