// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// port: bag.gd, the inventory (I)
#include "bag_ui.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>
#include "../core/arms.h"
#include "../core/forge.h"
#include "../core/magic.h"
#include "hud.h"
#include "menus.h"
#include "render_util.h"
#include "ui.h"

using namespace ui;

namespace {
constexpr float W = 784, H = 546, CELL = 52;
constexpr int COLS = 5, PAGE = 20, BAG_MAX = 50;
// port: bag.gd WORN, pairs of slots left and right of the hero
constexpr int WORN[4][2] = {{HEAD, NECK}, {ARMOR, BACK}, {WEAPON, OFF}, {RING, FEET}};
const Color ASP_COL{255, 140, 51, 255};   // aspects.gd COL
const Color SET_COL{102, 255, 140, 255};  // sets.gd COL
const Color DUAL_COL{242, 191, 115, 255}; // dual.gd COL
const Color GIFT_COL{140, 242, 191, 255}; // loot.gd GIFT_COL
const Color VOID_COL{140, 255, 235, 255};
const Color ESS_COL[VOID_LORDS_N] = {{191, 191, 217, 255}, {191, 89, 255, 255}, {255, 140, 191, 255},
                                     {255, 230, 115, 255}, {242, 242, 255, 255}, {115, 255, 230, 255}};
const char* const ESS_MOD[VOID_LORDS_N] = {"ls", "crit", "xp", "thorns", "gold", "spd"}; // voidrealm.gd LORDS mod
constexpr int ESSENCE_ROW = 35;
const Color GEM_TIER_COL[GEM_TIER_N] = {{179, 179, 179, 255}, {115, 217, 115, 255}, {102, 179, 255, 255}, {191, 115, 255, 255}, {255, 166, 51, 255}};
const char* const WEIGHT_TEXT[3] = {"Light: dodge, speed, dash, stamina", "Medium: some life, dodge, armor", "Heavy: more life and armor, slower"};

// ---------- pieces ----------
bool real(const Gear& g) { return !(g.name == "Empty" || (g.kind.empty() && g.v == 0 && g.name.empty())); }
const Gear* item_at(const World& w, int i) {
    if (i >= 100) return i - 100 < SLOT_N ? &w.hero.gear[(size_t)(i - 100)] : nullptr;
    return i >= 0 && i < (int)w.hero.inv.size() ? &w.hero.inv[(size_t)i] : nullptr;
}
bool real_at(const World& w, int i) { const Gear* g = item_at(w, i); return g && real(*g); }
int cap_of(const World& w) { return std::clamp(w.hero.bag, 10, BAG_MAX); }
int slots_of(const World& w) { return std::max(1, std::max((int)w.hero.inv.size(), cap_of(w))); }
int pages_of(const World& w) { return (slots_of(w) + PAGE - 1) / PAGE; }
// port: Items.kind_of, the weapon type or the kind; the starter pieces have none, their slot names them
std::string kind_of(const Gear& g) {
    if (!g.kind.empty()) return g.kind;
    return g.slot == WEAPON ? std::string("Sword") : std::string(SLOT_KEYS[std::clamp(g.slot, 0, SLOT_N - 1)]);
}
std::string full_name(const Gear& g) { return g.name + (g.up > 0 ? " +" + std::to_string(g.up) : ""); }
std::string num(float v) { return short_num((int)std::lround(v)); }
std::string gold_text(int g) { return short_num(g) + " G"; }

Color gem_col(const std::string& code) {
    int k = 0, t = 1;
    gem_parse(code, k, t);
    return GEM_TIER_COL[std::clamp(t - 1, 0, GEM_TIER_N - 1)];
}
std::string gem_sprite(const std::string& code) {
    int k = 0, t = 1;
    gem_parse(code, k, t);
    return "gem_" + std::to_string(std::max(0, k));
}
int gem_tier(const std::string& code) { int k = 0, t = 1; gem_parse(code, k, t); return t; }

// port: VoidR.best_essence, the Essence there is most of (-1 none)
int best_essence(const World& w) {
    int best = -1, bn = 0;
    for (int i = 0; i < VOID_LORDS_N; i++)
        if (w.hero.ve[(size_t)i] > bn) { bn = w.hero.ve[(size_t)i]; best = i; }
    return best;
}
int ess_of(const World& w, const BagUI& st) { // port: _ess
    if (st.ess_sel >= 0 && st.ess_sel < VOID_LORDS_N && w.hero.ve[(size_t)st.ess_sel] > 0) return st.ess_sel;
    return best_essence(w);
}
bool can_reforge(const Gear& g) { return g.v > 0 && (MOD_COUNT[std::clamp(g.tier, 0, RARITY_N - 1)] + (g.up >= 5) + (g.up >= UP_MAX)) > 0; }
int void_cost(const Gear& g) { return forge_reforge_cost(g) * 3; }
bool can_void(const World& w, const Gear& g, int li) { return g.tier == 6 && li >= 0 && li < VOID_LORDS_N && w.hero.ve[(size_t)li] >= VOID_INFUSE_COST; }

// port: Sets.known, the learned sets plus those of what the hero carries, in the order of the list
std::vector<std::string> known_sets(const World& w) {
    std::vector<std::string> out;
    auto knows = [&](const std::string& k) {
        if (std::find(w.hero.setb.begin(), w.hero.setb.end(), k) != w.hero.setb.end()) return true;
        for (const Gear& g : w.hero.inv) if (g.set_k == k) return true;
        for (const Gear& g : w.hero.gear) if (g.set_k == k) return true;
        return false;
    };
    for (const SetDef& s : SETS) if (knows(s.key)) out.push_back(s.key);
    return out;
}
std::string set_mod_name(const std::string& m) { // sets.gd MOD_NAME
    if (m == "dr") return "less damage taken";
    if (m == "ls") return "life steal";
    if (m == "luck") return "better loot";
    if (m == "spd") return "speed";
    if (m == "mana") return "mana speed";
    if (m == "dmg") return "damage";
    if (m == "thornp") return "attack as thorns";
    if (m == "xp") return "XP";
    return m;
}
Color set_colour(const std::string& k) { // sets.gd LIST colour
    const char* keys[SET_N] = {"herald", "warden", "moon", "king", "frost", "seer", "wolf", "thorn", "legion"};
    const Color cols[SET_N] = {gcol(0.55f, 0.8f, 1.0f), gcol(0.7f, 0.75f, 0.8f), gcol(0.9f, 0.25f, 0.3f), gcol(1.0f, 0.82f, 0.3f), gcol(0.6f, 0.95f, 1.0f),
                               gcol(0.85f, 0.7f, 1.0f), gcol(1.0f, 0.5f, 0.25f), gcol(0.45f, 0.9f, 0.45f), gcol(0.75f, 0.55f, 0.95f)};
    for (int i = 0; i < SET_N; i++) if (k == keys[i]) return cols[i];
    return SET_COL;
}
// port: Sets.card_lines, what 2, 4 and 6 worn pieces give, lit when the hero has them
struct SetLine { std::string t; bool on; };
std::vector<SetLine> set_lines(const std::string& key, int have) {
    const SetDef* sd = set_def(key);
    if (!sd) return {};
    auto part = [](const char* m, int v) { return "+" + std::to_string(v) + (std::string(m) == "thorns" ? "" : "%") + " " + set_mod_name(m); };
    std::string two = part(sd->m1, sd->v1);
    if (sd->m2 && sd->m2[0]) two += ", " + part(sd->m2, sd->v2);
    const AspectDef* ad = asp_def(sd->aspect);
    return {{std::string(sd->name) + " set  (" + std::to_string(have) + " of 6 worn)", true},
            {"2: " + two, have >= 2},
            {"4: " + std::string(ad ? ad->name : sd->aspect) + " power", have >= 4},
            {"6: +25% damage, -10% damage taken", have >= 6}};
}

// port: bag.gd stats, what the hero fights with, by name
struct Stat { const char* name; float v; const char* unit; };
std::vector<Stat> stats(const World& w) {
    const Hero& p = w.hero;
    const WeaponDef* wd = weapon_def(w.weapon_type());
    if (!wd) wd = weapon_def("Sword");
    float hit = p.atk * wd->mult * w.dual_main_mult() + w.gear_stat("atk") + p.m_atk - 1;
    float crit = std::min(85.0f, (p.crit + w.gear_stat("crit") * 0.015f + wd->crit) * 100.0f + w.gear_mod(M_CRIT) + w.gpow("Hood"));
    float rate = (1.0f + w.et.aspd / 100.0f) / (wd->cd * w.dual_cd_mult());
    float both = hit;
    if (w.dual_active()) { // the off hand swings with every attack
        const Gear& off = w.hero.gear[OFF];
        both += p.atk * w.dual_off_mult() + (float)off.v * 0.45f + p.m_atk - 1; // Dual.OFF_POWER
    }
    return {{"Damage", hit, ""}, {"Per second", both * rate * (1.0f + crit * 0.0075f), ""},
            {"Defense", (float)(p.def + w.gear_stat("def") + p.m_def - 1), ""}, {"Crit", crit, "%"},
            {"Life steal", p.ls * 100.0f + w.gear_mod(M_LS), "%"},
            {"Speed", std::min(25.0f + w.et.spdcap, (float)(w.gear_mod(M_SPD) + w.gear_stat("spd") + w.gpow("Cloak"))), "%"},
            {"Mana speed", std::min(300.0f, w.gear_stat("mana") * 2.0f) + (float)w.gear_extra_mod("mana"), "%"},
            {"More damage", (float)w.gear_extra_mod("dmg"), "%"},
            {"Less damage taken", std::min(30.0f, (float)w.gear_extra_mod("dr")), "%"},
            {"Better loot", (float)w.gear_extra_mod("luck"), "%"},
            {"More gold", w.gear_mod(M_GOLD) + std::min(100.0f, (float)w.gear_stat("gold")), "%"},
            {"More XP", w.gear_mod(M_XP) + std::min(100.0f, (float)w.gear_stat("xp")), "%"},
            {"Thorns", (float)w.gear_mod(M_THORNS), ""}};
}

// ---------- buttons ----------
// port: _big, a wide button with its key and price (cost < 0: no price)
bool big(const Art& art, Rectangle b, const std::string& k, const std::string& label, int cost, bool ok, Color accent) {
    bool hov = hovered(b);
    grad(b, ok ? darker(accent, hov ? 0.45f : 0.6f) : gcol(0.13f, 0.12f, 0.13f), ok ? darker(accent, 0.78f) : gcol(0.07f, 0.07f, 0.08f));
    box(b, UI_NONE, ok ? accent : UI_LINE, 5, hov ? 2.0f : 1.0f);
    float my = b.y + b.height * 0.5f;
    key({b.x + 8, my - 9}, k, 22);
    bool narrow = b.width < 180.0f && cost >= 0; // half buttons: the price goes under the label
    int ls = narrow ? 13 : 14;
    while (ls > 11 && tw(label, ls) > b.width - 44) ls--; // better than Godot: "Off hand" stays inside its half button
    t({b.x + 38, my + (narrow ? -1.0f : 5.0f)}, label, ls, ok ? WHITE : UI_DIM);
    if (cost >= 0 && narrow) t({b.x, my + 14}, gold_text(cost), 11, ok ? UI_GOLD : UI_RED, b.width - 8, 2);
    else if (cost >= 0) {
        draw_actor(art, "sp_i_gold", {b.x + b.width - 66, my}, 20, WHITE);
        t({b.x, my + 5}, short_num(cost), 14, ok ? UI_GOLD : UI_RED, b.width - 10, 2);
    }
    return clicked(b);
}
// port: _mini, a small violet button
bool mini(Rectangle b, const std::string& label, bool ok) {
    bool hov = hovered(b);
    grad(b, ok ? darker(UI_VIOLET, hov ? 0.45f : 0.6f) : gcol(0.13f, 0.12f, 0.13f), ok ? darker(UI_VIOLET, 0.8f) : gcol(0.07f, 0.07f, 0.08f));
    box(b, UI_NONE, ok ? UI_VIOLET : UI_LINE, 4, 1);
    t({b.x, b.y + b.height * 0.5f + 5}, label, 12, ok ? WHITE : UI_DIM, b.width, 1);
    return clicked(b);
}

// ---------- cells ----------
// port: _cell, one square with a piece in it
void cell(const World& w, const Art& art, BagUI& st, Rectangle b, int i, const Gear* it, const char* empty) {
    bool has = it && real(*it);
    Color col = has ? rarity_color(it->tier) : gcol(0.3f, 0.25f, 0.18f);
    int tier = has ? it->tier : 0;
    grad(b, has ? darker(col, 0.55f) : gcol(0.07f, 0.065f, 0.08f), has ? darker(col, 0.85f) : gcol(0.04f, 0.04f, 0.05f));
    if (has && tier >= 4) glow({b.x + b.width / 2, b.y + b.height / 2}, 34.0f + std::sin((float)GetTime() * 2.5f + (float)i) * 3.0f, alpha(col, 0.45f));
    if (has) draw_icon(art, tier, items::icon_row(kind_of(*it)), {b.x + b.width / 2, b.y + b.height / 2}, 40, WHITE);
    else if (empty) t({b.x, b.y + b.height * 0.5f + 4}, empty, 9, gcol(0.5f, 0.44f, 0.36f), b.width, 1);
    bool hov = hovered(b);
    box(b, UI_NONE, st.sel == i ? WHITE : hov ? UI_GOLD : has ? col : gcol(0.22f, 0.19f, 0.15f), 4, st.sel == i ? 3.0f : has ? 2.0f : 1.0f);
    if (clicked(b)) { // port: click, a second click within 0.4 s wears it
        double now = GetTime();
        bool twice = st.last_sel == i && now - st.last_click < 0.4;
        st.sel = i; st.last_sel = twice ? -1 : i; st.last_click = now;
        if (twice) st.act = B_EQUIP;
    }
    if (st.rmb_equip && hov && IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) { st.sel = i; st.act = B_EQUIP; } // port: right_click wears it
    if (!has) return;
    if (it->up > 0) to({b.x, b.y + b.height - 5}, "+" + std::to_string(it->up), 12, UI_GOLD, b.width - 5, 2);
    if (it->lk) { // port: _padlock
        Vector2 c{b.x + 10, b.y + 12};
        DrawRing({c.x, c.y - 2}, 2.0f, 6.0f, 180, 360, 10, Color{0, 0, 0, 230});
        DrawRing({c.x, c.y - 2}, 3.0f, 5.0f, 180, 360, 10, UI_GOLD);
        box({c.x - 6, c.y - 2, 12, 9}, UI_GOLD, Color{0, 0, 0, 230}, 2);
    }
    if (i < 100) { // a red cross: not for this class; a green or red arrow: better or worse than the worn one
        float tx = b.x + b.width - 10, ty = b.y + 10;
        if (!items::can_use(it->kind, w.hero.cls) && !it->kind.empty()) {
            DrawLineEx({tx - 4, ty - 4}, {tx + 4, ty + 4}, 2.5f, UI_RED);
            DrawLineEx({tx - 4, ty + 4}, {tx + 4, ty - 4}, 2.5f, UI_RED);
        } else {
            float d = items::score(*it) - items::score(w.hero.gear[(size_t)it->slot]);
            if (d > 0.01f) DrawTriangle({tx, ty - 5}, {tx - 6, ty + 4}, {tx + 6, ty + 4}, UI_GREEN);
            else if (d < -0.01f) DrawTriangle({tx - 6, ty - 4}, {tx, ty + 5}, {tx + 6, ty - 4}, alpha(UI_RED, 0.8f));
        }
    }
}

// ---------- the columns ----------
// port: _hero, the worn pieces around the doll and the stat sheet
void hero_col(const World& w, const Art& art, BagUI& st, Rectangle r) {
    inset(r);
    const Hero& h = w.hero;
    Color col = class_color(h.cls);
    float mid = r.x + r.width / 2;
    for (int y = 0; y < 4; y++)
        for (int x = 0; x < 2; x++) {
            int s = WORN[y][x];
            Rectangle b{x == 0 ? r.x + 8 : r.x + r.width - 8 - CELL, r.y + 10 + (float)y * 58.0f, CELL, CELL};
            cell(w, art, st, b, 100 + s, &h.gear[(size_t)s], std::string(SLOT_NAMES[s]).c_str());
        }
    glow({mid, r.y + 130}, 88, alpha(col, 0.28f));
    shadow({mid, r.y + 182}, 40);
    draw_doll_gear(art, h.cls, h.gear, {mid, r.y + 128}, 106, false, WHITE);
    title({r.x + 60, r.y + 206}, h.name, 15, col, r.width - 120, 1);
    t({r.x + 60, r.y + 224}, h.cls + "  " + std::to_string(h.lv), 11, UI_DIM, r.width - 120, 1);
    float y = r.y + 250;
    rule({r.x + 10, y}, r.width - 20);
    y += 10;
    std::vector<Stat> rows = stats(w);
    rows.insert(rows.begin(), Stat{"Life", (float)h.max_hp, ""});
    int k = 0;
    for (const Stat& s : rows) {
        std::string nm = s.name;
        if (nm == "Mana speed" && w.uses_fury()) continue;
        if ((nm == "More damage" || nm == "Less damage taken" || nm == "Better loot") && s.v <= 0) continue;
        float yy = y + (float)k * 19.0f;
        if (k % 2 == 0) DrawRectangleRec({r.x + 8, yy, r.width - 16, 19}, Color{255, 255, 255, 8});
        t({r.x + 14, yy + 14}, nm, 12, UI_DIM);
        t({r.x, yy + 14}, num(s.v) + s.unit, 13, UI_TEXT, r.width - 14, 2);
        k++;
    }
}

// port: _grid, the bag cells, page tabs, buttons and the full bag switches
void grid(const World& w, const Art& art, BagUI& st, Rectangle r) {
    inset(r);
    const Hero& h = w.hero;
    int cap = cap_of(w);
    t({r.x + 12, r.y + 20}, "BAG", 13, UI_GOLD);
    t({r.x, r.y + 20}, std::to_string(h.inv.size()) + " / " + std::to_string(cap), 13, (int)h.inv.size() >= cap ? UI_RED : UI_DIM, r.width - 12, 2);
    if (pages_of(w) > 1) // page tabs: [ and ] or Page Up / Down
        for (int k = 0; k < pages_of(w); k++) {
            Rectangle tb{r.x + 52 + (float)k * 28.0f, r.y + 5, 24, 20};
            btn(tb, k == st.page, UI_GOLD);
            t({tb.x, tb.y + 15}, std::to_string(k + 1), 12, k == st.page ? WHITE : UI_DIM, tb.width, 1);
            if (clicked(tb)) { st.page = k; if (st.sel < 100) st.sel = std::min(k * PAGE, slots_of(w) - 1); }
        }
    for (int li = 0; li < PAGE; li++) {
        int i = st.page * PAGE + li;
        Rectangle cb{r.x + 14 + (float)(li % COLS) * 52.0f, r.y + 28 + (float)(li / COLS) * 52.0f, 50, 50};
        if (i < std::max((int)h.inv.size(), cap)) cell(w, art, st, cb, i, i < (int)h.inv.size() ? &h.inv[(size_t)i] : nullptr, nullptr);
        else if (i < BAG_MAX) { // not bought yet
            grad(cb, gcol(0.03f, 0.03f, 0.035f), gcol(0.02f, 0.02f, 0.025f));
            box(cb, UI_NONE, gcol(0.14f, 0.12f, 0.1f), 4, 1);
            if (i == cap) t({cb.x, cb.y + 30}, "Shop", 10, gcol(0.45f, 0.4f, 0.32f), cb.width, 1);
        }
    }
    struct Bt { const char* label; int act; float wd; };
    const Bt bt[4] = {{"Sort", B_SORT, 48}, {"Junk", B_JUNK, 48}, {"Sell all", B_ALL, 60}, {"Auto Equip", B_AEQ, 106}};
    const char* aeq_hint = "AUTO EQUIP (Q)\n\nOn: better drops for your class are equipped automatically (never replaces locked, gemmed, or active set pieces).\n\nOff: all drops go to your bag instead.";
    float bx = 7;
    for (int i = 0; i < 4; i++) {
        bool is_aeq = (i == 3);
        bool on = is_aeq && h.auto_equip;
        Rectangle br{r.x + bx, r.y + 236, bt[i].wd, 26};
        if (btn(br, on, i == 2 ? UI_RED : on ? UI_GREEN : UI_GOLD) && is_aeq) st.hint = aeq_hint;
        if (is_aeq) {
            Rectangle ck{br.x + 8, br.y + 6.5f, 13, 13};
            box(ck, on ? UI_GREEN : Color{0, 0, 0, 153}, on ? UI_GREEN : UI_DIM, 3, 1);
            if (on) {
                DrawLineEx({ck.x + 3, ck.y + 7}, {ck.x + 5.5f, ck.y + 10}, 2.2f, gcol(0.02f, 0.1f, 0.03f));
                DrawLineEx({ck.x + 5.5f, ck.y + 10}, {ck.x + 10.5f, ck.y + 3}, 2.2f, gcol(0.02f, 0.1f, 0.03f));
            }
            t({br.x + 25, br.y + 18}, bt[i].label, 13, on ? UI_TEXT : UI_DIM, br.width - 28, 1);
        } else {
            t({br.x, br.y + 18}, bt[i].label, 13, UI_TEXT, br.width, 1);
        }
        if (clicked(br)) st.act = bt[i].act;
        bx += bt[i].wd + 3;
    }
    // What a full bag does with new loot. Both off: it stays on the floor, nothing is sold by surprise
    const char* sw_name[2] = {"Sell when full", "Swap the worst"};
    const char* sw_hint[2] = {
        "SELL WHEN FULL\n\nOn: with the bag full, new loot that does not fit (or loses to your bag when Swap the worst is also on) is sold automatically for gold.\n\nOff: it stays on the floor and BAG FULL shows.",
        "SWAP THE WORST\n\nOn: with the bag full, if a piece on the floor beats the weakest piece in your bag, it sells the weakest piece and takes its place.\n\nWith Auto Equip, a better upgrade is equipped at once.\n\nLocked pieces and pieces with gems are never sold.\n\nA green arrow over floor loot shows a piece that beats your weakest."};
    bool sw_on[2] = {h.sell_full, h.swap_worst};
    for (int i = 0; i < 2; i++) {
        Rectangle br{r.x + 7 + (float)i * 137.0f, r.y + 264, 134, 25};
        if (btn(br, sw_on[i], sw_on[i] ? UI_GREEN : UI_GOLD)) st.hint = sw_hint[i];
        if (clicked(br)) st.act = i == 0 ? B_SFL : B_SWP;
        Rectangle ck{br.x + 8, br.y + 6, 13, 13};
        box(ck, sw_on[i] ? UI_GREEN : Color{0, 0, 0, 153}, sw_on[i] ? UI_GREEN : UI_DIM, 3, 1);
        if (sw_on[i]) { // a check mark
            DrawLineEx({ck.x + 3, ck.y + 7}, {ck.x + 5.5f, ck.y + 10}, 2.2f, gcol(0.02f, 0.1f, 0.03f));
            DrawLineEx({ck.x + 5.5f, ck.y + 10}, {ck.x + 10.5f, ck.y + 3}, 2.2f, gcol(0.02f, 0.1f, 0.03f));
        }
        t({br.x + 27, br.y + 17}, sw_name[i], 13, sw_on[i] ? UI_TEXT : UI_DIM, br.width - 30);
    }
}

// port: _tab_btn, G cycles the lower box
void tab_btn(BagUI& st, Rectangle r) {
    const char* next[4] = {"Gems", "Aspects", "Sets", "Forge"};
    if (btn_text({r.x + r.width - 116, r.y + 8, 106, 24}, "G", next[st.tab], false, UI_VIOLET)) st.act = B_TAB;
}

// port: _forge, upgrade, reforge and the Void forge of the picked piece
void forge(const World& w, const Art& art, BagUI& st, Rectangle r) {
    inset(r);
    draw_actor(art, "sp_i_anvil", {r.x + 24, r.y + 20}, 26, WHITE);
    title({r.x + 42, r.y + 26}, "FORGE", 15, UI_GOLD);
    tab_btn(st, r);
    const Gear* it = item_at(w, st.sel);
    if (!it || !real(*it) || it->v <= 0) {
        t({r.x, r.y + 96}, (!it || !real(*it)) ? "Pick a piece to make it stronger" : "This piece is too plain to upgrade", 13, UI_DIM, r.width, 1);
        return;
    }
    int up = it->up, gold = w.hero.gold;
    for (int k = 0; k < UP_MAX; k++) { // ten steps, the fifth and the last give a bonus stat
        Rectangle pr{r.x + 12 + (float)k * 26.4f, r.y + 40, 23, 13};
        bool bonus = k == 4 || k == 9;
        box(pr, k < up ? UI_GOLD : gcol(0.03f, 0.03f, 0.04f), bonus ? gcol(1.0f, 0.85f, 0.4f) : gcol(0.42f, 0.34f, 0.2f), 3, bonus ? 2.0f : 1.0f);
    }
    if (up < UP_MAX) {
        t({r.x + 12, r.y + 72}, "Next", 12, UI_DIM);
        t({r.x + 46, r.y + 72}, std::to_string(it->v) + " to " + std::to_string(forge_upgraded_value(*it, up + 1)) + " " + power_line(*it), 13, UI_GREEN);
        int nb = up < 5 ? 5 : 10;
        t({r.x, r.y + 72}, up + 1 == nb ? std::string("Bonus stat on this upgrade") : "Bonus stat at +" + std::to_string(nb), 11, up + 1 == nb ? UI_GOLD : UI_DIM, r.width - 12, 2);
    } else t({r.x, r.y + 72}, "Fully upgraded", 13, UI_GOLD, r.width, 1);
    int c = forge_upgrade_cost(*it);
    if (big(art, {r.x + 10, r.y + 84, r.width - 20, 40}, "U", up < UP_MAX ? "Upgrade to +" + std::to_string(up + 1) : "Upgraded",
            up < UP_MAX ? c : -1, gold >= c && up < UP_MAX, UI_GOLD))
        st.act = B_UPGRADE;
    int rc = forge_reforge_cost(*it);
    bool can = can_reforge(*it);
    if (it->tier == 6) { // Ancient: the Void forge sits next to the reforge
        float hw = (r.width - 26) * 0.5f;
        if (big(art, {r.x + 10, r.y + 130, hw, 40}, "R", "Reforge", can ? rc : -1, can && gold >= rc, UI_VIOLET)) st.act = B_REFORGE;
        int li = ess_of(w, st), vc = void_cost(*it);
        bool vok = can_void(w, *it, li) && gold >= vc;
        int have = li >= 0 ? w.hero.ve[(size_t)li] : 0;
        if (big(art, {r.x + 16 + hw, r.y + 130, hw, 40}, "V", "Void " + std::to_string(have) + "/" + std::to_string(VOID_INFUSE_COST), li >= 0 ? vc : -1, vok, VOID_COL))
            st.act = B_VOID;
        if (li >= 0) {
            draw_icon(art, li, ESSENCE_ROW, {r.x + r.width - 23, r.y + 21}, 22, WHITE);
            t({r.x, r.y + 181}, std::string(void_essence_name(li)) + " (TAB): +" + ESS_MOD[li], 10, ESS_COL[li], r.width - 12, 2);
        } else t({r.x, r.y + 181}, "Void Essences come from the servants of the Void lords", 10, UI_DIM, r.width - 12, 2);
    } else if (big(art, {r.x + 10, r.y + 130, r.width - 20, 40}, "R", can ? "Reforge bonus stats" : "No stats to reforge", can ? rc : -1, can && gold >= rc, UI_VIOLET))
        st.act = B_REFORGE;
}

// port: _gems, the sockets of the picked piece, the pouch, socket and fuse
void gems(const World& w, const Art& art, BagUI& st, Rectangle r) {
    inset(r);
    draw_actor(art, "gem_7", {r.x + 24, r.y + 20}, 24, WHITE);
    title({r.x + 42, r.y + 26}, "GEMS", 15, UI_VIOLET);
    tab_btn(st, r);
    int gold = w.hero.gold;
    const Gear* it = item_at(w, st.sel);
    float y = r.y + 40;
    if (it && real(*it) && it->v > 0) {
        for (size_t i = 0; i < it->so.size(); i++) {
            Vector2 c{r.x + 26 + (float)i * 40.0f, y + 18};
            Rectangle b{c.x - 17, c.y - 17, 34, 34};
            const std::string& gc = it->so[i];
            DrawCircleV(c, 16, gcol(0.03f, 0.03f, 0.05f));
            DrawRing(c, 15, 17, 0, 360, 24, gc.empty() ? UI_LINE : gem_col(gc));
            if (gc.empty()) continue;
            draw_actor(art, gem_sprite(gc).c_str(), c, 30, WHITE);
            if (clicked(b)) { st.sock = (int)i; st.act = B_UNSOCKET; }
            if (hovered(b)) {
                t({r.x + 140, y + 8}, "click: take out", 10, UI_DIM);
                t({r.x + 140, y + 24}, short_num(gem_unsocket_cost(gc, w.floor_num)) + "G", 11, UI_GOLD);
            }
        }
        if ((int)it->so.size() < gem_socket_max(it->tier)) {
            int dc = gem_drill_cost(*it, w.floor_num);
            if (mini({r.x + r.width - 120, y + 4, 110, 28}, "Drill " + short_num(dc) + "G", gold >= dc)) st.act = B_DRILL;
        } else if (it->so.empty()) t({r.x + 12, y + 22}, "No sockets", 12, UI_DIM);
    } else t({r.x + 12, y + 22}, "Pick a piece for its sockets", 12, UI_DIM);
    // the pouch
    y += 42;
    std::vector<std::string> codes;
    for (const auto& kv : w.hero.gems) if (kv.second > 0) codes.push_back(kv.first);
    std::sort(codes.begin(), codes.end(), [](const std::string& a, const std::string& b) {
        int ka = 0, ta = 0, kb = 0, tb = 0;
        gem_parse(a, ka, ta); gem_parse(b, kb, tb);
        return ka * 10 + ta < kb * 10 + tb;
    });
    if (std::find(codes.begin(), codes.end(), st.gem_sel) == codes.end()) st.gem_sel.clear();
    if (codes.empty()) t({r.x, y + 30}, "No gems yet. They drop in every biome", 12, UI_DIM, r.width, 1);
    for (size_t i = 0; i < std::min<size_t>(codes.size(), 16); i++) {
        const std::string& gc = codes[i];
        Rectangle b{r.x + 10 + (float)(i % 8) * 33.5f, y + (float)(i / 8) * 33.0f, 31, 31};
        if (clicked(b)) st.gem_sel = gc;
        grad(b, alpha(gem_col(gc), 0.25f), gcol(0.03f, 0.03f, 0.05f));
        box(b, UI_NONE, st.gem_sel == gc ? WHITE : alpha(gem_col(gc), 0.6f), 4, st.gem_sel == gc ? 2.0f : 1.0f);
        draw_actor(art, gem_sprite(gc).c_str(), {b.x + b.width / 2, b.y + b.height / 2}, 28, WHITE);
        to({b.x, b.y + b.height - 3}, std::to_string(w.hero.gems.at(gc)), 10, WHITE, b.width - 3, 2);
    }
    y = r.y + r.height - 34;
    if (!st.gem_sel.empty()) {
        t({r.x + 12, y - 4}, gem_name(st.gem_sel) + ": " + gem_text(st.gem_sel), 11, gem_col(st.gem_sel), r.width - 24);
        bool free_sock = false;
        if (it && real(*it)) for (const std::string& s : it->so) free_sock = free_sock || s.empty();
        if (mini({r.x + 10, y + 2, 128, 28}, "K  Socket it", free_sock)) st.act = B_SOCKET;
        int tier = gem_tier(st.gem_sel), fc = gem_fuse_cost(tier, w.floor_num);
        auto have = w.hero.gems.find(st.gem_sel);
        bool can_fuse = tier < GEM_TIER_N && have != w.hero.gems.end() && have->second >= 3 && gold >= fc;
        if (mini({r.x + r.width - 138, y + 2, 128, 28}, tier < GEM_TIER_N ? "F  Fuse 3: " + short_num(fc) + "G" : "Best tier", can_fuse)) st.act = B_FUSE;
    }
}

// port: _aspects, extract the aspect of the picked piece into the book, imprint one of the book on it
void aspects(const World& w, const Art& art, BagUI& st, Rectangle r) {
    inset(r);
    draw_actor(art, "sp_i_book", {r.x + 24, r.y + 20}, 24, WHITE);
    title({r.x + 42, r.y + 26}, "ASPECTS", 15, ASP_COL);
    tab_btn(st, r);
    int gold = w.hero.gold;
    const Gear* it = item_at(w, st.sel);
    bool has = it && real(*it);
    float x = r.x + 12, y = r.y + 52;
    std::string ak = has ? it->asp : "";
    const AspectDef* ad = asp_def(ak);
    bool holds = has && it->v > 0 && it->tier >= 4; // Aspects.can_hold: Legendary or better
    if (!has) t({x, y}, "Pick a piece", 12, UI_DIM);
    else if (ad) t({x, y}, std::string("Has: ") + ad->name, 12, ASP_COL, r.width - 24);
    else if (holds) t({x, y}, "No aspect yet, it can take one", 12, UI_DIM);
    else t({x, y}, "Only Legendary or better holds an aspect", 12, UI_DIM, r.width - 24);
    int ec = ad ? asp_extract_cost(it->tier, w.floor_num) : -1;
    bool can_x = ad && st.sel < 100 && !it->lk && gold >= ec;
    if (mini({x - 2, y + 8, r.width - 20, 26}, ad ? "Z  Extract it (the piece is lost) " + short_num(ec) + "G" : "Z  Extract: nothing to extract", can_x)) st.act = B_EXTRACT;
    const std::vector<std::string>& bk = w.hero.aspb;
    y += 52;
    if (bk.empty()) {
        multiline({x, y}, "Your book of aspects is empty. Extract the aspect of a piece to learn it, then imprint it on any Legendary or better piece.", 13,
                  r.width - 24, 4, UI_DIM);
        return;
    }
    int n = (int)bk.size();
    const std::string& k = bk[(size_t)(((st.asp_sel % n) + n) % n)];
    if (btn_text({x - 2, y - 12, 24, 22}, "", "<", false, ASP_COL)) st.act = B_ASP_PREV;
    if (btn_text({r.x + r.width - 34, y - 12, 24, 22}, "", ">", false, ASP_COL)) st.act = B_ASP_NEXT;
    const AspectDef* kd = asp_def(k);
    t({x, y + 4}, std::string(kd ? kd->name : k.c_str()) + "  (" + std::to_string(n) + "/" + std::to_string(ASP_N) + " known)", 12, ASP_COL, r.width - 24, 1);
    int tier = has ? std::max(4, it->tier) : 4;
    multiline({x, y + 22}, asp_text(k, tier), 13, r.width - 24, 2, UI_TEXT);
    int ic = has ? asp_imprint_cost(it->tier, w.floor_num) : -1;
    bool can_i = holds && ak != k && gold >= ic;
    if (mini({x - 2, r.y + r.height - 34, r.width - 20, 26}, holds ? "K  Imprint " + short_num(ic) + "G" : "K  Imprint: needs a Legendary or better", can_i)) st.act = B_IMPRINT;
}

// port: _sets, attune an Epic or better piece to a set the hero has learned
void sets(const World& w, BagUI& st, Rectangle r) {
    inset(r);
    title({r.x + 14, r.y + 26}, "SETS", 15, SET_COL);
    tab_btn(st, r);
    int gold = w.hero.gold;
    const Gear* it = item_at(w, st.sel);
    bool has = it && real(*it);
    float x = r.x + 12, y = r.y + 52;
    std::string sk = has ? it->set_k : "";
    const SetDef* sd = set_def(sk);
    bool ok_piece = has && it->v > 0 && it->tier >= 3; // Sets.can_attune: Epic or better
    if (!has) t({x, y}, "Pick a piece", 12, UI_DIM);
    else if (sd) t({x, y}, std::string("Belongs to: ") + sd->name, 12, set_colour(sk), r.width - 24);
    else if (ok_piece) t({x, y}, "No set yet, it can be attuned", 12, UI_DIM, r.width - 24);
    else t({x, y}, "Only Epic or better can be attuned", 12, UI_DIM, r.width - 24);
    std::vector<std::string> kn = known_sets(w);
    y += 30;
    if (kn.empty()) {
        multiline({x, y}, "You know no set yet. Sets drop from floor 15; the first piece of a set teaches it, then any Epic or better piece can be attuned to it here.",
                  13, r.width - 24, 4, UI_DIM);
        return;
    }
    int n = (int)kn.size();
    const std::string& k = kn[(size_t)(((st.set_sel % n) + n) % n)];
    if (btn_text({x - 2, y - 12, 24, 22}, "", "<", false, SET_COL)) st.act = B_SET_PREV;
    if (btn_text({r.x + r.width - 34, y - 12, 24, 22}, "", ">", false, SET_COL)) st.act = B_SET_NEXT;
    t({x + 26, y + 4}, std::string(set_def(k)->name) + "  (" + std::to_string(n) + "/" + std::to_string(SET_N) + " known)", 12, set_colour(k), r.width - 84, 1);
    std::vector<SetLine> sl = set_lines(k, w.set_worn(k));
    float ly = y + 22;
    for (size_t i = 1; i < sl.size(); i++) {
        t({x, ly}, sl[i].t, 10, sl[i].on ? SET_COL : UI_TEXT, r.width - 24);
        ly += 15;
    }
    int ac = ok_piece ? set_attune_cost(it->tier, w.floor_num) : -1;
    bool can_a = ok_piece && sk != k && gold >= ac;
    std::string label = ok_piece ? "K  Attune " + short_num(ac) + "G" : "K  Attune: needs an Epic or better";
    if (ok_piece && sk == k) label = "K  Already of this set";
    if (mini({x - 2, r.y + r.height - 34, r.width - 20, 26}, label, can_a)) st.act = B_ATTUNE;
}

// port: Dual.text, what the off hand does
std::string dual_text(const World& w) {
    const Gear& off = w.hero.gear[OFF];
    if (!real(off) || off.slot != WEAPON) return "";
    if (!w.dual_active()) return "Off hand weapon waits for a melee weapon in the main hand";
    const WeaponDef* od = weapon_def(off.kind);
    int pct = od && od->mult > 0 ? (int)std::lround(w.dual_off_mult() / od->mult * 100.0f) : 0;
    return "Both hands swing, the off hand hits for " + std::to_string(pct) + "%";
}

// port: _detail, the picked piece
void detail(const World& w, const Art& art, BagUI& st, Rectangle r) {
    inset(r);
    const Gear* it = item_at(w, st.sel);
    float x = r.x + 12, wd = r.width - 24;
    if (!st.hint.empty()) { // what a full bag switch does, while the mouse is on it
        size_t cut = st.hint.find("\n\n");
        title({x, r.y + 40}, st.hint.substr(0, cut), 15, UI_GOLD, wd, 1);
        multiline({x, r.y + 76}, cut == std::string::npos ? "" : st.hint.substr(cut + 2), 14, wd, -1, UI_TEXT, 1);
        return;
    }
    if (!it || !real(*it)) {
        multiline({x, r.y + 90}, "Click a piece to see it.\n\nDouble click or right click wears it.\n\nAuto Equip (Q) equips better drops at once. Locked pieces (L), gemmed pieces, and active sets are protected.\n\nWith a full bag, Swap the worst replaces your weakest bag piece with a better drop, and Sell when full sells leftover drops for gold.\n\nGear is rare. Bosses always drop some.",
                  15, wd, -1, UI_DIM, 1);
        return;
    }
    std::string kind = kind_of(*it);
    int tier = it->tier;
    Color col = rarity_color(tier);
    bool worn = st.sel >= 100;
    grad({r.x + 2, r.y + 2, r.width - 4, 92}, darker(col, 0.6f), alpha(darker(col, 0.85f), 0.2f));
    Vector2 ic{r.x + r.width * 0.5f, r.y + 42};
    glow(ic, 46, alpha(col, 0.35f));
    draw_icon(art, tier, items::icon_row(kind), ic, 64, WHITE);
    std::string fn = full_name(*it);
    title({x, r.y + 96}, fn, fn.size() < 19 ? 15 : fn.size() < 25 ? 12 : 10, col, wd, 1);
    std::string kn = it->kind.empty() ? std::string(SLOT_NAMES[it->slot]) : std::string(items::kind_name(it->kind));
    t({x, r.y + 114}, std::string(RARITIES[tier]) + " " + kn + (worn ? ", worn" : ""), 12, UI_DIM, wd, 1);
    float y = r.y + 144;
    std::string v = "+" + std::to_string(it->v);
    title({x, y}, v, 22, UI_TEXT);
    t({x + 22 + 13 * (float)std::to_string(it->v).size(), y - 1}, power_line(*it), 13, UI_DIM);
    y += 18;
    if (it->slot == WEAPON && !it->kind.empty()) {
        if (const WeaponDef* d = weapon_def(it->kind)) {
            char buf[96];
            std::snprintf(buf, sizeof buf, "%s%s", d->ranged ? "Ranged" : "Melee", arms_two_handed(it->kind) ? ", two hands" : "");
            std::string line = buf;
            if (!d->ranged) { std::snprintf(buf, sizeof buf, ", reach %.1f", (double)(d->reach + d->rad * 0.5f)); line += buf; }
            t({x, y}, line, 11, UI_DIM, wd); y += 14;
            std::snprintf(buf, sizeof buf, "x%.2f damage every %.2f s", (double)d->mult, (double)d->cd);
            t({x, y}, buf, 11, UI_DIM, wd); y += 14;
            if (!d->ranged) { t({x, y}, "A blow hits the nearest " + std::to_string(w.blow_targets()) + " foes", 11, UI_DIM, wd); y += 14; }
            std::string dtt = arms_dt_text(it->kind);
            if (!dtt.empty()) { t({x, y}, dtt + ": " + arms_dt_fx(it->kind), 11, gcol(1.0f, 0.62f, 0.5f), wd); y += 17; }
            else y += 2;
            if (worn && st.sel == 100 + OFF) { multiline({x, y + 2}, dual_text(w), 11, wd, 4, DUAL_COL); y += 46; }
            if (magic_is_staff(it->kind)) { // a staff carries 3 spells of one school
                std::string names;
                for (const std::string& sid : magic_staff_spells(*it)) {
                    int si = magic_find(sid);
                    names += (names.empty() ? "" : ", ") + std::string(si >= 0 ? MAGIC_SPELLS[si].name : sid.c_str());
                }
                int sc = magic_staff_school(*it);
                Color scol = sc >= 0 ? Color{MAGIC_SCHOOLS[sc].r, MAGIC_SCHOOLS[sc].g, MAGIC_SCHOOLS[sc].b, 255} : UI_BLUE;
                multiline({x, y + 2}, "Spells on 6 7 8: " + names, 11, wd, 3, scol);
                y += 32;
            }
        }
    } else if (arms_weight_of(kind) >= 0) {
        t({x, y}, WEIGHT_TEXT[arms_weight_of(kind)], 11, gcol(0.6f, 0.85f, 1.0f), wd); y += 17;
        auto rs = foe_res_of(*it); // physical, magic or balanced
        std::string rt;
        if (rs.first > 0 && rs.second > 0) rt = "+" + std::to_string((int)rs.first) + "% Physical and Magic Resist";
        else if (rs.first > 0) rt = "+" + std::to_string((int)rs.first) + "% Physical Resist";
        else if (rs.second > 0) rt = "+" + std::to_string((int)rs.second) + "% Magic Resist";
        if (!rt.empty()) { t({x, y}, rt, 11, rs.first > 0 ? gcol(0.9f, 0.85f, 0.65f) : gcol(0.75f, 0.7f, 1.0f), wd); y += 15; }
    }
    // bonus stats: two columns when there are many
    const char* mod_pre[MOD_N] = {"+", "+", "+", "+", "+", ""};
    const char* mod_post[MOD_N] = {"% crit", "% life steal", "% gold", "% XP", "% speed", " thorns"};
    int nmods = 0;
    for (int m = 0; m < MOD_N; m++) nmods += it->mods[(size_t)m] != 0;
    bool two = nmods > 2;
    int mi = 0;
    for (int m = 0; m < MOD_N; m++) {
        if (!it->mods[(size_t)m]) continue;
        t({x + (two && mi % 2 == 1 ? wd * 0.5f : 0.0f), y}, mod_pre[m] + std::to_string(it->mods[(size_t)m]) + mod_post[m], two ? 12 : 13, gcol(0.55f, 0.75f, 1.0f));
        mi++;
        if (!two || mi % 2 == 0 || mi == nmods) y += 16;
    }
    int empty_so = 0;
    for (const std::string& g : it->so) {
        if (g.empty()) { empty_so++; continue; }
        draw_actor(art, gem_sprite(g).c_str(), {x + 7, y - 4}, 16, WHITE);
        t({x + 18, y}, gem_text(g), 12, gem_col(g));
        y += 16;
    }
    if (empty_so > 0) {
        std::string sl;
        for (int i = 0; i < empty_so; i++) sl += "( ) ";
        t({x, y}, sl + (empty_so == 1 ? "empty socket" : "empty sockets"), 12, UI_DIM);
        y += 16;
    }
    std::string pw = power_text(*it);
    if (!pw.empty()) {
        float ph = multiline_h(pw, 13, wd - 8);
        box({x - 4, y - 6, wd + 8, ph + 22}, darker(col, 0.8f), alpha(col, 0.5f), 5);
        t({x + 2, y + 7}, std::string(items::power_def(it->kind)->name), 12, UI_GOLD);
        multiline({x + 2, y + 20}, pw, 13, wd - 8, -1, UI_TEXT);
        y += ph + 24;
    }
    if (const AspectDef* ad = asp_def(it->asp)) {
        std::string at = asp_text(it->asp, tier);
        float ah = multiline_h(at, 13, wd - 8);
        box({x - 4, y - 6, wd + 8, ah + 22}, darker(ASP_COL, 0.82f), alpha(ASP_COL, 0.6f), 5);
        t({x + 2, y + 7}, std::string("Aspect: ") + ad->name, 12, ASP_COL);
        multiline({x + 2, y + 20}, at, 13, wd - 8, -1, UI_TEXT);
        y += ah + 24;
    }
    if (set_def(it->set_k)) { // the set: what 2, 4 and 6 worn pieces give, lit when the hero has them
        std::vector<SetLine> sl = set_lines(it->set_k, w.set_worn(it->set_k));
        box({x - 4, y - 6, wd + 8, 16.0f + 13.0f * (float)(sl.size() - 1) + 8.0f}, darker(SET_COL, 0.85f), alpha(SET_COL, 0.55f), 5);
        t({x + 2, y + 7}, sl[0].t, 12, set_colour(it->set_k), wd - 6);
        for (size_t i = 1; i < sl.size(); i++) t({x + 2, y + 7 + 13.0f * (float)i + 2.0f}, sl[i].t, 10, sl[i].on ? SET_COL : UI_DIM, wd - 6);
        y += 16.0f + 13.0f * (float)(sl.size() - 1) + 14.0f;
    }
    bool usable = it->kind.empty() || items::can_use(it->kind, w.hero.cls);
    if (!usable) {
        multiline({x, y + 6}, "Not for your class, sell only.\nOnly " + items::users_text(it->kind), 14, wd, 3, UI_RED);
    } else if (!worn && y < r.y + r.height - 186) { // what changes if you wear it (when there is room)
        y += 4;
        rule({x, y - 8}, wd);
        t({x, y + 9}, "IF YOU WEAR IT", 10, UI_GOLD);
        y += 26;
        World with;
        with.hero = w.hero;
        with.et = w.et;
        with.hero.gear[(size_t)it->slot] = *it;
        std::vector<Stat> a = stats(w), b = stats(with);
        bool same = true;
        for (size_t i = 0; i < a.size(); i++) {
            float d = b[i].v - a[i].v;
            if (std::fabs(d) < 0.5f || y > r.y + r.height - 164) continue;
            same = false;
            t({x, y}, a[i].name, 12, UI_TEXT);
            t({x, y}, (d > 0 ? "+" : "") + std::to_string((int)std::lround(d)) + a[i].unit, 13, d > 0 ? UI_GREEN : UI_RED, wd, 2);
            y += 17;
        }
        if (same) t({x, y}, "Nothing changes", 12, UI_DIM);
    } else if (worn && it->slot != WEAPON && !items::stat_of(kind).empty()) {
        multiline({x, y + 6}, std::string(items::stat_text(items::stat_of(kind))), 13, wd, 4, UI_DIM);
    }
    float by = r.y + r.height - 102, hw = (wd + 2) * 0.5f;
    bool can_off = worn && st.sel != 100 + WEAPON && (int)w.hero.inv.size() < cap_of(w);
    if (!worn && dual_fits_off(*it)) { // a melee weapon: main hand or off hand
        if (big(art, {x - 4, by - 46, hw, 38}, "E", "Equip", -1, usable, UI_GREEN)) st.act = B_EQUIP;
        if (big(art, {x + hw + 2, by - 46, hw, 38}, "H", "Off hand", -1, usable, DUAL_COL)) st.act = B_OFFHAND;
    } else if (!worn) {
        if (big(art, {x - 4, by - 46, wd + 8, 38}, "E", "Equip", -1, usable, UI_GREEN)) st.act = B_EQUIP;
    } else if (big(art, {x - 4, by, wd + 8, 38}, "E", st.sel != 100 + WEAPON ? "Take off" : "In your hands", -1, can_off, UI_BLUE)) st.act = B_EQUIP;
    if (!worn) { // Lock and Drop (for a friend) side by side, Sell under them
        if (big(art, {x - 4, by - 2, hw, 38}, "L", it->lk ? "Unlock" : "Lock", -1, true, UI_GOLD)) st.act = B_LOCK;
        if (big(art, {x + hw + 2, by - 2, hw, 38}, "B", "Drop", -1, !it->lk, GIFT_COL)) st.act = B_DROP;
        if (!it->lk) { // port: _small_sell
            Rectangle b{x - 4, by + 42, wd + 8, 38};
            bool hov = hovered(b);
            grad(b, darker(UI_RED, hov ? 0.45f : 0.6f), darker(UI_RED, 0.78f));
            box(b, UI_NONE, UI_RED, 5, hov ? 2.0f : 1.0f);
            float my = b.y + b.height * 0.5f;
            key({b.x + 6, my - 15}, "X", 20);
            t({b.x + 30, my - 2}, "Sell", 13, WHITE);
            t({b.x, my + 13}, gold_text(items::sell_value(*it)), 11, UI_GOLD, b.width - 6, 2);
            if (clicked(b)) st.act = B_SELL;
        } else if (big(art, {x - 4, by + 42, wd + 8, 38}, "C", "Catalog", -1, true, UI_BLUE)) st.act = B_CATALOG;
        return;
    }
    if (big(art, {x - 4, by + 44, hw, 38}, "L", it->lk ? "Unlock" : "Lock", -1, true, UI_GOLD)) st.act = B_LOCK;
    if (big(art, {x + hw + 2, by + 44, hw, 38}, "C", "Catalog", -1, true, UI_BLUE)) st.act = B_CATALOG;
}

// port: _gold_box, 6.2.0 Drop gold: type an amount or pick one, it falls in front of you for a friend
void gold_box(const World& w, BagUI& st, Rectangle b) {
    box({b.x, b.y + 4, b.width, b.height}, Color{0, 0, 0, 153}, UI_NONE, 8);
    grad(b, gcol(0.12f, 0.1f, 0.07f), gcol(0.05f, 0.045f, 0.04f));
    box(b, UI_NONE, UI_GOLD, 8, 2);
    t({b.x + 14, b.y + 22}, "DROP GOLD FOR A FRIEND", 13, UI_GOLD);
    Rectangle fr{b.x + 14, b.y + 32, b.width - 28, 30};
    box(fr, Color{0, 0, 0, 191}, UI_LINE, 5, 1);
    int amt = std::min(std::atoi(st.gold_amt.c_str()), w.hero.gold);
    bool caret = (int)(GetTime() * 2.0) % 2 == 0;
    t({fr.x + 10, fr.y + 21}, st.gold_amt + (caret ? "|" : " "), 16, WHITE);
    t({fr.x, fr.y + 21}, "of " + short_num(w.hero.gold) + " G", 12, UI_DIM, fr.width - 10, 2);
    const char* picks[5][2] = {{"+100", "100"}, {"+1K", "1000"}, {"+10K", "10000"}, {"Half", "half"}, {"All", "all"}};
    float pw = (b.width - 28 - 4 * 4.0f) / 5.0f;
    for (int i = 0; i < 5; i++) { // port: gold_pick
        Rectangle pr{b.x + 14 + (float)i * (pw + 4.0f), b.y + 68, pw, 26};
        btn(pr, false, UI_GOLD);
        t({pr.x, pr.y + 18}, picks[i][0], 13, UI_TEXT, pr.width, 1);
        if (!clicked(pr)) continue;
        std::string v = picks[i][1];
        int g = w.hero.gold;
        if (v == "half") st.gold_amt = std::to_string(g / 2);
        else if (v == "all") st.gold_amt = std::to_string(g);
        else st.gold_amt = std::to_string(std::min(g, std::atoi(st.gold_amt.c_str()) + std::atoi(v.c_str())));
    }
    float hw = (b.width - 32) * 0.5f;
    if (btn_text({b.x + 14, b.y + 104, hw, 32}, "", "Drop", amt > 0, UI_GOLD, amt > 0 ? gold_text(amt) : "")) st.act = B_GOLD_GO;
    if (btn_text({b.x + 18 + hw, b.y + 104, hw, 32}, "", "Cancel", false, UI_RED)) st.act = B_GOLD;
    t({b.x, b.y + 156}, "Type an amount. Enter drops it, Esc closes", 11, UI_DIM, b.width, 1);
}
} // namespace

// the power line of a piece: the text of items.gd with its number
std::string power_text(const Gear& g) {
    const PowerDef* pd = items::power_def(g.kind);
    int v = items::power(g.kind, g.tier);
    if (!pd || v == 0) return "";
    std::string tx(pd->text), out;
    for (size_t i = 0; i < tx.size(); i++) {
        if (tx[i] == '%' && i + 1 < tx.size() && tx[i + 1] == 'd') { out += std::to_string(v); i++; }
        else if (tx[i] == '%' && i + 1 < tx.size() && tx[i + 1] == '%') { out += '%'; i++; }
        else out += tx[i];
    }
    return out;
}
// port: _power_line, the strength of a piece in words
std::string power_line(const Gear& g) {
    if (g.slot == WEAPON) return "damage";
    std::string_view st = items::stat_of(g.kind);
    if (st == "atk") return "damage";
    if (st == "def") return "defense";
    if (st == "crit") return "precision";
    if (st == "xp") return "wisdom";
    if (st == "gold") return "fortune";
    if (st == "mana") return "mana speed";
    if (st == "spd") return "speed";
    return "strength";
}

// port: draw
void draw_bag_screen(const World& w, const Art& art, const Settings& cfg, BagUI& st, int sw, int sh) {
    Rectangle r{(sw - W) / 2, (sh - H) / 2, W, H};
    if (st.sel < 100) {
        st.sel = std::clamp(st.sel, 0, slots_of(w) - 1);
        st.page = st.sel / PAGE;
    }
    st.page = std::clamp(st.page, 0, pages_of(w) - 1);
    st.rmb_equip = cfg.key_of(ACT_INV) != BIND_MOUSE_RIGHT;
    st.hint.clear();
    panel(r, "INVENTORY", UI_GOLD, 0.55f);
    t({r.x + 178, r.y + 30}, cfg.key_name(ACT_INV) + " or ESC closes", 11, UI_DIM);
    draw_actor(art, "sp_i_gold", {r.x + r.width - 118, r.y + 26}, 26, WHITE);
    title({r.x, r.y + 33}, short_num(w.hero.gold), 18, UI_GOLD, W - 24, 2);
    if (btn_text({r.x + r.width - 282, r.y + 13, 118, 24}, "N", "Drop gold", st.gold_open, UI_GOLD)) st.act = B_GOLD;
    hero_col(w, art, st, {r.x + 14, r.y + 50, 230, 482});
    grid(w, art, st, {r.x + 256, r.y + 50, 286, 290});
    Rectangle low{r.x + 256, r.y + 350, 286, 182};
    if (st.tab == 3) sets(w, st, low);
    else if (st.tab == 2) aspects(w, art, st, low);
    else if (st.tab == 1) gems(w, art, st, low);
    else forge(w, art, st, low);
    detail(w, art, st, {r.x + 554, r.y + 50, 216, 482});
    if (st.gold_open) {
        Rectangle gb{r.x + r.width - 330, r.y + 42, 316, 166};
        if (CheckCollisionPointRec(GetMousePosition(), gb) && st.act != B_GOLD && st.act != B_GOLD_GO) st.act = B_NONE; // clicks inside never reach the bag under it
        gold_box(w, st, gb);
    }
}

// port: bag.gd key and act
bool bag_keys(World& w, BagUI& st, const Settings& cfg, NetSession* net) {
    bool is_guest = net && net->running && !net->is_host;
    auto send = [&](const std::string& cmd, int a1 = 0, int a2 = 0, const std::string& s = "") {
        net->send_bag_act(w, cmd, a1, a2, s);
    };
    bool shift = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
    int act = st.act;
    st.act = B_NONE;
    if (st.gold_open) { // port: _gold_key
        bool typed = false;
        for (int k = 0; k <= 9; k++)
            if ((IsKeyPressed(KEY_ZERO + k) || IsKeyPressed(KEY_KP_0 + k)) && st.gold_amt.size() < 9) {
                st.gold_amt = std::to_string(std::atoi((st.gold_amt + std::to_string(k)).c_str()));
                typed = true;
            }
        if ((IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE)) && !st.gold_amt.empty()) {
            st.gold_amt.pop_back();
            typed = true;
        }
        if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) act = B_GOLD_GO;
        else if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_N)) act = B_GOLD;
        else if (!typed && cfg.pressed(ACT_INV)) { st.gold_open = false; st.gold_amt.clear(); return false; }
    } else {
        if (IsKeyPressed(KEY_ESCAPE) || cfg.pressed(ACT_INV)) return false;
        // port: _move, arrows walk the grid and step over to the worn pieces at the left edge
        int dx = (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D)) - (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A));
        int dy = (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S)) - (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W));
        if (dx || dy) {
            if (st.sel < 100) {
                int li = st.sel - st.page * PAGE, cx = li % COLS, cy = li / COLS;
                if (dx < 0 && cx == 0) st.sel = 100 + WORN[std::min(cy, 3)][1];
                else {
                    cx = ((cx + dx) % COLS + COLS) % COLS; cy = ((cy + dy) % 4 + 4) % 4;
                    st.sel = std::min(st.page * PAGE + cy * COLS + cx, slots_of(w) - 1);
                }
            } else {
                int s = st.sel - 100;
                for (int y = 0; y < 4; y++)
                    for (int x = 0; x < 2; x++) {
                        if (WORN[y][x] != s) continue;
                        if (dx > 0 && x == 1) st.sel = st.page * PAGE + y * COLS;
                        else st.sel = 100 + WORN[((y + dy) % 4 + 4) % 4][std::clamp(x + dx, 0, 1)];
                        y = 4; break;
                    }
            }
        }
        if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER) || IsKeyPressed(KEY_E) || IsKeyPressed(KEY_SPACE)) act = B_EQUIP;
        if (IsKeyPressed(KEY_U)) act = B_UPGRADE;
        if (IsKeyPressed(KEY_R)) act = B_REFORGE;
        if (IsKeyPressed(KEY_L)) act = B_LOCK;
        if (IsKeyPressed(KEY_X)) act = shift ? B_ALL : B_SELL;
        if (IsKeyPressed(KEY_J)) act = B_JUNK;
        if (IsKeyPressed(KEY_O)) act = B_SORT;
        if (IsKeyPressed(KEY_C)) act = B_CATALOG;
        if (IsKeyPressed(KEY_G)) act = B_TAB;
        if (IsKeyPressed(KEY_V)) act = B_VOID;
        if (IsKeyPressed(KEY_TAB)) st.ess_sel = (st.ess_sel + 1) % VOID_LORDS_N;
        if (IsKeyPressed(KEY_Q)) act = B_AEQ;
        if (IsKeyPressed(KEY_B) || IsKeyPressed(KEY_DELETE)) act = B_DROP;
        if (IsKeyPressed(KEY_H)) act = B_OFFHAND;
        if (IsKeyPressed(KEY_N)) act = B_GOLD;
        if (IsKeyPressed(KEY_RIGHT_BRACKET) || IsKeyPressed(KEY_PAGE_DOWN)) { st.page = std::min(pages_of(w) - 1, st.page + 1); if (st.sel < 100) st.sel = std::min(st.page * PAGE, slots_of(w) - 1); }
        if (IsKeyPressed(KEY_LEFT_BRACKET) || IsKeyPressed(KEY_PAGE_UP)) { st.page = std::max(0, st.page - 1); if (st.sel < 100) st.sel = std::min(st.page * PAGE, slots_of(w) - 1); }
        if (IsKeyPressed(KEY_F) && st.tab == 1) act = B_FUSE;
        if (IsKeyPressed(KEY_K)) act = st.tab == 1 ? B_SOCKET : st.tab == 2 ? B_IMPRINT : st.tab == 3 ? B_ATTUNE : act;
        if (IsKeyPressed(KEY_Z) && st.tab == 2) act = B_EXTRACT;
        if (IsKeyPressed(KEY_COMMA)) act = st.tab == 2 ? B_ASP_PREV : st.tab == 3 ? B_SET_PREV : act;
        if (IsKeyPressed(KEY_PERIOD)) act = st.tab == 2 ? B_ASP_NEXT : st.tab == 3 ? B_SET_NEXT : act;
        for (int k = 0; k < 9; k++)
            if (IsKeyPressed(KEY_ONE + k) && real_at(w, st.page * PAGE + k)) { st.sel = st.page * PAGE + k; act = B_EQUIP; }
    }
    const Gear* it = item_at(w, st.sel);
    bool has = it && real(*it);
    switch (act) {
    case B_EQUIP:
        if (st.sel >= 100) { if (is_guest) send("uneq", st.sel - 100); else w.unequip_item(st.sel - 100); }
        else if (has) { if (is_guest) send("eq", st.sel); else w.equip_inv_item(st.sel); }
        break;
    case B_SELL: if (st.sel < 100 && has) { if (is_guest) send("sell", st.sel); else w.sell_inv_item(st.sel); } break;
    case B_LOCK: if (has) { if (is_guest) send("lock", st.sel); else w.lock_item(st.sel); } break;
    case B_SORT: if (is_guest) send("sort"); else w.sort_inv(); st.sel = 0; break;
    case B_JUNK: if (is_guest) send("junk"); else w.sell_junk(); st.sel = 0; break;
    case B_ALL: if (is_guest) send("all"); else w.sell_all_inv(); st.sel = 0; break;
    case B_AEQ: if (is_guest) send("aeq"); else w.toggle_auto_equip(); break;
    case B_SFL: if (is_guest) send("sfl"); else w.toggle_bag_rule(true); break;
    case B_SWP: if (is_guest) send("swp"); else w.toggle_bag_rule(false); break;
    case B_UPGRADE: if (has) { if (is_guest) send("upg", st.sel); else w.upgrade_item(st.sel); } break;
    case B_REFORGE: if (has) { if (is_guest) send("ref", st.sel); else w.reforge_item(st.sel); } break;
    case B_TAB: st.tab = (st.tab + 1) % 4; break;
    case B_DRILL: if (has) { if (is_guest) send("drill", st.sel); else w.drill_socket(st.sel); } break;
    case B_UNSOCKET: if (has && st.sock >= 0) { if (is_guest) send("unsock", st.sel, st.sock); else w.unsocket_gem(st.sel, st.sock); } st.sock = -1; break;
    case B_SOCKET: if (has && !st.gem_sel.empty()) { if (is_guest) send("sock", st.sel, 0, st.gem_sel); else w.socket_gem(st.sel, st.gem_sel); } break;
    case B_FUSE: if (!st.gem_sel.empty()) { if (is_guest) send("fuse", 0, 0, st.gem_sel); else w.fuse_gems(st.gem_sel); } break;
    case B_EXTRACT: if (st.sel < 100 && has && asp_def(it->asp) && !it->lk) { if (is_guest) send("ext", st.sel); else w.extract_aspect(st.sel); } break;
    case B_IMPRINT:
        if (has && !w.hero.aspb.empty()) {
            int n = (int)w.hero.aspb.size();
            const std::string& ak = w.hero.aspb[(size_t)(((st.asp_sel % n) + n) % n)];
            if (is_guest) send("imp", st.sel, 0, ak); else w.imprint_aspect(st.sel, ak);
        }
        break;
    case B_ASP_PREV: st.asp_sel--; break;
    case B_ASP_NEXT: st.asp_sel++; break;
    case B_ATTUNE: {
        std::vector<std::string> kn = known_sets(w);
        int n = (int)kn.size();
        if (has && n > 0) {
            const std::string& sk = kn[(size_t)(((st.set_sel % n) + n) % n)];
            if (is_guest) send("att", st.sel, 0, sk); else w.attune_set(st.sel, sk);
        }
        break;
    }
    case B_SET_PREV: st.set_sel--; break;
    case B_SET_NEXT: st.set_sel++; break;
    case B_VOID: {
        int li = ess_of(w, st);
        if (has && can_void(w, *it, li)) { if (is_guest) send("void", st.sel, li); else w.infuse_void(st.sel, li); }
        break;
    }
    case B_OFFHAND: if (st.sel < 100 && has && dual_fits_off(*it)) { if (is_guest) send("off", st.sel); else w.equip_offhand(st.sel); } break;
    case B_DROP: if (st.sel < 100 && has && !it->lk) { if (is_guest) send("drop", st.sel); else w.drop_gift_gear(st.sel); } break;
    case B_GOLD: st.gold_open = !st.gold_open; st.gold_amt.clear(); break;
    case B_GOLD_GO: {
        int amt = std::min(std::atoi(st.gold_amt.c_str()), w.hero.gold);
        if (amt > 0) { if (is_guest) send("gold", amt); else w.drop_gift_gold(amt); st.gold_open = false; st.gold_amt.clear(); }
        break;
    }
    case B_CATALOG: { // the catalog opens at this piece (or the weapon in hand)
        const Gear& g = has ? *it : w.hero.gear[WEAPON];
        st.want_catalog = true;
        st.cat_kind = kind_of(g);
        st.cat_tier = g.tier;
        break;
    }
    default: break;
    }
    return true;
}
