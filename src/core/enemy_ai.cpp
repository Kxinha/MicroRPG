// What the monsters do, and the shots that fly. port of world.gd _tick_enemies, _move_enemy, _walk_dir,
// _path_dir, _flow, _alert_pack, _hunting, _nearest_visible_player, _spawn_minion, _spawn_treasure_goblin
// and the projectile loop of tick(). Bosses live in boss.cpp. Not yet: elite affix
// actions (elites.gd), the deep and Void kinds, taunts, minions of the heroes, lords (see PROGRESS.md).
#include <algorithm>
#include <cmath>
#include "magic.h"
#include "world.h"

constexpr int FLOW_R = 26;
constexpr float WAKE_DIST = 20.0f;
constexpr float SIGHT = 7.5f;     // how far a monster sees a hero
constexpr float TAU_F = 6.2831853f;

// ---------- paths ----------

void World::build_flow() {
    V2i h{(int)hero.x, (int)hero.y};
    if (!flow.empty() && ((party.empty() && h == flow_from) || time_s - flow_time < 0.3f)) return;
    flow_from = h;
    flow_time = time_s;
    size_t n = (size_t)(map.w * map.h);
    if (flow.size() != n || flow_touched.empty()) {
        flow.assign(n, -1);
        flow_touched.clear();
    } else {
        for (int idx : flow_touched)
            if ((size_t)idx < n) flow[(size_t)idx] = -1;
        flow_touched.clear();
    }
    flow_q.clear();
    auto seed = [&](int x, int y) {
        if (!map.inside(x, y)) return;
        int idx = y * map.w + x;
        if (flow[(size_t)idx] == 0) return;
        flow[(size_t)idx] = 0;
        flow_touched.push_back(idx);
        flow_q.push_back({x, y});
    };
    if (hero.alive) seed((int)hero.x, (int)hero.y);
    for (const PartyHero& ph : party) {
        if (ph.pid == active_pid) {
            if (ph.full.alive) seed((int)ph.full.x, (int)ph.full.y);
        } else if (ph.alive) {
            seed((int)ph.x, (int)ph.y);
        }
    }
    if (flow_q.empty()) return;
    const V2i n4[4] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
    for (size_t head = 0; head < flow_q.size(); head++) {
        V2i c = flow_q[head];
        int d = flow[(size_t)(c.y * map.w + c.x)];
        if (d >= FLOW_R) continue;
        for (V2i nb : n4) {
            int nx = c.x + nb.x, ny = c.y + nb.y;
            if (!map.inside(nx, ny) || map.solid(nx, ny)) continue;
            int idx = ny * map.w + nx;
            int& f = flow[(size_t)idx];
            if (f >= 0) continue;
            f = d + 1;
            flow_touched.push_back(idx);
            flow_q.push_back({nx, ny});
        }
    }
}

// Next step on the shortest way to the hero, {0,0} when the map does not reach the enemy
V2 World::path_dir(const Enemy& e) {
    build_flow();
    int ex = (int)e.x, ey = (int)e.y;
    if (ex < 1 || ey < 1 || ex >= map.w - 1 || ey >= map.h - 1) return {0, 0};
    int cur = flow[(size_t)(ey * map.w + ex)];
    if (cur < 0) return {0, 0};
    if (cur == 0) return V2{hero.x - e.x, hero.y - e.y}.norm();
    int best = cur;
    V2i to{-1, -1};
    const V2i n8[8] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {-1, 1}, {1, -1}, {-1, -1}};
    for (V2i o : n8) {
        int v = flow[(size_t)((ey + o.y) * map.w + ex + o.x)];
        if (v < 0 || v >= best) continue;
        if (o.x != 0 && o.y != 0 && (map.solid(ex + o.x, ey) || map.solid(ex, ey + o.y))) continue; // no corner cutting
        best = v;
        to = {ex + o.x, ey + o.y};
    }
    if (to.x < 0) return {0, 0};
    return V2{to.x + 0.5f - e.x, to.y + 0.5f - e.y}.norm();
}

// Straight at the hero when the body fits through, else along the map
V2 World::walk_dir(Enemy& e, V2 dir) {
    if ((tick_n + e.id) % 4 == 0) {
        V2 side = V2{-dir.y, dir.x} * (P_RAD + 0.04f);
        e.blk = !(has_los(e.x + side.x, e.y + side.y, hero.x + side.x, hero.y + side.y) &&
                  has_los(e.x - side.x, e.y - side.y, hero.x - side.x, hero.y - side.y));
    }
    if (!e.blk) return dir;
    V2 pd = path_dir(e);
    return (pd.x != 0 || pd.y != 0) ? pd : dir;
}

// One axis at a time; a blocked axis nudges the body to the middle of its tile so it slips through doors
void World::move_enemy(Enemy& e, V2 dir, float dt) {
    float spd = e.spd * (e.slow_t > 0 ? 0.5f : 1.0f);
    float dx = dir.x * spd * dt, dy = dir.y * spd * dt;
    if (e.ai == Ai::Phase && (e.chase || map.at((int)std::floor(e.x), (int)std::floor(e.y)) == tile::WALL)) {
        e.x = std::clamp(e.x + dx, 1.5f, map.w - 1.5f); // a Wraith walks through walls while it chases
        e.y = std::clamp(e.y + dy, 1.5f, map.h - 1.5f);
        return;
    }
    if (std::fabs(dx) > 0.0001f) {
        float nx = e.x + dx;
        if (can_stand(nx, e.y)) e.x = nx;
        else {
            float cy = std::floor(e.y) + 0.5f;
            if (std::fabs(cy - e.y) > 0.02f && can_stand(nx, cy)) e.y += (cy > e.y ? 1 : -1) * std::min(std::fabs(cy - e.y), std::fabs(dx));
        }
    }
    if (std::fabs(dy) > 0.0001f) {
        float ny = e.y + dy;
        if (can_stand(e.x, ny)) e.y = ny;
        else {
            float cx = std::floor(e.x) + 0.5f;
            if (std::fabs(cx - e.x) > 0.02f && can_stand(cx, ny)) e.x += (cx > e.x ? 1 : -1) * std::min(std::fabs(cx - e.x), std::fabs(dy));
        }
    }
}

// port: _nearest_visible_player for one hero. Tanks are seen from farther (threat 0.6).
bool World::sees_hero(const Enemy& e) const {
    if (!hero.alive || hero.hide_t > 0) return false; // Smoke Bomb hides
    float real = V2{hero.x - e.x, hero.y - e.y}.len();
    if (real >= SIGHT) return false;
    bool tank = hero.cls == "Warrior" || hero.cls == "Paladin";
    return real * (tank ? 0.6f : 1.0f) < SIGHT && has_los(e.x, e.y, hero.x, hero.y);
}

// The first one to see the hero warns the others close by
void World::alert_pack(const Enemy& e) {
    for (Enemy& o : enemies) {
        if (&o == &e || o.asleep || o.ai == Ai::Flee) continue;
        if (std::fabs(o.x - e.x) < 6.0f && std::fabs(o.y - e.y) < 6.0f && o.hunt_t <= 0) o.hunt_t = HUNT_T * 0.7f;
    }
}

// ---------- spawns during the fight ----------

void World::spawn_minion(char k, float x, float y) {
    const EnemyDef* d = enemy_def(k);
    int fl = floor_num;
    int hp = round_i((d->hp + fl * 1.5) * (double)hp_scale() * (double)depth_hp());
    int atk = round_i(deep_atk((float)d->atk, 0.8f, 0.02f) * depth_atk());
    for (int t = 0; t < 8; t++) {
        float a = rng.randf() * TAU_F;
        float nx = x + std::cos(a) * 1.4f, ny = y + std::sin(a) * 1.4f;
        if (can_stand(nx, ny)) { x = nx; y = ny; break; }
    }
    Enemy e;
    e.id = next_eid++;
    e.k = k;
    e.name = std::string(d->name);
    e.ai = d->ai;
    e.nokb = d->nokb || d->ai == Ai::Tank;
    e.x = e.hx = e.mem_x = x;
    e.y = e.hy = e.mem_y = y;
    e.hp = e.max_hp = std::max(1, hp);
    e.atk = std::max(1, atk);
    e.spd = d->spd;
    e.cd = 0.8f;
    e.chase = true;
    e.mem_t = 3.0f;
    e.minion = true;
    enemies.push_back(e);
}

void World::spawn_treasure_goblin(V2i ep) {
    Enemy e;
    e.id = next_eid++;
    e.k = 'Q';
    e.name = "Treasure Goblin";
    e.ai = Ai::Flee;
    e.x = e.hx = e.mem_x = ep.x + 0.5f;
    e.y = e.hy = e.mem_y = ep.y + 0.5f;
    e.hp = e.max_hp = std::max(1, round_i((8.0 + floor_num * 3.0) * (double)hp_scale() * (double)depth_hp()));
    e.atk = 0;
    e.spd = 3.2f;
    enemies.push_back(e);
}

// ---------- the tick ----------

void World::tick_enemies() {
    if (!any_hero_alive()) return;
    // statuses that hurt, then the dead (port: burn, then the death sweep before the AI)
    for (Enemy& e : enemies) {
        if (e.burn_t <= 0 && e.psn_t <= 0 && e.bld_t <= 0 && e.shred_t <= 0) continue;
        if (e.burn_t > 0) {
            e.burn_t = std::max(0.0f, e.burn_t - TICK_DT);
            e.burn_tick += TICK_DT;
            if (e.burn_tick >= 0.6f) {
                e.burn_tick = 0;
                int bd = std::max(2 + floor_num / 4, e.burn_d);
                e.hp -= bd;
                spawn_float(e.x, e.y, "-" + std::to_string(bd) + " BRN", 1);
            }
        }
        if (e.psn_t > 0) { // port: poison from the hero, every 0.8 s
            e.psn_t = std::max(0.0f, e.psn_t - TICK_DT);
            e.psn_tick += TICK_DT;
            if (e.psn_tick >= 0.8f) {
                e.psn_tick = 0;
                e.hp -= std::max(1, e.psn_d);
                spawn_float(e.x, e.y, "-" + std::to_string(std::max(1, e.psn_d)) + " PSN", 2);
            }
        }
        if (e.bld_t > 0) arms_tick_bleed(e);
        if (e.shred_t > 0) e.shred_t = std::max(0.0f, e.shred_t - TICK_DT);
    }
    sweep_dead();
    // a Treasure Goblin that was seen escapes after 12 s
    for (Enemy& e : enemies) {
        if (e.k != 'Q' || !e.chase) continue;
        if (e.life < 0) e.life = 12.0f;
        e.life -= TICK_DT;
        if (e.life <= 0) {
            spawn_float(e.x, e.y, "ESCAPED!", 3);
            log_line = "The Treasure Goblin escaped";
            e.hp = 0;
            e.boom = true; // gone, not slain: counted for the stairs, no reward (port: _count_kill)
        }
    }
    if (party.empty()) {
        for (size_t i = 0; i < enemies.size(); i++) enemy_act(i); // by index: a Jelly may add minions
    } else {
        for (PartyHero& ph : party) party_ensure_full(ph);
        for (size_t i = 0; i < enemies.size(); i++) {
            Enemy& e = enemies[i];
            if (e.hp <= 0) continue;
            if ((tick_n + e.id) % 12 == 0) {
                bool near = hero.alive && std::fabs(hero.x - e.x) < WAKE_DIST && std::fabs(hero.y - e.y) < WAKE_DIST;
                if (!near) {
                    for (const PartyHero& p : party)
                        if (p.alive && std::fabs(p.x - e.x) < WAKE_DIST && std::fabs(p.y - e.y) < WAKE_DIST) { near = true; break; }
                }
                e.asleep = !near;
            }
            if (e.asleep) continue;
            int best_idx = -1; // -1 = host
            float best_d2 = hero.alive ? ((hero.x - e.x) * (hero.x - e.x) + (hero.y - e.y) * (hero.y - e.y)) : 1e18f;
            for (size_t pi = 0; pi < party.size(); pi++) {
                if (!party[pi].alive) continue;
                float d2 = (party[pi].x - e.x) * (party[pi].x - e.x) + (party[pi].y - e.y) * (party[pi].y - e.y);
                if (d2 < best_d2) { best_d2 = d2; best_idx = (int)pi; }
            }
            if (best_idx < 0) {
                enemy_act(i);
            } else {
                PartyHero& ph = party[(size_t)best_idx];
                int prev_active = active_pid;
                active_pid = ph.pid;
                std::swap(hero, ph.full);
                enemy_act(i);
                std::swap(hero, ph.full);
                active_pid = prev_active;
                ph.hp = ph.full.hp; ph.alive = ph.full.alive; ph.x = ph.full.x; ph.y = ph.full.y;
            }
        }
        for (PartyHero& ph : party) party_pull_full(ph);
    }
    sweep_dead();
}

// port: _dw_flush, what a Deathbound boss shoots or casts while it acts carries its mark
void World::enemy_act(size_t i) {
    const bool dw = enemies[i].dw;
    const char dwk = enemies[i].dwk;
    const size_t s0 = shots.size(), z0 = zones.size();
    enemy_ai(enemies[i]);
    if (!dw) return;
    for (size_t k = s0; k < shots.size(); k++) if (!shots[k].from_hero) shots[k].dw = true;
    for (size_t k = z0; k < zones.size(); k++) { zones[k].dw = true; zones[k].dwk = dwk; }
}

void World::enemy_ai(Enemy& e) {
    const float dt = TICK_DT;
    if ((tick_n + e.id) % 12 == 0) e.asleep = std::fabs(hero.x - e.x) >= WAKE_DIST || std::fabs(hero.y - e.y) >= WAKE_DIST;
    if (e.asleep || e.hp <= 0) return;
    // failsafe: a body pushed into a wall goes back to the nearest floor
    if (e.ai != Ai::Phase && !can_stand(e.x, e.y)) {
        V2i fp = find_free_near({(int)e.x, (int)e.y}, 0);
        e.x = fp.x + 0.5f;
        e.y = fp.y + 0.5f;
    }
    e.cd = std::max(0.0f, e.cd - dt);
    e.flash = std::max(0.0f, e.flash - dt);
    deep_pull(e);
    if (e.fuse > 0) { // Ember Imp blast
        e.fuse -= dt;
        if (e.fuse <= 0) {
            if (V2{hero.x - e.x, hero.y - e.y}.len() < 1.8f) damage_hero(e.atk * 2, "Ember Imp blast");
            slashes.push_back({e.x, e.y, 3.2f, 0.3f, true});
            spawn_float(e.x, e.y, "BOOM!", 3);
            e.boom = true;
            e.hp = 0;
        }
        return;
    }
    e.mem_t = std::max(0.0f, e.mem_t - dt);
    if (e.slow_t > 0) e.slow_t = std::max(0.0f, e.slow_t - dt);
    if (e.stun_t > 0) { e.stun_t = std::max(0.0f, e.stun_t - dt); e.tele_t = 0; e.chg_t = 0; return; }
    if (e.tele_t > 0) { // telegraph, then charge
        e.tele_t -= dt;
        if (e.tele_t <= 0) e.chg_t = 0.38f;
        return;
    }
    if (e.chg_t > 0) {
        e.chg_t -= dt;
        float nx = e.x + e.chg_dx * e.spd * 3.1f * dt, ny = e.y + e.chg_dy * e.spd * 3.1f * dt;
        if (can_stand(nx, e.y)) e.x = nx;
        if (can_stand(e.x, ny)) e.y = ny;
        if (hero.alive && V2{hero.x - e.x, hero.y - e.y}.len() < 0.75f) {
            pierce_next = e.dw;
            damage_hero(e.atk + 1, e.name + " Charge");
            e.chg_t = 0;
        }
        return;
    }

    if (e.dtn_t > 0 && chase_demon(e)) return; // the Summoner's demon roared at it
    bool sees = sees_hero(e);
    if (e.tnt_t > 0) { // port: taunted, only the tank matters (seen from 12 tiles)
        e.tnt_t -= dt;
        if (hero.alive && hero.hide_t <= 0) {
            e.hunt_t = std::max(e.hunt_t, 1.0f);
            sees = V2{hero.x - e.x, hero.y - e.y}.len() < 12.0f && has_los(e.x, e.y, hero.x, hero.y);
        } else e.tnt_t = 0;
    }
    if (!minions.empty() && e.cd <= 0 && e.tnt_t <= 0) { // a minion in the way takes the blow
        float hd = 0.8f;
        if (sees) hd = std::min(hd, V2{hero.x - e.x, hero.y - e.y}.len());
        if (minion_blocks(e, hd)) return;
    }
    if (sees) {
        if (!e.chase && e.hunt_t <= 0) alert_pack(e);
        e.chase = true;
        e.mem_x = hero.x; e.mem_y = hero.y; e.mem_t = 4.5f;
        e.hunt_t = HUNT_T;
        V2 diff{hero.x - e.x, hero.y - e.y};
        float dist = diff.len();
        V2 dir = diff * (1.0f / std::max(0.01f, dist));
        V2 walk = walk_dir(e, dir);
        if (e.k == 'N') { e.face_x = dir.x; e.face_y = dir.y; }
        Ai ai = e.ai;
        if (ai == Ai::Flee) { move_enemy(e, dir * -1.0f, dt); return; }
        if (ai == Ai::Boss && e.boss && e.boss_kind >= 0) boss_phase(e, dir);
        elites_tick(e, dir, dist);
        deep_act(e, dir, dist);
        if (dist < 0.8f && e.cd <= 0) {
            e.cd = 0.95f;
            pierce_next = e.dw;
            damage_hero(elites_melee_atk(e), e.name);
            elites_on_melee(e);
            mut_on_enemy_melee(e);
            if (ai == Ai::Vamp && !enemy_has_affix(e, "Vampiric")) { e.hp = std::min(e.max_hp, e.hp + std::max(1, e.atk / 2)); spawn_float(e.x, e.y, "+HP", 2); }
            if (e.k == 'S' || e.k == 'K' || e.k == 'Z') hero.poison_t = 3.5f;
            else if (e.k == 'R' || e.k == 'H') hero.slow_t = 2.5f;
        } else if ((ai == Ai::Charger || ai == Ai::Boss) && dist > 2.2f && dist < 5.8f && e.cd <= 0) {
            e.cd = 2.6f; e.tele_t = 0.55f; e.chg_dx = dir.x; e.chg_dy = dir.y;
        } else if (ai == Ai::Kiter) {
            if (dist < 2.6f) move_enemy(e, dir * -1.0f, dt);
            else if (dist > 5.0f) move_enemy(e, walk, dt);
            if (e.cd <= 0 && dist < 6.5f) {
                e.cd = 1.7f;
                shots.push_back({e.x, e.y, dir.x * 4.6f, dir.y * 4.6f, 1.8f, e.atk, false, false});
            }
        } else if (ai == Ai::Lich) {
            if (dist < 3.0f) move_enemy(e, dir * -1.0f, dt);
            if (e.cd <= 0) {
                e.cd = 2.1f;
                for (float a : {0.0f, TAU_F * 0.25f, TAU_F * 0.5f, TAU_F * 0.75f})
                    shots.push_back({e.x, e.y, std::cos(a) * 4.5f, std::sin(a) * 4.5f, 1.9f, e.atk, false, false});
            }
        } else if (ai == Ai::Necro || (ai == Ai::Boss && e.cd <= 0)) {
            if (dist < 2.8f) move_enemy(e, dir * -1.0f, dt);
            if (e.cd <= 0) {
                e.cd = 2.2f;
                float base = std::atan2(dir.y, dir.x);
                std::vector<float> spread = ai == Ai::Necro ? std::vector<float>{-0.35f, 0.0f, 0.35f}
                                                            : std::vector<float>{-0.5f, -0.25f, 0.0f, 0.25f, 0.5f};
                for (float sp : spread)
                    shots.push_back({e.x, e.y, std::cos(base + sp) * 4.2f, std::sin(base + sp) * 4.2f, 1.8f, e.atk, false, false});
            }
        } else if (ai == Ai::Bomber) {
            if (dist < 1.4f) { e.fuse = 0.7f; spawn_float(e.x, e.y - 0.4f, "!!", 3); }
            else move_enemy(e, walk, dt);
        } else if (ai == Ai::Shield) {
            e.face_x = dir.x; e.face_y = dir.y;
            move_enemy(e, walk, dt);
        } else if (ai == Ai::Flank && walk.x == dir.x && walk.y == dir.y) {
            V2 perp = V2{-dir.y, dir.x} * (e.id % 2 == 0 ? 1.0f : -1.0f);
            move_enemy(e, (dir + perp * 0.45f).norm(), dt);
        } else {
            move_enemy(e, walk, dt);
        }
    } else if (e.hunt_t > 0 && hero.alive) {
        // it saw the hero before: it follows the real way, around walls and through corridors
        e.chase = true;
        e.hunt_t -= dt;
        V2 hd = path_dir(e);
        if (hd.x == 0 && hd.y == 0) hd = V2{hero.x - e.x, hero.y - e.y}.norm();
        move_enemy(e, hd, dt);
    } else if (e.mem_t > 0) {
        V2 md{e.mem_x - e.x, e.mem_y - e.y};
        if (md.len() > 0.4f) move_enemy(e, md.norm(), dt);
        else { e.mem_t = 0; e.chase = false; }
    } else {
        e.chase = false;
        e.pat_t -= dt;
        if (e.pat_t <= 0) {
            e.pat_t = 1.2f + rng.randf() * 1.3f;
            float ang = rng.randf() * TAU_F;
            e.pat_dx = std::cos(ang);
            e.pat_dy = std::sin(ang);
        }
        move_enemy(e, V2{e.pat_dx, e.pat_dy} * 0.45f, dt);
    }
}

// port: the projectile loop of world.gd tick (no pierce, explosions, stuns, school bolts or heal bolts yet)
void World::tick_shots() {
    if (shots.empty()) return;
    // Spatial bucket grid (4x4 tile cells) for large enemy counts: O(1) lookup with identical index order.
    constexpr int CELL = 4;
    const bool use_grid = enemies.size() > 48 && map.w > 0 && map.h > 0;
    int gw = 0, gh = 0;
    static std::vector<int> ghead, gnext;
    static std::vector<size_t> cand;
    if (use_grid) {
        gw = (map.w + CELL - 1) / CELL;
        gh = (map.h + CELL - 1) / CELL;
        ghead.assign((size_t)(gw * gh), -1);
        gnext.assign(enemies.size(), -1);
        // Insert in reverse so head->next walks ascending enemy index order
        for (size_t ei = enemies.size(); ei-- > 0;) {
            const Enemy& e = enemies[ei];
            if (e.hp <= 0) continue;
            int gx = std::clamp((int)e.x / CELL, 0, gw - 1);
            int gy = std::clamp((int)e.y / CELL, 0, gh - 1);
            int b = gy * gw + gx;
            gnext[ei] = ghead[(size_t)b];
            ghead[(size_t)b] = (int)ei;
        }
    }
    for (size_t i = shots.size(); i-- > 0;) {
        Shot& s = shots[i];
        s.x += s.vx * TICK_DT;
        s.y += s.vy * TICK_DT;
        s.t -= TICK_DT;
        if (s.t <= 0 || map.solid((int)s.x, (int)s.y)) { shots.erase(shots.begin() + (long)i); continue; }
        bool hit = false;
        if (s.from_hero) {
            auto try_hit = [&](size_t ei) -> bool {
                Enemy& e = enemies[ei];
                if (e.hp <= 0) return false;
                float dx = e.x - s.x, dy = e.y - s.y;
                if (dx * dx + dy * dy >= 0.55f * 0.55f) return false;
                if (s.pierce) {
                    if (std::find(s.hit_ids.begin(), s.hit_ids.end(), e.id) != s.hit_ids.end()) return false;
                    s.hit_ids.push_back(e.id);
                }
                if (s.stun > 0) stun_enemy(e, s.stun);
                if (s.psn > 0) envenom(e, 4.0f, 0.5f * s.psn); // Fan of Knives
                if (s.el >= 0) magic_touch(e, s.el, s.dmg);
                if (s.boom > 0) { // Explosive Arrow: blast around, the ground keeps burning
                    V2 bc{s.x, s.y};
                    if (s.bf_t > 0) add_ground(GroundKind::Fire, bc, s.bf_t, s.bf_dmg, s.bf_r);
                    slashes.push_back({.x = bc.x, .y = bc.y, .rad = s.boom, .t = 0.4f, .crit = true, .fx = 'f'});
                    float br2 = s.boom * s.boom;
                    for (Enemy& o : enemies) {
                        if (&o == &e || o.hp <= 0) continue;
                        float ox = o.x - bc.x, oy = o.y - bc.y;
                        if (ox * ox + oy * oy <= br2 && has_los(bc.x, bc.y, o.x, o.y))
                            hit_enemy(o, std::max(1, s.boom_dmg), true, V2{ox, oy}.norm());
                    }
                }
                if (s.fury > 0) blow_wt = weapon_type(); // port: a weapon shot is a basic attack
                if (s.el >= 0 && s.el < SCHOOL_N) hit_el = MAGIC_SCHOOLS[s.el].key; // a school bolt
                hit_enemy(e, s.dmg, s.crit, V2{s.vx, s.vy}.norm());
                blow_wt.clear();
                hit_el.clear();
                if (s.fury > 0) gain_fury(s.fury, 1, s.crit);
                if (s.pierce) return false;
                hit = true;
                return true;
            };
            auto run_hits = [&]() {
                if (use_grid) {
                    int gx0 = std::clamp((int)(s.x - 0.6f) / CELL, 0, gw - 1);
                    int gx1 = std::clamp((int)(s.x + 0.6f) / CELL, 0, gw - 1);
                    int gy0 = std::clamp((int)(s.y - 0.6f) / CELL, 0, gh - 1);
                    int gy1 = std::clamp((int)(s.y + 0.6f) / CELL, 0, gh - 1);
                    cand.clear();
                    for (int gy = gy0; gy <= gy1; gy++)
                        for (int gx = gx0; gx <= gx1; gx++)
                            for (int idx = ghead[(size_t)(gy * gw + gx)]; idx >= 0; idx = gnext[(size_t)idx])
                                cand.push_back((size_t)idx);
                    if (cand.size() > 1 && (gx0 != gx1 || gy0 != gy1)) std::sort(cand.begin(), cand.end());
                    for (size_t ei : cand) if (try_hit(ei)) break;
                } else {
                    for (size_t ei = 0; ei < enemies.size(); ei++) if (try_hit(ei)) break;
                }
            };
            with_hero_pid(s.owner_pid, run_hits);
        } else if (hero.alive && (hero.x - s.x) * (hero.x - s.x) + (hero.y - s.y) * (hero.y - s.y) < 0.45f * 0.45f) {
            pierce_next = s.dw;
            damage_hero(s.dmg, "Projectile");
            hit = true;
        } else if (!s.from_hero) {
            for (PartyHero& ph : party) {
                if (ph.alive && (ph.x - s.x) * (ph.x - s.x) + (ph.y - s.y) * (ph.y - s.y) < 0.45f * 0.45f) {
                    party_ensure_full(ph);
                    int prev_active = active_pid;
                    active_pid = ph.pid;
                    std::swap(hero, ph.full);
                    pierce_next = s.dw;
            damage_hero(s.dmg, "Projectile");
                    std::swap(hero, ph.full);
                    active_pid = prev_active;
                    party_pull_full(ph);
                    hit = true;
                    break;
                }
            }
            if (!hit) {
                for (Minion& t : minions)
                    if (t.mhp > 0 && t.hp > 0 && (t.x - s.x) * (t.x - s.x) + (t.y - s.y) * (t.y - s.y) < 0.4f * 0.4f) { hurt_minion(t, s.dmg); hit = true; break; }
            }
        }
        if (hit) shots.erase(shots.begin() + (long)i);
    }
    sweep_dead();
}
