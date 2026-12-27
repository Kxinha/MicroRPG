// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The bodies and blows of the world. port: main.gd _draw (projectiles and slashes, the enemies in six
// layers, totems and ground spells, players, the Reaper, floats), _draw_swing, _draw_hp, _shadow,
// _monster_sprite and _draw_pets. Positions come in tiles, sizes in Godot pixels (Pen::k each).
#include "render_util.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <unordered_map>
#include "actor_cells.h"
#include "../core/arms.h"

namespace {
constexpr float TAU = 6.2831853f;
constexpr float PI_F = 3.14159265f;
constexpr float TO_DEG = 57.2957795f;

Color gc(float r, float g, float b, float a = 1.0f) { return gcol(r, g, b, a); }
Vector2 add(Vector2 a, float x, float y) { return {a.x + x, a.y + y}; }


// A Godot tint up to 2 (flash white, frozen blue) goes through the x2 shader as half
struct Tint4 { float r = 1, g = 1, b = 1, a = 1; };
Color half(Tint4 m) { return gc(m.r * 0.5f, m.g * 0.5f, m.b * 0.5f, m.a); }

// port: _monster_sprite, "S0".."S2" picked by the id; Mimics and bosses have their own
int variants(char k) {
    static int n[128] = {};
    static bool built = false;
    if (!built) {
        built = true;
        for (const ActorCell& c : ACTOR_CELLS)
            if (std::strlen(c.name) == 2 && c.name[1] >= '0' && c.name[1] <= '9' && (unsigned char)c.name[0] < 128)
                n[(int)c.name[0]] = std::max(n[(int)c.name[0]], c.name[1] - '0' + 1);
    }
    return std::max(1, n[(unsigned char)k & 127]);
}
void monster_sprite(const Enemy& e, char* out, size_t n) {
    if (e.mim) std::snprintf(out, n, "mimic");
    else if (e.boss) std::snprintf(out, n, "B%d", std::clamp(e.boss_kind, 0, 21));
    else std::snprintf(out, n, "%c%d", e.k, e.id % variants(e.k));
}
// port: deep.gd and voidrealm.gd DEFS "px", the size of the creatures of the deep floors and the Void
float creature_px(char k) {
    switch (k) {
    case 'a': case 'd': case 'f': case 'I': case 'P': return 28;
    case 'e': case 'h': case 'b': case 's': case 'u': case 'x': case 'C': return 30;
    case 'w': case 'y': case 'z': case 'M': return 32;
    case 'c': case 'g': case 'm': return 34;
    case 'n': case 'p': case 'k': case 't': case 'v': return 36;
    case 'i': case 'j': case 'q': return 40;
    case 'o': return 42;
    case 'l': return 46;
    case 'r': return 56;
    default: return 0;
    }
}

// port: foes.gd NAME, COL and WEAK, the words over a monster under the cursor
const char* foe_name(const std::string& t) {
    static const char* const N[][2] = {{"slash", "Slash"}, {"pierce", "Pierce"}, {"blunt", "Blunt"}, {"fire", "Fire"}, {"ice", "Ice"},
                                       {"storm", "Storm"}, {"poison", "Poison"}, {"necro", "Necrotic"}, {"holy", "Holy"}};
    for (const auto& p : N) if (t == p[0]) return p[1];
    return "Slash";
}
Color foe_col(const std::string& t) {
    if (t == "slash") return gc(0.95f, 0.45f, 0.45f);
    if (t == "pierce") return gc(0.85f, 0.85f, 0.7f);
    if (t == "blunt") return gc(0.75f, 0.65f, 0.5f);
    if (t == "fire") return gc(1.0f, 0.5f, 0.2f);
    if (t == "ice") return gc(0.55f, 0.85f, 1.0f);
    if (t == "storm") return gc(0.75f, 0.6f, 1.0f);
    if (t == "poison") return gc(0.5f, 0.95f, 0.35f);
    if (t == "necro") return gc(0.55f, 0.9f, 0.75f);
    if (t == "holy") return gc(1.0f, 0.92f, 0.55f);
    return ui::UI_TEXT;
}
} // namespace
std::string type_words(const Enemy& e) { // port: main.gd _type_words
    std::string t = foe_type(e);
    std::string out = std::string(foe_name(t)) + " hits";
    static const char* const WEAK[][3] = {{"fire", "ice", nullptr}, {"ice", "fire", "blunt"}, {"storm", "poison", nullptr},
        {"poison", "fire", "slash"}, {"necro", "holy", "blunt"}, {"holy", "necro", nullptr}, {"slash", "pierce", nullptr},
        {"pierce", "slash", nullptr}, {"blunt", "pierce", "storm"}};
    for (const auto& w : WEAK) {
        if (t != w[0]) continue;
        out += std::string(", weak to ") + foe_name(w[1]);
        if (w[2]) out += std::string(" and ") + foe_name(w[2]);
    }
    return out;
}
namespace {

// port: main.gd _mouse_aim _target, the monster under the cursor (only drawn here: its ring and name)
int hover_target(const Pen& P) {
    Vector2 m = P.v.to_world(GetMousePosition());
    if (m.x < 0 || m.y < 0 || m.x > (float)P.w.map.w || m.y > (float)P.w.map.h) return -1;
    float bd = 0.75f; // a cursor close enough to an enemy aims at its heart
    int id = -1;
    for (const Enemy& e : P.w.enemies) {
        float r = bd + (e.boss ? 0.6f : 0.0f);
        float dx = m.x - e.x, dy = m.y - e.y;
        if (std::fabs(dx) >= r || std::fabs(dy) >= r) continue;
        float d2 = dx * dx + dy * dy;
        if (d2 < r * r && seen(P.w, e.x, e.y)) { bd = std::min(bd, std::sqrt(d2)); id = e.id; }
    }
    return id;
}

// an oval line at the feet (port: draw_arc under a transform squashed to 45% high)
void feet_ring(Vector2 c, float rx, float ry, Color col, float width) {
    Vector2 p[29];
    for (int i = 0; i <= 28; i++) p[i] = {c.x + std::cos(i * TAU / 28) * rx, c.y + std::sin(i * TAU / 28) * ry};
    polyline(p, 29, col, width);
}
} // namespace

Color gcol(float r, float g, float b, float a) {
    auto c = [](float v) { return (unsigned char)std::lround(std::clamp(v, 0.0f, 1.0f) * 255); };
    return {c(r), c(g), c(b), c(a)};
}

void Pen::shadow(Vector2 c, float wd) const { // port: _shadow, the hard circle squashed flat, 38% black
    float W = wd * k;
    ui::dot(ui::DOT_CIRCLE, {c.x - W, c.y - W * 0.32f, W * 2, W * 0.64f}, Color{0, 0, 0, 97});
}
void Pen::arc(Vector2 c, float r, float a0, float a1, Color col, float width) const {
    float R = r * k, hw = std::max(0.5f, width * k * 0.5f);
    int seg = std::clamp((int)(std::fabs(a1 - a0) * R / (v.hi ? 5.0f : 9.0f)), 8, v.hi ? 32 : 16);
    DrawRing(c, std::max(0.0f, R - hw), R + hw, a0 * TO_DEG, a1 * TO_DEG, seg, col);
}
void Pen::words(Vector2 p, const std::string& s, int size, Color col, float wd, int al) const {
    ui::t_ol(p, s, (float)ui::fs(size) * k, col, 1.1f * k, wd < 0 ? -1.0f : wd * k, al);
}
void Pen::hp_bar(Vector2 p, float wd, float ratio) const { // port: _draw_hp, p is the top left corner
    rect({p.x, p.y, wd * k, 4 * k}, gc(0.2f, 0.05f, 0.05f));
    rect({p.x, p.y, wd * k * std::clamp(ratio, 0.0f, 1.0f), 4 * k}, gc(0.25f, 0.9f, 0.4f));
}

// ---------- shots and slashes ----------

// port: main.gd _draw_swing, a blade of light sweeps from the hero to where it was aimed
static void draw_swing(const Pen& P, Vector2 o, Vector2 tip, const Slash& sl) {
    float t = std::clamp(1.0f - sl.t / 0.15f, 0.0f, 1.0f); // 0 as it starts, 1 as it ends
    float dir = std::atan2(tip.y - o.y, tip.x - o.x);
    Color col = sl.crit ? gc(1.0f, 0.72f, 0.25f) : gc(1.0f, 0.97f, 0.88f);
    float far = std::hypot(tip.x - o.x, tip.y - o.y) + sl.rad * P.T * 0.7f;
    float k = P.k;
    if (sl.swing == 's') { // a thrust
        Vector2 v{std::cos(dir), std::sin(dir)}, n{-v.y * 5 * k, v.x * 5 * k};
        float reach = far * (0.6f + 0.4f * t);
        Vector2 head = add(o, v.x * reach, v.y * reach);
        Vector2 back = add(head, -v.x * 14 * k, -v.y * 14 * k);
        Color c2 = ui::alpha(col, 0.75f * (1.0f - t * 0.6f));
        Vector2 base = add(o, v.x * 10 * k, v.y * 10 * k);
        tri(base, add(back, n.x, n.y), head, c2);
        tri(base, head, add(back, -n.x, -n.y), c2);
        return;
    }
    float half_arc = sl.rad >= 1.2f ? 1.15f : 0.9f;
    float side = sl.n % 2 == 0 ? 1.0f : -1.0f; // the off hand swings back the other way
    float lead = dir + side * half_arc * (2.0f * std::min(1.0f, t * 1.5f) - 1.0f);
    float tail = dir - side * half_arc;
    Vector2 outer[11], inner[11];
    for (int i = 0; i < 11; i++) { // thin at the tail, thick at the edge of the blade
        float f = (float)i / 10.0f, a = tail + (lead - tail) * f;
        Vector2 u{std::cos(a), std::sin(a)};
        float ri = far - (3 * k + far * 0.42f * f);
        outer[i] = add(o, u.x * far, u.y * far);
        inner[i] = add(o, u.x * ri, u.y * ri);
    }
    float fade = 1.0f - t * 0.7f;
    if (std::fabs(lead - tail) > 0.15f) {
        Color fill = ui::alpha(col, (sl.crit ? 0.55f : 0.42f) * fade);
        for (int i = 0; i < 10; i++) {
            tri(outer[i], inner[i], outer[i + 1], fill);
            tri(inner[i], inner[i + 1], outer[i + 1], fill);
        }
        polyline(outer, 11, gc(1, 1, 1, 0.9f * fade), (sl.crit ? 3.0f : 2.0f) * k);
    }
}

void draw_blows(const Pen& P) {
    const World& w = P.w;
    // 6.8.0: first everything on the dot texture (glows, the Void slivers), then the sprites
    static const char LOOK_OF_SCHOOL[7] = {0, 'i', 'r', 's', 'v', 0, 's'}; // port: magic.gd BOLT_COL
    struct Pic { Vector2 c; char name[12]; float px; };
    static std::vector<Pic> pics;
    pics.clear();
    for (const Shot& pr : w.shots) {
        if (!seen(w, pr.x, pr.y)) continue;
        Vector2 pc = P.at(pr.x, pr.y);
        int dir8 = (((int)std::lround((std::atan2(pr.vy, pr.vx) + PI_F * 0.5f) / (PI_F * 0.25f))) % 8 + 8) % 8;
        int anim = (int)(P.time * 12.0f) + (int)(pr.seq % 1000);
        char look = pr.look ? pr.look : (pr.el >= 0 && pr.el < 7 ? LOOK_OF_SCHOOL[pr.el] : 0);
        if (look == 'v') { // a sliver of the Void: dark violet core, starlight rim
            P.glow(pc, 18, gc(0.55f, 1.0f, 0.92f, 0.45f));
            P.circ(pc, 8, gc(0.6f, 1.0f, 0.95f, 0.95f));
            P.circ(pc, 6, gc(0.12f, 0.02f, 0.2f));
            continue;
        }
        Pic pic{pc, {}, pr.crit ? 30.0f : 26.0f};
        switch (look) {
        case 'a': std::snprintf(pic.name, sizeof pic.name, "arrow%d", dir8); break;
        case 'b': std::snprintf(pic.name, sizeof pic.name, "bolt%d", dir8); break;
        case 's': std::snprintf(pic.name, sizeof pic.name, "spirit%d", anim % 3); break;
        case 'i': std::snprintf(pic.name, sizeof pic.name, "ice%d", dir8); break;
        case 'r': std::snprintf(pic.name, sizeof pic.name, "arc%d", anim % 6); break;
        default: std::snprintf(pic.name, sizeof pic.name, "flame%d", anim % 3); break;
        }
        if (P.v.hi && look != 'a' && look != 'b')
            P.glow(pc, 16, look == 's' ? gc(0.5f, 1.0f, 0.6f, 0.35f) : look == 'r' ? gc(0.8f, 0.4f, 1.0f, 0.35f) : gc(1.0f, 0.5f, 0.2f, 0.35f));
        pics.push_back(pic);
    }
    for (const Pic& pc : pics) P.sprite(pc.name, pc.c, pc.px);

    for (const Slash& sl : w.slashes) {
        Color scol = sl.crit ? gc(1.0f, 0.78f, 0.25f, std::clamp(sl.t * 5.0f, 0.1f, 0.75f)) : gc(1.0f, 0.95f, 0.75f, std::clamp(sl.t * 5.0f, 0.1f, 0.6f));
        if (sl.fx == 'i') scol = gc(0.55f, 0.85f, 1.0f, std::clamp(sl.t * 4.0f, 0.1f, 0.6f));
        else if (sl.fx == 'h') scol = gc(0.45f, 1.0f, 0.6f, std::clamp(sl.t * 4.0f, 0.1f, 0.5f));
        else if (sl.fx == 'f') scol = gc(1.0f, 0.45f, 0.12f, std::clamp(sl.t * 3.0f, 0.1f, 0.7f));
        float srad = sl.rad * 36.0f * 0.55f; // Godot px
        Vector2 sc = P.at(sl.x, sl.y);
        if (sl.swing) { // a weapon: the blade stays with the hero who swung it
            float ox = sl.ox, oy = sl.oy;
            if (sl.mine) {
                ox = w.hero.x; oy = w.hero.y;
            } else {
                for (const PartyHero& ph : w.party) {
                    if (ph.alive && std::hypot(ph.x - sl.ox, ph.y - sl.oy) < 1.0f) {
                        ox = ph.x; oy = ph.y;
                        break;
                    }
                }
            }
            draw_swing(P, P.at(ox, oy), P.at(ox + sl.x - sl.ox, oy + sl.y - sl.oy), sl);
            continue;
        }
        if (sl.bolt) { // lightning: a jagged line from where it came
            Vector2 a = P.at(sl.bx, sl.by);
            Vector2 nrm{-(sc.y - a.y), sc.x - a.x};
            float nl = std::max(0.001f, std::hypot(nrm.x, nrm.y));
            nrm = {nrm.x / nl, nrm.y / nl};
            Vector2 pts[7];
            pts[0] = a;
            for (int i = 1; i < 6; i++) { // Godot shakes it with randf each frame; a fast hash of the time looks the same
                float j = std::sin(P.time * 61.0f + (float)i * 12.9898f + sl.x * 78.233f) * 7.0f * P.k;
                pts[i] = {a.x + (sc.x - a.x) * i / 6.0f + nrm.x * j, a.y + (sc.y - a.y) * i / 6.0f + nrm.y * j};
            }
            pts[6] = sc;
            Color lc = gc(0.75f, 0.6f, 1.0f, std::clamp(sl.t * 4.0f, 0.2f, 1.0f));
            polyline(pts, 7, ui::alpha(lc, lc.a / 255.0f * 0.4f), 6 * P.k);
            polyline(pts, 7, lc, 2 * P.k);
        }
        if (sl.fx == 'i' || sl.fx == 'h' || sl.rad >= 2.0f)
            P.ring(sc, srad * 1.3f, ui::alpha(scol, std::min(1.0f, scol.a / 255.0f * 1.6f)), 3);
        P.circ(sc, srad * (sl.crit ? 1.3f : 1.0f), scol);
        if (sl.fx == 'f') { // meteor, explosions, demon fire: flames across the blast
            static const char* const FL[3] = {"flame0", "flame1", "flame2"};
            for (int i = 0; i < 6; i++) {
                float fa = (float)i * TAU / 6.0f + sl.x * 3.0f;
                P.sprite(FL[(i + (int)(P.time * 10.0f)) % 3], add(sc, std::cos(fa) * srad * 0.7f * P.k, std::sin(fa) * srad * 0.7f * P.k), 26, false,
                         gc(1, 1, 1, std::clamp(sl.t * 3.0f, 0.0f, 1.0f)));
            }
        }
    }
}

// ---------- monsters ----------

static void draw_monsters(const Pen& P) {
    const World& w = P.w;
    const float k = P.k, t = P.time;
    const bool dark_now = w.dark && !w.is_safe;
    const float mx = std::floor(w.hero.x) + 0.5f, my = std::floor(w.hero.y) + 0.5f, me_rad = (float)w.sight();
    const int target = hover_target(P);
    struct VE { const Enemy* e; Vector2 c; float sz; float ph; Tint4 mod; bool eyes, stun, flip, calm; };
    static std::vector<VE> vis;
    vis.clear();
    int crowd = 0;
    for (const Enemy& e : w.enemies) {
        if (!seen(w, e.x, e.y) || w.hunter_hidden(e)) continue; // Hunted: seen only up close
        Vector2 c = P.at(e.x, e.y);
        if (c.x < -80 * k || c.y < -80 * k || c.x > (float)ui::LW + 80 * k || c.y > (float)ui::LH + 80 * k) continue;
        crowd++;
        float sz = e.boss ? ((e.boss_kind == ARCHDEMON || e.boss_kind == VOID_LORD) ? 72.0f : 46.0f)
                          : (std::strchr("OTXDNY", e.k) ? 30.0f : (e.minion && e.k == 'S') ? 22.0f : 26.0f);
        float cp = e.boss ? 0.0f : creature_px(e.k);
        if (cp > 0) sz = cp * (e.minion ? 0.75f : 1.0f);
        else if (e.boss && e.boss_kind >= FIRST_ELDER) sz = 64.0f;
        // a little life: idle bob, bigger on a hit, a chase wobble
        float ph = (float)e.id * 1.7f;
        c.y += std::sin(t * (e.chase ? 7.0f : 3.0f) + ph) * (e.chase ? 2.0f : 1.0f) * k;
        if (e.dw) sz *= 1.25f; // the bosses of a dark wish stand taller
        if (e.flash > 0) sz *= 1.15f;
        Tint4 mod;
        if (e.dwk == 'h') mod = {1.75f, 0.7f, 0.4f, 1};                                   // Hellbound: burning red
        else if (e.dwk == 'v') mod = {0.7f, 0.4f, 1.6f, 0.8f + 0.2f * std::sin(t * 3 + ph)}; // Voidbound: violet, half there
        if (e.flash > 0) mod = {3, 3, 3, 1};
        if (e.fuse > 0 && (int)(t * 12.0f) % 2 == 0) mod = {3, 2, 2, 1};
        bool eyes = false;
        if (dark_now) {
            float dx = e.x - mx, dy = e.y - my;
            float d = std::sqrt(dx * dx + dy * dy);
            float lv = std::max(std::pow(std::clamp(1.0f - d / (me_rad + 0.6f), 0.0f, 1.0f), 1.3f), fire_at(w, e.x, e.y));
            if (lv < 0.55f) { // a shape in the dark, only its eyes shine
                float sh = 0.15f + lv * 1.5f;
                mod = {mod.r * sh, mod.g * sh, mod.b * sh, mod.a};
                eyes = true;
            }
        }
        bool stun = e.stun_t > 0;
        if (e.psn_t > 0) mod = {mod.r * 0.7f, mod.g * 1.25f, mod.b * 0.6f, mod.a};
        vis.push_back({&e, c, sz, ph, mod, eyes, stun, w.hero.x > e.x, crowd > 60});
    }
    // layer 1, under them: shadows and glows (in Low graphics during big crowds, keep boss glows and skip elite aura overdraw)
    const bool elite_glow = P.v.hi || vis.size() <= 12;
    for (const VE& v : vis) {
        const Enemy& e = *v.e;
        if (e.k == 'Q') P.glow(v.c, 26 + std::sin(t * 8) * 3, gc(1.0f, 0.85f, 0.2f, 0.6f));
        P.shadow(add(v.c, 0, v.sz * 0.42f * k), v.sz * 0.42f);
        if (e.boss && e.boss_kind == ARCHDEMON) P.glow(v.c, v.sz * (P.v.hi ? (1.15f + std::sin(t * 4) * 0.08f) : 0.75f), gc(1.0f, 0.4f, 0.05f, 0.6f));
        else if (e.boss && e.boss_kind == VOID_LORD) P.glow(v.c, v.sz * (P.v.hi ? (1.2f + std::sin(t * 2.5f) * 0.12f) : 0.75f), gc(0.55f, 0.2f, 1.0f, 0.65f));
        if (elite_glow && !e.affix.empty()) P.glow(v.c, v.sz * 0.95f, gc(1.0f, 0.8f, 0.2f, 0.55f));
        if (e.dwk == 'h') { // Hellbound: a furnace under it
            P.glow(v.c, v.sz * (1.35f + std::sin(t * 6 + v.ph) * 0.1f), gc(1.0f, 0.3f, 0.02f, 0.6f));
            P.glow(add(v.c, 0, v.sz * 0.35f * k), v.sz * 0.8f, gc(1.0f, 0.75f, 0.2f, 0.45f));
        } else if (e.dwk == 'v') { // Voidbound: a hole in the light with a violet rim
            P.glow(v.c, v.sz * (1.45f + std::sin(t * 2.2f + v.ph) * 0.12f), gc(0.55f, 0.18f, 1.0f, 0.55f));
            P.glow(v.c, v.sz * 0.95f, gc(0.02f, 0.0f, 0.05f, 0.85f));
        }
    }
    // layer 2, lines and rings under them
    for (const VE& v : vis) {
        const Enemy& e = *v.e;
        if (e.tele_t > 0) P.line(v.c, add(v.c, e.chg_dx * 70 * k, e.chg_dy * 70 * k), gc(1.0f, 0.2f, 0.2f, 0.85f), 3);
        if (e.id == target) feet_ring(add(v.c, 0, v.sz * 0.42f * k), v.sz * 0.62f * k, v.sz * 0.62f * 0.45f * k, gc(1.0f, 0.3f, 0.2f, 0.9f), 3 * k);
        if (e.fuse > 0 && (int)(t * 12.0f) % 2 == 0) P.ring(v.c, 1.8f * 36.0f, gc(1.0f, 0.3f, 0.1f, 0.7f), 2);
        if (e.wanted) P.ring(v.c, v.sz * 0.85f, gc(1.0f, 0.25f, 0.2f, 0.9f), 3); // the bounty target
        if (e.nem > 0) { // the nemesis: a double red ring
            P.ring(v.c, v.sz * (0.9f + std::sin(t * 4) * 0.05f), gc(1.0f, 0.3f, 0.25f, 0.95f), 3);
            P.ring(v.c, v.sz * 1.05f, gc(1.0f, 0.3f, 0.25f, 0.5f), 2);
        }
        if (e.shd > 0) P.ring(v.c, v.sz * 0.7f, gc(0.6f, 0.9f, 1.0f, 0.95f), 3.5f);
    }
    // layer 3, the monsters: they sway as they walk and lean into a charge (x2 shader on High; direct tint on Low)
    const Shader sh = mod2x_shader();
    const bool use_sh = P.v.hi && sh.id > 0;
    if (use_sh) BeginShaderMode(sh);
    for (const VE& v : vis) {
        const Enemy& e = *v.e;
        char name[16]; // "%c%d" of any int fits
        monster_sprite(e, name, sizeof name);
        float spx = v.sz * 1.6f * k;
        Color tint = use_sh ? half(v.mod) : gc(std::min(1.0f, v.mod.r), std::min(1.0f, v.mod.g), std::min(1.0f, v.mod.b), v.mod.a);
        if (e.dwk == 'v') // Voidbound: two echoes drift around it, a step behind in time
            for (int i = 0; i < 2; i++) {
                float s = i == 0 ? 1.0f : -1.0f;
                Vector2 ec = add(v.c, s * (7 + std::sin(t * 2.3f + v.ph) * 5) * k, std::cos(t * 1.7f + v.ph + (float)i) * 3 * k);
                Tint4 em{0.5f, 0.25f, 1.4f, 0.28f};
                Color et = use_sh ? half(em) : gc(0.5f, 0.25f, 1.0f, 0.28f);
                draw_actor(P.art, name, ec, spx, et, v.flip);
            }
        if (v.calm && e.chg_t <= 0 && e.tele_t <= 0) draw_actor(P.art, name, v.c, spx, tint, v.flip);
        else if (e.k == 'S' || e.k == 'J') {
            float sq = 1.0f + std::sin(t * 6 + v.ph) * 0.08f;
            draw_actor_ex(P.art, name, v.c, spx / sq, spx * sq, 0, tint, v.flip);
        } else {
            bool busy = e.chase && !v.stun;
            float tilt = busy ? std::sin(t * 9 + v.ph) * 0.07f : 0.0f;
            if (e.chg_t > 0 || e.tele_t > 0) tilt = v.flip ? 0.22f : -0.22f;
            float br = 1.0f + std::sin(t * (busy ? 9.0f : 2.6f) + v.ph * 2) * (busy ? 0.04f : 0.025f);
            draw_actor_ex(P.art, name, v.c, spx * (2.0f - br), spx * br, tilt * TO_DEG, tint, v.flip);
        }
    }
    if (use_sh) EndShaderMode();
    for (const VE& v : vis)
        if (v.e->burn_t > 0) {
            static const char* const FL[3] = {"flame0", "flame1", "flame2"};
            P.sprite(FL[(int)(t * 10 + v.ph) % 3], add(v.c, v.sz * 0.3f * k, -v.sz * 0.3f * k), 18, false, gc(1, 1, 1, 0.85f));
        }
    // layer 4, over them: eyes in the dark, dazed stars, life bars
    for (const VE& v : vis) {
        if (v.eyes) {
            Vector2 eye = add(v.c, 0, -v.sz * 0.2f * k);
            for (float ex : {-3.5f, 3.5f}) {
                P.circ(add(eye, ex * k, 0), 3, gc(1.0f, 0.1f, 0.05f, 0.25f));
                P.circ(add(eye, ex * k, 0), 1.6f, gc(1.0f, 0.35f, 0.2f));
            }
        }
        if (v.stun)
            for (int i = 0; i < 3; i++) {
                float sa = t * 5 + (float)i * TAU / 3;
                P.circ(add(v.c, std::cos(sa) * 10 * k, (-v.sz * 0.75f + std::sin(sa) * 3) * k), 2.5f, gc(1.0f, 0.95f, 0.4f));
            }
        P.hp_bar(add(v.c, -v.sz * 0.5f * k, -(v.sz * 0.5f + 9) * k), v.sz, (float)v.e->hp / std::max(1.0f, (float)v.e->max_hp));
    }
    // layer 5, lines over them: the Necromancer's scythe, the boss pulse
    for (const VE& v : vis) {
        const Enemy& e = *v.e;
        if (e.k == 'N') {
            Vector2 fd{e.face_x, e.face_y};
            if (std::fabs(fd.x) + std::fabs(fd.y) < 0.01f) fd = {1, 0};
            Vector2 sc = add(v.c, fd.x * v.sz * 0.6f * k, fd.y * v.sz * 0.6f * k);
            Vector2 sp{-fd.y * v.sz * 0.5f * k, fd.x * v.sz * 0.5f * k};
            P.line(add(sc, -sp.x, -sp.y), add(sc, sp.x, sp.y), gc(0, 0, 0, 0.6f), 5);
            P.line(add(sc, -sp.x, -sp.y), add(sc, sp.x, sp.y), gc(0.85f, 0.75f, 0.3f, 0.8f), 2.5f);
        }
        if (e.dwk == 'h') { // Hellbound: flames circle it and embers rise off it
            static const char* const FL[3] = {"flame0", "flame1", "flame2"};
            for (int i = 0; i < 5; i++) {
                float a = t * 1.6f + (float)i * TAU / 5;
                Vector2 fp = add(v.c, std::cos(a) * v.sz * 0.75f * k, (std::sin(a) * v.sz * 0.32f + v.sz * 0.25f) * k);
                P.sprite(FL[(int)(t * 10 + (float)i) % 3], fp, 16, false, gc(1, 0.9f, 0.7f, 0.9f));
            }
            for (int i = 0; i < 8; i++) {
                float u = std::fmod(t * 0.7f + (float)i / 8.0f + v.ph, 1.0f);
                float ex = std::sin((float)i * 2.4f + t * 2) * v.sz * 0.45f;
                P.circ(add(v.c, ex * k, (v.sz * 0.4f - u * v.sz * 1.4f) * k), 2.2f * (1.0f - u) + 0.6f, gc(1.0f, 0.6f + 0.3f * u, 0.15f, 1.0f - u));
            }
            P.ring(v.c, v.sz * 0.9f + std::sin(t * 9) * 2, gc(1.0f, 0.45f, 0.05f, 0.8f), 2.5f);
        } else if (e.dwk == 'v') { // Voidbound: broken rings turn around it and stars fall into it
            for (int i = 0; i < 3; i++) {
                float a = (i % 2 ? -t : t) * (0.9f + 0.3f * (float)i) + (float)i * 2.1f;
                P.arc(v.c, v.sz * (0.8f + 0.14f * (float)i), a, a + 1.9f, gc(0.7f, 0.35f, 1.0f, 0.75f - 0.15f * (float)i), 2.5f);
            }
            for (int i = 0; i < 7; i++) {
                float u = std::fmod(t * 0.45f + (float)i / 7.0f + v.ph, 1.0f); // 0 far out, 1 swallowed
                float a = (float)i * 0.9f + u * 3.0f;
                float r = v.sz * (1.25f - u * 1.1f);
                P.circ(add(v.c, std::cos(a) * r * k, std::sin(a) * r * 0.6f * k), 2.0f * (1.0f - u) + 0.8f, gc(0.9f, 0.8f, 1.0f, 0.95f * (1.0f - u * 0.7f)));
            }
        } else if (e.boss) P.ring(v.c, v.sz * 0.9f + std::sin(t * 5) * 3, gc(0.95f, 0.25f, 0.65f, 0.55f), 2);
    }
    // layer 6, words over the heads
    for (const VE& v : vis) {
        const Enemy& e = *v.e;
        float top = v.sz * 0.5f;
        if (e.id == target) {
            if (!e.boss) P.words(add(v.c, -90 * k, -(top + 14) * k), e.name, 13, gc(1.0f, 0.82f, 0.72f), 180, 1);
            P.words(add(v.c, -110 * k, -(top + (e.boss ? 14 : 30)) * k), type_words(e), 11, foe_col(foe_type(e)), 220, 1);
        }
        if (e.wanted) P.words(add(v.c, -40 * k, -(top + 30) * k), "WANTED", 11, gc(1.0f, 0.45f, 0.35f), 80, 1);
        if (e.nem > 0) P.words(add(v.c, -90 * k, -(top + 30) * k), "NEMESIS LV " + std::to_string(e.nem), 11, gc(1.0f, 0.51f, 0.475f), 180, 1);
    }
}

// ---------- minions, totems and the spells on the ground ----------

static void draw_minions(const Pen& P) {
    const World& w = P.w;
    const float k = P.k, t = P.time, TT = 36.0f; // a tile in Godot px
    // Batch grounds in 3 texture-grouped passes (dot_tex discs/glows -> rings/arcs -> actor sprites)
    // and deduplicate overlapping Fire craters so Meteor Shower never stacks 18 full-screen alpha discs.
    struct VisG { const Ground* g; Vector2 tc; float fade; bool dup_fire; };
    static std::vector<VisG> vgs;
    struct FireDisk { float x, y, r; };
    static std::vector<FireDisk> fdisks;
    vgs.clear();
    fdisks.clear();
    for (const Ground& g : w.grounds) {
        if (!w.is_explored((int)g.x, (int)g.y)) continue;
        Vector2 tc = P.at(g.x, g.y);
        float margin = (g.r * TT + 32.0f) * k;
        if (tc.x < -margin || tc.y < -margin || tc.x > (float)ui::LW + margin || tc.y > (float)ui::LH + margin) continue;
        bool dup = false;
        if (g.kind == GroundKind::Fire) {
            for (const FireDisk& fd : fdisks) {
                float dx = g.x - fd.x, dy = g.y - fd.y;
                if (dx * dx + dy * dy < 0.85f * 0.85f && fd.r >= g.r * 0.88f) { dup = true; break; }
            }
            if (!dup) fdisks.push_back({g.x, g.y, g.r});
        }
        vgs.push_back({&g, tc, std::clamp(g.t / 1.5f, 0.3f, 1.0f), dup});
    }
    // Pass 1: dot_tex shapes (discs, glows, shadows)
    for (const VisG& vg : vgs) {
        const Ground& g = *vg.g;
        Vector2 tc = vg.tc;
        float fade = vg.fade;
        switch (g.kind) {
        case GroundKind::Holy:
            P.circ(tc, g.r * TT, gc(1.0f, 0.85f, 0.4f, 0.08f * fade));
            if (P.v.hi) P.glow(tc, g.r * TT * 0.7f, gc(1.0f, 0.85f, 0.4f, 0.25f * fade));
            break;
        case GroundKind::Frost:
            P.circ(tc, g.r * TT, gc(0.55f, 0.8f, 1.0f, 0.14f * fade));
            break;
        case GroundKind::StormTotem:
            P.shadow(add(tc, 0, 12 * k), 10);
            if (P.v.hi) P.glow(add(tc, 0, -8 * k), 26 + std::sin(t * 9) * 4, gc(0.6f, 0.5f, 1.0f, 0.45f * fade));
            break;
        case GroundKind::Fire: {
            if (vg.dup_fire) break;
            float gr = g.r * TT, gf = std::clamp(g.t, 0.0f, 1.0f);
            P.circ(tc, gr, gc(0.9f, 0.25f, 0.05f, 0.22f * gf));
            if (P.v.hi) P.glow(tc, gr * 0.9f, gc(1.0f, 0.45f, 0.1f, 0.35f * gf));
            break;
        }
        case GroundKind::Toxic: {
            float cr = g.r * TT, cf = std::clamp(g.t, 0.0f, 1.0f);
            P.circ(tc, cr, gc(0.35f, 0.75f, 0.15f, 0.2f * cf));
            int nc = P.v.hi ? 5 : 2;
            for (int i = 0; i < nc; i++) {
                float ca = t * 0.6f + (float)i * TAU / (float)nc;
                P.circ(add(tc, std::cos(ca) * cr * 0.5f * k, std::sin(ca * 1.3f) * cr * 0.5f * k), cr * 0.45f, gc(0.45f, 0.85f, 0.2f, 0.12f * cf));
            }
            break;
        }
        case GroundKind::Rain:
            P.circ(tc, g.r * TT, gc(0.9f, 0.6f, 0.3f, 0.10f));
            break;
        default: break;
        }
    }
    // Pass 2: rings & arcs (default texture)
    for (const VisG& vg : vgs) {
        const Ground& g = *vg.g;
        Vector2 tc = vg.tc;
        float fade = vg.fade;
        switch (g.kind) {
        case GroundKind::Holy:
            P.ring(tc, g.r * TT, gc(1.0f, 0.88f, 0.45f, 0.7f * fade), 2.5f);
            P.arc(tc, g.r * TT * 0.6f, t, t + TAU * 0.8f, gc(1.0f, 0.95f, 0.7f, 0.5f * fade), 1.5f);
            break;
        case GroundKind::Trap:
            P.ring(tc, 0.8f * TT, gc(0.6f, 0.9f, 0.4f, 0.4f), 1.5f);
            break;
        case GroundKind::Storm:
            P.ring(tc, g.r * TT, gc(1.0f, 0.9f, 0.7f, 0.35f), 2);
            break;
        case GroundKind::Frost:
            P.ring(tc, g.r * TT, gc(0.7f, 0.9f, 1.0f, 0.55f * fade), 2);
            break;
        case GroundKind::StormTotem:
            P.ring(tc, g.r * TT, gc(0.6f, 0.5f, 1.0f, 0.3f * fade), 1.5f);
            break;
        case GroundKind::Fire:
            if (!vg.dup_fire) P.ring(tc, g.r * TT, gc(1.0f, 0.5f, 0.15f, 0.6f * std::clamp(g.t, 0.0f, 1.0f)), 2);
            break;
        case GroundKind::Toxic:
            P.ring(tc, g.r * TT, gc(0.55f, 1.0f, 0.3f, 0.45f * std::clamp(g.t, 0.0f, 1.0f)), 2);
            break;
        case GroundKind::Bones:
            P.ring(tc, g.r * TT, gc(0.9f, 0.95f, 1.0f, 0.3f), 1.5f);
            break;
        case GroundKind::Rain:
            P.ring(tc, g.r * TT, gc(1.0f, 0.8f, 0.4f, 0.5f * fade), 2);
            break;
        }
    }
    // Pass 3: actor sprites (all in one art.actors texture batch)
    for (const VisG& vg : vgs) {
        const Ground& g = *vg.g;
        Vector2 tc = vg.tc;
        float fade = vg.fade;
        switch (g.kind) {
        case GroundKind::Holy: {
            float hr = g.r * TT;
            static const char* const SP[3] = {"spirit0", "spirit1", "spirit2"};
            for (int i = 0; i < 6; i++) {
                float a = t * 0.8f + (float)i * TAU / 6;
                P.sprite(SP[i % 3], add(tc, std::cos(a) * hr * 0.85f * k, std::sin(a) * hr * 0.85f * k), 16, false, gc(1, 0.95f, 0.7f, 0.6f * fade));
            }
            break;
        }
        case GroundKind::Trap:
            P.sprite("spikes", tc, 26, false, gc(0.9f, 0.95f, 0.7f, 0.85f));
            break;
        case GroundKind::Storm:
            for (int i = 0; i < 3; i++) {
                float ba = t * 14 + (float)i * TAU / 3;
                P.sprite("Sword_1", add(tc, std::cos(ba) * 1.4f * TT * k, std::sin(ba) * 1.4f * TT * k), 30, false, gc(1, 1, 1, 0.85f));
            }
            break;
        case GroundKind::Frost: {
            float fr = g.r * TT;
            int ni = P.v.hi ? 5 : 3;
            for (int i = 0; i < ni; i++) {
                float fa = t * 1.5f + (float)i * 1.3f;
                char nm[8];
                std::snprintf(nm, sizeof nm, "ice%d", i % 8);
                P.sprite(nm, add(tc, std::cos(fa * 1.7f) * fr * 0.7f * k, std::sin(fa) * fr * 0.7f * k), 22, false, gc(1, 1, 1, 0.6f * fade));
            }
            break;
        }
        case GroundKind::StormTotem:
            P.sprite("totem", add(tc, 0, -4 * k), 42, false, gc(0.8f, 0.8f, 1.0f, fade));
            break;
        case GroundKind::Fire: {
            float gr = g.r * TT, gf = std::clamp(g.t, 0.0f, 1.0f);
            int nf = vg.dup_fire ? 1 : std::clamp((int)(gr / 14.0f), 2, P.v.hi ? 7 : 3);
            static const char* const FL[3] = {"flame0", "flame1", "flame2"};
            for (int i = 0; i < nf; i++) {
                float fa = (float)i * TAU / (float)nf + g.x * 3.1f;
                float fr = gr * (0.25f + 0.55f * std::fmod((float)i * 0.618f + g.y, 1.0f));
                P.sprite(FL[(i + (int)(t * 8)) % 3], add(tc, std::cos(fa) * fr * k, (std::sin(fa) * fr - 6) * k), 26 + 6 * std::sin(t * 9 + (float)i), false,
                         gc(1, 1, 1, 0.9f * gf));
            }
            break;
        }
        case GroundKind::Bones: {
            float br = g.r * TT;
            for (int i = 0; i < 4; i++) {
                float a = t * 6 + (float)i * TAU / 4;
                P.sprite("d_bone", add(tc, std::cos(a) * br * 0.8f * k, std::sin(a) * br * 0.8f * k), 24, false, gc(0.95f, 0.95f, 0.85f, 0.9f));
            }
            break;
        }
        default: break;
        }
    }
    for (const Minion& m : w.minions) {
        Vector2 tc = P.at(m.x, m.y);
        float fade = std::clamp(m.t / 1.5f, 0.3f, 1.0f);
        if (m.mhp > 0 && !m.fade) fade = 1.0f; // the Summoner's own stay until they fall
        if (m.mk == "totem") { // the Shaman's Spirit Totem: its reach, a pole and a breathing light
            float sr = m.r * TT;
            P.circ(tc, sr, gc(0.4f, 1.0f, 0.7f, 0.06f * fade));
            P.ring(tc, sr, gc(0.4f, 1.0f, 0.7f, 0.35f * fade), 2);
            P.shadow(add(tc, 0, 12 * k), 10);
            P.glow(add(tc, 0, -6 * k), 22 + std::sin(t * 6) * 3, gc(0.4f, 1.0f, 0.75f, 0.4f * fade));
            P.sprite("totem", add(tc, 0, -4 * k), 38, false, gc(1, 1, 1, fade));
            continue;
        }
        // a green eyed ally that hops while moving and lunges on a hit
        float hop = std::fabs(std::sin(t * 9 + m.x * 2 + m.y * 2)) * 2 + (m.hit_t > 0 ? 4.0f : 0.0f);
        const std::string& mk = m.mk;
        float msz = mk == "golem" || mk == "fgolem" || mk == "igolem" ? 50.0f : mk == "demon" ? 88.0f : mk == "wolf" ? 34.0f
                  : mk == "plague" || mk == "seraph" ? 44.0f : mk == "dead" ? 42.0f : 36.0f;
        if (mk == "demon" && m.merc) msz = 54.0f; // the hired imp stays small
        const char* spr = mk == "archer" ? "A0" : mk == "golem" ? "m_golem" : mk == "demon" ? "m_demon" : mk == "wolf" ? "m_wolf"
                        : mk == "fgolem" || mk == "igolem" ? "T0" : mk == "sprite" ? "e0" : mk == "plague" ? "c0" : mk == "dead" ? "m0"
                        : mk == "imp" ? "E0" : mk == "seraph" ? "n0" : "skel";
        if (mk == "demon") P.glow(tc, msz * 0.65f + std::sin(t * 5) * 5, gc(1.0f, 0.4f, 0.1f, 0.4f * fade));
        P.shadow(add(tc, 0, msz * 0.3f * k), msz * 0.25f);
        Color mt = (mk == "skel" || mk == "archer" || mk == "golem") ? gc(0.85f, 1.0f, 0.88f, fade) : gc(1, 1, 1, fade);
        Color school{0, 0, 0, 0};
        if (mk == "fgolem") school = gc(1.0f, 0.55f, 0.3f);
        else if (mk == "igolem") school = gc(0.6f, 0.85f, 1.0f);
        else if (mk == "plague") school = gc(0.6f, 1.0f, 0.5f);
        else if (mk == "dead") school = gc(0.75f, 1.0f, 0.85f);
        else if (mk == "seraph") school = gc(1.0f, 0.95f, 0.75f);
        if (school.a > 0) { // 6.5.0 school summons wear their school
            mt = ui::alpha(school, fade);
            P.glow(tc, msz * 0.55f, ui::alpha(school, 0.35f * fade));
        }
        if (m.merc) { // a mercenary: warm gold, with its name
            mt = gc(1.0f, 0.85f, 0.55f, fade);
            const char* nm = m.mn == "archer" ? "Hired Archer" : m.mn == "imp" ? "Bound Imp" : m.mn == "guard" ? "Sellsword Guard" : "Mercenary"; // sanctuary.cpp MERC_DEFS
            P.words(add(tc, -60 * k, -msz * 0.62f * k), nm, 10, gc(1.0f, 0.85f, 0.55f), 120, 1);
        }
        P.sprite(spr, add(tc, 0, -(3 + hop) * k), msz, false, mt);
        if (m.mhp > 0) { // Summoner minions: life, not time
            float r = std::clamp((float)m.hp / std::max(1.0f, (float)m.mhp), 0.0f, 1.0f);
            P.rect({tc.x - 13 * k, tc.y + (msz * 0.42f - 1) * k, 26 * k, 4 * k}, gc(0, 0, 0, 0.7f));
            P.rect({tc.x - 12 * k, tc.y + msz * 0.42f * k, 24 * k * r, 2 * k}, m.hp > m.mhp * 0.35f ? gc(0.35f, 1.0f, 0.55f) : gc(1.0f, 0.35f, 0.3f));
        } else
            P.rect({tc.x - 9 * k, tc.y + msz * 0.42f * k, 18 * k * std::clamp(m.t / std::max(0.01f, m.life), 0.0f, 1.0f), 2 * k}, gc(0.35f, 1.0f, 0.55f));
    }
}

// ---------- heroes ----------

namespace {
struct Body { // what the drawing needs of the hero or of a party guest
    std::string cls; const std::array<Gear, SLOT_N>* gear; float x, y, fx, fy, flash, cd, wcd, invuln, rev_t;
    int hp, max_hp; bool alive, moving, is_host;
    const Hero* fx_hero;
};
} // namespace

static void draw_body(const Pen& P, const Body& b) {
    const World& w = P.w;
    const float k = P.k, t = P.time;
    Vector2 c = P.at(b.x, b.y);
    if (!b.alive) { // downed: a grave so the others know where to stand
        P.sprite("grave", add(c, 0, -6 * k), 36);
        P.ring(c, 1.3f * 36.0f, gc(0.4f, 0.95f, 0.55f, b.rev_t > 0.0f ? 0.8f : 0.35f), b.rev_t > 0.0f ? 2.5f : 1.5f);
        if (b.rev_t > 0.0f) {
            float prog = std::clamp(b.rev_t / 2.5f, 0.0f, 1.0f);
            P.arc(c, 22, -PI_F * 0.5f, -PI_F * 0.5f + TAU * prog, gc(0.35f, 1.0f, 0.55f, 0.95f), 3.5f);
            P.rect({c.x - 16 * k, c.y - 32 * k, 32 * k, 5 * k}, gc(0, 0, 0, 0.78f));
            P.rect({c.x - 15 * k, c.y - 31 * k, 30 * k * prog, 3 * k}, gc(0.35f, 1.0f, 0.55f));
            P.words(add(c, -48 * k, -38 * k), "REVIVING", 11, gc(0.45f, 1.0f, 0.6f), 96, 1);
        }
        return;
    }
    const Hero* fh = b.fx_hero;
    Tint4 mod = b.flash > 0 ? Tint4{3, 3, 3, 1} : (fh && fh->dash_t > 0) ? Tint4{0.7f, 1.2f, 1.5f, 1} : Tint4{};
    P.shadow(add(c, 0, 11 * k), 11);
    if (b.moving) c.y -= std::fabs(std::sin(t * 11)) * 3 * k;
    if (b.cd > b.wcd - 0.12f) c = add(c, b.fx * 5 * k, b.fy * 5 * k); // attack lunge
    if (fh) {
        bool fury_cls = (fh->cls == "Warrior" || fh->cls == "Rogue" || fh->cls == "Ranger");
        if (fury_cls && fh->mp >= 99.5f) { // burning with fury
            P.glow(c, 34 + std::sin(t * 10) * 4, gc(1.0f, 0.35f, 0.05f, 0.6f));
            static const char* const FL[3] = {"flame0", "flame1", "flame2"};
            for (int i = 0; i < 3; i++)
                P.sprite(FL[(i + (int)(t * 10)) % 3], add(c, ((float)i * 13 - 13) * k, (8 - std::fabs(std::sin(t * 5 + (float)i)) * 5) * k), 22, i == 1, gc(1, 1, 1, 0.75f));
        }
        if (fh->rage_t > 0) P.glow(c, 30, gc(1.0f, 0.25f, 0.15f, 0.5f));
        if (fh->hide_t > 0) mod.a = 0.3f;
    }
    // the paper doll; a flash or a dash brightens it past the art, through the x2 shader
    const Shader sh = mod2x_shader();
    bool bright = mod.r > 1 || mod.g > 1 || mod.b > 1;
    if (bright && sh.id > 0) BeginShaderMode(sh);
    Color tint = bright && sh.id > 0 ? half(mod) : gc(std::min(1.0f, mod.r), std::min(1.0f, mod.g), std::min(1.0f, mod.b), mod.a);
    draw_doll_gear(P.art, b.cls, *b.gear, add(c, 0, -6 * k), 42 * k, b.fx > 0.05f, tint);
    if (bright && sh.id > 0) EndShaderMode();
    if (fh) {
        if (fh->bone > 0) // Bone Shield: little skulls spin around
            for (int i = 0; i < 6; i++) {
                float ba = t * 2.5f + (float)i * TAU / 6;
                P.sprite("skel", add(c, std::cos(ba) * 22 * k, std::sin(ba) * 0.6f * 22 * k), 14, false, gc(1, 1, 1, 0.8f));
            }
        if (fh->angel_t > 0) P.arc(add(c, 0, -30 * k), 9, PI_F, TAU, gc(1.0f, 0.9f, 0.4f, 0.9f), 2.5f);
        if (b.is_host && w.et.crown > 0) { // The Eternal, top of the Eternal Talents: a small gold crown
            Vector2 cc = add(c, 0, -(40 + std::sin(w.time_s * 2) * 1.5f) * k);
            const float CX[7] = {-8, -8, -4, 0, 4, 8, 8}, CY[7] = {4, -3, 0, -6, 0, -3, 4};
            Vector2 pts[8];
            for (int i = 0; i < 7; i++) pts[i] = add(cc, CX[i] * k, CY[i] * k);
            pts[7] = pts[0];
            fill_poly(pts, 7, gc(1.0f, 0.8f, 0.25f));
            polyline(pts, 8, gc(0.45f, 0.25f, 0.0f), 1.2f * k);
        }
        if (fh->guard_t > 0) P.ring(c, 22, gc(1.0f, 0.85f, 0.35f, 0.75f), 3);
        if (fh->chan_t > 0) { // channeling a strong spell: a glow that grows and a cast bar
            float cr = 1.0f - fh->chan_t / std::max(0.05f, fh->chan_max);
            P.glow(c, 20 + 24 * cr, gc(0.7f, 0.5f, 1.0f, 0.55f));
            P.arc(c, 26 - 8 * cr, t * 6, t * 6 + TAU * 0.7f, gc(0.8f, 0.65f, 1.0f, 0.9f), 2.5f);
            P.rect({c.x - 20 * k, c.y + 22 * k, 40 * k, 5 * k}, gc(0, 0, 0, 0.7f));
            P.rect({c.x - 20 * k, c.y + 22 * k, 40 * k * cr, 5 * k}, gc(0.75f, 0.55f, 1.0f));
        }
        if (fh->venom > 0) P.circ(add(c, b.fx * 16 * k, b.fy * 16 * k), 4, gc(0.4f, 1.0f, 0.3f, 0.8f));
        if (fh->doom_t > 0) {
            P.arc(c, 19, 0, TAU * std::clamp(fh->doom_t / 10.0f, 0.05f, 1.0f), ui::UI_VIOLET, 4); // boss.cpp DOOM_T
            P.words(add(c, -40 * k, -36 * k), "HEAL ME", 15, ui::UI_VIOLET, 80, 1);
        }
    }
    if (b.invuln > 0.35f) P.ring(c, 16, gc(0.45f, 0.92f, 1.0f, 0.8f), 2); // a real shield, not the blink after a blow
    P.hp_bar(add(c, -12 * k, -30 * k), 24, (float)b.hp / std::max(1.0f, (float)b.max_hp));
}

static void draw_heroes(const Pen& P) {
    const World& w = P.w;
    struct PrevMove { float x = 0.0f, y = 0.0f; double moved_t = -1.0; bool set = false; };
    static std::unordered_map<int, PrevMove> prev_party;
    double now = GetTime();
    Vector2 m = GetMousePosition();
    for (const PartyHero& ph : w.party) {
        if (!ph.alive && !w.is_explored((int)ph.x, (int)ph.y)) continue;
        PrevMove& pm = prev_party[ph.pid];
        if (!pm.set) { pm = {ph.x, ph.y, -1.0, true}; }
        else if (std::hypot(ph.x - pm.x, ph.y - pm.y) > 0.0002f) { pm.x = ph.x; pm.y = ph.y; pm.moved_t = now; }
        bool moving = ph.alive && (now - pm.moved_t) < 0.09;
        const WeaponDef* wd = weapon_def(ph.gear[WEAPON].kind);
        const Hero* fx_h = ph.full_init ? &ph.full : nullptr;
        Body b{ph.cls, &ph.gear, ph.x, ph.y, ph.fx, ph.fy, ph.flash, ph.cd, wd ? wd->cd : 0.5f, ph.invuln, ph.rev_t,
               ph.hp, ph.max_hp, ph.alive, moving, false, fx_h};
        draw_body(P, b);
        // names stay hidden so they do not cover the fight: hover a hero, or hold TAB (info), to read it
        Vector2 c = P.at(ph.x, ph.y);
        if (P.v.show_names || (ph.pid != P.v.local_pid && std::hypot(m.x - c.x, m.y - c.y) < 30 * P.k)) {
            Color nc = (ph.pid == P.v.local_pid) ? ui::UI_GOLD : ui::lighter(gc(0.55f, 0.8f, 1.0f), 0.25f);
            P.words(add(c, -90 * P.k, -38 * P.k), ph.name + "  " + std::to_string(ph.lv), 16, nc, 180, 1);
        }
    }
    const Hero& h = w.hero;
    static float last_x = -1, last_y = -1, moved_at = -10;
    if (h.x != last_x || h.y != last_y) { last_x = h.x; last_y = h.y; moved_at = w.time_s; }
    const WeaponDef* wd = weapon_def(w.weapon_type());
    Body b{h.cls, &h.gear, h.x, h.y, h.fx, h.fy, h.flash, h.cd, wd ? wd->cd : 0.5f, h.invuln, h.rev_t,
           h.hp, h.max_hp, h.alive, w.time_s - moved_at < 0.12f, true, &h};
    draw_body(P, b);
    Vector2 hc = P.at(h.x, h.y);
    if (P.v.show_names || (P.v.local_pid > 1 && std::hypot(m.x - hc.x, m.y - hc.y) < 30 * P.k)) {
        float cy_off = -38.0f - (w.et.crown > 0 ? 12.0f : 0.0f);
        P.words(add(hc, -90 * P.k, cy_off * P.k), h.name + "  " + std::to_string(h.lv), 16, ui::UI_GOLD, 180, 1);
    }
}

// port: main.gd _draw, the edge of a Collapse floor and the Crush beam of a boss
static void draw_crush(const Pen& P) {
    const World& w = P.w;
    const float k = P.k, t = P.time;
    if (w.has_mut("Collapse") && !w.is_safe && w.col_r0 > 0) { // the edge of the floor that still holds
        float cr = w.collapse_radius();
        if (cr < w.col_r0) {
            Vector2 cc = P.at((float)w.stairs.x + 0.5f, (float)w.stairs.y + 0.5f);
            float pulse = 0.55f + 0.3f * std::sin(t * 5);
            P.ring(cc, cr * 36.0f + 10, gc(1.0f, 0.25f, 0.1f, pulse * 0.35f), 20);
            P.ring(cc, cr * 36.0f, gc(1.0f, 0.4f, 0.15f, pulse), 4);
        }
    }
    for (const Enemy& e : w.enemies) { // Crush: a beam to the victim, red for the soft ones and blue when a tank holds it
        if (!e.boss || e.cr_t <= 0) continue;
        float vx = w.hero.x, vy = w.hero.y;
        std::string vcls = w.hero.cls;
        if (e.cr_pid > 1) {
            for (const PartyHero& ph : w.party)
                if (ph.pid == e.cr_pid) { vx = ph.x; vy = ph.y; vcls = ph.cls; break; }
        }
        Vector2 cb = P.at(vx, vy);
        bool held = vcls == "Warrior" || vcls == "Paladin"; // boss.cpp is_tank
        Color ccol = held ? gc(0.4f, 0.75f, 1.0f) : gc(1.0f, 0.25f, 0.2f);
        P.line(P.at(e.x, e.y), cb, ui::alpha(ccol, 0.55f), 9.0f - 2.5f * e.cr_t);
        P.ring(cb, 18 + 26 * e.cr_t / 2.6f, ccol, 3); // boss.cpp CRUSH_T
        P.words({cb.x - 70 * k, cb.y - 46 * k}, held ? "Tank holds" : "Crush", 18, ccol, 140, 1);
    }
}

void draw_bodies(const Pen& P) {
    draw_monsters(P);
    draw_crush(P);
    draw_minions(P);
    draw_heroes(P);
    const World& w = P.w;
    if (w.reaper.active && w.reaper.on) { // the Reaper is seen even through walls and fog
        Vector2 gp = add(P.at(w.reaper.x, w.reaper.y), 0, std::sin(P.time * 2.5f) * 4 * P.k);
        P.glow(gp, 60, gc(0.6f, 0.0f, 0.1f, 0.55f));
        P.sprite("reaper", gp, 64, w.hero.x > w.reaper.x);
    }
}

// ---------- floating numbers ----------

void draw_numbers(const Pen& P) {
    // Collect visible on-screen floats, capping to newest 56 so huge AoE spam stays crisp and fast.
    struct VisF { const Float* f; Vector2 c; Color col; float em; };
    static std::vector<VisF> vis;
    vis.clear();
    const size_t cap = P.v.hi ? 56u : 32u;
    for (size_t i = P.w.floats.size(); i-- > 0 && vis.size() < cap;) {
        const Float& f = P.w.floats[i];
        Vector2 c = P.at(f.x, f.y);
        if (c.x < -120 || c.y < -30 || c.x > (float)ui::LW + 20 || c.y > (float)ui::LH + 30) continue; // off screen
        Color col = f.kind == 1 ? gc(1.0f, 0.9f, 0.25f) : f.kind == 2 ? gc(0.35f, 0.95f, 0.55f) : f.kind == 3 ? gc(1.0f, 0.35f, 0.35f)
                  : f.kind == 4 ? gc(1.0f, 0.85f, 0.3f) : WHITE;
        float em = (19.0f + (f.t > 0.68f ? 4.0f : 0.0f)) * P.k;
        vis.push_back({&f, c, col, em});
    }
    // 6.8.0: all outline rings first (ring only, no redundant inner fill), then the colored letters
    for (size_t i = vis.size(); i-- > 0;)
        ui::t_ring(vis[i].c, vis[i].f->text, vis[i].em, gc(0, 0, 0, 0.85f), 1.6f * P.k);
    for (size_t i = vis.size(); i-- > 0;)
        ui::t_em(vis[i].c, vis[i].f->text, vis[i].em, vis[i].col);
}
