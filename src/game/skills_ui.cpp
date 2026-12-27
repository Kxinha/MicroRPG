// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The screen of key T. port: skills.gd (draw, _abilities, _aug_chips, _talents, _book, key), drawn with
// the ui kit on Godot's 800 x 560 canvas. Clicks work like main.gd _click: the last button drawn under
// the mouse wins, so an Empower chip wins over its ability row.
#include "skills_ui.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include "hud.h"
#include "menus.h"
#include "ui.h"

namespace {
using ui::UI_DIM, ui::UI_GOLD, ui::UI_GREEN, ui::UI_LINE, ui::UI_NONE, ui::UI_RED, ui::UI_TEXT;

constexpr float W = 720, H = 520;
constexpr int TABS[3] = {1, 0, 2};                // the order of the tab buttons
const Color AUG_COL{199, 140, 255, 255};          // world.gd AUG_COL (0.78, 0.55, 1)

Color fc(float r, float g, float b, float a = 1) {
    return {(unsigned char)std::lround(r * 255), (unsigned char)std::lround(g * 255), (unsigned char)std::lround(b * 255),
            (unsigned char)std::lround(a * 255)};
}
Vector2 at(Rectangle r, float x, float y) { return {r.x + x, r.y + y}; }
Vector2 mid(Rectangle r) { return {r.x + r.width * 0.5f, r.y + r.height * 0.5f}; }
std::string points(int n) { return std::to_string(n) + (n == 1 ? " point" : " points"); }
std::string upper(std::string s) {
    for (char& c : s) c = (char)std::toupper((unsigned char)c);
    return s;
}
Color school_col(int s) { return {MAGIC_SCHOOLS[s].r, MAGIC_SCHOOLS[s].g, MAGIC_SCHOOLS[s].b, 255}; }
Color group_col(int g) { return {ATTR_GROUPS[g].r, ATTR_GROUPS[g].g, ATTR_GROUPS[g].b, 255}; }

// what a click asks for; drawing order decides, the last one under the mouse is kept
enum ClickKind { CL_NONE, CL_TAB, CL_ABILITY, CL_AUG, CL_ATTR_PICK, CL_ATTR, CL_SPELL_PICK, CL_SLOT };
struct Click { ClickKind kind = CL_NONE; int arg = 0; };

// port: main.gd _btn, and the click goes in c when the mouse is released over it
bool button(Click& c, Rectangle r, ClickKind kind, int arg, bool sel, Color accent) {
    bool hov = ui::btn(r, sel, accent);
    if (hov && IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) c = {kind, arg};
    return hov;
}

// port: skills.gd _aug_chips, the Empower pick of a row
void aug_chips(SkillsUI& st, Click& c, Rectangle b, int i) {
    for (int k = 0; k < aug_choices(i); k++) {
        Rectangle cr{b.x + 58 + (float)k * 79, b.y + 29, 75, 20};
        bool hov = button(c, cr, CL_AUG, i * 10 + k, false, AUG_COL);
        ui::box(cr, UI_NONE, AUG_COL, 5, 1);
        ui::t(at(cr, 0, 14), AUGS[k].name, 11, WHITE, cr.width, 1);
        if (hov) st.aug_hint = std::string(AUGS[k].name) + ": " + AUGS[k].text + ". Picking it again later stacks it.";
    }
}

// port: skills.gd _abilities, the 7 abilities with their ranks
void abilities(const World& w, const Art& art, const Settings& cfg, SkillsUI& st, Click& c, Rectangle r) {
    const std::string& cls = w.hero.cls;
    float x = r.x + 18, y = r.y + 50;
    for (int i = 0; i < AB_N; i++) {
        Rectangle b{x, y + (float)i * 56, W - 36, 52};
        int up = w.ab_up(i);
        bool known = w.ab_known(i), can = w.ab_can(i);
        button(c, b, CL_ABILITY, i, can, can ? UI_GOLD : UI_LINE);
        Rectangle ic{b.x + 5, b.y + 4, 44, 44};
        ui::grad(ic, fc(0.2f, 0.17f, 0.2f), fc(0.05f, 0.05f, 0.07f));
        draw_actor(art, icon_of(cls, i).c_str(), mid(ic), 40, known ? WHITE : fc(0.2f, 0.2f, 0.24f));
        ui::box(ic, UI_NONE, known ? UI_GOLD : UI_LINE, 5, 2);
        std::string key = cfg.key_name(BAR_ACTS[i]);
        ui::key(at(b, 58, 6), key, std::max(22.0f, 10.0f + (float)key.size() * 7));
        ui::t(at(b, std::max(86.0f, 74.0f + (float)key.size() * 7), 21), w.ab_name(i), 15, known ? UI_TEXT : UI_DIM);
        if (!known) ui::t(at(b, 0, 20), "learned at level " + std::to_string(spell_level(i - 1)), 12, UI_RED, b.width - 12, 2);
        int pend = known ? w.aug_pending(i) : 0;
        if (pend <= 0) {
            const char* text = i == 0 ? skill_text(cls) : i == 6 ? ult_text(cls) : spell_text(cls, i - 1);
            ui::t(at(b, 58, 36), text, 11, UI_DIM, 392);
        }
        if (!known) continue;
        std::string tag = aug_text(w, i);
        if (pend > 0) tag = (tag.empty() ? "" : tag + "   ") + "PICK AN EMPOWER";
        if (!tag.empty()) ui::t(at(b, 58, 21), tag, 11, AUG_COL, 392, 2);
        if (pend > 0) aug_chips(st, c, b, i);
        else
            ui::t(at(b, 58, 48), up > 0 ? "Now " + rank_text(up) : "Each rank: +12% power, +5% area, +6% time, -3.5% wait, -3% cost",
                  10, up > 0 ? UI_GREEN : ui::alpha(UI_DIM, 0.7f), 392);
        // ten ranks
        for (int k = 0; k < 10; k++)
            ui::box({b.x + 458 + (float)k * 11, b.y + 13, 9, 11}, k <= up ? UI_GOLD : fc(0.03f, 0.03f, 0.04f), fc(0.5f, 0.38f, 0.14f), 3);
        ui::t(at(b, 458, 42), "Rank " + std::to_string(up + 1) + " of 10", 11, UI_TEXT);
        if (up >= AB_MAX) {
            ui::t(at(b, 0, 32), "MAX", 14, UI_GOLD, b.width - 34, 2);
        } else {
            int cost = ab_cost(up);
            Rectangle pb{b.x + b.width - 108, b.y + 9, 98, 34};
            ui::grad(pb, can ? fc(0.62f, 0.43f, 0.1f) : fc(0.14f, 0.13f, 0.15f), can ? fc(0.32f, 0.2f, 0.03f) : fc(0.08f, 0.08f, 0.09f));
            ui::box(pb, UI_NONE, can ? UI_GOLD : UI_LINE, 5, 1);
            ui::t(at(pb, 0, 22), "+ " + points(cost), 13, can ? WHITE : UI_DIM, 98, 1);
        }
    }
    y += 7 * 56;
    auto ps = passive_of(cls);
    ui::t({x, y + 10}, std::string("Always on   ") + ps.first + ": " + ps.second, 11, class_color(cls), W - 36, 1);
    // port: world.gd AURAS
    const char* aura = cls == "Cleric"    ? "Aura of Life: Friends within 5 steps heal 1% of their life per second"
                       : cls == "Shaman"  ? "Aura of Wind: Friends within 5 steps attack 10% faster"
                       : cls == "Paladin" ? "Aura of Protection: Friends within 5 steps take 10% less damage"
                                          : nullptr;
    if (aura) ui::t({x, y + 25}, std::string("Aura   ") + aura, 11, UI_GREEN, W - 36, 1);
    if (!st.aug_hint.empty()) ui::t({x, y + 40}, st.aug_hint, 12, AUG_COL, W - 36, 1);
    else
        ui::t({x, y + 40}, "A point per level, ranks 6 to 10 cost two. Ranks 4, 7, 10: pick an Empower. Ranks 5, 10: one more minion.", 11,
              UI_DIM, W - 36, 1);
    st.aug_hint.clear();
}

// port: skills.gd _talents, the attributes on the left and the sub skills of the chosen one on the right
void attributes(const World& w, SkillsUI& st, Click& c, Rectangle r) {
    float x = r.x + 18, y = r.y + 50;
    float step = std::min(56.0f, 404.0f / ATTR_GROUP_N);
    for (int ai = 0; ai < ATTR_GROUP_N; ai++) {
        const AttrGroupDef& a = ATTR_GROUPS[ai];
        Color col = group_col(ai);
        Rectangle b{x, y + (float)ai * step, 206, step - 4};
        button(c, b, CL_ATTR_PICK, ai, st.attr == ai, col);
        ui::key(at(b, 10, 6), std::to_string(ai + 1), 20);
        ui::t(at(b, 38, 20), a.name, 15, col);
        int n = w.attr_points_in(ai);
        ui::t(at(b, 0, 20), std::to_string(n), 15, n > 0 ? UI_TEXT : UI_DIM, 194, 2);
        ui::t(at(b, 38, step - 13), a.words, 10, UI_DIM, 160);
    }
    const AttrGroupDef& g = ATTR_GROUPS[st.attr];
    Color gcol = group_col(st.attr);
    st.sub = std::clamp(st.sub, 0, g.count - 1);
    float rx = x + 220, rw = r.x + r.width - 18 - rx;
    int pts = w.hero.tp;
    ui::t({rx + 4, y + 18}, upper(g.name), 17, gcol);
    ui::t({rx, y + 18}, points(pts) + " to spend", 13, pts > 0 ? UI_GOLD : UI_DIM, rw - 4, 2);
    float rh = std::min(46.0f, 362.0f / (float)g.count);
    for (int si = 0; si < g.count; si++) {
        int id = g.first + si;
        int rk = w.attr_rank(id);
        bool can = w.attr_can(id);
        Rectangle b{rx, y + 30 + (float)si * rh, rw, rh - 4};
        if (button(c, b, CL_ATTR, id, si == st.sub, can ? gcol : UI_LINE)) st.sub = si;
        ui::t(at(b, 12, 17), ATTR_SUBS[id].name, 13, rk > 0 ? UI_TEXT : UI_DIM);
        std::string now = rk > 0 ? attr_words(id, rk) : "Rank 1: " + attr_words(id, 1);
        ui::t(at(b, 12, rh - 10), now, 10, rk > 0 ? UI_GREEN : ui::alpha(UI_DIM, 0.8f), rw - 56);
        for (int k = 0; k < ATTR_MAX; k++)
            ui::box({b.x + rw - 216 + (float)k * 9, b.y + 8, 7, 9}, k < rk ? gcol : fc(0.03f, 0.03f, 0.04f), ui::alpha(gcol, 0.45f), 2);
        if (rk >= ATTR_MAX) ui::t(at(b, 0, 21), "MAX", 13, UI_GOLD, rw - 10, 2);
        else ui::t(at(b, 0, 21), "+ " + std::to_string(attr_cost(rk)), 13, can ? WHITE : UI_DIM, rw - 10, 2);
    }
    ui::t({rx, r.y + r.height - 34}, "A point per level, 3 per ascension. Ranks 5 to 8 cost 2, ranks 9 and 10 cost 3.", 10, UI_DIM, rw, 1);
}

// port: skills.gd _book, every school spell in 7 rows; on the right the one picked, the 5 keys and the staff
void spellbook(const World& w, const Art& art, const Settings& cfg, SkillsUI& st, Click& c, Rectangle r) {
    float x = r.x + 18, y = r.y + 52;
    const auto& sl = w.hero.sl;
    auto on_key = [&](const std::string& id) {
        for (int k = 0; k < 5; k++)
            if (sl[(size_t)k] == id) return k;
        return -1;
    };
    for (int s = 0; s < SCHOOL_N; s++) {
        Color col = school_col(s);
        float ry = y + (float)s * 52;
        ui::t({x, ry + 20}, MAGIC_SCHOOLS[s].name, 14, col);
        int rk = w.attr_rank(MAGIC_SCHOOLS[s].attr_sub);
        ui::t({x, ry + 38}, rk > 0 ? "rank " + std::to_string(rk) : "no ranks", 10, rk > 0 ? UI_TEXT : UI_DIM);
        for (int n = 0; n < 4; n++) {
            int idx = s * 4 + n;
            const SchoolSpellDef& sp = MAGIC_SPELLS[idx];
            Rectangle cr{x + 84 + (float)n * 52, ry, 48, 48};
            bool known = w.knows_school_spell(sp.id);
            button(c, cr, CL_SPELL_PICK, idx, st.book_sel == idx, col);
            draw_actor(art, sp.icon, mid(cr), 40, known ? WHITE : fc(0.22f, 0.22f, 0.26f));
            if (!known) ui::t(at(cr, 0, 44), "R" + std::to_string(MAGIC_LEARN_AT[n]), 10, ui::alpha(col, 0.7f), 44, 2);
            int k = on_key(sp.id);
            if (k >= 0) ui::key(at(cr, 2, 2), cfg.key_name(BAR_ACTS[k + 1]), 18);
        }
    }
    // the picked spell
    float rx = x + 300, rw = r.x + r.width - 18 - rx;
    int sel = std::clamp(st.book_sel, 0, SCHOOL_SPELL_N - 1);
    const SchoolSpellDef& sp = MAGIC_SPELLS[sel];
    Color col = school_col(sp.school);
    bool known = w.knows_school_spell(sp.id);
    ui::box({rx, y, rw, 148}, fc(0.05f, 0.045f, 0.06f, 0.9f), ui::alpha(col, 0.6f), 6, 1);
    draw_actor(art, sp.icon, {rx + 34, y + 34}, 52, known ? WHITE : fc(0.35f, 0.35f, 0.4f));
    ui::t({rx + 68, y + 24}, upper(sp.name), 16, col);
    char info[96]; // port: magic.gd info
    std::snprintf(info, sizeof info, "%s school, %d %s, every %.1f s", MAGIC_SCHOOLS[sp.school].name, (int)std::ceil(w.school_spell_cost(sp.id)),
                  w.uses_fury() ? "fury" : "mana", (double)w.school_spell_wait(sp.id));
    ui::t({rx + 68, y + 44}, info, 11, UI_TEXT, rw - 76);
    ui::multiline({rx + 12, y + 82}, std::string(sp.words) + ".", ui::fs(12), rw - 24, 3, UI_TEXT);
    std::string how = known ? "KNOWN FOR GOOD"
                            : std::string("Learn it with a scroll, or ") + MAGIC_SCHOOLS[sp.school].name + " rank " +
                                  std::to_string(MAGIC_LEARN_AT[sp.tier]) + " in Attributes";
    ui::t({rx + 12, y + 136}, how, 11, known ? UI_GREEN : UI_RED, rw - 24);
    // the five keys
    float ky = y + 162;
    ui::t({rx, ky + 12}, "SPELL KEYS", 13, UI_GOLD);
    ui::t({rx, ky + 12}, known ? std::string("click a key to put ") + sp.name + " there" : "pick a known spell first", 10, UI_DIM, rw, 2);
    float kw = (rw - 4 * 6) / 5;
    for (int i = 0; i < 5; i++) {
        float kx = rx + (float)i * (kw + 6);
        Rectangle b{kx, ky + 22, kw, 70};
        const std::string& cur = sl[(size_t)i];
        button(c, b, CL_SLOT, known ? i * 64 + sel : -1, cur == sp.id, col);
        ui::key({mid(b).x - 14, b.y + 4}, cfg.key_name(BAR_ACTS[i + 1]), 28);
        if (cur == "-") {
            ui::t(at(b, 0, 50), "EMPTY", 11, UI_DIM, kw, 1);
        } else if (cur.empty()) {
            bool ck = w.ab_known(i + 1);
            draw_actor(art, icon_of(w.hero.cls, i + 1).c_str(), {mid(b).x, mid(b).y + 8}, 34, ck ? WHITE : fc(0.25f, 0.25f, 0.3f));
            ui::t(at(b, 0, 66), "class", 9, UI_DIM, kw, 1);
        } else {
            int ci = magic_find(cur);
            if (ci >= 0) {
                draw_actor(art, MAGIC_SPELLS[ci].icon, {mid(b).x, mid(b).y + 8}, 34, WHITE);
                ui::t(at(b, 0, 66), MAGIC_SPELLS[ci].name, 9, school_col(MAGIC_SPELLS[ci].school), kw, 1);
            }
        }
        Rectangle cb{kx, ky + 96, kw, 20}, eb{kx, ky + 120, kw, 20};
        button(c, cb, CL_SLOT, i * 64 + MAGIC_CLASS_SPELL, cur.empty(), UI_LINE);
        ui::t(at(cb, 0, 14), "Class", 11, !cur.empty() ? UI_TEXT : UI_DIM, kw, 1);
        button(c, eb, CL_SLOT, i * 64 + MAGIC_EMPTY_SLOT, cur == "-", UI_LINE);
        ui::t(at(eb, 0, 14), "Empty", 11, cur != "-" ? UI_TEXT : UI_DIM, kw, 1);
    }
    // the staff (keys 6, 7, 8 in this build)
    float sy = ky + 156;
    const Gear& wp = w.hero.gear[WEAPON];
    std::vector<std::string> sps = magic_is_staff(wp.kind) ? magic_staff_spells(wp) : std::vector<std::string>{};
    if (sps.empty()) {
        ui::t({rx, sy + 12}, "A Staff, Wand or Scepter in hand adds its 3 spells on 6, 7, 8, 20% stronger.", 11, UI_DIM, rw);
    } else {
        int ss = magic_staff_school(wp);
        ui::t({rx, sy + 12}, "YOUR " + upper(wp.kind) + "  (6, 7, 8)", 12, ss >= 0 ? school_col(ss) : UI_GOLD);
        std::string names;
        for (const std::string& id : sps) {
            int k = magic_find(id);
            if (k < 0) continue;
            if (!names.empty()) names += ", ";
            names += MAGIC_SPELLS[k].name;
        }
        ui::t({rx, sy + 30}, names, 11, UI_TEXT, rw);
    }
    ui::multiline({rx, sy + 56},
                  "Scrolls drop from bosses, elites and chests, and the Market sells them. Read one and the spell is yours for good. "
                  "Schools ranks teach at 1, 4, 7 and 10.",
                  ui::fs(10), rw, 4, UI_DIM);
}
} // namespace

bool draw_skills_screen(World& w, const Art& art, const Settings& cfg, SkillsUI& st, int sw, int sh, bool just_opened, NetSession* net) {
    bool is_guest = net && net->running && !net->is_host;
    auto do_ab = [&](int idx) { if (is_guest) net->send_bag_act(w, "ab", idx); else w.upgrade_ability(idx); };
    auto do_aug = [&](int idx) { if (is_guest) net->send_bag_act(w, "aug", idx); else w.pick_aug(idx); };
    auto do_attr = [&](int idx) { if (is_guest) net->send_bag_act(w, "attr", idx); else w.spend_attr(idx); };
    auto do_slot = [&](int code) { if (is_guest) net->send_bag_act(w, "slot", code); else w.set_spell_slot(code); };
    // port: skills.gd key; the T key that opened the screen does not close it on the same frame
    if (!just_opened) {
        if (IsKeyPressed(KEY_ESCAPE) || cfg.pressed(ACT_SKILLS)) return false;
        int ti = st.tab == 1 ? 0 : st.tab == 0 ? 1 : 2;
        if (IsKeyPressed(KEY_TAB) || IsKeyPressed(KEY_RIGHT)) st.tab = TABS[(ti + 1) % 3];
        else if (IsKeyPressed(KEY_LEFT)) st.tab = TABS[(ti + 2) % 3];
        else if (st.tab == 2) {
            for (int k = 1; k <= 5; k++)
                if (cfg.pressed(BAR_ACTS[k])) do_slot((k - 1) * 64 + st.book_sel);
            bool upk = IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W), downk = IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S);
            if (upk || downk) st.book_sel = ((st.book_sel + (upk ? -4 : 4)) % SCHOOL_SPELL_N + SCHOOL_SPELL_N) % SCHOOL_SPELL_N;
        } else if (st.tab == 0) {
            for (int k = 0; k < ATTR_GROUP_N && k < 9; k++)
                if (IsKeyPressed(KEY_ONE + k)) { st.attr = k; st.sub = 0; }
            const AttrGroupDef& g = ATTR_GROUPS[st.attr];
            if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W)) st.sub = std::max(0, st.sub - 1);
            else if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S)) st.sub = std::min(g.count - 1, st.sub + 1);
            else if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER) || IsKeyPressed(KEY_SPACE)) do_attr(g.first + st.sub);
        } else {
            for (int i = 0; i < AB_N; i++)
                if (cfg.pressed(BAR_ACTS[i])) do_ab(i);
        }
    }

    // port: skills.gd draw
    Rectangle r{(float)sw * 0.5f - W * 0.5f, (float)sh * 0.5f - H * 0.5f, W, H};
    const char* names[3] = {"ATTRIBUTES", "ABILITIES", "SPELLBOOK"};
    ui::panel(r, names[st.tab], UI_GOLD, 0.55f);
    Click c;
    int ap = w.ab_points(), tp = w.hero.tp;
    int known = 0;
    for (int i = 0; i < SCHOOL_SPELL_N; i++) known += w.knows_school_spell(MAGIC_SPELLS[i].id) ? 1 : 0;
    const char* labels[3] = {"Abilities", "Attributes", "Spellbook"};
    for (int i = 0; i < 3; i++) {
        Rectangle b{r.x + r.width - 498 + (float)i * 164, r.y + 9, 156, 30};
        int t = TABS[i];
        button(c, b, CL_TAB, t, st.tab == t, UI_GOLD);
        ui::t(at(b, 10, 20), labels[i], 14, UI_TEXT);
        int n = i == 0 ? ap : tp;
        std::string note = i < 2 ? points(n) : std::to_string(known) + " known";
        ui::t(at(b, 0, 20), note, 12, i < 2 && n > 0 ? UI_GOLD : UI_DIM, 146, 2);
    }
    if (st.tab == 1) abilities(w, art, cfg, st, c, r);
    else if (st.tab == 2) spellbook(w, art, cfg, st, c, r);
    else attributes(w, st, c, r);
    std::string foot = st.tab == 0   ? "1 to " + std::to_string(ATTR_GROUP_N) + " attribute, Up Down and Enter, or click"
                       : st.tab == 1 ? "Click or the ability keys raise a rank"
                                     : "Click a spell, then a key. Spell keys put it there too";
    ui::t({r.x, r.y + r.height - 12}, foot + "   |   TAB changes page   |   " + cfg.key_name(ACT_SKILLS) + " or ESC closes", 11, UI_DIM, W, 1);

    // the click of this frame (main.gd _click)
    switch (c.kind) {
    case CL_TAB: st.tab = c.arg; break;
    case CL_ABILITY: do_ab(c.arg); break;
    case CL_AUG: do_aug(c.arg); break;
    case CL_ATTR_PICK: st.attr = std::clamp(c.arg, 0, ATTR_GROUP_N - 1); st.sub = 0; break;
    case CL_ATTR: do_attr(c.arg); break;
    case CL_SPELL_PICK: st.book_sel = c.arg; break;
    case CL_SLOT: if (c.arg >= 0) do_slot(c.arg); break;
    case CL_NONE: break;
    }
    return true;
}
