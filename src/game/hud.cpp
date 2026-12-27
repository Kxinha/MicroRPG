// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later

#include "ui.h"
#include "hud.h"
#include "hud_fx.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include "menus.h"
#include "rlgl.h"

namespace {
// port: main.gd UI colors
const Color UI_LINE{82, 69, 51, 255}, UI_TEXT{242, 237, 224, 255}, UI_DIM{173, 163, 145, 255};
const Color UI_GOLD{255, 209, 82, 255}, UI_GREEN{102, 235, 140, 255}, UI_RED{255, 102, 107, 255};
const Color UI_BLUE{102, 199, 255, 255}, UI_VIOLET{199, 140, 255, 255}, AUG_COL{199, 140, 255, 255};
const Color BRASS{184, 140, 66, 255}, DULL{87, 74, 56, 255};
constexpr float SLOT = 38, STEP = 42, BS = 34, PI_F = 3.14159265f, TAU_F = 6.2831853f;
constexpr float LOG_T = 5.0f; // seconds a log line stays on screen

Color rgba(float r, float g, float b, float a = 1) {
    return {(unsigned char)std::clamp(r * 255, 0.0f, 255.0f), (unsigned char)std::clamp(g * 255, 0.0f, 255.0f),
            (unsigned char)std::clamp(b * 255, 0.0f, 255.0f), (unsigned char)std::clamp(a * 255, 0.0f, 255.0f)};
}
Color alpha(Color c, float a) { c.a = (unsigned char)std::clamp(a * 255, 0.0f, 255.0f); return c; }
Color mix(Color a, Color b, float k) {
    k = std::clamp(k, 0.0f, 1.0f);
    return {(unsigned char)(a.r + (b.r - a.r) * k), (unsigned char)(a.g + (b.g - a.g) * k),
            (unsigned char)(a.b + (b.b - a.b) * k), (unsigned char)(a.a + (b.a - a.a) * k)};
}
Color lighter(Color c, float k) { return mix(c, Color{255, 255, 255, c.a}, k); }
Color darker(Color c, float k) { return mix(c, Color{0, 0, 0, c.a}, k); }

bool hovered(Rectangle r) { return CheckCollisionPointRec(GetMousePosition(), r); }
Rectangle grow(Rectangle r, float g) { return {r.x - g, r.y - g, r.width + 2 * g, r.height + 2 * g}; }
Vector2 mid(Rectangle r) { return {r.x + r.width / 2, r.y + r.height / 2}; }

// Godot draw_string: p is the baseline, w the box for align 1 (center) and 2 (right)
void txt(Vector2 p, const std::string& s, int size, Color col, float w = -1, int al = 0, bool outline = false) {
    if (outline) ui::to(p, s, size, col, w, al);
    else ui::t(p, s, size, col, w, al);
}
void to(Vector2 p, const std::string& s, int size, Color col, float w = -1, int al = 0) { txt(p, s, size, col, w, al, true); }

// port: main.gd _box (rounded fill, then the line; crisp 2-tri rects in Low/software mode to cut ~3k HUD triangles)
void box(Rectangle r, Color bg, Color line = {0, 0, 0, 0}, float rad = 6, float bw = 1) {
    if (ui::low_gfx()) {
        if (bg.a) DrawRectangleRec(r, bg);
        if (line.a) DrawRectangleLinesEx(r, bw, line);
        return;
    }
    float k = std::min(1.0f, rad * 2 / std::max(1.0f, std::min(r.width, r.height)));
    if (bg.a) DrawRectangleRounded(r, k, 4, bg);
    if (line.a) DrawRectangleRoundedLinesEx(r, k, 4, bw, line);
}
void grad(Rectangle r, Color top, Color bottom) { DrawRectangleGradientV((int)r.x, (int)r.y, (int)r.width, (int)r.height, top, bottom); }
void glow(Vector2 c, float rad, Color col) { ui::glow(c, rad, col); }
void arc(Vector2 c, float r, float a0, float a1, Color col, float wd) {
    DrawRing(c, r - wd / 2, r + wd / 2, a0 * 180 / PI_F, a1 * 180 / PI_F, ui::low_gfx() ? 16 : 24, col);
}

// filled fan with consistent CCW winding on y-down screen: avoids forcing OpenGL batch flushes every frame
void fan(Vector2 c, const std::vector<Vector2>& pts, const std::vector<Color>& cols, Color cc) {
    rlBegin(RL_TRIANGLES);
    for (size_t i = 0; i + 1 < pts.size(); i++) {
        Vector2 a = pts[i], b = pts[i + 1];
        Color ca = cols[i], cb = cols[i + 1];
        if ((a.x - c.x) * (b.y - c.y) - (a.y - c.y) * (b.x - c.x) > 0) {
            std::swap(a, b);
            std::swap(ca, cb);
        }
        rlColor4ub(cc.r, cc.g, cc.b, cc.a); rlVertex2f(c.x, c.y);
        rlColor4ub(ca.r, ca.g, ca.b, ca.a); rlVertex2f(a.x, a.y);
        rlColor4ub(cb.r, cb.g, cb.b, cb.a); rlVertex2f(b.x, b.y);
    }
    rlEnd();
}

// ---------- globes ----------
// port: hud.gd globe_pts + _globe. Liquid with a waving top, a brass rim, the numbers inside.
void globe(Vector2 c, float rad, float ratio, Color col, const std::string& big, const std::string& small, float seed_n, float t) {
    ratio = std::clamp(ratio, 0.0f, 1.0f);
    if (ui::low_gfx()) {
        // Lean globe geometry in Low/software: 2-tri dot_tex circles + 16-seg fan (cuts ~250 triangles per globe)
        ui::circ({c.x, c.y + 3}, rad + 7, rgba(0, 0, 0, 0.55f));
        ui::circ(c, rad + 6, rgba(0.16f, 0.12f, 0.08f));
        ui::circ(c, rad + 1, rgba(0.03f, 0.02f, 0.03f));
    } else {
        DrawCircleV({c.x, c.y + 3}, rad + 7, rgba(0, 0, 0, 0.55f));
        DrawCircleV(c, rad + 6, rgba(0.16f, 0.12f, 0.08f));
        DrawCircleV(c, rad + 1, rgba(0.03f, 0.02f, 0.03f));
    }
    auto shade_at = [&](float y) { return mix(lighter(col, 0.22f), darker(col, 0.6f), std::clamp((y + rad) / (2 * rad), 0.0f, 1.0f)); };
    std::vector<Vector2> pts; std::vector<Color> cols;
    const int full_seg = ui::low_gfx() ? 18 : 36;
    if (ratio >= 0.985f) {
        for (int k = 0; k <= full_seg; k++) {
            float a = (float)k * TAU_F / (float)full_seg;
            Vector2 v{std::cos(a) * rad, std::sin(a) * rad};
            pts.push_back({c.x + v.x, c.y + v.y}); cols.push_back(shade_at(v.y));
        }
        fan(c, pts, cols, shade_at(0));
    } else if (ratio > 0.005f) {
        float top = rad * (1 - 2 * ratio);
        float half = std::sqrt(std::max(0.0f, rad * rad - top * top));
        for (int k = 0; k < 9; k++) { // the surface waves a little
            float x = -half + 2 * half * (float)k / 8;
            float y = top + ((k > 0 && k < 8 && ratio < 0.99f) ? std::sin(t * 2.6f + seed_n + (float)k * 0.9f) * 1.8f : 0.0f);
            if (k > 0 && k < 8) y = std::min(y, std::sqrt(std::max(0.0f, rad * rad - x * x)) - 0.75f);
            pts.push_back({x, y});
        }
        float a0 = std::atan2(top, half), a1 = PI_F - a0;
        const int arc_seg = ui::low_gfx() ? 14 : 24;
        for (int k = 1; k < arc_seg; k++) {
            float a = a0 + (a1 - a0) * (float)k / (float)arc_seg;
            pts.push_back({std::cos(a) * rad, std::sin(a) * rad});
        }
        pts.push_back(pts[0]); // close the outline
        float cy = 0; // fan from a point inside the liquid
        for (auto& p : pts) cy += p.y;
        cy /= (float)pts.size();
        for (auto& p : pts) { cols.push_back(shade_at(p.y)); p = {p.x + c.x, p.y + c.y}; }
        if (half > 1) fan({c.x, c.y + cy}, pts, cols, shade_at(cy));
    }
    if (!ui::low_gfx()) glow({c.x - rad * 0.3f, c.y - rad * 0.38f}, rad * 0.55f, rgba(1, 1, 1, 0.22f));
    arc(c, rad + 1, 0, TAU_F, rgba(0, 0, 0, 0.8f), 2);
    arc(c, rad + 4, 0, TAU_F, rgba(0.72f, 0.55f, 0.26f), 3);
    if (!ui::low_gfx()) arc(c, rad + 5.5f, PI_F * 1.05f, PI_F * 1.6f, rgba(1, 0.9f, 0.6f, 0.7f), 1.5f);
    to({c.x - rad, c.y + 4}, big, 16, WHITE, rad * 2, 1);
    to({c.x - rad, c.y + 20}, small, 10, rgba(1, 1, 1, 0.75f), rad * 2, 1);
}

// ---------- one slot ----------
Vector2 edge(Vector2 c, float half, float a) {
    Vector2 v{std::cos(a), std::sin(a)};
    float k = half / std::max(std::fabs(v.x), std::fabs(v.y));
    return {c.x + v.x * k, c.y + v.y * k};
}
// port: hud.gd _pie, the dark sweep of a cooldown clipped to the square (ratio 1 = all of it)
void pie(Vector2 c, float half, float ratio, Color col = {0, 0, 0, 173}) {
    if (ratio <= 0.01f) return;
    if (ratio >= 0.99f) { DrawRectangleRec({c.x - half, c.y - half, half * 2, half * 2}, col); return; }
    std::vector<Vector2> pts; std::vector<Color> cols;
    float span = TAU_F * ratio;
    for (int k = 0; (float)k * TAU_F / 32 < span - 0.01f; k++) pts.push_back(edge(c, half, -PI_F * 0.5f - (float)k * TAU_F / 32));
    pts.push_back(edge(c, half, -PI_F * 0.5f - span));
    cols.assign(pts.size(), col);
    fan(c, pts, cols, col);
}

struct Ctx { const World& w; const Art& art; const Settings& cfg; Hud& hud; int local_pid; };

const PartyHero* local_party_hero(const World& w, int pid) {
    if (pid <= 1) return nullptr;
    for (const PartyHero& ph : w.party) if (ph.pid == pid) return &ph;
    return nullptr;
}

void tip(Hud& h, Vector2 at, const std::string& title, std::vector<TipLine> lines, Color col, bool below = false) {
    hud_tip(h, at, title, std::move(lines), col, below);
}

// port: hud.gd _slot. Returns true when the mouse is over it; a release there sets the click.
bool slot(Ctx& x, Rectangle r, const char* icon, const std::string& key, float left, float full, bool ok, int act,
          Color accent, const std::string& note = "", bool known = true) {
    bool ready = known && ok && left <= 0;
    bool hov = hovered(r);
    if (hov) { x.hud.over = true; if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) x.hud.click = act; }
    box(grow(r, 1.5f), rgba(0, 0, 0, 0.72f), {0, 0, 0, 0}, 6);
    grad(r, rgba(0.17f, 0.15f, 0.18f), rgba(0.05f, 0.05f, 0.07f));
    draw_actor(x.art, icon, mid(r), r.width - 6, known ? (ok ? WHITE : rgba(0.45f, 0.5f, 0.8f)) : rgba(0.16f, 0.16f, 0.19f));
    if (known && left > 0) {
        pie(mid(r), r.width * 0.5f, left / std::max(0.01f, full));
        char b[16];
        if (left < 3) std::snprintf(b, sizeof b, "%.1f", (double)left);
        else std::snprintf(b, sizeof b, "%d", (int)std::ceil(left));
        to({r.x, mid(r).y + 5.5f}, b, 15, rgba(1, 0.95f, 0.7f), r.width, 1);
    }
    box(r, {0, 0, 0, 0}, hov ? rgba(1, 1, 1, 0.9f) : (ready ? accent : DULL), 4, 2);
    if (ready) DrawRectangleRec({r.x + 3, r.y + 2, r.width - 6, 1}, rgba(1, 1, 1, 0.25f));
    if (!note.empty()) to({r.x, r.y + 11}, note, 10, ok ? UI_TEXT : UI_RED, r.width - 3, 2);
    if (!key.empty()) {
        // compact key cap tucked at the bottom edge of the slot
        float kw = std::max(16.0f, 8.0f + (float)key.size() * 6.0f);
        Rectangle kr{mid(r).x - kw / 2, r.y + r.height - 9.0f, kw, 13.0f};
        box(kr, rgba(0.06f, 0.05f, 0.06f), ready ? accent : DULL, 3.5f);
        txt({kr.x, kr.y + 10.5f}, key, 9, known ? UI_GOLD : UI_DIM, kw, 1);
    }
    return hov;
}

bool empty_slot(Ctx& x, Rectangle r, const std::string& key = "") {
    bool hov = hovered(r);
    if (hov) x.hud.over = true;
    box(grow(r, 1.0f), rgba(0, 0, 0, 0.55f), {0, 0, 0, 0}, 5);
    grad(r, rgba(0.08f, 0.07f, 0.09f, 0.9f), rgba(0.03f, 0.03f, 0.04f, 0.95f));
    box(r, {0, 0, 0, 0}, hov ? rgba(0.55f, 0.45f, 0.30f, 0.75f) : rgba(0.28f, 0.23f, 0.17f, 0.65f), 4, 1.5f);
    if (!key.empty()) {
        float kw = std::max(16.0f, 8.0f + (float)key.size() * 6.0f);
        Rectangle kr{mid(r).x - kw / 2, r.y + r.height - 9.0f, kw, 13.0f};
        box(kr, rgba(0.05f, 0.04f, 0.05f, 0.85f), rgba(0.28f, 0.23f, 0.17f, 0.65f), 3.5f);
        txt({kr.x, kr.y + 10.5f}, key, 9, rgba(0.55f, 0.50f, 0.42f, 0.7f), kw, 1);
    }
    return hov;
}

} // namespace

// the ability texts and looks, shared with the T screen (hud.h)
const char* skill_text(const std::string& c) { // port: hud.gd SKILL_TEXT
    if (c == "Warrior") return "Spin and cut everyone around, then taunt them to you";
    if (c == "Rogue") return "Dash through the shadows with a deadly stab that poisons";
    if (c == "Mage") return "Arcane bolts fly in every direction, one more per rank";
    if (c == "Paladin") return "Heal yourself and your friends, take no damage for a moment";
    if (c == "Ranger") return "Three arrows at once, five from rank 5";
    if (c == "Shaman") return "A totem that shoots, heals friends and makes them hit 15% harder";
    if (c == "Summoner") return "Raise a skeleton that fights until it is slain, 6 at most";
    return "Heal every friend nearby, now and for 4 more seconds";
}
const char* ult_text(const std::string& c) { // port: hud.gd ULT_TEXT
    if (c == "Warrior") return "Split the earth and crush everyone near";
    if (c == "Rogue") return "Strike the 10 closest enemies, even behind walls, and poison all around";
    if (c == "Mage") return "Meteors fall on the 8 closest enemies and leave burning ground";
    if (c == "Paladin") return "Raise the fallen, heal 60% and shield the whole party";
    if (c == "Ranger") return "Arrows fly in every direction, then rain around you for 6 s";
    if (c == "Shaman") return "Four spirit totems rise around you";
    if (c == "Summoner") return "Six more skeletons rise and fight until slain, nothing else is lost";
    return "Raise the fallen, heal everyone fully, Rage and Renew for all";
}
std::string icon_of(const std::string& cls, int i) {
    if (i == 0) return "sp_e_" + cls;
    if (i == 6) return "sp_f_" + cls;
    return spell_icon(cls, i - 1);
}
namespace {
float wait_of(const World& w, int i) { return i == 0 ? w.skill_wait() : w.spell_wait(i - 1); }
float cost_of(const World& w, int i) { return i == 6 ? 0.0f : i == 0 ? w.skill_cost() : w.spell_cost(i - 1); }

} // namespace

// port: hud.gd aug_text, "Fierce x2, Quick"
std::string aug_text(const World& w, int i) {
    std::string out;
    for (int k = 0; k < AUG_N; k++) {
        int n = w.aug_n(i, k);
        if (n <= 0) continue;
        if (!out.empty()) out += ", ";
        out += AUGS[k].name;
        if (n > 1) out += " x" + std::to_string(n);
    }
    return out;
}
// port: hud.gd rank_text
std::string rank_text(int up) {
    if (up <= 0) return "+0% power";
    char b[128];
    std::snprintf(b, sizeof b, "+%d%% power, +%d%% area, +%d%% time, %d%% less wait, %d%% less cost",
                  (int)std::lround((ab_pow_of(up) - 1) * 100), (int)std::lround((ab_area_of(up) - 1) * 100),
                  (int)std::lround((ab_time_of(up) - 1) * 100), (int)std::lround((1 - ab_wait_of(up)) * 100),
                  (int)std::lround((1 - ab_cost_of(up)) * 100));
    return b;
}

namespace {

// port: hud.gd _ability_tip
void ability_tip(Ctx& x, int i, Rectangle r) {
    const World& w = x.w;
    const std::string& cls = w.hero.cls;
    int up = w.ab_up(i);
    std::vector<TipLine> lines;
    lines.push_back({std::string(i == 0 ? skill_text(cls) : i == 6 ? ult_text(cls) : spell_text(cls, i - 1)) + ".", UI_TEXT});
    char b[160];
    if (!w.ab_known(i)) {
        std::snprintf(b, sizeof b, "Learned at level %d", spell_level(i - 1));
        lines.push_back({b, UI_RED});
    } else {
        if (i == 6) lines.push_back({"Charges as you hit and kill", UI_DIM});
        else {
            std::snprintf(b, sizeof b, "%d %s, every %.1f s", (int)std::ceil(cost_of(w, i)), w.uses_fury() ? "fury" : "mana", (double)wait_of(w, i));
            lines.push_back({b, UI_DIM});
        }
        std::snprintf(b, sizeof b, "Rank %d of 10   ", up + 1);
        lines.push_back({b + rank_text(up), UI_GOLD});
        if (w.aug_count(i) > 0) lines.push_back({"Empowers: " + aug_text(w, i), AUG_COL});
        if (w.aug_pending(i) > 0) lines.push_back({"EMPOWER READY: pick one in the T screen", AUG_COL});
        else if (up < AB_MAX) lines.push_back({"Ranks 4, 7 and 10 each let you pick an Empower", UI_DIM});
        if (w.ab_can(i)) lines.push_back({"Click + or press Ctrl+" + x.cfg.key_name(BAR_ACTS[i]) + " to raise it", UI_GREEN});
    }
    tip(x.hud, {mid(r).x, r.y - 12}, w.ab_name(i), lines, class_color(cls));
}

// ---------- the bar (WoW-style 2-row action bar) ----------
void bar_row(Ctx& x, int sw, int sh) {
    const World& w = x.w;
    const Hero& h = w.hero;
    const PartyHero* me = local_party_hero(w, x.local_pid);
    const std::string& cls = me ? me->cls : h.cls;
    bool fury = me ? (cls == "Warrior" || cls == "Rogue" || cls == "Ranger") : w.uses_fury();
    float tm = w.time_s;
    const float main_w = STEP * 7.0f - 4.0f;
    const float div_gap = 12.0f;
    const float util_w = STEP * 2.0f - 4.0f;
    const float total = main_w + div_gap + util_w;
    float bx = std::round((float)sw * 0.5f - total * 0.5f);
    float y1 = (float)sh - 95.0f; // top row (secondary / staff spells + stamina)
    float y2 = (float)sh - 50.0f; // bottom row (primary abilities + dash & potion)
    Vector2 gl{bx - 56.0f, (float)sh - 54.0f}, gr{bx + total + 56.0f, (float)sh - 54.0f};
    // the plate behind both rows, framed cleanly between the two globes
    Rectangle plate{bx - 42.0f, (float)sh - 102.0f, total + 84.0f, 102.0f};
    grad(plate, rgba(0.13f, 0.11f, 0.12f, 0.96f), rgba(0.04f, 0.035f, 0.045f, 0.98f));
    DrawRectangleRec({plate.x, plate.y, plate.width, 2.0f}, BRASS);
    DrawRectangleRec({plate.x, plate.y + 2.0f, plate.width, 1.0f}, rgba(0, 0, 0, 0.8f));
    // subtle vertical brass divider between the 7x2 ability grid and the right utility column
    float div_x = bx + main_w + div_gap * 0.5f;
    DrawRectangleRec({div_x, (float)sh - 96.0f, 1.0f, 86.0f}, rgba(0.72f, 0.55f, 0.26f, 0.35f));
    // XP along the bottom
    Rectangle xr{bx, (float)sh - 6.0f, total, 4.0f};
    float xk = (float)h.xp / (float)std::max(1, w.xp_for_next(h.lv));
    DrawRectangleRec(xr, rgba(0, 0, 0, 0.7f));
    DrawRectangleRec({xr.x, xr.y, xr.width * std::clamp(xk, 0.0f, 1.0f), xr.height}, rgba(0.62f, 0.42f, 0.95f));
    for (int k = 1; k < 10; k++) DrawRectangleRec({bx + total * (float)k / 10.0f, xr.y, 1.0f, xr.height}, rgba(0, 0, 0, 0.7f));
    if (hovered(grow(xr, 3))) {
        char b[64];
        std::snprintf(b, sizeof b, "%s of %s XP", short_num(h.xp).c_str(), short_num(w.xp_for_next(h.lv)).c_str());
        tip(x.hud, {(float)sw * 0.5f, (float)sh - 108.0f}, "Level " + std::to_string(h.lv), {{b, UI_TEXT}}, UI_VIOLET);
    }

    // Row 1 (top): secondary action bar (staff extra spells 6, 7, 8 + recessed WoW sockets)
    auto sps = magic_staff_spells(h.gear[WEAPON]);
    for (int k = 0; k < 7; k++) {
        Rectangle sr{bx + (float)k * STEP, y1, SLOT, SLOT};
        if (k < 3 && sps.size() == 3) {
            int sidx = magic_find(sps[(size_t)k]);
            if (sidx >= 0) {
                const SchoolSpellDef& sp = MAGIC_SPELLS[sidx];
                const SchoolDef& sc = MAGIC_SCHOOLS[sp.school];
                Color scol{sc.r, sc.g, sc.b, 255};
                float cost = w.school_spell_cost(sp.id);
                float left = w.school_spell_cd(sp.id);
                if (slot(x, sr, sp.icon, std::to_string(6 + k), left, w.school_spell_wait(sp.id), h.mp >= cost, HUD_STAFF + k, scol, std::to_string((int)std::ceil(cost)), true)) {
                    char b[64];
                    std::snprintf(b, sizeof b, "Staff (+20%%)  %s, %d %s, %.1fs", sc.name, (int)std::ceil(cost), fury ? "fury" : "mana", (double)w.school_spell_wait(sp.id));
                    tip(x.hud, {mid(sr).x, sr.y - 12.0f}, sp.name, {{sp.words, UI_TEXT}, {b, UI_DIM}}, scol);
                }
                continue;
            }
        }
        if (k < 3) {
            if (empty_slot(x, sr, std::to_string(6 + k))) {
                tip(x.hud, {mid(sr).x, sr.y - 12.0f}, "Staff Spell " + std::to_string(6 + k),
                    {{"Equip a Staff, Wand or Scepter to unlock 3 extra spells.", UI_DIM}}, UI_GOLD);
            }
        } else {
            empty_slot(x, sr);
        }
    }

    // Row 2 (bottom): primary abilities (E, 1..5, F)
    int free = w.ab_points();
    for (int i = 0; i < 7; i++) {
        Rectangle r{bx + (float)i * STEP, y2, SLOT, SLOT};
        bool known = w.ab_known(i);
        int up = w.ab_up(i);
        Color accent = fury ? rgba(1, 0.5f, 0.2f) : rgba(0.45f, 0.62f, 1);
        std::string icon = icon_of(cls, i);
        if (i == 6) {
            float ur = std::clamp((float)h.ult / 100.0f, 0.0f, 1.0f);
            if (ur >= 1) {
                glow(mid(r), 36 + std::sin(tm * 6) * 4, rgba(1, 0.75f, 0.2f, 0.75f));
                arc(mid(r), 27, tm * 2, tm * 2 + TAU_F * 0.75f, rgba(1, 0.85f, 0.4f, 0.8f), 2);
            }
            bool hov = slot(x, r, icon.c_str(), x.cfg.key_name(BAR_ACTS[i]), 0, 1, true, HUD_CAST + i, ur >= 1 ? UI_GOLD : DULL);
            if (ur < 1) {
                pie(mid(r), SLOT * 0.5f - 2, 1 - ur);
                to({r.x, mid(r).y + 4.5f}, std::to_string((int)(ur * 100)) + "%", 12, UI_TEXT, SLOT, 1);
            }
            if (hov) ability_tip(x, i, r);
        } else {
            const std::string& sid = (i >= 1 && i <= 5) ? h.sl[(size_t)(i - 1)] : std::string();
            int sidx = (!sid.empty() && sid != "-") ? magic_find(sid) : -1;
            if (sid == "-") {
                slot(x, r, icon.c_str(), x.cfg.key_name(BAR_ACTS[i]), 0, 1, false, HUD_NONE, DULL, "", false);
            } else if (sidx >= 0) {
                const SchoolSpellDef& sp = MAGIC_SPELLS[sidx];
                const SchoolDef& sc = MAGIC_SCHOOLS[sp.school];
                Color scol{sc.r, sc.g, sc.b, 255};
                float cost = w.school_spell_cost(sp.id);
                float left = w.school_spell_cd(sp.id);
                std::string note = std::to_string((int)std::ceil(cost));
                if (slot(x, r, sp.icon, x.cfg.key_name(BAR_ACTS[i]), left, w.school_spell_wait(sp.id), h.mp >= cost, HUD_CAST + i, scol, note, true)) {
                    char b[64];
                    std::snprintf(b, sizeof b, "%s school, %d %s, every %.1f s", sc.name, (int)std::ceil(cost), fury ? "fury" : "mana", (double)w.school_spell_wait(sp.id));
                    tip(x.hud, {mid(r).x, r.y - 12.0f}, sp.name, {{sp.words, UI_TEXT}, {b, UI_DIM}}, scol);
                }
            } else {
                float cost = cost_of(w, i);
                bool ok = h.mp >= cost;
                float left = i == 0 ? h.skill_cd : h.sp_cd[(size_t)(i - 1)];
                std::string note = known ? std::to_string((int)std::ceil(cost)) : "";
                if (slot(x, r, icon.c_str(), x.cfg.key_name(BAR_ACTS[i]), left, wait_of(w, i), ok, HUD_CAST + i, accent, note, known)) ability_tip(x, i, r);
                if (!known) {
                    to({r.x, mid(r).y - 1.0f}, "LV", 8, UI_DIM, SLOT, 1);
                    to({r.x, mid(r).y + 11.0f}, std::to_string(spell_level(i - 1)), 12, UI_DIM, SLOT, 1);
                }
            }
        }
        // rank pips on the left edge
        for (int k = 0; k < up; k++) DrawRectangleRec({r.x + 2, r.y + SLOT - 11 - (float)k * 3, 4, 2}, UI_GOLD);
        if (known && w.aug_pending(i) > 0) { // an Empower waits: a violet star on the corner
            Vector2 sc{r.x + SLOT - 7, r.y + 7};
            glow(sc, 11 + std::sin(tm * 6) * 2.5f, alpha(AUG_COL, 0.7f));
            std::vector<Vector2> pts; std::vector<Color> cols;
            for (int k = 0; k <= 10; k++) {
                float a = -PI_F * 0.5f + (float)k * PI_F / 5, rr = k % 2 == 0 ? 5.5f : 2.5f;
                pts.push_back({sc.x + std::cos(a) * rr, sc.y + std::sin(a) * rr});
            }
            cols.assign(pts.size(), AUG_COL);
            fan(sc, pts, cols, AUG_COL);
        }
        if (free > 0 && w.ab_can(i)) { // compact + badge tucked on top-left corner (never collides with top row)
            Rectangle pr{r.x - 2.0f, r.y - 2.0f, 14.0f, 14.0f};
            bool ph = hovered(pr);
            if (ph) { x.hud.over = true; if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) x.hud.click = HUD_RANK + i; }
            box(pr, ph ? rgba(0.95f, 0.7f, 0.2f) : rgba(0.58f, 0.40f, 0.06f), rgba(1, 0.88f, 0.45f), 3.5f, 1.5f);
            Vector2 pc = mid(pr);
            DrawRectangleRec({pc.x - 3.5f, pc.y - 1.0f, 7.0f, 2.0f}, WHITE);
            DrawRectangleRec({pc.x - 1.0f, pc.y - 3.5f, 2.0f, 7.0f}, WHITE);
            if (ph) ability_tip(x, i, r);
        }
    }

    // Right utility block: top = framed Stamina gauge, bottom = Dash & Potion
    float dx = bx + main_w + div_gap;
    bool can_dash = h.sta >= DASH_COST;
    Color dcol = rgba(0.5f, 0.85f, 1), scol = rgba(0.55f, 0.95f, 0.4f);
    std::string dk = x.cfg.key_name(ACT_DASH), rk = x.cfg.key_name(ACT_RUN), pk = x.cfg.key_name(ACT_POTION);
    Color sc2 = h.winded ? rgba(0.9f, 0.35f, 0.25f) : (can_dash ? scol : darker(scol, 0.45f));
    Rectangle sbox{dx, y1, util_w, SLOT};
    box(grow(sbox, 1.0f), rgba(0, 0, 0, 0.55f), {0, 0, 0, 0}, 5);
    grad(sbox, rgba(0.11f, 0.10f, 0.12f, 0.95f), rgba(0.04f, 0.04f, 0.05f, 0.96f));
    box(sbox, {0, 0, 0, 0}, hovered(sbox) ? rgba(0.85f, 0.75f, 0.5f, 0.8f) : DULL, 4, 1.5f);
    txt({sbox.x + 5.0f, sbox.y + 13.0f}, "STA", 9, UI_DIM);
    txt({sbox.x, sbox.y + 13.0f}, std::to_string((int)h.sta) + "/" + std::to_string((int)STA_MAX), 9, sc2, sbox.width - 5.0f, 2);
    Rectangle sr{sbox.x + 5.0f, sbox.y + 20.0f, sbox.width - 10.0f, 10.0f};
    float sf = std::clamp(h.sta / STA_MAX, 0.0f, 1.0f);
    DrawRectangleRec(sr, rgba(0, 0, 0, 0.75f));
    DrawRectangleRec({sr.x + 1.0f, sr.y + 1.0f, (sr.width - 2.0f) * sf, sr.height - 2.0f}, sc2);
    DrawRectangleRec({sr.x + 1.0f + (sr.width - 2.0f) * DASH_COST / STA_MAX, sr.y, 1.0f, sr.height}, rgba(0, 0, 0, 0.85f));
    if (hovered(sbox)) {
        x.hud.over = true;
        char t[48], b[128];
        std::snprintf(t, sizeof t, "Stamina %d / %d", (int)h.sta, (int)STA_MAX);
        std::snprintf(b, sizeof b, "Dash (2x move) costs %d. Holding %s runs 30%% faster and drains it.", (int)DASH_COST, rk.c_str());
        tip(x.hud, {mid(sbox).x, sbox.y - 12.0f}, t, {{b, UI_TEXT}, {"Attacks never use it. It refills a moment after you stop.", UI_DIM}}, scol);
    }

    if (slot(x, {dx, y2, SLOT, SLOT}, "sp_dash", dk, h.dash_cd, w.dash_cd_full(), can_dash, HUD_DASH, dcol)) {
        char b[160];
        if (x.cfg.key_of(ACT_DASH) == KEY_NULL)
            std::snprintf(b, sizeof b, "Double-tap move (WW/AA/SS/DD). Costs %d stamina. Hold %s to run.", (int)DASH_COST, rk.c_str());
        else
            std::snprintf(b, sizeof b, "Double-tap move or press %s. Costs %d stamina. Hold %s to run.", dk.c_str(), (int)DASH_COST, rk.c_str());
        tip(x.hud, {dx + SLOT * 0.5f, y2 - 12.0f}, "Dash", {{"A quick step that nothing can hurt. It also crosses lava.", UI_TEXT}, {b, scol}}, dcol);
    }
    int pot_n = me ? me->pot : h.pot;
    if (slot(x, {dx + STEP, y2, SLOT, SLOT}, "sp_i_potion", pk, 0, 1, pot_n > 0, HUD_POTION, rgba(0.95f, 0.35f, 0.4f), "x" + std::to_string(pot_n))) {
        char b[96];
        std::snprintf(b, sizeof b, "Heals 30%% of your life and cures poison. You have %d.", pot_n);
        tip(x.hud, {dx + STEP + SLOT * 0.5f, y2 - 12.0f}, "Potion", {{b, UI_TEXT}}, UI_RED);
    }
    // globes
    int cur_hp = me ? me->hp : h.hp;
    int max_hp = std::max(1, me ? me->max_hp : h.max_hp);
    float hr = (float)cur_hp / (float)max_hp;
    if (hr <= 0.3f) glow(gl, 78, rgba(1, 0.1f, 0.1f, 0.35f + std::sin(tm * 8) * 0.2f));
    globe(gl, 42, hr, (!me && h.poison_t > 0) ? rgba(0.35f, 0.65f, 0.15f) : rgba(0.82f, 0.10f, 0.12f), short_num(cur_hp), "of " + short_num(max_hp), 0, tm);
    if (h.bone > 0) arc(gl, 48, -PI_F * 0.5f, -PI_F * 0.5f + TAU_F * std::clamp((float)h.bone / (float)std::max(1, h.max_hp), 0.0f, 1.0f), rgba(0.9f, 0.95f, 1), 4);
    float mpmax = fury ? 100.0f : std::max(1.0f, h.max_mp);
    float mr = h.mp / mpmax;
    if (fury) {
        if (w.fury_full()) glow(gr, 76 + std::sin(tm * 10) * 5, rgba(1, 0.4f, 0.05f, 0.6f));
        globe(gr, 42, mr, mix(rgba(0.8f, 0.25f, 0.05f), rgba(1, 0.6f, 0.1f), mr), std::to_string((int)h.mp), "FURY", 2, tm);
    } else {
        globe(gr, 42, mr, rgba(0.14f, 0.32f, 0.92f), short_num((int)h.mp), "of " + short_num((int)h.max_mp), 2, tm);
    }
}

// ---------- buffs ----------
struct BuffDef { float Hero::*t; const char* icon; const char* name; const char* text; bool good; bool aura; };
// port: hud.gd BUFFS. Bleed, Burn, Broken, Dazed and Wither come with the elite attacks (not ported yet).
const BuffDef BUFFS[] = {
    {&Hero::rage_t, "sp_b_rage", "Rage", "You hit 30% harder", true, false},
    {&Hero::haste_t, "sp_b_haste", "Haste", "You attack 25% faster and walk 10% faster", true, false},
    {&Hero::spirit_t, "totem", "Spirits", "A Spirit Totem makes you hit 15% harder", true, false},
    {&Hero::ward_t, "sp_b_ward", "Ward", "You take 20% less damage", true, false},
    {&Hero::guard_t, "sp_last_stand", "Guard", "You take half damage", true, false},
    {&Hero::angel_t, "sp_guardian_angel", "Angel", "A deadly blow leaves you at 1 HP", true, false},
    {&Hero::renew_t, "sp_b_renew", "Renew", "You heal 4% of your life per second", true, false},
    {&Hero::bone_t, "sp_bone_shield", "Bones", "Bones absorb the damage", true, false},
    {&Hero::hide_t, "sp_smoke_bomb", "Hidden", "Enemies lose you", true, false},
    {&Hero::grace_t, "sp_healing_wave", "Aura of Life", "A Cleric nearby heals you 1% per second", true, true},
    {&Hero::wind_t, "sp_dash", "Aura of Wind", "A Shaman nearby makes you attack 10% faster", true, true},
    {&Hero::prot_t, "sp_divine_shield", "Aura of Protection", "A Paladin nearby cuts the damage you take by 10%", true, true},
    {&Hero::poison_t, "goo0", "Poison", "You lose life every second", false, false},
    {&Hero::slow_t, "ice0", "Slow", "You walk slower", false, false},
    {&Hero::doom_t, "reaper", "Doom", "Heal a lot before it ends, or die", false, false},
};
struct Shown { const char* icon; std::string name, text, num; bool good; float sweep; };

void buff(Ctx& x, Rectangle r, const Shown& b) {
    Vector2 c = mid(r);
    Color col = b.good ? rgba(0.85f, 0.68f, 0.3f) : UI_RED;
    if (!b.good) glow(c, 30 + std::sin(x.w.time_s * 7) * 4, rgba(1, 0.12f, 0.1f, 0.45f));
    box(r, rgba(0.05f, 0.05f, 0.07f, 0.92f), col, 5, 2);
    draw_actor(x.art, b.icon, c, 28, WHITE);
    if (b.sweep < 0.999f) pie(c, BS * 0.5f - 2, 1 - b.sweep, rgba(0, 0, 0, 0.55f));
    if (!b.num.empty()) to({r.x, r.y + BS - 3}, b.num, 11, WHITE, BS - 3, 2);
    if (!b.good) to({c.x - 40, r.y - 4}, b.name, 10, rgba(1, 0.45f, 0.4f), 80, 1);
    if (hovered(r)) tip(x.hud, {c.x, r.y - 6}, b.name, {{b.text, UI_TEXT}}, b.good ? UI_GOLD : UI_RED);
}

// port: hud.gd _buffs. What helps on the left, what hurts on the right in red, each with its sweep.
void buffs(Ctx& x, int sw, int sh) {
    const Hero& h = x.w.hero;
    std::vector<Shown> good, bad;
    int n = 0;
    for (const BuffDef& b : BUFFS) {
        float& mx = x.hud.bmax[n++];
        float t = h.*(b.t);
        if (t <= 0) { mx = 0; continue; }
        if (b.t == &Hero::bone_t && h.bone <= 0) continue;
        if (t > mx + 0.05f) mx = t; // new or refreshed
        float sweep = b.aura ? 1.0f : std::clamp(t / std::max(0.01f, mx), 0.0f, 1.0f);
        Shown s{b.icon, b.name, b.text, b.aura ? "" : std::to_string((int)std::ceil(t)), b.good, sweep};
        (b.good ? good : bad).push_back(s);
    }
    if (h.venom > 0) good.push_back({"sp_poison_blade", "Venom", "Your next hits poison", std::to_string(h.venom), true, 1});
    if (h.combo >= 2) good.push_back({"sp_i_gold", "Combo", "Kills in a row", "x" + std::to_string(h.combo), true, 1});
    if (good.empty() && bad.empty()) return;
    float step = BS + 6;
    float gap = !good.empty() && !bad.empty() ? 18.0f : 0.0f;
    float bx = std::round((float)sw * 0.5f - ((float)good.size() * step + gap + (float)bad.size() * step - 6) * 0.5f), by = (float)sh - 144;
    for (const Shown& b : good) { buff(x, {bx, by, BS, BS}, b); bx += step; }
    bx += gap;
    for (const Shown& b : bad) { buff(x, {bx, by, BS, BS}, b); bx += step; }
}

// ---------- the small buttons on the right ----------
// port: hud.gd _side (I bag, T abilities, M map, ESC menu)
void side(Ctx& x, int sw, int sh) {
    const World& w = x.w;
    int tp = w.ab_points() + w.hero.tp;
    struct B { const char* icon; std::string key; const char* name; int act; std::string num; };
    B l[4] = {{"sp_i_bag", x.cfg.key_name(ACT_INV), "Inventory", HUD_BAG, std::to_string(w.hero.inv.size())},
              {"sp_i_book", x.cfg.key_name(ACT_SKILLS), "Abilities", HUD_TALENTS, tp > 0 ? std::to_string(tp) : ""},
              {"sp_i_map", x.cfg.key_name(ACT_MAP), "Map", HUD_MAP, ""},
              {"sp_i_anvil", "ESC", "Menu", HUD_PAUSE, ""}};
    for (int i = 0; i < 4; i++) {
        Rectangle r{(float)sw - 42, (float)sh - 170 + (float)i * 41, 36, 36};
        bool hov = hovered(r), gl = i == 1 && (tp > 0 || w.aug_any());
        if (hov) { x.hud.over = true; if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) x.hud.click = l[i].act; }
        if (gl) glow(mid(r), 34 + std::sin(w.time_s * 4) * 4, rgba(1, 0.75f, 0.2f, 0.6f));
        box(r, rgba(0.07f, 0.06f, 0.08f, 0.92f), hov || gl ? UI_GOLD : rgba(0.42f, 0.34f, 0.2f), 6, 2);
        draw_actor(x.art, l[i].icon, {mid(r).x, mid(r).y - 3}, 26, hov ? WHITE : rgba(0.85f, 0.85f, 0.85f));
        to({r.x, r.y + 34}, l[i].key, 10, UI_GOLD, 36, 1);
        if (!l[i].num.empty()) to({r.x, r.y + 11}, l[i].num, 10, gl ? UI_GOLD : UI_TEXT, 34, 2);
        if (hov) tip(x.hud, {(float)sw - 140, r.y + 34}, l[i].name, {{std::string("Key ") + l[i].key, UI_DIM}}, UI_GOLD);
    }
}

// port: hud.gd card. Who you are, small, on the top left corner.
void card(Ctx& x) {
    const Hero& h = x.w.hero;
    const PartyHero* me = local_party_hero(x.w, x.local_pid);
    const std::string& cls = me ? me->cls : h.cls;
    const std::string& nm = me ? me->name : h.name;
    const std::array<Gear, SLOT_N>& gear = me ? me->gear : h.gear;
    int lv = me ? me->lv : h.lv;
    int atk = me ? me->atk : (h.atk + x.w.gear_stat("atk"));
    int def = me ? me->def : (h.def + x.w.gear_stat("def"));
    Color col = class_color(cls);
    Rectangle r{8, 8, 196, 48};
    grad(r, rgba(0.12f, 0.10f, 0.12f, 0.9f), rgba(0.04f, 0.04f, 0.05f, 0.9f));
    box(r, {0, 0, 0, 0}, rgba(0.42f, 0.34f, 0.2f), 4, 1);
    box({12, 12, 40, 40}, darker(col, 0.6f), col, 5, 2);
    draw_doll_gear(x.art, cls, gear, {32, 31}, 38, false, WHITE);
    box({40, 40, 22, 15}, rgba(0.06f, 0.05f, 0.06f), UI_GOLD, 4);
    txt({40, 52}, std::to_string(lv), 11, UI_GOLD, 22, 1);
    txt({68, 26}, nm.substr(0, 14), 13, col, 76); // port: the name, in the class color
    draw_actor(x.art, "sp_i_gold", {152, 21}, 18, WHITE);
    txt({162, 26}, short_num(me ? me->gold : h.gold), 12, UI_GOLD);
    txt({68, 46}, "ATK " + short_num(atk) + "   DEF " + short_num(def), 11, UI_DIM);
}

// Compact left-side party list: small font, per-player ping, and slim HP bar with numeric value.
void party_cards(Ctx& x) {
    const World& w = x.w;
    if (w.party.empty()) return;
    struct Entry {
        std::string name, cls;
        int lv = 1, hp = 0, max_hp = 1, ping = -1;
        bool alive = true, doomed = false, is_host = false;
    };
    std::vector<Entry> list;
    list.reserve(6);
    if (x.local_pid > 1) {
        const Hero& h = w.hero;
        list.push_back({h.name, h.cls, h.lv, h.hp, std::max(1, h.max_hp), 0, h.alive, h.alive && h.doom_t > 0.0f, true});
    }
    for (const PartyHero& ph : w.party) {
        if (ph.pid == x.local_pid) continue;
        list.push_back({ph.name, ph.cls, ph.lv, ph.hp, std::max(1, ph.max_hp), ph.ping_ms, ph.alive, false, false});
    }
    if (list.empty()) return;

    float y = x.cfg.show_fps ? 82.0f : 62.0f;
    const float cw = 152.0f, ch = 26.0f, stride = 29.0f;
    for (const Entry& e : list) {
        float r = std::clamp((float)e.hp / (float)e.max_hp, 0.0f, 1.0f);
        bool warn = !e.alive || r <= 0.35f;
        Color bcol = e.doomed ? UI_VIOLET : (warn ? UI_RED : UI_LINE);
        Rectangle cr{8.0f, y, cw, ch};
        box(cr, rgba(0.04f, 0.05f, 0.08f, 0.80f), bcol, 4, e.doomed ? 2.0f : 1.0f);
        DrawRectangleRec({9.0f, y + 3.0f, 3.0f, ch - 6.0f}, class_color(e.cls));

        // Top micro-row: name + level on left, ping (with HOST tag and 0ms for host) on right
        std::string title = e.name.substr(0, 9) + " " + std::to_string(e.lv);
        txt({16.0f, y + 10.0f}, title, 9, e.alive ? UI_TEXT : UI_DIM, e.is_host ? 78.0f : 88.0f);
        std::string ps = e.ping >= 0 ? (std::to_string(e.ping) + "ms") : "--ms";
        Color pc = e.ping < 0 ? UI_DIM : (e.ping <= 60 ? UI_GREEN : UI_RED);
        float pw = ui::tw(ps, 9);
        float right_x = 8.0f + cw - 5.0f;
        DrawCircleV({right_x - pw - 5.5f, y + 7.0f}, 2.1f, pc);
        txt({right_x - pw, y + 10.0f}, ps, 9, pc);
        if (e.is_host) {
            float hw = ui::tw("HOST", 9);
            txt({right_x - pw - 10.5f - hw, y + 10.0f}, "HOST", 9, UI_GOLD);
        }

        // Bottom micro-row: slim red HP bar with numeric value
        Rectangle br{16.0f, y + 13.0f, cw - 13.0f, 10.0f};
        DrawRectangleRec(br, rgba(0.0f, 0.0f, 0.0f, 0.72f));
        Color fcol = !e.alive ? rgba(0.35f, 0.08f, 0.08f) :
                     e.doomed ? UI_VIOLET :
                     (r <= 0.35f ? rgba(0.95f, 0.20f, 0.22f) : rgba(0.78f, 0.13f, 0.16f));
        float fill_w = e.alive ? (br.width - 2.0f) * r : 0.0f;
        if (fill_w > 0.5f) {
            DrawRectangleRec({br.x + 1.0f, br.y + 1.0f, fill_w, br.height - 2.0f}, fcol);
            DrawRectangleRec({br.x + 1.0f, br.y + 1.0f, fill_w, 3.0f}, rgba(1.0f, 1.0f, 1.0f, 0.16f));
        }
        std::string htxt = e.alive ? (short_num(e.hp) + "/" + short_num(e.max_hp)) : "DOWN";
        to({br.x, br.y + 8.0f}, htxt, 9, e.alive ? UI_TEXT : UI_RED, br.width, 1);
        y += stride;
    }
}

std::string compass(float dx, float dy) { // port: main.gd _compass
    return std::string(dy > 1.5f ? "S" : dy < -1.5f ? "N" : "") + (dx > 1.5f ? "E" : dx < -1.5f ? "W" : "");
}

// port: main.gd _draw_objective (no modes, runes or trials yet)
void objective(Ctx& x, int sw, bool in_menu) {
    const World& w = x.w;
    float x0 = 212;
    float wd = std::min((float)sw - 12 - (float)std::min(w.map.w, 60) * 3 - 10 - x0, 420.0f);
    box({x0, 8, wd, 44}, rgba(0.04f, 0.05f, 0.08f, 0.8f), UI_LINE, 8);
    char b[96];
    int goal = w.goal_floor();
    if (goal > 0) std::snprintf(b, sizeof b, "FLOOR %d / %d   %s", w.floor_num, goal, w.biome_name().c_str());
    else std::snprintf(b, sizeof b, "FLOOR %d   %s", w.floor_num, w.biome_name().c_str());
    txt({x0 + 8, 25}, b, 12, UI_TEXT, wd - 16, 1);
    std::string obj; Color col = UI_DIM;
    if (w.is_safe) { obj = "Rest and prepare. The stairs are open"; col = UI_GREEN; }
    else if (w.stairs_unlocked()) { obj = "Stairs open"; col = UI_GREEN; }
    else if (w.boss_alive() && w.enemies_left() <= 1) { obj = "Defeat the boss"; col = UI_RED; }
    else if (w.runes_left() > 0 && w.enemies_left() == 0) { obj = "Light " + std::to_string(w.runes_left()) + " rune" + (w.runes_left() == 1 ? "" : "s"); col = UI_BLUE; }
    else {
        obj = "Defeat " + std::to_string(w.enemies_left()) + " more";
        if (w.runes_left() > 0) obj += "  |  " + std::to_string(w.runes_left()) + " rune" + (w.runes_left() == 1 ? "" : "s");
    }
    if (w.is_explored(w.stairs.x, w.stairs.y)) {
        const PartyHero* me = local_party_hero(w, x.local_pid);
        float px = me ? me->x : w.hero.x, py = me ? me->y : w.hero.y;
        std::string d = compass((float)w.stairs.x + 0.5f - px, (float)w.stairs.y + 0.5f - py);
        obj += "   Exit " + (d.empty() ? std::string("here") : d);
    }
    txt({x0 + 8, 44}, obj, 12, col, wd - 16, 1);
    // All active floor rules (curses, dark wishes, floor mutator, pact, event, bounty, nemesis, reaper...)
    // as framed debuff-like squares with hover tooltips (port: hud_fx.gd) — no wide text bars or PARTY badge.
    draw_curse_icons(w, x.hud, x0, 58.0f, wd, in_menu);
}

// port: hud.gd _draw_tip, drawn last of all
void draw_tip(Hud& h, int sw, int sh) {
    if (!h.tip_on) return;
    const float w = 270.0f;
    const float inner_w = w - 24.0f;
    struct Wrapped { std::string text; Color col; bool end_para; };
    std::vector<Wrapped> rows;
    for (const TipLine& l : h.tip_lines) { // wrap by words first so height is exact
        std::string line, word;
        size_t start_n = rows.size();
        for (size_t i = 0; i <= l.text.size(); i++) {
            char c = i < l.text.size() ? l.text[i] : ' ';
            if (c != ' ') { word += c; continue; }
            std::string next = line.empty() ? word : line + " " + word;
            if (!line.empty() && ui::tw(next, 10) > inner_w) { rows.push_back({line, l.col, false}); line = word; }
            else line = next;
            word.clear();
        }
        if (!line.empty()) rows.push_back({line, l.col, true});
        else if (rows.size() > start_n) rows.back().end_para = true;
    }
    float hh = 34.0f;
    for (const Wrapped& r : rows) hh += 14.0f + (r.end_para ? 3.0f : 0.0f);
    float px = std::clamp(h.tip_at.x - w * 0.5f, 6.0f, (float)sw - w - 6.0f);
    float py = h.tip_below ? std::min((float)sh - hh - 6.0f, h.tip_at.y) : std::max(6.0f, h.tip_at.y - hh);
    Rectangle r{px, py, w, hh};
    box(grow(r, 3), rgba(0, 0, 0, 0.55f), {0, 0, 0, 0}, 9);
    grad(r, rgba(0.10f, 0.09f, 0.11f, 0.98f), rgba(0.035f, 0.03f, 0.04f, 0.98f));
    box(r, {0, 0, 0, 0}, rgba(0.62f, 0.48f, 0.24f), 4, 2);
    box(grow(r, -4), {0, 0, 0, 0}, alpha(h.tip_col, 0.22f), 3, 1);
    to({px + 12, py + 22}, h.tip_title, 14, h.tip_col);
    float y = py + 28.0f;
    for (const Wrapped& wr : rows) {
        txt({px + 12, y + 12}, wr.text, 10, wr.col);
        y += 14.0f + (wr.end_para ? 3.0f : 0.0f);
    }
}
} // namespace

void hud_tip(Hud& h, Vector2 at, const std::string& title, std::vector<TipLine> lines, Color col, bool below) {
    h.tip_on = true; h.tip_below = below; h.tip_at = at; h.tip_title = title; h.tip_lines = std::move(lines); h.tip_col = col;
}

std::string short_num(int n) { // port: main.gd _short
    char b[32];
    if (n >= 1000000) std::snprintf(b, sizeof b, "%.1fM", (double)n / 1000000.0);
    else if (n >= 10000) std::snprintf(b, sizeof b, "%.1fk", (double)n / 1000.0);
    else std::snprintf(b, sizeof b, "%d", n);
    return b;
}

// port: goals.gd draw_box, the run goals read in every sanctuary under the minimap (main.gd draws it only there)
void draw_goals_box(const RunGoals& goals, const World& w, int sw) {
    if (!goals.rolled || w.mode == "DAILY") return;
    const Color COL = rgba(0.55f, 0.85f, 1.0f);
    Rectangle r{(float)sw - 312.0f, 30.0f + (float)std::min(w.map.h, 42) * 3.0f, 300, 82};
    box(r, rgba(0.03f, 0.05f, 0.08f, 0.88f), COL, 8);
    txt({r.x + 10, r.y + 16}, "RUN GOALS  rank " + std::to_string(goals.rank()), 11, COL);
    txt({r.x, r.y + 16}, "+1 Soul Ember each, +" + std::to_string(GOAL_BONUS_EMBERS) + " all  ", 10, UI_DIM, r.width - 8, 2);
    for (int i = 0; i < 3; i++) {
        int nd = goals.need[(size_t)i];
        bool done = goals.done[(size_t)i];
        int have = std::min(nd, RunGoals::progress(goals.ids[(size_t)i], w));
        std::string line = RunGoals::text(goals.ids[(size_t)i], nd) + (done ? "" : "  " + std::to_string(have) + "/" + std::to_string(nd));
        float y = r.y + 36 + (float)i * 16;
        float x = r.x + 12;
        if (done) { // the check mark of the Godot line, drawn (the font has no such glyph)
            DrawLineEx({x, y - 4}, {x + 3, y - 1}, 1.6f, UI_GREEN);
            DrawLineEx({x + 3, y - 1}, {x + 8, y - 8}, 1.6f, UI_GREEN);
            x += 12;
        }
        txt({x, y}, line, 11, done ? UI_GREEN : UI_TEXT, r.width - 20);
    }
}

void draw_hud(World& w, const Art& art, const Settings& cfg, Hud& hud, int sw, int sh, bool auto_play, bool in_menu, int local_pid) {
    hud.tip_on = false; hud.tip_below = false; hud.over = false; hud.click = HUD_NONE;
    if (!in_menu) {
        Ctx px{w, art, cfg, hud, local_pid};
        party_cards(px);
    }
    PartyHero* swapped = nullptr;
    if (local_pid > 1) {
        for (PartyHero& ph : w.party) {
            if (ph.pid == local_pid && ph.full_init) { swapped = &ph; break; }
        }
    }
    if (swapped) std::swap(w.hero, swapped->full);
    Ctx x{w, art, cfg, hud, swapped ? 1 : local_pid};
    card(x);
    objective(x, sw, in_menu);
    if (auto_play) { // F1 bot (a port test tool): Godot shows no frame counter, only this mark
        const char* b = "AUTO";
        txt({(float)sw - ui::tw(b, 12) - 12, (float)(w.is_safe ? 24 : 24 + std::min(w.map.h, 42) * 3 + 12)}, b, 12, rgba(0.63f, 0.86f, 0.63f));
    }
    if (!in_menu && w.hero.alive) {
        // the log line fades after LOG_T seconds
        double now = GetTime();
        if (w.log_line != hud.log_seen) { hud.log_seen = w.log_line; hud.log_at = now; }
        float la = std::clamp((LOG_T - (float)(now - hud.log_at)) * 1.5f, 0.0f, 1.0f);
        if (!w.log_line.empty() && la > 0) to({10, (float)sh - (w.is_safe ? 194.0f : 186.0f)}, w.log_line, 12, rgba(0.92f, 0.90f, 0.84f, 0.95f * la), (float)sw - 20, 1);
        bar_row(x, sw, sh);
        buffs(x, sw, sh);
        side(x, sw, sh);
    }
    if (!in_menu) draw_tip(hud, sw, sh);
    if (swapped) std::swap(w.hero, swapped->full);
}

void draw_perf_hud(int fps, bool net_active, int ping_ms, bool in_play) {
    std::string fps_s = std::to_string(std::max(0, fps)) + " FPS";
    Color fps_c = fps >= 50 ? UI_GREEN : (fps >= 30 ? UI_GOLD : UI_RED);

    std::string ping_s;
    Color ping_c = UI_DIM;
    if (net_active) {
        if (ping_ms >= 0) {
            ping_s = std::to_string(ping_ms) + " ms";
            ping_c = ping_ms <= 60 ? UI_GREEN : UI_RED;
        } else {
            ping_s = "-- ms";
        }
    }

    const int sz = 10;
    float fw = ui::tw(fps_s, sz);
    float w = 12.0f + fw;
    if (net_active) w += 18.0f + ui::tw(ping_s, sz);
    float x = 8.0f;
    float y = in_play ? 60.0f : 8.0f;
    Rectangle r{x, y, w, 18.0f};
    box(r, rgba(0.04f, 0.04f, 0.06f, 0.74f), rgba(0.38f, 0.31f, 0.20f, 0.75f), 4, 1);
    txt({x + 6.0f, y + 13.0f}, fps_s, sz, fps_c);
    if (net_active) {
        float px = x + 6.0f + fw + 6.0f;
        DrawLineEx({px, y + 4.0f}, {px, y + 14.0f}, 1.0f, rgba(0.38f, 0.31f, 0.20f, 0.7f));
        DrawCircleV({px + 6.0f, y + 9.0f}, 2.8f, ping_c);
        txt({px + 12.0f, y + 13.0f}, ping_s, sz, ping_c);
    }
}
