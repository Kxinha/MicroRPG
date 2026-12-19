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
void World::raise_minion(const std::string& mk, V2 at, float life, int dmg, int most, float m) {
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
    t.owner_pid = my_opid;
    if (hero.cls == "Summoner") { // they only have life, time never runs out
        t.hp = t.mhp = std::max(5, (int)(hero.max_hp * def_of(mk).hp * m * (1.0f + gpow("Phylactery") / 100.0f)));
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

// port: monsters hit the Summoner's minions that stand next to them
void World::hurt_minion(Minion& t, int raw) {
    int d = std::max(1, (int)(raw * 0.8f));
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

// port: a monster the demon roared at walks to it and claws it. True = it spent its turn on the demon
bool World::chase_demon(Enemy& e) {
    e.dtn_t -= TICK_DT;
    Minion* dm = nullptr;
    for (Minion& t : minions)
        if (t.mk == "demon" && t.hp > 0) { dm = &t; break; }
    if (!dm || e.tnt_t > 0) { e.dtn_t = 0; return false; } // a taunt beats the roar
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
                shots.push_back({t.x, t.y, dir.x * 6.0f, dir.y * 6.0f, 1.3f, t.dmg, true, false});
                shots.back().look = 's'; // a spirit flies from the totem
                shots.back().owner_pid = opid;
                for_each_ally_near(pos, t.r, true, true, [&](int) {
                    hero.spirit_t = std::max(hero.spirit_t, 1.5f);
                    int mend = std::max(1, (int)(hero.max_hp * 0.015f * t.m));
                    if (hero.hp < hero.max_hp) { hero.hp = std::min(hero.max_hp, hero.hp + mend); soothe(mend); }
                });
                return;
            }
            t.hit_t = std::max(0.0f, t.hit_t - TICK_DT);
            const MinionDef& md = def_of(t.mk);
            if (t.mk == "demon") { // it roars, and the monsters around go for it
                t.roar -= TICK_DT;
                if (t.roar <= 0) {
                    int n = 0;
                    for (Enemy& e : enemies) {
                        if (e.hp <= 0 || e.ai == Ai::Flee || V2{e.x - t.x, e.y - t.y}.len() > DEMON_ROAR_R || !has_los(t.x, t.y, e.x, e.y)) continue;
                        e.dtn_t = DEMON_ROAR_T * (e.boss ? 0.6f : 1.0f);
                        e.chase = true; e.asleep = false;
                        n++;
                    }
                    t.roar = n > 0 ? DEMON_ROAR_EVERY : 1.0f;
                    if (n > 0) {
                        slashes.push_back({.x = t.x, .y = t.y, .rad = DEMON_ROAR_R, .t = 0.5f, .crit = false, .fx = 'f'});
                        spawn_float(t.x, t.y - 0.9f, "ROAR! x" + std::to_string(n), 1);
                    }
                }
            }
            Enemy* best = nullptr; float bd = md.see;
            for (Enemy& e : enemies) {
                float d = V2{e.x - t.x, e.y - t.y}.len();
                if (e.hp > 0 && d < bd && has_los(t.x, t.y, e.x, e.y)) { bd = d; best = &e; }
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
                if (bd < md.reach || (t.mk == "demon" && bd < 5.0f && t.cd <= 0)) {
                    if (t.cd <= 0) {
                        t.cd = md.cd; t.hit_t = 0.2f;
                        V2 dir = to_e.norm();
                        if (t.mk == "archer" || t.mk == "sprite" || t.mk == "imp" || t.mk == "seraph") {
                            Shot sh(t.x, t.y, dir.x * 9.0f, dir.y * 9.0f, 1.0f, t.dmg, true, false);
                            sh.el = summon_school(t.mk);
                            sh.owner_pid = opid;
                            shots.push_back(sh);
                        } else if (t.mk == "golem") { // crushes all around and stuns
                            V2 c = pos + dir * 0.6f;
                            slashes.push_back({c.x, c.y, 1.6f, 0.3f, true});
                            for (Enemy& o : enemies)
                                if (o.hp > 0 && V2{o.x - c.x, o.y - c.y}.len() <= 1.6f && has_los(c.x, c.y, o.x, o.y)) {
                                    stun_enemy(o, 0.6f);
                                    { minion_src = true; hit_enemy(o, std::max(1, t.dmg), true, V2{o.x - pos.x, o.y - pos.y}.norm()); minion_src = false; } // port: _minion_src
                                }
                        } else if (t.mk == "demon") {
                            if (bd > 1.3f) {
                                shots.push_back({t.x, t.y, dir.x * 7.5f, dir.y * 7.5f, 1.0f, t.dmg, true, true}); // a fireball
                                shots.back().owner_pid = opid;
                            } else {
                                V2 c{e.x, e.y};
                                slashes.push_back({.x = c.x, .y = c.y, .rad = 1.8f, .t = 0.3f, .crit = true, .fx = 'f'});
                                for (Enemy& o : enemies)
                                    if (o.hp > 0 && V2{o.x - c.x, o.y - c.y}.len() <= 1.8f && has_los(c.x, c.y, o.x, o.y)) {
                                        ignite(o, 3.0f, 0.5f);
                                        { minion_src = true; hit_enemy(o, std::max(1, t.dmg), true, dir); minion_src = false; } // port: _minion_src
                                    }
                            }
                        } else { // skeleton, wolf, and melee school summons
                            slashes.push_back({e.x, e.y, 0.5f, 0.12f, false});
                            if (!e.boss && !e.nokb) e.cd = std::max(e.cd, 0.45f);
                            if (t.mk == "wolf") e.slow_t = std::max(e.slow_t, 1.2f);
                            int sc = summon_school(t.mk);
                            if (sc >= 0) magic_touch(e, sc, std::max(1, t.dmg));
                            { minion_src = true; hit_enemy(e, std::max(1, t.dmg), false, dir); minion_src = false; } // port: _minion_src
                        }
                    }
                    if (t.mk != "demon" || bd < 1.5f) return;
                }
                goal = {e.x, e.y};
                if (t.mk == "archer" && bd < 3.0f) goal = pos - to_e; // keeps its distance
            } else {
                float a = (float)i * 2.1f + 0.6f;
                goal = hp + V2{std::cos(a), std::sin(a)} * 1.2f;
                if (!can_stand(goal.x, goal.y)) goal = hp;
                if (V2{goal.x - pos.x, goal.y - pos.y}.len() < 0.25f) return;
            }
            V2 mv = V2{goal.x - pos.x, goal.y - pos.y}.norm() * (md.spd * TICK_DT);
            if (can_stand(pos.x + mv.x, pos.y)) t.x = pos.x + mv.x;
            if (can_stand(t.x, pos.y + mv.y)) t.y = pos.y + mv.y;
        });
    }
    sweep_dead();
}
