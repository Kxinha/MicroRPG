// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// port: catalog.gd draw, _floor_picker, _items, _detail, _guide, _void_page, draw_card: the item catalog
// (key C) on Godot's canvas with the ui kit, and the card of a new or rare find over the action bar.
#include "catalog_ui.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include "../core/data.h"
#include "../core/world.h"
#include "render_util.h"
#include "ui.h"

namespace {
using ui::UI_BLUE, ui::UI_CARD, ui::UI_DIM, ui::UI_GOLD, ui::UI_GREEN, ui::UI_HOVER, ui::UI_LINE, ui::UI_NONE, ui::UI_RED, ui::UI_TEXT;

constexpr float W = 770, H = 540;
const char* const SHORT_R[RARITY_N] = {"Common", "Uncom.", "Rare", "Epic", "Legend.", "Mythic", "Ancient", "Void"};
constexpr int MARKS[] = {1, 3, 5, 10, 25, 45, 75, 100};
constexpr int FIRST_FLOOR[RARITY_N] = {1, 1, 1, 3, 10, 25, 45, 51}; // items.gd FIRST_FLOOR
const Color VOID_COL = gcol(0.55f, 1.0f, 0.92f);
// voidrealm.gd LORDS: lore, the bonus of its Essence; main.gd ESS_COL
const char* const LORE[VOID_LORDS_N] = {"Guards a door that leads nowhere.", "The lord of the Void. What it touches never was.",
                                        "A choir of mouths that lost their throats and want yours.", "It eats stars, and you are full of light.",
                                        "A saint who prayed upside down until heaven fell.", "A screen that learned to hate whoever watches it."};
const char* const ESS_MOD[VOID_LORDS_N] = {"life steal", "crit", "XP", "thorns", "gold", "speed"};
const char VOID_SERVANT[VOID_LORDS_N] = {'y', 'z', 'C', 'I', 'M', 'P'};
const Color ESS_COL[VOID_LORDS_N] = {gcol(0.75f, 0.75f, 0.85f), gcol(0.75f, 0.35f, 1.0f), gcol(1.0f, 0.55f, 0.75f),
                                     gcol(1.0f, 0.9f, 0.45f),   gcol(0.95f, 0.95f, 1.0f), gcol(0.45f, 1.0f, 0.9f)};
constexpr int ESSENCE_ROW = 35; // items.png

Vector2 at(Rectangle r, float x, float y) { return {r.x + x, r.y + y}; }
// a line that must stay inside w: the font shrinks a little instead of running out (Godot cut it)
void fit_t(Vector2 p, const std::string& s, int size, Color col, float w) {
    while (size > 8 && ui::tw(s, size) > w) size--;
    ui::t(p, s, size, col, w);
}
std::string kid(std::string_view kind, int t) { return std::string(kind) + ":" + std::to_string(t); }

void step_floor(int& fl, int d) { // port: step_floor
    int next = fl;
    for (int x : MARKS) {
        if (d > 0 && x > fl) { next = x; break; }
        if (d < 0 && x < fl) next = x;
    }
    fl = next;
}

// port: icon, an items.png cell with its top left at p
void icon(const Art& art, Vector2 p, float px, std::string_view kind, int tier, Color mod) {
    draw_icon(art, tier, items::icon_row(kind), {p.x + px * 0.5f, p.y + px * 0.5f}, px, mod);
}

std::string power_text(std::string_view kind, int tier) { // port: items.gd power_text
    int v = items::power(kind, tier);
    const PowerDef* pd = items::power_def(kind);
    if (v <= 0 || !pd) return "";
    std::string out;
    std::string_view t = pd->text;
    for (size_t i = 0; i < t.size(); i++) {
        if (t[i] == '%' && i + 1 < t.size() && t[i + 1] == 'd') { out += std::to_string(v); i++; }
        else if (t[i] == '%' && i + 1 < t.size() && t[i + 1] == '%') { out += '%'; i++; }
        else out += t[i];
    }
    return out;
}

// what a click on this frame asks for (the last button under the mouse wins, like main.gd _click)
struct Click { int kind = 0, a = 0, b = 0; };
enum { C_NONE, C_PAGE, C_GROUP, C_CELL, C_FLOOR };
bool hit(Rectangle r) { return ui::hovered(r) && IsMouseButtonReleased(MOUSE_BUTTON_LEFT); }

void floor_picker(Vector2 p, int fl, Click& c) { // port: _floor_picker
    for (int i = 0; i < 2; i++) {
        Rectangle b{p.x + (float)i * 132, p.y, 40, 22};
        ui::btn(b);
        if (hit(b)) c = {C_FLOOR, i * 2 - 1};
        ui::t(at(b, 0, 16), i == 0 ? "< Q" : "E >", 12, UI_GOLD, 40, 1);
    }
    ui::t({p.x + 40, p.y + 16}, "on floor " + std::to_string(fl), 12, UI_TEXT, 92, 1);
}

// port: _detail, the card of the picked kind and rarity
void detail(const Catalog& cat, const Art& art, const CatalogUI& u, const std::string& cls, Rectangle d, Click& click) {
    std::string_view kind = items::CAT_KINDS[u.sel_y];
    int t = u.sel_x;
    Color c = rarity_color(t);
    std::string id = kid(kind, t);
    bool has = cat.has(id);
    ui::box(d, UI_CARD, c, 8, 2);
    float x = d.x + 14, y = d.y + 14, wd = d.width - 28;
    ui::box({x, y, 76, 76}, ui::darker(c, 0.78f), c, 6, 2);
    icon(art, {x + 6, y + 6}, 64, kind, t, has ? WHITE : gcol(0, 0, 0, 0.8f));
    if (!has) ui::t({x, y + 49}, "?", 32, c, 76, 1);
    std::string nm = has ? std::string(items::base_name(kind, t)) : "Not found yet";
    ui::multiline({x + 88, y + 16}, nm, nm.size() <= 20 ? 18 : 15, wd - 88, 2, has ? c : UI_DIM);
    ui::t({x + 88, y + 56}, std::string(RARITIES[t]) + " " + std::string(items::kind_name(kind)), 12, c);
    if (has) ui::t({x + 88, y + 73}, "First found on floor " + std::to_string(cat.found.at(id)), 11, UI_DIM);
    fit_t({x, y + 92}, "Used by " + items::users_text(kind), 11, !cls.empty() && !items::can_use(kind, cls) ? UI_RED : UI_BLUE, wd);
    y += 108;
    std::string stat(items::stat_text(items::stat_of(kind)));
    if (stat.empty()) {
        const WeaponDef* wdef = weapon_def(std::string(kind));
        char b[96];
        std::snprintf(b, sizeof b, "%s, damage x%.2f, every %.2f s", wdef && wdef->ranged ? "Ranged" : "Melee", wdef ? (double)wdef->mult : 1.0,
                      wdef ? (double)wdef->cd : 0.5);
        stat = b;
    }
    ui::t({x, y}, stat, 12, UI_TEXT, wd);
    int strength = std::max(1, (int)std::lround((float)items::base_value(u.fl, t) * items::slot_scale(items::slot_of(kind))));
    ui::t({x, y + 19}, "Strength +" + std::to_string(strength) + " on floor " + std::to_string(u.fl), 12, UI_TEXT);
    int mods = MOD_COUNT[t];
    ui::t({x, y + 38}, mods == 0 ? "No bonus stats" : std::to_string(mods) + (mods > 1 ? " bonus stats" : " bonus stat"), 12, mods > 0 ? UI_GREEN : UI_DIM);
    y += 50;
    std::string pw = power_text(kind, t);
    ui::box({x, y, wd, 62}, pw.empty() ? gcol(0.05f, 0.06f, 0.09f) : ui::darker(c, 0.82f), UI_NONE, 5);
    if (!pw.empty()) {
        const PowerDef* pd = items::power_def(kind);
        ui::t({x + 10, y + 19}, "POWER  " + std::string(pd ? pd->name : ""), 13, c);
        ui::multiline({x + 10, y + 37}, pw, 14, wd - 20, 2, UI_TEXT);
    } else {
        ui::t({x + 10, y + 19}, "No power", 13, UI_DIM);
        ui::t({x + 10, y + 37}, "Its power begins at " + std::string(RARITIES[std::min(6, items::first_power(kind))]) + ".", 12, UI_DIM);
    }
    y += 76;
    if (t >= VOID_T) {
        ui::t({x, y}, "ONLY IN THE VOID", 11, c);
        ui::multiline({x, y + 22},
                      "Never drops by luck. Each Void lord gives every hero 1 in 10, Nhal'Zeth 1 in 2.5. Or the Void forge: an Ancient piece and 5 "
                      "Essences of one lord. The Essence adds a big bonus stat, every socket opens.",
                      14, wd, 7, UI_TEXT);
        return;
    }
    std::string up(RARITIES[t]);
    for (char& ch : up) ch = (char)std::toupper((unsigned char)ch);
    ui::t({x, y}, "ANY " + up + " DROP", 11, c);
    floor_picker({x + (wd - 172) * 0.5f, y + 10}, u.fl, click);
    y += 34;
    if (u.fl < FIRST_FLOOR[t]) {
        ui::t({x, y + 22}, "Only from floor " + std::to_string(FIRST_FLOOR[t]) + " down", 13, UI_RED);
        return;
    }
    const Source SRC[6] = {Source::Enemy, Source::Elite, Source::Chest, Source::Vault, Source::Prize, Source::Boss};
    for (Source s : SRC) {
        y += 20;
        float n = Catalog::one_in(s, u.fl, t);
        ui::t({x, y}, items::source_name(s), 12, UI_DIM);
        ui::t({x, y}, Catalog::ratio_text(n), 12, n <= 0 ? UI_DIM : n < 20 ? UI_GREEN : n < 500 ? UI_GOLD : UI_RED, wd, 2);
    }
}

// port: _items, the groups, the grid of kinds by rarity and the detail card
void items_page(const Catalog& cat, const Art& art, const CatalogUI& u, const std::string& cls, Rectangle r, Click& click) {
    int g = items::cat_group_of(u.sel_y);
    // five group buttons sized by their names, all left of the card (Godot's fifth, Arsenal, hid under it)
    float widths[items::CAT_GROUP_N], used = 0;
    for (int i = 0; i < items::CAT_GROUP_N; i++) used += widths[i] = ui::tw(items::CAT_GROUPS[i].name, 10) + 14;
    float extra = std::max(0.0f, (432 - 4 * (items::CAT_GROUP_N - 1) - used) / (float)items::CAT_GROUP_N), gx = r.x + 20;
    for (int i = 0; i < items::CAT_GROUP_N; i++) {
        Rectangle cb{gx, r.y + 50, widths[i] + extra, 22};
        gx += cb.width + 4;
        if (hit(cb)) click = {C_GROUP, items::CAT_GROUPS[i].from};
        ui::box(cb, i == g ? UI_HOVER : UI_CARD, i == g ? UI_GOLD : UI_LINE, 5);
        ui::t(at(cb, 0, 15), items::CAT_GROUPS[i].name, 10, i == g ? UI_GOLD : UI_DIM, cb.width, 1);
    }
    Vector2 o{r.x + 20, r.y + 92};
    for (int x = 0; x < RARITY_N; x++) ui::t({o.x + 74.5f + (float)x * 44, o.y}, SHORT_R[x], 9, rarity_color(x), 44, 1);
    for (int y = items::CAT_GROUPS[g].from; y < items::CAT_GROUPS[g].to; y++) {
        std::string_view kind = items::CAT_KINDS[y];
        int row = y - items::CAT_GROUPS[g].from;
        bool mine = cls.empty() || items::can_use(kind, cls);
        ui::t({o.x, o.y + 30 + (float)row * 41}, std::string(items::kind_name(kind)), 12, mine ? UI_TEXT : UI_LINE, 74);
        for (int x = 0; x < RARITY_N; x++) {
            Rectangle c{o.x + 76 + (float)x * 44, o.y + 7 + (float)row * 41, 41, 38};
            bool on = u.sel_x == x && u.sel_y == y;
            bool has = cat.has(kid(kind, x));
            Color rc = rarity_color(x);
            if (hit(c)) click = {C_CELL, x, y};
            ui::box(c, has ? ui::darker(rc, 0.72f) : gcol(0.05f, 0.06f, 0.09f), on ? WHITE : (has ? rc : ui::darker(rc, 0.6f)), 5, on ? 2.0f : 1.0f);
            icon(art, {c.x + 4.5f, c.y + 3}, 32, kind, x, has ? WHITE : gcol(0, 0, 0, 0.75f));
            if (!has) ui::t(at(c, 0, 25), "?", 14, ui::darker(rc, 0.25f), 41, 1);
        }
    }
    detail(cat, art, u, cls, {r.x + 462, r.y + 54, 288, 460}, click);
}

// port: _guide, what each rarity means and how often it drops
void guide_page(const Catalog& cat, const CatalogUI& u, Rectangle r, Click& click) {
    float x = r.x + 20, y = r.y + 70, wd = r.width - 40;
    const float xs[6] = {0, 118, 250, 380, 520, 640};
    const char* heads[6] = {"WHAT IT MEANS", "FOUND FROM", "STRENGTH", "BONUS STATS", "POWER", "YOU FOUND"};
    for (int i = 0; i < 6; i++) ui::t({x + xs[i], y}, heads[i], 10, UI_DIM);
    for (int t = 0; t < RARITY_N; t++) {
        Rectangle b{x, y + 6 + (float)t * 22, wd, 20};
        ui::box(b, UI_CARD, UI_NONE, 4);
        DrawRectangleRec({b.x, b.y + 2, 4, 18}, rarity_color(t));
        int n = 0, pk = 0;
        for (std::string_view kd : items::CAT_KINDS) {
            n += cat.has(kid(kd, t)) ? 1 : 0;
            pk += items::power(kd, t) > 0 ? 1 : 0;
        }
        int mods = MOD_COUNT[t];
        char str[16];
        std::snprintf(str, sizeof str, "x%.2f", 1.0 + t * 0.65);
        std::string cells[6] = {std::string(RARITIES[t]), t >= VOID_T ? "the Void" : "floor " + std::to_string(FIRST_FLOOR[t]), str,
                                mods > 0 ? std::to_string(mods) : "none", pk == 0 ? "no" : pk == items::CAT_KIND_N ? "all" : std::to_string(pk) + (pk == 1 ? " kind" : " kinds"),
                                std::to_string(n) + " of " + std::to_string(items::CAT_KIND_N)};
        for (int i = 0; i < 6; i++)
            ui::t(at(b, xs[i] + (i == 0 ? 12 : 0), 15), cells[i], 12,
                  i == 0 ? rarity_color(t) : (cells[i] == "none" || cells[i] == "no") ? UI_DIM : UI_TEXT);
    }
    y += 200; // Godot's 190 put the floor buttons over the Void row
    ui::t({x, y + 2}, "HOW OFTEN IT DROPS", 12, UI_GOLD);
    ui::t({x + 150, y + 2}, "Gear is rare. Deeper floors bring better odds.", 12, UI_DIM);
    floor_picker({r.x + r.width - 192, y - 14}, u.fl, click);
    y += 24;
    for (int t = 0; t < RARITY_N; t++) ui::t({x + 166 + (float)t * 70, y}, std::string(RARITIES[t]), 10, rarity_color(t), 68, 1);
    const Source SRC[7] = {Source::Enemy, Source::Elite, Source::Chest, Source::Vault, Source::Prize, Source::Boss, Source::Ancient};
    int row = 0;
    for (Source s : SRC) {
        Rectangle b{x, y + 6 + (float)row * 25, wd, 23};
        ui::box(b, UI_CARD, UI_NONE, 4);
        ui::t(at(b, 10, 16), items::source_name(s), 12, UI_TEXT);
        for (int t = 0; t < RARITY_N; t++) {
            float n = Catalog::one_in(s, u.fl, t);
            std::string txt = n > 0 ? Catalog::ratio_text(n) : (t >= VOID_T && (s == Source::Boss || s == Source::Ancient)) ? "lords" : "never";
            ui::t(at(b, 166 + (float)t * 70, 16), txt, 11, n > 0 || txt == "lords" ? rarity_color(t) : UI_LINE, 68, 1);
        }
        row++;
    }
}

// port: _void_page, the lords of the Void, their servants and Essences, the things that crawl there
void void_page(const Catalog& cat, const Art& art, Rectangle r) {
    float x = r.x + 20, y = r.y + 58, wd = r.width - 40;
    // two lines: Godot's one line ran past the panel
    int lines = ui::multiline({x, y + 12},
                              "1% of the stretches from floor 81 on. Pitch black, crowded, a lord on every floor in its own arena, the most on x5 and "
                              "x9, the dark pulses away from the light.",
                              ui::fs(11), wd, 2, UI_DIM);
    y += 24 + (float)(lines - 1) * ui::line_h(ui::fs(11));
    ui::t({x, y + 12}, "LORD", 10, UI_DIM);
    ui::t({x + 300, y + 12}, "SERVANT", 10, UI_DIM);
    ui::t({x + 520, y + 12}, "ESSENCE (VOID FORGE)", 10, UI_DIM);
    for (int i = 0; i < VOID_LORDS_N; i++) {
        Rectangle b{x, y + 18 + (float)i * 48, wd, 44};
        ui::box(b, UI_CARD, UI_NONE, 5);
        int bk = VOID_WARDEN + i;
        char mk = VOID_SERVANT[i];
        bool seen = cat.has("v:B" + std::to_string(bk)), seen_m = cat.has(std::string("v:") + mk), seen_e = cat.has("ve:" + std::to_string(i));
        draw_actor(art, ("B" + std::to_string(bk)).c_str(), at(b, 24, 22), 40, seen ? WHITE : gcol(0, 0, 0, 0.85f));
        ui::t(at(b, 50, 19), seen ? std::string(boss_def(bk).name) : "???", 13, seen ? VOID_COL : UI_LINE, 240);
        ui::t(at(b, 50, 36), seen ? LORE[i] : "Not met yet", 10, UI_DIM, 240);
        draw_actor(art, (std::string(1, mk) + "0").c_str(), at(b, 318, 22), 34, seen_m ? WHITE : gcol(0, 0, 0, 0.85f));
        const EnemyDef* ed = enemy_def(mk);
        ui::t(at(b, 340, 19), seen_m && ed ? std::string(ed->name) : "???", 12, seen_m ? UI_TEXT : UI_LINE, 170);
        ui::t(at(b, 340, 36), "drops its lord's Essence", 10, UI_DIM, 170);
        draw_icon(art, i, ESSENCE_ROW, at(b, 536, 22), 28, WHITE);
        if (!seen_e) DrawRectangleRec({b.x + 522, b.y + 8, 28, 28}, gcol(0, 0, 0, 0.8f));
        ui::t(at(b, 558, 19), seen_e ? void_essence_name(i) : "???", 12, seen_e ? ESS_COL[i] : UI_LINE, 170);
        ui::t(at(b, 558, 36), std::string("Void piece with +") + ESS_MOD[i], 10, UI_DIM, 170);
    }
    y += 18 + VOID_LORDS_N * 48 + 6;
    ui::t({x, y + 12}, "THINGS OF THE VOID", 11, VOID_COL);
    const char CREEP[8] = {'b', 'k', 's', 't', 'u', 'v', 'w', 'x'};
    for (int n = 0; n < 8; n++) {
        bool seen = cat.has(std::string("v:") + CREEP[n]);
        Vector2 c{x + 30 + (float)n * 90, y + 44};
        draw_actor(art, (std::string(1, CREEP[n]) + "0").c_str(), c, 40, seen ? WHITE : gcol(0, 0, 0, 0.85f));
        const EnemyDef* ed = enemy_def(CREEP[n]);
        ui::t({c.x - 45, c.y + 34}, seen && ed ? std::string(ed->name) : "???", 10, seen ? UI_TEXT : UI_LINE, 90, 1);
    }
}
} // namespace

bool draw_catalog_screen(const Catalog& cat, const Art& art, CatalogUI& u, const std::string& hero_cls, int sw, int sh) {
    // port: key
    if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_C)) return false;
    if (IsKeyPressed(KEY_TAB)) u.sel_y = items::CAT_GROUPS[(items::cat_group_of(u.sel_y) + 1) % items::CAT_GROUP_N].from;
    if (IsKeyPressed(KEY_ONE)) u.page = 0;
    if (IsKeyPressed(KEY_TWO)) u.page = 1;
    if (IsKeyPressed(KEY_THREE)) u.page = 2;
    if (IsKeyPressed(KEY_Q) || IsKeyPressed(KEY_MINUS)) step_floor(u.fl, -1);
    if (IsKeyPressed(KEY_E) || IsKeyPressed(KEY_EQUAL)) step_floor(u.fl, 1);
    if (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A)) u.sel_x = (u.sel_x + RARITY_N - 1) % RARITY_N;
    if (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D)) u.sel_x = (u.sel_x + 1) % RARITY_N;
    if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W)) u.sel_y = (u.sel_y + items::CAT_KIND_N - 1) % items::CAT_KIND_N;
    if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S)) u.sel_y = (u.sel_y + 1) % items::CAT_KIND_N;
    u.sel_x = std::clamp(u.sel_x, 0, RARITY_N - 1);
    u.sel_y = std::clamp(u.sel_y, 0, items::CAT_KIND_N - 1);

    // port: draw
    if (!hero_cls.empty()) DrawRectangleRec({-1, -1, (float)sw + 2, (float)sh + 2}, gcol(0.02f, 0.02f, 0.04f));
    else ui::menu_back(art);
    Rectangle r{(float)sw * 0.5f - 385, (float)sh * 0.5f - 270, W, H};
    ui::panel(r, "ITEM CATALOG", UI_GOLD);
    int nf = cat.gear_found_count(), tot = items::CAT_KIND_N * RARITY_N;
    std::string found = std::to_string(nf) + " of " + std::to_string(tot) + " found";
    ui::t(at(r, 204, 31), found, 13, UI_DIM);
    // the tabs take the width of their text, right to left: Godot's fixed widths cut "The Void"
    const char* TAB_KEY[3] = {"1", "2", "3"};
    const char* TAB_NAME[3] = {"Items", "Rarity guide", "The Void"};
    float tab_x[3], tab_w[3], right = r.x + r.width - 20;
    for (int i = 2; i >= 0; i--) {
        tab_w[i] = 52 + ui::tw(TAB_NAME[i], 15) + 16;
        tab_x[i] = right - tab_w[i];
        right = tab_x[i] - 6;
    }
    // the found bar sits under the count, the text sized tabs leave no room beside it
    ui::bar({r.x + 204, r.y + 37, std::min(ui::tw(found, 13), tab_x[0] - 12 - (r.x + 204)), 4}, (float)nf / (float)tot, UI_GOLD);
    Click click;
    for (int i = 0; i < 3; i++)
        if (ui::btn_text({tab_x[i], r.y + 10, tab_w[i], 30}, TAB_KEY[i], TAB_NAME[i], u.page == i, i == 2 ? VOID_COL : UI_GOLD))
            click = {C_PAGE, i};
    if (u.page == 0) items_page(cat, art, u, hero_cls, r, click);
    else if (u.page == 1) guide_page(cat, u, r, click);
    else void_page(cat, art, r);
    ui::t({r.x + 20, r.y + r.height - 12}, "Arrows or mouse   |   TAB next group   |   ESC back", 11, UI_DIM);

    switch (click.kind) {
    case C_PAGE: u.page = click.a; break;
    case C_GROUP: u.sel_y = click.a; break;
    case C_CELL: u.sel_x = click.a; u.sel_y = click.b; break;
    case C_FLOOR: step_floor(u.fl, click.a); break;
    default: break;
    }
    return true;
}

// port: draw_card, the card of a find over the action bar
void draw_catalog_card(const Catalog& cat, const Art& art, int sw, int sh) {
    if (!cat.has_card) return;
    const Gear& g = cat.card.gear;
    int t = std::clamp(g.tier, 0, RARITY_N - 1);
    Color c = rarity_color(t);
    float a = std::clamp(std::min((4.0f - cat.card.t) * 5.0f, cat.card.t * 2.0f), 0.0f, 1.0f);
    Rectangle r{(float)sw * 0.5f - 165, (float)sh - 214 + (1 - a) * 12, 330, 62};
    ui::box(r, gcol(0.04f, 0.05f, 0.08f, 0.94f), c, 8, 2);
    ui::box({r.x + 8, r.y + 8, 46, 46}, ui::darker(c, 0.75f), c, 5);
    icon(art, {r.x + 11, r.y + 11}, 40, g.kind, t, WHITE);
    ui::t(at(r, 66, 19), cat.card.is_new ? "NEW IN THE CATALOG" : "RARE FIND", 10, cat.card.is_new ? UI_GOLD : UI_DIM);
    ui::t(at(r, 0, 19), std::string(RARITIES[t]), 11, c, 318, 2);
    // port: _item_line, the name (with the weapon type when the name has not got it) and the strength
    bool weapon = items::slot_of(g.kind) == WEAPON && g.name.find(g.kind) == std::string::npos;
    ui::t(at(r, 66, 38), g.name + (weapon ? " " + g.kind : "") + " +" + std::to_string(g.v), 14, c, 256);
    std::string pw = power_text(g.kind, t), mods; // port: _mods_text
    static const char* const PRE[MOD_N] = {"+", "+", "+", "+", "+", "Thorns "};
    static const char* const POST[MOD_N] = {"% Crit", "% Lifesteal", "% Gold", "% XP", "% Speed", ""};
    for (int m = 0; m < MOD_N; m++)
        if (g.mods[(size_t)m] > 0) mods += (mods.empty() ? "" : ", ") + std::string(PRE[m]) + std::to_string(g.mods[(size_t)m]) + POST[m];
    ui::t(at(r, 66, 54), !pw.empty() ? pw : !mods.empty() ? mods : "Press I to see your gear", 11, UI_TEXT, 256);
}
