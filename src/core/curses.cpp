// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Curse Sigils and Dark Wishes (port of curses.gd). No Raylib here.
#include "world.h"
#include <cstring>

#include <algorithm>
#include <cmath>

namespace {
struct CurseDef { const char* key; const char* name; const char* desc; bool is_void; bool is_wish; };
const CurseDef CURSES[] = {
    {"tyrant",    "Sigil of the Tyrant",       "Three bosses per floor, +1400% HP, +2400% ATK", true,  false},
    {"horde",     "Sigil of the Horde",        "Slain rise after 8s (+50% stronger)",            true,  false},
    {"iron",      "Sigil of Iron",             "+1400% HP, immune to crit, halves stun/slow",    true,  false},
    {"fury",      "Sigil of Fury",             "+800% ATK, blows bleed 60% over 3s",             true,  false},
    {"chosen",    "Sigil of the Chosen",       "Every monster is an elite, 2x HP",               true,  false},
    {"haste",     "Sigil of Haste",            "Monsters move and attack 2.5x faster",           true,  false},
    {"embers",    "Sigil of Embers",           "Corpses explode for 35% max HP",                 true,  false},
    {"splitter",  "Sigil of the Splitter",     "Monsters split in two up to 3 times",            true,  false},
    {"vengeance", "Sigil of Vengeance",        "Deaths make nearby monsters +100% ATK",          true,  false},
    {"brittle",   "Sigil of Brittle Bones",    "35% monster crit for 8x damage",                 true,  false},
    {"famine",    "Sigil of Famine",           "No potions, no regen, no life steal",            false, false},
    {"gloom",     "Sigil of Gloom",            "Dark floors, sight 1, no map",                   false, false},
    {"sloth",     "Sigil of Sloth",            "55% slower, cannot dash or run",                 false, false},
    {"ruin",      "Sigil of Ruin",             "Gear is worth only 30%",                         false, false},
    {"betrayal",  "Sigil of Betrayal",         "Minions/mercs leave, foes +50% HP",              false, false},
    {"deathwish", "Death Wish",                "3 Hellbound bosses ignore armor, +10% Hell",     false, true},
    {"lifeless",  "Lifeless Void",             "3 Voidbound bosses ignore armor, +10% Void",     false, true},
};

const char* VOID_KEYS[10] = {"tyrant", "horde", "iron", "fury", "chosen", "haste", "embers", "splitter", "vengeance", "brittle"};
const char* RED_KEYS[5]   = {"famine", "gloom", "sloth", "ruin", "betrayal"};
const char* AFFIX_POOL[11] = {"Vampiric", "Swift", "Armored", "Berserk", "Arcane", "Relentless", "Molten", "Frozen", "Teleporter", "Splitter", "Shielded"};

const CurseDef* curse_def(const std::string& k) {
    for (const auto& c : CURSES) if (k == c.key) return &c;
    return nullptr;
}
bool is_wish_key(const std::string& k) { return k == "deathwish" || k == "lifeless"; }
} // namespace

// The words of a sigil for the screens (name, what it does, Void / Red / dark wish)
CurseInfo curse_info(const std::string& k) {
    CurseInfo ci;
    const CurseDef* c = curse_def(k);
    if (!c) return ci;
    ci.known = true; ci.name = c->name; ci.desc = c->desc; ci.is_void = c->is_void; ci.is_wish = c->is_wish;
    return ci;
}

// port: hud_fx.gd short_name, the curses held by name in table order ("Tyrant", "Brittle Bones"...)
std::vector<std::string> World::curse_names_held() const {
    std::vector<std::string> out;
    for (const auto& c : CURSES) {
        if (!curse_has(c.key)) continue;
        std::string n = c.name;
        for (const char* pre : {"Sigil of the ", "Sigil of "})
            if (n.rfind(pre, 0) == 0) { n = n.substr(std::strlen(pre)); break; }
        out.push_back(n);
    }
    return out;
}

bool World::curse_has(const std::string& k) const {
    return std::find(curses.begin(), curses.end(), k) != curses.end();
}

int World::curse_heat() const {
    int n = 0;
    for (const std::string& k : curses) if (!is_wish_key(k)) n++;
    return n;
}

bool World::curse_wish_on() const {
    return !is_safe && (curse_has("deathwish") || curse_has("lifeless"));
}

float World::curse_gold_mult() const {
    float pay = curse_has("horde") ? 0.3f : 1.0f;
    return (1.0f + (float)curse_heat() * 0.75f) * pay;
}
float World::curse_xp_mult() const { return curse_gold_mult(); }
float World::curse_drop_mult() const {
    float pay = curse_has("horde") ? 0.3f : 1.0f;
    return (1.0f + (float)curse_heat() * 0.6f) * pay;
}
float World::curse_luck() const { return (float)curse_heat() * 30.0f; }
bool World::curse_no_potions() const { return !is_safe && curse_has("famine"); }
bool World::curse_no_regen() const { return curse_has("famine"); }
bool World::curse_no_leech() const { return !is_safe && curse_has("famine"); }
bool World::curse_no_dash() const { return !is_safe && curse_has("sloth"); }
bool World::curse_no_crit() const { return !is_safe && curse_has("iron"); }
bool World::curse_no_map() const { return !is_safe && curse_has("gloom"); }
float World::curse_speed_mult() const { return (!is_safe && curse_has("sloth")) ? 0.45f : 1.0f; }
float World::curse_gear_mult() const { return (!is_safe && curse_has("ruin")) ? 0.3f : 1.0f; }
float World::curse_attack_rate() const { return (!is_safe && curse_has("haste")) ? 2.5f : 1.0f; }
int World::curse_bosses() const {
    return (!is_safe && (curse_has("tyrant") || curse_has("deathwish") || curse_has("lifeless"))) ? 3 : 0;
}

void World::place_curses() {
    if (!is_safe || floor_num < 10 || mode == "DAILY") return;
    if (mode == "HARD" || mode == "ENDLESS") {
        int by = map.h - 4;
        Item w0{}; w0.k = 'K'; w0.mk = "deathwish"; w0.x = (float)(mkt_w + 4) + 0.5f; w0.y = (float)by + 0.5f;
        Item w1{}; w1.k = 'K'; w1.mk = "lifeless";  w1.x = (float)(map.w - 4) + 0.5f; w1.y = (float)by + 0.5f;
        items.push_back(w0);
        items.push_back(w1);
    }
    Rng lr(map_seed * 7919 + (uint64_t)floor_num * 104729);
    std::vector<const char*> vp(VOID_KEYS, VOID_KEYS + 10);
    std::vector<const char*> rp(RED_KEYS, RED_KEYS + 5);
    for (size_t i = 0; i < vp.size(); i++) std::swap(vp[i], vp[(size_t)lr.range((int)i, (int)vp.size() - 1)]);
    for (size_t i = 0; i < rp.size(); i++) std::swap(rp[i], rp[(size_t)lr.range((int)i, (int)rp.size() - 1)]);
    const char* row[5] = {rp[0], vp[0], vp[1], vp[2], rp[1]};
    int cx = sanct_cx();
    for (int i = 0; i < 5; i++) {
        Item it{};
        it.k = 'K';
        it.mk = row[i];
        it.x = (float)(cx + (i - 2) * 4) + 0.5f;
        it.y = 3.5f;
        items.push_back(it);
    }
}

const Item* World::curse_near() const {
    for (const Item& it : items)
        if (it.k == 'K' && std::hypot(it.x - hero.x, it.y - hero.y) < 1.4f) return &it;
    return nullptr;
}

void World::bind_curse(int pid, const std::string& k) {
    const CurseDef* d = curse_def(k);
    if (!d) return;
    if (!curse_has(k)) curses.push_back(k);
    for (size_t i = 0; i < items.size(); i++) {
        if (items[i].k == 'K' && items[i].mk == k) {
            items.erase(items.begin() + (ptrdiff_t)i);
            break;
        }
    }
    if (k == "deathwish") hell_wish++;
    else if (k == "lifeless") void_wish++;
    int valid_pid = 1;
    if (pid > 1) {
        for (const PartyHero& ph : party) if (ph.pid == pid) { valid_pid = pid; break; }
    }
    with_hero_pid(valid_pid, [&]() {
        stat_add("curses", 1);
        if (curse_heat() >= 5) stat_max("heat5", 1);
        spawn_float(hero.x, hero.y - 0.9f, std::string("BOUND: ") + d->name, 3);
    });
    log_line = std::string(d->name) + " bound until floor " + std::to_string((floor_num / 10) * 10 + 10);
}

bool World::use_curse() {
    for (size_t i = 0; i < items.size(); i++) {
        if (items[i].k != 'K' || std::hypot(items[i].x - hero.x, items[i].y - hero.y) >= 1.4f) continue;
        std::string k = items[i].mk;
        const CurseDef* d = curse_def(k);
        if (!d) return false;
        if (curse_vote.active) {
            CurseInfo cur = curse_info(curse_vote.key);
            log_line = "The party is still voting on " + (cur.known ? cur.name : std::string("a sigil"));
            return true;
        }
        if (!party.empty()) { // multiplayer (2+ heroes): the party votes first
            curse_vote_start(k);
            return true;
        }
        bind_curse(active_pid, k);
        return true;
    }
    return false;
}

void World::curse_tribute() {
    int n = curse_heat();
    curse_q.clear();
    // Bring back betrayed mercenaries whose contracts haven't expired
    for (Minion& t : betrayed) {
        if (floor_num <= t.until) {
            t.x = hero.x + 0.8f; t.y = hero.y + 0.6f;
            minions.push_back(t);
        }
    }
    betrayed.clear();
    if (n <= 0) { curses.clear(); return; }
    curse_won += n;
    stat_max("curse_won", curse_won);
    int em = (n >= 5) ? 2 : (n >= 2 ? 1 : 0);
    int g = (300 + floor_num * 90) * n;
    for_each_hero_pid([&](int) {
        for (int i = 0; i < n * 2; i++) roll_gear_drop(Source::Boss, {hero.x, hero.y});
        hero.gold += g;
        spawn_float(hero.x, hero.y - 0.9f, "TRIBUTE +" + std::to_string(g) + "G", 1);
    });
    if (em > 0) ember_out.push_back({em, std::to_string(n) + " curses survived to floor " + std::to_string(floor_num), "curse"});
    log_line = "The curses lift. Tribute paid for " + std::to_string(n) + (n == 1 ? " curse" : " curses");
    curses.clear();
}

void World::curse_on_spawn(Enemy& e, bool boss) {
    if (boss && curse_wish_on() && !e.dw) {
        e.dw = true;
        // Death Wish brings Hellbound bosses, Lifeless Void brings Voidbound ones; with both they alternate
        bool h = curse_has("deathwish"), v = curse_has("lifeless");
        if (h && v) {
            int n = 0;
            for (const Enemy& o : enemies) if (o.dw && o.hp > 0) n++;
            e.dwk = (n % 2 == 0) ? 'h' : 'v';
        } else {
            e.dwk = v ? 'v' : 'h';
        }
        e.name = (e.dwk == 'v' ? "Voidbound " : "Hellbound ") + e.name;
    }
    int hh = curse_heat();
    if (hh <= 0 || is_safe) return;
    float life = (curse_has("iron") ? 15.0f : 1.0f) * (boss && curse_has("tyrant") ? 15.0f : 1.0f) * (1.0f + (float)hh * 0.6f);
    if (curse_has("chosen")) life *= 2.0f;
    if (curse_has("betrayal")) life *= 1.5f;
    if (life > 1.0f) { e.max_hp = std::max(1, (int)((float)e.max_hp * life)); e.hp = e.max_hp; }
    float dmg = (curse_has("fury") ? 9.0f : 1.0f) * (boss && curse_has("tyrant") ? 25.0f : 1.0f) * (1.0f + (float)hh * 0.4f);
    if (curse_has("iron")) e.iron = true;
    if (dmg > 1.0f) e.atk = std::max(1, (int)std::lround((float)e.atk * dmg));
    if (curse_has("haste")) e.spd *= 2.5f;
    if (curse_has("chosen") && !boss && !e.minion && e.affix.empty()) {
        e.elite = true;
        e.affix = AFFIX_POOL[rng.below(11)];
        e.name = e.affix + " " + e.name;
        if (e.affix == "Shielded") e.shd = std::max(1, (int)((float)e.max_hp * 0.3f));
        if (e.affix == "Swift") e.spd *= 1.25f;
    }
}

void World::curse_on_death(const Enemy& e) {
    if (curse_heat() <= 0 || is_safe || e.minion) return;
    V2 at{e.x, e.y};
    if (curse_has("embers")) {
        add_zone(at, 1.2f, 2.2f, std::max(1, e.atk));
        for_each_hero_pid([&](int) {
            if (hero.alive && hero.invuln <= 0 && std::hypot(hero.x - at.x, hero.y - at.y) < 2.2f) {
                true_damage(0.35f, "an exploding corpse");
                hero.invuln = 0.3f;
            }
        });
        slashes.push_back({.x = at.x, .y = at.y, .rad = 2.2f, .t = 0.35f, .crit = true, .fx = 'f'});
    }
    if (curse_has("vengeance")) {
        for (Enemy& o : enemies) {
            if (o.id == e.id || o.hp <= 0) continue;
            if (std::hypot(o.x - at.x, o.y - at.y) > 4.0f) continue;
            if (o.atk0 <= 0) o.atk0 = o.atk;
            o.vg = std::min(20.0f, o.vg + 1.0f);
            o.atk = std::max(1, (int)std::lround((float)o.atk0 * o.vg));
        }
    }
    if (curse_has("splitter") && !e.boss && e.sg < 3) {
        for (int i = 0; i < 2; i++) {
            if (enemies.size() >= 900) break;
            Enemy c = e;
            c.id = next_eid++;
            c.sg = e.sg + 1;
            c.split = true;
            c.paid = false;
            c.max_hp = std::max(1, (int)((float)e.max_hp * 0.6f));
            c.hp = c.max_hp;
            int a0 = e.atk0 > 0 ? e.atk0 : e.atk;
            c.atk = std::max(1, (int)std::lround((float)a0 * 0.9f));
            c.atk0 = 0; c.vg = 1.0f; c.shd = 0; c.flash = 0; c.cd = 0.6f; c.chase = true;
            float ox = i == 0 ? 0.35f : -0.35f;
            if (can_stand(at.x + ox, at.y)) c.x = at.x + ox;
            enemies.push_back(c);
        }
        spawn_float(at.x, at.y - 0.5f, "SPLIT!", 3);
    }
    if (curse_has("horde") && !e.boss && e.sg == 0 && !(floor_kills >= need_kills && !boss_alive())) {
        curse_q.push_back({e.k, time_s + 8.0f});
    }
}

void World::curse_tick() {
    if (curse_heat() <= 0 || is_safe) {
        curse_q.clear();
        return;
    }
    if (curse_has("fury")) {
        for_each_hero_pid([&](int) {
            if (!hero.alive || hero.bld_t <= 0.0f) return;
            hero.bld_t = std::max(0.0f, hero.bld_t - TICK_DT);
            hero.bld_acc += hero.bld_d * TICK_DT;
            if (hero.bld_acc >= 1.0f) {
                int n = (int)hero.bld_acc;
                hero.bld_acc -= (float)n;
                hero.hp -= n;
                hero.flash = 0.1f;
                if (hero.hp <= 0) {
                    hero.hp = 0; hero.alive = false; hero.bld_t = 0;
                    log_line = "Bled out from Sigil of Fury";
                }
            }
        });
    }
    if (curse_has("horde") && !curse_q.empty()) {
        if (floor_kills >= need_kills && !boss_alive()) {
            curse_q.clear();
        } else {
            std::vector<CurseRise> keep;
            for (const CurseRise& q : curse_q) {
                if (q.t > time_s || enemies.size() >= 900) { keep.push_back(q); continue; }
                V2i spot{-1, -1};
                for (int tries = 0; tries < 24; tries++) {
                    int rx = rng.range(1, map.w - 2), ry = rng.range(1, map.h - 2);
                    if (map.at(rx, ry) == tile::FLOOR && std::hypot(hero.x - (rx + 0.5f), hero.y - (ry + 0.5f)) >= 8.0f) {
                        spot = {rx, ry}; break;
                    }
                }
                if (spot.x < 0) { keep.push_back(q); continue; }
                size_t before = enemies.size();
                spawn_enemy(spot, false);
                if (enemies.size() > before) {
                    Enemy& r = enemies.back();
                    r.max_hp = std::max(1, (int)((float)r.max_hp * 1.5f));
                    r.hp = r.max_hp;
                    r.atk = std::max(1, (int)std::lround((float)r.atk * 1.5f));
                }
            }
            curse_q = std::move(keep);
        }
    }
    if (curse_has("betrayal") && !minions.empty()) {
        for (size_t i = minions.size(); i-- > 0;) {
            if (minions[i].mk == "totem") continue;
            if (minions[i].merc && betrayed.size() < 12) betrayed.push_back(minions[i]);
            minions.erase(minions.begin() + (ptrdiff_t)i);
        }
    }
}

int World::curse_blow(int raw) {
    if (curse_heat() <= 0 || is_safe) return raw;
    if (curse_has("brittle") && rng.randf() < 0.35f) {
        spawn_float(hero.x, hero.y - 0.7f, "CRUSHED!", 1);
        return std::max(1, (int)std::lround((float)raw * 8.0f));
    }
    return raw;
}

void World::curse_bleed(int dmg) {
    if (!curse_has("fury") || is_safe || dmg <= 0) return;
    float d = (float)dmg * 0.6f / 3.0f;
    if (hero.bld_t > 0.0f) d += hero.bld_d * hero.bld_t / 3.0f;
    hero.bld_t = 3.0f;
    hero.bld_d = d;
}
