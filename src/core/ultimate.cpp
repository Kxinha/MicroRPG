// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Class passives (always on) and the ultimate (F), filled by hits and kills.
// port: world.gd _class_passive, _charge_ult, cast_ult, _ult_strike, PASSIVES, ULTS.
// Ranks and Empowers come from talents.cpp. Single player: party heals and revives touch the hero only.
#include "world.h"

#include <algorithm>
#include <cmath>

namespace {
constexpr float TAU = 6.2831853f;
constexpr int ULT_MAX = 100;
constexpr int ARMY_MAX = 6;
} // namespace

const char* ult_name(const std::string& cls) {
    if (cls == "Rogue") return "Blade Storm";
    if (cls == "Mage") return "Meteor Shower";
    if (cls == "Paladin") return "Divine Light";
    if (cls == "Ranger") return "Arrow Storm";
    if (cls == "Shaman") return "Spirit Surge";
    if (cls == "Summoner") return "Bone Army";
    if (cls == "Cleric") return "Resurrection";
    return "Earthsplitter";
}

// port: Blood Rage, Backstab, Shatter, Long Shot, Righteous Blow, Static, Grace (Soul Eater is in award_kill)
int World::class_passive(Enemy& e, int dmg) {
    hero.hits = (hero.hits + 1) % 60;
    int n = hero.hits;
    const std::string& c = hero.cls;
    if (c == "Warrior") return (int)(dmg * (1.0f + 0.4f * (1.0f - clampf((float)hero.hp / std::max(1, hero.max_hp), 0.0f, 1.0f))));
    if (c == "Rogue") {
        if (!e.chase || e.stun_t > 0 || hero.hide_t > 0) {
            spawn_float(e.x, e.y - 0.5f, "BACKSTAB!", 4);
            return (int)(dmg * 1.6f);
        }
        if (e.psn_t > 0) return (int)(dmg * 1.35f); // poison opens the way
    } else if (c == "Mage") {
        if (e.burn_t > 0 || e.stun_t > 0 || e.slow_t > 0) return (int)(dmg * 1.5f);
    } else if (c == "Ranger") {
        float d = V2{e.x - hero.x, e.y - hero.y}.len();
        return (int)(dmg * (1.0f + 0.4f * clampf((d - 1.5f) / 5.0f, 0.0f, 1.0f)));
    } else if (c == "Paladin") {
        if (n % 4 == 0) {
            V2 origin{hero.x, hero.y};
            for_each_ally_near(origin, 6.0f, true, true, [&](int) {
                heal_hero(std::max(1, (int)(hero.max_hp * 0.03f * deep_heal())), true);
            });
            slashes.push_back({.x = e.x, .y = e.y, .rad = 0.9f, .t = 0.25f, .crit = false, .fx = 'h'});
            return dmg * 2;
        }
    } else if (c == "Shaman") {
        if (n % 5 == 0) {
            int left = 2;
            for (Enemy& o : enemies) {
                if (left == 0) break;
                if (o.id == e.id || o.hp <= 0 || V2{o.x - e.x, o.y - e.y}.len() > 3.5f || !has_los(e.x, e.y, o.x, o.y)) continue;
                left--;
                int hurt = std::max(1, (int)(dmg * 0.6f));
                o.hp -= hurt; o.flash = 0.14f; o.last_pid = active_pid; o.chase = true; o.asleep = false; // the dead are swept later
                slashes.push_back({o.x, o.y, 0.5f, 0.25f, true});
                spawn_float(o.x, o.y, "-" + std::to_string(hurt), 0);
            }
        }
    } else if (c == "Cleric") {
        if (n % 3 == 0) {
            V2 origin{hero.x, hero.y};
            int hurt_pid = -1;
            float best_r = 1.0f;
            for_each_ally_near(origin, 8.0f, true, true, [&](int pid) {
                float r = (float)hero.hp / (float)std::max(1, hero.max_hp);
                if (r < best_r) { best_r = r; hurt_pid = pid; }
            });
            if (hurt_pid > 0) {
                with_hero_pid(hurt_pid, [&]() {
                    heal_hero(std::max(1, (int)(hero.max_hp * 0.04f * deep_heal())), true);
                });
            }
        }
    }
    return dmg;
}

// port: fills with hits and kills, kept between floors; the ring power adds resonance
void World::charge_ult(int amount) {
    int before = hero.ult;
    float reso = (float)gpow("ring") + et.ult + 30.0f * aug_n(6, AUG_QUICK); // Quick Empower on the ultimate
    if (reso > 0) {
        float f = hero.ult_f + amount * reso / 100.0f;
        amount += (int)f;
        hero.ult_f = f - (int)f;
    }
    hero.ult = std::min(ULT_MAX, before + amount);
    if (before < ULT_MAX && hero.ult >= ULT_MAX) spawn_float(hero.x, hero.y - 0.8f, "ULTIMATE READY!", 1);
}

// port: hits the nearest visible enemies around the hero (need_los false = around corners too)
void World::ult_strike(float rad, float mult, int max_hits, bool need_los) {
    std::vector<std::pair<float, int>> found;
    for (const Enemy& e : enemies) {
        float d = V2{e.x - hero.x, e.y - hero.y}.len();
        if (e.hp > 0 && d <= rad && (!need_los || has_los(hero.x, hero.y, e.x, e.y))) found.push_back({d, e.id});
    }
    std::sort(found.begin(), found.end());
    if ((int)found.size() > max_hits) found.resize((size_t)max_hits);
    for (auto& f : found)
        for (Enemy& e : enemies)
            if (e.id == f.second && e.hp > 0) {
                slashes.push_back({e.x, e.y, 1.4f, 0.3f, true});
                hit_enemy(e, (int)(hero.atk * mult), true, V2{e.x - hero.x, e.y - hero.y}.norm());
                break;
            }
}

// port: cast_ult
bool World::cast_ult() {
    if (!hero.alive || is_safe || hero.ult < ULT_MAX) return false;
    if (mut_silenced()) return false;
    std::string up = ult_name(hero.cls);
    for (char& ch : up) ch = (char)std::toupper((unsigned char)ch);
    spawn_float(hero.x, hero.y - 0.8f, up + "!", 1);
    const std::string& c = hero.cls;
    V2 at{hero.x, hero.y};
    float m = ab_m(6), area = ab_a(6), lng = ab_t(6);
    int more = ab_more_of(ab_up(6));
    if (c == "Rogue") {
        hero.invuln = std::max(hero.invuln, 1.5f);
        ult_strike(5.5f * area, 3.5f * m, 10 + more * 2, false);
        for (Enemy& e : enemies) // and the blades were poisoned
            if (e.hp > 0 && V2{e.x - hero.x, e.y - hero.y}.len() <= 5.5f * area) envenom(e, 6.0f * lng, 1.0f * m);
    } else if (c == "Mage") { // meteors on the closest enemies, each leaves burning ground
        std::vector<std::pair<float, V2>> found;
        for (const Enemy& e : enemies) {
            float d = V2{e.x - hero.x, e.y - hero.y}.len();
            if (e.hp > 0 && d <= 7.5f * area && has_los(hero.x, hero.y, e.x, e.y)) found.push_back({d, V2{e.x, e.y}});
        }
        std::sort(found.begin(), found.end(), [](auto& a, auto& b) { return a.first < b.first; });
        if (found.size() > (size_t)(8 + more * 2)) found.resize((size_t)(8 + more * 2));
        for (auto& f : found) {
            V2 spot = f.second;
            slashes.push_back({.x = spot.x, .y = spot.y, .rad = 1.6f * area, .t = 0.45f, .crit = true, .fx = 'f'});
            for (Enemy& o : enemies)
                if (o.hp > 0 && V2{o.x - spot.x, o.y - spot.y}.len() <= 1.6f * area && has_los(spot.x, spot.y, o.x, o.y)) {
                    ignite(o, 3.0f * lng, 0.5f * m);
                    hit_enemy(o, (int)(hero.atk * 2.2f * m), true, V2{o.x - spot.x, o.y - spot.y}.norm());
                }
            add_ground(GroundKind::Fire, spot, 6.0f * lng, std::max(1, (int)(hero.atk * 0.5f * m)), 1.4f * area).nu = true;
        }
    } else if (c == "Cleric") {
        for_each_hero_pid([&](int) {
            bool was_down = !hero.alive;
            hero.alive = true;
            hero.rev_t = 0.0f;
            hero.hp = hero.max_hp;
            hero.invuln = std::max(hero.invuln, 2.0f * lng);
            hero.poison_t = 0; hero.slow_t = 0; hero.doom_t = 0;
            hero.renew_t = std::max(hero.renew_t, 8.0f * lng);
            hero.rage_t = std::max(hero.rage_t, 8.0f * lng);
            if (was_down) spawn_float(hero.x, hero.y - 0.8f, "REVIVED!", 2);
        });
        ult_strike(4.0f * area, 1.5f * m, 99, true);
    } else if (c == "Paladin") {
        for_each_hero_pid([&](int) {
            bool was_down = !hero.alive;
            hero.alive = true;
            hero.rev_t = 0.0f;
            int heal = std::max(1, (int)((float)hero.max_hp * 0.6f * m));
            hero.hp = was_down ? std::min(hero.max_hp, heal) : std::min(hero.max_hp, hero.hp + heal);
            hero.invuln = std::max(hero.invuln, 3.0f * lng);
            hero.ward_t = std::max(hero.ward_t, 10.0f * lng);
            hero.poison_t = 0; hero.slow_t = 0; hero.doom_t = 0;
            if (was_down) spawn_float(hero.x, hero.y - 0.8f, "REVIVED!", 2);
        });
        ult_strike(3.0f * area, 1.5f * m, 99, true);
    } else if (c == "Ranger") {
        for (int k = 0; k < 24; k++) {
            float a = k * TAU / 24;
            shots.push_back({hero.x, hero.y, std::cos(a) * 8.0f, std::sin(a) * 8.0f, 1.3f, (int)(hero.atk * 2.0f * m), true, true});
            shots.back().look = 'a';
            shots.back().owner_pid = active_pid;
        }
        add_ground(GroundKind::Rain, at, 6.0f * lng, std::max(1, (int)(hero.atk * 1.2f * m)), 4.0f * area).nu = true; // then a storm of arrows
    } else if (c == "Shaman") {
        float fet = 1.0f + gpow("Fetish") / 100.0f;
        for (int k = 0; k < 4; k++) {
            V2 tp = at + V2{std::cos(k * TAU / 4), std::sin(k * TAU / 4)} * 1.3f;
            if (!can_stand(tp.x, tp.y)) tp = at;
            Minion t;
            t.mk = "totem"; t.x = tp.x; t.y = tp.y; t.t = t.life = 10.0f * lng * fet; t.cd = k * 0.15f;
            t.dmg = (int)(hero.atk * 1.5f * m) + 1; t.army = true; t.r = 3.5f * area; t.m = m;
            t.owner_pid = active_pid;
            minions.push_back(t);
        }
    } else if (c == "Summoner") {
        int my_opid = active_pid;
        std::erase_if(minions, [&](const Minion& t) { return t.army && t.owner_pid == my_opid; }); // only the last army goes
        int army = ARMY_MAX + more * 2;
        float phyl = 1.0f + gpow("Phylactery") / 100.0f;
        float dur_hp = 1.0f + std::max(0.0f, lng - 1.0f) * 0.625f;
        for (int k = 0; k < army; k++) {
            V2 sp = at + V2{std::cos(k * TAU / army), std::sin(k * TAU / army)} * 1.0f;
            if (!can_stand(sp.x, sp.y)) sp = at;
            Minion t;
            t.mk = "skel"; t.x = sp.x; t.y = sp.y; t.t = t.life = 99; t.cd = k * 0.1f; t.army = true;
            t.dmg = std::max(3, (int)(hero.atk * 1.1f * m * phyl));
            t.hp = t.mhp = std::max(5, (int)(hero.max_hp * 0.35f * m * phyl * dur_hp));
            t.area = std::clamp(area, 0.5f, 3.0f);
            t.dur = std::clamp(lng, 0.5f, 3.0f);
            t.owner_pid = active_pid;
            minions.push_back(t);
        }
    } else { // Warrior: Earthsplitter
        slashes.push_back({hero.x, hero.y, 3.4f * area, 0.3f, true});
        ult_strike(3.4f * area, 3.0f * m, 99, true);
    }
    hero.ult = 0; // after the hits, so an ultimate never recharges itself
    sweep_dead();
    return true;
}
