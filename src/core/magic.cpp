// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Magic schools (port of magic.gd). No Raylib here.
#include "magic.h"
#include "world.h"

#include <algorithm>
#include <cmath>

const SchoolDef MAGIC_SCHOOLS[SCHOOL_N] = {
    {"fire",   "Fire",    AT_S_FIRE,   255, 128,  51},
    {"ice",    "Ice",     AT_S_ICE,    140, 217, 255},
    {"storm",  "Storm",   AT_S_STORM,  191, 153, 255},
    {"poison", "Poison",  AT_S_POISON, 128, 242,  89},
    {"necro",  "Necro",   AT_S_NECRO,  153, 242, 191},
    {"demon",  "Demonic", AT_S_DEMON,  242,  77,  77},
    {"holy",   "Divine",  AT_S_HOLY,   255, 230, 128},
};

const int MAGIC_LEARN_AT[4] = {1, 4, 7, 10};

const SchoolSpellDef MAGIC_SPELLS[SCHOOL_SPELL_N] = {
    {"fire_bolt",      "Fire Bolt",      0, 0, MagicKind::Bolt,    5,  2.5f, 1.70f, "sp_flame_wave",     "A bolt of fire that sets the target burning"},
    {"fire_nova",      "Fire Nova",      0, 1, MagicKind::Nova,    9,  8.0f, 1.60f, "sp_e_Mage",         "Fire bursts from you and sets everything near burning"},
    {"firestorm",      "Firestorm",      0, 2, MagicKind::Zone,   12, 12.0f, 0.55f, "sp_meteor",         "The ground where you aim burns for 6 s"},
    {"fire_golem",     "Fire Golem",     0, 3, MagicKind::Summon, 20, 30.0f, 1.30f, "sp_bone_golem",     "A golem of fire fights for 25 s and sets foes burning"},

    {"ice_shard",      "Ice Shard",      1, 0, MagicKind::Bolt,    5,  2.5f, 1.50f, "sp_frost_nova",     "A shard of ice that slows"},
    {"frost_ring",     "Frost Ring",     1, 1, MagicKind::Nova,    9,  9.0f, 1.30f, "sp_blizzard",       "A ring of frost freezes everything near you for a moment"},
    {"hail",           "Hailstorm",      1, 2, MagicKind::Zone,   13, 13.0f, 0.50f, "sp_f_Mage",         "Hail falls where you aim for 5 s, slowing and freezing"},
    {"ice_golem",      "Ice Golem",      1, 3, MagicKind::Summon, 20, 30.0f, 1.10f, "sp_b_ward",         "A golem of ice fights for 25 s, its blows freeze"},

    {"spark",          "Spark",          2, 0, MagicKind::Bolt,    4,  1.8f, 1.30f, "sp_lightning_bolt", "A fast spark that stuns for a blink"},
    {"chain_spark",    "Chain Spark",    2, 1, MagicKind::Chain,   9,  7.0f, 1.60f, "sp_chain_lightning","Lightning jumps between up to 5 enemies"},
    {"thunderclap",    "Thunderclap",    2, 2, MagicKind::Nova,   12, 11.0f, 1.50f, "sp_earthquake",     "Thunder around you hurts and stuns"},
    {"storm_spirit",   "Storm Spirit",   2, 3, MagicKind::Summon, 20, 30.0f, 0.90f, "sp_storm_totem",    "A spirit of lightning shoots stunning sparks for 25 s"},

    {"venom_dart",     "Venom Dart",     3, 0, MagicKind::Bolt,    4,  2.2f, 1.10f, "sp_poison_blade",   "A dart that poisons hard"},
    {"toxic_cloud",    "Toxic Cloud",    3, 1, MagicKind::Zone,    9, 10.0f, 0.45f, "sp_smoke_bomb",     "A cloud of poison where you aim, for 6 s"},
    {"plague_burst",   "Plague Burst",   3, 2, MagicKind::Nova,   11, 10.0f, 1.20f, "sp_fan_of_knives",  "Poison bursts from you and eats everything near"},
    {"plague_beast",   "Plague Beast",   3, 3, MagicKind::Summon, 20, 30.0f, 1.00f, "sp_e_Rogue",        "A beast of rot fights for 25 s, its bites poison"},

    {"bone_spear",     "Bone Spear",     4, 0, MagicKind::Bolt,    6,  3.0f, 1.90f, "sp_bone_spear",     "A spear of bone that goes through every enemy"},
    {"drain_life",     "Drain Life",     4, 1, MagicKind::Nova,    9,  9.0f, 1.10f, "sp_soul_harvest",   "Drains life from everything near you"},
    {"bone_storm",     "Bone Storm",     4, 2, MagicKind::Zone,   12, 14.0f, 0.50f, "sp_bone_shield",    "Bones spin around you for 8 s, cutting foes"},
    {"raise_dead",     "Raise Dead",     4, 3, MagicKind::Summon, 18, 28.0f, 1.10f, "sp_raise_archer",   "A dead knight rises and fights for 25 s"},

    {"hellfire",       "Hellfire",       5, 0, MagicKind::Bolt,    6,  2.8f, 1.90f, "sp_f_Summoner",     "A bolt of hellfire that burns and makes bleed"},
    {"demon_claws",    "Demon Claws",    5, 1, MagicKind::Nova,   10,  9.0f, 1.70f, "sp_death_mark",     "Claws of shadow rip everything near you, they bleed"},
    {"brimstone",      "Brimstone",      5, 2, MagicKind::Zone,   14, 13.0f, 0.75f, "sp_explosive_arrow","Brimstone rains where you aim for 5 s"},
    {"summon_imp",     "Summon Imp",     5, 3, MagicKind::Summon, 20, 30.0f, 1.20f, "sp_summon_demon",   "An imp throws fireballs for 25 s"},

    {"holy_bolt",      "Holy Bolt",      6, 0, MagicKind::Bolt,    5,  2.5f, 1.40f, "sp_smite",          "A bolt of light, the most hurt friend heals"},
    {"radiance",       "Radiance",       6, 1, MagicKind::Nova,   10, 10.0f, 1.20f, "sp_holy_nova",      "Light bursts from you, hurting foes and healing friends"},
    {"blessed_ground", "Blessed Ground", 6, 2, MagicKind::Zone,   14, 16.0f, 0.40f, "sp_sanctuary",      "A holy circle walks with you for 8 s, heals and shields"},
    {"seraph",         "Seraph",         6, 3, MagicKind::Summon, 22, 32.0f, 0.90f, "sp_guardian_angel", "A seraph shoots light for 25 s and heals you as it hits"},
};

int magic_find(std::string_view id) {
    for (int i = 0; i < SCHOOL_SPELL_N; i++) if (id == MAGIC_SPELLS[i].id) return i;
    return -1;
}

bool magic_is_staff(std::string_view kind) {
    return kind == "Staff" || kind == "Wand" || kind == "Scepter";
}

void magic_imbue_staff(Rng& rng, Gear& g) {
    if (!magic_is_staff(g.kind) || !g.sps.empty()) return;
    int sch = rng.below(SCHOOL_N);
    int skip = rng.below(4);
    for (int i = 0; i < 4; i++)
        if (i != skip) g.sps.push_back(MAGIC_SPELLS[sch * 4 + i].id);
}

std::vector<std::string> magic_staff_spells(const Gear& g) {
    if (!magic_is_staff(g.kind)) return {};
    if (g.sps.size() == 3) return g.sps;
    // Deterministic fallback for pre-imbue staffs (FNV-1a hash of name + kind)
    uint32_t h = 2166136261u;
    for (char c : g.name) { h ^= (uint8_t)c; h *= 16777619u; }
    for (char c : g.kind) { h ^= (uint8_t)c; h *= 16777619u; }
    int sch = (int)(h % (uint32_t)SCHOOL_N);
    int skip = (int)((h / 7u) % 4u);
    std::vector<std::string> out;
    for (int i = 0; i < 4; i++)
        if (i != skip) out.push_back(MAGIC_SPELLS[sch * 4 + i].id);
    return out;
}

int magic_staff_school(const Gear& g) {
    auto s = magic_staff_spells(g);
    if (s.empty()) return -1;
    int idx = magic_find(s[0]);
    return idx >= 0 ? MAGIC_SPELLS[idx].school : -1;
}

const char* magic_summon_mk(std::string_view id) {
    if (id == "fire_golem")   return "fgolem";
    if (id == "ice_golem")    return "igolem";
    if (id == "storm_spirit") return "sprite";
    if (id == "plague_beast") return "plague";
    if (id == "raise_dead")   return "dead";
    if (id == "summon_imp")   return "imp";
    if (id == "seraph")       return "seraph";
    return "skel";
}

// ---------- World methods ----------

bool World::knows_school_spell(const std::string& id) const {
    int idx = magic_find(id);
    if (idx < 0) return false;
    if (std::find(hero.book.begin(), hero.book.end(), id) != hero.book.end()) return true;
    const SchoolSpellDef& d = MAGIC_SPELLS[idx];
    return attr_rank(MAGIC_SCHOOLS[d.school].attr_sub) >= MAGIC_LEARN_AT[d.tier];
}

bool World::learn_school_spell(const std::string& id) {
    int idx = magic_find(id);
    if (idx < 0 || knows_school_spell(id)) return false;
    hero.book.push_back(id);
    std::string up = MAGIC_SPELLS[idx].name;
    for (char& ch : up) if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 32);
    spawn_float(hero.x, hero.y - 0.8f, "LEARNED " + up + "!", 1);
    log_line = "Learned " + std::string(MAGIC_SPELLS[idx].name) + ". Put it on a spell key in the Spellbook";
    stat_add("scrolls", 1);
    for (int i = 0; i < 5; i++) {
        if (hero.sl[(size_t)i] == "-") { hero.sl[(size_t)i] = id; break; }
    }
    return true;
}

bool World::set_spell_slot(int code) {
    if (code < 0) return false;
    int i = code / 64;
    int v = code % 64;
    if (i < 0 || i >= 5) return false;
    if (v == MAGIC_CLASS_SPELL) {
        hero.sl[(size_t)i].clear();
        return true;
    }
    if (v == MAGIC_EMPTY_SLOT) {
        hero.sl[(size_t)i] = "-";
        return true;
    }
    if (v >= 0 && v < SCHOOL_SPELL_N && knows_school_spell(MAGIC_SPELLS[v].id)) {
        std::string id = MAGIC_SPELLS[v].id;
        for (int k = 0; k < 5; k++) if (hero.sl[(size_t)k] == id) hero.sl[(size_t)k].clear();
        hero.sl[(size_t)i] = id;
        return true;
    }
    return false;
}

float World::school_spell_cd(const std::string& id) const {
    auto it = hero.mcd.find(id);
    return it == hero.mcd.end() ? 0.0f : it->second;
}

void World::tick_magic() {
    for (auto it = hero.mcd.begin(); it != hero.mcd.end();) {
        it->second -= TICK_DT;
        if (it->second <= 0.0f) it = hero.mcd.erase(it);
        else ++it;
    }
}

float World::school_spell_cost(const std::string& id) const {
    if (pylon_free_cast()) return 0.0f;
    int idx = magic_find(id);
    if (idx < 0) return 0.0f;
    float base = MAGIC_SPELLS[idx].mana;
    float cut = (1.0f - et.mpcost / 100.0f) * (1.0f - (float)gpow("Hat") / 100.0f);
    if (uses_fury()) return std::min(100.0f, base * 2.5f) * cut;
    return base * (1.0f + (float)hero.lv * 0.02f) * cut;
}

float World::school_spell_wait(const std::string& id) const {
    int idx = magic_find(id);
    if (idx < 0) return 1.0f;
    return MAGIC_SPELLS[idx].wait * (1.0f - (float)gpow("Tome") / 100.0f) * (1.0f - et.cdr / 100.0f) * attr_cut(AT_CAST);
}

float World::school_spell_power(const std::string& id, bool staff) const {
    int idx = magic_find(id);
    if (idx < 0) return 1.0f;
    const SchoolSpellDef& d = MAGIC_SPELLS[idx];
    float sch_m = 1.0f + attr_val(MAGIC_SCHOOLS[d.school].attr_sub) / 100.0f;
    return (float)hero.atk * d.power * sch_m * attr_mult(AT_MDMG) * (staff ? STAFF_SPELL_BONUS : 1.0f);
}

void World::magic_touch(Enemy& e, int sch, int dmg) {
    switch (sch) {
    case 0: ignite(e, 3.0f, 0.35f); break;                  // Fire
    case 1: e.slow_t = std::max(e.slow_t, 2.0f); break;     // Ice
    case 2: stun_enemy(e, 0.3f); break;                     // Storm
    case 3: envenom(e, 4.0f, 0.55f); break;                 // Poison
    case 4:                                                 // Necro
        if (hero.alive && hero.hp < hero.max_hp) {
            int h = std::max(1, std::min((int)((float)dmg * 0.12f * deep_heal()), (int)((float)hero.max_hp * 0.04f)));
            heal_hero(h);
        }
        break;
    case 5: ignite(e, 3.0f, 0.45f); break;                  // Demonic (burn + heavy bleed-equivalent DoT)
    case 6: {                                               // Divine: heals most hurt nearby ally
        V2 at{hero.x, hero.y};
        int hurt_pid = -1;
        float best_r = 1.0f;
        for_each_ally_near(at, 9.0f, true, true, [&](int pid) {
            float r = (float)hero.hp / (float)std::max(1, hero.max_hp);
            if (r < best_r) { best_r = r; hurt_pid = pid; }
        });
        if (hurt_pid > 0) {
            with_hero_pid(hurt_pid, [&]() {
                heal_hero(std::max(1, (int)((float)hero.max_hp * 0.03f * deep_heal())), true);
            });
        }
        break;
    }
    default: break;
    }
}

bool World::cast_school_spell(const std::string& id, bool staff) {
    int idx = magic_find(id);
    if (idx < 0 || !hero.alive || is_safe || mut_silenced()) return false;
    if (!staff && !knows_school_spell(id)) return false;
    if (staff) {
        auto sps = magic_staff_spells(hero.gear[WEAPON]);
        if (std::find(sps.begin(), sps.end(), id) == sps.end()) return false;
    }
    if (school_spell_cd(id) > 0.0f || hero.chan_t > 0.0f) return false;
    float mp = school_spell_cost(id);
    if (hero.mp < mp) {
        spawn_float(hero.x, hero.y - 0.6f, uses_fury() ? "NO FURY" : "NO MANA", 3);
        return false;
    }
    bool echo = mp > 0.0f && asp("echo") > 0 && rng.below(100) < asp("echo");
    if (!echo) hero.mp -= mp;
    else spawn_float(hero.x, hero.y - 0.9f, "ECHO!", 4);
    hero.mcd[id] = school_spell_wait(id);
    const SchoolSpellDef& d = MAGIC_SPELLS[idx];
    std::string up = d.name;
    for (char& ch : up) if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 32);
    spawn_float(hero.x, hero.y - 0.8f, up, 4);

    V2 at{hero.x, hero.y};
    V2 face{hero.fx, hero.fy};
    if (face.len() < 0.01f) face = {1.0f, 0.0f};
    else face = face.norm();
    int dmg = std::max(1, (int)school_spell_power(id, staff));
    float size = attr_mult(AT_SIZE);
    int sch = d.school;
    hit_el = MAGIC_SCHOOLS[sch].key; // port: 6.6.0 monsters weak or hard against its school

    switch (d.kind) {
    case MagicKind::Bolt: {
        float spd = (sch == 2 ? 13.0f : 9.5f) * attr_mult(AT_PSPD);
        auto fire_bolt = [&](V2 dvec) {
            Shot s(at.x, at.y, dvec.x * spd, dvec.y * spd, 1.3f, dmg, true, false);
            s.pierce = (id == "bone_spear") || (attr_rank(AT_MPIERCE) > 0 && rng.randf() < attr_val(AT_MPIERCE) / 100.0f);
            s.el = sch;
            s.owner_pid = active_pid;
            shots.push_back(s);
        };
        fire_bolt(face);
        if (attr_rank(AT_COUNT) > 0 && rng.randf() * 100.0f < attr_val(AT_COUNT)) {
            float ang = std::atan2(face.y, face.x) + 0.10f;
            fire_bolt({std::cos(ang), std::sin(ang)});
            spawn_float(hero.x, hero.y - 1.1f, "MULTICAST!", 4);
        }
        break;
    }
    case MagicKind::Nova: {
        float r = 2.6f * size;
        slashes.push_back({at.x, at.y, r, 0.4f, true});
        int drained = 0;
        for (Enemy& e : enemies) {
            if (e.hp <= 0) continue;
            V2 to{e.x - at.x, e.y - at.y};
            if (to.len() > r) continue;
            magic_touch(e, sch, dmg);
            if (sch == 1) stun_enemy(e, 1.0f);
            else if (sch == 2) stun_enemy(e, 0.8f);
            if (sch == 4) drained += dmg;
            hit_enemy(e, dmg, false, to.norm());
        }
        if (drained > 0 && hero.alive)
            heal_hero(std::min((int)((float)drained * 0.15f * deep_heal()), (int)((float)hero.max_hp * 0.2f)), true);
        if (sch == 6) {
            for_each_ally_near(at, 6.0f * size, true, true, [&](int) {
                heal_hero(std::max(1, (int)((float)hero.max_hp * 0.08f * deep_heal())), true);
            });
        }
        break;
    }
    case MagicKind::Zone: {
        GroundKind gk = GroundKind::Fire;
        float zr = 2.0f, zt = 6.0f;
        bool on_hero = false;
        if (id == "firestorm")      { gk = GroundKind::Fire;  zr = 1.9f; zt = 6.0f; }
        else if (id == "hail")      { gk = GroundKind::Frost; zr = 2.4f; zt = 5.0f; }
        else if (id == "toxic_cloud"){ gk = GroundKind::Toxic; zr = 2.4f; zt = 6.0f; }
        else if (id == "bone_storm"){ gk = GroundKind::Bones; zr = 2.0f; zt = 8.0f; on_hero = true; }
        else if (id == "brimstone") { gk = GroundKind::Fire;  zr = 2.2f; zt = 5.0f; }
        else if (id == "blessed_ground") { gk = GroundKind::Holy; zr = 3.0f; zt = 8.0f; on_hero = true; }
        V2 spot = on_hero ? at : reach(at, face, aimed(4.0f, 6.0f));
        Ground& g = add_ground(gk, spot, zt, dmg, zr * size);
        if (gk == GroundKind::Holy) g.m = 1.0f + attr_val(MAGIC_SCHOOLS[sch].attr_sub) / 100.0f;
        break;
    }
    case MagicKind::Chain: {
        V2 from = at;
        std::vector<int> hit_ids;
        for (int k = 0; k < 5; k++) {
            Enemy* best = nullptr;
            float bd = (k == 0) ? 7.0f : 3.5f;
            for (Enemy& e : enemies) {
                if (e.hp <= 0) continue;
                if (std::find(hit_ids.begin(), hit_ids.end(), e.id) != hit_ids.end()) continue;
                float dist = V2{e.x - from.x, e.y - from.y}.len();
                if (dist < bd && has_los(from.x, from.y, e.x, e.y)) { bd = dist; best = &e; }
            }
            if (!best) break;
            hit_ids.push_back(best->id);
            slashes.push_back({best->x, best->y, 0.6f, 0.25f, true});
            from = {best->x, best->y};
            stun_enemy(*best, 0.3f);
            int kd = std::max(1, (int)((float)dmg * std::pow(0.85f, (float)k)));
            hit_enemy(*best, kd, false, {0.0f, 0.0f});
        }
        break;
    }
    case MagicKind::Summon: {
        int most = (attr_rank(MAGIC_SCHOOLS[sch].attr_sub) >= ATTR_MAX) ? 2 : 1;
        raise_minion(magic_summon_mk(id), {at.x + face.x, at.y + face.y}, SCHOOL_SUMMON_LIFE, dmg, most, d.power);
        if (!minions.empty()) {
            minions.back().fade = true;
            minions.back().t = minions.back().life = SCHOOL_SUMMON_LIFE;
        }
        break;
    }
    }
    hit_el.clear();
    hero.spell_n++;
    stat_add("school_casts", 1);
    return true;
}

void World::drop_scroll(V2 at, const std::string& id) {
    Item it{};
    it.k = 'S';
    it.x = at.x;
    it.y = at.y;
    it.mk = id.empty() ? std::string(MAGIC_SPELLS[rng.below(SCHOOL_SPELL_N)].id) : id;
    items.push_back(it);
}

void World::maybe_scroll(V2 at, float chance) {
    if (floor_num < 2 || rng.randf() >= chance) return;
    drop_scroll({at.x + (rng.randf() * 0.6f - 0.3f), at.y + (rng.randf() * 0.6f - 0.3f)});
}
