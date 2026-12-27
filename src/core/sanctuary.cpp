// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Run stats, The Gambler (gamble.gd), and Mercenaries (mercs.gd). No Raylib here.
#include "world.h"
#include "forge.h"

#include <algorithm>
#include <cmath>

namespace {
constexpr int GAMBLE_FROM = 10;
constexpr float GAMBLE_REACH = 1.4f;
constexpr double GAMBLE_GROW = 1.6;
constexpr float GAMBLE_KNOWN_SET = 0.35f;

constexpr int MERC_FROM = 10;
constexpr float MERC_REACH = 1.4f;

struct MercDef {
    const char* key;
    const char* name;
    const char* mk;
    float hp_mult;
    float atk_mult;
    const char* desc;
};

const MercDef MERC_DEFS[3] = {
    {"guard",  "Sellsword Guard", "golem",  4.5f, 0.75f, "Tank. Taunts enemies, stuns in AoE & shields you (-10% dmg)"},
    {"archer", "Hired Archer",    "archer", 2.4f, 1.15f, "Ranged DPS. Rapid piercing arrows from a safe distance"},
    {"imp",    "Bound Imp",       "demon",  3.2f, 1.25f, "Fire bruiser. Roars to peel foes & burns up close or at range"},
};

const MercDef* merc_def_of(const std::string& k) {
    for (const auto& d : MERC_DEFS) if (k == d.key) return &d;
    return nullptr;
}
} // namespace

// ---------- run stats ----------

int World::stat(const std::string& k) const {
    auto it = hero.stats.find(k);
    return it == hero.stats.end() ? 0 : it->second;
}

void World::stat_add(const std::string& k, int n) {
    hero.stats[k] += n;
}

void World::stat_max(const std::string& k, int v) {
    int& cur = hero.stats[k];
    if (v > cur) cur = v;
}

int World::sanct_cx() const {
    return mkt_w + (map.w - mkt_w) / 2;
}

// ---------- The Gambler (gamble.gd) ----------

void World::place_gambler() {
    if (!is_safe || floor_num < GAMBLE_FROM) return;
    int cx = sanct_cx() - 6;
    int cy = map.h / 2;
    for (int d = 0; d < 6; d++) {
        V2i cand[3] = {{cx - d, cy}, {cx, cy + d}, {cx, cy - d}};
        for (V2i c : cand) {
            if (map.at(c.x, c.y) != tile::FLOOR) continue;
            float dx = (c.x + 0.5f) - (stairs.x + 0.5f);
            float dy = (c.y + 0.5f) - (stairs.y + 0.5f);
            if (std::hypot(dx, dy) > 1.5f) {
                Item it{};
                it.k = 'J';
                it.x = c.x + 0.5f;
                it.y = c.y + 0.5f;
                items.push_back(it);
                return;
            }
        }
    }
}

const Item* World::gambler_near() const {
    for (const Item& it : items) {
        if (it.k == 'J' && std::hypot(it.x - hero.x, it.y - hero.y) < GAMBLE_REACH) return &it;
    }
    return nullptr;
}

int World::gambler_cost() const {
    return (int)((150 + floor_num * 30) * std::pow(GAMBLE_GROW, gambles));
}

bool World::use_gambler() {
    const Item* idol = gambler_near();
    if (!idol) return false;
    float ix = idol->x, iy = idol->y;
    int c = gambler_cost();
    if (hero.gold < c) {
        spawn_float(hero.x, hero.y - 0.6f, "NEED " + std::to_string(c) + "G", 3);
        log_line = "Not enough gold, " + std::to_string(c) + "G needed";
        return true;
    }
    hero.gold -= c;
    gambles++;
    float luck = 1.0f + (et.luck + (float)gear_extra_mod("luck")) / 100.0f;
    int r_idx = items::pick(items::odds(Source::Prize, floor_num, luck), rng.randf());
    int sl = rng.below(SLOT_N);
    Gear g = make_item(sl, r_idx);
    if (r_idx >= 3 && !hero.setb.empty() && floor_num >= 15 && g.set_k.empty() &&
        rng.randf() < GAMBLE_KNOWN_SET) {
        g.set_k = hero.setb[(size_t)rng.below((int)hero.setb.size())];
        const SetDef* sd = set_def(g.set_k);
        if (sd) g.name = std::string(sd->name) + " " + g.name;
    }
    stat_add("gamble", 1);
    stat_max("best_r", r_idx);
    if (!give_gear(g)) {
        Item drop{};
        drop.k = 'G';
        drop.x = ix;
        drop.y = iy + 1.0f;
        drop.gear = g;
        drop.owner_pid = active_pid;
        items.push_back(drop);
    }
    std::string rn(RARITIES[r_idx]);
    std::string up = rn;
    for (char& ch : up) if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 32);
    spawn_float(ix, iy - 0.9f, up, r_idx >= 4 ? 1 : 4);
    log_line = "The Gambler pays out, " + g.name + ", " + rn;
    return true;
}

// ---------- Mercenaries (mercs.gd — solo only) ----------

bool World::is_solo() const {
    return !is_multiplayer && party.empty() && party_away.empty();
}

void World::dismiss_mercs_for_party() {
    std::erase_if(items, [](const Item& it) { return it.k == 'H'; });
    size_t before = minions.size();
    std::erase_if(minions, [](const Minion& t) { return t.merc; });
    if (minions.size() != before) log_line = "Mercenaries leave now that allies have joined";
}

std::pair<int, int> World::merc_stats_for(const std::string& key) const {
    const MercDef* d = merc_def_of(key);
    if (!d) d = &MERC_DEFS[0];
    int eff_atk = std::max(hero.atk, hero.atk + gear_stat("atk") + hero.m_atk - 1);
    int mhp = std::max(40, (int)std::lround((float)hero.max_hp * d->hp_mult));
    int dmg = std::max(4, (int)std::lround((float)eff_atk * d->atk_mult));
    return {mhp, dmg};
}

void World::place_mercs() {
    if (!is_safe || floor_num < MERC_FROM || !is_solo()) return;
    int cx = sanct_cx();
    int y = map.h - 4;
    for (int i = 0; i < 3; i++) {
        int x = cx + (i - 1) * 4;
        for (int d = 0; d < 3; d++) {
            int cy = y - d;
            if (map.at(x, cy) != tile::FLOOR) continue;
            float dx = (x + 0.5f) - (stairs.x + 0.5f);
            float dy = (cy + 0.5f) - (stairs.y + 0.5f);
            if (std::hypot(dx, dy) > 1.5f) {
                Item it{};
                it.k = 'H';
                it.mk = MERC_DEFS[i].key;
                it.x = x + 0.5f;
                it.y = cy + 0.5f;
                items.push_back(it);
                break;
            }
        }
    }
}

const Item* World::merc_near() const {
    if (!is_solo()) return nullptr;
    for (const Item& it : items) {
        if (it.k == 'H' && std::hypot(it.x - hero.x, it.y - hero.y) < MERC_REACH) return &it;
    }
    return nullptr;
}

int World::merc_cost() const {
    return 3000 + 22 * floor_num * floor_num;
}

int World::merc_until(int fl) {
    return (fl / 10) * 10 + 9;
}

bool World::use_merc() {
    if (!is_solo()) return false;
    const Item* post = merc_near();
    if (!post) return false;
    const MercDef* d = merc_def_of(post->mk);
    if (!d) return false;
    float px = post->x, py = post->y;
    int c = merc_cost();
    if (hero.gold < c) {
        spawn_float(hero.x, hero.y - 0.6f, "NEED " + std::to_string(c) + "G", 3);
        log_line = "Not enough gold, " + std::to_string(c) + "G needed";
        return true;
    }
    hero.gold -= c;
    int my_opid = active_pid;
    std::erase_if(minions, [&](const Minion& t) { return t.merc && t.owner_pid == my_opid; });
    auto [mhp, dmg] = merc_stats_for(d->key);
    Minion m{};
    m.mk = d->mk;
    m.merc = true;
    m.mn = d->key;
    m.x = px;
    m.y = py - 1.0f;
    m.t = m.life = 99.0f;
    m.cd = 0.3f;
    m.roar = 0.5f;
    m.dmg = dmg;
    m.hp = m.mhp = mhp;
    m.until = merc_until(floor_num);
    m.owner_pid = my_opid;
    minions.push_back(m);
    stat_add("mercs", 1);
    log_line = std::string(d->name) + " hired until floor " + std::to_string(m.until);
    return true;
}

void World::expire_mercs() {
    std::erase_if(minions, [&](const Minion& t) {
        return t.merc && (!is_solo() || floor_num > t.until);
    });
}

void World::refresh_mercs(bool full_heal) {
    for (Minion& t : minions) {
        if (!t.merc) continue;
        const MercDef* d = merc_def_of(t.mn);
        if (!d) continue;
        with_hero_pid(t.owner_pid, [&]() {
            auto [mhp, dmg] = merc_stats_for(d->key);
            float frac = t.mhp > 0 ? std::clamp((float)t.hp / (float)t.mhp, 0.0f, 1.0f) : 1.0f;
            t.mhp = mhp;
            t.hp = full_heal ? mhp : std::clamp((int)std::lround((float)mhp * std::min(1.0f, frac + 0.40f)), 1, mhp);
            t.dmg = dmg;
        });
    }
}

// ---------- Sanctuary Market (market.gd) ----------

namespace {
const float MKT_PRICE_T[RARITY_N] = {1.0f, 1.6f, 2.8f, 5.0f, 9.0f, 16.0f, 28.0f, 50.0f};
int mkt_price(const World& w, const Gear& g, Rng& r) {
    float base = (60.0f + (float)w.floor_num * 15.0f) * MKT_PRICE_T[std::clamp(g.tier, 0, RARITY_N - 1)];
    if (!g.set_k.empty()) base *= 1.25f;
    base *= 1.0f + (r.randf() * 0.6f - 0.3f);
    return std::max(5, (int)std::lround(base / 5.0f) * 5);
}
int mkt_scroll_price(const World& w, int tier, Rng& r) {
    float base = (50.0f + (float)w.floor_num * 12.0f) * (1.0f + (float)tier * 0.6f);
    base *= 1.0f + (r.randf() * 0.6f - 0.3f);
    return std::max(5, (int)std::lround(base / 5.0f) * 5);
}
} // namespace

void World::build_market() {
    if (mkt_w <= 0) return;
    int h = map.h;
    carve_room({2, 2, mkt_w - 3, h - 4});
    for (int x = mkt_w - 1; x < mkt_w + 2; x++)
        for (int y = h / 2 - 1; y < h / 2 + 2; y++) map.set(x, y, tile::FLOOR);

    static const std::vector<std::string> MELEE = {
        "Sword", "Axe", "Spear", "Dagger", "Hammer", "Greatsword", "Katana", "Flail",
        "Club", "Scythe", "Battleaxe", "Maul", "Poleaxe", "Halberd", "Mace", "Knuckles", "Shortsword"
    };
    static const std::vector<std::string> RANGED = {"Bow", "Longbow", "Crossbow", "Throwing"};
    static const std::vector<std::string> MAGIC  = {"Staff", "Wand", "Scepter"};
    const std::vector<std::string> stock[4][5] = {
        {MELEE, MELEE, {"armor"}, {"Helm", "Shield"}, MELEE},
        {RANGED, RANGED, {"Leather"}, {"Hood"}, {"Buckler", "Shortsword", "Dagger", "Spear", "Throwing"}},
        {MAGIC, MAGIC, {"Robe", "Hat"}, {"Scroll"}, {"Scroll"}},
        {{"ring"}, {"Amulet"}, {"Talisman"}, {"Cloak"}, {"Boots"}},
    };
    int rows[4] = {3, 5, h - 6, h - 4};
    for (int r = 0; r < 4; r++) {
        std::vector<std::string> used;
        for (int c = 0; c < 5; c++) {
            std::vector<std::string> pool;
            for (const std::string& k : stock[r][c])
                if (std::find(used.begin(), used.end(), k) == used.end()) pool.push_back(k);
            if (pool.empty()) pool = stock[r][c];
            std::string kind = pool[(size_t)rng.below((int)pool.size())];
            Item ped{};
            ped.k = 'M';
            ped.x = (float)(4 + c * 2) + 0.5f;
            ped.y = (float)rows[r] + 0.5f;
            if (kind == "Scroll") {
                int sidx = rng.below(SCHOOL_SPELL_N);
                ped.mk = MAGIC_SPELLS[sidx].id;
                ped.v = mkt_scroll_price(*this, MAGIC_SPELLS[sidx].tier, rng);
            } else {
                used.push_back(kind);
                int ti = items::pick(items::odds(Source::Prize, floor_num), rng.randf());
                ped.gear = make_item(items::slot_of(kind), ti, kind);
                ped.v = mkt_price(*this, ped.gear, rng);
            }
            items.push_back(ped);
        }
    }
}

const Item* World::market_near() const {
    const Item* best = nullptr;
    float bd = 0.95f;
    for (const Item& it : items) {
        if (it.k != 'M') continue;
        float d = std::hypot(it.x - hero.x, it.y - hero.y);
        if (d < bd) { bd = d; best = &it; }
    }
    return best;
}

bool World::market_bought(const Item& it, int pid) const {
    int p = pid > 0 ? pid : active_pid;
    uint32_t bit = 1u << ((uint32_t)(std::max(1, p) - 1) & 31u);
    if (p == 1 && it.sec) return true;
    return (it.bought_mask & bit) != 0;
}

bool World::use_market() {
    Item* best = nullptr;
    float bd = 0.95f;
    for (Item& it : items) {
        if (it.k != 'M') continue;
        float d = std::hypot(it.x - hero.x, it.y - hero.y);
        if (d < bd) { bd = d; best = &it; }
    }
    if (!best) return false;
    if (market_bought(*best)) { log_line = "You already bought this one"; return true; }
    int cost = best->v;
    if (!best->mk.empty() && knows_school_spell(best->mk)) {
        log_line = "You already know this spell";
        return true;
    }
    if (hero.gold < cost) {
        spawn_float(hero.x, hero.y - 0.6f, "NEED " + std::to_string(cost) + "G", 3);
        log_line = "Not enough gold, " + std::to_string(cost) + "G needed";
        return true;
    }
    uint32_t bit = 1u << ((uint32_t)(std::max(1, active_pid) - 1) & 31u);
    if (!best->mk.empty()) {
        hero.gold -= cost;
        best->bought_mask |= bit;
        if (active_pid == 1) best->sec = true;
        learn_school_spell(best->mk);
        stat_add("market", 1);
        return true;
    }
    bool eq = false; std::string room;
    gear_plan(best->gear, eq, room);
    if (room.empty() || (!eq && room == "sell")) {
        spawn_float(hero.x, hero.y - 0.6f, "BAG FULL", 3);
        log_line = "Your bag is full";
        return true;
    }
    hero.gold -= cost;
    best->bought_mask |= bit;
    if (active_pid == 1) best->sec = true;
    give_gear(best->gear);
    stat_add("market", 1);
    spawn_float(hero.x, hero.y - 0.8f, "BOUGHT", 4);
    log_line = "Bought " + best->gear.name;
    return true;
}
