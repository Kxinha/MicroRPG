// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Minions of the hero: Summoner skeletons, archers, golem and demon, Ranger wolves, the Shaman's Spirit Totem.
// port: world.gd minion_body, _hurt_minion, _minion_in_reach, _demon_roar, _chase_demon, _tick_skeleton,
// the totem part of _tick_totems, Spells._minion. School summons (magic.gd) and the ultimate's army come later.
#include "world.h"

#include <algorithm>
#include <cmath>

namespace {
constexpr float TAU = 6.2831853f;
constexpr float DEMON_ROAR_EVERY = 5.0f, DEMON_ROAR_R = 5.5f, DEMON_ROAR_T = 3.5f;

struct MinionDef { const char* mk; float spd, reach, cd, see, hp; };
// port: MINIONS and MINION_HP
const MinionDef DEFS[] = {
    {"skel",   4.0f, 0.95f, 0.75f, 6.0f, 0.45f}, {"archer", 3.6f, 6.0f, 1.0f, 7.0f, 0.35f},
    {"golem",  2.6f, 1.2f,  1.4f,  6.0f, 1.3f},  {"wolf",   6.2f, 0.9f, 0.5f, 7.0f, 0.4f},
    {"demon",  3.8f, 1.5f,  0.9f,  7.5f, 2.0f},
    // School summons (magic.gd)
    {"fgolem", 2.8f, 1.2f,  1.3f,  6.5f, 1.1f},  {"igolem", 2.8f, 1.2f, 1.3f, 6.5f, 1.1f},
    {"sprite", 4.4f, 5.5f,  0.9f,  7.5f, 0.5f},  {"plague", 4.6f, 1.0f, 0.75f,6.5f, 0.8f},
    {"dead",   3.8f, 1.0f,  0.85f, 6.5f, 0.9f},  {"imp",    4.2f, 5.5f, 1.0f, 7.5f, 0.6f},
    {"seraph", 4.4f, 5.5f,  0.95f, 7.5f, 0.6f},
};
int summon_school(const std::string& mk) {
    if (mk == "fgolem") return 0;
    if (mk == "igolem") return 1;
    if (mk == "sprite") return 2;
    if (mk == "plague") return 3;
    if (mk == "dead")   return 4;
    if (mk == "imp")    return 5;
    if (mk == "seraph") return 6;
    return -1;
}
const MinionDef& def_of(const std::string& mk) {
    for (const auto& d : DEFS) if (mk == d.mk) return d;
    return DEFS[0];
}
} // namespace

// port: Spells._minion + minion_body. Over the limit the oldest of the same kind goes.
void World::raise_minion(const std::string& mk, V2 at, float life, int dmg, int most, float m, float area, float dur) {
    int my_opid = active_pid;
    int mine = 0;
    for (const Minion& t : minions) mine += (t.mk == mk && !t.army && t.owner_pid == my_opid);
    while (mine >= most) {
        for (size_t i = 0; i < minions.size(); i++)
            if (minions[i].mk == mk && !minions[i].army && minions[i].owner_pid == my_opid) { minions.erase(minions.begin() + (long)i); break; }
        mine--;
    }
    if (!can_stand(at.x, at.y)) at = {hero.x, hero.y};
    Minion t;
    t.mk = mk; t.x = at.x; t.y = at.y; t.t = t.life = life; t.cd = 0.4f; t.dmg = dmg; t.m = m;
    t.area = std::clamp(area, 0.5f, 3.0f);
    t.dur = std::clamp(dur, 0.5f, 3.0f);
    t.owner_pid = my_opid;
    if (hero.cls == "Summoner") { // they only have life, time never runs out
        float dur_hp = 1.0f + std::max(0.0f, t.dur - 1.0f) * 0.625f;
        t.hp = t.mhp = std::max(5, (int)(hero.max_hp * def_of(mk).hp * m * (1.0f + gpow("Phylactery") / 100.0f) * dur_hp));
        t.t = t.life = 99;
    }
    minions.push_back(t);
    slashes.push_back({at.x, at.y, 0.9f, 0.3f, false});
}

// port: the Shaman's class skill, two totems at most (more with rank)
void World::plant_totem(float m, float lng, int more, float ha, float hm) {
    int my_opid = active_pid;
    int mine = 0;
    for (const Minion& t : minions) mine += (t.mk == "totem" && !t.army && t.owner_pid == my_opid);
    if (mine >= 2 + more)
        for (size_t i = 0; i < minions.size(); i++)
            if (minions[i].mk == "totem" && !minions[i].army && minions[i].owner_pid == my_opid) { minions.erase(minions.begin() + (long)i); break; }
    Minion t;
    t.mk = "totem"; t.x = hero.x + hero.fx * 0.6f; t.y = hero.y + hero.fy * 0.6f;
    t.t = t.life = 8.0f * lng * (1.0f + gpow("Fetish") / 100.0f); t.cd = 0; t.dmg = (int)(hero.atk * m) + 1; t.r = 3.5f * ha;
    t.m = hm;
    t.owner_pid = my_opid;
    minions.push_back(t);
    hero.hp = std::min(hero.max_hp, hero.hp + 3 + hero.lv);
    spawn_float(hero.x, hero.y, "TOTEM!", 2);
}

// port: monsters hit the Summoner's minions (and solo mercenaries, who scale with armor/DR)
void World::hurt_minion(Minion& t, int raw) {
    int d = std::max(1, (int)(raw * 0.8f));
    if (t.merc) {
        float mult = (t.mn == "guard") ? 0.35f : (t.mn == "imp" ? 0.45f : 0.55f);
        int arm = (t.mn == "guard") ? (hero.def + gear_stat("def") + hero.m_def - 1) : ((hero.def + gear_stat("def")) / 2);
        int reduced = std::max((int)std::ceil((float)raw * 0.25f), raw - arm);
        d = std::max(1, (int)std::lround((float)reduced * mult));
        float cap_frac = (t.mn == "guard") ? 0.18f : (t.mn == "imp" ? 0.24f : 0.28f);
        if (t.mhp > 0) d = std::min(d, std::max(1, (int)std::lround((float)t.mhp * cap_frac)));
    }
    t.hp -= d;
    t.hit_t = 0.2f;
    spawn_float(t.x, t.y - 0.3f, "-" + std::to_string(d), 3);
}

// port: the part of the enemy AI where a minion in the way takes the blow
bool World::minion_blocks(Enemy& e, float hd) {
    Minion* best = nullptr;
    float bd = hd;
    for (Minion& t : minions) {
        if (t.mhp <= 0 || t.hp <= 0) continue;
        float d = V2{t.x - e.x, t.y - e.y}.len();
        if (d < bd) { bd = d; best = &t; }
    }
    if (!best) return false;
    e.cd = 0.95f;
    hurt_minion(*best, e.atk);
    return true;
}

// port: a monster the demon or Sellsword Guard taunted walks to it and claws it. True = it spent its turn on it
bool World::chase_demon(Enemy& e) {
    e.dtn_t -= TICK_DT;
    Minion* dm = nullptr;
    float bd = 11.0f;
    for (Minion& t : minions) {
        if ((t.mk == "demon" || (t.merc && t.mn == "guard")) && t.hp > 0) {
            float d = V2{t.x - e.x, t.y - e.y}.len();
            if (d < bd) { bd = d; dm = &t; }
        }
    }
    if (!dm || e.tnt_t > 0) { e.dtn_t = 0; return false; } // a hero taunt beats the roar
    V2 to{dm->x - e.x, dm->y - e.y};
    float d = to.len();
    if (d > 11.0f) { e.dtn_t = 0; return false; }
    if (d > 0.9f) move_enemy(e, to * (1.0f / std::max(0.01f, d)), TICK_DT);
    else if (e.cd <= 0) { e.cd = 0.95f; hurt_minion(*dm, e.atk); }
    return true;
}

// port: _tick_totems for minions, _tick_skeleton and the Spirit Totem
void World::tick_minions() {
    for (size_t i = minions.size(); i-- > 0;) {
        Minion& t = minions[i];
        if (!is_safe && (t.mhp <= 0 || t.fade)) t.t -= TICK_DT; // Summoner minions rest; school summons fade in 25 s
        t.cd = std::max(0.0f, t.cd - TICK_DT);
        if (t.t <= 0 || (t.mhp > 0 && t.hp <= 0)) {
            if (t.mhp > 0 && t.hp <= 0) spawn_float(t.x, t.y - 0.4f, "SLAIN", 3);
            minions.erase(minions.begin() + (long)i);
            continue;
        }
        int opid = t.owner_pid;
        with_hero_pid(opid, [&]() {
            if (!hero.alive) return;
            V2 pos{t.x, t.y};
            if (t.mk == "totem") { // shoots the nearest monster, mends and strengthens allies near
                if (t.cd > 0) return;
                Enemy* best = nullptr; float bd = 6.0f;
                for (Enemy& e : enemies) {
                    float d = V2{e.x - t.x, e.y - t.y}.len();
                    if (e.hp > 0 && d < bd && has_los(t.x, t.y, e.x, e.y)) { bd = d; best = &e; }
                }
                if (!best) return;
                t.cd = 0.7f;
                V2 dir = V2{best->x - t.x, best->y - t.y}.norm();
                int tdmg = std::max(1, (int)std::lround((float)t.dmg * (1.0f + (float)asp("warlord") / 100.0f)));
                shots.push_back({t.x, t.y, dir.x * 6.0f, dir.y * 6.0f, 1.3f, tdmg, true, false});
                shots.back().look = 's'; // a spirit flies from the totem
                shots.back().owner_pid = opid;
                shots.back().from_minion = true;
                for_each_ally_near(pos, t.r, true, true, [&](int) {
                    hero.spirit_t = std::max(hero.spirit_t, 1.5f);
                    int mend = std::max(1, (int)(hero.max_hp * 0.015f * t.m));
                    if (hero.hp < hero.max_hp) { hero.hp = std::min(hero.max_hp, hero.hp + mend); soothe(mend); }
                });
                return;
            }
            t.hit_t = std::max(0.0f, t.hit_t - TICK_DT);
            const MinionDef& md = def_of(t.mk);
            const bool merc_guard  = t.merc && t.mn == "guard";
            const bool merc_archer = t.merc && t.mn == "archer";
            const bool merc_imp    = t.merc && t.mn == "imp";
            const float area_m = (!t.merc && t.area > 0.1f) ? t.area : 1.0f;
            const float dur_m = (!t.merc && t.dur > 0.1f) ? t.dur : 1.0f;
            const float wmult = t.merc ? 1.0f : (1.0f + (float)asp("warlord") / 100.0f);
            const int mdmg = std::max(1, (int)std::lround((float)t.dmg * wmult));

            // Solo Sellsword Guard shields the hero nearby (-10% damage taken)
            if (merc_guard && V2{hero.x - t.x, hero.y - t.y}.len() <= 5.0f) {
                hero.prot_t = std::max(hero.prot_t, 0.5f);
            }
            // Solo mercenaries regenerate 4% max HP/sec out of combat so they stay useful across floors
            if (t.merc && t.hp > 0 && t.hp < t.mhp && (tick_n % 30 == 0)) {
                bool near_foe = false;
                for (const Enemy& e : enemies)
                    if (e.hp > 0 && V2{e.x - t.x, e.y - t.y}.len() <= 4.5f) { near_foe = true; break; }
                if (!near_foe) t.hp = std::min(t.mhp, t.hp + std::max(1, t.mhp / 50));
            }

            if (t.mk == "demon" || merc_guard) { // taunts nearby monsters onto the demon or Sellsword Guard
                t.roar -= TICK_DT;
                if (t.roar <= 0) {
                    float roar_r = DEMON_ROAR_R * area_m;
                    float roar_t = DEMON_ROAR_T * dur_m;
                    int n = 0;
                    for (Enemy& e : enemies) {
                        if (e.hp <= 0 || e.ai == Ai::Flee || V2{e.x - t.x, e.y - t.y}.len() > roar_r || !has_los(t.x, t.y, e.x, e.y)) continue;
                        e.dtn_t = roar_t * (e.boss ? 0.6f : 1.0f);
                        e.chase = true; e.asleep = false;
                        n++;
                    }
                    t.roar = n > 0 ? (merc_guard ? 4.5f : DEMON_ROAR_EVERY) : 1.0f;
                    if (n > 0) {
                        slashes.push_back({.x = t.x, .y = t.y, .rad = roar_r, .t = 0.5f, .crit = false, .fx = merc_guard ? (char)0 : 'f'});
                        spawn_float(t.x, t.y - 0.9f, (merc_guard ? "TAUNT! x" : "ROAR! x") + std::to_string(n), 1);
                    }
                }
            }
            float see_r = merc_archer ? 7.5f : md.see;
            float reach_r = merc_archer ? 6.8f : md.reach;
            float atk_cd = merc_guard ? 1.1f : merc_archer ? 0.68f : merc_imp ? 0.72f : md.cd;
            Enemy* best = nullptr; float bd = see_r;
            Enemy* second = nullptr; float bd2 = see_r;
            for (Enemy& e : enemies) {
                float d = V2{e.x - t.x, e.y - t.y}.len();
                if (e.hp > 0 && d < see_r && has_los(t.x, t.y, e.x, e.y)) {
                    if (d < bd) { second = best; bd2 = bd; best = &e; bd = d; }
                    else if (d < bd2) { second = &e; bd2 = d; }
                }
            }
            V2 hp{hero.x, hero.y};
            float dist = V2{hp.x - pos.x, hp.y - pos.y}.len();
            if (dist > 9.0f || (!best && dist > 4.0f && !has_los(t.x, t.y, hero.x, hero.y))) {
                t.x = hero.x; t.y = hero.y; // lost behind walls: back next to its owner
                return;
            }
            V2 goal = pos;
            if (best) {
                Enemy& e = *best;
                V2 to_e{e.x - t.x, e.y - t.y};
                if (bd < reach_r || (t.mk == "demon" && bd < 5.5f && t.cd <= 0)) {
                    if (t.cd <= 0) {
                        t.cd = atk_cd; t.hit_t = 0.2f;
                        V2 dir = to_e.norm();
                        if (t.mk == "archer" || t.mk == "sprite" || t.mk == "imp" || t.mk == "seraph") {
                            float pspd = merc_archer ? 10.5f : 9.0f;
                            Shot sh(t.x, t.y, dir.x * pspd, dir.y * pspd, 1.0f, mdmg, true, false);
                            sh.el = summon_school(t.mk);
                            if (t.mk == "archer") sh.look = 'a';
                            if (merc_archer) sh.pierce = true;
                            sh.owner_pid = opid;
                            sh.from_minion = true;
                            shots.push_back(sh);
                            if (merc_archer && second) { // Hired Archer fires a second arrow at another foe in sight
                                V2 d2 = V2{second->x - t.x, second->y - t.y}.norm();
                                Shot sh2(t.x, t.y, d2.x * pspd, d2.y * pspd, 1.0f, std::max(1, (int)std::lround((float)mdmg * 0.85f)), true, false);
                                sh2.look = 'a';
                                sh2.pierce = true;
                                sh2.owner_pid = opid;
                                sh2.from_minion = true;
                                shots.push_back(sh2);
                            }
                        } else if (t.mk == "golem") { // crushes all around and stuns
                            float slam_r = (merc_guard ? 1.85f : 1.6f) * area_m;
                            float stun_t = (merc_guard ? 0.85f : 0.6f) * dur_m;
                            V2 c = pos + dir * 0.6f;
                            slashes.push_back({c.x, c.y, slam_r, 0.3f, true});
                            for (Enemy& o : enemies)
                                if (o.hp > 0 && V2{o.x - c.x, o.y - c.y}.len() <= slam_r && has_los(c.x, c.y, o.x, o.y)) {
                                    stun_enemy(o, stun_t);
                                    { minion_src = true; hit_enemy(o, mdmg, true, V2{o.x - pos.x, o.y - pos.y}.norm()); minion_src = false; } // port: _minion_src
                                }
                        } else if (t.mk == "demon") {
                            if (bd > 1.3f) {
                                float fspd = merc_imp ? 8.5f : 7.5f;
                                Shot fb(t.x, t.y, dir.x * fspd, dir.y * fspd, 1.0f, mdmg, true, true);
                                fb.el = 0; // Fire demon & Bound Imp fireballs ignite on hit
                                fb.owner_pid = opid;
                                fb.from_minion = true;
                                shots.push_back(fb);
                            } else {
                                float cleave_r = (merc_imp ? 2.0f : 1.8f) * area_m;
                                V2 c{e.x, e.y};
                                slashes.push_back({.x = c.x, .y = c.y, .rad = cleave_r, .t = 0.3f, .crit = true, .fx = 'f'});
                                for (Enemy& o : enemies)
                                    if (o.hp > 0 && V2{o.x - c.x, o.y - c.y}.len() <= cleave_r && has_los(c.x, c.y, o.x, o.y)) {
                                        ignite(o, (merc_imp ? 3.5f : 3.0f) * dur_m, merc_imp ? 0.75f : 0.5f);
                                        { minion_src = true; hit_enemy(o, mdmg, true, dir); minion_src = false; } // port: _minion_src
                                    }
                            }
                        } else { // skeleton, wolf, and melee school summons
                            slashes.push_back({e.x, e.y, 0.5f, 0.12f, false});
                            if (!e.boss && !e.nokb) e.cd = std::max(e.cd, 0.45f);
                            if (t.mk == "wolf") e.slow_t = std::max(e.slow_t, 1.2f);
                            int sc = summon_school(t.mk);
                            if (sc >= 0) magic_touch(e, sc, mdmg);
                            { minion_src = true; hit_enemy(e, mdmg, false, dir); minion_src = false; } // port: _minion_src
                        }
                    }
                    if (t.mk != "demon" || bd < 1.5f) return;
                }
                goal = {e.x, e.y};
                if (t.mk == "archer" && bd < (merc_archer ? 3.5f : 3.0f)) goal = pos - to_e; // keeps its distance
            } else {
                float a = (float)i * 2.1f + 0.6f;
                goal = hp + V2{std::cos(a), std::sin(a)} * 1.2f;
                if (!can_stand(goal.x, goal.y)) goal = hp;
                if (V2{goal.x - pos.x, goal.y - pos.y}.len() < 0.25f) return;
            }
            float mspd = merc_guard ? 3.2f : merc_archer ? 4.0f : merc_imp ? 4.1f : md.spd;
            V2 mv = V2{goal.x - pos.x, goal.y - pos.y}.norm() * (mspd * TICK_DT);
            if (can_stand(pos.x + mv.x, pos.y)) t.x = pos.x + mv.x;
            if (can_stand(t.x, pos.y + mv.y)) t.y = pos.y + mv.y;
        });
    }
    sweep_dead();
}
