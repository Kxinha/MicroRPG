#include "menus.h"

#include <algorithm>
#include <cstdio>

namespace {
// port: main.gd UI colors
const Color UI_BG{15, 14, 18, 245}, UI_CARD{28, 26, 33, 245}, UI_HOVER{51, 41, 31, 250}, UI_LINE{82, 69, 51, 255};
const Color UI_TEXT{242, 237, 224, 255}, UI_DIM{173, 163, 145, 255}, UI_BLUE{102, 199, 255, 255};
const Color UI_GOLD{255, 209, 82, 255}, UI_GREEN{102, 235, 140, 255}, UI_RED{255, 102, 107, 255};

void text(const std::string& t, float x, float y, int size, Color c) { DrawText(t.c_str(), (int)x, (int)y, size, c); }
// centered (align 1) or right aligned (align 2) inside a width
void text_in(const std::string& t, float x, float y, float w, int size, Color c, int align) {
    int tw = MeasureText(t.c_str(), size);
    float tx = align == 1 ? x + (w - tw) / 2 : align == 2 ? x + w - tw : x;
    DrawText(t.c_str(), (int)tx, (int)y, size, c);
}
void panel(Rectangle r, const std::string& title, Color col) {
    DrawRectangleRec(r, UI_BG);
    DrawRectangleLinesEx(r, 2, col);
    text_in(title, r.x, r.y + 14, r.width, 22, col, 1);
}
void key_cap(float x, float y, const std::string& k) {
    float w = std::max(26.0f, (float)MeasureText(k.c_str(), 14) + 12);
    Rectangle r{x, y - 13, w, 24};
    DrawRectangleRec(r, Color{40, 36, 44, 255});
    DrawRectangleLinesEx(r, 1, UI_LINE);
    text_in(k, r.x, r.y + 5, r.width, 14, UI_TEXT, 1);
}
bool hovered(Rectangle r) { return CheckCollisionPointRec(GetMousePosition(), r); }
bool clicked(Rectangle r) { return hovered(r) && IsMouseButtonReleased(MOUSE_BUTTON_LEFT); }
// port: _btn_text, a key cap, a label and a small line on the right
bool button(Rectangle r, const std::string& key, const std::string& label, bool sel, Color col, const std::string& sub = "") {
    bool hov = hovered(r) || sel;
    DrawRectangleRec(r, hov ? UI_HOVER : UI_CARD);
    DrawRectangleLinesEx(r, hov ? 2.0f : 1.0f, hov ? col : UI_LINE);
    float my = r.y + r.height / 2;
    key_cap(r.x + 10, my, key);
    text(label, r.x + 50, my - 9, 18, col);
    if (!sub.empty()) text_in(sub, r.x, my - 6, r.width - 12, 12, UI_DIM, 2);
    return clicked(r);
}
void bar(Rectangle r, float k, Color c) {
    DrawRectangleRec(r, Color{20, 18, 24, 255});
    DrawRectangleRec({r.x, r.y, r.width * std::clamp(k, 0.0f, 1.0f), r.height}, c);
}
const char* role_of(const std::string& c) {
    if (c == "Warrior" || c == "Paladin") return "TANK";
    if (c == "Cleric") return "HEALER";
    if (c == "Shaman") return "SUPPORT";
    return "DAMAGE";
}
// port: world.gd PASSIVES
const char* passive_of(const std::string& c) {
    if (c == "Warrior") return "Blood Rage   The more life you lose, the harder you hit, up to +40%";
    if (c == "Rogue") return "Backstab   +60% damage to enemies that are stunned or did not see you, +35% to poisoned ones";
    if (c == "Mage") return "Shatter   +50% damage to enemies that burn, freeze or are slowed. Your hits set them on fire";
    if (c == "Paladin") return "Righteous Blow   Every 4th hit is doubled and heals the party near you";
    if (c == "Ranger") return "Long Shot   The farther the enemy, the harder you hit, up to +40%";
    if (c == "Shaman") return "Static   Every 5th hit throws lightning at two more enemies";
    if (c == "Summoner") return "Soul Eater   Every kill, yours or of your minions, gives back 6% of your mana";
    return "Grace   Every 3rd hit heals the most hurt hero near you";
}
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

// port: _draw_menu (the options this port has so far)
int draw_main_menu(const Art& art, int sel, bool can_return, const std::string& return_label, int embers, int sw, int sh) {
    int hit = -1;
    float pw = 340;
    Rectangle r{22, 18, pw, (float)sh - 36};
    DrawRectangleRec(r, UI_BG);
    DrawRectangleLinesEx(r, 2, UI_GOLD);
    text_in("MICRO RPG", r.x, r.y + 30, pw, 42, UI_GOLD, 1);
    DrawRectangle((int)r.x + 40, (int)r.y + 80, (int)pw - 80, 1, UI_LINE);
    text_in("A dungeon with no bottom. How deep can you go?", r.x, r.y + 92, pw, 12, UI_DIM, 1);
    float top = r.y + 120;
    if (can_return) {
        if (button({r.x + 18, top, pw - 36, 46}, "E", "Return", sel == MENU_RETURN, UI_GREEN, return_label)) hit = MENU_RETURN;
        top += 54;
    }
    std::string emb = std::to_string(embers) + (embers == 1 ? " Soul Ember" : " Soul Embers");
    struct Opt { const char* label; std::string sub; const char* key; int act; Color col; };
    const Opt opts[] = {{"Singleplayer", "3 save slots + Daily", "1", MENU_SOLO, UI_GOLD},
                        {"Multiplayer", "LAN co-op & roster", "2", MENU_MULTI, UI_BLUE},
                        {"Eternal Talents", emb, "T", MENU_ETERNAL, Color{255, 165, 65, 255}},
                        {"Achievements", "milestones & embers", "A", MENU_ACH, UI_GOLD},
                        {"Item Catalog", "codex & drop odds", "C", MENU_CATALOG, Color{140, 255, 235, 255}},
                        {"Ranking", "top 10 deepest runs", "R", MENU_RANKING, UI_GOLD},
                        {"Help", "controls", "H", MENU_HELP, UI_GOLD},
                        {"Options", "video, sound, keys", "O", MENU_OPTIONS, UI_BLUE},
                        {"Quit", "close the game", "Q", MENU_QUIT, UI_RED}};
    for (int i = 0; i < 9; i++)
        if (button({r.x + 18, top + i * 38.0f, pw - 36, 34}, opts[i].key, opts[i].label, sel == opts[i].act, opts[i].col, opts[i].sub)) hit = opts[i].act;
    text_in("Mouse, arrows + Enter or the keys", r.x, r.y + r.height - 22, pw, 11, UI_DIM, 1);
    // the eight heroes, waiting by the fire
    float cx = (r.x + r.width + sw) * 0.5f, fy = sh * 0.70f;
    float span = std::min(sw - (r.x + r.width) - 60.0f, 560.0f);
    DrawCircleGradient({cx, fy}, span * 0.55f, Color{255, 150, 60, 46}, Color{255, 150, 60, 0});
    const int order[8] = {6, 2, 4, 0, 3, 1, 5, 7};
    for (int k = 0; k < 8; k++) {
        std::string cname(class_at(order[k]).name);
        float t = (k - 3.5f) / 3.5f;
        Vector2 p{cx + t * span * 0.46f, fy - (1.0f - t * t) * 34.0f};
        float sz = 64.0f + (1.0f - std::fabs(t)) * 18.0f;
        DrawEllipse((int)p.x, (int)(p.y + sz * 0.42f), sz * 0.3f, sz * 0.1f, Color{0, 0, 0, 110});
        draw_doll(art, cname, p, sz, t > 0);
        Color cc = class_color(cname); cc.a = 216;
        text_in(cname, p.x - 50, p.y + sz * 0.5f + 10, 100, 11, cc, 1);
    }
    text_in("Eight heroes. One endless dungeon.", r.x + r.width, sh * 0.18f, sw - r.x - r.width, 18, Color{255, 230, 178, 216}, 1);
    text_in("MicroRPG 7.0 (C++ port)", 0, sh - 18.0f, sw - 10.0f, 11, UI_DIM, 2);
    return hit;
}

// port: _draw_slots (+ Daily Challenge card on key 4)
int draw_slots(const SaveMeta metas[MAX_SLOTS], int sel, const std::string& daily_date, const std::string& daily_status, int sw, int sh) {
    int hit = -1;
    Rectangle r{sw * 0.5f - 230, sh * 0.5f - 205, 460, 410};
    panel(r, "CHOOSE A SAVE", UI_GOLD);
    for (int s = 1; s <= MAX_SLOTS; s++) {
        const SaveMeta& m = metas[s - 1];
        Rectangle b{r.x + 20, r.y + 52 + (s - 1) * 72.0f, 420, 64};
        bool hov = hovered(b) || sel == s;
        DrawRectangleRec(b, hov ? UI_HOVER : UI_CARD);
        DrawRectangleLinesEx(b, hov ? 2.0f : 1.0f, hov ? UI_GOLD : UI_LINE);
        if (clicked(b)) hit = s;
        key_cap(b.x + 12, b.y + 32, std::to_string(s));
        if (!m.ok) { text("New adventure", b.x + 58, b.y + 24, 16, UI_DIM); continue; }
        char buf[96];
        std::snprintf(buf, sizeof buf, "%s   LV %d", m.cls.c_str(), m.lv);
        text(buf, b.x + 58, b.y + 12, 16, class_color(m.cls));
        std::string mname = m.mode == "TRIAL" ? "Trial" : m.mode == "HARD" ? "Hard" : m.mode == "DAILY" ? "Daily" : "Endless";
        if (m.won) {
            std::snprintf(buf, sizeof buf, "%s CLEARED, floor %d   (pick for a new run)", mname.c_str(), m.floor);
            text(buf, b.x + 58, b.y + 36, 12, UI_GOLD);
        } else if (m.goal > 0) {
            std::snprintf(buf, sizeof buf, "%s, floor %d of %d, %s", mname.c_str(), m.floor, m.goal, m.biome.c_str());
            text(buf, b.x + 58, b.y + 36, 13, UI_TEXT);
        } else {
            std::snprintf(buf, sizeof buf, "%s, floor %d, %s", mname.c_str(), m.floor, m.biome.c_str());
            text(buf, b.x + 58, b.y + 36, 13, UI_TEXT);
        }
        text_in(std::to_string(m.gold) + " G", b.x, b.y + 14, b.width - 16, 14, UI_GOLD, 2);
    }
    // Daily Challenge card (slot 4)
    Rectangle db{r.x + 20, r.y + 272, 420, 96};
    bool dhov = hovered(db) || sel == 4;
    Color dcol{255, 82, 97, 255};
    DrawRectangleRec(db, dhov ? UI_HOVER : UI_CARD);
    DrawRectangleLinesEx(db, dhov ? 2.0f : 1.0f, dhov ? dcol : UI_LINE);
    if (clicked(db)) hit = 4;
    key_cap(db.x + 12, db.y + 24, "4");
    text("DAILY CHALLENGE", db.x + 50, db.y + 10, 17, dcol);
    text(daily_date + " UTC  |  30 floors  |  2 Soul Embers", db.x + 50, db.y + 34, 12, UI_TEXT);
    text("2.6x enemy life, 2.4x attack, 60% potion heal", db.x + 50, db.y + 52, 11, UI_DIM);
    text(daily_status, db.x + 50, db.y + 70, 11, UI_GOLD);
    text_in("An empty slot asks for the mode   |   Shift + 1, 2, 3 deletes   |   ESC back", r.x, r.y + r.height - 22, r.width, 11, UI_DIM, 1);
    return hit;
}

// port: _draw_mode (TRIAL, HARD, ENDLESS)
int draw_mode_select(int sel, int sw, int sh) {
    int hit = -1;
    Rectangle r{sw * 0.5f - 380, sh * 0.5f - 215, 760, 430};
    panel(r, "CHOOSE THE MODE", UI_GOLD);
    const Color UI_VIOLET{199, 140, 255, 255};
    struct ModeCard { const char* name; const char* sub; const char* l1; const char* l2; const char* l3; const char* prize; const char* foot; Color col; };
    const ModeCard cards[3] = {
        {"TRIAL", "Floors 1 to 50", "Reach floor 50 to complete", "the run. A balanced climb", "through the dungeon.", "Clear it: 1 Soul Ember", "Good for a first run", UI_GREEN},
        {"HARD", "Floors 1 to 100", "A brutal 100-floor climb.", "Deep bosses gain affixes", "and deadly mechanics.", "Clear it: 3 Soul Embers", "Bring a strong build", UI_RED},
        {"ENDLESS", "No last floor", "The dungeon never ends.", "Climb as deep as you can", "and test your limits.", "Climb forever", "No floor cap", UI_VIOLET},
    };
    float cw = 234.0f;
    for (int i = 0; i < 3; i++) {
        const ModeCard& c = cards[i];
        Rectangle b{r.x + 20 + i * (cw + 9), r.y + 52, cw, 326};
        bool hov = hovered(b) || sel == i;
        DrawRectangleRec(b, hov ? UI_HOVER : UI_CARD);
        DrawRectangleLinesEx(b, hov ? 2.0f : 1.0f, hov ? c.col : UI_LINE);
        if (clicked(b)) hit = i;
        key_cap(b.x + 12, b.y + 24, std::to_string(i + 1));
        text_in(c.name, b.x, b.y + 44, cw, 26, c.col, 1);
        text_in(c.sub, b.x, b.y + 76, cw, 14, UI_TEXT, 1);
        DrawRectangle((int)b.x + 24, (int)b.y + 98, (int)cw - 48, 1, UI_LINE);
        text_in(c.l1, b.x + 10, b.y + 118, cw - 20, 13, UI_TEXT, 1);
        text_in(c.l2, b.x + 10, b.y + 138, cw - 20, 13, UI_TEXT, 1);
        text_in(c.l3, b.x + 10, b.y + 158, cw - 20, 13, UI_TEXT, 1);
        Rectangle pr{b.x + 14, b.y + 234, cw - 28, 32};
        DrawRectangleRec(pr, Color{30, 18, 8, 220});
        DrawRectangleLinesEx(pr, 1, Color{255, 158, 64, 255});
        text_in(c.prize, pr.x, pr.y + 10, pr.width, 12, Color{255, 200, 102, 255}, 1);
        text_in(c.foot, b.x, b.y + 290, cw, 12, i == 0 ? UI_GREEN : UI_GOLD, 1);
    }
    text_in("Keys 1 to 3 or click   |   ESC back", r.x, r.y + r.height - 26, r.width, 12, UI_DIM, 1);
    return hit;
}

// port: _draw_class_select
int draw_class_select(const Art& art, int sel, int sw, int sh) {
    int hit = -1;
    Rectangle r{sw * 0.5f - 386, sh * 0.5f - 276, 772, 552};
    panel(r, "CHOOSE YOUR CLASS", UI_GOLD);
    int shown = sel; // hovering a class shows its spells and passive at the bottom
    for (int i = 0; i < class_count(); i++) {
        const ClassDef& c = class_at(i);
        std::string cname(c.name);
        Rectangle b{r.x + 16 + (i % 2) * 374.0f, r.y + 48 + (i / 2) * 113.0f, 366, 106};
        Color col = class_color(cname);
        bool hov = hovered(b) || sel == i;
        if (hovered(b)) shown = i;
        DrawRectangleRec(b, hov ? UI_HOVER : UI_CARD);
        DrawRectangleLinesEx(b, hov ? 2.0f : 1.0f, hov ? col : UI_LINE);
        if (clicked(b)) hit = i;
        Color dark{(unsigned char)(col.r * 0.55f), (unsigned char)(col.g * 0.55f), (unsigned char)(col.b * 0.55f), 255};
        DrawRectangle((int)b.x + 10, (int)b.y + 10, 44, 44, dark);
        DrawRectangleLines((int)b.x + 10, (int)b.y + 10, 44, 44, col);
        draw_doll(art, cname, {b.x + 32, b.y + 31}, 44);
        key_cap(b.x + 19, b.y + 76, std::to_string(i + 1));
        text(cname, b.x + 66, b.y + 10, 17, col);
        text_in(std::string(role_of(cname)) + ", " + (c.ranged ? "ranged" : "melee"), b.x, b.y + 13, b.width - 12, 11, UI_DIM, 2);
        text("E  " + std::string(c.skill), b.x + 66, b.y + 34, 12, UI_BLUE);
        text("F  " + std::string(ult_name(cname)), b.x + 206, b.y + 34, 12, UI_GOLD);
        bool fury = cname == "Warrior" || cname == "Rogue" || cname == "Ranger";
        struct St { const char* n; float k; Color c; };
        const St st[6] = {{"Life", c.hp / 24.0f, {64, 191, 97, 255}},
                          {fury ? "Fury" : "Mana", fury ? 1.0f : c.mp / 26.0f, fury ? Color{255, 102, 31, 255} : Color{64, 128, 242, 255}},
                          {"Attack", c.atk / 4.0f, {235, 102, 89, 255}}, {"Defense", c.def / 2.0f, {158, 168, 191, 255}},
                          {"Speed", (c.spd - 3.0f) / 1.3f, {115, 217, 230, 255}}, {"Crit", c.crit / 0.28f, UI_GOLD}};
        for (int k = 0; k < 6; k++) {
            float sx = b.x + 66 + (k % 2) * 146.0f, sy = b.y + 56 + (k / 2) * 15.0f;
            text(st[k].n, sx, sy, 10, UI_DIM);
            bar({sx + 46, sy + 2, 86, 7}, st[k].k, st[k].c);
        }
    }
    std::string foot = "Click or keys 1 to 8   |   ESC back   |   deep floors want a tank and a healer";
    std::string special = "Warrior, Rogue and Ranger burn FURY: it fills by hitting, stays until spent, and their spells hit 2.6 times as hard";
    Color fcol = UI_DIM;
    if (shown >= 0 && shown < class_count()) {
        std::string cname(class_at(shown).name);
        foot = "Spells by level  ";
        for (int k = 0; k < 5; k++) foot += std::string("  ") + spell_name(cname, k) + " " + std::to_string(spell_level(k));
        fcol = UI_BLUE;
        special = passive_of(cname);
    }
    text_in(special, r.x, r.y + r.height - 42, r.width, 12, UI_GOLD, 1);
    text_in(foot, r.x, r.y + r.height - 22, r.width, 12, fcol, 1);
    return hit;
}

// port: _draw_help (reads the bound keys from Settings)
void draw_help(const Settings& s, int sw, int sh) {
    Rectangle r{sw * 0.5f - 330, sh * 0.5f - 250, 660, 500};
    panel(r, "HELP", UI_GOLD);
    std::string mv = s.key_name(ACT_UP) + s.key_name(ACT_LEFT) + s.key_name(ACT_DOWN) + s.key_name(ACT_RIGHT);
    if (mv.size() != 4) mv = "MOVE";
    std::string sp = (s.key_name(ACT_SP1) == "1" && s.key_name(ACT_SP5) == "5") ? "1 to 5" : "SPELLS";
    std::pair<std::string, const char*> keys[] = {
        {mv, "Move"}, {"CLICK", "Attack where the mouse points"}, {s.key_name(ACT_SKILL), "Class skill (or right click)"},
        {sp, "Spells"}, {s.key_name(ACT_ULT), "Ultimate, when full"}, {s.key_name(ACT_DOOR), "Open or close a door"},
        {s.key_name(ACT_DASH), "Tap to dash, hold to run"}, {"WHEEL", "Zoom in or out"},
        {s.key_name(ACT_POTION), "Drink potion"}, {s.key_name(ACT_SKILLS), "Abilities: ranks and Empowers"},
        {s.key_name(ACT_INV), "Inventory"}, {s.key_name(ACT_MAP), "Map"},
        {"F5 / F9", "Save now / reload"}, {"F11", "Full screen (Options > Controls for keys)"}};
    for (int i = 0; i < 14; i++) {
        float x = r.x + 28 + (i % 2) * 310.0f, y = r.y + 70 + (i / 2) * 30.0f;
        key_cap(x, y, keys[i].first);
        text(keys[i].second, x + 74, y - 7, 13, UI_TEXT);
    }
    const char* lines[] = {"Kill enough enemies to open the stairs. The deeper the floor, the bigger the map.",
                           "Bosses on floors x5 and x9. Sanctuaries every 10 floors: the shop.",
                           "Dark floors: light the braziers on the way.",
                           "In the deep, potions and life steal fade. Bring a tank and a healer.",
                           "Games save on every new floor."};
    for (int i = 0; i < 5; i++) text(lines[i], r.x + 28, r.y + 300 + i * 22.0f, 13, i == 4 ? UI_DIM : UI_TEXT);
    text_in("ESC, H or Enter to go back", r.x, r.y + r.height - 26, r.width, 12, UI_DIM, 1);
}

// port: _draw_pause
int draw_pause(int sel, int slot, const std::string& status, int sw, int sh) {
    int hit = -1;
    struct Opt { const char* key; const char* label; std::string sub; };
    const Opt opts[P_N] = {{"ESC", "Resume", ""}, {"H", "Help", ""}, {"O", "Options", "video, sound, keys"},
                           {"S", "Save", status.rfind("Save", 0) == 0 ? status : "slot " + std::to_string(slot)},
                           {"N", "New run", "same class"}, {"M", "Main menu", "saves first"}, {"Q", "Quit game", "saves first"}};
    float step = 46, h = 64 + (float)P_N * step;
    Rectangle r{sw * 0.5f - 170, sh * 0.5f - h * 0.5f, 340, h};
    panel(r, "PAUSED", UI_GOLD);
    for (int i = 0; i < P_N; i++) {
        bool red = i == P_RESTART || i == P_MENU || i == P_QUIT;
        if (button({r.x + 20, r.y + 48 + i * step, 300, step - 5}, opts[i].key, opts[i].label, sel == i, red ? UI_RED : UI_BLUE, opts[i].sub)) hit = i;
    }
    return hit;
}

// port: _draw_dead
int draw_dead(const World& w, int best_floor, int sw, int sh) {
    int hit = -1;
    DrawRectangle(0, 0, sw, sh, Color{31, 5, 8, 140});
    Rectangle r{sw * 0.5f - 190, sh * 0.5f - 115, 380, 230};
    DrawRectangleRec(r, UI_BG);
    DrawRectangleLinesEx(r, 2, UI_RED);
    text_in("YOU FELL", r.x, r.y + 26, r.width, 30, UI_RED, 1);
    char buf[128];
    std::snprintf(buf, sizeof buf, "Floor %d, %s", w.floor_num, w.biome_name().c_str());
    text_in(buf, r.x, r.y + 66, r.width, 15, UI_TEXT, 1);
    std::snprintf(buf, sizeof buf, "%s LV %d   |   best floor %d", w.hero.cls.c_str(), w.hero.lv, best_floor);
    text_in(buf, r.x, r.y + 90, r.width, 13, UI_DIM, 1);
    text_in(w.log_line, r.x, r.y + 116, r.width, 12, UI_DIM, 1);
    if (button({r.x + 20, r.y + 172, 110, 40}, "R", "Again", false, UI_GREEN)) hit = 0;
    if (button({r.x + 135, r.y + 172, 110, 40}, "M", "Menu", false, UI_BLUE)) hit = 1;
    if (button({r.x + 250, r.y + 172, 110, 40}, "Q", "Quit", false, UI_RED)) hit = 2;
    return hit;
}

// port: _draw_victory
int draw_victory(const World& w, int sw, int sh) {
    int hit = -1;
    DrawRectangle(0, 0, sw, sh, Color{5, 8, 15, 155});
    Rectangle r{sw * 0.5f - 250, sh * 0.5f - 160, 500, 320};
    DrawRectangleRec(r, UI_BG);
    DrawRectangleLinesEx(r, 3, UI_GOLD);
    std::string title = w.mode == "HARD" ? "HARD CONQUERED" : w.mode == "DAILY" ? "DAILY COMPLETE" : "TRIAL COMPLETE";
    text_in(title, r.x, r.y + 28, r.width, 32, UI_GOLD, 1);
    text_in("Run complete", r.x, r.y + 72, r.width, 18, UI_GREEN, 1);
    char buf[160];
    std::snprintf(buf, sizeof buf, "Floors 1 to %d, all of them", w.floor_num);
    text_in(buf, r.x, r.y + 104, r.width, 15, UI_TEXT, 1);
    std::snprintf(buf, sizeof buf, "%s LV %d   |   %d kills   |   %d bosses   |   %d G",
                  w.hero.cls.c_str(), w.hero.lv, w.hero.kills, w.hero.boss_kills, w.hero.gold);
    text_in(buf, r.x, r.y + 134, r.width, 13, UI_DIM, 1);
    if (button({r.x + 24, r.y + 204, 220, 42}, "M", "Main menu", false, UI_BLUE)) hit = 0;
    if (button({r.x + 256, r.y + 204, 220, 42}, "Q", "Quit game", false, UI_RED)) hit = 1;
    text_in("ESC stays to look around   |   the save keeps this victory", r.x, r.y + r.height - 26, r.width, 11, UI_DIM, 1);
    return hit;
}
