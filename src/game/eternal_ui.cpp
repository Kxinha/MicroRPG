// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// port: eternal.gd, the screen: a star map with the tree, the bar of the top (embers, Info, Reset, Back),
// the card of the picked node at the bottom, the YOUR ETERNAL POWER summary and the Soul Ember card.
#include "eternal_ui.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include "render.h"
#include "render_util.h"
#include "ui.h"

namespace {
using ui::UI_BLUE, ui::UI_DIM, ui::UI_GOLD, ui::UI_GREEN, ui::UI_LINE, ui::UI_NONE, ui::UI_RED, ui::UI_TEXT, ui::UI_VIOLET;

constexpr float TOP = 52, BOTTOM = 126, TY = 100, BX = 140;
const Color EMBER_TXT = gcol(1.0f, 0.7f, 0.3f);

Rectangle view_of(int sw, int sh) { return {0, TOP, (float)sw, (float)sh - TOP - BOTTOM}; }
Vector2 center(Rectangle r) { return {r.x + r.width * 0.5f, r.y + r.height * 0.5f}; }
Vector2 to_screen(const EternalUI& u, Vector2 p, int sw, int sh) {
    Vector2 c = center(view_of(sw, sh));
    return {c.x + (p.x - u.cam_x) * u.zoom, c.y + (p.y - u.cam_y) * u.zoom};
}
Vector2 pos(const EtNode& d) { return {d.x, d.y}; }

void clamp_cam(EternalUI& u) {
    u.zoom = std::clamp(u.zoom, 0.32f, 1.6f);
    u.cam_x = std::clamp(u.cam_x, -420.0f, 420.0f);
    u.cam_y = std::clamp(u.cam_y, -1130.0f, 60.0f);
}

void focus(EternalUI& u, const std::string& id, bool center_it, int sw, int sh) {
    const EtNode* d = et_find(id);
    if (!d) return;
    Rectangle v = ui::grow(view_of(sw, sh), -60);
    if (center_it || !CheckCollisionPointRec(to_screen(u, pos(*d), sw, sh), v)) { u.cam_x = d->x; u.cam_y = d->y; }
    clamp_cam(u);
}

// port: open, start on the first node that can be learned now, else on the highest one learned
void open(const EternalTree& et, EternalUI& u, int sw, int sh) {
    u.summary = false;
    u.sel = "root";
    float top = 1e9f;
    for (const EtNode& d : et_nodes()) {
        if (et.why_not(d.id).empty()) { u.sel = d.id; break; }
        if (et.rank(d.id) > 0 && d.y < top) { top = d.y; u.sel = d.id; }
    }
    u.zoom = 1;
    focus(u, u.sel, true, sw, sh);
}

std::string node_at(const EternalUI& u, Vector2 mp, int sw, int sh) {
    if (!CheckCollisionPointRec(mp, view_of(sw, sh))) return "";
    std::string best;
    float bd = 1e9f;
    for (const EtNode& d : et_nodes()) {
        Vector2 c = to_screen(u, pos(d), sw, sh);
        float dd = std::hypot(c.x - mp.x, c.y - mp.y);
        if (dd < (et_radius(d.kind) + 5) * u.zoom && dd < bd) { bd = dd; best = d.id; }
    }
    return best;
}

void zoom_at(EternalUI& u, Vector2 mp, float f, int sw, int sh) {
    Vector2 c = center(view_of(sw, sh));
    Vector2 before{u.cam_x + (mp.x - c.x) / u.zoom, u.cam_y + (mp.y - c.y) / u.zoom};
    u.zoom *= f;
    clamp_cam(u);
    u.cam_x = before.x - (mp.x - c.x) / u.zoom;
    u.cam_y = before.y - (mp.y - c.y) / u.zoom;
    clamp_cam(u);
}

// port: _step, an arrow jumps to the closest node that way
void step(EternalUI& u, Vector2 dir, int sw, int sh) {
    const EtNode* at = et_find(u.sel);
    if (!at) return;
    std::string best;
    float bs = 1e9f;
    for (const EtNode& d : et_nodes()) {
        Vector2 v{d.x - at->x, d.y - at->y};
        float len = std::hypot(v.x, v.y);
        if (len < 1) continue;
        float dot = (v.x * dir.x + v.y * dir.y) / len;
        if (dot < 0.45f) continue;
        float sc = len * (2.2f - dot * 1.2f);
        if (sc < bs) { bs = sc; best = d.id; }
    }
    if (!best.empty()) { u.sel = best; focus(u, u.sel, false, sw, sh); }
}

bool learn(EternalTree& et, EternalUI& u, const std::string& id) {
    if (!et.learn(id)) return false;
    u.flash_id = id;
    u.flash_t = GetTime();
    return true;
}

// port: _reset_click, a second press within 3 s gives every ember back
bool reset_click(EternalTree& et, EternalUI& u) {
    if (GetTime() - u.reset_t < 3.0) {
        et.reset();
        u.reset_t = -99999;
        return true;
    }
    u.reset_t = GetTime();
    return false;
}

Color branch_col(const EtNode& d) { // port: branch_col
    if (d.b < 0) return gcol(1.0f, 0.82f, 0.32f);
    Color c{ET_BRANCHES[d.b].r, ET_BRANCHES[d.b].g, ET_BRANCHES[d.b].b, 255};
    if (d.b2 >= 0) c = ui::mix(c, Color{ET_BRANCHES[d.b2].r, ET_BRANCHES[d.b2].g, ET_BRANCHES[d.b2].b, 255}, 0.5f);
    return c;
}

void ring(Vector2 c, float r, float lw, Color col) { DrawRing(c, r - lw * 0.5f, r + lw * 0.5f, 0, 360, 40, col); }

// port: _shape, a circle, a diamond (keystones, bridges), an octagon (grand keystones) or a star (the crown)
void shape(Vector2 c, float r, EtKind kind, Color fill, Color line, float lw) {
    int n = kind == EtKind::Key || kind == EtKind::Bridge ? 4 : kind == EtKind::Grand ? 8 : kind == EtKind::Crown ? 10 : 0;
    if (n == 0) {
        if (fill.a) DrawCircleSector(c, r, 0, 360, 40, fill);
        ring(c, r, lw, line);
        return;
    }
    Vector2 pts[10];
    for (int i = 0; i < n; i++) {
        float a = 2 * PI * (float)i / (float)n - PI * 0.5f;
        float rr = r * (kind == EtKind::Crown && i % 2 == 1 ? 0.78f : 1.0f);
        pts[i] = {c.x + std::cos(a) * rr, c.y + std::sin(a) * rr};
    }
    if (fill.a)
        for (int i = 0; i < n; i++) tri(c, pts[i], pts[(i + 1) % n], fill);
    for (int i = 0; i < n; i++) {
        DrawLineEx(pts[i], pts[(i + 1) % n], lw, line);
        DrawCircleV(pts[i], lw * 0.5f, line);
    }
}

void icon(const Art& art, Vector2 c, float px, const EtNode& d, Color mod) { // port: _icon
    draw_icon(art, et_tier_icon(d.t), items::icon_row(d.icon), c, px, mod);
}

// port: _top
bool top_bar(EternalTree& et, EternalUI& u, int sw, bool& changed) {
    ui::box({0, 0, (float)sw, TOP}, gcol(0.04f, 0.05f, 0.08f, 0.97f), UI_LINE, 0);
    ui::t({14, 22}, "ETERNAL TALENTS", 18, UI_GOLD);
    ui::t({14, 42}, "Forever, for every hero of this PC", 11, UI_DIM);
    ui::ember({222, 26}, 11);
    ui::t({240, 25}, std::to_string(et.embers), 22, EMBER_TXT);
    ui::t({240, 43}, et.embers == 1 ? "Soul Ember" : "Soul Embers", 11, UI_DIM);
    int full = et_full_cost();
    ui::t({330, 22}, "Spent " + std::to_string(et.spent()) + " of " + std::to_string(full), 12, UI_TEXT);
    ui::bar({330, 30, 150, 9}, (float)et.spent() / (float)full, UI_GOLD);
    bool armed = GetTime() - u.reset_t < 3.0;
    if (ui::btn_text({(float)sw - 314, 10, 104, 32}, "TAB", "Info", u.summary, UI_GOLD)) u.summary = !u.summary;
    if (ui::btn_text({(float)sw - 204, 10, 92, 32}, "R", armed ? "Sure?" : "Reset", armed, UI_RED) && reset_click(et, u)) changed = true;
    return !ui::btn_text({(float)sw - 106, 10, 96, 32}, "ESC", "Back", false, UI_BLUE);
}

// port: _bottom, the card of the picked node
void bottom_bar(EternalTree& et, EternalUI& u, const Art& art, int sw, int sh, bool& changed) {
    Rectangle r{0, (float)sh - BOTTOM, (float)sw, BOTTOM};
    ui::box(r, gcol(0.04f, 0.05f, 0.08f, 0.97f), UI_LINE, 0);
    const EtNode* dp = et_find(u.sel);
    if (!dp) return;
    const EtNode& d = *dp;
    Color col = branch_col(d);
    int k = et.rank(d.id), mx = d.max;
    float x = 14, y = r.y;
    ui::box({x, y + 12, 62, 62}, ui::darker(col, 0.7f), col, 8, 2);
    icon(art, {x + 31, y + 43}, 50, d, WHITE);
    std::string bname = d.kind == EtKind::Root ? "ROOT" : d.kind == EtKind::Crown ? "CROWN"
                        : std::string(ET_BRANCHES[d.b].name) + (d.b2 >= 0 ? std::string(" + ") + ET_BRANCHES[d.b2].name : "");
    const char* kinds = d.kind == EtKind::Key ? "KEYSTONE" : d.kind == EtKind::Grand ? "GRAND KEYSTONE" : d.kind == EtKind::Bridge ? "BRIDGE"
                        : d.kind == EtKind::Crown ? "THE TOP" : d.kind == EtKind::Root ? "THE ROOT" : "TALENT";
    ui::t({x + 76, y + 30}, d.name, 18, ui::lighter(col, 0.15f));
    ui::t({x + 76, y + 47}, std::string(kinds) + "   " + bname + "   TIER " + et_roman(d.t) + "   rank " + std::to_string(k) + " of " + std::to_string(mx),
          11, UI_DIM);
    float lx = x + 76, ly = y + 68, lw = (float)sw - 300;
    if (k > 0) { ui::t({lx, ly}, "Now:  " + et_node_text(d, k), 13, UI_GREEN, lw); ly += 18; }
    if (k < mx) { ui::t({lx, ly}, (k > 0 ? "Next rank:  " : "Learn it:  ") + et_node_text(d, k + 1), 13, k > 0 ? UI_TEXT : UI_BLUE, lw); ly += 18; }
    if (!d.ex.empty()) ui::t({lx, ly}, "Choose one path: " + d.name + " or " + et_find(d.ex)->name + ", never both", 11, UI_VIOLET, lw);
    else if (d.kind == EtKind::Crown) ui::t({lx, ly}, "Needs the six Grand Keystones", 11, UI_VIOLET, lw);
    // the price and the button
    float bx = (float)sw - 212;
    std::string why = et.why_not(d.id);
    ui::t({bx, y + 24}, "Rank price", 11, UI_DIM);
    ui::ember({bx + 82, y + 20}, 7);
    ui::t({bx + 94, y + 25}, std::to_string(d.cost), 15, EMBER_TXT);
    if (k >= mx) {
        ui::box({bx, y + 36, 196, 40}, ui::darker(col, 0.6f), col, 6, 2);
        ui::t({bx, y + 62}, "MASTERED", 15, ui::lighter(col, 0.3f), 196, 1);
    } else {
        if (ui::btn_text({bx, y + 36, 196, 40}, "ENT", "Learn", why.empty(), why.empty() ? UI_GOLD : UI_LINE) && learn(et, u, d.id)) changed = true;
        if (!why.empty()) ui::multiline({bx, y + 92}, why, 13, 200, 2, UI_RED);
    }
    ui::t({0, (float)sh - 6}, "Click a node, click it again to learn   |   drag or arrows to move   |   wheel or F to zoom", 10, UI_DIM,
          (float)sw - 230, 1);
}

// port: _summary, YOUR ETERNAL POWER
void summary(const EternalTree& et, int sw, int sh) {
    Rectangle r{(float)sw * 0.5f - 370, (float)sh * 0.5f - 230, 740, 460};
    ui::panel(r, "YOUR ETERNAL POWER", UI_GOLD, 0.55f);
    std::map<std::string, float> bon = et.bonus_map();
    float x = r.x + 24, y = r.y + 62;
    if (bon.empty()) ui::t({x, y}, "Nothing yet. The first Soul Ember goes to the root of the tree.", 13, UI_DIM, 340);
    int shown = 0;
    for (const std::string& k : et_fx_order()) {
        auto it = bon.find(k);
        if (it == bon.end()) continue;
        bool cap = et_cap(k) > 0 && it->second >= et_cap(k);
        ui::t({x + (float)(shown / 20) * 182, y + (float)(shown % 20) * 17}, et_short_text(k, it->second) + (cap ? " (max)" : ""), 11,
              cap ? UI_GOLD : UI_GREEN, 180);
        shown++;
    }
    float rx = r.x + 400, ry = r.y + 62;
    int learned = 0, all_ranks = 0, got_ranks = 0;
    for (const EtNode& d : et_nodes()) {
        all_ranks += d.max;
        got_ranks += et.rank(d.id);
        if (et.rank(d.id) > 0) learned++;
    }
    ui::t({rx, ry}, "PROGRESS", 13, UI_BLUE);
    ry += 20;
    const std::string lines[4] = {"Nodes learned  " + std::to_string(learned) + " of " + std::to_string(et_nodes().size()),
                                  "Ranks  " + std::to_string(got_ranks) + " of " + std::to_string(all_ranks),
                                  "Embers spent  " + std::to_string(et.spent()) + " of " + std::to_string(et_full_cost()),
                                  std::string("Crown  ") + (et.rank("crown") > 0 ? "WORN" : "far above")};
    for (const std::string& l : lines) { ui::t({rx, ry}, l, 12, UI_TEXT); ry += 17; }
    ry += 10;
    ui::t({rx, ry}, "HOW TO FIND SOUL EMBERS", 13, EMBER_TXT);
    ry += 20;
    const char* how[4] = {"Finish a Trial (floors 1 to 50): 1 ember", "Finish Hard (floors 1 to 100): 3 embers",
                          "Boss of a floor ending in 9: 1% chance", "Ember Seeker doubles that chance"};
    for (const char* l : how) { ui::t({rx, ry}, l, 12, UI_TEXT); ry += 17; }
    ry += 10;
    char b[160];
    std::snprintf(b, sizeof b, "FOUND  %d   (Trials %d, Hard %d, bosses %d)", et.earned, et.st_trial, et.st_hard, et.st_boss);
    ui::t({rx, ry}, b, 12, UI_DIM);
    ry += 20;
    for (size_t i = 0; i < et.history.size() && i < 5; i++) {
        const EtHistory& h = et.history[i];
        ui::t({rx, ry}, h.date + "  +" + std::to_string(h.n) + "  " + h.why, 11, UI_DIM, 320);
        ry += 15;
    }
    ui::t({r.x, r.y + r.height - 14}, "TAB or ESC closes", 11, UI_DIM, r.width, 1);
}
} // namespace

bool draw_eternal_screen(EternalTree& et, EternalUI& u, const Art& art, int sw, int sh, bool& changed) {
    if (!u.opened) { open(et, u, sw, sh); u.opened = true; u.last_mouse = GetMousePosition(); }
    Rectangle view = view_of(sw, sh);
    Vector2 mp = GetMousePosition();
    Vector2 rel{mp.x - u.last_mouse.x, mp.y - u.last_mouse.y};
    u.last_mouse = mp;

    // port: input, the mouse on the tree: press, drag, release to pick (and pick again to learn), wheel to zoom
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        u.pressing = CheckCollisionPointRec(mp, view) && !u.summary;
        u.moved = 0;
    }
    if (u.pressing && IsMouseButtonDown(MOUSE_BUTTON_LEFT) && (rel.x != 0 || rel.y != 0)) {
        u.moved += std::hypot(rel.x, rel.y);
        u.cam_x -= rel.x / u.zoom;
        u.cam_y -= rel.y / u.zoom;
        clamp_cam(u);
    }
    if (u.pressing && IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
        u.pressing = false;
        if (u.moved < 7) {
            std::string id = node_at(u, mp, sw, sh);
            if (!id.empty()) {
                if (id == u.sel && learn(et, u, id)) changed = true;
                u.sel = id;
            }
        }
    }
    float wheel = GetMouseWheelMove();
    if (wheel != 0 && !u.summary) zoom_at(u, mp, wheel > 0 ? 1.12f : 1.0f / 1.12f, sw, sh);
    u.hov = node_at(u, mp, sw, sh);

    // port: key
    if (IsKeyPressed(KEY_ESCAPE)) {
        if (u.summary) u.summary = false;
        else return false;
    }
    if (IsKeyPressed(KEY_TAB)) u.summary = !u.summary;
    if ((IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER) || IsKeyPressed(KEY_SPACE)) && learn(et, u, u.sel)) changed = true;
    if (IsKeyPressed(KEY_R) && reset_click(et, u)) changed = true;
    if (IsKeyPressed(KEY_F) || IsKeyPressed(KEY_HOME)) {
        if (u.zoom > 0.5f) { u.zoom = 0.34f; u.cam_x = 0; u.cam_y = -520; }
        else { u.zoom = 1; focus(u, u.sel, true, sw, sh); }
        clamp_cam(u);
    }
    if (IsKeyPressed(KEY_EQUAL) || IsKeyPressed(KEY_KP_ADD)) zoom_at(u, center(view), 1.15f, sw, sh);
    if (IsKeyPressed(KEY_MINUS) || IsKeyPressed(KEY_KP_SUBTRACT)) zoom_at(u, center(view), 1.0f / 1.15f, sw, sh);
    if (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A)) step(u, {-1, 0}, sw, sh);
    if (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D)) step(u, {1, 0}, sw, sh);
    if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W)) step(u, {0, -1}, sw, sh);
    if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S)) step(u, {0, 1}, sw, sh);

    // port: draw
    DrawRectangleRec({-1, -1, (float)sw + 2, (float)sh + 2}, gcol(0.018f, 0.022f, 0.04f));
    for (int i = 0; i < 90; i++) { // far stars that drift slower than the tree
        float fi = (float)i;
        float sx = fi * 211.7f + fi * fi * 3.1f - u.cam_x * u.zoom * 0.25f;
        float sy = fi * 97.3f + fi * fi * 7.7f - u.cam_y * u.zoom * 0.25f;
        sx -= (float)sw * std::floor(sx / (float)sw);
        sy -= (float)sh * std::floor(sy / (float)sh);
        float a = 0.15f + 0.35f * (float)(i % 4) / 3.0f;
        float s = i % 5 ? 1.5f : 2.5f;
        DrawRectangleRec({sx, sy, s, s}, gcol(0.75f, 0.82f, 1.0f, a));
    }
    int spent_now = et.spent();
    for (int t = 0; t <= 10; t++) { // tier bands: a line and the price of the tier on the left
        float y = to_screen(u, {0, -(float)t * TY}, sw, sh).y;
        if (y < view.y + 34 || y > view.y + view.height + 20) continue;
        bool open_t = spent_now >= et_gate(t);
        DrawLineEx({0, y}, {(float)sw, y}, 1, gcol(0.3f, 0.36f, 0.5f, open_t ? 0.10f : 0.22f));
        ui::to({8, y - 4}, et_roman(t), 12, open_t ? gcol(0.7f, 0.76f, 0.9f, 0.8f) : gcol(1.0f, 0.45f, 0.4f, 0.9f));
        if (!open_t) ui::to({8, y + 12}, "opens at " + std::to_string(et_gate(t)) + " spent", 10, gcol(1.0f, 0.55f, 0.45f, 0.85f));
    }
    // the lines between nodes
    float lw = std::clamp(3.0f * u.zoom, 1.2f, 4.0f);
    Rectangle near = ui::grow(view, 40);
    for (const EtNode& d : et_nodes()) {
        Vector2 b = to_screen(u, pos(d), sw, sh);
        std::vector<std::string> from = d.req;
        from.insert(from.end(), d.need.begin(), d.need.end());
        for (const std::string& pid : from) {
            const EtNode* pd = et_find(pid);
            Vector2 a = to_screen(u, pos(*pd), sw, sh);
            Rectangle span{std::min(a.x, b.x), std::min(a.y, b.y), std::fabs(a.x - b.x), std::fabs(a.y - b.y)};
            if (!CheckCollisionRecs(near, {span.x, span.y, std::max(span.width, 1.0f), std::max(span.height, 1.0f)})) continue;
            Color col = branch_col(d);
            if (et.rank(pid) > 0 && et.rank(d.id) > 0) DrawLineEx(a, b, lw, ui::alpha(col, 0.95f));
            else if (et.rank(pid) > 0) DrawLineEx(a, b, lw * 0.7f, ui::alpha(ui::darker(col, 0.35f), 0.6f));
            else DrawLineEx(a, b, std::max(1.0f, lw * 0.45f), gcol(0.22f, 0.26f, 0.36f, 0.55f));
        }
    }
    // the nodes
    double now = GetTime();
    for (const EtNode& d : et_nodes()) {
        Vector2 c = to_screen(u, pos(d), sw, sh);
        float r = et_radius(d.kind) * u.zoom;
        if (!CheckCollisionPointRec(c, ui::grow(view, r + 30))) continue;
        int k = et.rank(d.id), mx = d.max;
        Color col = branch_col(d);
        std::string why = et.why_not(d.id);
        bool shut = !d.ex.empty() && et.rank(d.ex) > 0 && k == 0;
        Color fill = gcol(0.05f, 0.055f, 0.08f), line = gcol(0.24f, 0.28f, 0.38f), imod = gcol(0.45f, 0.45f, 0.5f, 0.8f);
        float lwid = 1.5f;
        if (k >= mx) {
            ui::glow(c, r * 2.1f, ui::alpha(col, 0.35f));
            fill = ui::darker(col, 0.55f); line = ui::lighter(col, 0.25f); lwid = 3; imod = WHITE;
        } else if (k > 0) {
            fill = ui::darker(col, 0.72f); line = col; lwid = 2.5f; imod = gcol(1, 1, 1, 0.95f);
        } else if (why.empty()) {
            fill = gcol(0.09f, 0.08f, 0.05f); line = UI_GOLD; lwid = 2.5f; imod = gcol(1, 1, 1, 0.9f);
        } else if (et.reachable(d.id)) {
            fill = gcol(0.07f, 0.08f, 0.11f); line = ui::darker(col, 0.25f); lwid = 2; imod = gcol(0.85f, 0.85f, 0.9f, 0.85f);
        }
        if (shut) { line = gcol(0.55f, 0.2f, 0.2f, 0.8f); imod = gcol(0.4f, 0.3f, 0.3f, 0.6f); }
        if (d.id == u.sel) shape(c, r + 6 * u.zoom, d.kind, UI_NONE, gcol(1, 1, 1, 0.9f), 2);
        else if (d.id == u.hov) shape(c, r + 4 * u.zoom, d.kind, UI_NONE, gcol(1, 1, 1, 0.45f), 1.5f);
        shape(c, r, d.kind, fill, line, lwid);
        icon(art, c, r * 1.3f, d, imod);
        if (shut) DrawLineEx({c.x - r * 0.5f, c.y - r * 0.5f}, {c.x + r * 0.5f, c.y + r * 0.5f}, 2, gcol(0.9f, 0.25f, 0.25f, 0.8f));
        if (u.flash_id == d.id && now - u.flash_t < 0.7) {
            float f = (float)((now - u.flash_t) / 0.7);
            ring(c, r * (1 + f * 1.6f), 3, gcol(1.0f, 0.85f, 0.4f, 1 - f));
        }
        if (mx > 1 && u.zoom >= 0.5f)
            ui::to({c.x - 30, c.y + r + 12 * std::min(u.zoom, 1.0f)}, std::to_string(k) + "/" + std::to_string(mx),
                   (int)std::clamp(11 * u.zoom, 9.0f, 13.0f), k > 0 ? ui::lighter(col, 0.3f) : UI_DIM, 60, 1);
        bool big = d.kind == EtKind::Key || d.kind == EtKind::Grand || d.kind == EtKind::Crown || d.kind == EtKind::Root;
        if (u.zoom >= 0.75f && (big || u.zoom >= 1.3f))
            ui::to({c.x - 70, c.y - r - 6}, d.name, (int)std::clamp(11 * u.zoom, 10.0f, 14.0f),
                   k > 0 ? ui::lighter(col, 0.2f) : gcol(0.8f, 0.84f, 0.92f, 0.9f), 140, 1);
    }
    // the branch names follow the camera at the top of the view, on their own strip
    DrawRectangleRec({0, view.y, (float)sw, 24}, gcol(0.03f, 0.035f, 0.06f, 0.88f));
    for (int b = 0; b < ET_BRANCH_N; b++) {
        float bx = to_screen(u, {((float)b - 2.5f) * BX, 0}, sw, sh).x;
        if (bx < -60 || bx > (float)sw + 60) continue;
        ui::to({bx - 60, view.y + 16}, ET_BRANCHES[b].name, std::clamp((int)(15 * u.zoom), 8, 12),
               Color{ET_BRANCHES[b].r, ET_BRANCHES[b].g, ET_BRANCHES[b].b, 255}, 120, 1);
    }
    bool stay = top_bar(et, u, sw, changed);
    bottom_bar(et, u, art, sw, sh, changed);
    if (u.summary) summary(et, sw, sh);
    return stay;
}

void draw_ember_toast(EmberToast& toast, const EternalTree& et, int sw) {
    if (toast.seen < 0) toast.seen = et.earned;
    if (et.earned > toast.seen) { // new embers: from the run, a goal or an achievement
        toast.n = et.earned - toast.seen;
        toast.why = et.history.empty() ? "" : et.history[0].why;
        toast.t = GetTime();
        toast.seen = et.earned;
    }
    double age = GetTime() - toast.t;
    if (age > 7.0 || toast.n <= 0) return;
    float a = std::clamp((float)std::min(age * 3.0, (7.0 - age) * 1.5), 0.0f, 1.0f);
    Rectangle r{(float)sw * 0.5f - 210, 96, 420, 74};
    ui::box(r, gcol(0.08f, 0.04f, 0.02f, 0.92f * a), gcol(1.0f, 0.6f, 0.2f, a), 10, 2);
    ui::ember({r.x + 38, r.y + 37}, 16);
    ui::t({r.x + 70, r.y + 30}, "+" + std::to_string(toast.n) + (toast.n > 1 ? " SOUL EMBERS" : " SOUL EMBER"), 20, gcol(1.0f, 0.72f, 0.3f, a));
    ui::t({r.x + 70, r.y + 52}, toast.why, 12, gcol(1.0f, 0.92f, 0.8f, a), 340);
    ui::t({r.x + 70, r.y + 66}, "Spend it in Eternal Talents, on the main menu", 10, gcol(0.8f, 0.75f, 0.7f, a), 340);
}
