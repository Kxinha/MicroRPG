// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The rules of a running floor: hero, combat, enemies, pickups, doors and stairs.
// Ported from world.gd where marked "port"; parts marked "TEMP" are stand-ins until the real port.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <deque>
#include "arms.h"
#include "world.h"

// ---------- numbers (port of world.gd) ----------

float World::hp_scale() const {
    float fl = (float)floor_num;
    if (fl <= 60.0f) return std::pow(1.035f, fl - 1.0f);
    return std::pow(1.035f, 59.0f) * std::pow(fl / 60.0f, 0.75f);
}
float World::depth_hp() const {
    if (floor_num <= 50) return 1.0f;
    return 1.0f + 0.04f * (float)(std::min(floor_num, 100) - 50) + 0.004f * (float)std::max(0, floor_num - 100);
}
float World::depth_atk() const {
    if (floor_num <= 50) return 1.0f;
    return 1.0f + 0.025f * (float)(std::min(floor_num, 100) - 50) + 0.002f * (float)std::max(0, floor_num - 100);
}
float World::deep_atk(float base, float per_floor, float growth) const {
    float fl = (float)std::min(floor_num, 100);
    float v = (base + fl * per_floor) * (1.0f + fl * growth);
    return floor_num <= 100 ? v : v * std::pow((float)floor_num / 100.0f, 1.55f);
}
float World::boss_life() const { return lerpf(4.0f, 10.0f, clampf((floor_num - 5) / 35.0f, 0.0f, 1.0f)); }
float World::boss_might() const { return lerpf(1.3f, 2.0f, clampf((floor_num - 5) / 35.0f, 0.0f, 1.0f)); }
float World::chip_damage() const { return clampf(0.25f + (float)floor_num * 0.0015f, 0.25f, 0.38f); }
// port: potions, life steal and regen fade after floor 30
float World::deep_heal() const { return clampf(1.0f - (float)(floor_num - 30) * 0.0095f, 0.35f, 1.0f); }
// port: early monsters are weak, 0 at floor 1, 1 from floor 20 on
float World::early01(int fl) const { return clampf((float)(fl - 1) / 20.0f, 0.0f, 1.0f); }
// port: less gold on the first floors, 1 from floor 40 on
float World::early_loot(int fl) const { return clampf(0.35f + (float)(fl - 1) / 60.0f, 0.35f, 1.0f); }
// port: long exponential curve
int World::xp_for_next(int lv) const { return (int)(25.0 * std::pow((double)lv, 1.85)); }
// port: the level the floor expects (shown to the player, the stairs do not check it in Godot either)
int World::req_level_for_next() const { return is_safe ? 1 : std::max(1, 1 + (int)(floor_num * 0.85)); }
// port: max(8 + 2 lv, 30% life), weaker deep down
int World::potion_heal() const {
    float mult = (mutator == "Brittle" ? 0.5f : 1.0f) * (biome_idx() == VOID_BIOME ? 0.5f : 1.0f) * (mode == "DAILY" ? 0.6f : 1.0f) * (1.0f + et.heal / 100.0f);
    return std::max(1, (int)(std::max((float)(8 + hero.lv * 2), hero.max_hp * 0.3f) * deep_heal() * (1.0f + gpow("Talisman") / 100.0f) * mult));
}

// port: world.gd _grant_xp, every level gives +4 life (full heal), +1 attack and a point
void World::grant_xp(int amount) {
    hero.xp += amount;
    while (hero.xp >= xp_for_next(hero.lv)) {
        hero.xp -= xp_for_next(hero.lv);
        hero.lv++;
        hero.tp++;
        hero.max_hp += 4 + (int)et.hplv;
        armor_life();
        hero.hp = hero.max_hp;
        if (!uses_fury()) hero.max_mp += 2;
        refill();
        hero.atk += 1;
        spawn_float(hero.x, hero.y - 0.4f, "LEVEL " + std::to_string(hero.lv), 2);
        log_line = "You reached level " + std::to_string(hero.lv);
    }
}

int World::embers_waiting() const {
    int n = 0;
    for (const EmberGain& g : ember_out) n += g.n;
    return n;
}

// port: world.gd _award_boss_relic, one of four lasting gifts
void World::award_boss_relic() {
    hero.relics++;
    switch (rng.below(4)) {
    case 0: hero.max_hp += 8; armor_life(); hero.hp = hero.max_hp; spawn_float(hero.x, hero.y - 0.6f, "TITAN CORE +8 LIFE", 1); break;
    case 1: hero.ls = std::min(0.5f, hero.ls + 0.02f); spawn_float(hero.x, hero.y - 0.6f, "BLOOD GEM +2% LEECH", 1); break;
    case 2: hero.atk += 2; spawn_float(hero.x, hero.y - 0.6f, "WAR CREST +2 ATK", 1); break;
    default: hero.spd = std::min(spd_cap(), hero.spd + 0.1f); spawn_float(hero.x, hero.y - 0.6f, "WIND FEATHER +SPEED", 1); break;
    }
}

// port: world.gd _award_enemy_kill — every drop (gold, gear, gems, relics, scrolls) is for every living hero
void World::award_kill(const Enemy& e) {
    bool is_b = e.boss, is_el = e.elite, is_min = e.minion, is_gob = e.k == 'Q';
    int killer_pid = active_pid;
    if (et.onkill > 0 && hero.alive) hero.hp = std::min(hero.max_hp, hero.hp + std::max(1, (int)(hero.max_hp * et.onkill / 100.0f))); // Bloodthirst
    hero.kills++;
    if (is_b) zones.clear(); // port: no unfair hits after the fight
    charge_ult(is_b ? 30 : is_min ? 2 : is_el ? 12 : 7);
    if (hero.cls == "Summoner") hero.mp = std::min(hero.max_mp, hero.mp + hero.max_mp * 0.06f); // Soul Eater
    int well = gpow("Staff");
    if (well > 0 && !uses_fury()) hero.mp = std::min(hero.max_mp, hero.mp + (float)well); // the Staff power
    hero.combo = std::min(5, hero.combo + 1);
    hero.combo_t = 5.5f;

    V2 at{e.x, e.y};
    // Shared XP and per-hero instanced gold drops for every living hero in the party
    for_each_hero_pid([&](int pid) {
        if (!hero.alive) return;
        float asc_mult = 1.0f + (float)hero.asc * 0.15f;
        float combo_mult = (1.0f + (float)std::max(0, hero.combo - 1) * 0.10f) * asc_mult * (is_min ? 0.3f : 1.0f);
        float xp_gear = 1.0f + (gear_mod(M_XP) + std::min(100, gear_stat("xp"))) / 100.0f;
        float gold_gear = 1.0f + (gear_mod(M_GOLD) + std::min(100, gear_stat("gold"))) / 100.0f;
        int xp_gain = round_i((is_b ? 25.0 + floor_num * 6 : 6.0 + floor_num * 2.5) * (is_el ? 1.6 : 1.0) * (double)combo_mult * (double)xp_gear * (double)mut_xp_mult() * (double)curse_xp_mult() * (double)pact_xp_mult() * (double)biome_pay() * (1.0 + (double)et.xp / 100.0));
        int g_gain = round_i((is_b ? 30.0 + floor_num * 7 : 3.0 + floor_num * 2) * (is_el ? 1.6 : 1.0) * (double)combo_mult * (double)gold_gear * (double)mut_gold_mult() * (double)curse_gold_mult() * (double)pylon_gold_mult() * (double)pact_gold_mult() * (double)biome_pay() * (1.0 + (double)et.gold / 100.0));
        if (is_gob) g_gain *= 8;
        if (floor_num < 20 && !is_b) { // packed first floors: each monster pays a bit less
            xp_gain = std::max(1, round_i(xp_gain * (0.6f + 0.4f * early01(floor_num))));
            g_gain = std::max(1, round_i(g_gain * early_loot(floor_num)));
        }
        grant_xp(xp_gain);
        drop_gold(at, g_gain, pid);
    });

    // Shared scroll on the floor (each hero who doesn't know it can learn it independently)
    if (!is_min) maybe_scroll(at, is_b ? 0.35f : is_el ? 0.04f : 0.004f); // port: 6.5.0 scrolls

    // Per-hero gear, gems, and boss relics for every living hero in the party
    for_each_hero_pid([&](int pid) {
        if (!hero.alive) return;
        if (is_b) { // port: boss loot, more from the lords and deep down, a Soul Ember from Nhal'Zeth and 1% on floors ending in 9
            hero.boss_kills++;
            if (e.boss_kind == ARCHDEMON) { stat_add("arch", 1); if (party.empty()) stat_add("arch_solo", 1); }
            if (e.boss_kind >= FIRST_ELDER && e.boss_kind < VOID_WARDEN) stat_add("elder", 1);
            if (e.boss_kind == VOID_LORD) { stat_add("unmaker", 1); if (party.empty()) stat_add("unmaker_solo", 1); }
            if (!e.affix.empty() && !e.affix2.empty()) stat_add("boss2", 1);
            bool lord = e.boss_kind == ARCHDEMON, unmaker = e.boss_kind == VOID_LORD;
            bool elder = e.boss_kind >= FIRST_ELDER && e.boss_kind < VOID_WARDEN;
            int pieces = (unmaker ? 7 : lord ? 5 : biome_idx() == VOID_BIOME ? 3 : (elder || biome_idx() == HELL_BIOME) ? 2 : 1) + (int)et.bossdrop;
            bool ancient = floor_num % 25 == 0 || lord || elder || cursed_stretch();
            for (int n = 0; n < pieces; n++) roll_gear_drop(ancient ? Source::Ancient : Source::Boss, at);
            try_gem_drop(floor_num % 25 == 0 || cursed_stretch() ? Source::Ancient : Source::Boss);
            if (unmaker) {
                if (pid == 1) ember_out.push_back({1, "Nhal'Zeth the Unmaker fell on floor " + std::to_string(floor_num), "boss"});
                spawn_float(hero.x, hero.y - 1.6f, "SOUL EMBER!", 1);
            }
            award_boss_relic();
            if (pid == 1 && floor_num % 10 == 9 && rng.randf() < EMBER_CHANCE * (1.0f + et.ember / 100.0f)) {
                ember_out.push_back({1, e.name + " dropped it on floor " + std::to_string(floor_num), "boss"});
                spawn_float(hero.x, hero.y - 1.2f, "SOUL EMBER!", 1);
                log_line = "You found a Soul Ember";
            }
        } else if (is_gob) {
            roll_gear_drop(Source::Prize, at);
            try_gem_drop(Source::Prize);
        } else if (!is_min) {
            try_gear_drop(is_el ? Source::Elite : Source::Enemy, at);
            try_gem_drop(is_el ? Source::Elite : Source::Enemy);
        }
    });

    // Aspect on-kill effects (on the hero that landed the kill)
    if (int bb = asp("bloodbath"); bb > 0 && hero.alive)
        hero.hp = std::min(hero.max_hp, hero.hp + std::max(1, hero.max_hp * bb / 100));
    if (asp("momentum") > 0) { hero.mom_n = std::min(10, hero.mom_n + 1); hero.mom_t = 5.0f; }
    if (int si = asp("siphon"); si > 0) {
        float mx = uses_fury() ? 100.0f : hero.max_mp;
        hero.mp = std::min(mx, hero.mp + mx * (float)si / 100.0f);
    }
    if (int sw = asp("swift"); sw > 0 && rng.below(100) < sw) hero.dash_cd = 0;
    if (int mi = asp("midas"); mi > 0 && rng.below(100) < mi)
        drop_gold(at, std::max(5, 10 + floor_num * 3), killer_pid);
    if (int ch = asp("chain"); ch > 0 && !e.minion) {
        int burst = std::max(1, e.max_hp * ch / 100);
        for (Enemy& o : enemies)
            if (o.id != e.id && o.hp > 0 && std::hypot(o.x - e.x, o.y - e.y) < 2.5f) o.hp -= burst;
    }
}

// ---------- queries ----------

bool World::boss_alive() const {
    for (const Enemy& e : enemies) if (e.boss && e.hp > 0) return true;
    return false;
}
int World::enemies_left() const { return std::clamp(need_kills - floor_kills, 0, (int)enemies.size()); }

// port: never softlock, clearing every enemy always opens the stairs
bool World::stairs_unlocked() const {
    if (won || (goal_floor() > 0 && floor_num >= goal_floor())) return false;
    if (is_safe) return true;
    if (runes_left() > 0) return false;
    return enemies.empty() || (floor_kills >= need_kills && !boss_alive());
}

// port: sight of the hero on lit and dark floors
int World::sight() const {
    int v = dark ? std::max(3, hero.vis - 2) : std::min(14, hero.vis + 5);
    return (!is_safe && curse_has("gloom")) ? std::min(v, 1) : v;
}

// port: the four corners of a body must be free
bool World::can_stand(float x, float y) const {
    int x0 = (int)std::floor(x - P_RAD), x1 = (int)std::floor(x + P_RAD);
    int y0 = (int)std::floor(y - P_RAD), y1 = (int)std::floor(y + P_RAD);
    if (x0 < 0 || y0 < 0 || x1 >= map.w || y1 >= map.h) return false;
    return !map.solid(x0, y0) && !map.solid(x1, y0) && !map.solid(x0, y1) && !map.solid(x1, y1);
}

// Walks the tiles between two points; walls and closed doors block. The target tile itself never
// blocks (port: so a door or wall is seen before passing it).
bool World::has_los(float ax, float ay, float bx, float by) const {
    float dx = bx - ax, dy = by - ay;
    float dist = std::sqrt(dx * dx + dy * dy);
    int steps = (int)(dist * 4.0f) + 1;
    int tx = (int)std::floor(bx), ty = (int)std::floor(by);
    for (int i = 1; i < steps; i++) {
        float t = (float)i / (float)steps;
        int cx = (int)std::floor(ax + dx * t), cy = (int)std::floor(ay + dy * t);
        if (cx == tx && cy == ty) break;
        if (map.solid(cx, cy)) return false;
    }
    return true;
}

// ---------- movement ----------

void World::move_body(float& x, float& y, float dx, float dy) {
    // one axis at a time, so a body slides along walls
    if (can_stand(x + dx, y)) x += dx;
    if (can_stand(x, y + dy)) y += dy;
}

void World::spawn_float(float x, float y, std::string text, int kind) {
    floats.push_back({x, y, 0.9f, std::move(text), kind});
}

// ---------- hero ----------

// port: main.gd _draw projectiles, which picture a weapon shot gets (only drawn)
char shot_look(const std::string& wt, const std::string& cls) {
    if (wt == "Bow" || wt == "Longbow") return 'a';
    if (wt == "Crossbow" || wt == "Dagger" || wt == "Spear" || wt == "Throwing") return 'b';
    if (wt == "Hammer" || cls == "Cleric") return 's';
    return 'r';
}

// port: the attack part of world.gd _tick_players: a shot, or a melee blow (two with a weapon in each hand)
void World::hero_attack() {
    std::string wt = weapon_type();
    const WeaponDef* wd = weapon_def(wt);
    if (!wd) wd = weapon_def("Sword");
    hero.cd = wd->cd * dual_cd_mult() * (hero.daz_t > 0.0f ? 1.25f : 1.0f) / (fury_full() ? 1.25f : 1.0f) / (hero.haste_t > 0 ? 1.25f : 1.0f) / (hero.wind_t > 0 ? 1.1f : 1.0f) / attr_speed_mult(wd->ranged) / (1.0f + et.aspd / 100.0f);
    float dmg = hero.atk * wd->mult * dual_main_mult(); // port: base_dmg; Strength / Agility and Glass Cannon come in hit_enemy
    bool crit = rng.randf() < eff_crit();
    if (crit) dmg *= crit_mult();
    if (wd->ranged) { // port: a bolt or an arrow flies from the hero
        V2 f = V2{hero.fx, hero.fy}.norm();
        float base = std::atan2(f.y, f.x);
        auto fire = [&](float ang) {
            V2 d{std::cos(ang), std::sin(ang)};
            shots.push_back({hero.x + d.x * 0.4f, hero.y + d.y * 0.4f, d.x * wd->pspd, d.y * wd->pspd, wd->life,
                             (int)std::round(dmg), true, crit, wd->cd});
            shots.back().look = shot_look(wt, hero.cls);
            shots.back().owner_pid = active_pid;
        };
        fire(base);
        if (weapon_type() == "Throwing" && gpow("Throwing") > 0 && rng.below(100) < gpow("Throwing")) {
            fire(base - 0.22f); fire(base + 0.22f);
        }
        if (gpow("Quiver") > 0 && rng.below(100) < gpow("Quiver")) fire(base + 0.10f);
        return;
    }
    int landed = melee_blow(wt, *wd, dmg, crit, 0);
    if (dual_active()) { // port: 6.3.0 the off hand swings the other way, a second blow with its own weapon
        const std::string owt = hero.gear[OFF].kind;
        if (const WeaponDef* od = weapon_def(owt)) {
            float odmg = hero.atk * dual_off_mult() * (crit ? crit_mult() : 1.0f);
            off_blow = true; // the off hand weapon lands this one: its value, powers and damage type
            landed += melee_blow(owt, *od, odmg, crit, 1);
            off_blow = false;
        }
    }
    gain_fury(wd->cd, landed, crit);
    sweep_dead();
}

// port: world.gd _melee_blow. Its own reach and circle, stops at the first wall, the nearest few
// (blow_targets) inside the swing take it. n = 1 for the off hand. Returns how many it landed on.
int World::melee_blow(const std::string& wt, const WeaponDef& wd, float dmg, bool crit, int n) {
    const V2 face = V2{hero.fx, hero.fy}.norm();
    const float reach = wd.reach, rad = wd.rad;
    float hx = hero.x, hy = hero.y;
    for (float s = 0.1f; s <= reach + 1e-4f; s += 0.1f) {
        float nx = hero.x + face.x * s, ny = hero.y + face.y * s;
        if (map.solid((int)std::floor(nx), (int)std::floor(ny))) break;
        hx = nx; hy = ny;
    }
    Slash blade{hx, hy, rad, 0.15f, crit};
    blade.ox = hero.x; blade.oy = hero.y; blade.swing = wt == "Spear" ? 's' : 'w'; blade.mine = (active_pid == 1); blade.n = n;
    slashes.push_back(blade);
    std::vector<std::pair<float, size_t>> near;
    for (size_t i = 0; i < enemies.size(); i++) {
        const Enemy& e = enemies[i];
        if (e.hp <= 0) continue; // killed by the other hand a moment ago (Godot has already taken it away)
        V2 ev{e.x - hero.x, e.y - hero.y};
        if (!has_los(hero.x, hero.y, e.x, e.y)) continue;
        bool in_swing = ev.len() <= reach + rad * 0.75f && (ev.len() < 0.5f || face.dot(ev.norm()) > 0.5f);
        if (in_swing || V2{e.x - hx, e.y - hy}.len() <= rad) near.push_back({ev.len(), i});
    }
    std::sort(near.begin(), near.end());
    size_t max_t = (size_t)blow_targets();
    if (near.size() > max_t) near.resize(max_t);
    std::vector<size_t> idx;
    for (auto& c : near) idx.push_back(c.second);
    std::sort(idx.rbegin(), idx.rend());
    V2 kb = face * (wt == "Hammer" || wt == "Maul" ? 1.8f : 1.0f);
    for (size_t i : idx) {
        blow_wt = wt; // port: _melee_blow, a basic attack
        hit_enemy(enemies[i], std::max(1, (int)std::round(dmg)), crit, kb);
        blow_wt.clear();
    }
    return (int)idx.size();
}

// port: world.gd _hit_enemy (knockback and life steal; burns, aspects and attributes later)
void World::hit_enemy(Enemy& e, int dmg, bool crit, V2 kb) {
    if (crit && curse_no_crit()) { crit = false; dmg = std::max(1, (int)std::lround((float)dmg / crit_mult())); } // port: Iron, no blow is critical
    const Gear& hand = off_blow ? hero.gear[OFF] : hero.gear[WEAPON];
    // port: eff_dmg = dmg + (the off hand: its value x OFF_POWER x Dual x Ruin, else gear atk) + m_atk - 1
    dmg += (off_blow ? (int)((float)hand.v * 0.45f * attr_mult(AT_DUAL) * curse_gear_mult()) : gear_stat("atk")) + hero.m_atk - 1;
    if (!minion_src) dmg = attr_hit(e, dmg);
    if (hero.rage_t > 0) dmg = (int)(dmg * 1.3f);
    if (hero.spirit_t > 0) dmg = (int)(dmg * 1.15f);
    // Gem/Set +dmg% and Aspect damage multipliers
    int dmg_pct = gear_extra_mod("dmg") + asp("glass") + (int)et.dmg + (int)(pylon_dmg_bonus() * 100.0f);
    if (hero.hp * 2 < hero.max_hp) dmg_pct += asp("berserk");
    if (hero.mom_t > 0 && hero.mom_n > 0) dmg_pct += hero.mom_n * asp("momentum");
    if (hero.elix_t > 0) dmg_pct += asp("elixir");
    if (e.boss) dmg_pct += asp("kingslayer") + (int)et.boss;
    else if (e.elite || deep_or_void_kind(e.k)) dmg_pct += (int)et.elite;
    if (et.exec > 0 && (float)e.hp < (float)e.max_hp * 0.25f) dmg_pct += (int)et.exec; // Executioner
    if (e.stun_t > 0 || e.slow_t > 0 || e.burn_t > 0) dmg_pct += asp("predator");
    if (dmg_pct > 0) dmg = (int)std::lround((float)dmg * (1.0f + (float)dmg_pct / 100.0f));
    if (hero.venom > 0) { hero.venom--; envenom(e, 4.0f, hero.venom_m); } // Poison Blade
    if (enemy_has_affix(e, "Armored")) dmg = std::max(1, (int)(dmg * 0.7f));
    int pw = items::power(hand.kind, hand.tier);
    if (pw > 0) dmg = weapon_power(e, hand.kind, pw, dmg, crit);
    if (e.shred_t > 0) dmg = (int)std::round(dmg * (1.0f + e.shred_m)); // an open armor
    if (!blow_wt.empty()) dmg = arms_on_hit(e, blow_wt, dmg, crit); // port: slash, pierce, blunt of a basic attack only
    dmg = class_passive(e, dmg);
    if (e.k == 'N' && e.face_x * e.face_x + e.face_y * e.face_y > 0.01f && kb.norm().dot(V2{e.face_x, e.face_y}) < -0.3f) {
        dmg = std::max(1, (int)(dmg * 0.2f)); // port: the Shield Knight blocks blows from the side it faces
        spawn_float(e.x, e.y - 0.3f, "BLOCK", 0);
    }
    dmg = elites_absorb(e, dmg);
    if (has_mut("Glass Cannon")) dmg *= 2; // port: Muts.dmg_mult, every hit of the hero
    int real_dmg = dmg;
    e.hp -= real_dmg;
    e.last_pid = active_pid;
    // Culling Edge: execute non-bosses below threshold
    if (int cu = asp("cull"); cu > 0 && !minion_src && !e.boss && e.hp > 0 && e.hp * 100 < e.max_hp * cu) {
        e.hp = 0;
        spawn_float(e.x, e.y - 0.6f, "CULLED!", 1);
    }
    // Starfall: every 12th hit drops a star around
    if (int sf = asp("starfall"); sf > 0 && ground_src == 0 && !minion_src) { // port: _asp_procs, never for minions
        if (++hero.star_n >= 12) {
            hero.star_n = 0;
            int sd = std::max(1, (hero.atk + gear_stat("atk")) * sf / 100);
            slashes.push_back({e.x, e.y, 2.8f, 0.28f, true});
            for (Enemy& o : enemies)
                if (o.hp > 0 && std::hypot(o.x - e.x, o.y - e.y) <= 2.8f) o.hp -= sd;
        }
    }
    if (!minion_src) mut_on_player_hit(real_dmg);
    if (ground_src == 0) charge_ult(1);
    else if (ground_src == 1) { // burning ground and clouds tick fast: a fifth of a point
        hero.ult_g += 0.2f;
        if (hero.ult_g >= 1.0f) { hero.ult_g -= 1.0f; charge_ult(1); }
    }
    std::string wt = weapon_type();
    e.chase = true;
    e.mem_x = hero.x; e.mem_y = hero.y; e.mem_t = 5.0f;
    if (ground_src == 0 && ++hero.m_atk_xp >= hero.m_atk * 15) { hero.m_atk_xp = 0; hero.m_atk++; } // port: mastery comes from blows, not from fire on the floor
    if (hero.cls == "Mage" || wt == "Staff" || wt == "Wand") ignite(e, 3.0f, hero.cls == "Mage" ? 0.3f : 0.1f); // port
    if (!e.nokb) {
        float kx = e.x + kb.x * 0.32f, ky = e.y + kb.y * 0.32f;
        if (can_stand(kx, e.y)) e.x = kx;
        if (can_stand(e.x, ky)) e.y = ky;
    }
    float eff_ls = curse_no_leech() ? 0.0f : (hero.ls + gear_mod(M_LS) / 100.0f);
    if (eff_ls > 0 && hero.hp < hero.max_hp) {
        int steal = std::min((int)std::ceil(dmg * eff_ls * deep_heal()), std::max(2, (int)(hero.max_hp * 0.06f)));
        hero.hp = std::min(hero.max_hp, hero.hp + steal);
    }
    e.flash = 0.14f;
    e.hunt_t = 12.0f; // a hit wakes it and starts a hunt
    e.asleep = false;
    spawn_float(e.x, e.y - 0.3f, std::to_string(dmg), crit ? 1 : 0);
}

// The dead are paid and swept in one place, whatever killed them (blows, ricochets, burns, thorns)
void World::kill_enemy(Enemy& e) {
    if (!e.minion) floor_kills++;      // port: _count_kill
    if (!e.boom) award_kill(e);        // an Ember Imp that blew itself up pays nothing
    if (e.k == 'J' && !e.minion) {     // port: the Splitter Jelly breaks in two slimes
        for (int s = 0; s < 2; s++) spawn_minion('S', e.x, e.y);
        spawn_float(e.x, e.y, "SPLIT!", 3);
    }
    elites_on_death(e);
    mut_on_kill(e);
    void_on_kill(e);
    curse_on_death(e);
    pact_on_kill(e);
    bounty_on_kill(e);
    nemesis_on_kill(e);
    event_on_kill(e);
    if (floor_kills == need_kills && !boss_alive()) log_line = "The stairs are open";
    if (e.boss) log_line = e.name + " is slain";
}

void World::sweep_dead() {
    // by index and on a copy: a Jelly adds slimes to the list while we walk it
    for (size_t i = 0; i < enemies.size(); i++) {
        if (enemies[i].hp > 0 || enemies[i].paid) continue;
        if (deep_cheats_death(enemies[i])) continue;
        enemies[i].paid = true;
        Enemy dead = enemies[i];
        int kp = dead.last_pid > 0 ? dead.last_pid : active_pid;
        if (kp > 1) {
            bool found = false;
            for (const PartyHero& ph : party)
                if (ph.pid == kp) { found = true; break; }
            if (!found) kp = 1;
        }
        with_hero_pid(kp, [&]() { kill_enemy(dead); });
    }
    std::erase_if(enemies, [](const Enemy& e) { return e.hp <= 0; });
}

// port: crit_mult, how much a critical blow multiplies: Eternal Talents and Precision
float World::crit_mult() const { return 1.75f + (et.critd + attr_val(AT_CRITD)) / 100.0f; }

// port: _eternal_save, Second Wind and Undying (Eternal Talents): each once per floor, a deadly blow does not kill
bool World::eternal_save() {
    if (et.cheat > 0 && hero.swf != floor_num) {
        hero.swf = floor_num;
        hero.invuln = 1.5f;
        hero.hp = std::max(1, (int)((float)hero.max_hp * et.cheat / 100.0f));
        spawn_float(hero.x, hero.y - 0.8f, "SECOND WIND!", 1);
        return true;
    }
    if (et.undying > 0 && hero.udf != floor_num) {
        hero.udf = floor_num;
        hero.invuln = 3.0f;
        hero.hp = hero.max_hp;
        spawn_float(hero.x, hero.y - 0.8f, "UNDYING!", 4);
        log_line = "You refused to die";
        return true;
    }
    return false;
}

// port: world.gd _damage_player (dodge, armor, tank, Helm, Shield, Buckler, thorns, Phoenix;
// no Robe mana shield, Eternal, aspects, attributes or damage types yet)
// A Deathbound boss (pierce_next) skips armor, dodge, block, the tank's guard and every gear, attribute or
// talent defense; spell buffs (Bone Shield, guard, holy circles, the Paladin's aura, Guardian Angel) still help.
void World::damage_hero(int raw, const std::string& src) {
    const bool pierce = pierce_next;
    pierce_next = false;
    if (!hero.alive || hero.invuln > 0) return;
    raw = curse_blow(raw);
    float dodge_ch = ((float)gpow("Leather") + et.dodge + armor_weight_fx("dodge")) / 100.0f + attr_dodge(); // Deflection, Slippery, Ghost
    if (!pierce && dodge_ch > 0 && rng.randf() < std::min(0.65f, dodge_ch)) { hero.invuln = 0.2f; spawn_float(hero.x, hero.y, "DODGE", 2); return; }
    int dmg = std::max(1, raw);
    if (!pierce) {
        int total_def = (int)std::lround((float)(hero.def + gear_stat("def") + hero.m_def - 1) * (hero.sun_t > 0.0f ? 0.5f : 1.0f)); // Sunder halves def
        dmg = std::max(1, std::max(raw - total_def, (int)std::ceil(raw * chip_damage())));
        float wdr = armor_weight_fx("dr");
        if (wdr > 0.0f) dmg = std::max(1, (int)std::lround((float)dmg * (1.0f - wdr / 100.0f)));
        bool is_magic = (src == "Projectile" || src == "Ember Imp blast" || src == "Boss attack" || src == "LAVA" || src == "ACID" || src == "ICE");
        dmg = foe_gear_cut(is_magic ? "fire" : "slash", dmg);
        dmg = attr_taken(dmg, is_magic);
        if (hero.cls == "Warrior" || hero.cls == "Paladin") dmg = std::max(1, (int)(dmg * 0.65f)); // tanks
        if (hero.hp < hero.max_hp * 0.3f) dmg = std::max(1, dmg - dmg * gpow("Helm") / 100);
        if (rng.below(100) < gpow("Shield")) { dmg = 1; spawn_float(hero.x, hero.y - 0.4f, "BLOCK", 2); }
    }
    int rip = gpow("Buckler");
    if (rip > 0)
        for (Enemy& e : enemies)
            if (V2{e.x - hero.x, e.y - hero.y}.len() < 1.4f) { e.hp -= std::max(1, hero.atk * rip / 100); e.flash = 0.14f; break; }
    if (hero.bone > 0) { // Bone Shield soaks first
        int soak = std::min(dmg, hero.bone);
        hero.bone -= soak; dmg -= soak;
        if (dmg <= 0) { hero.invuln = 0.2f; spawn_float(hero.x, hero.y, "ABSORB", 2); return; }
    }
    if (hero.guard_t > 0) dmg = std::max(1, dmg / 2);              // Avatar of War, Last Stand
    if (pylon_guard() > 0.0f) dmg = std::max(1, (int)((float)dmg * (1.0f - pylon_guard())));
    if (pact_hurt_mult() > 0.0f) dmg = std::max(1, (int)((float)dmg * (1.0f + pact_hurt_mult())));
    if (hero.ward_t > 0) dmg = std::max(1, (int)(dmg * 0.8f));    // holy circles, Aegis
    if (hero.prot_t > 0) dmg = std::max(1, (int)(dmg * 0.9f));    // Paladin's aura
    int dr = pierce ? 0 : std::min(70, gear_extra_mod("dr") + asp("stone") + (int)et.dr);
    if (dr > 0) dmg = std::max(1, dmg * (100 - dr) / 100);
    if (int gl = asp("glass"); gl > 0) dmg = std::max(1, dmg * (100 + gl / 3) / 100);
    if (hero.bul_up && !pierce) {
        hero.bul_up = false;
        int soak = std::max(1, hero.max_hp * asp("bulwark") / 100);
        dmg = std::max(0, dmg - soak);
        if (dmg == 0) { hero.invuln = 0.2f; spawn_float(hero.x, hero.y, "BULWARK", 2); return; }
    }
    int rsh = pierce ? 0 : gpow("Robe");
    if (rsh > 0 && hero.mp >= 1.0f && dmg > 1) {
        int soak = std::min((int)hero.mp, dmg * rsh / 100);
        if (soak > 0) { hero.mp -= (float)soak; dmg -= soak; }
    }
    hero.bul_t = 0.0f;
    if (et.maxhit > 0 && !pierce) dmg = std::min(dmg, std::max(1, (int)(hero.max_hp * et.maxhit / 100.0f))); // Unbreakable
    hero.hp -= dmg;
    if (int fr = asp("frost"); fr > 0 && rng.below(100) < fr) {
        for (Enemy& e : enemies)
            if (e.hp > 0 && std::hypot(e.x - hero.x, e.y - hero.y) <= 2.5f) e.stun_t = std::max(e.stun_t, 1.5f);
    }
    if (int tc = asp("thorncoat"); tc > 0) {
        int ref = std::max(1, dmg * tc / 100);
        for (Enemy& e : enemies)
            if (e.hp > 0 && std::hypot(e.x - hero.x, e.y - hero.y) < 1.5f) { e.hp -= ref; break; }
    }
    hero.flash = 0.16f;
    hero.invuln = 0.30f;
    if (hero.hp <= 0 && hero.angel_t > 0) {
        hero.angel_t = 0; hero.hp = 1; hero.invuln = 1.5f;
        spawn_float(hero.x, hero.y - 0.8f, "ANGEL", 4);
    }
    if (++hero.m_def_xp >= hero.m_def * 12) { hero.m_def_xp = 0; hero.m_def++; } // port: defense mastery, a blow taken at a time
    spawn_float(hero.x, hero.y - 0.4f, "-" + std::to_string(dmg), 3);
    int thorns = gear_mod(M_THORNS) + (int)(hero.atk * et.thorn / 100.0f); // Spiked Mail, Aegis Eternal
    if (thorns > 0)
        for (Enemy& e : enemies)
            if (V2{e.x - hero.x, e.y - hero.y}.len() < 1.3f) {
                e.hp -= thorns;
                spawn_float(e.x, e.y, "-" + std::to_string(thorns) + " THORN", 0);
                break;
            }
    int px = gpow("armor");
    if (hero.hp <= 0 && px > 0 && hero.phx != floor_num) {
        hero.phx = floor_num;
        hero.invuln = 1.5f;
        hero.hp = std::max(1, hero.max_hp * px / 100);
        spawn_float(hero.x, hero.y - 0.8f, "PHOENIX!", 1);
    }
    if (hero.hp <= 0 && eternal_save()) return;
    if (hero.hp <= 0) {
        nemesis_on_down(src);
        hero.hp = 0;
        hero.alive = false;
        log_line = "Slain by " + src + " on floor " + std::to_string(floor_num);
    } else if ((float)hero.hp < (float)hero.max_hp * 0.15f) {
        nemesis_on_down(src);
    }
}

bool World::item_taken(const Item& it, int pid) const {
    int p = pid > 0 ? pid : active_pid;
    uint32_t bit = 1u << ((uint32_t)(std::max(1, p) - 1) & 31u);
    return (it.bought_mask & bit) != 0;
}

void World::mark_item_taken(Item& it, int pid) {
    int p = pid > 0 ? pid : active_pid;
    uint32_t bit = 1u << ((uint32_t)(std::max(1, p) - 1) & 31u);
    it.bought_mask |= bit;
}

bool World::all_party_took(const Item& it) const {
    if (!item_taken(it, 1)) return false;
    for (const PartyHero& ph : party)
        if (!item_taken(it, ph.pid)) return false;
    return true;
}

void World::drop_gold(V2 at, int amount, int pid) {
    if (amount <= 0) return;
    if (pid > 0) {
        int tx = (int)std::floor(at.x), ty = (int)std::floor(at.y);
        for (Item& it : items) {
            if (it.k == '$' && it.owner_pid == pid && it.gift_pid == 0 &&
                (int)std::floor(it.x) == tx && (int)std::floor(it.y) == ty) {
                it.v += amount;
                return;
            }
        }
    }
    Item g{};
    g.k = '$'; g.x = at.x; g.y = at.y; g.v = amount; g.owner_pid = pid;
    items.push_back(g);
}

void World::return_unclaimed_gifts() {
    for (const Item& it : items) {
        if (it.gift_pid <= 0) continue;
        with_hero_pid(it.gift_pid, [&]() {
            if (it.k == '$') hero.gold += it.v;
            else if (it.k == 'G') give_gear(it.gear);
        });
    }
}

void World::pickup() {
    for (size_t i = 0; i < items.size();) {
        Item& it = items[i];
        if (it.k == 'J' || it.k == 'H' || it.k == 'K' || it.k == 'A' || it.k == 'M' || it.k == 'P' || it.k == 'T') { i++; continue; }
        if (V2{it.x - hero.x, it.y - hero.y}.len() > 0.6f) { i++; continue; }

        // Private drop: belongs exclusively to owner_pid (cannot be stolen by allies)
        if (it.owner_pid > 0 && it.owner_pid != active_pid) { i++; continue; }

        // Gift dropped from a hero's bag: allies can take it right away; donor can reclaim after 3 s
        if (it.gift_pid > 0) {
            bool back = (it.gift_pid == active_pid);
            if (back && time_s - it.drop_t < 3.0f && time_s >= it.drop_t) { i++; continue; }
            if (it.k == 'G') {
                if (!give_gear(it.gear)) { i++; continue; }
            } else {
                hero.gold += it.v;
                spawn_float(hero.x, hero.y, "+" + std::to_string(it.v) + "G", 4);
            }
            if (!back) {
                spawn_float(hero.x, hero.y - 0.9f, "GIFT", 2);
                stat_add("gifts", 1);
            }
            items.erase(items.begin() + (long)i);
            continue;
        }

        // Party-wide blessings and pylons apply to every living hero at once
        if (it.k == 'B') { // Secret Vault Shrine: full heal, +1 potion, cleanses Doom for whole party
            items.erase(items.begin() + (long)i);
            for_each_hero_pid([&](int) {
                if (!hero.alive) return;
                hero.hp = hero.max_hp;
                hero.pot++;
                hero.doom_t = 0.0f;
                spawn_float(hero.x, hero.y - 0.6f, "BLESSED", 4);
            });
            continue;
        }
        if (it.k == 'Y') {
            Item copy = it;
            items.erase(items.begin() + (long)i);
            activate_pylon(copy);
            continue;
        }

        // Private drop for this hero (owner_pid == active_pid)
        if (it.owner_pid > 0) {
            if (it.k == 'G') { // a full bag leaves the piece on the floor
                if (!give_gear(it.gear)) { i++; continue; }
            } else if (it.k == 'S') {
                if (!learn_school_spell(it.mk)) {
                    if (time_s - hero.scr_msg > 2.0f) {
                        hero.scr_msg = time_s;
                        spawn_float(hero.x, hero.y - 0.6f, "KNOWN", 2);
                    }
                    i++;
                    continue;
                }
            } else if (it.k == '!') {
                hero.pot++;
                spawn_float(hero.x, hero.y, "+1 POT", 2);
            } else if (it.k == 'C') {
                if (it.mim) {
                    Item copy = it;
                    items.erase(items.begin() + (long)i);
                    wake_mimic(copy);
                    continue;
                }
                hero.gold += it.v;
                spawn_float(hero.x, hero.y, "+" + std::to_string(it.v) + "G", 4);
                Item chest = it;
                items.erase(items.begin() + (long)i);
                try_gear_drop(chest.sec ? Source::Vault : Source::Chest, {chest.x, chest.y});
                maybe_scroll({chest.x, chest.y}, 0.12f);
                bounty_on_chest(chest);
                continue;
            } else {
                hero.gold += it.v;
                spawn_float(hero.x, hero.y, "+" + std::to_string(it.v) + "G", 4);
            }
            items.erase(items.begin() + (long)i);
            continue;
        }

        // Shared floor pickups (owner_pid == 0 && gift_pid == 0): instanced per hero so nobody steals!
        if (it.k == 'C' && it.mim) {
            Item copy = it;
            items.erase(items.begin() + (long)i);
            wake_mimic(copy);
            continue;
        }
        if (item_taken(it, active_pid)) { i++; continue; }
        if (it.k == 'G') {
            if (!give_gear(it.gear)) { i++; continue; }
            mark_item_taken(it, active_pid);
        } else if (it.k == 'S') {
            if (!learn_school_spell(it.mk)) {
                if (time_s - hero.scr_msg > 2.0f) {
                    hero.scr_msg = time_s;
                    spawn_float(hero.x, hero.y - 0.6f, "KNOWN", 2);
                }
                i++;
                continue;
            }
            mark_item_taken(it, active_pid);
        } else if (it.k == '!') {
            hero.pot++;
            spawn_float(hero.x, hero.y, "+1 POT", 2);
            mark_item_taken(it, active_pid);
        } else if (it.k == 'C') { // port: a chest pays gold and may hold a piece for each hero
            bool first_open = (it.bought_mask == 0);
            hero.gold += it.v;
            spawn_float(hero.x, hero.y, "+" + std::to_string(it.v) + "G", 4);
            mark_item_taken(it, active_pid);
            Item chest = it;
            if (all_party_took(it)) items.erase(items.begin() + (long)i);
            else i++;
            try_gear_drop(chest.sec ? Source::Vault : Source::Chest, {chest.x, chest.y});
            if (first_open) {
                maybe_scroll({chest.x, chest.y}, 0.12f);
                bounty_on_chest(chest);
            }
            continue;
        } else {
            hero.gold += it.v;
            spawn_float(hero.x, hero.y, "+" + std::to_string(it.v) + "G", 4);
            mark_item_taken(it, active_pid);
        }
        if (all_party_took(it)) items.erase(items.begin() + (long)i);
        else i++;
    }
}

// port: heroes open and close doors with the door key, monsters never do
void World::use_door() {
    if (use_ghost_merchant()) return;
    if (buy_pet()) return;
    if (use_market()) return;
    if (use_gambler()) return;
    if (use_merc()) return;
    if (use_curse()) return;
    if (use_pact()) return;
    int best_x = -1, best_y = -1;
    float best = 1.6f; // reach of the door key, in tiles from the hero to the door center
    int cx = (int)hero.x, cy = (int)hero.y;
    for (int y = cy - 2; y <= cy + 2; y++)
        for (int x = cx - 2; x <= cx + 2; x++) {
            char c = map.at(x, y);
            if (c != tile::DOOR && c != tile::DOOR_OPEN && c != tile::SECRET) continue;
            float d = V2{x + 0.5f - hero.x, y + 0.5f - hero.y}.len();
            if (d < best) { best = d; best_x = x; best_y = y; }
        }
    if (best_x < 0) return;
    if (map.at(best_x, best_y) == tile::SECRET) {
        map.set(best_x, best_y, tile::FLOOR);
        flow.clear();
        spawn_float((float)best_x + 0.5f, (float)best_y + 0.5f, "SECRET!", 4);
        log_line = "Found a secret vault";
        return;
    }
    if (map.at(best_x, best_y) == tile::DOOR) { map.set(best_x, best_y, tile::DOOR_OPEN); flow.clear(); return; }
    // never close a door on someone
    auto on = [&](float x, float y) { return (int)std::floor(x) == best_x && (int)std::floor(y) == best_y; };
    if (on(hero.x, hero.y)) return;
    for (const PartyHero& ph : party) if (on(ph.x, ph.y)) return;
    for (const Enemy& e : enemies) if (on(e.x, e.y)) return;
    map.set(best_x, best_y, tile::DOOR);
    flow.clear();
}

// ---------- the tick ----------

void World::tick_hero_step(const Input& in) {
    if (!hero.alive) return;
    hero.cd = std::max(0.0f, hero.cd - TICK_DT);
    hero.flash = std::max(0.0f, hero.flash - TICK_DT);
    hero.invuln = std::max(0.0f, hero.invuln - TICK_DT);
    hero.slow_t = std::max(0.0f, hero.slow_t - TICK_DT);
    hero.dash_cd = std::max(0.0f, hero.dash_cd - TICK_DT);
    hero.dash_t = std::max(0.0f, hero.dash_t - TICK_DT);
    hero.skill_cd = std::max(0.0f, hero.skill_cd - TICK_DT);
    hero.taunt_t = std::max(0.0f, hero.taunt_t - TICK_DT);
    if (hero.mom_t > 0) { hero.mom_t = std::max(0.0f, hero.mom_t - TICK_DT); if (hero.mom_t <= 0) hero.mom_n = 0; }
    if (hero.elix_t > 0) hero.elix_t = std::max(0.0f, hero.elix_t - TICK_DT);
    if (asp("bulwark") > 0 && !hero.bul_up) {
        hero.bul_t += TICK_DT;
        if (hero.bul_t >= 4.0f) hero.bul_up = true;
    }
    tick_spells();
    tick_magic();
    if (!uses_fury() && !has_mut("Drought")) { // port: mana flows back, Mage x3.2 and Summoner x1.4
        float mflow = hero.cls == "Mage" ? 3.2f : hero.cls == "Summoner" ? 1.4f : 1.0f;
        hero.mp = std::min(hero.max_mp, hero.mp + (1.2f + hero.max_mp * 0.012f) * TICK_DT * mflow *
                                                   (1.0f + std::min(300.0f, gear_stat("mana") * 2.0f) / 100.0f) *
                                                   (1.0f + (et.mana + (float)gear_extra_mod("mana")) / 100.0f));
    }
    if (hero.poison_t > 0) { // port: 1 damage a second, never kills
        hero.poison_t = std::max(0.0f, hero.poison_t - TICK_DT);
        hero.poison_tick += TICK_DT;
        if (hero.poison_tick >= 1.0f) {
            hero.poison_tick = 0;
            int pd = std::max(1, hero.psn_d);
            hero.hp = std::max(1, hero.hp - pd);
            spawn_float(hero.x, hero.y, "-" + std::to_string(pd) + " PSN", 3);
        }
        if (hero.poison_t <= 0) hero.psn_d = 1;
    }
    if (hero.doom_t > 0) {
        tick_doom();
        if (!hero.alive) return;
    }
    if ((et.regen > 0 || attr_rank(AT_REGEN) > 0) && mutator != "Cursed" && biome_idx() != VOID_BIOME && !curse_no_regen() && hero.hp < hero.max_hp) {
        hero.hot += (float)hero.max_hp * (et.regen / 1000.0f + attr_val(AT_REGEN) / 100.0f) * TICK_DT * deep_heal();
        if (hero.hot >= 1.0f) {
            int g = (int)hero.hot; hero.hot -= (float)g;
            hero.hp = std::min(hero.max_hp, hero.hp + g);
        }
    }
    if (hero.combo_t > 0) { hero.combo_t = std::max(0.0f, hero.combo_t - TICK_DT); if (hero.combo_t <= 0) hero.combo = 0; }

    V2 mv{in.dx, in.dy};
    if (mv.len() > 1.0f) mv = mv.norm();
    if (in.dash) try_dash(mv);
    if (in.skill && hero.skill_cd <= 0) cast_class_skill();
    hero.aim_d = (in.aim_x != 0 || in.aim_y != 0) ? V2{in.aim_x, in.aim_y}.len() : 0.0f;
    if (in.aim_x != 0 || in.aim_y != 0) { V2 f = V2{in.aim_x, in.aim_y}.norm(); hero.fx = f.x; hero.fy = f.y; }
    if (in.spell >= 1 && in.spell <= 5) cast_spell(in.spell - 1);
    if (in.staff_spell >= 1 && in.staff_spell <= 3) {
        auto sps = magic_staff_spells(hero.gear[WEAPON]);
        if ((size_t)(in.staff_spell - 1) < sps.size()) cast_school_spell(sps[(size_t)(in.staff_spell - 1)], true);
    }
    if (in.slot_code >= 0) set_spell_slot(in.slot_code);
    if (in.ult) cast_ult();
    // port: stamina.gd running, Dash key held, feet moving, not attacking, breath left
    bool running = in.run && !curse_no_dash() && !hero.winded && hero.dash_t <= 0 && !in.attack && mv.len() > 0.2f && hero.sta > 0;
    float sta_mult = tick_stamina(running);
    V2 go = hero.dash_t > 0 ? V2{hero.ddx, hero.ddy} : mv;
    if (go.len() > 0.01f) {
        float gear_spd = 1.0f + std::min(25.0f + et.spdcap, et.spd + (float)(gear_mod(M_SPD) + gear_stat("spd") + gpow("Cloak"))) / 100.0f;
        float spd = std::min(hero.spd, spd_cap()) * gear_spd * attr_mult(AT_WALK) * curse_speed_mult() * (hero.dash_t > 0 ? 2.5f : (hero.slow_t > 0 ? 0.6f : 1.0f) * sta_mult) *
                    (hero.chan_t > 0 ? 0.45f : 1.0f) * (hero.haste_t > 0 ? 1.1f : 1.0f);
        move_body(hero.x, hero.y, go.x * spd * TICK_DT, go.y * spd * TICK_DT);
        if (hero.dash_t <= 0 && in.aim_x == 0 && in.aim_y == 0) { V2 f = mv.norm(); hero.fx = f.x; hero.fy = f.y; }
    }
    if (in.door) use_door();
    if (in.buy) buy_upgrade(in.buy);
    if (in.rank_up >= 1 && in.rank_up <= AB_N) upgrade_ability(in.rank_up - 1);
    if (in.aug_pick > 0) pick_aug(in.aug_pick - 1);
    if (in.attr_up >= 1 && in.attr_up <= ATTR_SUB_N) spend_attr(in.attr_up - 1);
    if (in.sell_junk) sell_junk();
    if (in.potion && hero.pot > 0 && (hero.hp < hero.max_hp || hero.poison_t > 0)) {
        if (curse_no_potions() || pact_no_potions()) {
            spawn_float(hero.x, hero.y - 0.6f, "NO POTIONS!", 3);
        } else {
            if (is_hell(floor_num)) hell_pot = true;
            bounty_on_potion();
            hero.poison_t = 0; hero.slow_t = 0; hero.psn_d = 1; // a potion cures
            foe_cure_hero();
            hero.pot--;
            int heal = potion_heal();
            hero.hp = std::min(hero.max_hp, hero.hp + heal);
            if (asp("elixir") > 0) hero.elix_t = 8.0f;
            soothe(heal);
            spawn_float(hero.x, hero.y, "+" + std::to_string(heal) + " HP", 2);
            for (Minion& t : minions) {
                if (t.merc && t.owner_pid == active_pid && t.hp > 0 && t.hp < t.mhp) {
                    int mheal = std::max(1, (int)std::lround((float)t.mhp * 0.35f));
                    t.hp = std::min(t.mhp, t.hp + mheal);
                    spawn_float(t.x, t.y - 0.5f, "+" + std::to_string(mheal) + " HP", 2);
                }
            }
        }
    }
    if (in.attack && hero.cd <= 0) hero_attack();
    pickup();
    tile_effects();
    tick_portals();
    tick_pylons();
    tick_pet();
    foe_tick_hero();
}

void World::tick(const Input& in) {
    tick_n++;
    time_s += TICK_DT;
    for (Slash& sl : slashes) sl.t -= TICK_DT;
    std::erase_if(slashes, [](const Slash& s) { return s.t <= 0; });
    for (Float& f : floats) { f.t -= TICK_DT; f.y -= 0.6f * TICK_DT; }
    std::erase_if(floats, [](const Float& f) { return f.t <= 0; });
    for (Ping& g : pings) g.t -= TICK_DT; // port: _tick, the marks fade after 6 s
    std::erase_if(pings, [](const Ping& g) { return g.t <= 0; });
    if (!any_hero_alive()) return;
    tick_zones();
    if (!any_hero_alive()) return;
    V2 mv{in.dx, in.dy};
    if (hero.alive) {
        active_pid = 1;
        tick_hero_step(in);
        if (!any_hero_alive()) return;
    }
    if (!party.empty()) {
        tick_party_revive();
        tick_party_auras();
    }
    tick_runes();
    mut_tick(mv.len() > 0.05f);
    curse_tick();
    curse_vote_tick();
    bounty_tick();
    tick_floor_event();
    tick_trial();
    tick_void_pulse();
    if (!any_hero_alive()) return;
    tick_shots();
    tick_grounds();
    tick_minions();
    refresh_visibility();
    tick_enemies();

    if (hero.alive && (int)hero.x == stairs.x && (int)hero.y == stairs.y && stairs_unlocked()) next_floor();
    tag_fx();
}

void World::tag_fx() {
    for (Float& f : floats) if (f.seq == 0) f.seq = ++fx_seq;
    for (Slash& s : slashes) if (s.seq == 0) s.seq = ++fx_seq;
    for (Shot& p : shots) if (p.seq == 0) p.seq = ++fx_seq;
}

std::string World::status_line() const {
    char buf[256];
    std::snprintf(buf, sizeof buf, "tick %ld | F%d %s%s | %s LV %d (%d/%d xp) %d/%d HP atk %d pot %d gold %d kills %d | enemies %zu left %d%s",
                  tick_n, floor_num, biome_name().c_str(), dark ? " (dark)" : "", hero.cls.c_str(), hero.lv, hero.xp,
                  xp_for_next(hero.lv), hero.hp, hero.max_hp, hero.atk, hero.pot, hero.gold, hero.kills, enemies.size(), enemies_left(),
                  stairs_unlocked() ? " | STAIRS OPEN" : "");
    return buf;
}
