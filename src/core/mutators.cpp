// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Floor mutators (base + deadly mutators.gd) and The Reaper (world.gd _tick_reaper).
#include "world.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace {
constexpr const char* BASE_MUTS[5] = {"Darkness", "Swarm", "Gold Rush", "Frenzy", "Cursed"};
constexpr const char* DEEP_MUTS[2] = {"Brittle", "Ironhide"};
constexpr const char* DEADLY_MUTS[16] = {
    "Bloodmoon", "Vengeful", "Splitter", "Thorns", "Silence", "Drought", "Bleeding", "Glass Cannon",
    "Hunted", "Collapse", "Doom Clock", "Leech Floor", "Mirror", "No Retreat", "Elite Pack", "Pandemonium"
};

constexpr float BLOOD_HEAL = 0.20f;
constexpr float THORN_SHARE = 0.25f, THORN_HIT = 0.03f, THORN_SEC = 0.15f;
constexpr float BLEED = 0.01f, BLEED_BACK = 0.03f;
constexpr float LEECH_WAIT = 0.8f, LEECH = 0.06f;
constexpr float COLLAPSE_GRACE = 25.0f, COLLAPSE_MIN = 6.0f, COLLAPSE_BURN = 0.08f;
constexpr float DOOM_T = 40.0f;
constexpr float HUNTER_SEEN = 4.0f, HUNTER_HP = 6.0f, HUNTER_ATK = 1.5f;
constexpr int MIRROR_CAP = 500;
} // namespace

bool is_deadly_mutator(const std::string& m) {
    for (const char* k : DEADLY_MUTS) if (m == k) return true;
    return false;
}

bool World::has_mut(const char* k) const {
    if (mutator == k) return true;
    return mutator == "Pandemonium" && (mut_sub[0] == k || mut_sub[1] == k);
}

// port: world.gd MUTATORS and mutators.gd LIST / text(), what a floor mutator does
std::string mutator_rule_text(const std::string& m) {
    static const char* const T[][2] = {
        {"Darkness", "Torches burn low, 2 less sight. +30% XP"}, {"Swarm", "More monsters, each one weaker. +30% XP"},
        {"Gold Rush", "Double gold from everything"}, {"Frenzy", "Monsters 25% faster. +40% XP"},
        {"Cursed", "No life regeneration. Double gear drops of better rarity"}, {"Brittle", "Potions heal half. +50% XP"},
        {"Ironhide", "Monsters 50% tougher. +50% gold and XP"},
        {"Bloodmoon", "Monsters heal 20% of their life with every blow that lands. +60% XP"},
        {"Vengeful", "Every slain monster sends a fast spirit that explodes on you. +50% XP"},
        {"Splitter", "Monsters split in two smaller ones when they die. +40% XP and gold"},
        {"Thorns", "Monsters hurt you back for a quarter of the damage you deal. +50% gold"},
        {"Silence", "No spells, no class skill, no ultimate. Only plain attacks. Double gear drops"},
        {"Drought", "Mana never comes back and fury never builds. +60% XP"},
        {"Bleeding", "You lose 1% of your life every second, each kill gives 3% back. +50% XP"},
        {"Glass Cannon", "Everyone deals double damage, you and the monsters. +70% XP"},
        {"Hunted", "An unseen hunter stalks you, seen only up close. Slay it for a Legendary piece"},
        {"Collapse", "The floor crumbles toward the stairs, out there you burn. +80% gold"},
        {"Doom Clock", "The Reaper comes after 40 seconds. Much better gear"},
        {"Leech Floor", "Stand still and the floor drains your life. +40% XP"},
        {"Mirror", "Every monster has a shadow twin with half its life. +60% XP"},
        {"No Retreat", "The stairs open only when every monster is dead. A chest for every hero then"},
        {"Elite Pack", "Every room has a pack of three elites. Elites often drop strong gear"},
        {"Pandemonium", "Two deadly mutators at once, and the pay of both"}};
    for (const auto& t : T) if (m == t[0]) return t[1];
    return "";
}

std::string World::mutator_text() const {
    if (mutator == "Pandemonium" && !mut_sub[0].empty() && !mut_sub[1].empty())
        return mut_sub[0] + " and " + mut_sub[1] + " at once. " + mutator_rule_text(mut_sub[0]) + " " + mutator_rule_text(mut_sub[1]);
    return mutator_rule_text(mutator);
}

std::string World::mutator_desc() const {
    if (mutator.empty()) return "";
    if (mutator == "Pandemonium" && !mut_sub[0].empty()) return mut_sub[0] + " + " + mut_sub[1];
    return mutator;
}

// port: world.gd gen_floor mutator roll + mutators.gd roll()
void World::roll_mutator() {
    mutator.clear();
    mut_sub[0].clear(); mut_sub[1].clear();
    col_t0 = col_r0 = col_dur = 0.0f;
    mut_paid = false;
    reaper = Reaper{};
    if (is_safe) return;

    float chance = std::clamp(0.3f + (float)(floor_num - 100) * 0.003f, 0.3f, 0.6f);
    if (mode == "DAILY") { // port: every floor of the Daily has one of these
        static const char* const DAILY_MUTS[5] = {"Darkness", "Frenzy", "Cursed", "Brittle", "Ironhide"};
        mutator = DAILY_MUTS[rng.below(5)];
    } else if (floor_num >= 4 && !is_boss_floor(floor_num) && rng.randf() < chance) {
        std::vector<const char*> pool(std::begin(BASE_MUTS), std::end(BASE_MUTS));
        if (floor_num >= 100) pool.insert(pool.end(), std::begin(DEEP_MUTS), std::end(DEEP_MUTS));
        if (floor_num >= 10) pool.insert(pool.end(), std::begin(DEADLY_MUTS), std::end(DEADLY_MUTS));
        mutator = pool[(size_t)rng.below((int)pool.size())];
    }
    if (mutator == "Pandemonium") {
        Rng lr;
        lr.seed(map_seed * 6151ULL + (uint64_t)floor_num * 7907ULL);
        int i1 = lr.below(15); // exclude Pandemonium itself (index 15)
        int i2 = (i1 + 1 + lr.below(14)) % 15;
        mut_sub[0] = DEADLY_MUTS[i1];
        mut_sub[1] = DEADLY_MUTS[i2];
    }
    if (floor_num >= 30) {
        reaper.active = true;
        reaper.left = 240.0f + (float)(map.w * map.h) / 30.0f + (is_boss_floor(floor_num) ? 60.0f : 0.0f);
    }
}

void World::mut_on_spawn(Enemy& e) {
    if (has_mut("Glass Cannon")) e.atk *= 2;
    if (mutator == "Frenzy") e.spd *= 1.25f;
    if (mutator == "Swarm" && !e.boss) { e.max_hp = std::max(1, (int)(e.max_hp * 0.65f)); e.hp = e.max_hp; }
    if (mutator == "Ironhide") { e.max_hp = (int)(e.max_hp * 1.5f); e.hp = e.max_hp; }
}

void World::mut_after_spawn() {
    if (mutator.empty()) return;
    if (has_mut("No Retreat")) need_kills = (int)enemies.size();
    if (has_mut("Mirror")) {
        size_t orig = enemies.size();
        for (size_t i = 0; i < orig && enemies.size() < MIRROR_CAP; i++) {
            Enemy e = enemies[i];
            if (e.boss || e.k == 'Q' || e.minion) continue;
            spawn_minion(e.k, e.x, e.y);
            Enemy& t = enemies.back();
            t.name = "Shadow " + e.name;
            t.max_hp = std::max(1, (int)(e.max_hp * 0.5f)); t.hp = t.max_hp;
            t.atk = std::max(1, (int)std::lround(e.atk * 0.7f));
            t.spd = e.spd; t.chase = false; t.mem_t = 0;
        }
    }
    if (has_mut("Hunted")) {
        V2i fp = stairs;
        float best = -1.0f;
        for (int i = 0; i < 24; i++) {
            int cx = 1 + rng.below(std::max(1, map.w - 2));
            int cy = 1 + rng.below(std::max(1, map.h - 2));
            if (map.solid(cx, cy)) continue;
            float d = std::hypot((float)(cx - spawn.x), (float)(cy - spawn.y));
            if (d > 14.0f && (best < 0.0f || std::fabs(d - 22.0f) < best)) { best = std::fabs(d - 22.0f); fp = {cx, cy}; }
        }
        spawn_minion('K', (float)fp.x + 0.5f, (float)fp.y + 0.5f);
        Enemy& h = enemies.back();
        h.minion = false;
        h.max_hp = std::max(1, (int)(h.max_hp * HUNTER_HP)); h.hp = h.max_hp;
        h.atk = std::max(1, (int)std::lround(h.atk * HUNTER_ATK));
        h.spd *= 1.1f;
        h.name = "The Hunter";
        h.stk = true;
    }
    if (has_mut("Collapse")) {
        col_r0 = std::hypot((float)map.w, (float)map.h);
        col_t0 = time_s;
        col_dur = 60.0f + col_r0 * 1.2f;
    }
    if (has_mut("Doom Clock")) {
        reaper = Reaper{true, false, DOOM_T, 0, 0, 0};
    }
}

float World::collapse_radius() const {
    if (col_r0 <= 0.0f) return 1e9f;
    float k = std::clamp((time_s - col_t0 - COLLAPSE_GRACE) / std::max(1.0f, col_dur), 0.0f, 1.0f);
    return col_r0 + (COLLAPSE_MIN - col_r0) * k;
}

bool World::hunter_hidden(const Enemy& e) const {
    if (!e.stk) return false;
    if (hero.alive && std::hypot(e.x - hero.x, e.y - hero.y) <= HUNTER_SEEN) return false;
    for (const PartyHero& ph : party)
        if (ph.alive && std::hypot(e.x - ph.x, e.y - ph.y) <= HUNTER_SEEN) return false;
    return true;
}

void World::true_damage_hero(float frac, const std::string& src) {
    if (!hero.alive) return;
    int dmg = std::max(1, (int)(hero.max_hp * frac));
    hero.hp -= dmg;
    hero.flash = 0.16f;
    spawn_float(hero.x, hero.y - 0.4f, "-" + std::to_string(dmg), 3);
    if (hero.hp <= 0) {
        if (hero.angel_t > 0) { hero.angel_t = 0; hero.hp = 1; hero.invuln = 1.5f; spawn_float(hero.x, hero.y - 0.8f, "ANGEL", 4); return; }
        if (eternal_save()) return; // port: _true_damage, Second Wind and Undying
        hero.hp = 0; hero.alive = false;
        log_line = "Slain by " + src;
    }
}

void World::mut_tick(bool moved) {
    if (is_safe) return;
    bool sec = (int)time_s != (int)(time_s - TICK_DT);
    bool half = (int)(time_s * 2.0f) != (int)((time_s - TICK_DT) * 2.0f);

    if (any_hero_alive() && !mutator.empty()) {
        if (sec && has_mut("Bleeding")) {
            for_each_hero_pid([&](int) {
                if (hero.alive && hero.hp > 1) {
                    int d = std::max(1, (int)(hero.max_hp * BLEED));
                    hero.hp = std::max(1, hero.hp - d);
                }
            });
        }
        if (has_mut("Leech Floor") && hero.alive) {
            bool still = !moved && hero.dash_t <= 0 && hero.chan_t <= 0;
            hero.lch = still ? hero.lch + TICK_DT : 0.0f;
            if (half && hero.lch > LEECH_WAIT && hero.invuln <= 0) true_damage_hero(LEECH * 0.5f, "the hungry floor");
        }
        if (half && has_mut("Collapse")) {
            float rad = collapse_radius();
            for_each_hero_pid([&](int) {
                if (hero.alive && std::hypot(hero.x - (stairs.x + 0.5f), hero.y - (stairs.y + 0.5f)) > rad && hero.invuln <= 0)
                    true_damage_hero(COLLAPSE_BURN * 0.5f, "the collapse");
            });
            if (rad < col_r0) {
                for (Enemy& e : enemies)
                    if (!e.boss && e.hp > 0 && std::hypot(e.x - (stairs.x + 0.5f), e.y - (stairs.y + 0.5f)) > rad) { e.hp = 0; e.boom = true; }
            }
        }
        if (has_mut("Hunted")) {
            for (Enemy& e : enemies) if (e.stk) { e.asleep = false; e.chase = true; e.hunt_t = 99.0f; }
        }
        if (has_mut("No Retreat") && !mut_paid && floor_kills >= need_kills) {
            mut_paid = true;
            for_each_hero_pid([&](int) {
                if (!hero.alive) return;
                hero.gold += 60 + floor_num * 20;
                roll_gear_drop(Source::Chest, {hero.x, hero.y});
                roll_gear_drop(Source::Chest, {hero.x, hero.y});
            });
            log_line = "No Retreat survived. A chest for every hero";
        }
        if (sec) {
            for_each_hero_pid([&](int) { hero.thb = 0.0f; });
        }
    }

    // port: world.gd _tick_reaper
    if (reaper.active && any_hero_alive()) {
        float before = reaper.left;
        reaper.left -= TICK_DT;
        if (before > 60.0f && reaper.left <= 60.0f) log_line = "The Reaper arrives in one minute";
        if (reaper.left <= 0.0f) {
            if (!reaper.on) {
                reaper.on = true;
                reaper.x = (float)spawn.x + 0.5f; reaper.y = (float)spawn.y + 0.5f;
                reaper.cd = 2.0f;
                log_line = "The Reaper is here. It cannot die. Reach the stairs";
            }
            reaper.cd = std::max(0.0f, reaper.cd - TICK_DT);
            int target_pid = 1;
            float best_d = 1e9f;
            V2 target_p{hero.x, hero.y};
            if (hero.alive) best_d = std::hypot(hero.x - reaper.x, hero.y - reaper.y);
            for (const PartyHero& ph : party) {
                if (!ph.alive) continue;
                float d = std::hypot(ph.x - reaper.x, ph.y - reaper.y);
                if (d < best_d) { best_d = d; target_pid = ph.pid; target_p = {ph.x, ph.y}; }
            }
            float dx = target_p.x - reaper.x, dy = target_p.y - reaper.y;
            float dist = std::hypot(dx, dy);
            float spd = std::min(3.2f, 1.5f - reaper.left * 0.008f);
            if (dist > 0.05f) {
                float step = std::min(dist, spd * TICK_DT);
                reaper.x += dx / dist * step;
                reaper.y += dy / dist * step;
            }
            if (dist < 0.9f && reaper.cd <= 0.0f) {
                with_hero_pid(target_pid, [&]() {
                    if (hero.alive && hero.invuln <= 0.5f) {
                        reaper.cd = 1.3f;
                        true_damage_hero(0.4f, "the Reaper");
                    }
                });
            }
        }
    }
}

void World::mut_on_enemy_melee(Enemy& e) {
    if (has_mut("Bloodmoon") && e.hp < e.max_hp)
        e.hp = std::min(e.max_hp, e.hp + std::max(1, (int)(e.max_hp * BLOOD_HEAL)));
}

void World::mut_on_player_hit(int dmg) {
    if (!has_mut("Thorns") || dmg <= 0 || !hero.alive) return;
    float mx = (float)hero.max_hp;
    float back = std::min((float)dmg * THORN_SHARE, mx * THORN_HIT);
    back = std::min(back, mx * THORN_SEC - hero.thb);
    if (back < 1.0f) return;
    hero.thb += back;
    true_damage_hero(back / mx, "thorns");
}

void World::mut_on_kill(const Enemy& e) {
    if (mutator.empty()) return;
    bool plain = !e.boss && e.k != 'Q' && !e.minion && !e.stk;
    if (has_mut("Bleeding") && hero.alive)
        hero.hp = std::min(hero.max_hp, hero.hp + std::max(1, (int)(hero.max_hp * BLEED_BACK)));
    if (plain && has_mut("Splitter")) {
        for (int s = 0; s < 2; s++) {
            spawn_minion(e.k, e.x, e.y);
            Enemy& t = enemies.back();
            t.name = "Lesser " + e.name;
            t.max_hp = std::max(1, (int)(e.max_hp * 0.4f)); t.hp = t.max_hp;
            t.atk = std::max(1, (int)std::lround(e.atk * 0.6f));
            t.chase = true;
        }
    }
    if (plain && has_mut("Vengeful")) {
        spawn_minion('E', e.x, e.y);
        Enemy& t = enemies.back();
        t.name = "Vengeful Spirit";
        t.spd = 3.4f; t.chase = true;
    }
    if (e.stk) {
        for_each_hero_pid([&](int pid) {
            if (!hero.alive) return;
            int r = 4 + (rng.randf() < 0.2f ? 1 : 0);
            Gear g = make_item(rng.below(SLOT_N), r);
            if (!give_gear(g)) {
                Item drop{}; drop.k = 'G'; drop.x = hero.x; drop.y = hero.y; drop.gear = g; drop.owner_pid = pid;
                items.push_back(drop);
            }
        });
        log_line = "You slew The Hunter";
    }
}

bool World::mut_silenced() {
    if (!has_mut("Silence")) return false;
    if ((int)(time_s * 2.0f) != (int)(hero.sil_t * 2.0f)) {
        hero.sil_t = time_s;
        spawn_float(hero.x, hero.y - 0.6f, "SILENCED", 3);
    }
    return true;
}

float World::mut_drop_mult() const { return has_mut("Silence") ? 2.0f : 1.0f; }
float World::mut_luck() const { return has_mut("Doom Clock") ? 60.0f : 0.0f; } // DOOM_LUCK

float World::mut_xp_mult() const {
    float m = 1.0f;
    if (mutator == "Darkness" || mutator == "Swarm") m += 0.3f;
    else if (mutator == "Frenzy") m += 0.4f;
    else if (mutator == "Brittle" || mutator == "Ironhide") m += 0.5f;
    for (const char* k : {"Bloodmoon", "Drought", "Mirror"}) if (has_mut(k)) m += 0.6f;
    for (const char* k : {"Vengeful", "Bleeding"}) if (has_mut(k)) m += 0.5f;
    for (const char* k : {"Splitter", "Leech Floor"}) if (has_mut(k)) m += 0.4f;
    if (has_mut("Glass Cannon")) m += 0.7f;
    return m;
}

float World::mut_gold_mult() const {
    float m = 1.0f;
    if (mutator == "Gold Rush") m += 1.0f;
    else if (mutator == "Ironhide") m += 0.5f;
    if (has_mut("Splitter")) m += 0.4f;
    if (has_mut("Thorns")) m += 0.5f;
    if (has_mut("Collapse")) m += 0.8f;
    return m;
}
