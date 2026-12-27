// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Floor Bounties (bounties.gd) and Nemesis (nemesis.gd). No Raylib here.
#include "world.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {
const char* BOUNTY_KINDS[5] = {"wanted", "elites", "swift", "sober", "chests"};
const char* BN_AFFIXES[11] = {"Vampiric", "Swift", "Armored", "Berserk", "Arcane", "Relentless", "Molten", "Frozen", "Teleporter", "Splitter", "Shielded"};
const char* SYL_A[16] = {"Vor", "Gra", "Mal", "Kel", "Zur", "Thra", "Ul", "Dre", "Sko", "Bha", "Nyx", "Or", "Ska", "Va", "Hro", "Gul"};
const char* SYL_B[16] = {"gath", "mok", "zar", "eth", "rax", "dun", "goth", "ira", "kul", "mash", "oth", "rek", "vyn", "zul", "ash", "grim"};

const char* bounty_name(const std::string& k) {
    if (k == "wanted") return "WANTED";
    if (k == "elites") return "ELITE HUNT";
    if (k == "swift")  return "SWIFT DESCENT";
    if (k == "sober")  return "SOBER RUN";
    if (k == "chests") return "TREASURE HUNT";
    return "BOUNTY";
}
} // namespace

// ---------- Bounties (bounties.gd) ----------

bool World::bounty_active() const {
    return !bounty.k.empty() && !bounty.done && !bounty.fail;
}

void World::place_bounty() {
    bounty = Bounty{};
    if (is_safe || floor_num < 5 || is_boss_floor(floor_num) || is_void(floor_num)) return;
    Rng lr(map_seed * 3301 + (uint64_t)floor_num * 15485863);
    if (lr.randf() >= 0.33f) return;

    int chests = 0;
    for (const Item& it : items) if (it.k == 'C' && !it.mim && !it.sec) chests++;
    std::vector<const char*> pool;
    for (const char* k : BOUNTY_KINDS) {
        if (std::string(k) == "chests" && chests < 2) continue;
        pool.push_back(k);
    }
    std::string k = pool[(size_t)lr.below((int)pool.size())];
    Bounty b{};
    b.k = k;
    b.t0 = time_s;

    if (k == "wanted") {
        int best = -1; float bd = -1.0f;
        for (size_t i = 0; i < enemies.size(); i++) {
            const Enemy& e = enemies[i];
            if (e.boss || e.minion || e.k == 'Q') continue;
            float d = std::hypot(e.x - (float)spawn.x, e.y - (float)spawn.y);
            if (d > bd) { bd = d; best = (int)i; }
        }
        if (best < 0) return;
        Enemy& e = enemies[(size_t)best];
        if (e.affix.empty()) { e.elite = true; e.affix = BN_AFFIXES[lr.below(11)]; }
        e.max_hp = std::max(1, (int)((float)e.max_hp * 2.5f));
        e.hp = e.max_hp;
        e.atk = std::max(1, (int)std::lround((float)e.atk * 1.3f));
        e.name = "Wanted " + e.name;
        e.wanted = true;
        b.id = e.id;
    } else if (k == "elites") {
        int have = 0;
        for (const Enemy& e : enemies) if (!e.affix.empty() && !e.minion) have++;
        if (have < 2) {
            for (Enemy& e : enemies) {
                if (have >= 3) break;
                if (!e.boss && e.affix.empty() && !e.minion) {
                    e.elite = true;
                    e.affix = BN_AFFIXES[lr.below(11)];
                    e.name = e.affix + " " + e.name;
                    e.max_hp = std::max(1, (int)((float)e.max_hp * 1.8f));
                    e.hp = e.max_hp;
                    have++;
                }
            }
        }
        b.need = std::clamp((int)((float)have * 0.6f), 2, 6);
    } else if (k == "swift") {
        b.lim = (float)(60 + (int)((float)need_kills * 1.6f) + (map.w * map.h) / 120);
    } else if (k == "chests") {
        b.need = chests;
    }
    bounty = b;
}

static void win_bounty(World& w) {
    w.bounty.done = true;
    int g = std::max(1, (int)((float)(40 + w.floor_num * 12) * w.curse_gold_mult()));
    w.for_each_hero_pid([&](int) {
        if (!w.hero.alive) return;
        w.roll_gear_drop(Source::Vault, {w.hero.x, w.hero.y});
        w.hero.gold += g;
        w.stat_add("bounties", 1);
    });
    w.log_line = std::string("Bounty done, ") + bounty_name(w.bounty.k) + ". Cache paid";
}

static void lose_bounty(World& w, const char* why) {
    w.bounty.fail = true;
    w.log_line = std::string("Bounty failed, ") + why;
}

void World::bounty_on_kill(const Enemy& e) {
    if (!bounty_active()) return;
    if (bounty.k == "wanted") {
        if (e.wanted) win_bounty(*this);
    } else if (bounty.k == "elites") {
        if (!e.affix.empty() && !e.minion) {
            bounty.have++;
            if (bounty.have >= bounty.need) win_bounty(*this);
        }
    }
}

void World::bounty_on_potion() {
    if (bounty_active() && bounty.k == "sober") lose_bounty(*this, "a potion was drunk");
}

void World::bounty_on_chest(const Item& it) {
    if (!bounty_active() || bounty.k != "chests" || it.sec) return;
    bounty.have++;
    if (bounty.have >= bounty.need) win_bounty(*this);
}

void World::bounty_tick() {
    if (bounty_active() && bounty.k == "swift" && (bounty.lim - (time_s - bounty.t0)) <= 0.0f)
        lose_bounty(*this, "too slow");
}

void World::bounty_on_stairs() {
    if (!bounty_active()) return;
    if (bounty.k == "swift" || bounty.k == "sober") win_bounty(*this);
}

std::string World::bounty_text() const {
    if (bounty.k.empty()) return "";
    if (bounty.done) return std::string(bounty_name(bounty.k)) + "  done, cache paid";
    if (bounty.fail) return std::string(bounty_name(bounty.k)) + "  failed";
    char buf[96];
    if (bounty.k == "wanted") return "WANTED  slay the marked elite";
    if (bounty.k == "elites") { std::snprintf(buf, sizeof buf, "ELITE HUNT  %d of %d elites", bounty.have, bounty.need); return buf; }
    if (bounty.k == "swift") {
        int left = std::max(0, (int)std::ceil(bounty.lim - (time_s - bounty.t0)));
        std::snprintf(buf, sizeof buf, "SWIFT DESCENT  stairs in %d s", left);
        return buf;
    }
    if (bounty.k == "sober") return "SOBER RUN  reach the stairs with no potion";
    if (bounty.k == "chests") { std::snprintf(buf, sizeof buf, "TREASURE HUNT  %d of %d chests", bounty.have, bounty.need); return buf; }
    return "";
}

// ---------- Nemesis (nemesis.gd) ----------

void World::nemesis_on_down(const std::string& src) {
    Enemy* best = nullptr;
    float bd = 8.0f;
    for (Enemy& e : enemies) {
        if (e.boss || e.minion || e.k == 'Q' || e.hp <= 0) continue;
        if (src != e.name && src.rfind(e.name, 0) != 0) continue;
        float d = std::hypot(e.x - hero.x, e.y - hero.y);
        if (d < bd) { bd = d; best = &e; }
    }
    if (!best) return;
    if (best->nem > 0) {
        if (best->gf == floor_num) return;
        best->gf = floor_num;
        best->nem++;
        best->hp = best->max_hp;
        best->atk = std::max(1, (int)std::lround((float)best->atk * 1.15f));
        if (nemesis.active) nemesis.lv = best->nem;
        spawn_float(best->x, best->y - 0.9f, "NEMESIS GROWS", 3);
        log_line = best->name + " grows stronger, level " + std::to_string(best->nem);
        return;
    }
    if (nemesis.active || best->affix.empty()) return;
    const EnemyDef* ed = enemy_def(best->k);
    std::string kn = ed ? std::string(ed->name) : "Beast";
    Rng lr(map_seed * 31 + (uint64_t)floor_num * 7907 + (uint64_t)best->k * 131);
    nemesis.active = true;
    nemesis.k = best->k;
    nemesis.nm = std::string(SYL_A[lr.below(16)]) + SYL_B[lr.below(16)] + " the " + kn;
    nemesis.af = best->affix;
    nemesis.lv = 1;
    nemesis.due = floor_num + 2;
    best->hp = 0; best->boom = true; best->paid = true; // slips away
    spawn_float(best->x, best->y - 0.9f, "IT WILL REMEMBER", 3);
    log_line = best->name + " slipped away. It returns as " + nemesis.nm;
}

void World::place_nemesis() {
    if (!nemesis.active || is_safe || is_boss_floor(floor_num) || biome_idx() == VOID_BIOME) return;
    if (floor_num < nemesis.due) return;
    int best = -1; float bd = -1.0f;
    for (size_t i = 0; i < enemies.size(); i++) {
        const Enemy& e = enemies[i];
        if (e.boss || e.minion || e.wanted) continue;
        float d = std::hypot(e.x - (float)spawn.x, e.y - (float)spawn.y);
        if (d > bd) { bd = d; best = (int)i; }
    }
    if (best < 0) return;
    V2i at{(int)enemies[(size_t)best].x, (int)enemies[(size_t)best].y};
    size_t before = enemies.size();
    spawn_enemy(at, false);
    if (enemies.size() <= before) return;
    Enemy& e = enemies.back();
    int lv = nemesis.lv;
    e.nem = lv;
    e.elite = true;
    e.name = nemesis.nm;
    e.affix = !nemesis.af.empty() ? nemesis.af : BN_AFFIXES[rng.below(11)];
    e.affix2.clear();
    if (lv >= 2) {
        std::string a2 = BN_AFFIXES[rng.below(11)];
        if (a2 != e.affix) e.affix2 = a2;
    }
    if (enemy_has_affix(e, "Shielded")) e.shd = std::max(1, (int)((float)e.max_hp * 0.3f));
    e.max_hp = std::max(1, (int)((float)e.max_hp * (2.5f + 0.5f * (float)lv)));
    e.hp = e.max_hp;
    e.atk = std::max(1, (int)std::lround((float)e.atk * (1.25f + 0.1f * (float)lv)));
    log_line = "Your nemesis is on this floor, " + e.name + ", level " + std::to_string(lv);
}

void World::nemesis_on_kill(const Enemy& e) {
    if (e.nem <= 0) return;
    int lv = e.nem;
    nemesis = Nemesis{};
    int drops = std::min(5, lv + 1);
    int g = std::max(1, (int)((float)(100 + floor_num * 30) * (float)lv * curse_gold_mult()));
    for_each_hero_pid([&](int) {
        if (!hero.alive) return;
        for (int i = 0; i < drops; i++) roll_gear_drop(Source::Boss, {e.x, e.y});
        hero.gold += g;
        stat_add("nemesis", 1);
        stat_max("nemesis_lv", lv);
        spawn_float(hero.x, hero.y - 1.0f, "NEMESIS SLAIN", 1);
    });
    log_line = e.name + " is slain, level " + std::to_string(lv);
}
