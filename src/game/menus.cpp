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

// port: _draw_class_select
int draw_class_select(const Art& art, int sel, int sw, int sh) {
    int hit = -1;
    menu_back(art);
    Rectangle r{(float)sw * 0.5f - 386, (float)sh * 0.5f - 276, 772, 552};
    panel(r, "CHOOSE YOUR CLASS");
    int shown = -1; // the class under the mouse (or picked with the keys) shows its spells and passive
    for (int i = 0; i < class_count(); i++) {
        const ClassDef& c = class_at(i);
        std::string cname(c.name);
        Rectangle b{r.x + 16 + (float)(i % 2) * 374, r.y + 48 + (float)(i / 2) * 113, 366, 106};
        Color col = class_color(cname);
        btn(b, sel == i, col);
        if (hovered(b)) shown = i;
        if (clicked(b)) hit = i;
        box({b.x + 10, b.y + 10, 44, 44}, darker(col, 0.45f), col, 8, 2);
        draw_doll(art, cname, at(b, 32, 31), 44);
        key(at(b, 16, 70), std::to_string(i + 1));
        t(at(b, 66, 27), cname, 17, col);
        t(at(b, 0, 26), std::string(role_of(cname)) + ", " + (c.ranged ? "ranged" : "melee"), 11, role_col(cname), 354, 2);
        t(at(b, 66, 47), "E  " + std::string(c.skill), 12, UI_BLUE);
        t(at(b, 206, 47), "F  " + std::string(ult_name(cname)), 12, UI_GOLD);
        bool fury = cname == "Warrior" || cname == "Rogue" || cname == "Ranger";
        struct St { const char* n; float k; Color c; };
        const St st[6] = {{"Life", (float)c.hp / 24.0f, {64, 191, 97, 255}},
                          {fury ? "Fury" : "Mana", fury ? 1.0f : (float)c.mp / 26.0f, fury ? Color{255, 102, 31, 255} : Color{64, 128, 242, 255}},
                          {"Attack", (float)c.atk / 4.0f, {235, 102, 89, 255}}, {"Defense", (float)c.def / 2.0f, {158, 168, 191, 255}},
                          {"Speed", (c.spd - 3.0f) / 1.3f, {115, 217, 230, 255}}, {"Crit", c.crit / 0.28f, UI_GOLD}};
        for (int k = 0; k < 6; k++) {
            Vector2 sp = at(b, 66 + (float)(k % 2) * 146, 58 + (float)(k / 2) * 15);
            t({sp.x, sp.y + 9}, st[k].n, 10, UI_DIM);
            bar({sp.x + 46, sp.y + 2, 86, 7}, st[k].k, st[k].c);
        }
    }
    if (shown < 0) shown = sel >= 0 && sel < class_count() && !hovered(r) ? sel : -1;
    std::string foot = "Click or keys 1 to 8   |   ESC back   |   deep floors want a tank and a healer";
    std::string special = "Warrior, Rogue and Ranger burn FURY: it fills by hitting, stays until spent, and their spells hit 2.6 times as hard";
    Color fc = UI_DIM;
    if (shown >= 0) {
        std::string cname(class_at(shown).name);
        foot = "Spells by level   ";
        for (int k = 0; k < 5; k++) foot += std::string(k ? ",  " : "") + spell_name(cname, k) + " " + std::to_string(spell_level(k));
        fc = UI_BLUE;
        auto pv = passive_of(cname);
        special = std::string(pv.first) + "   " + pv.second;
    }
    t({r.x, r.y + r.height - 32}, special, 12, UI_GOLD, 772, 1);
    t({r.x, r.y + r.height - 13}, foot, 12, fc, 772, 1);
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
    const std::pair<std::string, std::string> keys[16] = {
        {mv, "Move"}, {"CLICK", "Attack where the mouse points"},
        {s.key_name(ACT_SKILL), "Class skill (or right click)"}, {sp, "Spells. A staff adds 6, 7, 8"},
        {s.key_name(ACT_ULT), "Ultimate, when full"}, {s.key_name(ACT_DOOR), "Open or close a door"},
        {s.key_name(ACT_DASH), "Tap to dash (crosses lava), hold to run"}, {"WHEEL", "Zoom in or out"},
        {s.key_name(ACT_POTION), "Drink potion"}, {s.key_name(ACT_SKILLS), "Abilities and attributes"},
        {s.key_name(ACT_INV), "Inventory and forge"}, {s.key_name(ACT_MAP), "Map"},
        {"C", "Item catalog"}, {s.key_name(ACT_PING), "Ping the map (or middle mouse)"},
        {"OPTIONS", "Change every key in Options, Controls"}, {"CTRL+KEY", "Raise that ability a rank"}};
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
    t({r.x, r.y + r.height - 16}, "ESC, H or Enter to go back", 12, UI_DIM, 660, 1);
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

// port: _draw_dead
int draw_dead(const World& w, int best_floor, int sw, int sh) {
    int hit = -1;
    DrawRectangleRec({-1, -1, (float)sw + 2, (float)sh + 2}, Color{31, 5, 8, 140});
    Rectangle r{(float)sw * 0.5f - 190, (float)sh * 0.5f - 115, 380, 230};
    box(r, UI_BG, UI_RED, 10, 2);
    t(at(r, 0, 46), "YOU FELL", 30, UI_RED, 380, 1);
    t(at(r, 0, 76), "Floor " + std::to_string(w.floor_num) + ", " + w.biome_name(), 15, UI_TEXT, 380, 1);
    char buf[128];
    std::snprintf(buf, sizeof buf, "%s LV %d   |   best floor %d", w.hero.cls.c_str(), w.hero.lv, best_floor);
    t(at(r, 0, 98), buf, 13, UI_DIM, 380, 1);
    if (w.mode == "DAILY") t(at(r, 0, 122), w.daily_ranked ? "Daily: this was the ranked run. Again is practice" : "Daily practice run", 13, DAILY_COL, 380, 1);
    else if (!w.log_line.empty()) t(at(r, 0, 122), w.log_line, 12, UI_DIM, 380, 1);
    if (btn_text({r.x + 20, r.y + 172, 110, 40}, "R", "Again", false, UI_GREEN)) hit = 0;
    if (btn_text({r.x + 135, r.y + 172, 110, 40}, "M", "Menu", false, UI_BLUE)) hit = 1;
    if (btn_text({r.x + 250, r.y + 172, 110, 40}, "Q", "Quit", false, UI_RED)) hit = 2;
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
