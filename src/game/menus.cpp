// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later

#include "menus.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include "hud.h"
#include "ui.h"

using namespace ui;

namespace {
const Color EMBER_COL{255, 158, 64, 255};   // Color(1.0, 0.62, 0.25)
const Color DAILY_COL{255, 82, 97, 255};    // Color(1.0, 0.32, 0.38)

const char* role_of(const std::string& c) {
    if (c == "Warrior" || c == "Paladin") return "TANK";
    if (c == "Cleric") return "HEALER";
    if (c == "Shaman") return "SUPPORT";
    return "DAMAGE";
}
// port: main.gd _role_col
Color role_col(const std::string& c) {
    std::string r = role_of(c);
    if (r == "TANK") return {115, 179, 255, 255};
    if (r == "HEALER" || r == "SUPPORT") return UI_GREEN;
    return UI_RED;
}
} // namespace

// port: world.gd PASSIVES (name, text)
std::pair<const char*, const char*> passive_of(const std::string& c) {
    if (c == "Warrior") return {"Blood Rage", "The more life you lose, the harder you hit, up to +40%"};
    if (c == "Rogue") return {"Backstab", "+60% damage to enemies that are stunned or did not see you, +35% to poisoned ones"};
    if (c == "Mage") return {"Shatter", "+50% damage to enemies that burn, freeze or are slowed. Your hits set them on fire"};
    if (c == "Paladin") return {"Righteous Blow", "Every 4th hit is doubled and heals the party near you"};
    if (c == "Ranger") return {"Long Shot", "The farther the enemy, the harder you hit, up to +40%"};
    if (c == "Shaman") return {"Static", "Every 5th hit throws lightning at two more enemies"};
    if (c == "Summoner") return {"Soul Eater", "Every kill, yours or of your minions, gives back 6% of your mana"};
    return {"Grace", "Every 3rd hit heals the most hurt hero near you"};
}

std::string mode_name(const std::string& m) {
    return m == "TRIAL" ? "Trial" : m == "HARD" ? "Hard" : m == "DAILY" ? "Daily" : "Endless";
}

namespace {
Vector2 at(Rectangle r, float x, float y) { return {r.x + x, r.y + y}; }
} // namespace

// port: main.gd CLS_COL
Color class_color(const std::string& c) {
    if (c == "Warrior") return {230, 107, 82, 255};
    if (c == "Rogue") return {184, 204, 102, 255};
    if (c == "Mage") return {115, 148, 255, 255};
    if (c == "Paladin") return {255, 209, 102, 255};
    if (c == "Ranger") return {102, 209, 115, 255};
    if (c == "Shaman") return {77, 209, 204, 255};
    if (c == "Summoner") return {184, 122, 242, 255};
    return {245, 240, 204, 255};
}

// port: _draw_menu
int draw_main_menu(const Art& art, int sel, const MenuInfo& mi, int sw, int sh) {
    int hit = -1;
    menu_back(art);
    const float pw = 340;
    Rectangle r{22, 18, pw, (float)sh - 36};
    frame(r, UI_GOLD);
    float x = r.x;
    glow({x + pw * 0.5f, r.y + 52}, 120, Color{255, 153, 51, 31});
    title({x, r.y + 62}, "MICRO RPG", 42, UI_GOLD, pw, 1);
    rule({x + 40, r.y + 78}, pw - 80);
    t({x, r.y + 98}, "A dungeon with no bottom. How deep can you go?", 12, UI_DIM, pw, 1);
    std::string emb = std::to_string(mi.embers) + (mi.embers == 1 ? " Soul Ember" : " Soul Embers");
    struct Opt { const char* label; std::string sub; const char* key; int act; };
    const Opt opts[9] = {{"Singleplayer", "Trial, Hard, Endless", "1", MENU_SOLO},
                         {"Multiplayer", "host or join by IP", "2", MENU_MULTI},
                         {"Eternal Talents", emb, "T", MENU_ETERNAL},
                         {"Item Catalog", std::to_string(mi.cat_found) + " of " + std::to_string(mi.cat_total) + " found", "C", MENU_CATALOG},
                         {"Achievements", std::to_string(mi.ach_got) + " of " + std::to_string(mi.ach_total), "A", MENU_ACH},
                         {"Ranking", "this PC, online, daily", "R", MENU_RANKING},
                         {"Options", "video, sound, keys", "O", MENU_OPTIONS},
                         {"Help", "controls", "H", MENU_HELP},
                         {"Quit", "close the game", "Q", MENU_QUIT}};
    float top = r.y + 112;
    if (mi.can_return) {
        const float rh = 46;
        if (btn_text({x + 18, top, pw - 36, rh}, "E", "Return", sel == MENU_RETURN, UI_GREEN, mi.return_label)) hit = MENU_RETURN;
        top += rh + 10;
    }
    float step = std::min(50.0f, (r.y + r.height - 30 - top - 16) / 9.0f);
    for (int i = 0; i < 9; i++) {
        Color col = i == 8 ? UI_RED : (i == 2 ? EMBER_COL : UI_GOLD);
        float by = top + (float)i * step + (i >= 2 ? 8.0f : 0.0f) + (i == 8 ? 8.0f : 0.0f);
        if (btn_text({x + 18, by, pw - 36, step - 6}, opts[i].key, opts[i].label, sel == opts[i].act, col, opts[i].sub)) hit = opts[i].act;
        if (i == 2 && mi.embers > 0) ember({x + 190, by + (step - 6) * 0.5f}, 6);
    }
    t({x, r.y + r.height - 12}, "Mouse, arrows + Enter or the keys", 11, UI_DIM, pw, 1);
    // the eight heroes, waiting by the fire
    float rx = r.x + r.width;
    float cx = (rx + (float)sw) * 0.5f, fy = (float)sh * 0.70f;
    float span = std::min((float)sw - rx - 60.0f, 560.0f);
    glow({cx, fy}, span * 0.55f, Color{255, 153, 64, 46});
    const int order[8] = {6, 2, 4, 0, 3, 1, 5, 7};
    for (int k = 0; k < 8; k++) {
        std::string cname(class_at(order[k]).name);
        float tk = ((float)k - 3.5f) / 3.5f;
        Vector2 p{cx + tk * span * 0.46f, fy - (1.0f - tk * tk) * 34.0f};
        float sz = 64.0f + (1.0f - std::fabs(tk)) * 18.0f;
        shadow({p.x, p.y + sz * 0.42f}, sz * 0.3f);
        draw_doll(art, cname, p, sz, tk > 0);
        to({p.x - 50, p.y + sz * 0.5f + 16}, cname, 11, alpha(class_color(cname), 0.85f), 100, 1);
    }
    title({rx, (float)sh * 0.18f}, "Eight heroes. One endless dungeon.", 18, Color{255, 230, 178, 217}, (float)sw - rx, 1);
    to({0, (float)sh - 10}, mi.version, 11, UI_DIM, (float)sw - 10, 2);
    if (!mi.note.empty()) to({rx + 14, (float)sh - 10}, mi.note, 11, UI_DIM, (float)sw - rx - 160);
    return hit;
}

// port: _draw_slots + _draw_daily_card
int draw_slots(const Art& art, const SaveMeta metas[MAX_SLOTS], int sel, const std::string& daily_date, const std::string& daily_status, int sw, int sh) {
    int hit = -1;
    menu_back(art);
    Rectangle r{(float)sw * 0.5f - 230, (float)sh * 0.5f - 210, 460, 420};
    panel(r, "CHOOSE A SAVE");
    for (int s = 1; s <= MAX_SLOTS; s++) {
        const SaveMeta& m = metas[s - 1];
        Rectangle b{r.x + 20, r.y + 52 + (float)(s - 1) * 72, 420, 64};
        btn(b, sel == s);
        if (clicked(b)) hit = s;
        key(at(b, 12, 23), std::to_string(s));
        if (!m.ok) { t(at(b, 58, 37), "New adventure", 16, UI_DIM); continue; }
        t(at(b, 58, 28), m.cls + "   LV " + std::to_string(m.lv), 16, class_color(m.cls));
        char buf[128];
        if (m.won) {
            std::snprintf(buf, sizeof buf, "%s CLEARED, floor %d   (pick it for a new run)", mode_name(m.mode).c_str(), m.floor);
            t(at(b, 58, 49), buf, 13, UI_GOLD);
        } else {
            std::string of = m.goal > 0 ? " of " + std::to_string(m.goal) : "";
            std::snprintf(buf, sizeof buf, "%s, floor %d%s, %s", mode_name(m.mode).c_str(), m.floor, of.c_str(), m.biome.c_str());
            t(at(b, 58, 49), buf, 13, UI_TEXT);
        }
        t(at(b, 0, 28), short_num(m.gold) + " G", 14, UI_GOLD, 404, 2);
    }
    Rectangle db{r.x + 20, r.y + 272, 420, 96};
    btn(db, sel == 4 || hovered(db), DAILY_COL);
    if (clicked(db)) hit = 4;
    key(at(db, 12, 12), "4");
    title(at(db, 50, 26), "DAILY CHALLENGE", 19, DAILY_COL);
    t(at(db, 50, 47), daily_date + " UTC  |  30 floors  |  2 Embers for clearing", 12, UI_TEXT);
    t(at(db, 50, 66), "2.6x enemy life, 2.4x attack, 60% potion healing", 12, UI_DIM);
    t(at(db, 50, 86), daily_status, 12, UI_GOLD);
    t({r.x, r.y + r.height - 18}, "An empty slot asks for the mode   |   Shift + 1, 2, 3 deletes   |   ESC back", 12, UI_DIM, 460, 1);
    return hit;
}

// port: _draw_mode with MODE_INFO
int draw_mode_select(const Art& art, int sel, int sw, int sh) {
    int hit = -1;
    menu_back(art);
    Rectangle r{(float)sw * 0.5f - 380, (float)sh * 0.5f - 230, 760, 460};
    panel(r, "CHOOSE THE MODE");
    struct Info { const char* name; const char* sub; const char* text; const char* prize; const char* advice; Color col; };
    const Info info[3] = {
        {"TRIAL", "Floors 1 to 50", "Reach floor 50 and the run is won. Rarely (3%) Hell opens past 50 and you must cross floors 51 to 59 to finish.",
         "Clear it: 1 Soul Ember", "", UI_GREEN},
        {"HARD", "Floors 1 to 100", "Half of the deep stretches turn into Hell, from floor 51 on. From floor 81 the even worse Void may open (1%). Brutal demons, the richest loot.",
         "Clear it: 3 Soul Embers", "Recommended: do not go alone", UI_RED},
        {"ENDLESS", "No last floor", "The dungeon never ends. Hell (3%) can open past floor 50, the Void (1%) past floor 80. From floor 100 you may ascend and start over stronger.",
         "Climb the ranking forever", "Recommended: do not go alone", Color{173, 115, 255, 255}},
    };
    const float cw = 234;
    for (int i = 0; i < 3; i++) {
        const Info& in = info[i];
        Rectangle b{r.x + 20 + (float)i * (cw + 9), r.y + 52, cw, 334};
        btn(b, hovered(b) || sel == i, in.col);
        if (clicked(b)) hit = i;
        key(at(b, 12, 12), std::to_string(i + 1));
        t(at(b, 0, 50), in.name, 26, in.col, cw, 1);
        t(at(b, 0, 74), in.sub, 14, UI_TEXT, cw, 1);
        DrawLineEx(at(b, 24, 90), at(b, cw - 24, 90), 1, darker(in.col, 0.4f));
        multiline(at(b, 16, 116), in.text, 15, cw - 32, 7, UI_TEXT);
        box({b.x + 14, b.y + 246, cw - 28, 30}, Color{31, 18, 8, 204}, EMBER_COL, 6);
        if (i != 2) ember(at(b, 30, 261), 6);
        t(at(b, 14, 266), in.prize, 13, Color{255, 199, 102, 255}, cw - 28, 1);
        if (in.advice[0]) {
            t(at(b, 0, 302), in.advice, 12, UI_GOLD, cw, 1);
            t(at(b, 0, 320), "Bring a tank and a healer", 11, UI_DIM, cw, 1);
        } else t(at(b, 0, 310), "Good for a first run", 12, UI_GREEN, cw, 1);
    }
    t({r.x, r.y + r.height - 40}, "Bosses on floors ending in 9 may drop a Soul Ember (1%, very rare)", 12, Color{255, 184, 77, 255}, 760, 1);
    t({r.x, r.y + r.height - 16}, "Keys 1 to 3 or click   |   ESC back", 12, UI_DIM, 760, 1);
    return hit;
}

// Master-detail class selector: compact 8-class roster on the left, full numeric stats, weapons,
// passive, E/F abilities and all 5 spells with icons/cost/CD on the right (no vague bars).
int draw_class_select(const Art& art, int& sel, int sw, int sh) {
    int hit = -1;
    menu_back(art);
    int n = class_count();
    sel = std::clamp(sel, 0, std::max(0, n - 1));

    float pw = std::min((float)sw - 20.0f, 940.0f);
    float ph = std::min((float)sh - 16.0f, 540.0f);
    Rectangle r{std::round(((float)sw - pw) * 0.5f), std::round(((float)sh - ph) * 0.5f), pw, ph};
    panel(r, "CHOOSE YOUR CLASS", UI_GOLD);
    t({r.x, r.y + 32}, "Click or arrows to inspect   |   Double-click or Enter to play", 11, UI_DIM, pw - 22, 2);

    const Color FURY_COL{255, 130, 56, 255};
    const Color MANA_COL{102, 178, 255, 255};

    // ---------- Left column: 8 compact hero cards with quick numeric preview ----------
    float lw = pw >= 860.0f ? 228.0f : 196.0f;
    float lx = r.x + 14.0f, ly = r.y + 48.0f;
    float step = std::min(59.0f, (ph - 62.0f) / (float)std::max(1, n));
    float ch = step - 5.0f;

    for (int i = 0; i < n; i++) {
        const ClassDef& c = class_at(i);
        std::string cname(c.name);
        bool fury = cname == "Warrior" || cname == "Rogue" || cname == "Ranger";
        Color col = class_color(cname);
        Rectangle b{lx, ly + (float)i * step, lw, ch};
        bool is_sel = (sel == i);
        btn(b, is_sel, col);
        if (clicked(b)) {
            if (is_sel) hit = i;
            else sel = i;
        }
        // Framed mini portrait + key badge on bottom-right corner of portrait
        float ps = std::min(40.0f, ch - 12.0f);
        Rectangle pr{b.x + 8, b.y + (ch - ps) * 0.5f, ps, ps};
        box(pr, darker(col, 0.55f), is_sel ? col : darker(col, 0.25f), 6, is_sel ? 2.0f : 1.0f);
        draw_doll(art, cname, {pr.x + ps * 0.5f, pr.y + ps * 0.5f}, ps - 2.0f);
        Rectangle kb{pr.x + ps - 13, pr.y + ps - 12, 15, 13};
        box(kb, Color{15, 13, 16, 248}, is_sel ? UI_GOLD : Color{110, 90, 55, 255}, 3);
        t({kb.x, kb.y + 10}, std::to_string(i + 1), 9, is_sel ? UI_GOLD : UI_DIM, kb.width, 1);

        float tx = pr.x + ps + 10.0f, tw_a = b.x + b.width - tx - 8.0f;
        t({tx, b.y + 17}, cname, 14, col);
        t({tx, b.y + 16}, role_of(cname), 9, role_col(cname), tw_a, 2);

        char qbuf[48];
        std::snprintf(qbuf, sizeof qbuf, "HP %d   ATK %d   DEF %d", c.hp, c.atk, c.def);
        t({tx, b.y + 32}, qbuf, 10, UI_TEXT, tw_a);

        std::string rtag = std::string(c.ranged ? "Ranged" : "Melee") + "  ·  " + (fury ? "Fury 100" : ("Mana " + std::to_string(c.mp)));
        t({tx, b.y + 45}, rtag, 9, fury ? Color{255, 168, 112, 255} : Color{145, 198, 255, 255}, tw_a);
    }

    // ---------- Right column: full numeric hero dossier ----------
    const ClassDef& sc = class_at(sel);
    std::string cname(sc.name);
    bool fury = cname == "Warrior" || cname == "Rogue" || cname == "Ranger";
    Color col = class_color(cname);
    Color rcol = fury ? FURY_COL : MANA_COL;
    float dx = lx + lw + 14.0f, dw = r.x + pw - 14.0f - dx;
    float y = r.y + 48.0f;

    // 1) Showcase Header (portrait + name + role/style/resource pills + weapons + resource rule)
    Rectangle hb{dx, y, dw, 78};
    grad(hb, mix(UI_CARD, col, 0.14f), darker(UI_CARD, 0.45f));
    box(hb, UI_NONE, alpha(col, 0.75f), 7, 1.5f);
    glow({hb.x + 42, hb.y + 39}, 40, alpha(col, 0.24f));
    Rectangle hp_box{hb.x + 12, hb.y + 9, 60, 60};
    box(hp_box, darker(col, 0.58f), col, 8, 2);
    draw_doll(art, cname, {hp_box.x + 30, hp_box.y + 30}, 56);

    float hx = hb.x + 84.0f, hw = dw - 96.0f;
    title({hx, hb.y + 30}, cname, 24, col);

    // Role + Style + Resource badges right-aligned on the header top row
    auto draw_pill = [&](float rx, float py, const std::string& label, Color pc) {
        float w = std::ceil(tw(label, 9)) + 12.0f;
        Rectangle pr{rx - w, py, w, 17.0f};
        box(pr, alpha(darker(pc, 0.72f), 0.92f), alpha(pc, 0.85f), 4, 1);
        t({pr.x, pr.y + 12.0f}, label, 9, pc, w, 1);
        return rx - w - 5.0f;
    };
    float rx = hb.x + hb.width - 10.0f;
    rx = draw_pill(rx, hb.y + 10.0f, fury ? "FURY  2.6x SPELLS" : "MANA  REGEN", rcol);
    rx = draw_pill(rx, hb.y + 10.0f, sc.ranged ? "RANGED" : "MELEE", UI_TEXT);
    draw_pill(rx, hb.y + 10.0f, role_of(cname), role_col(cname));

    // Weapons list from real CLASS_WEAPONS data
    std::string wlist;
    auto weps = items::class_weapons(cname);
    for (size_t i = 0; i < weps.size(); i++) {
        if (i) wlist += ", ";
        wlist += weps[i];
    }
    t({hx, hb.y + 49}, "Weapons:", 11, UI_DIM);
    float wlw = std::ceil(tw("Weapons:", 11)) + 6.0f;
    t({hx + wlw, hb.y + 49}, wlist, 11, UI_TEXT, hw - wlw);

    std::string res_note = fury
        ? "Fury fills on hit (starts 0), never decays, and spells hit 2.6x harder."
        : "Mana starts full and regenerates continuously; spells scale with Intelligence.";
    t({hx, hb.y + 66}, res_note, 10, fury ? Color{255, 178, 120, 255} : Color{148, 202, 255, 255}, hw);
    y += 84.0f;

    // 2) Exact Numeric Stats Grid (2 rows x 4 stat chips — ZERO bars!)
    char spdbuf[24], crbuf[16], lsbuf[16];
    std::snprintf(spdbuf, sizeof spdbuf, "%.1f /s", (double)sc.spd);
    std::snprintf(crbuf, sizeof crbuf, "%d%%", (int)std::lround(sc.crit * 100.0f));
    std::snprintf(lsbuf, sizeof lsbuf, "%d%%", (int)std::lround(sc.ls * 100.0f));
    struct StatChip { const char* label; std::string val; Color col; };
    const StatChip stats[8] = {
        {"LIFE",        std::to_string(sc.hp) + " HP",          Color{245, 102, 107, 255}},
        {"ATTACK",      std::to_string(sc.atk),                 Color{255, 148, 96, 255}},
        {"DEFENSE",     std::to_string(sc.def),                 Color{168, 188, 218, 255}},
        {fury ? "FURY" : "MANA", fury ? "100 max" : std::to_string(sc.mp), rcol},
        {"SPEED",       spdbuf,                                 Color{115, 224, 235, 255}},
        {"CRIT CHANCE", crbuf,                                  UI_GOLD},
        {"LIFESTEAL",   lsbuf,                                  sc.ls > 0.001f ? UI_GREEN : UI_DIM},
        {"VISION",      std::to_string(sc.vis) + " tiles",      Color{198, 168, 255, 255}},
    };
    const float sgap = 6.0f;
    float scw = (dw - sgap * 3.0f) / 4.0f, sch = 34.0f;
    for (int k = 0; k < 8; k++) {
        Rectangle sb{dx + (float)(k % 4) * (scw + sgap), y + (float)(k / 4) * (sch + 6.0f), scw, sch};
        box(sb, Color{15, 16, 22, 235}, UI_LINE, 5, 1);
        DrawRectangleRec({sb.x + 1, sb.y + 4, 2.5f, sch - 8}, stats[k].col);
        t({sb.x + 9, sb.y + 12}, stats[k].label, 9, UI_DIM, scw - 14);
        t({sb.x + 9, sb.y + 28}, stats[k].val, 14, stats[k].col, scw - 14);
    }
    y += 80.0f;

    // 3) Passive Strip (scales down to 10px or wraps neatly on narrow 800px screens)
    auto pv = passive_of(cname);
    Rectangle pb{dx, y, dw, 34};
    box(pb, Color{32, 23, 10, 225}, darker(UI_GOLD, 0.30f), 5, 1);
    Rectangle ptag{pb.x + 8, pb.y + 8, 46, 17};
    box(ptag, Color{58, 40, 12, 255}, UI_GOLD, 3, 1);
    t({ptag.x, ptag.y + 12}, "PASSIVE", 9, UI_GOLD, ptag.width, 1);
    std::string ptitle = std::string(pv.first) + ":";
    float ptw = std::ceil(tw(ptitle, 12));
    float pdx = pb.x + 68 + ptw, pdw = dw - 76 - ptw;
    t({pb.x + 62, pb.y + 21}, ptitle, 12, UI_GOLD);
    if (tw(pv.second, 11) <= pdw) t({pdx, pb.y + 21}, pv.second, 11, UI_TEXT, pdw);
    else if (tw(pv.second, 10) <= pdw) t({pdx, pb.y + 21}, pv.second, 10, UI_TEXT, pdw);
    else multiline({pdx, pb.y + 14}, pv.second, 10, pdw, 2, UI_TEXT);
    y += 40.0f;

    // 4) Signature Abilities: [E] Class Skill & [F] Ultimate (with icons, costs & full wrapped text)
    float aw = (dw - 8.0f) * 0.5f, ah = 74.0f;
    auto draw_sig = [&](Rectangle ab, const char* kcap, const std::string& ic, const std::string& name,
                        const std::string& cost_tag, const char* desc, Color acc, Color cost_col) {
        box(ab, Color{16, 17, 24, 235}, alpha(acc, 0.55f), 6, 1);
        Rectangle ib{ab.x + 8, ab.y + 8, 30, 30};
        box(ib, Color{10, 11, 16, 255}, alpha(acc, 0.8f), 5, 1);
        draw_actor(art, ic.c_str(), {ib.x + 15, ib.y + 15}, 26, WHITE);
        float kw = key({ab.x + 44, ab.y + 10}, kcap, 18);
        t({ab.x + 48 + kw, ab.y + 24}, name, 13, acc, ab.width - 110 - kw);
        t({ab.x, ab.y + 23}, cost_tag, 10, cost_col, ab.width - 10, 2);
        multiline({ab.x + 10, ab.y + 52}, desc, 11, ab.width - 20, 3, UI_TEXT);
    };
    std::string ecost = std::to_string(sc.mp_cost) + (fury ? " Fury" : " Mana");
    draw_sig({dx, y, aw, ah}, "E", icon_of(cname, 0), std::string(sc.skill), ecost, skill_text(cname), UI_BLUE, rcol);
    draw_sig({dx + aw + 8.0f, y, aw, ah}, "F", icon_of(cname, 6), std::string(ult_name(cname)), "100% Ult", ult_text(cname), UI_GOLD, UI_GOLD);
    y += 82.0f;

    // 5) All 5 Spells by Level (icons + level + name + exact cost/CD + description)
    t({dx + 2, y + 10}, "SPELLS BY LEVEL", 10, UI_DIM);
    t({dx, y + 10}, "Rank 1 cost & cooldown", 10, UI_DIM, dw - 2, 2);
    y += 14.0f;

    for (int k = 0; k < 5; k++) {
        Rectangle sr{dx, y + (float)k * 26.0f, dw, 24.0f};
        bool hov = hovered(sr);
        box(sr, hov ? Color{26, 29, 40, 240} : Color{14, 15, 22, 225}, hov ? alpha(UI_BLUE, 0.7f) : Color{48, 44, 38, 255}, 4, 1);
        draw_actor(art, spell_icon(cname, k), {sr.x + 13, sr.y + 12}, 19, WHITE);

        Rectangle lb{sr.x + 26, sr.y + 4, 34, 16};
        box(lb, Color{24, 28, 42, 255}, Color{72, 92, 130, 255}, 3, 1);
        t({lb.x, lb.y + 12}, "LV " + std::to_string(spell_level(k)), 9, UI_BLUE, lb.width, 1);

        t({sr.x + 65, sr.y + 16}, spell_name(cname, k), 11, UI_TEXT, 96);

        char cdbuf[32];
        float cd = spell_base_cd(cname, k);
        if (std::fabs(cd - std::round(cd)) < 0.05f)
            std::snprintf(cdbuf, sizeof cdbuf, "%d%c · %ds", spell_base_cost(cname, k), fury ? 'F' : 'M', (int)std::lround(cd));
        else
            std::snprintf(cdbuf, sizeof cdbuf, "%d%c · %.1fs", spell_base_cost(cname, k), fury ? 'F' : 'M', (double)cd);
        float cdw = std::ceil(tw(cdbuf, 9)) + 8.0f;
        t({sr.x + sr.width - cdw, sr.y + 16}, cdbuf, 9, rcol, cdw - 6, 2);

        float desc_x = sr.x + 164.0f;
        float desc_w = sr.width - 168.0f - cdw;
        int dsz = tw(spell_text(cname, k), 10) <= desc_w ? 10 : 9;
        t({desc_x, sr.y + 16}, spell_text(cname, k), dsz, UI_DIM, desc_w);
    }

    // 6) Bottom Action Bar
    float by = r.y + ph - 48.0f;
    if (btn_text({dx, by, 104, 36}, "ESC", "Back", false, UI_RED)) hit = -2;
    float play_w = std::min(250.0f, dw - 120.0f);
    if (btn_text({dx + dw - play_w, by, play_w, 36}, "ENT", "Play as " + cname, true, UI_GREEN)) hit = sel;
    if (dw >= 580.0f) {
        t({dx + 112, by + 22}, "Deep floors want a tank and a healer", 11, UI_DIM, dw - 120 - play_w, 1);
    }

    return hit;
}

// port: _draw_help (the keys are the ones bound in Options > Controls)
void draw_help(const Art& art, const Settings& s, bool in_game, int sw, int sh) {
    (void)in_game; // port: the help always shows the dungeon wall behind it
    menu_back(art);
    Rectangle r{(float)sw * 0.5f - 330, (float)sh * 0.5f - 272, 660, 544};
    panel(r, "HELP");
    std::string mv = s.key_name(ACT_UP) + s.key_name(ACT_LEFT) + s.key_name(ACT_DOWN) + s.key_name(ACT_RIGHT);
    if (mv.size() != 4) mv = "MOVE";
    std::string sp = (s.key_name(ACT_SP1) == "1" && s.key_name(ACT_SP5) == "5") ? "1 to 5" : "SPELLS";
    std::string dk = s.key_of(ACT_DASH) == KEY_NULL ? "2x MOVE" : ("2x / " + s.key_name(ACT_DASH));
    const std::pair<std::string, std::string> keys[16] = {
        {mv, "Move"}, {"CLICK", "Attack where the mouse points"},
        {s.key_name(ACT_SKILL), s.action_of(BIND_MOUSE_RIGHT) < 0 ? "Class skill (or right click)" : "Class skill"}, {sp, "Spells. A staff adds 6, 7, 8"},
        {s.key_name(ACT_ULT), "Ultimate, when full"}, {s.key_name(ACT_DOOR), "Open or close a door"},
        {dk, "Double-tap to dash (crosses lava)"}, {s.key_name(ACT_RUN), "Hold to run (uses stamina)"},
        {s.key_name(ACT_POTION), "Drink potion"}, {s.key_name(ACT_SKILLS), "Abilities and attributes"},
        {s.key_name(ACT_INV), "Inventory and forge"}, {s.key_name(ACT_MAP), "Map"},
        {s.key_name(ACT_INFO), "Stats and party (hold)"}, {"C", "Item catalog"},
        {s.key_name(ACT_PING), s.action_of(BIND_MOUSE_MIDDLE) < 0 ? "Ping the map (or middle mouse)" : "Ping the map"}, {"WHEEL", "Zoom  |  CTRL+KEY: rank up"}};
    for (int i = 0; i < 16; i++) {
        Vector2 p = at(r, 28 + (float)(i % 2) * 310, 58 + (float)(i / 2) * 25);
        key(p, keys[i].first, 56);
        t({p.x + 68, p.y + 14}, keys[i].second, 13, UI_TEXT);
    }
    const Color VIO{173, 115, 255, 255};
    const std::pair<const char*, Color> lines[12] = {
        {"Trial ends at floor 50, Hard at 100, Endless never. Cleared runs pay Soul Embers.", Color{255, 184, 77, 255}},
        {"Kill enough enemies to open the stairs. The deeper the floor, the bigger the map.", UI_TEXT},
        {"Cracked walls hide vaults. Pylons buff the party. Bounties pay a cache. Run goals pay Soul Embers.", UI_TEXT},
        {"Bosses on x5 and x9, affixed from 30. Sanctuaries: shop, Gambler, every sigil, solo mercenaries.", UI_GREEN},
        {"Below floor 25, wake the runes and slay their wardens to open the stairs.", UI_BLUE},
        {"Violet altars start trials. Red altars offer a pact: harder floor, bigger loot.", VIO},
        {"Stand 2.5 s by a fallen ally to raise them. Elites that fell you return as a Nemesis.", UI_GREEN},
        {"Below floor 30 the Reaper comes for the slow. Below 40, portals link far rooms.", VIO},
        {"In the deep, potions and life steal fade. Bring a tank and a healer.", UI_RED},
        {"Deep bosses: tanks block the CRUSH beam, healers cure DOOM, all share the gold circle.", UI_RED},
        {"Gear is rare. Forge to +10. Aspects on Legendary+. Sets: attune Epic+ at the forge (G).", UI_GOLD},
        {"Games save on every new floor. Fonts Source Sans 3 and Cinzel (OFL)", UI_DIM}};
    float y = r.y + 270;
    for (const auto& l : lines) { t({r.x + 28, y}, l.first, 13, l.second); y += 21; }
    t({r.x, r.y + r.height - 16}, "ESC, " + s.key_name(ACT_HELP) + " or Enter to go back", 12, UI_DIM, 660, 1);
}

// pause overlay: compact list, all video/audio/key settings live in Options
int draw_pause(int sel, const PauseInfo& pi, int sw, int sh) {
    int hit = -1;
    struct Opt { const char* key; const char* label; std::string sub; Color col; };
    std::string save_sub = pi.status.rfind("Save", 0) == 0 ? pi.status : (pi.daily ? "Daily Challenge" : "slot " + std::to_string(pi.slot));
    const Opt opts[P_N] = {
        {"ESC", "Resume",       "",                                                                    UI_GREEN},
        {"O",   "Options",      "video, sound, keys",                                                  UI_BLUE},
        {"C",   "Item catalog", std::to_string(pi.cat_found) + " of " + std::to_string(pi.cat_total), UI_BLUE},
        {"H",   "Help",         "",                                                                    UI_BLUE},
        {"S",   "Save",         save_sub,                                                              UI_GOLD},
        {"R",   "New run",      "same class",                                                          UI_RED},
        {"M",   "Main menu",    "",                                                                    UI_RED},
        {"Q",   "Quit game",    "saves first",                                                         UI_RED},
    };
    constexpr int split = P_SAVE;
    const float gap = 14.0f;
    float step = std::min(42.0f, ((float)sh - 96.0f - gap) / (float)P_N);
    float h = 64.0f + (float)P_N * step + gap;
    Rectangle r{(float)sw * 0.5f - 170, (float)sh * 0.5f - h * 0.5f, 340, h};
    panel(r, "PAUSED", UI_GOLD, 0.6f);
    for (int i = 0; i < P_N; i++) {
        float y = r.y + 50.0f + (float)i * step + (i >= split ? gap : 0.0f);
        if (i == split) rule({r.x + 28, y - (gap + 6.0f) * 0.5f}, r.width - 56);
        Rectangle br{r.x + 20, y, 300, step - 6.0f};
        if (btn_text(br, opts[i].key, opts[i].label, sel == i, opts[i].col, opts[i].sub)) hit = i;
    }
    return hit;
}

// port: _draw_dead (R returns to the last Sanctuary reached alive, keeping your hero)
int draw_dead(const World& w, int best_floor, int sw, int sh) {
    int hit = -1;
    DrawRectangleRec({-1, -1, (float)sw + 2, (float)sh + 2}, Color{31, 5, 8, 140});
    Rectangle r{(float)sw * 0.5f - 210, (float)sh * 0.5f - 124, 420, 248};
    box(r, UI_BG, UI_RED, 10, 2);
    t(at(r, 0, 44), "YOU FELL", 30, UI_RED, r.width, 1);
    t(at(r, 0, 74), "Floor " + std::to_string(w.floor_num) + ", " + w.biome_name(), 15, UI_TEXT, r.width, 1);
    char buf[128];
    std::snprintf(buf, sizeof buf, "%s LV %d   |   best floor %d", w.hero.cls.c_str(), w.hero.lv, best_floor);
    t(at(r, 0, 96), buf, 13, UI_DIM, r.width, 1);
    if (w.mode == "DAILY") t(at(r, 0, 120), w.daily_ranked ? "Daily: this was the ranked run. Restart is practice" : "Daily practice run", 13, DAILY_COL, r.width, 1);
    else if (!w.log_line.empty()) t(at(r, 0, 120), w.log_line, 12, UI_DIM, r.width, 1);
    int rfl = w.restart_floor();
    std::string rsub = rfl >= 10
        ? ("Return to Sanctuary (Floor " + std::to_string(rfl) + ") with your hero")
        : "Return to Floor 1 with your hero";
    t(at(r, 0, 150), rsub, 12, UI_GREEN, r.width, 1);
    std::string rlbl = rfl >= 10 ? "Sanctuary" : "Restart";
    if (btn_text({r.x + 20, r.y + 184, 134, 40}, "R", rlbl, false, UI_GREEN)) hit = 0;
    if (btn_text({r.x + 162, r.y + 184, 114, 40}, "M", "Menu", false, UI_BLUE)) hit = 1;
    if (btn_text({r.x + 284, r.y + 184, 116, 40}, "Q", "Quit", false, UI_RED)) hit = 2;
    return hit;
}

// port: _draw_victory
int draw_victory(const World& w, int embers, int sw, int sh) {
    int hit = -1;
    DrawRectangleRec({-1, -1, (float)sw + 2, (float)sh + 2}, Color{5, 8, 15, 153});
    float tm = (float)GetTime();
    Rectangle r{(float)sw * 0.5f - 250, (float)sh * 0.5f - 190, 500, 380};
    const Color gold{255, 209, 89, 255};
    glow({r.x + 250, r.y + 190}, 260, alpha(Color{255, 179, 64, 255}, 0.10f + std::sin(tm * 2.0f) * 0.03f));
    box(r, UI_BG, gold, 12, 3);
    std::string name = w.mode == "HARD" ? "HARD CONQUERED" : w.mode == "DAILY" ? "DAILY COMPLETE" : "TRIAL COMPLETE";
    t(at(r, 0, 50), name, 32, gold, 500, 1);
    t(at(r, 0, 82), "Run complete", 18, UI_GREEN, 500, 1);
    std::string line = "Floors 1 to " + std::to_string(w.floor_num) + ", all of them";
    if (w.is_hell(51)) line = "Floors 1 to " + std::to_string(w.floor_num) + ", through the fire of Hell";
    if (w.is_void(51)) line = "Floors 1 to " + std::to_string(w.floor_num) + ", and you came back from the Void";
    t(at(r, 0, 110), line, 14, UI_TEXT, 500, 1);
    char buf[160];
    std::snprintf(buf, sizeof buf, "%s LV %d   |   %s kills   |   %d bosses   |   %s G", w.hero.cls.c_str(), w.hero.lv,
                  short_num(w.hero.kills).c_str(), w.hero.boss_kills, short_num(w.hero.gold).c_str());
    t(at(r, 0, 134), buf, 13, UI_DIM, 500, 1);
    int pay = w.mode_pay();
    Rectangle pr{r.x + 60, r.y + 158, 380, 64};
    box(pr, Color{36, 18, 5, 230}, EMBER_COL, 8, 2);
    ember(at(pr, 36, 32), 14.0f + std::sin(tm * 4.0f) * 1.5f);
    t(at(pr, 66, 28), "+" + std::to_string(pay) + " SOUL EMBER" + (pay > 1 ? "S" : ""), 20, Color{255, 184, 77, 255});
    t(at(pr, 66, 50), "You have " + std::to_string(embers) + " now. Spend them in Eternal Talents", 11, Color{255, 230, 191, 255}, 306);
    if (btn_text({r.x + 24, r.y + 238, 452, 38}, "T", "Eternal Talents", true, EMBER_COL)) hit = 3;
    if (btn_text({r.x + 24, r.y + 284, 222, 38}, "M", "Main menu", false, UI_BLUE)) hit = 0;
    if (btn_text({r.x + 254, r.y + 284, 222, 38}, "Q", "Quit game", false, UI_RED)) hit = 1;
    t({r.x, r.y + r.height - 18}, "ESC stays to look around   |   the save keeps this victory", 11, UI_DIM, 500, 1);
    return hit;
}
