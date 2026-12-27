// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Gear on the hero: rolling pieces, drops, equipping and what worn gear adds.
// port of world.gd make_item, _roll_mod, _pick_slot, title_item, _try_gear_drop, _roll_gear_drop,
// _give_gear, gear_plan, bag_room, _stow, gear_stat, gear_mod. Not yet: sockets, aspects, sets,
// staff spells, resistances, gems, locks (see PROGRESS.md).
#include <algorithm>
#include <cmath>
#include "arms.h"
#include "world.h"

constexpr float OPEN_FIND = 0.25f;   // a fourth of the finds look past the class's own gear
constexpr int BAG_START = 10, BAG_MAX = 50;

std::string World::weapon_type() const {
    const Gear& w = hero.gear[WEAPON];
    if (!w.kind.empty()) return w.kind;
    return std::string(items::class_weapons(hero.cls)[0]);
}

int World::gear_stat(std::string_view stat) const {
    int total = 0;
    for (int s = 0; s < SLOT_N; s++) {
        const Gear& g = hero.gear[(size_t)s];
        if (g.empty()) continue;
        if ((s == WEAPON && stat == "atk") || items::stat_of(g.kind) == stat) total += g.v;
    }
    return (int)std::lround((float)total * curse_gear_mult());
}

int World::gear_mod(int mod) const {
    int total = 0;
    for (const Gear& g : hero.gear) total += g.mods[(size_t)mod];
    if (mod >= 0 && mod < MOD_N) total += gear_extra_mod(std::string(MOD_KEYS[mod]));
    return (int)std::lround((float)total * curse_gear_mult());
}

// port: crit of the attack in world.gd tick (no Hood power or attributes yet)
float World::eff_crit() const {
    if (curse_no_crit()) return 0.0f;
    const WeaponDef* wd = weapon_def(weapon_type());
    return std::min(0.85f, hero.crit + gear_stat("crit") * 0.015f + (wd ? wd->crit : 0.0f) + (gear_mod(M_CRIT) + gpow("Hood") + attr_val(AT_CRIT)) / 100.0f);
}

static bool worth_keeping(const Gear& g) {
    if (g.v > 0) return true;
    for (int m : g.mods) if (m != 0) return true;
    return false;
}

Gear World::default_gear(int slot) const {
    Gear g;
    g.slot = slot;
    if (slot == WEAPON) { g.kind = std::string(items::class_weapons(hero.cls)[0]); g.name = "Rusty " + g.kind; }
    else if (slot == ARMOR) { g.name = "Cloth Tunic"; }
    else if (slot == RING) { g.name = "Iron Band"; }
    return g;
}

static int pick_slot(Rng& rng) {
    int total = 0;
    for (int s = 0; s < SLOT_N; s++) total += items::slot_weight(s);
    int roll = rng.below(total);
    for (int s = 0; s < SLOT_N; s++) {
        roll -= items::slot_weight(s);
        if (roll < 0) return s;
    }
    return WEAPON;
}

Gear World::make_item(int slot, int tier, std::string kind) {
    if (kind.empty()) {
        std::vector<std::string_view> pool = slot == WEAPON ? items::class_weapons(hero.cls) : items::kinds_for(slot, hero.cls);
        if ((slot == WEAPON || slot == ARMOR || slot == HEAD) && rng.randf() < OPEN_FIND) pool = items::open_kinds(slot);
        if (pool.empty()) pool = items::kinds_for(slot, "");
        kind = std::string(pool[(size_t)rng.below((int)pool.size())]);
    }
    Gear g;
    g.slot = slot;
    g.kind = kind;
    g.tier = tier;
    g.v = std::max(1, (int)std::lround(items::base_value(floor_num, tier) * items::slot_scale(slot)));
    for (int m = 0; m < MOD_COUNT[tier]; m++) { // port: _roll_mod
        int mk = rng.below(MOD_N);
        int mv = rng.range(3, 6) + tier * 2 + floor_num / 15;
        if (mk == M_THORNS) mv = 1 + tier + floor_num / 8;
        g.mods[(size_t)mk] += mv;
    }
    g.name = std::string(items::base_name(kind, tier));
    g.so = gem_roll_sockets(tier, rng);
    g.asp = asp_roll(tier, rng);
    if (const AspectDef* ad = asp_def(g.asp)) g.name = std::string(ad->prefix) + " " + g.name;
    g.set_k = set_roll(tier, floor_num, rng);
    if (const SetDef* sd = set_def(g.set_k)) g.name = std::string(sd->part) + " " + g.name;
    foe_roll_res(rng, g);
    magic_imbue_staff(rng, g);
    return g;
}

bool World::try_gear_drop(Source src, V2 at) {
    bool early_src = (src == Source::Enemy || src == Source::Elite || src == Source::Chest) && mode != "DAILY";
    float early = early_src ? early_loot(floor_num) : 1.0f;
    float ev_m = (event.k == "moon") ? 2.0f : 1.0f;
    float chance = items::drop_chance(src, mutator == "Cursed", biome_idx() == HELL_BIOME, biome_idx() == VOID_BIOME) * early *
                   (1.0f + et.drop / 100.0f) * ev_m * pylon_drop_mult() * pact_drop_mult() * curse_drop_mult() * mut_drop_mult();
    if (rng.randf() >= chance) return false;
    roll_gear_drop(src, at);
    return true;
}

void World::roll_gear_drop(Source src, V2 at) {
    float luck = 1.0f + (et.luck + (float)gear_extra_mod("luck") + curse_luck() + mut_luck()) / 100.0f;
    int tier = items::pick(items::odds(src, floor_num, luck, mutator == "Cursed", biome_idx() == HELL_BIOME, biome_idx() == VOID_BIOME), rng.randf());
    int slot = pick_slot(rng);
    Gear g = make_item(slot, tier);
    if (tier >= 4) {
        log_line = "Found " + g.name + ", " + std::string(RARITIES[tier]);
        spawn_float(at.x, at.y - 0.9f, std::string(RARITIES[tier]), 1);
    }
    Item it;
    it.k = 'G';
    it.x = at.x;
    it.y = at.y;
    it.gear = g;
    it.owner_pid = active_pid;
    items.push_back(it);
}

bool World::gear_has_gems(const Gear& g) {
    for (const std::string& s : g.so)
        if (!s.empty()) return true;
    return false;
}

float World::keep_score(const Gear& g) const {
    return items::can_use(g.kind, hero.cls) ? items::score(g) : -1.0f;
}

// Weakest unlocked, ungemmed piece in the bag (-1 if every piece is protected or bag is empty)
int World::worst_bag_idx() const {
    int wi = -1;
    float lo = 1e30f;
    for (size_t i = 0; i < hero.inv.size(); i++) {
        const Gear& q = hero.inv[i];
        if (q.lk || gear_has_gems(q)) continue;
        float k = keep_score(q);
        if (k < lo) { lo = k; wi = (int)i; }
    }
    return wi;
}

bool World::beats_worst(const Gear& g) const {
    if (!items::can_use(g.kind, hero.cls)) return false;
    if (hero.inv.empty()) return true;
    int wi = worst_bag_idx();
    return wi >= 0 && keep_score(g) > keep_score(hero.inv[(size_t)wi]);
}

// port: where a piece fits ("bag", "swap", "sell", or "" when it does not)
std::string World::bag_room(const Gear& g, bool taken_off) const {
    if ((int)hero.inv.size() < std::clamp(hero.bag, BAG_START, BAG_MAX)) return "bag";
    if (hero.swap_worst) {
        int wi = worst_bag_idx();
        if (wi >= 0 && keep_score(g) > keep_score(hero.inv[(size_t)wi])) return "swap";
        if (taken_off) return "sell";
    }
    if (hero.sell_full) return "sell";
    return "";
}

// port: gear_plan. Says whether the piece goes on and where the leftover goes ("" = no room)
void World::gear_plan(const Gear& g, bool& equip, std::string& room) const {
    const Gear& cur = hero.gear[(size_t)g.slot];
    std::vector<std::string_view> mine_w = items::class_weapons(hero.cls);
    bool same_type = g.slot != WEAPON || g.kind == weapon_type() ||
                     (cur.v == 0 && std::find(mine_w.begin(), mine_w.end(), g.kind) != mine_w.end());
    bool mine = items::can_use(g.kind, hero.cls);
    bool keeps_set = cur.set_k.empty() || g.set_k == cur.set_k || set_worn(cur.set_k) < 2;
    equip = hero.auto_equip && mine && same_type && keeps_set && !cur.lk && !gear_has_gems(cur) &&
            items::score(g) > items::score(cur);
    room = equip ? (worth_keeping(cur) ? bag_room(cur, true) : "bag") : bag_room(g, false);
}

bool World::gear_fits(const Gear& g) const {
    bool equip;
    std::string room;
    gear_plan(g, equip, room);
    return !room.empty();
}

bool World::give_gear(const Gear& g) {
    Gear& cur = hero.gear[(size_t)g.slot];
    bool equip;
    std::string room;
    gear_plan(g, equip, room);
    if (room.empty()) {
        if (time_s - hero.bag_full_t >= 1.5f || time_s < hero.bag_full_t) {
            hero.bag_full_t = time_s;
            spawn_float(hero.x, hero.y - 0.6f, "BAG FULL", 3);
            log_line = "Bag full — enable Sell when full or Swap the worst in Inventory";
        }
        return false;
    }
    learn_set(g);
    stat_max("best_r", g.tier);
    Gear stow = g;
    if (equip) {
        stow = cur;
        cur = g;
        spawn_float(hero.x, hero.y - 0.5f, "EQUIPPED", 1);
        if (!worth_keeping(stow)) return true; // the starter rags are thrown away
    }
    // port: _stow
    if (room == "bag") {
        hero.inv.push_back(stow);
        spawn_float(hero.x, hero.y - 0.5f, stow.name, 2);
    } else if (room == "swap") {
        int wi = worst_bag_idx();
        if (wi >= 0 && (size_t)wi < hero.inv.size()) {
            Gear old = hero.inv[(size_t)wi];
            int gold = items::sell_value(old);
            hero.gold += gold;
            hero.inv[(size_t)wi] = stow;
            spawn_float(hero.x, hero.y - 0.5f, stow.name, 2);
            spawn_float(hero.x, hero.y - 1.0f, "SWAP +" + std::to_string(gold) + "G", 4);
            log_line = "Swapped " + old.name + " (+" + std::to_string(gold) + "G) for " + stow.name;
        } else {
            int gold = items::sell_value(stow);
            hero.gold += gold;
            spawn_float(hero.x, hero.y - 0.5f, "BAG FULL +" + std::to_string(gold) + "G", 4);
        }
    } else {
        int gold = items::sell_value(stow);
        hero.gold += gold;
        spawn_float(hero.x, hero.y - 0.5f, "BAG FULL +" + std::to_string(gold) + "G", 4);
    }
    return true;
}
