// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Spells on keys 1 to 5, five per class, learned at levels 3, 6, 10, 16 and 24.
// port: spells.gd (cast, _effect, helpers), world.gd _tick_ground, _tick_auras and the buff timers of Spells.tick.
// Ranks and Empowers come from talents.cpp. Eternal, attributes and Multicast are at their base value.
#include "world.h"

#include <algorithm>
#include <cmath>

namespace {
constexpr float TAU = 6.2831853f;
constexpr int LEVELS[5] = {3, 6, 10, 16, 24};
constexpr float FURY_COST[5] = {20, 25, 35, 60, 100};
constexpr float FURY_POWER = 2.6f, FURY_WAIT = 0.7f;
constexpr float AURA_R = 5.0f;

struct SpellDef { const char* name; int mana; float cd; float cast; const char* icon = ""; const char* text = ""; };
struct ClassSpells { const char* cls; SpellDef s[5]; };

// port: spells.gd LIST (name, mana, cooldown, cast time)
const ClassSpells LIST[] = {
    {"Warrior", {{"Shield Bash", 4, 6, 0, "sp_shield_bash", "Stuns the enemies in front of you"}, {"War Cry", 6, 14, 0, "sp_war_cry", "You and your friends nearby hit 30% harder and 25% faster for 6 s"}, {"Leap Slam", 8, 9, 0, "sp_leap_slam", "Jump forward and crush everyone where you land"}, {"Bladestorm", 18, 20, 0, "sp_bladestorm", "Spin for 3 s, cutting everything around you"}, {"Avatar of War", 30, 50, 0.8f, "sp_avatar", "For 10 s you hit 30% harder and take half damage"}}},
    {"Rogue", {{"Poison Blade", 4, 9, 0, "sp_poison_blade", "Your next 14 hits poison hard, two more per rank"}, {"Smoke Bomb", 6, 13, 0, "sp_smoke_bomb", "Vanish for 3 s and leave a poison cloud that eats enemies for 6 s"}, {"Fan of Knives", 7, 7, 0, "sp_fan_of_knives", "Throws 16 poisoned knives all around"}, {"Shadow Dance", 16, 18, 0, "sp_shadow_dance", "Jump from enemy to enemy, striking up to 5 of them"}, {"Death Mark", 28, 30, 0.5f, "sp_death_mark", "A huge strike that makes the enemy bleed. If it dies, the mark bursts on all around"}}},
    {"Mage", {{"Frost Nova", 6, 9, 0, "sp_frost_nova", "Freezes the enemies around you"}, {"Flame Wave", 8, 8, 0, "sp_flame_wave", "A wall of fire rolls out where you aim and keeps burning for 6 s"}, {"Chain Lightning", 9, 6, 0, "sp_chain_lightning", "Lightning that jumps between up to 7 enemies"}, {"Meteor", 18, 14, 0.7f, "sp_meteor", "A meteor falls where you aim and leaves a crater that burns for 10 s"}, {"Blizzard", 28, 30, 1.2f, "sp_blizzard", "A storm of ice for 7 s that hurts and freezes"}}},
    {"Paladin", {{"Judgment", 5, 6, 0, "sp_judgment", "A holy hammer that flies forward and heals you and your friends"}, {"Consecrate", 7, 13, 0, "sp_consecrate", "A holy circle that walks with you, burns enemies, heals and protects friends"}, {"Divine Shield", 9, 22, 0, "sp_divine_shield", "You and your friends nearby can't be hurt for 2.5 s"}, {"Lay on Hands", 20, 45, 0.5f, "sp_lay_on_hands", "Fully heals the most hurt friend, the others near you heal 30%"}, {"Last Stand", 30, 60, 1.0f, "sp_last_stand", "Friends near you heal 25% and take half damage for 8 s"}}},
    {"Ranger", {{"Snare Trap", 4, 7, 0, "sp_snare_trap", "A hidden trap that blows up, hurting and holding every enemy near it"}, {"Piercing Shot", 5, 6, 0, "sp_piercing_shot", "An arrow that goes through every enemy"}, {"Rain of Arrows", 8, 10, 0, "sp_rain_of_arrows", "Arrows rain for 5 s on the place you aim at"}, {"Explosive Arrow", 14, 10, 0.3f, "sp_explosive_arrow", "An arrow that explodes on the first enemy and sets the ground on fire for 5 s"}, {"Call of the Wild", 30, 45, 1.0f, "sp_call_wild", "Three wolves fight by your side for 20 s"}}},
    {"Shaman", {{"Lightning Bolt", 4, 3.5f, 0, "sp_lightning_bolt", "A fast bolt that stuns"}, {"Healing Wave", 6, 9, 0, "sp_healing_wave", "Heals you and your friends nearby, who attack 25% faster for 5 s"}, {"Earthquake", 9, 12, 0, "sp_earthquake", "Shakes the ground, hurts and stuns everyone near"}, {"Chain Heal", 16, 14, 0, "sp_chain_heal", "A heal that jumps between up to 4 friends and protects them for 4 s"}, {"Storm Totem", 30, 45, 1.0f, "sp_storm_totem", "A totem that throws lightning and hastens friends for 12 s"}}},
    {"Summoner", {{"Raise Archer", 12, 8, 0, "sp_raise_archer", "A skeleton archer shoots for you until it is slain (3 at most)"}, {"Bone Shield", 6, 14, 0, "sp_bone_shield", "Bones absorb damage for 10 s and spin around you, cutting the enemies near. Half the bones for friends"}, {"Soul Harvest", 9, 11, 0, "sp_soul_harvest", "Drains life from every enemy near you, friends heal half of it"}, {"Bone Golem", 30, 30, 1.0f, "sp_bone_golem", "A slow golem that crushes and stuns until it is slain"}, {"Summon Demon", 44, 60, 1.8f, "sp_summon_demon", "A huge demon of fire fights until slain and roars, so the monsters go for it instead of you"}}},
    {"Cleric", {{"Smite", 4, 3.5f, 0, "sp_smite", "A holy bolt that also heals the most hurt friend"}, {"Sanctuary", 7, 14, 0, "sp_sanctuary", "A holy circle that walks with you, heals and protects friends, burns enemies"}, {"Guardian Angel", 10, 25, 0, "sp_guardian_angel", "For 10 s, friends take 20% less damage and a deadly blow leaves them at 1 HP"}, {"Holy Nova", 16, 12, 0, "sp_holy_nova", "Light bursts from you, hurting enemies and healing friends"}, {"Divine Hymn", 34, 60, 1.5f, "sp_divine_hymn", "Friends heal 50%, can't be hurt for 2.5 s and hit 30% harder for 8 s"}}},
};

const SpellDef& spell_of(const std::string& cls, int i) {
    for (const auto& c : LIST)
        if (cls == c.cls) return c.s[i];
    return LIST[0].s[i];
}

V2 from_angle(float a) { return {std::cos(a), std::sin(a)}; }
} // namespace

const char* spell_name(const std::string& cls, int i) { return spell_of(cls, i).name; }
const char* spell_icon(const std::string& cls, int i) { return spell_of(cls, i).icon; }
const char* spell_text(const std::string& cls, int i) { return spell_of(cls, i).text; }
int spell_level(int i) { return LEVELS[i]; }
int spell_base_cost(const std::string& cls, int i) {
    bool fury = cls == "Warrior" || cls == "Rogue" || cls == "Ranger";
    return fury ? (int)FURY_COST[i] : spell_of(cls, i).mana;
}
float spell_base_cd(const std::string& cls, int i) {
    bool fury = cls == "Warrior" || cls == "Rogue" || cls == "Ranger";
    return spell_of(cls, i).cd * (fury ? FURY_WAIT : 1.0f);
}

bool World::spell_known(int i) const { return hero.lv >= LEVELS[i]; }

// port: spells.gd cost
float World::spell_cost(int i) const {
    if (pylon_free_cast()) return 0.0f;
    float hat = (1.0f - gpow("Hat") / 100.0f) * (1.0f - et.mpcost / 100.0f) * ab_c(i + 1); // Spellweaver, Overflow, rank and Thrifty
    if (uses_fury()) return FURY_COST[i] * hat;
    return (float)spell_of(hero.cls, i).mana * hat * (1.0f + hero.lv * 0.02f);
}

// port: spells.gd cooldown
float World::spell_wait(int i) const {
    return spell_of(hero.cls, i).cd * (uses_fury() ? FURY_WAIT : 1.0f) * (1.0f - gpow("Tome") / 100.0f) * (1.0f - et.cdr / 100.0f) * ab_w(i + 1) *
           attr_cut(AT_CAST);
}

// port: the farthest free spot along a line, never through walls
V2 World::reach(V2 from, V2 dir, float dist) const {
    V2 best = from;
    int steps = (int)(dist / 0.25f);
    for (int s = 1; s <= steps; s++) {
        V2 q = from + dir * (s * 0.25f);
        if (map.solid((int)std::floor(q.x), (int)std::floor(q.y))) break;
        if (can_stand(q.x, q.y)) best = q;
    }
    return best;
}

// port: on the cursor up to far, without a mouse always at dist
float World::aimed(float dist, float far) const {
    return hero.aim_d > 0 ? clampf(hero.aim_d, 0.5f, std::max(dist, far)) : dist;
}

// port: Spells._stun (bosses take 30%)
void World::stun_enemy(Enemy& e, float t) {
    if (e.ai == Ai::Boss) t *= 0.3f;
    e.stun_t = std::max(e.stun_t, t);
}

// port: _heal_hero (also washes Doom away). The Eternal "heal" raises every heal, "care" the heals of the
// hero's own skill, spells and passive (Godot _healer), and Wither halves them (6.6.0)
void World::heal_hero(int amount, bool care) {
    amount = (int)((float)amount * (1.0f + (et.heal + (care ? et.care : 0.0f)) / 100.0f) * (hero.wit_t > 0.0f ? 0.5f : 1.0f));
    if (!hero.alive) return;
    soothe(amount);
    if (hero.hp >= hero.max_hp) return;
    hero.hp = std::min(hero.max_hp, hero.hp + amount);
    spawn_float(hero.x, hero.y, "+" + std::to_string(amount) + " HP", 2);
}

Ground& World::add_ground(GroundKind k, V2 at, float life, int dmg, float r) {
    Ground g;
    g.kind = k; g.x = at.x; g.y = at.y; g.t = g.life = life; g.dmg = dmg; g.r = r;
    g.owner_pid = active_pid;
    grounds.push_back(g);
    return grounds.back();
}

// port: spells.gd cast. True when it went off (or started channeling)
bool World::cast_spell(int i) {
    if (i < 0 || i >= 5 || !hero.alive || is_safe) return false;
    if (mut_silenced()) return false;
    const std::string& slot_id = hero.sl[(size_t)i];
    if (slot_id == "-") return false;
    if (!slot_id.empty()) return cast_school_spell(slot_id, false);
    if (!spell_known(i)) { spawn_float(hero.x, hero.y - 0.6f, "LEVEL " + std::to_string(LEVELS[i]), 3); return false; }
    if (hero.sp_cd[(size_t)i] > 0 || hero.chan_t > 0) return false;
    const SpellDef& sp = spell_of(hero.cls, i);
    float mp = spell_cost(i);
    if (hero.mp < mp) { spawn_float(hero.x, hero.y - 0.6f, uses_fury() ? "NO FURY" : "NO MANA", 3); return false; }
    bool echo = mp > 0.0f && asp("echo") > 0 && rng.below(100) < asp("echo");
    if (!echo) hero.mp -= mp;
    else spawn_float(hero.x, hero.y - 0.9f, "ECHO!", 4);
    hero.sp_cd[(size_t)i] = spell_wait(i);
    if (sp.cast > 0) { // the strong ones channel first
        hero.chan_t = hero.chan_max = sp.cast * attr_cut(AT_CAST);
        hero.chan_i = i;
        std::string up = sp.name;
        for (char& ch : up) ch = (char)std::toupper((unsigned char)ch);
        spawn_float(hero.x, hero.y - 0.8f, up, 1);
        return true;
    }
    spell_effect(i);
    return true;
}

// port: spells.gd _effect, the spell itself (single player: "friends" is the hero)
void World::spell_effect(int i) {
    hero.spell_n++;
    hero.spell_last = i;
    const std::string n = spell_of(hero.cls, i).name;
    int up = ab_up(i + 1); // the rank of this ability
    float m = ab_m(i + 1), area = ab_a(i + 1), lng = ab_t(i + 1);
    int more = ab_more_of(up);
    int atk = (int)(hero.atk * m * (uses_fury() ? FURY_POWER : 1.0f) * (1.0f + et.spell / 100.0f)); // Focus, Archmage...
    V2 at{hero.x, hero.y};
    V2 face = V2{hero.fx, hero.fy}.norm();
    if (face.len() < 0.5f) face = {1, 0};
    // healers reach farther and heal more with rank and rare off hands, and with the Wide and Fierce Empowers
    float ha = heal_area(up) * (1.0f + 0.3f * aug_n(i + 1, AUG_WIDE));
    float hm = heal_pow(up) * (1.0f + 0.3f * aug_n(i + 1, AUG_FIERCE));
    auto around = [&](V2 c, float rad) {
        std::vector<Enemy*> out;
        for (Enemy& e : enemies)
            if (e.hp > 0 && V2{e.x - c.x, e.y - c.y}.len() <= rad && has_los(c.x, c.y, e.x, e.y)) out.push_back(&e);
        return out;
    };
    auto hit = [&](Enemy& e, int dmg, V2 kb) { if (e.hp > 0) hit_enemy(e, std::max(1, dmg), true, kb); };
    auto away = [](const Enemy& e, V2 c) { return V2{e.x - c.x, e.y - c.y}.norm(); };
    auto shot = [&](V2 dir, float spd, int dmg, float life, bool pierce) -> Shot& {
        Shot s{at.x + dir.x * 0.4f, at.y + dir.y * 0.4f, dir.x * spd, dir.y * spd, life, std::max(1, dmg), true, true, 0};
        s.pierce = pierce;
        s.owner_pid = active_pid;
        shots.push_back(s);
        return shots.back();
    };
    // the nearest visible enemy not yet in done, closer than bd
    auto nearest = [&](V2 from, float bd, const std::vector<int>& done) -> Enemy* {
        Enemy* best = nullptr;
        for (Enemy& e : enemies) {
            if (e.hp <= 0 || std::find(done.begin(), done.end(), e.id) != done.end()) continue;
            float d = V2{e.x - from.x, e.y - from.y}.len();
            if (d < bd && has_los(from.x, from.y, e.x, e.y)) { bd = d; best = &e; }
        }
        return best;
    };

    if (n == "Shield Bash") {
        V2 hc = reach(at, face, 1.0f);
        slashes.push_back({hc.x, hc.y, 1.4f * area, 0.2f, true});
        for (Enemy* e : around(hc, 1.4f * area)) { stun_enemy(*e, 1.6f * lng); hit(*e, (int)(atk * 1.5f), face); }
    } else if (n == "War Cry") {
        for_each_ally_near(at, 5.0f * area, true, true, [&](int) {
            hero.rage_t = std::max(hero.rage_t, 6.0f * lng);
            hero.haste_t = std::max(hero.haste_t, 6.0f * lng);
            spawn_float(hero.x, hero.y - 0.5f, "RAGE", 1);
        });
        slashes.push_back({at.x, at.y, 5.0f * area, 0.3f, true});
        taunt_area(up, 5.0f * lng); // and every enemy around turns on the warrior
    } else if (n == "Leap Slam") {
        V2 land = reach(at, face, aimed(3.5f));
        hero.x = land.x; hero.y = land.y; hero.invuln = std::max(hero.invuln, 0.4f);
        slashes.push_back({land.x, land.y, 2.1f * area, 0.3f, true});
        for (Enemy* e : around(land, 2.1f * area)) { e->slow_t = std::max(e->slow_t, 2.5f * lng); hit(*e, (int)(atk * 2.4f), away(*e, land)); }
    } else if (n == "Poison Blade") {
        hero.venom = 14 + 2 * up; hero.venom_m = m;
        spawn_float(hero.x, hero.y - 0.5f, "VENOM", 2);
    } else if (n == "Smoke Bomb") {
        hero.hide_t = 3.0f * lng; hero.invuln = std::max(hero.invuln, 0.5f);
        for (Enemy& e : enemies) if (e.ai != Ai::Boss) { e.mem_t = 0; e.hunt_t = 0; }
        slashes.push_back({at.x, at.y, 2.2f, 0.45f, false});
        add_ground(GroundKind::Toxic, at, 6.0f * lng, std::max(1, (int)(atk * 0.7f)), 2.4f * area).m = m; // the smoke is poison
    } else if (n == "Fan of Knives") {
        for (int k = 0; k < 16; k++) { Shot& kn = shot(from_angle(k * TAU / 16), 9.0f, (int)(atk * 1.9f), 0.7f * area, false); kn.psn = m; kn.look = 'b'; }
    } else if (n == "Frost Nova") {
        for (Enemy* e : around(at, 3.0f * area)) { stun_enemy(*e, 2.5f * lng); hit(*e, (int)(atk * 1.8f), away(*e, at)); }
        slashes.push_back({.x = at.x, .y = at.y, .rad = 3.0f * area, .t = 0.35f, .crit = false, .fx = 'i'});
    } else if (n == "Flame Wave") { // four patches of fire in a line up to the cursor
        V2 end = reach(at, face, std::max(2.2f, aimed(4.5f, 5.5f)));
        float ln = std::max(1.2f, V2{end.x - at.x, end.y - at.y}.len());
        std::vector<int> done;
        for (int k = 0; k < 4; k++) {
            V2 spot = at + face * (0.9f + (ln - 0.9f) * k / 3.0f);
            add_ground(GroundKind::Fire, spot, 6.0f * lng, std::max(1, (int)(atk * 0.45f)), 1.05f * area);
            slashes.push_back({.x = spot.x, .y = spot.y, .rad = 1.0f * area, .t = 0.35f, .crit = true, .fx = 'f'});
            for (Enemy* e : around(spot, 1.05f * area)) {
                if (std::find(done.begin(), done.end(), e->id) != done.end()) continue;
                done.push_back(e->id);
                ignite(*e, 4.0f * lng, 0.4f * m);
                hit(*e, (int)(atk * 1.6f), face);
            }
        }
    } else if (n == "Chain Lightning") {
        V2 from = at; std::vector<int> done;
        for (int jump = 0; jump < 7 + more; jump++) {
            Enemy* b = nearest(from, jump == 0 ? 6.5f : 3.8f * area, done);
            if (!b) break;
            done.push_back(b->id);
            V2 to{b->x, b->y};
            slashes.push_back({.x = to.x, .y = to.y, .rad = 0.7f, .t = 0.3f, .crit = true, .bolt = true, .bx = from.x, .by = from.y});
            stun_enemy(*b, 0.4f * lng);
            hit(*b, (int)(atk * 2.6f), (to - from).norm());
            from = to;
        }
        if (done.empty()) spawn_float(hero.x, hero.y - 0.6f, "NO TARGET", 0);
    } else if (n == "Judgment") {
        shot(face, 8.5f, (int)(atk * 2.6f), 1.2f, true).look = 's'; // a hammer of light
        for_each_ally_near(at, 7.0f * ha, true, true, [&](int) {
            heal_hero(std::max(2, (int)(hero.max_hp * 0.06f * m)), true);
        });
    } else if (n == "Consecrate" || n == "Sanctuary") { // one circle per hero, it walks with you
        int my_opid = active_pid;
        std::erase_if(grounds, [&](const Ground& g) { return g.kind == GroundKind::Holy && g.owner_pid == my_opid; });
        Ground& g = add_ground(GroundKind::Holy, at, 8.0f * lng, std::max(1, (int)(atk * 0.7f)), 3.5f * ha);
        g.m = hm;
    } else if (n == "Divine Shield") {
        for_each_ally_near(at, 6.0f * ha, true, true, [&](int) {
            hero.invuln = std::max(hero.invuln, 2.5f * lng);
            spawn_float(hero.x, hero.y - 0.5f, "SHIELDED", 4);
        });
    } else if (n == "Snare Trap") {
        int my_opid = active_pid;
        int mine = 0;
        for (const Ground& g : grounds) mine += (g.kind == GroundKind::Trap && g.owner_pid == my_opid);
        if (mine >= 3 + more)
            for (size_t k = 0; k < grounds.size(); k++)
                if (grounds[k].kind == GroundKind::Trap && grounds[k].owner_pid == my_opid) { grounds.erase(grounds.begin() + (long)k); break; }
        V2 tp = reach(at, face, aimed(1.0f, 3.0f));
        Ground& g = add_ground(GroundKind::Trap, tp, 25.0f, atk * 3, 1.9f * area);
        g.st = 2.2f * lng;
    } else if (n == "Piercing Shot") {
        shot(face, 12.0f, (int)(atk * 3.2f), 1.1f, true).look = 'a';
    } else if (n == "Rain of Arrows") {
        add_ground(GroundKind::Rain, reach(at, face, aimed(4.0f, 6.5f)), 5.0f * lng, std::max(1, (int)(atk * 1.3f)), 2.3f * area);
    } else if (n == "Lightning Bolt") {
        { Shot& lb = shot(face, 11.0f, (int)(atk * 1.8f), 0.9f, false); lb.stun = 0.8f * lng; lb.look = 'r'; }
    } else if (n == "Healing Wave") {
        for_each_ally_near(at, 7.0f * ha, true, true, [&](int) {
            heal_hero(std::max(4, (int)(hero.max_hp * 0.22f * hm)), true);
            hero.haste_t = std::max(hero.haste_t, 5.0f * lng);
        });
        slashes.push_back({.x = at.x, .y = at.y, .rad = 7.0f * ha, .t = 0.45f, .crit = false, .fx = 'h'});
    } else if (n == "Earthquake") {
        for (Enemy* e : around(at, 3.6f * area)) { stun_enemy(*e, 1.2f * lng); hit(*e, atk * 2, away(*e, at)); }
        slashes.push_back({at.x, at.y, 3.6f * area, 0.4f, true});
    } else if (n == "Bone Shield") {
        int self_pid = active_pid;
        int self_bones = std::max(4, (int)(hero.max_hp * 0.35f * m));
        for_each_ally_near(at, 6.0f * area, true, true, [&](int pid) {
            int b = (pid == self_pid) ? self_bones : std::max(2, self_bones / 2);
            hero.bone = std::max(hero.bone, b);
            hero.bone_t = std::max(hero.bone_t, 10.0f * lng);
            spawn_float(hero.x, hero.y - 0.5f, "BONE SHIELD", 2);
        });
        std::erase_if(grounds, [&](const Ground& g) { return g.kind == GroundKind::Bones && g.owner_pid == self_pid; });
        add_ground(GroundKind::Bones, at, 10.0f * lng, std::max(1, (int)(atk * 0.7f)), 1.9f * area);
    } else if (n == "Soul Harvest") {
        int got = 0;
        for (Enemy* e : around(at, 4.0f * area)) {
            hit(*e, (int)(atk * 1.4f), away(*e, at));
            slashes.push_back({e->x, e->y, 0.6f, 0.3f, false});
            got++;
        }
        if (got > 0) {
            int self_pid = active_pid;
            for_each_ally_near(at, 6.0f * area, true, true, [&](int pid) {
                float share = (pid == self_pid) ? 0.05f : 0.025f;
                heal_hero(std::max(2, (int)(hero.max_hp * share * m * std::min(got, 10))), true);
            });
        }
    } else if (n == "Smite") {
        shot(face, 10.0f, atk * 2, 1.0f, false).look = 'r';
        float scep = 1.0f + gpow("Scepter") / 100.0f;
        int hurt_pid = -1;
        float best_r = 1.0f;
        for_each_ally_near(at, 8.0f * ha, true, true, [&](int pid) {
            float r = (float)hero.hp / (float)std::max(1, hero.max_hp);
            if (r < best_r) { best_r = r; hurt_pid = pid; }
        });
        if (hurt_pid > 0) {
            with_hero_pid(hurt_pid, [&]() {
                heal_hero(std::max(2, (int)(hero.max_hp * 0.07f * hm * scep)), true);
            });
        }
    } else if (n == "Guardian Angel") {
        for_each_ally_near(at, 7.0f * ha, true, true, [&](int) {
            hero.angel_t = std::max(hero.angel_t, 10.0f * lng);
            hero.ward_t = std::max(hero.ward_t, 10.0f * lng);
            spawn_float(hero.x, hero.y - 0.5f, "ANGEL", 4);
        });
    } else if (n == "Bladestorm") {
        add_ground(GroundKind::Storm, at, 3.0f * lng, (int)(atk * 0.9f), 1.9f * area);
    } else if (n == "Avatar of War") {
        hero.rage_t = std::max(hero.rage_t, 10.0f * lng); hero.guard_t = std::max(hero.guard_t, 10.0f * lng);
        spawn_float(hero.x, hero.y - 0.6f, "AVATAR OF WAR", 1);
        slashes.push_back({at.x, at.y, 3.0f, 0.45f, true});
    } else if (n == "Shadow Dance") {
        std::vector<int> done; V2 from = at;
        for (int jump = 0; jump < 5 + more; jump++) {
            Enemy* b = nearest(from, 6.0f * area, done);
            if (!b) break;
            done.push_back(b->id);
            V2 to{b->x, b->y};
            V2 stand = reach(to, (from - to).norm(), 0.8f);
            slashes.push_back({to.x, to.y, 0.8f, 0.25f, true});
            hit(*b, atk * 3, (to - from).norm());
            if (can_stand(stand.x, stand.y)) from = stand;
        }
        hero.x = from.x; hero.y = from.y; hero.invuln = std::max(hero.invuln, 0.6f);
        if (done.empty()) spawn_float(hero.x, hero.y - 0.6f, "NO TARGET", 0);
    } else if (n == "Death Mark") {
        Enemy* best = nullptr; float bs = -1;
        for (Enemy& e : enemies) {
            V2 v{e.x - at.x, e.y - at.y};
            if (e.hp <= 0 || v.len() > 7.0f || !has_los(at.x, at.y, e.x, e.y)) continue;
            float sc = face.dot(v.norm()) * 2.0f - v.len() * 0.15f;
            if (sc > bs) { bs = sc; best = &e; }
        }
        if (!best) { spawn_float(hero.x, hero.y - 0.6f, "NO TARGET", 0); }
        else {
            slashes.push_back({best->x, best->y, 1.4f, 0.5f, true});
            spawn_float(best->x, best->y - 0.9f, "DEATH MARK", 1);
            V2 bpos{best->x, best->y};
            hit(*best, atk * 9, face);
            if (best->hp > 0) envenom(*best, 6.0f * lng, 1.6f * m); // it bleeds
            else { // the mark bursts
                slashes.push_back({bpos.x, bpos.y, 2.6f * area, 0.45f, true});
                spawn_float(bpos.x, bpos.y - 0.6f, "MARK BURST", 1);
                for (Enemy* e : around(bpos, 2.6f * area)) { envenom(*e, 4.0f * lng, 0.8f * m); hit(*e, atk * 4, away(*e, bpos)); }
            }
        }
    } else if (n == "Meteor") {
        V2 spot = reach(at, face, aimed(5.0f, 6.5f));
        slashes.push_back({.x = spot.x, .y = spot.y, .rad = 2.6f * area, .t = 0.5f, .crit = true, .fx = 'f'});
        for (Enemy* e : around(spot, 2.6f * area)) { ignite(*e, 3.0f * lng, 0.5f * m); hit(*e, (int)(atk * 4.5f), away(*e, spot)); }
        add_ground(GroundKind::Fire, spot, 10.0f * lng, std::max(1, (int)(atk * 0.6f)), 2.4f * area); // the crater burns
    } else if (n == "Blizzard") {
        add_ground(GroundKind::Frost, reach(at, face, aimed(3.0f, 5.5f)), 7.0f * lng, std::max(1, (int)(atk * 0.9f)), 3.2f * area);
    } else if (n == "Lay on Hands") {
        int hurt_pid = active_pid;
        float best_r = 2.0f;
        for_each_ally_near(at, 12.0f * ha, true, true, [&](int pid) {
            float r = (float)hero.hp / (float)std::max(1, hero.max_hp);
            if (r < best_r) { best_r = r; hurt_pid = pid; }
        });
        with_hero_pid(hurt_pid, [&]() {
            heal_hero(hero.max_hp, true);
            hero.poison_t = 0; hero.doom_t = 0;
            slashes.push_back({.x = hero.x, .y = hero.y, .rad = 1.4f, .t = 0.45f, .crit = false, .fx = 'h'});
            spawn_float(hero.x, hero.y - 0.7f, "LAY ON HANDS", 4);
        });
        for_each_ally_near(at, 7.0f * ha, true, true, [&](int pid) {
            if (pid != hurt_pid) heal_hero(std::max(4, (int)(hero.max_hp * 0.30f * hm)), true);
        });
    } else if (n == "Last Stand") {
        for_each_ally_near(at, 6.0f * ha, true, true, [&](int) {
            hero.guard_t = std::max(hero.guard_t, 8.0f * lng);
            heal_hero(std::max(4, (int)(hero.max_hp * 0.25f * m)), true);
            spawn_float(hero.x, hero.y - 0.5f, "LAST STAND", 4);
        });
        slashes.push_back({.x = at.x, .y = at.y, .rad = 6.0f * ha, .t = 0.45f, .crit = false, .fx = 'h'});
    } else if (n == "Explosive Arrow") {
        Shot& s = shot(face, 11.0f, atk * 2, 1.1f, false);
        s.look = 'a';
        s.boom = 2.0f * area; s.boom_dmg = (int)(atk * 3.6f);
        s.bf_t = 5.0f * lng; s.bf_dmg = std::max(1, (int)(atk * 0.5f)); s.bf_r = 1.7f * area; // the ground keeps burning
    } else if (n == "Chain Heal") {
        std::vector<std::pair<float, int>> targets;
        for_each_ally_near(at, 8.0f * ha, true, true, [&](int pid) {
            targets.push_back({(float)hero.hp / (float)std::max(1, hero.max_hp), pid});
        });
        std::sort(targets.begin(), targets.end());
        if (targets.size() > 4) targets.resize(4);
        for (const auto& tp : targets) {
            with_hero_pid(tp.second, [&]() {
                heal_hero(std::max(4, (int)(hero.max_hp * 0.3f * hm)), true);
                hero.ward_t = std::max(hero.ward_t, 4.0f * lng);
            });
        }
    } else if (n == "Storm Totem") {
        float fet = 1.0f + gpow("Fetish") / 100.0f;
        Ground& g = add_ground(GroundKind::StormTotem, reach(at, face, 0.8f), 12.0f * lng * fet, (int)(atk * 1.6f), 5.0f * area);
        g.cd = 0.3f;
    } else if (n == "Call of the Wild") {
        for (int k = 0; k < 3 + more; k++) {
            float a = std::atan2(face.y, face.x) + 1.5707963f + k * TAU / (3 + more);
            raise_minion("wolf", at + from_angle(a) * 0.8f, 20.0f * lng, std::max(3, (int)(atk * 1.2f)), 3 + more);
        }
        spawn_float(hero.x, hero.y - 0.6f, "PACK CALL", 2);
    } else if (n == "Raise Archer") {
        raise_minion("archer", reach(at, face, 0.8f), 30.0f * lng,
                     std::max(2, (int)(atk * 0.8f * (1.0f + gpow("Phylactery") / 100.0f))), 3 + more, m, area, lng);
    } else if (n == "Bone Golem") {
        raise_minion("golem", reach(at, face, 1.0f), 30.0f * lng, std::max(4, (int)(atk * 1.8f)), 1 + more, m, area, lng);
        spawn_float(hero.x, hero.y - 0.6f, "BONE GOLEM", 2);
    } else if (n == "Summon Demon") {
        raise_minion("demon", reach(at, face, 1.0f), 20.0f * lng, std::max(12, (int)(atk * 5.2f)), 1 + more, m, area, lng);
        slashes.push_back({.x = at.x + face.x, .y = at.y + face.y, .rad = 1.8f, .t = 0.5f, .crit = true, .fx = 'f'});
        spawn_float(hero.x, hero.y - 0.6f, "DEMON SUMMONED", 1);
    } else if (n == "Holy Nova") {
        for (Enemy* e : around(at, 3.2f * area)) hit(*e, (int)(atk * 2.2f), away(*e, at));
        for_each_ally_near(at, 5.0f * ha, true, true, [&](int) {
            heal_hero(std::max(3, (int)(hero.max_hp * 0.15f * hm)), true);
        });
        slashes.push_back({.x = at.x, .y = at.y, .rad = 5.0f * ha, .t = 0.4f, .crit = false, .fx = 'h'});
    } else if (n == "Divine Hymn") {
        for_each_ally_near(at, 10.0f * ha, true, true, [&](int) {
            heal_hero(std::max(6, (int)(hero.max_hp * 0.5f * hm)), true);
            hero.invuln = std::max(hero.invuln, 2.5f * lng);
            hero.rage_t = std::max(hero.rage_t, 8.0f * lng);
            hero.poison_t = 0; hero.slow_t = 0; hero.doom_t = 0;
            spawn_float(hero.x, hero.y - 0.5f, "HYMN", 4);
        });
        slashes.push_back({.x = at.x, .y = at.y, .rad = 10.0f * ha, .t = 0.6f, .crit = false, .fx = 'h'});
    }
    sweep_dead();
}

// port: Spells.tick + world.gd _tick_auras (aura on the hero itself, renew and grace heal over time)
void World::tick_spells() {
    for (float& c : hero.sp_cd) c = std::max(0.0f, c - TICK_DT);
    if (hero.chan_t > 0) {
        hero.chan_t -= TICK_DT;
        if (hero.chan_t <= 0) {
            hero.chan_t = 0;
            if (hero.alive && !is_safe) spell_effect(hero.chan_i);
        }
    }
    for (float* t : {&hero.hide_t, &hero.rage_t, &hero.angel_t, &hero.bone_t, &hero.guard_t, &hero.haste_t, &hero.ward_t,
                     &hero.renew_t, &hero.spirit_t, &hero.wind_t, &hero.prot_t, &hero.grace_t})
        *t = std::max(0.0f, *t - TICK_DT);
    if (hero.bone_t <= 0) hero.bone = 0;
    hero.aura_t += TICK_DT;
    if (hero.aura_t < 0.5f) return;
    hero.aura_t = 0;
    if (hero.cls == "Cleric") hero.grace_t = 1.2f;       // Aura of Life
    else if (hero.cls == "Shaman") hero.wind_t = 1.2f;   // Aura of Wind
    else if (hero.cls == "Paladin") hero.prot_t = 1.2f;  // Aura of Protection
    float pct = (hero.renew_t > 0 ? 0.02f : 0.0f) + (hero.grace_t > 0 ? 0.005f : 0.0f); // every 0.5 s
    if (pct <= 0 || !hero.alive) return;
    float f = hero.hot + hero.max_hp * pct;
    hero.hot = f - (int)f;
    if ((int)f > 0 && hero.hp < hero.max_hp) {
        hero.hp = std::min(hero.max_hp, hero.hp + (int)f);
        soothe((int)f);
    }
}

// port: world.gd _tick_ground (the part of _tick_totems for spell ground)
void World::tick_grounds() {
    for (size_t i = grounds.size(); i-- > 0;) {
        Ground& g = grounds[i];
        if (!is_safe) g.t -= TICK_DT;
        g.cd = std::max(0.0f, g.cd - TICK_DT);
        if (g.t <= 0) { grounds.erase(grounds.begin() + (long)i); continue; }
        bool follows = g.kind == GroundKind::Holy || g.kind == GroundKind::Storm || g.kind == GroundKind::Bones;
        int opid = g.owner_pid;
        if (follows) {
            with_hero_pid(opid, [&]() { g.x = hero.x; g.y = hero.y; });
        }
        if (g.cd > 0) continue;
        V2 c{g.x, g.y};
        bool used = false;
        with_hero_pid(opid, [&]() {
            auto each = [&](float rad, auto fn) {
                for (Enemy& e : enemies)
                    if (e.hp > 0 && V2{e.x - c.x, e.y - c.y}.len() <= rad && has_los(c.x, c.y, e.x, e.y)) fn(e);
            };
            auto hit = [&](Enemy& e, int dmg, V2 kb) { hit_enemy(e, std::max(1, dmg), true, kb); };
            // port: _ground_src, so burning ground and ultimate ground do not feed the ultimate
            ground_src = (g.kind == GroundKind::Fire || g.kind == GroundKind::Toxic || g.kind == GroundKind::Bones) ? (g.nu ? 2 : 1)
                       : (g.kind == GroundKind::Rain && g.nu) ? 2 : 0;
            switch (g.kind) {
            case GroundKind::Trap: // blows up under the first one and holds everyone near
                for (Enemy& e : enemies) {
                    if (e.hp <= 0 || V2{e.x - c.x, e.y - c.y}.len() >= 0.8f || e.ai == Ai::Phase) continue;
                    slashes.push_back({c.x, c.y, g.r, 0.35f, true});
                    spawn_float(c.x, c.y - 0.4f, "SNARED!", 4);
                    float st = g.st; int dmg = g.dmg; float r = g.r;
                    each(r, [&](Enemy& o) { stun_enemy(o, st); hit(o, dmg, V2{o.x - c.x, o.y - c.y}.norm()); });
                    used = true;
                    break;
                }
                break;
            case GroundKind::Holy:
                g.cd = 0.5f;
                each(g.r, [&](Enemy& e) { hit(e, g.dmg, {0, 0}); });
                for_each_ally_near(c, g.r, true, true, [&](int) {
                    hero.ward_t = std::max(hero.ward_t, 1.0f);
                    if (hero.hp < hero.max_hp) heal_hero(std::max(1, (int)(hero.max_hp * 0.03f * g.m)), true);
                });
                break;
            case GroundKind::Storm:
                g.cd = 0.3f;
                slashes.push_back({c.x, c.y, g.r, 0.2f, false});
                each(g.r, [&](Enemy& e) { hit(e, g.dmg, V2{e.x - c.x, e.y - c.y}.norm()); });
                break;
            case GroundKind::Frost: {
                g.cd = 0.4f;
                float a = rng.randf() * TAU, d = rng.randf() * 2.6f;
                slashes.push_back({c.x + std::cos(a) * d, c.y + std::sin(a) * d, 0.6f, 0.25f, false});
                each(g.r, [&](Enemy& e) {
                    e.slow_t = std::max(e.slow_t, 1.0f);
                    if (rng.randf() < 0.15f) stun_enemy(e, 0.8f);
                    hit(e, g.dmg, {0, 0});
                });
                break;
            }
            case GroundKind::StormTotem: {
                g.cd = 0.5f;
                for_each_ally_near(c, g.r, true, true, [&](int) {
                    hero.haste_t = std::max(hero.haste_t, 1.5f);
                });
                std::vector<std::pair<float, Enemy*>> near;
                each(6.0f, [&](Enemy& e) { near.push_back({V2{e.x - c.x, e.y - c.y}.len(), &e}); });
                std::sort(near.begin(), near.end(), [](auto& a, auto& b) { return a.first < b.first; });
                int tdmg = std::max(1, (int)std::lround((float)g.dmg * (1.0f + (float)asp("warlord") / 100.0f)));
                for (size_t k = 0; k < std::min<size_t>(2, near.size()); k++) {
                    Enemy& e = *near[k].second;
                    slashes.push_back({e.x, e.y, 0.6f, 0.22f, true});
                    stun_enemy(e, 0.3f);
                    hit(e, tdmg, {0, 0});
                }
                break;
            }
            case GroundKind::Fire:
                g.cd = 0.5f;
                each(g.r, [&](Enemy& e) { ignite(e, 1.5f, 0.25f); hit(e, g.dmg, {0, 0}); });
                break;
            case GroundKind::Toxic:
                g.cd = 0.5f;
                each(g.r, [&](Enemy& e) { envenom(e, 2.5f, 0.5f * g.m); hit(e, g.dmg, {0, 0}); });
                break;
            case GroundKind::Bones:
                g.cd = 0.4f;
                each(g.r, [&](Enemy& e) { hit(e, g.dmg, V2{e.x - c.x, e.y - c.y}.norm()); });
                break;
            case GroundKind::Rain: {
                g.cd = 0.3f;
                float a = rng.randf() * TAU, d = rng.randf() * g.r * 0.85f;
                slashes.push_back({c.x + std::cos(a) * d, c.y + std::sin(a) * d, 0.45f, 0.18f, false});
                each(g.r, [&](Enemy& e) { hit(e, g.dmg, {0, 0}); });
                break;
            }
            }
            ground_src = 0;
        });
        if (used) grounds.erase(grounds.begin() + (long)i);
    }
    sweep_dead();
}
