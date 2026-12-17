// The rules of a running floor: hero, combat, enemies, pickups, doors and stairs.
// Ported from world.gd where marked "port"; parts marked "TEMP" are stand-ins until the real port.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <deque>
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
    return std::max(1, (int)(std::max((float)(8 + hero.lv * 2), hero.max_hp * 0.3f) * deep_heal()));
}

// port: world.gd _grant_xp, every level gives +4 life (full heal), +1 attack and a point
void World::grant_xp(int amount) {
    hero.xp += amount;
    while (hero.xp >= xp_for_next(hero.lv)) {
        hero.xp -= xp_for_next(hero.lv);
        hero.lv++;
        hero.tp++;
        hero.max_hp += 4;
        hero.hp = hero.max_hp;
        hero.atk += 1;
        spawn_float(hero.x, hero.y - 0.4f, "LEVEL " + std::to_string(hero.lv), 2);
        log_line = "You reached level " + std::to_string(hero.lv);
    }
}

// port: world.gd _award_boss_relic, one of four lasting gifts
void World::award_boss_relic() {
    hero.relics++;
    switch (rng.below(4)) {
    case 0: hero.max_hp += 8; hero.hp = hero.max_hp; spawn_float(hero.x, hero.y - 0.6f, "TITAN CORE +8 LIFE", 1); break;
    case 1: hero.ls = std::min(0.5f, hero.ls + 0.02f); spawn_float(hero.x, hero.y - 0.6f, "BLOOD GEM +2% LEECH", 1); break;
    case 2: hero.atk += 2; spawn_float(hero.x, hero.y - 0.6f, "WAR CREST +2 ATK", 1); break;
    default: hero.spd += 0.1f; spawn_float(hero.x, hero.y - 0.6f, "WIND FEATHER +SPEED", 1); break; // TEMP: spd_cap per class not ported
    }
}

// port: world.gd _award_enemy_kill (no gear drops, mutators, curses, pacts or ascension yet)
void World::award_kill(const Enemy& e) {
    bool is_b = e.boss, is_el = e.elite;
    hero.kills++;
    if (is_b) hero.boss_kills++;
    hero.combo = std::min(5, hero.combo + 1);
    hero.combo_t = 5.5f;
    float combo_mult = 1.0f + (float)(hero.combo - 1) * 0.10f;
    float xp_gear = 1.0f + (gear_mod(M_XP) + std::min(100, gear_stat("xp"))) / 100.0f;
    float gold_gear = 1.0f + (gear_mod(M_GOLD) + std::min(100, gear_stat("gold"))) / 100.0f;
    int xp_gain = round_i((is_b ? 25.0 + floor_num * 6 : 6.0 + floor_num * 2.5) * (is_el ? 1.6 : 1.0) * combo_mult * xp_gear);
    int g_gain = round_i((is_b ? 30.0 + floor_num * 7 : 3.0 + floor_num * 2) * (is_el ? 1.6 : 1.0) * combo_mult * gold_gear);
    if (floor_num < 20 && !is_b) { // packed first floors: each monster pays a bit less
        xp_gain = std::max(1, round_i(xp_gain * (0.6f + 0.4f * early01(floor_num))));
        g_gain = std::max(1, round_i(g_gain * early_loot(floor_num)));
    }
    grant_xp(xp_gain);
    items.push_back({'$', e.x, e.y, g_gain});
    V2 at{e.x, e.y};
    if (is_b) { // port: boss loot, one piece (Hell, elders and the Void pay more, later)
        roll_gear_drop(floor_num % 25 == 0 ? Source::Ancient : Source::Boss, at);
        award_boss_relic();
    } else {
        try_gear_drop(is_el ? Source::Elite : Source::Enemy, at);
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
    if (is_safe) return true;
    return enemies.empty() || (floor_kills >= need_kills && !boss_alive());
}

// port: sight of the hero on lit and dark floors
int World::sight() const { return dark ? std::max(3, hero.vis - 2) : std::min(14, hero.vis + 5); }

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

// port: melee blow of world.gd _melee_blow, up to 3 nearest enemies (6.7.0 multihit)
void World::hero_attack() {
    std::string wt = weapon_type();
    const WeaponDef* wd = weapon_def(wt);
    if (!wd) wd = weapon_def("Sword");
    hero.cd = wd->cd;
    float dmg = hero.atk * wd->mult;
    bool crit = rng.randf() < eff_crit();
    if (crit) dmg *= 1.75f;
    V2 face = V2{hero.fx, hero.fy}.norm();
    float reach = wd->ranged ? 0.85f : wd->reach; // TEMP: ranged weapons swing like a sword until projectiles exist
    float rad = wd->ranged ? 1.05f : wd->rad;
    // the blow stops at the first wall
    float hx = hero.x, hy = hero.y;
    for (float s = 0.1f; s <= reach + 1e-4f; s += 0.1f) {
        float nx = hero.x + face.x * s, ny = hero.y + face.y * s;
        if (map.solid((int)std::floor(nx), (int)std::floor(ny))) break;
        hx = nx; hy = ny;
    }
    slashes.push_back({hx, hy, rad, 0.15f, crit});
    std::vector<std::pair<float, size_t>> near;
    for (size_t i = 0; i < enemies.size(); i++) {
        const Enemy& e = enemies[i];
        V2 ev{e.x - hero.x, e.y - hero.y};
        if (!has_los(hero.x, hero.y, e.x, e.y)) continue;
        bool in_swing = ev.len() <= reach + rad * 0.75f && (ev.len() < 0.5f || face.dot(ev.norm()) > 0.5f);
        if (in_swing || V2{e.x - hx, e.y - hy}.len() <= rad) near.push_back({ev.len(), i});
    }
    std::sort(near.begin(), near.end());
    if (near.size() > 3) near.resize(3);
    // hit from the farthest index first so erasing dead ones keeps the others valid
    std::vector<size_t> idx;
    for (auto& n : near) idx.push_back(n.second);
    std::sort(idx.rbegin(), idx.rend());
    V2 kb = face * (wt == "Hammer" || wt == "Maul" ? 1.8f : 1.0f);
    for (size_t i : idx) hit_enemy(enemies[i], std::max(1, (int)std::round(dmg)), crit, kb);
    std::erase_if(enemies, [](const Enemy& e) { return e.hp <= 0; });
}

// port: world.gd _hit_enemy (knockback and life steal; burns, aspects and attributes later)
void World::hit_enemy(Enemy& e, int dmg, bool crit, V2 kb) {
    dmg += gear_stat("atk"); // port: eff_dmg = dmg + gear atk + m_atk - 1
    e.hp -= dmg;
    if (!e.nokb) {
        float kx = e.x + kb.x * 0.32f, ky = e.y + kb.y * 0.32f;
        if (can_stand(kx, e.y)) e.x = kx;
        if (can_stand(e.x, ky)) e.y = ky;
    }
    float eff_ls = hero.ls + gear_mod(M_LS) / 100.0f;
    if (eff_ls > 0 && hero.hp < hero.max_hp) {
        int steal = std::min((int)std::ceil(dmg * eff_ls * deep_heal()), std::max(2, (int)(hero.max_hp * 0.06f)));
        hero.hp = std::min(hero.max_hp, hero.hp + steal);
    }
    e.flash = 0.14f;
    e.hunt_t = 12.0f; // a hit wakes it and starts a hunt
    e.asleep = false;
    spawn_float(e.x, e.y - 0.3f, std::to_string(dmg), crit ? 1 : 0);
    if (e.hp > 0) return;
    floor_kills++;
    award_kill(e);
    if (floor_kills == need_kills && !boss_alive()) log_line = "The stairs are open";
    if (e.boss) log_line = e.name + " is slain";
}

// port: armor of world.gd _damage_player (no gear, dodge or powers yet)
void World::damage_hero(int raw, const std::string& src) {
    if (!hero.alive || hero.invuln > 0) return;
    int total_def = hero.def + gear_stat("def"); // def + gear + m_def(1) - 1
    int dmg = std::max(1, std::max(raw - total_def, (int)std::ceil(raw * chip_damage())));
    if (hero.cls == "Warrior" || hero.cls == "Paladin") dmg = std::max(1, (int)(dmg * 0.65f)); // tanks
    hero.hp -= dmg;
    hero.flash = 0.14f;
    spawn_float(hero.x, hero.y - 0.4f, "-" + std::to_string(dmg), 3);
    if (hero.hp <= 0) {
        hero.hp = 0;
        hero.alive = false;
        log_line = "Slain by " + src + " on floor " + std::to_string(floor_num);
    }
}

void World::pickup() {
    for (size_t i = 0; i < items.size();) {
        Item& it = items[i];
        if (V2{it.x - hero.x, it.y - hero.y}.len() > 0.6f) { i++; continue; }
        if (it.k == 'G') { // a full bag leaves the piece on the floor
            if (!give_gear(it.gear)) { i++; continue; }
        } else if (it.k == '!') {
            hero.pot++;
            spawn_float(hero.x, hero.y, "+1 POT", 2);
        } else if (it.k == 'C') { // port: a chest pays gold and may hold a piece
            hero.gold += it.v;
            spawn_float(hero.x, hero.y, "+" + std::to_string(it.v) + "G", 4);
            Item chest = it;
            items.erase(items.begin() + (long)i);
            try_gear_drop(chest.sec ? Source::Vault : Source::Chest, {chest.x, chest.y});
            continue;
        } else {
            hero.gold += it.v;
            spawn_float(hero.x, hero.y, "+" + std::to_string(it.v) + "G", 4);
        }
        items.erase(items.begin() + (long)i);
    }
}

// port: heroes open and close doors with the door key, monsters never do
void World::use_door() {
    int best_x = -1, best_y = -1;
    float best = 1.6f; // reach of the door key, in tiles from the hero to the door center
    int cx = (int)hero.x, cy = (int)hero.y;
    for (int y = cy - 2; y <= cy + 2; y++)
        for (int x = cx - 2; x <= cx + 2; x++) {
            char c = map.at(x, y);
            if (c != tile::DOOR && c != tile::DOOR_OPEN) continue;
            float d = V2{x + 0.5f - hero.x, y + 0.5f - hero.y}.len();
            if (d < best) { best = d; best_x = x; best_y = y; }
        }
    if (best_x < 0) return;
    if (map.at(best_x, best_y) == tile::DOOR) { map.set(best_x, best_y, tile::DOOR_OPEN); flow_from = {-1, -1}; return; }
    // never close a door on someone
    auto on = [&](float x, float y) { return (int)std::floor(x) == best_x && (int)std::floor(y) == best_y; };
    if (on(hero.x, hero.y)) return;
    for (const Enemy& e : enemies) if (on(e.x, e.y)) return;
    map.set(best_x, best_y, tile::DOOR);
    flow_from = {-1, -1};
}

// ---------- enemies ----------

constexpr int FLOW_R = 26;     // port: radius of the flow field
constexpr float WAKE_DIST = 20.0f;
constexpr float HUNT_T = 12.0f;
constexpr float ENEMY_REACH = 0.85f;
constexpr float ENEMY_CD = 1.0f; // TEMP: per kind attack speed comes with the AI port

// Distances in steps from the hero, walls and closed doors block. Enemies walk downhill.
void World::build_flow() {
    V2i h{(int)hero.x, (int)hero.y};
    if (h == flow_from && !flow.empty()) return;
    flow_from = h;
    flow.assign((size_t)(map.w * map.h), -1);
    std::deque<V2i> q;
    flow[(size_t)(h.y * map.w + h.x)] = 0;
    q.push_back(h);
    const V2i n4[4] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    while (!q.empty()) {
        V2i c = q.front();
        q.pop_front();
        int d = flow[(size_t)(c.y * map.w + c.x)];
        if (d >= FLOW_R) continue;
        for (V2i n : n4) {
            int nx = c.x + n.x, ny = c.y + n.y;
            if (!map.inside(nx, ny) || map.solid(nx, ny)) continue;
            int& f = flow[(size_t)(ny * map.w + nx)];
            if (f >= 0) continue;
            f = d + 1;
            q.push_back({nx, ny});
        }
    }
}

void World::tick_enemies() {
    if (!hero.alive) return;
    build_flow();
    for (Enemy& e : enemies) {
        e.flash = std::max(0.0f, e.flash - TICK_DT);
        e.cd = std::max(0.0f, e.cd - TICK_DT);
        // port: far enemies sleep, so huge floors cost nothing
        e.asleep = std::abs(hero.x - e.x) >= WAKE_DIST || std::abs(hero.y - e.y) >= WAKE_DIST;
        if (e.asleep) continue;
        V2 to{hero.x - e.x, hero.y - e.y};
        float dist = to.len();
        if (dist <= (float)sight() && has_los(e.x, e.y, hero.x, hero.y)) e.hunt_t = HUNT_T;
        else e.hunt_t = std::max(0.0f, e.hunt_t - TICK_DT);
        if (e.hunt_t <= 0) continue;
        if (dist <= ENEMY_REACH) {
            if (e.cd <= 0) { e.cd = ENEMY_CD; damage_hero(e.atk, e.name); }
            continue;
        }
        V2 dir = to.norm();
        if (dist > 1.5f || !has_los(e.x, e.y, hero.x, hero.y)) {
            // walk the flow field: step to the neighbour tile closest to the hero
            int ex = (int)e.x, ey = (int)e.y;
            int here = flow.empty() ? -1 : flow[(size_t)(ey * map.w + ex)];
            int best = here < 0 ? 1 << 30 : here;
            V2i step{0, 0};
            const V2i n4[4] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
            for (V2i n : n4) {
                int nx = ex + n.x, ny = ey + n.y;
                if (!map.inside(nx, ny)) continue;
                int f = flow[(size_t)(ny * map.w + nx)];
                if (f >= 0 && f < best) { best = f; step = n; }
            }
            if (step != V2i{0, 0}) dir = V2{ex + step.x + 0.5f - e.x, ey + step.y + 0.5f - e.y}.norm();
            else if (here < 0) continue; // out of the field: wait
        }
        float sp = e.spd * TICK_DT;
        move_body(e.x, e.y, dir.x * sp, dir.y * sp);
    }
}

// ---------- the tick ----------

void World::tick(const Input& in) {
    tick_n++;
    time_s += TICK_DT;
    for (Slash& s : slashes) s.t -= TICK_DT;
    std::erase_if(slashes, [](const Slash& s) { return s.t <= 0; });
    for (Float& f : floats) { f.t -= TICK_DT; f.y -= 0.6f * TICK_DT; }
    std::erase_if(floats, [](const Float& f) { return f.t <= 0; });
    if (!hero.alive) return;

    hero.cd = std::max(0.0f, hero.cd - TICK_DT);
    hero.flash = std::max(0.0f, hero.flash - TICK_DT);
    hero.invuln = std::max(0.0f, hero.invuln - TICK_DT);
    if (hero.combo_t > 0) { hero.combo_t = std::max(0.0f, hero.combo_t - TICK_DT); if (hero.combo_t <= 0) hero.combo = 0; }

    V2 mv{in.dx, in.dy};
    if (mv.len() > 1.0f) mv = mv.norm();
    if (mv.len() > 0.01f) {
        float spd = hero.spd * (1.0f + std::min(25.0f, (float)(gear_mod(M_SPD) + gear_stat("spd"))) / 100.0f);
        move_body(hero.x, hero.y, mv.x * spd * TICK_DT, mv.y * spd * TICK_DT);
        if (in.aim_x == 0 && in.aim_y == 0) { V2 f = mv.norm(); hero.fx = f.x; hero.fy = f.y; }
    }
    if (in.aim_x != 0 || in.aim_y != 0) { V2 f = V2{in.aim_x, in.aim_y}.norm(); hero.fx = f.x; hero.fy = f.y; }
    if (in.door) use_door();
    if (in.potion && hero.pot > 0 && hero.hp < hero.max_hp) {
        hero.pot--;
        int heal = potion_heal();
        hero.hp = std::min(hero.max_hp, hero.hp + heal);
        spawn_float(hero.x, hero.y, "+" + std::to_string(heal) + " HP", 2);
    }
    if (in.attack && hero.cd <= 0) hero_attack();
    pickup();
    tick_enemies();

    if ((int)hero.x == stairs.x && (int)hero.y == stairs.y && stairs_unlocked()) next_floor();
}

std::string World::status_line() const {
    char buf[256];
    std::snprintf(buf, sizeof buf, "tick %ld | F%d %s%s | %s LV %d (%d/%d xp) %d/%d HP atk %d pot %d gold %d kills %d | enemies %zu left %d%s",
                  tick_n, floor_num, biome_name().c_str(), dark ? " (dark)" : "", hero.cls.c_str(), hero.lv, hero.xp,
                  xp_for_next(hero.lv), hero.hp, hero.max_hp, hero.atk, hero.pot, hero.gold, hero.kills, enemies.size(), enemies_left(),
                  stairs_unlocked() ? " | STAIRS OPEN" : "");
    return buf;
}
