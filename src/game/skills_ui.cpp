#include "skills_ui.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include "menus.h"

namespace {
const Color UI_BG{15, 14, 18, 245}, UI_CARD{28, 26, 33, 245}, UI_HOVER{51, 41, 31, 250}, UI_LINE{82, 69, 51, 255};
const Color UI_TEXT{242, 237, 224, 255}, UI_DIM{173, 163, 145, 255};
const Color UI_GOLD{255, 209, 82, 255}, UI_GREEN{102, 235, 140, 255}, UI_RED{255, 102, 107, 255};
const Color AUG_COL{199, 140, 255, 255};

constexpr float W = 720.0f, H = 520.0f;

Color alpha(Color c, float a) { c.a = (unsigned char)std::clamp(a * 255.0f, 0.0f, 255.0f); return c; }
bool hovered(Rectangle r) { return CheckCollisionPointRec(GetMousePosition(), r); }
bool clicked(Rectangle r) { return hovered(r) && IsMouseButtonReleased(MOUSE_BUTTON_LEFT); }

void txt(float x, float y, const std::string& s, int sz, Color c, float w = -1, int al = 0) {
    int tw = MeasureText(s.c_str(), sz);
    float tx = (w > 0 && al == 1) ? x + (w - (float)tw) * 0.5f : (w > 0 && al == 2) ? x + w - (float)tw : x;
    DrawText(s.c_str(), (int)tx, (int)y, sz, c);
}

void box(Rectangle r, Color bg, Color line = {0, 0, 0, 0}, float rad = 5, float bw = 1) {
    float k = std::min(1.0f, rad * 2.0f / std::max(1.0f, std::min(r.width, r.height)));
    if (bg.a) DrawRectangleRounded(r, k, 4, bg);
    if (line.a) DrawRectangleRoundedLinesEx(r, k, 4, bw, line);
}

void key_cap(float x, float y, const std::string& k, float min_w = 22.0f) {
    float w = std::max(min_w, (float)MeasureText(k.c_str(), 11) + 10.0f);
    Rectangle r{x, y, w, 18};
    box(r, Color{40, 36, 44, 255}, UI_LINE, 4);
    txt(r.x, r.y + 4, k, 11, UI_GOLD, w, 1);
}

bool btn(Rectangle r, bool sel, Color col) {
    bool h = hovered(r);
    box(r, (h || sel) ? UI_HOVER : UI_CARD, (h || sel) ? col : UI_LINE, 5, (h || sel) ? 2.0f : 1.0f);
    return clicked(r);
}

std::string icon_of(const std::string& cls, int i) {
    if (i == 0) return "sp_e_" + cls;
    if (i == 6) return "sp_f_" + cls;
    return spell_icon(cls, i - 1);
}

const char* skill_desc(const std::string& c) {
    if (c == "Warrior") return "Spin and cut everyone around, then taunt them to you";
    if (c == "Rogue") return "Dash through the shadows with a deadly stab that poisons";
    if (c == "Mage") return "Arcane bolts fly in every direction, one more per rank";
    if (c == "Paladin") return "Heal yourself and your friends, take no damage for a moment";
    if (c == "Ranger") return "Three arrows at once, five from rank 5";
    if (c == "Shaman") return "A totem that shoots, heals friends and makes them hit 15% harder";
    if (c == "Summoner") return "Raise a skeleton that fights until it is slain, 6 at most";
    return "Heal every friend nearby, now and for 4 more seconds";
}

const char* ult_desc(const std::string& c) {
    if (c == "Warrior") return "Split the earth and crush everyone near";
    if (c == "Rogue") return "Strike the 10 closest enemies, even behind walls, and poison all";
    if (c == "Mage") return "Meteors fall on the 8 closest enemies and leave burning ground";
    if (c == "Paladin") return "Raise the fallen, heal 60% and shield the whole party";
    if (c == "Ranger") return "Arrows fly in every direction, then rain around you for 6 s";
    if (c == "Shaman") return "Four spirit totems rise around you";
    if (c == "Summoner") return "Six more skeletons rise and fight until slain";
    return "Raise the fallen, heal everyone fully, Rage and Renew for all";
}

const char* passive_line(const std::string& c) {
    if (c == "Warrior") return "Always on   Blood Rage: +40% damage as life drops";
    if (c == "Rogue") return "Always on   Backstab: +60% to stunned/unaware, +35% to poisoned";
    if (c == "Mage") return "Always on   Shatter: +50% to burning, frozen or slowed; hits ignite";
    if (c == "Paladin") return "Always on   Righteous Blow: every 4th hit doubles and heals";
    if (c == "Ranger") return "Always on   Long Shot: up to +40% damage at range";
    if (c == "Shaman") return "Always on   Static: every 5th hit arcs lightning to two foes";
    if (c == "Summoner") return "Always on   Soul Eater: every kill restores 6% mana";
    return "Always on   Grace: every 3rd hit heals";
}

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

std::string rank_line(int up) {
    char b[128];
    std::snprintf(b, sizeof b, "Now +%d%% power, +%d%% area, +%d%% time, -%d%% wait, -%d%% cost",
                  (int)std::lround((ab_pow_of(up) - 1) * 100), (int)std::lround((ab_area_of(up) - 1) * 100),
                  (int)std::lround((ab_time_of(up) - 1) * 100), (int)std::lround((1 - ab_wait_of(up)) * 100),
                  (int)std::lround((1 - ab_cost_of(up)) * 100));
    return b;
}

void draw_abilities_tab(World& w, const Art& art, const Settings& cfg, SkillsUI& ui, Rectangle r) {
    const std::string& cls = w.hero.cls;
    float x = r.x + 18, y = r.y + 50;
    ui.aug_hint.clear();
    for (int i = 0; i < AB_N; i++) {
        Rectangle b{x, y + (float)i * 56.0f, W - 36.0f, 52};
        int up = w.ab_up(i);
        bool known = w.ab_known(i), can = w.ab_can(i);
        int pend = known ? w.aug_pending(i) : 0;

        // check Empower chips first so clicking a chip does not also trigger row rank-up
        bool chip_hit = false;
        if (pend > 0) {
            int ch_n = aug_choices(i);
            for (int c = 0; c < ch_n; c++) {
                Rectangle cr{b.x + 58 + (float)c * 78.0f, b.y + 28, 74, 20};
                if (hovered(cr)) {
                    ui.aug_hint = std::string(AUGS[c].name) + ": " + AUGS[c].text + ". Picking it again stacks it.";
                    if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) { w.pick_aug(i * 10 + c); chip_hit = true; }
                }
            }
        }
        bool row_hov = hovered(b);
        if (row_hov) ui.ab_sel = i;
        box(b, (row_hov || ui.ab_sel == i) ? UI_HOVER : UI_CARD, can ? UI_GOLD : ((row_hov || ui.ab_sel == i) ? UI_GOLD : UI_LINE), 5, (can || ui.ab_sel == i) ? 2.0f : 1.0f);
        if (!chip_hit && row_hov && IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) w.upgrade_ability(i);

        Rectangle ic{b.x + 5, b.y + 4, 44, 44};
        DrawRectangleGradientV((int)ic.x, (int)ic.y, (int)ic.width, (int)ic.height, Color{50, 43, 52, 255}, Color{13, 13, 18, 255});
        draw_actor(art, icon_of(cls, i).c_str(), {ic.x + 22, ic.y + 22}, 40.0f, known ? WHITE : Color{52, 52, 62, 255});
        box(ic, {0, 0, 0, 0}, known ? UI_GOLD : UI_LINE, 5, 2);

        std::string ks = cfg.key_name(BAR_ACTS[i]);
        key_cap(b.x + 58, b.y + 6, ks);
        float nx = b.x + std::max(86.0f, 70.0f + (float)MeasureText(ks.c_str(), 11));
        txt(nx, b.y + 8, w.ab_name(i), 14, known ? UI_TEXT : UI_DIM);

        if (!known) {
            txt(b.x, b.y + 10, "learned at level " + std::to_string(spell_level(i - 1)), 12, UI_RED, b.width - 12, 2);
            txt(b.x + 58, b.y + 28, spell_text(cls, i - 1), 10, UI_DIM);
            continue;
        }
        std::string tag = aug_text(w, i);
        if (pend > 0) tag = (tag.empty() ? "" : tag + "  ") + "PICK AN EMPOWER";
        if (!tag.empty()) txt(b.x + 58, b.y + 8, tag, 10, AUG_COL, 392, 2);

        if (pend > 0) {
            int ch_n = aug_choices(i);
            for (int c = 0; c < ch_n; c++) {
                Rectangle cr{b.x + 58 + (float)c * 78.0f, b.y + 28, 74, 20};
                box(cr, hovered(cr) ? Color{85, 52, 120, 255} : Color{36, 26, 48, 255}, AUG_COL, 4, 1);
                txt(cr.x, cr.y + 5, AUGS[c].name, 10, WHITE, cr.width, 1);
            }
        } else {
            const char* desc = (i == 0) ? skill_desc(cls) : (i == 6) ? ult_desc(cls) : spell_text(cls, i - 1);
            txt(b.x + 58, b.y + 25, desc, 10, UI_DIM);
            txt(b.x + 58, b.y + 38, up > 0 ? rank_line(up) : "Each rank: +12% power, +5% area, +6% time, -3.5% wait, -3% cost",
                10, up > 0 ? UI_GREEN : alpha(UI_DIM, 0.7f));
        }
        // 10 rank pips
        for (int k = 0; k < 10; k++) {
            Rectangle pr{b.x + 458 + (float)k * 11, b.y + 13, 9, 11};
            box(pr, k <= up ? UI_GOLD : Color{8, 8, 10, 255}, Color{128, 97, 36, 255}, 3);
        }
        txt(b.x + 458, b.y + 30, "Rank " + std::to_string(up + 1) + " of 10", 11, UI_TEXT);

        if (up >= AB_MAX) {
            txt(b.x, b.y + 19, "MAX", 14, UI_GOLD, b.width - 26, 2);
        } else {
            int c = ab_cost(up);
            Rectangle pb{b.x + b.width - 106, b.y + 9, 96, 34};
            DrawRectangleGradientV((int)pb.x, (int)pb.y, (int)pb.width, (int)pb.height,
                                   can ? Color{158, 110, 26, 255} : Color{36, 33, 38, 255},
                                   can ? Color{82, 51, 8, 255} : Color{20, 20, 23, 255});
            box(pb, {0, 0, 0, 0}, can ? UI_GOLD : UI_LINE, 5, 1);
            txt(pb.x, pb.y + 11, "+ " + std::to_string(c) + (c == 1 ? " pt" : " pts"), 12, can ? WHITE : UI_DIM, pb.width, 1);
        }
    }
    float fy = y + 7 * 56.0f + 4;
    txt(x, fy, passive_line(cls), 11, class_color(cls), W - 36.0f, 1);
    std::string hint = ui.aug_hint.empty()
        ? "1 point/level, ranks 6-10 cost 2. Ranks 4, 7, 10: Empower. Ranks 5, 10: +1 minion/totem."
        : ui.aug_hint;
    txt(x, fy + 18, hint, 11, ui.aug_hint.empty() ? UI_DIM : AUG_COL, W - 36.0f, 1);
}

void draw_attributes_tab(World& w, SkillsUI& ui, Rectangle r) {
    float x = r.x + 18, y = r.y + 50;
    float step = std::min(56.0f, 408.0f / (float)ATTR_GROUP_N);
    for (int ai = 0; ai < ATTR_GROUP_N; ai++) {
        const AttrGroupDef& a = ATTR_GROUPS[ai];
        Color col{a.r, a.g, a.b, 255};
        Rectangle b{x, y + (float)ai * step, 208, step - 4.0f};
        if (btn(b, ui.attr == ai, col)) { ui.attr = ai; ui.sub = 0; }
        key_cap(b.x + 8, b.y + 6, std::to_string(ai + 1), 20);
        txt(b.x + 34, b.y + 7, a.name, 14, col);
        int pts = w.attr_points_in(ai);
        txt(b.x, b.y + 7, std::to_string(pts), 14, pts > 0 ? UI_TEXT : UI_DIM, 196, 2);
        txt(b.x + 34, b.y + step - 19, a.words, 10, UI_DIM);
    }

    const AttrGroupDef& at = ATTR_GROUPS[ui.attr];
    Color acol{at.r, at.g, at.b, 255};
    ui.sub = std::clamp(ui.sub, 0, at.count - 1);
    float rx = x + 222.0f, rw = r.x + r.width - 18.0f - rx;
    std::string title = at.name;
    for (char& ch : title) ch = (char)std::toupper((unsigned char)ch);
    txt(rx + 4, y + 4, title, 16, acol);
    std::string pstr = std::to_string(w.hero.tp) + (w.hero.tp == 1 ? " point to spend" : " points to spend");
    txt(rx, y + 6, pstr, 13, w.hero.tp > 0 ? UI_GOLD : UI_DIM, rw - 4, 2);

    float rh = std::min(46.0f, 368.0f / (float)at.count);
    for (int si = 0; si < at.count; si++) {
        int id = at.first + si;
        const AttrSubDef& s = ATTR_SUBS[id];
        int rk = w.attr_rank(id);
        bool can = w.attr_can(id);
        Rectangle b{rx, y + 28 + (float)si * rh, rw, rh - 4.0f};
        if (hovered(b)) ui.sub = si;
        if (btn(b, ui.sub == si, can ? acol : UI_LINE)) w.spend_attr(id);
        txt(b.x + 10, b.y + 5, s.name, 13, rk > 0 ? UI_TEXT : UI_DIM);
        std::string now = rk > 0 ? attr_words(id, rk) : "Rank 1: " + attr_words(id, 1);
        txt(b.x + 10, b.y + rh - 18, now, 10, rk > 0 ? UI_GREEN : alpha(UI_DIM, 0.8f));
        for (int k = 0; k < ATTR_MAX; k++) {
            Rectangle pr{b.x + rw - 178 + (float)k * 9, b.y + 7, 7, 9};
            box(pr, k < rk ? acol : Color{8, 8, 10, 255}, alpha(acol, 0.45f), 2);
        }
        if (rk >= ATTR_MAX) txt(b.x, b.y + 9, "MAX", 13, UI_GOLD, rw - 10, 2);
        else txt(b.x, b.y + 9, "+ " + std::to_string(attr_cost(rk)), 13, can ? WHITE : UI_DIM, rw - 10, 2);
    }
    txt(rx, r.y + r.height - 42, "1 point/level. Ranks 5-8 cost 2, ranks 9-10 cost 3.", 10, UI_DIM, rw, 1);
}

void draw_spellbook_tab(World& w, const Art& art, SkillsUI& ui, Rectangle r) {
    float x = r.x + 16.0f, y = r.y + 50.0f;
    // Top row: current 5 spell keys
    txt(x, y + 4.0f, "KEYS 1-5:", 11, UI_DIM);
    for (int i = 0; i < 5; i++) {
        Rectangle kb{x + 70.0f + (float)i * 124.0f, y, 118.0f, 32.0f};
        const std::string& sid = w.hero.sl[(size_t)i];
        std::string nm = sid.empty() ? std::string(spell_name(w.hero.cls, i))
                       : (sid == "-") ? "(empty)"
                       : (magic_find(sid) >= 0 ? std::string(MAGIC_SPELLS[magic_find(sid)].name) : sid);
        Color col = sid.empty() ? UI_DIM : (sid == "-" ? UI_LINE : UI_GOLD);
        if (btn(kb, false, UI_GOLD)) {
            int sel_idx = std::clamp(ui.sb_sel, 0, SCHOOL_SPELL_N - 1);
            if (w.knows_school_spell(MAGIC_SPELLS[sel_idx].id)) w.set_spell_slot(i * 64 + sel_idx);
        }
        key_cap(kb.x + 4.0f, kb.y + 7.0f, std::to_string(i + 1), 18.0f);
        txt(kb.x + 26.0f, kb.y + 10.0f, nm, 10, col);
    }

    // 7 schools x 4 spells grid
    float gy = y + 42.0f;
    for (int s = 0; s < SCHOOL_N; s++) {
        const SchoolDef& sc = MAGIC_SCHOOLS[s];
        Color scol{sc.r, sc.g, sc.b, 255};
        float ry = gy + (float)s * 44.0f;
        txt(x, ry + 12.0f, sc.name, 12, scol);
        char rk[16];
        std::snprintf(rk, sizeof rk, "R%d", w.attr_rank(sc.attr_sub));
        txt(x + 56.0f, ry + 13.0f, rk, 10, UI_DIM);
        for (int t = 0; t < 4; t++) {
            int idx = s * 4 + t;
            const SchoolSpellDef& sp = MAGIC_SPELLS[idx];
            bool known = w.knows_school_spell(sp.id);
            bool sel = (ui.sb_sel == idx);
            Rectangle cb{x + 84.0f + (float)t * 150.0f, ry, 144.0f, 38.0f};
            if (btn(cb, sel, known ? scol : UI_LINE)) ui.sb_sel = idx;
            draw_actor(art, sp.icon, {cb.x + 20.0f, cb.y + 19.0f}, 26.0f, known ? WHITE : Color{60, 60, 70, 180});
            txt(cb.x + 38.0f, cb.y + 6.0f, sp.name, 11, known ? scol : UI_DIM);
            char req[24];
            if (known) std::snprintf(req, sizeof req, "%.0f mp  %.1fs", (double)w.school_spell_cost(sp.id), (double)w.school_spell_wait(sp.id));
            else std::snprintf(req, sizeof req, "Rank %d or scroll", MAGIC_LEARN_AT[t]);
            txt(cb.x + 38.0f, cb.y + 22.0f, req, 9, UI_DIM);
        }
    }

    // Selected spell footer info
    int sel_idx = std::clamp(ui.sb_sel, 0, SCHOOL_SPELL_N - 1);
    const SchoolSpellDef& sp = MAGIC_SPELLS[sel_idx];
    const SchoolDef& sc = MAGIC_SCHOOLS[sp.school];
    Color scol{sc.r, sc.g, sc.b, 255};
    float fy = r.y + r.height - 96.0f;
    box({x, fy, W - 32.0f, 44.0f}, UI_CARD, scol, 5, 1);
    txt(x + 10.0f, fy + 6.0f, std::string(sp.name) + " (" + sc.name + ")", 13, scol);
    txt(x + 10.0f, fy + 24.0f, sp.words, 11, UI_TEXT);
    txt(x, fy + 8.0f, w.knows_school_spell(sp.id) ? "Press 1-5 to equip, C for class spell" : "Locked (learn via School rank or scroll)", 10, UI_GOLD, W - 44.0f, 2);
}
} // namespace

bool draw_skills_screen(World& w, const Art& art, const Settings& cfg, SkillsUI& ui, int sw, int sh, bool just_opened) {
    if (!just_opened) {
        if (IsKeyPressed(KEY_ESCAPE) || cfg.pressed(ACT_SKILLS)) return false;
        if (IsKeyPressed(KEY_TAB)) ui.tab = (ui.tab + 1) % 3;
        if (ui.tab == 0) {
            if (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_RIGHT)) ui.tab = (ui.tab + 1) % 3;
            for (int k = 0; k < ATTR_GROUP_N; k++)
                if (IsKeyPressed(KEY_ONE + k)) { ui.attr = k; ui.sub = 0; }
            const AttrGroupDef& at = ATTR_GROUPS[ui.attr];
            if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W)) ui.sub = std::max(0, ui.sub - 1);
            if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S)) ui.sub = std::min(at.count - 1, ui.sub + 1);
            if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER) || IsKeyPressed(KEY_SPACE))
                w.spend_attr(at.first + ui.sub);
        } else if (ui.tab == 1) {
            if (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_RIGHT)) ui.tab = (ui.tab + 1) % 3;
            if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W)) ui.ab_sel = std::max(0, ui.ab_sel - 1);
            if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S)) ui.ab_sel = std::min(AB_N - 1, ui.ab_sel + 1);
            if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER) || IsKeyPressed(KEY_KP_ADD))
                w.upgrade_ability(ui.ab_sel);
            // Empower picks with 1..5 when pending on selected ability, else bound ability keys raise rank
            if (w.aug_pending(ui.ab_sel) > 0) {
                for (int c = 0; c < aug_choices(ui.ab_sel); c++)
                    if (IsKeyPressed(KEY_ONE + c)) w.pick_aug(ui.ab_sel * 10 + c);
            } else {
                for (int i = 0; i < AB_N; i++)
                    if (cfg.pressed(BAR_ACTS[i])) { ui.ab_sel = i; w.upgrade_ability(i); }
            }
        } else {
            if (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A)) ui.sb_sel = (ui.sb_sel + SCHOOL_SPELL_N - 1) % SCHOOL_SPELL_N;
            if (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D)) ui.sb_sel = (ui.sb_sel + 1) % SCHOOL_SPELL_N;
            if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W)) ui.sb_sel = (ui.sb_sel + SCHOOL_SPELL_N - 4) % SCHOOL_SPELL_N;
            if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S)) ui.sb_sel = (ui.sb_sel + 4) % SCHOOL_SPELL_N;
            for (int k = 0; k < 5; k++) {
                if (IsKeyPressed(KEY_ONE + k)) w.set_spell_slot(k * 64 + ui.sb_sel);
            }
            if (IsKeyPressed(KEY_C)) {
                for (int k = 0; k < 5; k++) w.set_spell_slot(k * 64 + MAGIC_CLASS_SPELL);
            }
        }
    }

    DrawRectangle(0, 0, sw, sh, Color{0, 0, 0, 145});
    Rectangle r{(float)sw * 0.5f - W * 0.5f, (float)sh * 0.5f - H * 0.5f, W, H};
    box(r, UI_BG, UI_GOLD, 6, 2);
    txt(r.x + 18, r.y + 13, ui.tab == 1 ? "ABILITIES" : ui.tab == 0 ? "ATTRIBUTES" : "SPELLBOOK", 20, UI_GOLD);

    int ap = w.ab_points(), tp = w.hero.tp;
    int kn = 0;
    for (int i = 0; i < SCHOOL_SPELL_N; i++) if (w.knows_school_spell(MAGIC_SPELLS[i].id)) kn++;
    const char* tnames[3] = {"Abilities", "Attributes", "Spellbook"};
    const int tvals[3] = {1, 0, 2};
    const int tpts[3] = {ap, tp, kn};
    for (int i = 0; i < 3; i++) {
        Rectangle tb{r.x + r.width - 432 + (float)i * 140, r.y + 9, 134, 30};
        if (btn(tb, ui.tab == tvals[i], UI_GOLD)) ui.tab = tvals[i];
        txt(tb.x + 8, tb.y + 8, tnames[i], 12, UI_TEXT);
        std::string note = (i == 2) ? (std::to_string(kn) + "/28") : (std::to_string(tpts[i]) + (tpts[i] == 1 ? " pt" : " pts"));
        txt(tb.x, tb.y + 9, note, 11, (i < 2 && tpts[i] > 0) ? UI_GOLD : UI_DIM, 126, 2);
    }

    if (ui.tab == 1) draw_abilities_tab(w, art, cfg, ui, r);
    else if (ui.tab == 0) draw_attributes_tab(w, ui, r);
    else draw_spellbook_tab(w, art, ui, r);

    std::string foot = (ui.tab == 0)
        ? "1-8 attribute, Up/Down + Enter or click   |   TAB switches page   |   " + cfg.key_name(ACT_SKILLS) + " or ESC closes"
        : (ui.tab == 2)
        ? "Arrows pick spell, 1-5 equip, C reset to class   |   TAB switches page   |   " + cfg.key_name(ACT_SKILLS) + " or ESC closes"
        : "Click or ability keys raise rank   |   TAB switches page   |   " + cfg.key_name(ACT_SKILLS) + " or ESC closes";
    txt(r.x, r.y + r.height - 20, foot, 11, UI_DIM, W, 1);
    return true;
}
