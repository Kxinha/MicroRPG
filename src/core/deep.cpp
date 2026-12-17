// Deep creatures (deep.gd), Hell stretch, and The Void realm (voidrealm.gd).
#include "world.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace {
constexpr int HELL_FROM = 51;
constexpr float HELL_CHANCE = 0.03f, HARD_HELL_CHANCE = 0.50f;
constexpr float HELL_HP = 1.6f, HELL_ATK = 1.9f, HELL_PAY = 2.0f;

constexpr int VOID_FROM = 81;
constexpr float VOID_CHANCE = 0.01f;
constexpr float VOID_HP = 2.2f, VOID_ATK = 2.4f, VOID_PAY = 3.0f;
constexpr float VOID_PULSE = 18.0f, VOID_PULSE_DMG = 0.12f;
constexpr float ESS_DROP = 0.45f;
constexpr int ZONES_MAX = 45;
constexpr float TAU_F = 6.2831853f;

struct DeepMeta { char k; int from; float hm, am, every, rare; };
const DeepMeta DEEP_META[] = {
    {'a',   61, 0.90f, 1.00f, 5.0f, 1.0f}, {'c',   71, 1.30f, 1.00f, 1.6f, 1.0f},
    {'d',   81, 0.85f, 1.00f, 5.5f, 1.0f}, {'e',  101, 1.00f, 1.00f, 4.0f, 1.0f},
    {'f',  121, 0.90f, 0.90f, 4.0f, 1.0f}, {'g',  141, 1.10f, 1.10f, 3.5f, 1.0f},
    {'h',  161, 1.00f, 1.15f, 4.5f, 1.0f}, {'i',  201, 1.60f, 1.10f, 3.2f, 1.0f},
    {'j',  251, 1.80f, 1.20f, 4.5f, 1.0f}, {'l',  301, 1.90f, 1.20f, 4.5f, 0.6f},
    {'m',  351, 1.20f, 1.20f, 99.f, 1.0f}, {'n',  401, 1.30f, 1.15f, 3.8f, 1.0f},
    {'o',  501, 1.80f, 1.25f, 6.0f, 1.0f}, {'p',  701, 1.40f, 1.20f, 6.5f, 1.0f},
    {'q', 1001, 1.70f, 1.25f, 5.0f, 1.0f}, {'r', 1501, 3.00f, 1.40f, 3.5f, 0.3f},
};

struct VoidMeta { char k; float hm, am, every; };
const VoidMeta VOID_META[] = {
    {'b', 1.0f, 1.05f, 3.5f}, {'k', 1.5f, 1.00f, 2.0f}, {'s', 0.9f, 1.15f, 4.5f}, {'t', 1.3f, 1.10f, 3.5f},
    {'u', 1.0f, 1.00f, 4.0f}, {'v', 1.6f, 1.05f, 4.0f}, {'w', 1.1f, 1.05f, 3.0f}, {'x', 1.0f, 1.10f, 4.5f},
    {'y', 1.2f, 1.10f, 4.0f}, {'z', 1.3f, 1.10f, 4.0f}, {'C', 1.1f, 1.10f, 2.5f}, {'I', 0.8f, 1.20f, 3.0f},
    {'M', 1.4f, 1.10f, 4.0f}, {'P', 0.9f, 1.15f, 3.0f},
};

const DeepMeta* find_deep(char k) {
    for (const DeepMeta& d : DEEP_META) if (d.k == k) return &d;
    return nullptr;
}
const VoidMeta* find_void(char k) {
    for (const VoidMeta& v : VOID_META) if (v.k == k) return &v;
    return nullptr;
}

const char* ESS_NAMES[VOID_LORDS_N] = {
    "Hollow Ash", "Unmaking Shard", "Silent Hymn", "Swallowed Light", "Inverted Halo", "Static Tear"
};
const char VOID_SERVANTS[VOID_LORDS_N] = {'y', 'z', 'C', 'I', 'M', 'P'};
} // namespace

const char* void_essence_name(int idx) {
    return (idx >= 0 && idx < VOID_LORDS_N) ? ESS_NAMES[idx] : "Essence";
}

int void_lord_of_minion(char k) {
    for (int i = 0; i < VOID_LORDS_N; i++) if (VOID_SERVANTS[i] == k) return i;
    return -1;
}

bool World::is_void(int fl) const {
    if (fl < VOID_FROM || is_safe_floor(fl) || mode == "TRIAL" || mode == "DAILY") return false;
    Rng lr;
    lr.seed(map_seed * 263ULL + (uint64_t)((fl - 1) / 10) * 104723ULL);
    return lr.randf() < VOID_CHANCE;
}

bool World::is_hell(int fl) const {
    if (fl < HELL_FROM || is_safe_floor(fl) || mode == "DAILY") return false;
    if (mode == "TRIAL" && fl > 59) return false;
    if (is_void(fl)) return false;
    Rng lr;
    lr.seed(map_seed * 131ULL + (uint64_t)((fl - 1) / 10) * 7919ULL);
    float ch = (mode == "HARD") ? HARD_HELL_CHANCE : HELL_CHANCE;
    return lr.randf() < ch;
}

bool World::cursed_stretch() const { return biome_idx() >= HELL_BIOME; }
bool World::is_hell_end(int fl) const { return is_hell(fl) && fl % 10 == 9; }
bool World::is_void_end(int fl) const { return is_void(fl) && fl % 10 == 9; }

float World::biome_hp() const { return biome_idx() == VOID_BIOME ? VOID_HP : (biome_idx() == HELL_BIOME ? HELL_HP : 1.0f); }
float World::biome_atk() const { return biome_idx() == VOID_BIOME ? VOID_ATK : (biome_idx() == HELL_BIOME ? HELL_ATK : 1.0f); }
float World::biome_pay() const { return biome_idx() == VOID_BIOME ? VOID_PAY : (biome_idx() == HELL_BIOME ? HELL_PAY : 1.0f); }

bool is_elder_floor(int fl) { return fl >= 195 && fl % 100 == 95; }
int elder_boss_kind(int fl) { return 12 + ((fl / 100) - 1) % 4; }

float deep_share(int fl) { return fl < 61 ? 0.0f : std::clamp(0.2f + (float)(fl - 60) * 0.00125f, 0.2f, 0.75f); }

char World::deep_pick(int fl) {
    std::vector<const DeepMeta*> ks;
    for (const DeepMeta& d : DEEP_META) if (fl >= d.from) ks.push_back(&d);
    if (ks.empty()) return 'Z';
    float tot = 0.0f;
    std::vector<float> ws;
    for (size_t i = 0; i < ks.size(); i++) {
        float wt = ((i + 3 >= ks.size()) ? 2.0f : 1.0f) * ks[i]->rare;
        ws.push_back(wt); tot += wt;
    }
    float roll = rng.randf() * tot;
    for (size_t i = 0; i < ks.size(); i++) {
        roll -= ws[i];
        if (roll <= 0.0f) return ks[i]->k;
    }
    return ks.back()->k;
}

void World::deep_scale_enemy(Enemy& e) {
    if (const DeepMeta* d = find_deep(e.k)) {
        e.max_hp = std::max(1, (int)(e.max_hp * d->hm)); e.hp = e.max_hp;
        e.atk = std::max(1, (int)(e.atk * d->am));
        e.trick_t = d->every * 0.4f;
    } else if (const VoidMeta* v = find_void(e.k)) {
        e.max_hp = std::max(1, (int)(e.max_hp * v->hm)); e.hp = e.max_hp;
        e.atk = std::max(1, (int)(e.atk * v->am));
        e.trick_t = v->every * 0.5f;
    }
    // Veteran ranks (deep.gd RANKS: Dread 101+, Mythic 401+, Eternal 1001+)
    if (!e.boss && floor_num >= 101 && rng.randf() < std::min(0.2f, 0.06f + floor_num * 0.0001f)) {
        int rk = (floor_num >= 1001) ? 3 : (floor_num >= 401 ? 2 : 1);
        const char* titles[3] = {"Dread ", "Mythic ", "Eternal "};
        const float hms[3] = {1.5f, 1.8f, 2.2f};
        const float ams[3] = {1.15f, 1.25f, 1.35f};
        e.max_hp = std::max(1, (int)(e.max_hp * hms[rk - 1])); e.hp = e.max_hp;
        e.atk = std::max(1, (int)(e.atk * ams[rk - 1]));
        e.name = std::string(titles[rk - 1]) + e.name;
    }
}

bool World::deep_cheats_death(Enemy& e) {
    if (e.k != 'm' || e.risen) return false;
    e.risen = true;
    e.hp = std::max(1, e.max_hp / 2);
    e.stun_t = 1.2f; e.burn_t = 0.0f; e.psn_t = 0.0f;
    spawn_float(e.x, e.y - 0.4f, "RISE!", 3);
    return true;
}

void World::deep_pull(Enemy& e) {
    if (e.pull_t <= 0.0f) return;
    e.pull_t = std::max(0.0f, e.pull_t - TICK_DT);
    if (!hero.alive || hero.hide_t > 0 || hero.dash_t > 0) return;
    V2 d{e.x - hero.x, e.y - hero.y};
    float len = d.len();
    if (len > 6.0f || len < 1.0f || !has_los(e.x, e.y, hero.x, hero.y)) return;
    V2 s = d.norm() * (2.6f * TICK_DT);
    if (can_stand(hero.x + s.x, hero.y)) hero.x += s.x;
    if (can_stand(hero.x, hero.y + s.y)) hero.y += s.y;
}

void World::deep_act(Enemy& e, V2 dir, float dist) {
    const DeepMeta* dm = find_deep(e.k);
    const VoidMeta* vm = find_void(e.k);
    if (!dm && !vm) return;

    // Hydra regenerates when not recently hit
    if (e.k == 'i' && e.hp < e.max_hp) {
        e.grow_t = (e.flash <= 0.0f) ? (e.grow_t + TICK_DT) : 0.0f;
        if (e.grow_t > 2.5f) {
            e.grow_t = 1.5f;
            e.hp = std::min(e.max_hp, e.hp + std::max(1, (int)(e.max_hp * 0.04f)));
            spawn_float(e.x, e.y, "REGROWS", 2);
        }
    }

    e.trick_t -= TICK_DT;
    if (e.trick_t > 0.0f) return;
    float every = dm ? dm->every : vm->every;
    e.trick_t = every * (0.9f + rng.randf() * 0.25f);

    V2 me{e.x, e.y}, it{hero.x, hero.y};
    float atk = (float)e.atk;
    auto z = [&](V2 at, float rad, float t, float dmg, bool slow = false) {
        if ((int)zones.size() < ZONES_MAX) add_zone(at, rad, t, std::max(1, (int)dmg), slow);
    };
    auto sh = [&](float ang, float spd) {
        shots.push_back(Shot{e.x, e.y, std::cos(ang) * spd, std::sin(ang) * spd, 1.9f, e.atk, false, false});
    };
    float ang = std::atan2(dir.y, dir.x);

    switch (e.k) {
        case 'a': for (int n = 0; n < 6; n++) z(me + dir * (1.0f + n * 1.1f), 0.65f, 0.8f + n * 0.05f, atk * 1.2f); break;
        case 'c': z(me, 0.9f, 1.0f, atk * 0.6f); break;
        case 'd': if (dist <= 4.0f) { spawn_float(e.x, e.y - 0.4f, "SCREAM", 3); z(me, 2.4f, 1.0f, atk * 0.9f, true); } else e.trick_t = 0.5f; break;
        case 'e': z(it, 0.9f, 0.9f, atk * 1.1f); z(it + dir * 2.0f, 0.9f, 1.1f, atk * 1.1f); break;
        case 'f': {
            int healed = 0;
            for (Enemy& o : enemies) {
                if (healed >= 4) break;
                if (o.id == e.id || o.boss || o.hp >= o.max_hp || std::hypot(o.x - e.x, o.y - e.y) > 6.0f) continue;
                o.hp = std::min(o.max_hp, o.hp + std::max(1, (int)(o.max_hp * 0.12f)));
                spawn_float(o.x, o.y, "BLOOD HEAL", 2);
                healed++;
            }
            if (healed == 0) e.trick_t = 1.0f;
            break;
        }
        case 'g': for (float s : {-0.2f, 0.0f, 0.2f}) sh(ang + s, 6.5f); break;
        case 'h': case 's': case 'x': {
            if (dist < 1.5f || dist > 7.0f) { e.trick_t = 0.6f; break; }
            V2 b = it + dir * 1.1f;
            if (!can_stand(b.x, b.y)) { e.trick_t = 0.5f; break; }
            e.x = b.x; e.y = b.y; e.cd = 0.65f;
            spawn_float(b.x, b.y - 0.4f, e.k == 'h' ? "RIFT" : "BEHIND YOU", 3);
            z(b, 1.25f, 0.6f, atk * 1.1f);
            break;
        }
        case 'i': for (float s : {-0.6f, -0.3f, 0.0f, 0.3f, 0.6f}) sh(ang + s, 4.6f); break;
        case 'j': if (dist <= 3.5f) { spawn_float(e.x, e.y - 0.4f, "QUAKE", 3); z(me, 2.3f, 1.0f, atk * 1.5f, true); } else e.trick_t = 0.5f; break;
        case 'l': spawn_float(e.x, e.y - 0.5f, "BREATH", 3); for (int n = 0; n < 5; n++) z(me + dir * (1.3f + n * 1.25f), 0.65f + n * 0.22f, 0.8f + n * 0.12f, atk * 1.3f); break;
        case 'n': for (int n = 0; n < 10; n++) sh(time_s * 1.3f + (float)n * TAU_F / 10.0f, 3.8f); break;
        case 'o': spawn_float(e.x, e.y - 0.5f, "DEVOUR", 3); e.pull_t = 0.8f; z(me, 1.9f, 1.5f, atk * 1.6f); break;
        case 'p':
            if (hero.invuln > 0) { e.trick_t = 0.4f; break; }
            hero.slow_t = std::max(hero.slow_t, 2.5f); hero.dash_cd = std::max(hero.dash_cd, 2.0f); hero.skill_cd += 1.5f;
            spawn_float(hero.x, hero.y - 0.5f, "TIME STOLEN", 3);
            z(it, 1.2f, 1.3f, atk);
            break;
        case 'q': for (int n = 0; n < 6; n++) sh(ang + (float)n * TAU_F / 6.0f, 4.4f); break;
        case 'r':
            spawn_float(e.x, e.y - 0.6f, "END", 3);
            z(it, 1.3f, 1.0f, atk * 1.4f);
            for (int n = 0; n < 8; n++) z(me + V2{std::cos((float)n * TAU_F / 8.0f), std::sin((float)n * TAU_F / 8.0f)} * 3.0f, 0.9f, 1.3f, atk * 1.2f);
            break;
        // Void creatures
        case 'b': for (float s : {-0.5f, -0.25f, 0.0f, 0.25f, 0.5f}) sh(ang + s, 5.0f); break;
        case 'k': spawn_float(e.x, e.y - 0.4f, "SCREAMS", 3); z(me, 1.8f, 0.9f, atk * 0.9f); break;
        case 't': z(it, 1.0f, 0.7f, atk * 1.1f); z(it + dir * 1.8f, 1.0f, 0.9f, atk * 1.1f); break;
        case 'u': z(me, 1.6f, 1.4f, atk * 0.8f, true); break;
        case 'v': for (int n = 0; n < 8; n++) sh(ang + (float)n * TAU_F / 8.0f, 4.0f); break;
        case 'w': case 'y': case 'z': case 'C': case 'M': case 'P': sh(ang, 4.8f); break;
        default: break;
    }
}

void World::void_boss_special(Enemy& e, const std::string& sp, V2 dir) {
    V2 me{e.x, e.y}, it{hero.x, hero.y};
    float dmg = (float)e.atk * 1.25f;
    auto z = [&](V2 at, float rad, float t, float d) {
        if ((int)zones.size() < ZONES_MAX) add_zone(at, rad, t, std::max(1, (int)d));
    };
    auto sh = [&](float ang, float spd) {
        shots.push_back(Shot{e.x, e.y, std::cos(ang) * spd, std::sin(ang) * spd, 2.0f, e.atk, false, false});
    };
    if (sp == "hollow") {
        for (int n = 0; n < 3; n++) {
            V2 at = me + dir * (1.4f + (float)n * 1.5f);
            for (int k = 0; k < 4; k++) z(at + V2{std::cos(k * 1.5708f), std::sin(k * 1.5708f)} * 0.9f, 0.7f, 0.55f + n * 0.3f, dmg);
            z(at, 0.9f, 0.55f + n * 0.3f, dmg);
        }
    } else if (sp == "choir") {
        for (int r = 0; r < 3; r++) {
            int cnt = 10 + r * 4;
            for (int k = 0; k < cnt; k++) {
                float a = (float)k * TAU_F / (float)cnt + (float)r * 0.2f;
                z(me + V2{std::cos(a), std::sin(a)} * (1.6f + (float)r * 1.4f), 0.6f, 0.6f + r * 0.4f, dmg);
            }
        }
        for (int k = 0; k < 12; k++) sh(time_s + (float)k * TAU_F / 12.0f, 3.6f);
    } else if (sp == "devour") {
        e.pull_t = 1.2f;
        spawn_float(e.x, e.y - 0.8f, "DEVOUR", 3);
        for (int n = 0; n < 5; n++) z(it + V2{std::cos(n * 1.3f), std::sin(n * 1.3f)} * (0.3f * n), 0.85f, 0.5f + n * 0.28f, dmg);
    } else if (sp == "invert") {
        for (float r : {3.2f, 4.6f}) {
            int cnt = (int)(r * 4.0f);
            for (int k = 0; k < cnt; k++) {
                float a = (float)k * TAU_F / (float)cnt;
                z(me + V2{std::cos(a), std::sin(a)} * r, 0.9f, 1.0f + (r - 3.2f) * 0.3f, dmg);
            }
        }
        for (int k = 0; k < 16; k++) sh((float)k * TAU_F / 16.0f, 4.6f);
    } else if (sp == "static") {
        for (int n = 0; n < 7; n++) {
            float a = rng.randf() * TAU_F, d = rng.randf() * 2.6f;
            z(it + V2{std::cos(a) * d, std::sin(a) * d}, 0.65f, 0.45f + rng.randf() * 1.3f, dmg);
        }
    } else if (sp == "unmake") {
        e.pull_t = 1.5f;
        spawn_float(e.x, e.y - 0.8f, "UNMAKE", 3);
        z(me, 2.6f, 1.6f, dmg * 1.4f);
        for (int k = 0; k < 18; k++) sh(time_s * 2.3f + (float)k * TAU_F / 18.0f, k % 2 == 0 ? 3.0f : 4.4f);
    }
}

void World::tick_void_pulse() {
    if (biome_idx() != VOID_BIOME || is_safe || !hero.alive) return;
    void_t -= TICK_DT;
    if (void_t > 0.0f) return;
    void_t = VOID_PULSE;
    // Safe within 5 tiles of any lit brazier
    for (const V2i& b : lit)
        if (std::hypot(hero.x - (b.x + 0.5f), hero.y - (b.y + 0.5f)) <= 5.5f) {
            spawn_float(hero.x, hero.y - 0.6f, "SHELTERED", 2);
            return;
        }
    true_damage_hero(VOID_PULSE_DMG, "the dark of the Void");
}

void World::void_on_kill(const Enemy& e) {
    int li = void_lord_of_minion(e.k);
    if (li >= 0 && rng.randf() < ESS_DROP) {
        hero.ve[(size_t)li]++;
        spawn_float(e.x, e.y - 0.5f, std::string("+1 ") + void_essence_name(li), 1);
    }
    if (e.boss && e.boss_kind >= 16 && e.boss_kind <= 21) {
        float odds = (e.boss_kind == 17) ? 0.40f : 0.10f; // Nhal'Zeth pays 40%
        if (rng.randf() < odds) {
            Gear vg = make_item(rng.below(SLOT_N), VOID_T);
            give_gear(vg);
            spawn_float(hero.x, hero.y - 0.8f, "*VOID PIECE!*", 1);
        }
    }
}
