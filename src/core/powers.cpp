// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// What the powers of Legendary+ gear do. port of world.gd gpow, dot_power, ignite and _weapon_power.
// Armor powers (Leather, Helm, Shield, Buckler, Phoenix) are in damage_hero, Hood in eff_crit,
// Talisman in potion_heal, Cloak in the hero speed (world.cpp / gear.cpp).
#include <algorithm>
#include <cmath>
#include "world.h"

int World::gpow(std::string_view kind) const {
    for (const Gear& g : hero.gear)
        if (g.kind == kind) return items::power(kind, g.tier);
    return 0;
}

int World::dot_power() const { return hero.atk + gear_stat("atk") + hero.m_atk; } // port: dot_power with the attack mastery

void World::ignite(Enemy& e, float secs, float mult) {
    int d = std::max(1, (int)(dot_power() * mult * attr_mult(AT_ELEMX)));
    if (e.burn_t <= 0 || d > e.burn_d) e.burn_d = d;
    e.burn_t = std::max(e.burn_t, secs);
    e.last_pid = active_pid;
}

// Enemies that the Flail's Judgment hurts more: undead and demons (and every boss)
static bool unholy(char k) {
    const char* list = "AHVRLDEZcdmqr";
    for (const char* c = list; *c; c++) if (*c == k) return true;
    return k == 'B';
}

int World::weapon_power(Enemy& e, const std::string& kind, int v, int dmg, bool crit) {
    float dist = V2{e.x - hero.x, e.y - hero.y}.len();
    auto plus = [&]() { return dmg + dmg * v / 100; };
    if (kind == "Sword") { if (rng.below(100) < v) ignite(e, 3.0f, 0.2f); }
    else if (kind == "Axe") { if (e.hp < e.max_hp * 0.4f) return plus(); }
    else if (kind == "Spear") { if (e.boss || e.elite) return plus(); }
    else if (kind == "Dagger") { if (crit) hero.hp = std::min(hero.max_hp, hero.hp + std::max(1, (int)(v * deep_heal()))); }
    else if (kind == "Hammer") {
        if (!e.boss && rng.below(100) < v) { e.cd = std::max(e.cd, 1.2f); spawn_float(e.x, e.y - 0.4f, "STUN", 0); }
    }
    else if (kind == "Crossbow") { if (e.hp >= e.max_hp) return plus(); }
    else if (kind == "Bow") {
        for (Enemy& o : enemies) {
            if (o.id == e.id || o.hp <= 0 || V2{o.x - e.x, o.y - e.y}.len() > 2.5f) continue;
            int hurt = std::max(1, dmg * v / 100);
            o.hp -= hurt; o.flash = 0.14f; o.last_pid = active_pid; o.chase = true; o.asleep = false;
            spawn_float(o.x, o.y, "-" + std::to_string(hurt), 0);
            break;
        }
    }
    else if (kind == "Greatsword") { if (crit) return plus(); }
    else if (kind == "Katana") { if (rng.below(100) < v) { spawn_float(e.x, e.y - 0.4f, "TWICE", 0); return dmg * 2; } }
    else if (kind == "Wand") {
        if (!e.boss && rng.below(100) < v) { e.cd = std::max(e.cd, 1.0f); spawn_float(e.x, e.y - 0.4f, "FROZEN", 0); }
    }
    else if (kind == "Flail") { if (unholy(e.k)) return plus(); }
    else if (kind == "Longbow") { if (dist >= 4.0f) return plus(); }
    else if (kind == "Club") { // Ancestral Mend: heals the most hurt ally near you
        V2 origin{hero.x, hero.y};
        int hurt_pid = -1;
        float best_r = 1.0f;
        for_each_ally_near(origin, 7.0f, true, true, [&](int pid) {
            float r = (float)hero.hp / (float)std::max(1, hero.max_hp);
            if (r < best_r) { best_r = r; hurt_pid = pid; }
        });
        if (hurt_pid > 0) {
            with_hero_pid(hurt_pid, [&]() {
                heal_hero(std::max(1, hero.max_hp * v / 100), true);
            });
        }
    }
    else if (kind == "Maul") {
        if (rng.below(100) < v) {
            spawn_float(e.x, e.y - 0.5f, "QUAKE", 1);
            slashes.push_back({e.x, e.y, 1.6f, 0.3f, true});
            for (Enemy& o : enemies)
                if (!o.boss && V2{o.x - e.x, o.y - e.y}.len() < 1.8f) o.stun_t = std::max(o.stun_t, 0.9f);
        }
    }
    else if (kind == "Poleaxe") { if (enemy_has_affix(e, "Armored") || e.shd > 0 || e.stun_t > 0 || e.ai == Ai::Shield) return plus(); }
    else if (kind == "Halberd") { if (dist >= 1.4f) return plus(); }
    else if (kind == "Mace") {
        if (rng.below(100) < v) { // port: Arms.shred(e, 0.25, 4.0)
            e.shred_m = std::max(e.shred_t > 0 ? e.shred_m : 0.0f, 0.25f);
            e.shred_t = std::max(e.shred_t, 4.0f);
        }
    }
    else if (kind == "Knuckles") {
        hero.knuckle_n = (hero.knuckle_n + 1) % 5;
        if (hero.knuckle_n == 0) return plus();
    }
    else if (kind == "Shortsword") {
        for (const Enemy& o : enemies)
            if (o.id != e.id && V2{o.x - e.x, o.y - e.y}.len() < 2.0f) return dmg;
        return plus();
    }
    else if (kind == "Scythe") {
        int skels = 0;
        for (const Minion& m : minions)
            if (m.hp > 0 && !m.merc && m.owner_pid == active_pid && (m.mk == "skel" || m.mk == "archer")) skels++;
        if (skels > 0) return dmg + dmg * (v * skels) / 100;
    }
    return dmg;
}
