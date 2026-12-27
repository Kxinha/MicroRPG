// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The things on the floor. port: main.gd _draw (items part), _draw_loot, _draw_market, _draw_market_scroll,
// _draw_scroll, _draw_gambler, _draw_merc_post, _draw_pet_perch, _draw_pact_altar, _draw_sigil, _draw_wish,
// _draw_ghost_merchant and hud_fx.gd glyph. Positions in tiles, sizes in Godot pixels (Pen::k each).
#include "render_util.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <numeric>
#include "hud.h"
#include "../core/items.h"
#include "../core/magic.h"

namespace {
constexpr float TAU = 6.2831853f, PI_F = 3.14159265f;
Color gc(float r, float g, float b, float a = 1.0f) { return gcol(r, g, b, a); }
Vector2 add(Vector2 a, float x, float y) { return {a.x + x, a.y + y}; }
Color lerp_white(Color c, float k) { return ui::mix(c, Color{255, 255, 255, c.a}, k); }

std::string short_name(const std::string& name) { // hud_fx.gd short_name
    for (const char* pre : {"Sigil of the ", "Sigil of "})
        if (name.rfind(pre, 0) == 0) return name.substr(std::string(pre).size());
    return name;
}
Color pylon_col(const std::string& k) { // pylons.gd COL
    if (k == "power") return gc(1.0f, 0.35f, 0.25f);
    if (k == "fortune") return gc(1.0f, 0.85f, 0.25f);
    if (k == "aegis") return gc(0.45f, 0.75f, 1.0f);
    if (k == "conduit") return gc(0.7f, 0.85f, 1.0f);
    if (k == "arcane") return gc(0.8f, 0.45f, 1.0f);
    return WHITE;
}
const char* pylon_name(const std::string& k) { // pylons.gd NAME
    if (k == "power") return "Pylon of Power";
    if (k == "fortune") return "Pylon of Fortune";
    if (k == "aegis") return "Pylon of the Aegis";
    if (k == "conduit") return "Conduit Pylon";
    if (k == "arcane") return "Arcane Pylon";
    return "Pylon";
}
Color school_col(const std::string& id) { // magic.gd SCHOOL_COL, SCROLL_COL when the spell is unknown
    int i = magic_find(id);
    if (i < 0) return gc(0.93f, 0.85f, 0.62f);
    const SchoolDef& s = MAGIC_SCHOOLS[MAGIC_SPELLS[i].school];
    return Color{s.r, s.g, s.b, 255};
}
const char* spell_icon_of(const std::string& id) {
    int i = magic_find(id);
    return i < 0 ? "sp_flame_wave" : MAGIC_SPELLS[i].icon;
}
// port: cat.icon, an items.png cell drawn from its top left corner
void icon(const Pen& P, Vector2 top_left, float px, const std::string& kind, int tier, Color tint = WHITE) {
    float s = px * P.k;
    draw_icon(P.art, std::clamp(tier, 0, RARITY_N - 1), items::icon_row(kind), {top_left.x + s * 0.5f, top_left.y + s * 0.5f}, s, tint);
}
float hero_dist(const World& w, const Item& it, int local_pid) {
    if (local_pid > 1) {
        for (const PartyHero& ph : w.party)
            if (ph.pid == local_pid) return std::hypot(it.x - ph.x, it.y - ph.y);
    }
    return std::hypot(it.x - w.hero.x, it.y - w.hero.y);
}
const Hero* local_hero_of(const World& w, int pid) {
    if (pid > 1) {
        for (const PartyHero& ph : w.party)
            if (ph.pid == pid && ph.full_init) return &ph.full;
    }
    return &w.hero;
}
int local_gold_of(const World& w, int pid) {
    if (pid > 1) {
        for (const PartyHero& ph : w.party)
            if (ph.pid == pid) return ph.gold;
    }
    return w.hero.gold;
}
bool hero_knows_spell(const Hero& h, const std::string& id) {
    int idx = magic_find(id);
    if (idx < 0) return false;
    if (std::find(h.book.begin(), h.book.end(), id) != h.book.end()) return true;
    const SchoolSpellDef& d = MAGIC_SPELLS[idx];
    return h.at[(size_t)MAGIC_SCHOOLS[d.school].attr_sub] >= MAGIC_LEARN_AT[d.tier];
}
} // namespace

// port: curses.gd LIST glyph and col, the mark of each sigil
const char* curse_glyph(const std::string& k) {
    static const char* const G[][2] = {{"tyrant", "crown"}, {"horde", "swarm"}, {"iron", "iron"}, {"fury", "sword"}, {"chosen", "star"},
        {"haste", "haste"}, {"embers", "flame"}, {"splitter", "split"}, {"vengeance", "rage"}, {"brittle", "crack"}, {"famine", "flask"},
        {"gloom", "eye"}, {"sloth", "anchor"}, {"ruin", "broken"}, {"betrayal", "dagger"}, {"deathwish", "horns"}, {"lifeless", "abyss"}};
    for (const auto& g : G) if (k == g[0]) return g[1];
    return "";
}
Color curse_col(const std::string& k, bool is_void) {
    if (k == "deathwish") return gc(1.0f, 0.26f, 0.1f);
    if (k == "lifeless") return gc(0.66f, 0.24f, 1.0f);
    return is_void ? gc(0.58f, 0.30f, 1.0f) : gc(1.0f, 0.22f, 0.18f);
}

// ---------- shapes ----------

void fill_poly(const Vector2* p, int n, Color col) { // ear clipping: the glyphs have a few dents
    if (n < 3) return;
    float area = 0;
    for (int i = 0; i < n; i++) { const Vector2 &a = p[i], &b = p[(i + 1) % n]; area += a.x * b.y - b.x * a.y; }
    std::vector<int> v((size_t)n);
    std::iota(v.begin(), v.end(), 0);
    auto cross = [&](int a, int b, int c) { return (p[b].x - p[a].x) * (p[c].y - p[a].y) - (p[b].y - p[a].y) * (p[c].x - p[a].x); };
    auto inside = [&](int a, int b, int c, int q) {
        float d1 = cross(a, b, q), d2 = cross(b, c, q), d3 = cross(c, a, q);
        bool neg = d1 < 0 || d2 < 0 || d3 < 0, pos = d1 > 0 || d2 > 0 || d3 > 0;
        return !(neg && pos);
    };
    int guard = 0;
    while (v.size() > 3 && guard++ < 400) {
        bool cut = false;
        for (size_t i = 0; i < v.size(); i++) {
            int a = v[(i + v.size() - 1) % v.size()], b = v[i], c = v[(i + 1) % v.size()];
            float cr = cross(a, b, c);
            if (area > 0 ? cr <= 0 : cr >= 0) continue; // a dent, not an ear
            bool empty = true;
            for (int q : v) if (q != a && q != b && q != c && inside(a, b, c, q)) { empty = false; break; }
            if (!empty) continue;
            tri(p[a], p[b], p[c], col);
            v.erase(v.begin() + (long)i);
            cut = true;
            break;
        }
        if (!cut) break; // not a simple shape: what is left is drawn as a fan
    }
    for (size_t i = 1; i + 1 < v.size(); i++) tri(p[v[0]], p[v[i]], p[v[i + 1]], col);
}

void glyph(const std::string& kind, Vector2 c, float s, Color col) {
    const Color dk = gc(0.02f, 0.01f, 0.03f, 0.9f);
    const float lw = std::max(1.5f * s / 14.0f, s * 0.16f);
    auto P = [&](float x, float y) { return Vector2{c.x + x * s, c.y + y * s}; };
    auto poly = [&](std::initializer_list<Vector2> l, Color cl) {
        Vector2 pts[16];
        int n = 0;
        for (Vector2 q : l) pts[n++] = P(q.x, q.y);
        fill_poly(pts, n, cl);
    };
    auto line = [&](Vector2 a, Vector2 b, Color cl, float w) { DrawLineEx(P(a.x, a.y), P(b.x, b.y), w, cl); };
    auto circle = [&](float x, float y, float r, Color cl) { DrawCircleV(P(x, y), r * s, cl); };
    auto arc = [&](float x, float y, float r, float a0, float a1, Color cl, float w) {
        DrawRing(P(x, y), std::max(0.0f, r * s - w * 0.5f), r * s + w * 0.5f, a0 * 57.29578f, a1 * 57.29578f, 16, cl);
    };
    if (kind == "skull") {
        circle(0, -0.16f, 0.64f, col);
        DrawRectangleRec({c.x - s * 0.36f, c.y + s * 0.16f, s * 0.72f, s * 0.5f}, col);
        circle(-0.25f, -0.14f, 0.18f, dk);
        circle(0.25f, -0.14f, 0.18f, dk);
        poly({{0, 0.08f}, {-0.1f, 0.28f}, {0.1f, 0.28f}}, dk);
        for (int i = 0; i < 3; i++) { float tx = -0.18f + (float)i * 0.18f; line({tx, 0.44f}, {tx, 0.66f}, dk, std::max(1.0f, s * 0.08f)); }
    } else if (kind == "crown") {
        poly({{-0.78f, 0.5f}, {-0.78f, -0.4f}, {-0.4f, 0.02f}, {0, -0.66f}, {0.4f, 0.02f}, {0.78f, -0.4f}, {0.78f, 0.5f}}, col);
        for (Vector2 q : {Vector2{-0.78f, -0.48f}, Vector2{0, -0.74f}, Vector2{0.78f, -0.48f}}) circle(q.x, q.y, 0.13f, col);
        line({-0.78f, 0.3f}, {0.78f, 0.3f}, dk, std::max(1.0f, s * 0.1f));
    } else if (kind == "swarm") {
        for (Vector2 q : {Vector2{-0.45f, -0.35f}, Vector2{0.38f, -0.45f}, Vector2{0, 0.05f}, Vector2{-0.5f, 0.48f}, Vector2{0.5f, 0.42f}, Vector2{0.02f, -0.72f}}) {
            circle(q.x, q.y, 0.22f, col);
            circle(q.x + 0.06f, q.y - 0.05f, 0.07f, dk);
        }
    } else if (kind == "iron") {
        poly({{-0.66f, -0.64f}, {0.66f, -0.64f}, {0.66f, 0.04f}, {0, 0.74f}, {-0.66f, 0.04f}}, col);
        line({0, -0.5f}, {0, 0.52f}, dk, lw);
        line({-0.5f, -0.12f}, {0.5f, -0.12f}, dk, lw);
    } else if (kind == "sword") {
        line({-0.42f, 0.42f}, {0.62f, -0.62f}, col, std::max(2.0f, s * 0.24f));
        poly({{0.5f, -0.74f}, {0.74f, -0.74f}, {0.74f, -0.5f}}, col);
        line({-0.62f, 0.02f}, {-0.02f, 0.62f}, col, std::max(2.0f, s * 0.2f));
        line({-0.4f, 0.4f}, {-0.66f, 0.66f}, col, std::max(2.0f, s * 0.18f));
        circle(-0.72f, 0.72f, 0.14f, col);
    } else if (kind == "star") {
        Vector2 sp[10];
        for (int i = 0; i < 10; i++) {
            float r = i % 2 == 0 ? 0.8f : 0.34f, a = -PI_F * 0.5f + (float)i * PI_F / 5.0f;
            sp[i] = P(std::cos(a) * r, std::sin(a) * r);
        }
        fill_poly(sp, 10, col);
    } else if (kind == "flask") {
        circle(0, 0.24f, 0.5f, col);
        DrawRectangleRec({c.x - 0.17f * s, c.y - 0.74f * s, 0.34f * s, 0.62f * s}, col);
        DrawRectangleRec({c.x - 0.26f * s, c.y - 0.8f * s, 0.52f * s, 0.14f * s}, col);
        line({-0.22f, 0.02f}, {0.08f, 0.3f}, dk, lw * 0.8f);
        line({0.08f, 0.3f}, {-0.08f, 0.6f}, dk, lw * 0.8f);
    } else if (kind == "haste") {
        for (float dx : {-0.42f, 0.18f}) {
            Vector2 q[3] = {P(dx - 0.2f, -0.6f), P(dx + 0.32f, 0), P(dx - 0.2f, 0.6f)};
            polyline(q, 3, col, std::max(2.0f, s * 0.26f));
        }
    } else if (kind == "eye") {
        Vector2 ep[32];
        int n = 0;
        for (int i = 0; i < 17; i++) ep[n++] = P(-0.86f + 1.72f * (float)i / 16.0f, -0.5f * std::sin(PI_F * (float)i / 16.0f));
        for (int i = 15; i > 0; i--) ep[n++] = P(-0.86f + 1.72f * (float)i / 16.0f, 0.5f * std::sin(PI_F * (float)i / 16.0f));
        fill_poly(ep, n, col);
        circle(0, 0, 0.3f, dk);
        circle(-0.1f, -0.1f, 0.08f, lerp_white(col, 0.6f));
    } else if (kind == "flame" || kind == "drop") {
        Vector2 fp[16];
        fp[0] = P(kind == "flame" ? 0.06f : 0.0f, -0.82f);
        for (int i = 0; i < 15; i++) { float a = -0.42f + (PI_F + 0.84f) * (float)i / 14.0f; fp[i + 1] = P(std::cos(a) * 0.52f, 0.22f + std::sin(a) * 0.52f); }
        fill_poly(fp, 16, col);
        if (kind == "flame") {
            Vector2 ip[12];
            ip[0] = P(0.02f, -0.22f);
            for (int i = 0; i < 11; i++) { float a = -0.4f + (PI_F + 0.8f) * (float)i / 10.0f; ip[i + 1] = P(std::cos(a) * 0.26f, 0.38f + std::sin(a) * 0.26f); }
            fill_poly(ip, 12, ui::mix(col, gc(1, 1, 0.8f), 0.6f));
        }
    } else if (kind == "hourglass") {
        poly({{-0.52f, -0.66f}, {0.52f, -0.66f}, {0.06f, 0}, {-0.06f, 0}}, col);
        poly({{-0.06f, 0}, {0.06f, 0}, {0.52f, 0.66f}, {-0.52f, 0.66f}}, col);
        line({-0.68f, -0.74f}, {0.68f, -0.74f}, col, lw);
        line({-0.68f, 0.74f}, {0.68f, 0.74f}, col, lw);
        poly({{-0.26f, -0.36f}, {0.26f, -0.36f}, {0, -0.08f}}, dk);
    } else if (kind == "moon") {
        Vector2 mp[38];
        int n = 0;
        for (int i = 0; i < 21; i++) { float a = PI_F * (0.32f + 1.36f * (float)i / 20.0f); mp[n++] = P(std::cos(a) * 0.7f, std::sin(a) * 0.7f); }
        for (int i = 0; i < 17; i++) { float a = PI_F * (1.52f - 1.04f * (float)i / 16.0f); mp[n++] = P(0.3f + std::cos(a) * 0.52f, -0.06f + std::sin(a) * 0.52f); }
        fill_poly(mp, n, col);
    } else if (kind == "coin") {
        circle(0, 0, 0.7f, col);
        arc(0, 0, 0.5f, 0, TAU, ui::darker(col, 0.45f), std::max(1.0f, s * 0.1f));
        line({0, -0.32f}, {0, 0.32f}, ui::darker(col, 0.45f), lw);
    } else if (kind == "diamond") {
        poly({{0, -0.76f}, {0.56f, 0}, {0, 0.76f}, {-0.56f, 0}}, col);
        line({-0.56f, 0}, {0.56f, 0}, dk, std::max(1.0f, s * 0.08f));
    } else if (kind == "scroll") {
        DrawRectangleRec({c.x - 0.52f * s, c.y - 0.66f * s, 1.04f * s, 1.32f * s}, col);
        for (int i = 0; i < 3; i++) line({-0.32f, -0.32f + (float)i * 0.3f}, {0.32f, -0.32f + (float)i * 0.3f}, dk, std::max(1.0f, s * 0.1f));
    } else if (kind == "target") {
        arc(0, 0, 0.64f, 0, TAU, col, lw);
        arc(0, 0, 0.30f, 0, TAU, col, lw);
        for (Vector2 d : {Vector2{0, -1}, Vector2{0, 1}, Vector2{-1, 0}, Vector2{1, 0}})
            line({d.x * 0.46f, d.y * 0.46f}, {d.x * 0.9f, d.y * 0.9f}, col, lw);
    } else if (kind == "cross") {
        DrawRectangleRec({c.x - 0.2f * s, c.y - 0.66f * s, 0.4f * s, 1.32f * s}, col);
        DrawRectangleRec({c.x - 0.66f * s, c.y - 0.2f * s, 1.32f * s, 0.4f * s}, col);
    } else if (kind == "split") { // one body tearing into two
        circle(-0.34f, 0.1f, 0.4f, col);
        circle(0.34f, -0.1f, 0.4f, col);
        Vector2 q[5] = {P(0.06f, -0.8f), P(-0.12f, -0.3f), P(0.1f, 0.1f), P(-0.1f, 0.5f), P(0.04f, 0.8f)};
        polyline(q, 5, dk, lw);
    } else if (kind == "rage") { // stacked arrows, ever stronger
        for (int i = 0; i < 3; i++) {
            float yy = 0.5f - (float)i * 0.48f;
            poly({{-0.6f, yy + 0.2f}, {0, yy - 0.3f}, {0.6f, yy + 0.2f}, {0.36f, yy + 0.32f}, {0, yy + 0.02f}, {-0.36f, yy + 0.32f}}, col);
        }
    } else if (kind == "crack") { // a bone breaking
        line({-0.56f, 0.56f}, {0.56f, -0.56f}, col, std::max(2.0f, s * 0.3f));
        for (Vector2 q : {Vector2{-0.62f, 0.42f}, Vector2{-0.42f, 0.66f}, Vector2{0.62f, -0.42f}, Vector2{0.42f, -0.66f}}) circle(q.x, q.y, 0.18f, col);
        Vector2 q[4] = {P(-0.22f, -0.22f), P(0.02f, 0), P(-0.06f, 0.08f), P(0.2f, 0.26f)};
        polyline(q, 4, dk, lw);
    } else if (kind == "anchor") { // a weight chained to the feet
        arc(0, -0.58f, 0.16f, 0, TAU, col, lw);
        line({0, -0.42f}, {0, 0.62f}, col, lw * 1.3f);
        line({-0.34f, -0.16f}, {0.34f, -0.16f}, col, lw);
        arc(0, 0.12f, 0.56f, PI_F * 0.15f, PI_F * 0.85f, col, lw * 1.2f);
    } else if (kind == "broken") { // a shield split down the middle
        poly({{-0.66f, -0.64f}, {-0.08f, -0.64f}, {0.06f, -0.2f}, {-0.1f, 0.2f}, {0, 0.74f}, {-0.66f, 0.04f}}, col);
        poly({{0.06f, -0.64f}, {0.66f, -0.64f}, {0.66f, 0.04f}, {0.12f, 0.66f}, {0.06f, 0.2f}, {0.2f, -0.2f}}, col);
    } else if (kind == "dagger") { // a knife in the back
        poly({{0, -0.86f}, {0.16f, -0.1f}, {-0.16f, -0.1f}}, col);
        line({-0.42f, -0.06f}, {0.42f, -0.06f}, col, lw);
        line({0, -0.06f}, {0, 0.5f}, col, lw * 1.2f);
        circle(0, 0.62f, 0.14f, col);
    } else if (kind == "horns") { // Death Wish: a horned skull
        poly({{-0.42f, -0.36f}, {-0.98f, -0.98f}, {-0.74f, -0.3f}, {-0.56f, -0.14f}}, col);
        poly({{0.42f, -0.36f}, {0.98f, -0.98f}, {0.74f, -0.3f}, {0.56f, -0.14f}}, col);
        glyph("skull", P(0, 0.12f), s * 0.82f, col);
    } else if (kind == "abyss") { // Lifeless Void: a ring around nothing, pulled inward
        circle(0, 0, 0.8f, col);
        circle(0, 0, 0.6f, dk);
        for (int i = 0; i < 3; i++) { float a0 = (float)i * TAU / 3.0f; arc(0, 0, 0.28f + 0.1f * (float)i, a0, a0 + 2.3f, col, std::max(1.0f, lw * 0.7f)); }
        circle(0, 0, 0.12f, lerp_white(col, 0.5f));
    } else circle(0, 0, 0.5f, col);
}

// ---------- the stands of the sanctuary and the loot ----------

namespace {
// port: _draw_loot, gear on the floor: a beam of light for rare loot, its name when close, and a green
// arrow when hovered (or nearby with a full bag) if the piece beats the weakest unprotected piece in the bag
bool hero_beats_worst(const Hero& h, const Gear& g) {
    if (!items::can_use(g.kind, h.cls)) return false;
    if (h.inv.empty()) return true;
    float lo = 1e30f;
    bool found = false;
    for (const Gear& q : h.inv) {
        if (q.lk || World::gear_has_gems(q)) continue;
        float sc = items::can_use(q.kind, h.cls) ? items::score(q) : -1.0f;
        if (sc < lo) { lo = sc; found = true; }
    }
    return found && items::score(g) > lo;
}
void loot(const Pen& P, const Item& it, Vector2 c) {
    const float k = P.k;
    float bob = std::sin(P.time * 3.0f + it.x * 2.0f) * 2.0f;
    int ti = it.gear.tier;
    Color col = it.gift_pid > 0 ? gc(0.55f, 0.95f, 0.75f) : rarity_color(ti);
    if (ti >= 2 || it.gift_pid > 0) { // a beam of light shows rare loot or player gifts from afar
        float bh = 30.0f + (float)std::max(ti, 2) * 12.0f;
        P.rect({c.x - 2.5f * k, c.y - bh * k, 5 * k, bh * k}, ui::alpha(col, 0.20f + 0.05f * (float)ti));
        P.rect({c.x - 1.0f * k, c.y - bh * k, 2 * k, bh * k}, ui::alpha(ui::lighter(col, 0.4f), 0.45f));
    }
    P.glow(c, 16.0f + (float)ti * 2.0f, ui::alpha(col, 0.40f));
    icon(P, {c.x - 13 * k, c.y - (15 - bob) * k}, 26, it.gear.kind, ti);
    const Hero* lh = local_hero_of(P.w, P.v.local_pid);
    Vector2 mp = GetMousePosition();
    bool hov = std::hypot(mp.x - c.x, mp.y - c.y) < 26.0f * k;
    bool close = hero_dist(P.w, it, P.v.local_pid) < 4.5f;
    if ((hov || (close && (int)lh->inv.size() >= lh->bag)) && hero_beats_worst(*lh, it.gear)) {
        float ax = c.x + 12.0f * k, ay = c.y - (14.0f - bob) * k;
        tri({ax, ay - 6.0f * k}, {ax - 5.0f * k, ay + 3.0f * k}, {ax + 5.0f * k, ay + 3.0f * k}, ui::UI_GREEN);
    }
    if (close || hov) ui::t_ol({c.x - 90 * k, c.y - 22 * k}, it.gear.name, 14 * k, col, 2 * k, 180 * k, 1);
}

// port: _draw_market and _draw_market_scroll, a pedestal with the piece floating over it and its price
void market(const Pen& P, const Item& it, Vector2 c) {
    const float k = P.k;
    const World& w = P.w;
    const Hero* lh = local_hero_of(w, P.v.local_pid);
    bool scroll = !it.mk.empty();
    bool mine = w.market_bought(it, P.v.local_pid) || (scroll && hero_knows_spell(*lh, it.mk));
    int ti = scroll ? 0 : it.gear.tier;
    Color col = scroll ? school_col(it.mk) : rarity_color(ti);
    P.shadow({c.x, c.y + 12 * k}, 11);
    P.sprite("brazier", {c.x, c.y + 4 * k}, 34, false, mine ? gc(0.5f, 0.5f, 0.55f) : gc(0.85f, 0.85f, 0.95f));
    float bob = std::sin(P.time * 2.5f + it.x * 1.7f) * 2.0f;
    if (scroll) {
        P.glow({c.x, c.y - 14 * k}, 18, ui::alpha(col, mine ? 0.18f : 0.45f));
        ui::box({c.x - 13 * k, c.y - (28 - bob) * k, 26 * k, 26 * k}, gc(0.93f, 0.85f, 0.62f, 0.9f), gc(0.45f, 0.3f, 0.12f), 3 * k, 2 * k);
        P.sprite(spell_icon_of(it.mk), {c.x, c.y - (15 - bob) * k}, 22);
    } else {
        P.glow({c.x, c.y - 14 * k}, 15.0f + (float)ti * 1.5f, ui::alpha(col, mine ? 0.18f : 0.42f));
        icon(P, {c.x - 13 * k, c.y - (28 - bob) * k}, 26, it.gear.kind, ti);
    }
    bool rich = local_gold_of(w, P.v.local_pid) >= it.v;
    std::string tag = mine ? (scroll ? "KNOWN" : "OWNED") : short_num(it.v) + "G";
    P.words({c.x - 40 * k, c.y + 26 * k}, tag, 12, mine ? ui::UI_GREEN : rich ? ui::UI_GOLD : ui::alpha(ui::UI_RED, 0.85f), 80, 1);
}

// port: _draw_sigil, a turning rune circle with the mark of the curse floating over it
void sigil(const Pen& P, const Item& it, Vector2 c) {
    const float k = P.k, t = P.time, sd = it.x;
    CurseInfo ci = curse_info(it.mk);
    if (!ci.known) return;
    Color col = curse_col(it.mk, ci.is_void);
    std::vector<Vector2> pts(33);
    if (ci.is_wish) { // port: _draw_wish, Death Wish a pit of living flesh, Lifeless Void a hole that swallows the light
        bool hell = it.mk == "deathwish";
        for (int i = 0; i < 33; i++) {
            float a = (float)i * TAU / 32.0f, wob = hell ? 1.0f + 0.06f * std::sin(a * 5.0f + t * 2.6f) : 1.0f;
            pts[(size_t)i] = add(c, std::cos(a) * 32 * wob * k, (std::sin(a) * 13 * wob + 14) * k);
        }
        P.glow(add(c, 0, 14 * k), 58 + std::sin(t * 2 + sd) * 6, hell ? ui::alpha(col, 0.28f) : gc(0, 0, 0, 0.8f));
        fill_poly(pts.data(), 32, hell ? gc(0.3f, 0.02f, 0.02f, 0.95f) : gc(0, 0, 0, 0.97f));
        polyline(pts.data(), 33, ui::alpha(col, 0.9f), 2.5f * k);
        if (hell) { // flesh that breathes, and blood that wells up
            for (int i = 0; i < 7; i++) {
                float a = (float)i * TAU / 7.0f + sd;
                Vector2 lp = add(c, std::cos(a) * 18 * k, (std::sin(a) * 6 + 14) * k);
                P.circ(lp, 4.0f + 2.0f * std::sin(t * 3 + (float)i * 1.7f), gc(0.62f, 0.08f, 0.1f, 0.9f));
                P.circ(add(lp, -k, -k), 1.6f, gc(1.0f, 0.5f, 0.45f, 0.6f));
            }
            for (int i = 0; i < 6; i++) { // embers
                float ph = std::fmod(t * 0.6f + (float)i / 6.0f + sd * 0.11f, 1.0f);
                P.circ(add(c, std::sin((float)i * 2.1f + t) * 22 * k, (10 - ph * 60) * k), 2.6f * (1 - ph) + 0.6f, gc(1.0f, 0.45f + 0.3f * ph, 0.1f, 1 - ph));
            }
        } else { // arcs spiralling in, motes falling into nothing
            for (int i = 0; i < 4; i++) {
                float a = t * 1.8f + (float)i * TAU / 4.0f;
                P.arc(add(c, 0, 14 * k), 24.0f - std::fmod(t * 6.0f + (float)i * 5.0f, 16.0f), a, a + 1.6f, ui::alpha(col, 0.7f), 2);
            }
            for (int i = 0; i < 8; i++) {
                float ph = std::fmod(t * 0.45f + (float)i / 8.0f + sd * 0.07f, 1.0f), a = (float)i * TAU / 8.0f + t * 0.6f;
                P.circ(add(c, std::cos(a) * 46 * (1 - ph) * k, (std::sin(a) * 20 * (1 - ph) + 14) * k), 2.4f * (1 - ph) + 0.5f, ui::alpha(lerp_white(col, 0.3f), 1 - ph));
            }
        }
        Vector2 gp = add(c, 0, (-20 + std::sin(t * 1.8f + sd) * 4) * k);
        P.glow(gp, 40 + std::sin(t * 3.4f + sd) * 6, ui::alpha(col, 0.55f));
        P.glow(gp, 18, gc(0, 0, 0, 0.55f));
        glyph(curse_glyph(it.mk), gp, 16 * k, lerp_white(col, 0.35f));
        P.words(add(c, -80 * k, 44 * k), short_name(ci.name), 15, lerp_white(col, 0.45f), 160, 1);
        int cnt = hell ? P.w.hell_wish : P.w.void_wish;
        if (cnt > 0) P.words(add(c, -80 * k, 60 * k), "taken " + std::to_string(cnt), 11, ui::alpha(lerp_white(col, 0.4f), 0.8f), 160, 1);
        return;
    }
    bool vd = ci.is_void;
    Color fill = vd ? gc(0.05f, 0.0f, 0.1f, 0.85f) : gc(0.35f, 0.02f, 0.02f, 0.4f);
    Color mote = vd ? gc(0.7f, 0.45f, 1.0f) : gc(1.0f, 0.45f, 0.35f);
    for (int i = 0; i < 33; i++) pts[(size_t)i] = add(c, std::cos((float)i * TAU / 32.0f) * 30 * k, (std::sin((float)i * TAU / 32.0f) * 12 + 14) * k);
    if (vd) P.glow(add(c, 0, 14 * k), 46, gc(0, 0, 0, 0.7f)); // the Void swallows the light around it
    fill_poly(pts.data(), 32, fill);
    polyline(pts.data(), 33, ui::alpha(col, 0.85f), 2 * k);
    for (int i = 0; i < 6; i++) { // a rune circle on the ground, turning, and a second one against it
        float a = t * (vd ? 0.6f : 0.9f) + (float)i * TAU / 6.0f;
        Vector2 rp = add(c, std::cos(a) * 30 * k, (std::sin(a) * 12 + 14) * k);
        Vector2 d[4] = {add(rp, 0, -4 * k), add(rp, 3 * k, 0), add(rp, 0, 4 * k), add(rp, -3 * k, 0)};
        fill_poly(d, 4, ui::alpha(mote, 0.9f));
    }
    for (int i = 0; i < 4; i++) {
        float a = -t * 1.4f + (float)i * TAU / 4.0f;
        P.arc(add(c, 0, 14 * k), 18, a, a + 0.9f, ui::alpha(lerp_white(col, 0.3f), 0.6f), 1.5f);
    }
    for (int i = 0; i < 6; i++) { // motes rising out of it (the Void ones fall in)
        float ph = std::fmod(t * 0.55f + (float)i / 6.0f + sd * 0.13f, 1.0f);
        float y = vd ? (-40.0f + ph * 52.0f) : (12.0f - ph * 52.0f), a2 = vd ? ph : 1.0f - ph;
        P.circ(add(c, std::sin((float)i * 2.3f + t * 1.3f) * 16 * (vd ? 1 - ph * 0.6f : 1.0f) * k, y * k), 2.4f * a2 + 0.6f, ui::alpha(mote, 0.9f * a2));
    }
    Vector2 gp = add(c, 0, (-16 + std::sin(t * 2.2f + sd) * 4) * k); // over the circle: a skull for the Void, the curse's mark for the Red ones
    if (vd) {
        P.glow(gp, 36 + std::sin(t * 3 + sd) * 5, ui::alpha(col, 0.5f));
        P.glow(gp, 20, gc(0, 0, 0, 0.6f));
        glyph("skull", gp, 15 * k, gc(0.88f, 0.8f, 1.0f));
        glyph(curse_glyph(it.mk), add(gp, 16 * k, 12 * k), 6 * k, lerp_white(col, 0.3f));
    } else {
        P.glow(gp, 34 + std::sin(t * 3 + sd) * 5, ui::alpha(col, 0.55f));
        glyph(curse_glyph(it.mk), gp, 14 * k, lerp_white(col, 0.4f));
    }
    P.words(add(c, -80 * k, 40 * k), short_name(ci.name), 15, lerp_white(col, 0.45f), 160, 1);
}
} // namespace

void draw_items(const Pen& P) {
    const World& w = P.w;
    const float k = P.k, t = P.time;
    for (const Item& it : w.items) {
        if (!seen(w, it.x, it.y)) continue; // items show only in sight
        if (it.owner_pid > 0 && it.owner_pid != P.v.local_pid) continue; // another hero's private drop
        if (it.owner_pid == 0 && it.gift_pid == 0 &&
            (it.k == '$' || it.k == '!' || it.k == 'C' || it.k == 'S' || it.k == 'G') &&
            w.item_taken(it, P.v.local_pid))
            continue; // already taken by this hero
        Vector2 c = P.at(it.x, it.y);
        switch (it.k) {
        case 'G': loot(P, it, c); break;
        case 'M': market(P, it, c); break;
        case 'K': sigil(P, it, c); break;
        case 'P': { // port: _draw_ghost_merchant
            float a = 0.55f + std::sin(t * 2.0f) * 0.15f;
            P.glow(c, 30, gc(0.55f, 0.85f, 1.0f, 0.35f));
            P.sprite("merchant", add(c, 0, -(6 + std::sin(t * 1.5f) * 3) * k), 40, false, gc(0.7f, 0.95f, 1.0f, a));
            std::string tx = "GHOST MERCHANT";
            Color col = gc(0.7f, 0.95f, 1.0f);
            if (w.event.has_offer) {
                uint32_t bit = 1u << ((uint32_t)(std::max(1, P.v.local_pid) - 1) & 31u);
                bool mine_sold = (w.event.offer_mask & bit) != 0 || (P.v.local_pid == 1 && w.event.offer_sold);
                if (mine_sold) tx = "Sold. Farewell...";
                else { tx = w.event.offer_gear.name + "  " + short_num(w.event.offer_price) + "G  [R]"; col = rarity_color(w.event.offer_gear.tier); }
            }
            ui::t_ol(add(c, -150 * k, -34 * k), tx, 15 * k, col, 2 * k, 300 * k, 1);
            break;
        }
        case 'Y': { // a pylon: a shrine in its colour, its name over it
            Color pc = pylon_col(it.mk);
            float pulse = 18.0f + std::sin(t * 3.5f + it.x) * 4.0f;
            P.glow(c, pulse * 1.8f, ui::alpha(pc, 0.55f));
            P.sprite("shrine", add(c, 0, -6 * k), 40, false, lerp_white(pc, 0.35f));
            P.words(add(c, -70 * k, -30 * k), pylon_name(it.mk), 12, lerp_white(pc, 0.3f), 140, 1);
            break;
        }
        case 'A': { // port: _draw_pact_altar, a dark altar
            float pulse = 16.0f + std::sin(t * 2.5f + it.x) * 5.0f;
            P.glow(c, pulse * 1.9f, gc(0.85f, 0.15f, 0.25f, 0.6f));
            P.sprite("shrine", add(c, 0, -6 * k), 40, false, gc(0.75f, 0.2f, 0.3f));
            static const char* const PN[][2] = {{"blood", "Pact of Blood"}, {"flesh", "Pact of Flesh"}, {"swarm", "Pact of the Swarm"}, {"glass", "Pact of Glass"}, {"greed", "Pact of Greed"}};
            const char* nm = "Altar";
            for (const auto& pn : PN) if (it.mk == pn[0] || (it.mk.empty() && std::string(pn[0]) == "blood")) nm = pn[1];
            P.words(add(c, -80 * k, 26 * k), nm, 15, gc(1.0f, 0.45f, 0.5f), 160, 1);
            break;
        }
        case 'J': { // port: _draw_gambler, the Gambler's golden idol
            Color gcl = gc(1.0f, 0.78f, 0.25f);
            float pulse = 15.0f + std::sin(t * 4.0f + it.x) * 4.0f;
            P.glow(c, pulse * 1.8f, ui::alpha(gcl, 0.5f));
            draw_icon(P.art, 2, items::MISC_ROW, add(c, 0, -6 * k), 36 * k, lerp_white(gcl, 0.3f));
            P.words(add(c, -80 * k, 26 * k), "The Gambler", 15, gcl, 160, 1);
            break;
        }
        case 'H': { // port: _draw_merc_post, the fighter waiting to be hired
            Color mc = gc(1.0f, 0.85f, 0.55f);
            const char* spr = it.mk == "archer" ? "A0" : it.mk == "imp" ? "m_demon" : "m_golem";
            const char* nm = it.mk == "archer" ? "Hired Archer" : it.mk == "imp" ? "Bound Imp" : "Sellsword Guard";
            P.glow(c, 26 + std::sin(t * 3 + it.x) * 3, ui::alpha(mc, 0.3f));
            P.shadow(add(c, 0, 14 * k), 12);
            P.sprite(spr, add(c, 0, -4 * k), it.mk == "archer" ? 36.0f : 44.0f, false, ui::alpha(mc, 0.85f));
            P.words(add(c, -80 * k, 26 * k), nm, 15, mc, 160, 1);
            break;
        }
        case 'T': { // port: _draw_pet_perch, the Bat Familiar on its perch
            const Hero* lh = local_hero_of(w, P.v.local_pid);
            Color pcl = gc(0.75f, 0.85f, 1.0f);
            P.line(add(c, -16 * k, 6 * k), add(c, 16 * k, 6 * k), gc(0.45f, 0.32f, 0.18f), 4);
            P.line(add(c, 0, 6 * k), add(c, 0, 20 * k), gc(0.35f, 0.24f, 0.14f), 4);
            P.shadow(add(c, 0, 20 * k), 12);
            Vector2 bp = add(c, 0, (-6 + std::sin(t * 2) * 2) * k);
            P.glow(bp, 24, ui::alpha(pcl, 0.3f));
            P.sprite("pet_bat", bp, 30.0f * (1.0f + std::sin(t * 14) * 0.05f), false, gc(1, 1, 1, lh->has_pet ? 0.45f : 1.0f));
            P.words(add(c, -80 * k, 38 * k), "Bat Familiar", 15, pcl, 160, 1);
            break;
        }
        case 'S': { // port: _draw_scroll, a spell scroll: its icon over a glow of its school
            const Hero* lh = local_hero_of(w, P.v.local_pid);
            Color col = school_col(it.mk);
            float bob = std::sin(t * 3 + it.x * 2) * 2;
            bool mine = hero_knows_spell(*lh, it.mk);
            P.rect({c.x - 2 * k, c.y - 46 * k, 4 * k, 46 * k}, ui::alpha(col, mine ? 0.12f : 0.3f));
            P.glow(add(c, 0, -4 * k), 20, ui::alpha(col, mine ? 0.25f : 0.55f));
            ui::box({c.x - 13 * k, c.y - (17 - bob) * k, 26 * k, 26 * k}, gc(0.93f, 0.85f, 0.62f, 0.9f), gc(0.45f, 0.3f, 0.12f), 3 * k, 2 * k);
            P.sprite(spell_icon_of(it.mk), add(c, 0, -(4 - bob) * k), 22, false, gc(1, 1, 1, mine ? 0.6f : 1.0f));
            if (hero_dist(w, it, P.v.local_pid) < 4.5f) {
                int si = magic_find(it.mk);
                std::string nm = std::string(si < 0 ? "Spell" : MAGIC_SPELLS[si].name) + (mine ? " (known)" : " Scroll");
                ui::t_ol(add(c, -90 * k, -24 * k), nm, 14 * k, col, 2 * k, 180 * k, 1);
            }
            break;
        }
        case 'C': { // a chest; a Mimic twitches now and then
            Vector2 cc = c;
            if (!it.mim) P.circ(c, 12 + std::sin(t * 5) * 2, gc(1.0f, 0.85f, 0.2f, 0.18f));
            else if (std::fmod(t + it.x, 4.0f) < 0.25f) cc.x += 2 * k;
            draw_icon(P.art, 2, items::MISC_ROW, add(cc, 1 * k, -2 * k), 32 * k, WHITE);
            break;
        }
        case 'B': { // the shrine of a secret vault
            float pulse = 16.0f + std::sin(t * 3) * 3;
            P.glow(c, pulse * 1.6f, gc(0.85f, 0.65f, 1.0f, 0.5f));
            P.sprite("bless", add(c, 0, -4 * k), 34);
            break;
        }
        default: // a potion or gold (player gold gifts glow softly in mint)
            if (it.gift_pid > 0) P.glow(c, 16.0f, gc(0.55f, 0.95f, 0.75f, 0.45f));
            draw_icon(P.art, it.k == '!' ? 0 : 1, items::MISC_ROW, c, 28 * k, WHITE);
            break;
        }
    }
}
