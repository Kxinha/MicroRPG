#include "bag_ui.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {
const Color UI_BG{15, 14, 18, 245}, UI_CARD{28, 26, 33, 245}, UI_LINE{82, 69, 51, 255};
const Color UI_TEXT{242, 237, 224, 255}, UI_DIM{173, 163, 145, 255}, UI_BLUE{102, 199, 255, 255};
const Color UI_GOLD{255, 209, 82, 255}, UI_GREEN{102, 235, 140, 255}, UI_RED{255, 102, 107, 255};
constexpr float W = 784, H = 546, CELL = 52;
constexpr int COLS = 5, PAGE = 20, BAG_MAX = 50;
// port: bag.gd WORN, pairs of slots left and right of the hero
constexpr int WORN[4][2] = {{HEAD, NECK}, {ARMOR, BACK}, {WEAPON, OFF}, {RING, FEET}};

Color darker(Color c, float k) { return {(unsigned char)(c.r * (1 - k)), (unsigned char)(c.g * (1 - k)), (unsigned char)(c.b * (1 - k)), c.a}; }
void text(const std::string& t, float x, float y, int size, Color c) { DrawText(t.c_str(), (int)x, (int)y, size, c); }
void text_in(const std::string& t, float x, float y, float w, int size, Color c, int align) {
    int tw = MeasureText(t.c_str(), size);
    float tx = align == 1 ? x + (w - tw) / 2 : align == 2 ? x + w - tw : x;
    DrawText(t.c_str(), (int)tx, (int)y, size, c);
}
// words that fit a width, line by line; returns the height used
float wrap(const std::string& t, float x, float y, float w, int size, Color c, int align = 0) {
    std::string line, word;
    float yy = y;
    auto flush = [&]() { if (!line.empty()) { text_in(line, x, yy, w, size, c, align); yy += size + 4; line.clear(); } };
    for (size_t i = 0; i <= t.size(); i++) {
        char ch = i < t.size() ? t[i] : ' ';
        if (ch == '\n') { if (!word.empty()) { line += (line.empty() ? "" : " ") + word; word.clear(); } flush(); yy += size / 2; continue; }
        if (ch != ' ') { word += ch; continue; }
        if (word.empty()) continue;
        std::string tryl = line.empty() ? word : line + " " + word;
        if (MeasureText(tryl.c_str(), size) > w && !line.empty()) { flush(); line = word; }
        else line = tryl;
        word.clear();
    }
    flush();
    return yy - y;
}
void inset(Rectangle r) { DrawRectangleRec(r, Color{10, 9, 12, 230}); DrawRectangleLinesEx(r, 1, UI_LINE); }
bool hovered(Rectangle r) { return CheckCollisionPointRec(GetMousePosition(), r); }
bool clicked(Rectangle r) { return hovered(r) && IsMouseButtonReleased(MOUSE_BUTTON_LEFT); }
bool button(Rectangle r, const std::string& label, bool on, Color col, int size = 14) {
    bool hov = hovered(r);
    DrawRectangleRec(r, on ? darker(col, 0.6f) : hov ? Color{51, 41, 31, 250} : UI_CARD);
    DrawRectangleLinesEx(r, hov || on ? 2.0f : 1.0f, hov || on ? col : UI_LINE);
    text_in(label, r.x, r.y + (r.height - size) / 2, r.width, size, UI_TEXT, 1);
    return clicked(r);
}
void key_cap(float x, float y, const std::string& k) {
    Rectangle r{x, y, 22, 20};
    DrawRectangleRec(r, Color{40, 36, 44, 255});
    DrawRectangleLinesEx(r, 1, UI_LINE);
    text_in(k, r.x, r.y + 4, r.width, 12, UI_TEXT, 1);
}
// port: _big, a wide action button with its key
bool big(Rectangle r, const std::string& k, const std::string& label, bool ok, Color col, const std::string& sub = "") {
    bool hov = ok && hovered(r);
    DrawRectangleRec(r, ok ? darker(col, hov ? 0.5f : 0.68f) : Color{30, 28, 32, 255});
    DrawRectangleLinesEx(r, hov ? 2.0f : 1.0f, ok ? col : UI_LINE);
    key_cap(r.x + 6, r.y + (r.height - 20) / 2, k);
    text(label, r.x + 34, r.y + (r.height - 14) / 2, 14, ok ? WHITE : UI_DIM);
    if (!sub.empty()) text_in(sub, r.x, r.y + (r.height - 11) / 2, r.width - 8, 11, UI_GOLD, 2);
    return ok && clicked(r);
}
bool real(const Gear& g) { return !(g.name == "Empty" || (g.kind.empty() && g.v == 0 && g.name.empty())); }
const Gear* item_at(const World& w, int i) {
    if (i >= 100) return i - 100 < SLOT_N ? &w.hero.gear[(size_t)(i - 100)] : nullptr;
    return i >= 0 && i < (int)w.hero.inv.size() ? &w.hero.inv[(size_t)i] : nullptr;
}
int cap_of(const World& w) { return std::clamp(w.hero.bag, 10, BAG_MAX); }
int slots_of(const World& w) { return std::max(1, std::max((int)w.hero.inv.size(), cap_of(w))); }
int pages_of(const World& w) { return (slots_of(w) + PAGE - 1) / PAGE; }
std::string kind_icon(const Gear& g) { return g.kind.empty() ? "armor" : g.kind; }

// port: bag.gd stats, what the hero fights with
struct Stat { const char* name; float v; const char* unit; };
std::vector<Stat> stats(const World& w) {
    const Hero& p = w.hero;
    const WeaponDef* wd = weapon_def(w.weapon_type());
    if (!wd) wd = weapon_def("Sword");
    float hit = p.atk * wd->mult + w.gear_stat("atk");
    float crit = std::min(85.0f, (p.crit + w.gear_stat("crit") * 0.015f + wd->crit) * 100.0f + w.gear_mod(M_CRIT) + w.gpow("Hood"));
    float rate = 1.0f / wd->cd;
    return {{"Damage", hit, ""}, {"Per second", hit * rate * (1.0f + crit * 0.0075f), ""},
            {"Defense", (float)(p.def + w.gear_stat("def")), ""}, {"Crit", crit, "%"},
            {"Life steal", p.ls * 100.0f + w.gear_mod(M_LS), "%"},
            {"Speed", std::min(25.0f, (float)(w.gear_mod(M_SPD) + w.gear_stat("spd") + w.gpow("Cloak"))), "%"},
            {"Mana speed", std::min(300.0f, w.gear_stat("mana") * 2.0f), "%"},
            {"More gold", w.gear_mod(M_GOLD) + std::min(100.0f, (float)w.gear_stat("gold")), "%"},
            {"More XP", w.gear_mod(M_XP) + std::min(100.0f, (float)w.gear_stat("xp")), "%"},
            {"Thorns", (float)w.gear_mod(M_THORNS), ""}};
}
std::string num(float v) { return std::to_string((int)std::lround(v)); }

// the power line of a piece: the text of items.gd with its number
std::string power_text(const Gear& g) {
    const PowerDef* pd = items::power_def(g.kind);
    int v = items::power(g.kind, g.tier);
    if (!pd || v == 0) return "";
    std::string t(pd->text), out;
    for (size_t i = 0; i < t.size(); i++) {
        if (t[i] == '%' && i + 1 < t.size() && t[i + 1] == 'd') { out += std::to_string(v); i++; }
        else if (t[i] == '%' && i + 1 < t.size() && t[i + 1] == '%') { out += '%'; i++; }
        else out += t[i];
    }
    return out;
}
std::string power_line(const Gear& g) {
    if (g.slot == WEAPON) return "damage";
    std::string_view st = items::stat_of(g.kind);
    if (st == "def") return "defense";
    if (st == "crit") return "crit";
    if (st == "xp") return "XP";
    if (st == "gold") return "gold";
    if (st == "mana") return "mana";
    if (st == "spd") return "speed";
    return "strength";
}

// port: _cell, one square with a piece in it
void cell(const World& w, const Art& art, BagUI& ui, Rectangle b, int i, const Gear* it, const char* empty) {
    bool has = it && real(*it);
    Color col = has ? rarity_color(it->tier) : Color{77, 64, 46, 255};
    DrawRectangleGradientV((int)b.x, (int)b.y, (int)b.width, (int)b.height, has ? darker(col, 0.55f) : Color{18, 17, 20, 255},
                           has ? darker(col, 0.85f) : Color{10, 10, 13, 255});
    if (has) draw_icon(art, it->tier, items::icon_row(kind_icon(*it)), {b.x + b.width / 2, b.y + b.height / 2}, 40, WHITE);
    else if (empty) text_in(empty, b.x, b.y + b.height / 2 - 4, b.width, 9, Color{128, 112, 92, 255}, 1);
    bool hov = hovered(b);
    DrawRectangleLinesEx(b, ui.sel == i ? 3.0f : has ? 2.0f : 1.0f, ui.sel == i ? WHITE : hov ? UI_GOLD : has ? col : Color{56, 48, 38, 255});
    if (clicked(b)) { // port: click, a second click within 0.4 s wears it
        double now = GetTime();
        bool twice = ui.last_sel == i && now - ui.last_click < 0.4;
        ui.sel = i; ui.last_sel = twice ? -1 : i; ui.last_click = now;
        if (twice) ui.act = B_EQUIP;
    }
    if (hov && IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) { ui.sel = i; ui.act = B_EQUIP; } // right click wears it
    if (!has) return;
    if (it->lk) { DrawRectangle((int)b.x + 5, (int)b.y + 8, 10, 8, UI_GOLD); DrawRectangleLines((int)b.x + 6, (int)b.y + 3, 8, 6, UI_GOLD); }
    if (i < 100) { // a red cross: not for this class; a green or red arrow: better or worse than the worn one
        float tx = b.x + b.width - 10, ty = b.y + 10;
        if (!items::can_use(it->kind, w.hero.cls)) {
            DrawLineEx({tx - 4, ty - 4}, {tx + 4, ty + 4}, 2.5f, UI_RED);
            DrawLineEx({tx - 4, ty + 4}, {tx + 4, ty - 4}, 2.5f, UI_RED);
        } else {
            float d = items::score(*it) - items::score(w.hero.gear[(size_t)it->slot]);
            if (d > 0.01f) DrawTriangle({tx, ty - 5}, {tx - 6, ty + 4}, {tx + 6, ty + 4}, UI_GREEN);
            else if (d < -0.01f) DrawTriangle({tx - 6, ty - 4}, {tx, ty + 5}, {tx + 6, ty - 4}, UI_RED);
        }
    }
}

// port: _hero, the worn pieces around the doll and the stat sheet
void hero_col(const World& w, const Art& art, BagUI& ui, Rectangle r) {
    inset(r);
    const Hero& h = w.hero;
    float mid = r.x + r.width / 2;
    for (int y = 0; y < 4; y++)
        for (int x = 0; x < 2; x++) {
            int s = WORN[y][x];
            Rectangle b{x == 0 ? r.x + 8 : r.x + r.width - 8 - CELL, r.y + 10 + y * 58.0f, CELL, CELL};
            cell(w, art, ui, b, 100 + s, &h.gear[(size_t)s], std::string(SLOT_NAMES[s]).c_str());
        }
    DrawEllipse((int)mid, (int)(r.y + 182), 40, 12, Color{0, 0, 0, 97});
    draw_doll_gear(art, h.cls, h.gear, {mid, r.y + 128}, 106, false, WHITE);
    text_in(h.cls, r.x + 60, r.y + 198, r.width - 120, 15, UI_GOLD, 1);
    text_in("LV " + std::to_string(h.lv), r.x + 60, r.y + 216, r.width - 120, 11, UI_DIM, 1);
    float y = r.y + 250;
    DrawRectangle((int)r.x + 10, (int)y, (int)r.width - 20, 1, UI_LINE);
    y += 10;
    std::vector<Stat> rows = stats(w);
    rows.insert(rows.begin(), Stat{"Life", (float)h.max_hp, ""});
    int k = 0;
    for (const Stat& s : rows) {
        if (std::string(s.name) == "Mana speed" && w.uses_fury()) continue;
        float yy = y + k * 19.0f;
        if (k % 2 == 0) DrawRectangle((int)r.x + 8, (int)yy, (int)r.width - 16, 19, Color{255, 255, 255, 8});
        text(s.name, r.x + 14, yy + 3, 12, UI_DIM);
        text_in(num(s.v) + s.unit, r.x, yy + 3, r.width - 14, 13, UI_TEXT, 2);
        k++;
    }
}

// port: _grid, the bag cells, page tabs, buttons and the full bag switches
void grid(const World& w, const Art& art, BagUI& ui, Rectangle r) {
    inset(r);
    const Hero& h = w.hero;
    int cap = cap_of(w);
    text("BAG", r.x + 12, r.y + 8, 13, UI_GOLD);
    text_in(std::to_string(h.inv.size()) + " / " + std::to_string(cap), r.x, r.y + 8, r.width - 12, 13, (int)h.inv.size() >= cap ? UI_RED : UI_DIM, 2);
    if (pages_of(w) > 1)
        for (int k = 0; k < pages_of(w); k++)
            if (button({r.x + 52 + k * 28.0f, r.y + 5, 24, 20}, std::to_string(k + 1), k == ui.page, UI_GOLD, 12)) {
                ui.page = k;
                if (ui.sel < 100) ui.sel = std::min(k * PAGE, slots_of(w) - 1);
            }
    for (int li = 0; li < PAGE; li++) {
        int i = ui.page * PAGE + li;
        Rectangle cb{r.x + 14 + (li % COLS) * 52.0f, r.y + 28 + (li / COLS) * 52.0f, 50, 50};
        if (i < std::max((int)h.inv.size(), cap)) cell(w, art, ui, cb, i, i < (int)h.inv.size() ? &h.inv[(size_t)i] : nullptr, nullptr);
        else if (i < BAG_MAX) { // not bought yet
            DrawRectangleRec(cb, Color{8, 8, 9, 255});
            DrawRectangleLinesEx(cb, 1, Color{36, 31, 26, 255});
            if (i == cap) text_in("Shop", cb.x, cb.y + 20, cb.width, 10, Color{115, 102, 82, 255}, 1);
        }
    }
    struct Bt { const char* label; int act; float wd; };
    const Bt bt[4] = {{"Sort", B_SORT, 58}, {"Junk", B_JUNK, 58}, {"Sell all", B_ALL, 70}, {h.auto_equip ? "Auto" : "Manual", B_AEQ, 76}};
    float bx = 7;
    for (int i = 0; i < 4; i++) {
        bool on = i == 3 && h.auto_equip;
        if (button({r.x + bx, r.y + 236, bt[i].wd, 26}, bt[i].label, on, i == 2 ? UI_RED : on ? UI_GREEN : UI_GOLD)) ui.act = bt[i].act;
        bx += bt[i].wd + 3;
    }
    const char* sw_name[2] = {"Sell when full", "Swap the worst"};
    bool sw_on[2] = {h.sell_full, h.swap_worst};
    for (int i = 0; i < 2; i++) {
        Rectangle br{r.x + 7 + i * 137.0f, r.y + 264, 134, 25};
        if (button(br, "", sw_on[i], sw_on[i] ? UI_GREEN : UI_GOLD)) ui.act = i == 0 ? B_SFL : B_SWP;
        DrawRectangleLines((int)br.x + 8, (int)br.y + 6, 13, 13, sw_on[i] ? UI_GREEN : UI_DIM);
        if (sw_on[i]) DrawRectangle((int)br.x + 10, (int)br.y + 8, 9, 9, UI_GREEN);
        text(sw_name[i], br.x + 27, br.y + 7, 12, sw_on[i] ? UI_TEXT : UI_DIM);
    }
}

// port: bag.gd forge lower box (upgrade +1..+10, reforge, drill/socket/fuse gems, extract/imprint aspects, attune sets, void infuse, gift gold)
void lower_box(const World& w, BagUI& ui, Rectangle r) {
    inset(r);
    text("FORGE & CRAFT", r.x + 10, r.y + 7, 12, UI_GOLD);
    int gcnt = 0, vtot = 0, vess = -1;
    std::string best_gem, fuse_gem;
    for (const auto& kv : w.hero.gems) {
        if (kv.second > 0) { gcnt += kv.second; if (best_gem.empty()) best_gem = kv.first; }
        if (kv.second >= 3 && fuse_gem.empty()) fuse_gem = kv.first;
    }
    for (int i = 0; i < VOID_LORDS_N; i++) {
        vtot += w.hero.ve[(size_t)i];
        if (w.hero.ve[(size_t)i] >= VOID_INFUSE_COST && vess < 0) vess = i;
    }
    char cnts[96];
    std::snprintf(cnts, sizeof cnts, "%dg | %zua | %zus | %dV", gcnt, w.hero.aspb.size(), w.hero.setb.size(), vtot);
    text_in(cnts, r.x, r.y + 8, r.width - 8, 10, UI_DIM, 2);

    const Gear* it = item_at(w, ui.sel);
    float col1 = r.x + 6, col2 = r.x + r.width / 2 + 2, hw = r.width / 2 - 8;
    if (!it || !real(*it)) {
        wrap("Pick a piece to upgrade, reforge, socket gems, imprint aspects, attune sets, or infuse Void.",
             r.x + 10, r.y + 30, r.width - 20, 11, UI_DIM);
        if (big({col1, r.y + 114, hw, 28}, "C", "Fuse 3x", !fuse_gem.empty(), Color{160, 220, 255, 255})) ui.act = B_FUSE;
        if (big({col2, r.y + 114, hw, 28}, "Y", "Drop 100g", w.hero.gold >= 100, UI_GOLD)) ui.act = B_GIFT_GOLD;
        return;
    }
    bool can_up = it->v > 0 && it->up < UP_MAX && w.hero.gold >= forge_upgrade_cost(*it);
    bool can_rf = it->v > 0 && (MOD_COUNT[std::clamp(it->tier, 0, RARITY_N - 1)] + (it->up >= 5) + (it->up >= UP_MAX)) > 0 && w.hero.gold >= forge_reforge_cost(*it);
    bool can_dr = it->v > 0 && (int)it->so.size() < gem_socket_max(it->tier) && w.hero.gold >= gem_drill_cost(*it, w.floor_num);
    bool has_empty_so = false;
    for (const std::string& s : it->so) if (s.empty()) has_empty_so = true;
    bool can_so = has_empty_so && !best_gem.empty();
    bool can_ex = ui.sel < 100 && !it->lk && asp_def(it->asp) != nullptr && w.hero.gold >= asp_extract_cost(it->tier, w.floor_num);
    bool can_imp = !w.hero.aspb.empty() && it->v > 0;
    bool can_set = !w.hero.setb.empty() && it->v > 0;
    bool can_void = vess >= 0 && it->tier == 6;

    std::string up_sub = it->up >= UP_MAX ? "MAX" : std::to_string(forge_upgrade_cost(*it)) + "G";
    if (big({col1, r.y + 26, hw, 28}, "U", "+" + std::to_string(std::min(UP_MAX, it->up + 1)), can_up, UI_GOLD, up_sub)) ui.act = B_UPGRADE;
    if (big({col2, r.y + 26, hw, 28}, "K", "Socket", can_so, Color{160, 220, 255, 255})) ui.act = B_SOCKET;

    if (big({col1, r.y + 58, hw, 28}, "R", "Reforge", can_rf, UI_BLUE, std::to_string(forge_reforge_cost(*it)) + "G")) ui.act = B_REFORGE;
    if (big({col2, r.y + 58, hw, 28}, "C", "Fuse 3x", !fuse_gem.empty(), Color{160, 220, 255, 255})) ui.act = B_FUSE;

    if (big({col1, r.y + 90, hw, 28}, "G", "Drill", can_dr, Color{160, 220, 255, 255})) ui.act = B_DRILL;
    if (can_ex) {
        if (big({col2, r.y + 90, hw, 28}, "F", "Extract", can_ex, Color{255, 140, 51, 255})) ui.act = B_EXTRACT;
    } else {
        if (big({col2, r.y + 90, hw, 28}, "P", "Imprint", can_imp, Color{255, 140, 51, 255})) ui.act = B_IMPRINT;
    }

    if (big({col1, r.y + 122, hw, 28}, "V", "Void", can_void, Color{199, 140, 255, 255})) ui.act = B_VOID;
    if (big({col2, r.y + 122, hw, 28}, "T", "Set", can_set, UI_GREEN)) ui.act = B_ATTUNE;

    bool can_oh = ui.sel < 100 && it->slot == WEAPON && items::can_use(it->kind, w.hero.cls);
    if (big({col1, r.y + 153, hw, 24}, "H", "Off-hand", can_oh, UI_BLUE)) ui.act = B_OFFHAND;
    if (big({col2, r.y + 153, hw, 24}, "Y", "Drop 100g", w.hero.gold >= 100, UI_GOLD)) ui.act = B_GIFT_GOLD;
}

// port: _detail, the selected piece
void detail(const World& w, const Art& art, BagUI& ui, Rectangle r) {
    inset(r);
    const Gear* it = item_at(w, ui.sel);
    float x = r.x + 12, wd = r.width - 24;
    if (!it || !real(*it)) {
        wrap("Click a piece to see it.\n\nDouble click or right click wears it.\n\nAuto (Q) wears better drops at once, Manual keeps every drop in the bag. "
             "Locked pieces (L) are never replaced.\n\nA full bag leaves loot on the floor, unless Sell when full or Swap the worst is on.\n\nGear is rare. Bosses always drop some.",
             x, r.y + 60, wd, 13, UI_DIM, 1);
        return;
    }
    bool worn = ui.sel >= 100;
    Color col = rarity_color(it->tier);
    DrawRectangleGradientV((int)r.x + 2, (int)r.y + 2, (int)r.width - 4, 92, darker(col, 0.6f), Color{0, 0, 0, 0});
    draw_icon(art, it->tier, items::icon_row(kind_icon(*it)), {r.x + r.width / 2, r.y + 42}, 64, WHITE);
    std::string fn = it->name;
    text_in(fn, x, r.y + 82, wd, fn.size() < 19 ? 15 : fn.size() < 25 ? 12 : 10, col, 1);
    std::string kn = it->kind.empty() ? std::string(SLOT_NAMES[it->slot]) : std::string(items::kind_name(it->kind));
    text_in(std::string(RARITIES[it->tier]) + " " + kn + (it->up > 0 ? " +" + std::to_string(it->up) : "") + (worn ? ", worn" : ""), x, r.y + 102, wd, 12, UI_DIM, 1);
    float y = r.y + 124;
    std::string v = "+" + std::to_string(it->v);
    text(v, x, y, 22, UI_TEXT);
    text(power_line(*it), x + MeasureText(v.c_str(), 22) + 8, y + 6, 13, UI_DIM);
    y += 28;
    if (it->slot == WEAPON && !it->kind.empty()) {
        if (const WeaponDef* d = weapon_def(it->kind)) {
            char buf[96];
            if (d->ranged) std::snprintf(buf, sizeof buf, "Ranged");
            else std::snprintf(buf, sizeof buf, "Melee, reach %.1f", (double)(d->reach + d->rad * 0.5f));
            text(buf, x, y, 11, UI_DIM); y += 14;
            std::snprintf(buf, sizeof buf, "x%.2f damage every %.2f s", (double)d->mult, (double)d->cd);
            text(buf, x, y, 11, UI_DIM); y += 16;
        }
    }
    const char* mod_pre[MOD_N] = {"+", "+", "+", "+", "+", ""};
    const char* mod_post[MOD_N] = {"% crit", "% life steal", "% gold", "% XP", "% speed", " thorns"};
    for (int m = 0; m < MOD_N; m++)
        if (it->mods[(size_t)m]) {
            text(mod_pre[m] + std::to_string(it->mods[(size_t)m]) + mod_post[m], x, y, 13, Color{140, 191, 255, 255});
            y += 16;
        }
    std::string pw = power_text(*it);
    if (!pw.empty()) {
        const PowerDef* pd = items::power_def(it->kind);
        float top = y;
        y += 6;
        text(std::string(pd->name), x + 2, y, 12, UI_GOLD);
        y += 16;
        y += wrap(pw, x + 2, y, wd - 8, 12, UI_TEXT);
        DrawRectangleLinesEx({x - 4, top - 2, wd + 8, y - top + 4}, 1, Color{col.r, col.g, col.b, 128});
        y += 10;
    }
    if (!it->so.empty()) {
        std::string sl = "Sockets:";
        for (const std::string& s : it->so) sl += s.empty() ? " [ ]" : " [" + gem_name(s) + "]";
        y += wrap(sl, x, y, wd, 11, Color{160, 220, 255, 255}) + 4;
    }
    if (const AspectDef* ad = asp_def(it->asp)) {
        text(std::string("Aspect: ") + ad->name, x, y, 12, Color{255, 140, 51, 255}); y += 14;
        y += wrap(asp_text(it->asp, it->tier), x, y, wd, 11, UI_TEXT) + 4;
    }
    if (const SetDef* sd = set_def(it->set_k)) {
        int have = w.set_worn(it->set_k);
        text(std::string(sd->name) + " (" + std::to_string(have) + "/6)", x, y, 12, UI_GREEN); y += 15;
    }
    bool usable = items::can_use(it->kind, w.hero.cls) || it->kind.empty();
    if (!usable) {
        wrap("Not for your class, sell only.", x, y + 6, wd, 13, UI_RED);
    } else if (!worn && y < r.y + r.height - 186) { // what changes if you wear it
        DrawRectangle((int)x, (int)y, (int)wd, 1, UI_LINE);
        text("IF YOU WEAR IT", x, y + 6, 10, UI_GOLD);
        y += 22;
        World with;
        with.hero = w.hero;
        with.hero.gear[(size_t)it->slot] = *it;
        std::vector<Stat> a = stats(w), b = stats(with);
        bool same = true;
        for (size_t i = 0; i < a.size(); i++) {
            float d = b[i].v - a[i].v;
            if (std::fabs(d) < 0.5f || y > r.y + r.height - 164) continue;
            same = false;
            text(a[i].name, x, y, 12, UI_TEXT);
            text_in((d > 0 ? "+" : "") + num(d) + a[i].unit, x, y, wd, 13, d > 0 ? UI_GREEN : UI_RED, 2);
            y += 17;
        }
        if (same) text("Nothing changes", x, y, 12, UI_DIM);
    }
    float by = r.y + r.height - 102, hw = (wd + 2) / 2;
    if (!worn) {
        if (big({x - 4, by - 46, wd + 8, 38}, "E", "Equip", usable, UI_GREEN)) ui.act = B_EQUIP;
        if (big({x - 4, by - 2, wd + 8, 38}, "L", it->lk ? "Unlock" : "Lock", true, UI_GOLD)) ui.act = B_LOCK;
        if (!it->lk && big({x - 4, by + 42, wd + 8, 38}, "X", "Sell", true, UI_RED, std::to_string(items::sell_value(*it)) + " G")) ui.act = B_SELL;
        return;
    }
    bool can_off = ui.sel != 100 + WEAPON && (int)w.hero.inv.size() < cap_of(w);
    if (big({x - 4, by, wd + 8, 38}, "E", ui.sel != 100 + WEAPON ? "Take off" : "In your hands", can_off, UI_BLUE)) ui.act = B_EQUIP;
    if (big({x - 4, by + 44, hw, 38}, "L", it->lk ? "Unlock" : "Lock", true, UI_GOLD)) ui.act = B_LOCK;
}
} // namespace

void draw_bag_screen(const World& w, const Art& art, BagUI& ui, int sw, int sh) {
    Rectangle r{(sw - W) / 2, (sh - H) / 2, W, H};
    if (ui.sel < 100) {
        ui.sel = std::clamp(ui.sel, 0, slots_of(w) - 1);
        ui.page = ui.sel / PAGE;
    }
    ui.page = std::clamp(ui.page, 0, pages_of(w) - 1);
    DrawRectangle(0, 0, sw, sh, Color{0, 0, 0, 140});
    DrawRectangleRec(r, UI_BG);
    DrawRectangleLinesEx(r, 2, UI_GOLD);
    text_in("INVENTORY", r.x, r.y + 14, r.width, 22, UI_GOLD, 1);
    draw_icon(art, 1, items::MISC_ROW, {r.x + r.width - 118, r.y + 26}, 26, WHITE);
    text_in(std::to_string(w.hero.gold), r.x, r.y + 18, r.width - 24, 18, UI_GOLD, 2);
    hero_col(w, art, ui, {r.x + 14, r.y + 50, 230, 482});
    grid(w, art, ui, {r.x + 256, r.y + 50, 286, 290});
    lower_box(w, ui, {r.x + 256, r.y + 350, 286, 182});
    detail(w, art, ui, {r.x + 554, r.y + 50, 216, 482});
}

// port: bag.gd key + act (the actions of the forge, gems, aspects, sets, gold and drop are not ported)
bool bag_keys(World& w, BagUI& ui) {
    bool shift = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
    if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_I)) return false;
    // port: _move, arrows walk the grid and step over to the worn pieces at the left edge
    int dx = (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D)) - (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A));
    int dy = (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S)) - (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W));
    if (dx || dy) {
        if (ui.sel < 100) {
            int li = ui.sel - ui.page * PAGE, cx = li % COLS, cy = li / COLS;
            if (dx < 0 && cx == 0) ui.sel = 100 + WORN[std::min(cy, 3)][1];
            else {
                cx = ((cx + dx) % COLS + COLS) % COLS; cy = ((cy + dy) % 4 + 4) % 4;
                ui.sel = std::min(ui.page * PAGE + cy * COLS + cx, slots_of(w) - 1);
            }
        } else {
            int s = ui.sel - 100;
            for (int y = 0; y < 4; y++)
                for (int x = 0; x < 2; x++) {
                    if (WORN[y][x] != s) continue;
                    if (dx > 0 && x == 1) ui.sel = ui.page * PAGE + y * COLS;
                    else ui.sel = 100 + WORN[((y + dy) % 4 + 4) % 4][std::clamp(x + dx, 0, 1)];
                    y = 4; break;
                }
        }
    }
    int act = ui.act;
    ui.act = B_NONE;
    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER) || IsKeyPressed(KEY_E) || IsKeyPressed(KEY_SPACE)) act = B_EQUIP;
    if (IsKeyPressed(KEY_X)) act = shift ? B_ALL : B_SELL;
    if (IsKeyPressed(KEY_L)) act = B_LOCK;
    if (IsKeyPressed(KEY_J)) act = B_JUNK;
    if (IsKeyPressed(KEY_O)) act = B_SORT;
    if (IsKeyPressed(KEY_Q)) act = B_AEQ;
    if (IsKeyPressed(KEY_U)) act = B_UPGRADE;
    if (IsKeyPressed(KEY_R)) act = B_REFORGE;
    if (IsKeyPressed(KEY_G)) act = B_DRILL;
    if (IsKeyPressed(KEY_F)) act = B_EXTRACT;
    if (IsKeyPressed(KEY_K)) act = B_SOCKET;
    if (IsKeyPressed(KEY_C)) act = B_FUSE;
    if (IsKeyPressed(KEY_P)) act = B_IMPRINT;
    if (IsKeyPressed(KEY_T)) act = B_ATTUNE;
    if (IsKeyPressed(KEY_V)) act = B_VOID;
    if (IsKeyPressed(KEY_H)) act = B_OFFHAND;
    if (IsKeyPressed(KEY_Y)) act = shift ? B_GIFT_ITEM : B_GIFT_GOLD;
    if (IsKeyPressed(KEY_RIGHT_BRACKET) || IsKeyPressed(KEY_PAGE_DOWN)) { ui.page = std::min(pages_of(w) - 1, ui.page + 1); ui.sel = std::min(ui.page * PAGE, slots_of(w) - 1); }
    if (IsKeyPressed(KEY_LEFT_BRACKET) || IsKeyPressed(KEY_PAGE_UP)) { ui.page = std::max(0, ui.page - 1); ui.sel = ui.page * PAGE; }
    for (int k = 0; k < 9; k++)
        if (IsKeyPressed(KEY_ONE + k) && ui.page * PAGE + k < (int)w.hero.inv.size()) { ui.sel = ui.page * PAGE + k; act = B_EQUIP; }
    switch (act) {
    case B_EQUIP:
        if (ui.sel >= 100) w.unequip_item(ui.sel - 100);
        else w.equip_inv_item(ui.sel);
        break;
    case B_SELL: if (ui.sel < 100) w.sell_inv_item(ui.sel); break;
    case B_LOCK: w.lock_item(ui.sel); break;
    case B_SORT: w.sort_inv(); ui.sel = 0; break;
    case B_JUNK: w.sell_junk(); ui.sel = 0; break;
    case B_ALL: w.sell_all_inv(); ui.sel = 0; break;
    case B_AEQ: w.toggle_auto_equip(); break;
    case B_SFL: w.toggle_bag_rule(true); break;
    case B_SWP: w.toggle_bag_rule(false); break;
    case B_UPGRADE: w.upgrade_item(ui.sel); break;
    case B_REFORGE: w.reforge_item(ui.sel); break;
    case B_DRILL: w.drill_socket(ui.sel); break;
    case B_EXTRACT: if (ui.sel < 100) w.extract_aspect(ui.sel); break;
    case B_SOCKET:
        for (const auto& kv : w.hero.gems)
            if (kv.second > 0) { w.socket_gem(ui.sel, kv.first); break; }
        break;
    case B_FUSE:
        for (const auto& kv : w.hero.gems)
            if (kv.second >= 3) { w.fuse_gems(kv.first); break; }
        break;
    case B_IMPRINT:
        if (!w.hero.aspb.empty()) w.imprint_aspect(ui.sel, w.hero.aspb.front());
        break;
    case B_ATTUNE:
        if (!w.hero.setb.empty()) w.attune_set(ui.sel, w.hero.setb.front());
        break;
    case B_VOID:
        for (int i = 0; i < VOID_LORDS_N; i++)
            if (w.hero.ve[(size_t)i] >= VOID_INFUSE_COST) { w.infuse_void(ui.sel, i); break; }
        break;
    case B_OFFHAND: if (ui.sel < 100) w.equip_offhand(ui.sel); break;
    case B_GIFT_GOLD: w.drop_gift_gold(100); break;
    case B_GIFT_ITEM: if (ui.sel < 100) w.drop_gift_gear(ui.sel); break;
    default: break;
    }
    return true;
}
