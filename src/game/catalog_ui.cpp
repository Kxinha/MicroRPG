#include "catalog_ui.h"
#include "../core/data.h"
#include "../core/forge.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

namespace {
const Color UI_BG{15, 14, 18, 245}, UI_CARD{26, 25, 32, 245}, UI_HOVER{48, 42, 34, 250}, UI_LINE{82, 69, 51, 255};
const Color UI_TEXT{242, 237, 224, 255}, UI_DIM{168, 158, 140, 255};
const Color UI_GOLD{255, 209, 82, 255}, UI_GREEN{102, 235, 140, 255}, UI_RED{255, 102, 107, 255}, UI_BLUE{110, 180, 255, 255};
const Color VOID_COL{140, 255, 235, 255};

const char* SHORT_R[RARITY_N] = {"Common", "Uncom.", "Rare", "Epic", "Legend.", "Mythic", "Ancient", "Void"};
const int MARKS[] = {1, 3, 5, 10, 25, 45, 75, 100};
constexpr int MARKS_N = 8;
const int FIRST_FLOOR[RARITY_N] = {1, 1, 3, 6, 12, 22, 35, 81};

struct GroupDef { const char* name; int from; int to; };
// Matches items_data::NAMES order: 0..9 melee/ranged weapons, 10..15 armor/head, 16..23 off-hand, 24..33 accessories
// Let's group by Slot so every item kind is cleanly grouped into 4 tabs!
struct SrcRow { Source s; const char* name; };
const SrcRow SRC_ROWS[] = {
    {Source::Enemy, "Monster"}, {Source::Elite, "Elite"}, {Source::Chest, "Chest"},
    {Source::Vault, "Secret Vault"}, {Source::Prize, "Goblin / Gambler"}, {Source::Boss, "Boss"},
};

void txt(float x, float y, const std::string& s, int sz, Color c, float w = -1, int al = 0) {
    int tw = MeasureText(s.c_str(), sz);
    float tx = (w > 0 && al == 1) ? x + (w - (float)tw) * 0.5f : (w > 0 && al == 2) ? x + w - (float)tw : x;
    DrawText(s.c_str(), (int)tx, (int)y, sz, c);
}
bool hovered(Rectangle r) { return CheckCollisionPointRec(GetMousePosition(), r); }
bool clicked(Rectangle r) { return hovered(r) && IsMouseButtonReleased(MOUSE_BUTTON_LEFT); }
void box(Rectangle r, Color bg, Color line, float rad = 5, float bw = 1) {
    float k = std::min(1.0f, rad * 2.0f / std::max(1.0f, std::min(r.width, r.height)));
    if (bg.a) DrawRectangleRounded(r, k, 4, bg);
    if (line.a) DrawRectangleRoundedLinesEx(r, k, 4, bw, line);
}
Color dark_col(Color c, float factor) {
    return {(unsigned char)(c.r * factor), (unsigned char)(c.g * factor), (unsigned char)(c.b * factor), 255};
}
void step_floor(int& fl, int d) {
    int next = fl;
    for (int i = 0; i < MARKS_N; i++) {
        if (d > 0 && MARKS[i] > fl) { next = MARKS[i]; break; }
        if (d < 0 && MARKS[i] < fl) next = MARKS[i];
    }
    fl = next;
}

std::string power_fmt(std::string_view kind, int tier) {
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

void draw_floor_picker(float x, float y, int& fl) {
    Rectangle bl{x, y, 40, 22}, br{x + 132, y, 40, 22};
    box(bl, hovered(bl) ? UI_HOVER : UI_CARD, UI_LINE, 4);
    box(br, hovered(br) ? UI_HOVER : UI_CARD, UI_LINE, 4);
    txt(bl.x, bl.y + 5, "< Q", 11, UI_GOLD, 40, 1);
    txt(br.x, br.y + 5, "E >", 11, UI_GOLD, 40, 1);
    if (clicked(bl)) step_floor(fl, -1);
    if (clicked(br)) step_floor(fl, 1);
    char b[32];
    std::snprintf(b, sizeof b, "on floor %d", fl);
    txt(x + 40, y + 5, b, 11, UI_TEXT, 92, 1);
}

void draw_items_page(const Catalog& cat, const Art& art, CatalogUI& ui, const std::string& hero_cls, Rectangle r) {
    int n = items_data::NAMES_N;
    int per_group = 9;
    int ng = (n + per_group - 1) / per_group;
    int g = std::clamp(ui.sel_y / per_group, 0, ng - 1);
    static const char* GNAMES[4] = {"Weapons I", "Weapons II", "Armor & Off", "Accessories"};
    for (int i = 0; i < ng && i < 4; i++) {
        Rectangle cb{r.x + 20.0f + (float)i * 107.0f, r.y + 50.0f, 103.0f, 22.0f};
        bool on = (i == g);
        box(cb, on ? UI_HOVER : UI_CARD, on ? UI_GOLD : UI_LINE, 5);
        txt(cb.x, cb.y + 5.0f, GNAMES[i], 10, on ? UI_GOLD : UI_DIM, cb.width, 1);
        if (clicked(cb)) ui.sel_y = i * per_group;
    }

    float ox = r.x + 20.0f, oy = r.y + 84.0f;
    for (int x = 0; x < RARITY_N; x++)
        txt(ox + 76.0f + (float)x * 44.0f, oy, SHORT_R[x], 9, rarity_color(x), 44.0f, 1);

    int y0 = g * per_group;
    int y1 = std::min(n, y0 + per_group);
    for (int y = y0; y < y1; y++) {
        std::string_view kind = items_data::NAMES[y].kind;
        int row = y - y0;
        bool mine = hero_cls.empty() || items::can_use(kind, hero_cls);
        txt(ox, oy + 22.0f + (float)row * 41.0f, std::string(items::kind_name(kind)), 11, mine ? UI_TEXT : UI_LINE);
        int irow = items::icon_row(kind);
        for (int x = 0; x < RARITY_N; x++) {
            Rectangle c{ox + 76.0f + (float)x * 44.0f, oy + 12.0f + (float)row * 41.0f, 41.0f, 38.0f};
            bool on = (ui.sel_x == x && ui.sel_y == y);
            std::string id = std::string(kind) + ":" + std::to_string(x);
            bool has = cat.has(id);
            Color rc = rarity_color(x);
            box(c, has ? dark_col(rc, 0.25f) : Color{13, 15, 22, 255}, on ? WHITE : (has ? rc : dark_col(rc, 0.4f)), 5, on ? 2.0f : 1.0f);
            draw_icon(art, x, irow, {c.x + c.width * 0.5f, c.y + c.height * 0.5f}, 30.0f, has ? WHITE : Color{0, 0, 0, 190});
            if (!has) txt(c.x, c.y + 11.0f, "?", 14, dark_col(rc, 0.75f), c.width, 1);
            if (clicked(c)) { ui.sel_x = x; ui.sel_y = y; }
        }
    }

    // Detail panel
    Rectangle d{r.x + 462.0f, r.y + 52.0f, 288.0f, 460.0f};
    std::string_view kind = items_data::NAMES[std::clamp(ui.sel_y, 0, n - 1)].kind;
    int t = std::clamp(ui.sel_x, 0, RARITY_N - 1);
    Color rc = rarity_color(t);
    std::string id = std::string(kind) + ":" + std::to_string(t);
    bool has = cat.has(id);
    box(d, UI_CARD, rc, 8, 2);

    float x = d.x + 14.0f, y = d.y + 14.0f, wd = d.width - 28.0f;
    Rectangle ic{x, y, 72.0f, 72.0f};
    box(ic, dark_col(rc, 0.22f), rc, 6, 2);
    draw_icon(art, t, items::icon_row(kind), {ic.x + 36.0f, ic.y + 36.0f}, 60.0f, has ? WHITE : Color{0, 0, 0, 200});
    if (!has) txt(ic.x, ic.y + 20.0f, "?", 30, rc, 72.0f, 1);

    std::string nm = has ? std::string(items::base_name(kind, t)) : "Not found yet";
    txt(x + 82.0f, y + 6.0f, nm, nm.size() > 16 ? 13 : 16, has ? rc : UI_DIM);
    txt(x + 82.0f, y + 32.0f, std::string(RARITIES[t]) + " " + std::string(items::kind_name(kind)), 11, rc);
    if (has) {
        char fb[48];
        std::snprintf(fb, sizeof fb, "First found on floor %d", cat.found.at(id));
        txt(x + 82.0f, y + 50.0f, fb, 10, UI_DIM);
    }

    y += 88.0f;
    int sl = items::slot_of(kind);
    int base_v = std::max(1, (int)std::lround((float)items::base_value(ui.fl, t) * items::slot_scale(sl)));
    char sb[64];
    std::snprintf(sb, sizeof sb, "Strength +%d on floor %d", base_v, ui.fl);
    txt(x, y, sb, 12, UI_TEXT);
    int mods = MOD_COUNT[t];
    char mb[48];
    if (mods == 0) std::snprintf(mb, sizeof mb, "No bonus stats");
    else std::snprintf(mb, sizeof mb, "%d bonus stat%s", mods, mods > 1 ? "s" : "");
    txt(x, y + 18.0f, mb, 12, mods > 0 ? UI_GREEN : UI_DIM);

    y += 42.0f;
    std::string pw = power_fmt(kind, t);
    Rectangle pbox{x, y, wd, 58.0f};
    box(pbox, pw.empty() ? Color{14, 16, 22, 255} : dark_col(rc, 0.18f), Color{0, 0, 0, 0}, 5);
    if (!pw.empty()) {
        const PowerDef* pd = items::power_def(kind);
        txt(x + 8.0f, y + 8.0f, std::string("POWER  ") + (pd ? std::string(pd->name) : ""), 12, rc);
        txt(x + 8.0f, y + 28.0f, pw, 11, UI_TEXT);
    } else {
        txt(x + 8.0f, y + 8.0f, "No power", 12, UI_DIM);
        int fp = std::min(6, items::first_power(kind));
        txt(x + 8.0f, y + 28.0f, std::string("Its power begins at ") + std::string(RARITIES[fp]) + ".", 11, UI_DIM);
    }

    y += 72.0f;
    if (t >= VOID_T) {
        txt(x, y, "ONLY IN THE VOID", 11, rc);
        txt(x, y + 20.0f, "Never drops by luck. Void lords", 11, UI_TEXT);
        txt(x, y + 36.0f, "or Void Forge (Ancient + 5 Essences).", 11, UI_TEXT);
        return;
    }
    txt(x, y, "DROP CHANCE", 11, rc);
    draw_floor_picker(x + (wd - 172.0f) * 0.5f, y + 16.0f, ui.fl);
    y += 46.0f;
    if (ui.fl < FIRST_FLOOR[t]) {
        char ff[48];
        std::snprintf(ff, sizeof ff, "Only from floor %d down", FIRST_FLOOR[t]);
        txt(x, y + 12.0f, ff, 12, UI_RED);
    } else {
        for (const auto& sr : SRC_ROWS) {
            float oi = Catalog::one_in(sr.s, ui.fl, t);
            Color oc = oi <= 0.0f ? UI_DIM : (oi < 20.0f ? UI_GREEN : (oi < 500.0f ? UI_GOLD : UI_RED));
            txt(x, y, sr.name, 11, UI_DIM);
            txt(x, y, Catalog::ratio_text(oi), 11, oc, wd, 2);
            y += 19.0f;
        }
    }
}

void draw_guide_page(const Catalog& cat, CatalogUI& ui, Rectangle r) {
    float x = r.x + 20.0f, y = r.y + 60.0f, wd = r.width - 40.0f;
    const float xs[6] = {0, 118, 240, 360, 480, 600};
    const char* heads[6] = {"RARITY", "FOUND FROM", "STRENGTH", "BONUS STATS", "POWER", "FOUND"};
    for (int i = 0; i < 6; i++) txt(x + xs[i], y, heads[i], 10, UI_DIM);
    for (int t = 0; t < RARITY_N; t++) {
        Rectangle b{x, y + 14.0f + (float)t * 22.0f, wd, 20.0f};
        box(b, UI_CARD, Color{0, 0, 0, 0}, 4);
        Color rc = rarity_color(t);
        DrawRectangle((int)b.x, (int)b.y + 2, 4, 16, rc);
        int fn = 0, pn = 0;
        for (int k = 0; k < items_data::NAMES_N; k++) {
            std::string_view kd = items_data::NAMES[k].kind;
            if (cat.has(std::string(kd) + ":" + std::to_string(t))) fn++;
            if (items::power(kd, t) > 0) pn++;
        }
        char c1[32], c2[32], c3[16], c4[32], c5[32];
        if (t >= VOID_T) std::snprintf(c1, sizeof c1, "the Void");
        else std::snprintf(c1, sizeof c1, "floor %d", FIRST_FLOOR[t]);
        std::snprintf(c2, sizeof c2, "x%.2f", 1.0 + (double)t * 0.65);
        if (MOD_COUNT[t] > 0) std::snprintf(c3, sizeof c3, "%d", MOD_COUNT[t]); else std::snprintf(c3, sizeof c3, "none");
        if (pn == 0) std::snprintf(c4, sizeof c4, "no");
        else if (pn == items_data::NAMES_N) std::snprintf(c4, sizeof c4, "all");
        else std::snprintf(c4, sizeof c4, "%d kinds", pn);
        std::snprintf(c5, sizeof c5, "%d / %d", fn, items_data::NAMES_N);

        txt(b.x + xs[0] + 10.0f, b.y + 4.0f, std::string(RARITIES[t]), 11, rc);
        txt(b.x + xs[1], b.y + 4.0f, c1, 11, UI_TEXT);
        txt(b.x + xs[2], b.y + 4.0f, c2, 11, UI_TEXT);
        txt(b.x + xs[3], b.y + 4.0f, c3, 11, MOD_COUNT[t] > 0 ? UI_TEXT : UI_DIM);
        txt(b.x + xs[4], b.y + 4.0f, c4, 11, pn > 0 ? UI_TEXT : UI_DIM);
        txt(b.x + xs[5], b.y + 4.0f, c5, 11, UI_TEXT);
    }

    y += 206.0f;
    txt(x, y, "HOW OFTEN IT DROPS", 12, UI_GOLD);
    draw_floor_picker(r.x + r.width - 192.0f, y - 4.0f, ui.fl);
    y += 26.0f;
    for (int t = 0; t < RARITY_N; t++) txt(x + 166.0f + (float)t * 70.0f, y, SHORT_R[t], 10, rarity_color(t), 68.0f, 1);
    int row = 0;
    for (const auto& sr : SRC_ROWS) {
        Rectangle b{x, y + 14.0f + (float)row * 25.0f, wd, 23.0f};
        box(b, UI_CARD, Color{0, 0, 0, 0}, 4);
        txt(b.x + 10.0f, b.y + 6.0f, sr.name, 11, UI_TEXT);
        for (int t = 0; t < RARITY_N; t++) {
            float oi = Catalog::one_in(sr.s, ui.fl, t);
            std::string tstr = oi > 0.0f ? Catalog::ratio_text(oi) : (t >= VOID_T && sr.s == Source::Boss ? "lords" : "never");
            txt(b.x + 166.0f + (float)t * 70.0f, b.y + 6.0f, tstr, 10, (oi > 0.0f || tstr == "lords") ? rarity_color(t) : UI_LINE, 68.0f, 1);
        }
        row++;
    }
}

void draw_void_page(const Catalog& cat, const Art& art, Rectangle r) {
    float x = r.x + 20.0f, y = r.y + 56.0f, wd = r.width - 40.0f;
    txt(x, y, "1% of stretches from floor 81 on. Pitch black, a Void lord on every floor, Essences for the Void Forge.", 11, UI_DIM);
    y += 22.0f;
    txt(x, y, "VOID LORD", 10, UI_DIM);
    txt(x + 310.0f, y, "SERVANT", 10, UI_DIM);
    txt(x + 510.0f, y, "ESSENCE", 10, UI_DIM);

    static const char* LORE[VOID_LORDS_N] = {
        "Warden of the Rift", "Weaver of Silence", "Devourer of Stars",
        "Herald of Entropy", "Sovereign of Ash", "The Unmaker of All"
    };
    static const char MINIONS[VOID_LORDS_N] = {'M', 'N', 'O', 'P', 'Q', 'R'};
    static const char* M_NAMES[VOID_LORDS_N] = {"Riftborn", "Null Shade", "Star Leech", "Entropy Husk", "Ash Wraith", "Unborn"};
    for (int i = 0; i < VOID_LORDS_N; i++) {
        Rectangle b{x, y + 16.0f + (float)i * 48.0f, wd, 44.0f};
        box(b, UI_CARD, Color{0, 0, 0, 0}, 5);
        int bk = 15 + i;
        bool seen = cat.has("v:B" + std::to_string(bk));
        bool seen_m = cat.has(std::string("v:") + MINIONS[i]);
        bool seen_e = cat.has("ve:" + std::to_string(i));
        std::string bsp = "B" + std::to_string(bk);
        draw_actor(art, bsp.c_str(), {b.x + 24.0f, b.y + 22.0f}, 36.0f, seen ? WHITE : Color{0, 0, 0, 210});
        const BossDef& bd = boss_def(bk);
        txt(b.x + 48.0f, b.y + 6.0f, seen ? std::string(bd.name) : "???", 13, seen ? VOID_COL : UI_LINE);
        txt(b.x + 48.0f, b.y + 24.0f, seen ? LORE[i] : "Not met yet", 10, UI_DIM);

        txt(b.x + 310.0f, b.y + 6.0f, seen_m ? M_NAMES[i] : "???", 12, seen_m ? UI_TEXT : UI_LINE);
        txt(b.x + 310.0f, b.y + 24.0f, "drops lord's Essence", 10, UI_DIM);

        txt(b.x + 510.0f, b.y + 6.0f, seen_e ? void_essence_name(i) : "???", 12, seen_e ? VOID_COL : UI_LINE);
        txt(b.x + 510.0f, b.y + 24.0f, "5 for Void Infusion", 10, UI_DIM);
    }

    y += 16.0f + (float)VOID_LORDS_N * 48.0f + 12.0f;
    txt(x, y, "THINGS OF THE VOID", 11, VOID_COL);
    static const char CREEP[8] = {'b', 'k', 's', 't', 'u', 'v', 'w', 'x'};
    for (int i = 0; i < 8; i++) {
        bool seen = cat.has(std::string("v:") + CREEP[i]);
        float cx = x + 36.0f + (float)i * 88.0f;
        std::string sp = std::string(1, CREEP[i]) + "0";
        draw_actor(art, sp.c_str(), {cx, y + 36.0f}, 34.0f, seen ? WHITE : Color{0, 0, 0, 210});
        const EnemyDef* ed = enemy_def(CREEP[i]);
        txt(cx - 42.0f, y + 58.0f, (seen && ed) ? std::string(ed->name) : "???", 10, seen ? UI_TEXT : UI_LINE, 84.0f, 1);
    }
}
} // namespace

bool draw_catalog_screen(const Catalog& cat, const Art& art, CatalogUI& ui, const std::string& hero_cls, int sw, int sh) {
    if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_C)) return false;
    if (IsKeyPressed(KEY_ONE)) ui.page = 0;
    if (IsKeyPressed(KEY_TWO)) ui.page = 1;
    if (IsKeyPressed(KEY_THREE)) ui.page = 2;
    if (IsKeyPressed(KEY_Q) || IsKeyPressed(KEY_MINUS)) step_floor(ui.fl, -1);
    if (IsKeyPressed(KEY_E) || IsKeyPressed(KEY_EQUAL)) step_floor(ui.fl, 1);
    if (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A)) ui.sel_x = (ui.sel_x + RARITY_N - 1) % RARITY_N;
    if (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D)) ui.sel_x = (ui.sel_x + 1) % RARITY_N;
    if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W)) ui.sel_y = (ui.sel_y + items_data::NAMES_N - 1) % items_data::NAMES_N;
    if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S)) ui.sel_y = (ui.sel_y + 1) % items_data::NAMES_N;
    if (IsKeyPressed(KEY_TAB)) ui.sel_y = ((ui.sel_y / 9 + 1) % 4) * 9;

    constexpr float W = 770.0f, H = 540.0f;
    Rectangle r{(float)sw * 0.5f - W * 0.5f, (float)sh * 0.5f - H * 0.5f, W, H};
    box(r, UI_BG, UI_GOLD, 6, 2);
    txt(r.x + 18.0f, r.y + 14.0f, "ITEM CATALOG", 20, UI_GOLD);

    int nf = cat.gear_found_count(), tot = cat.gear_total_count();
    char cnt[48];
    std::snprintf(cnt, sizeof cnt, "%d of %d found", nf, tot);
    txt(r.x + 190.0f, r.y + 18.0f, cnt, 12, UI_DIM);
    Rectangle bar{r.x + 300.0f, r.y + 20.0f, 70.0f, 8.0f};
    box(bar, Color{20, 20, 26, 255}, UI_LINE, 3);
    if (tot > 0 && nf > 0) DrawRectangle((int)bar.x + 1, (int)bar.y + 1, (int)((bar.width - 2) * (float)nf / (float)tot), (int)bar.height - 2, UI_GOLD);

    struct TabBtn { float x, w; const char* key; const char* lbl; Color col; };
    const TabBtn tabs[3] = {
        {r.x + W - 386.0f, 100.0f, "1", "Items", UI_GOLD},
        {r.x + W - 280.0f, 146.0f, "2", "Rarity guide", UI_GOLD},
        {r.x + W - 128.0f, 112.0f, "3", "The Void", VOID_COL},
    };
    for (int i = 0; i < 3; i++) {
        Rectangle tb{tabs[i].x, r.y + 10.0f, tabs[i].w, 28.0f};
        bool on = (ui.page == i);
        box(tb, on ? UI_HOVER : UI_CARD, on ? tabs[i].col : UI_LINE, 5, on ? 1.5f : 1.0f);
        txt(tb.x + 8.0f, tb.y + 7.0f, std::string(tabs[i].key) + " " + tabs[i].lbl, 11, on ? tabs[i].col : UI_DIM);
        if (clicked(tb)) ui.page = i;
    }

    if (ui.page == 0) draw_items_page(cat, art, ui, hero_cls, r);
    else if (ui.page == 1) draw_guide_page(cat, ui, r);
    else draw_void_page(cat, art, r);

    txt(r.x + 20.0f, r.y + H - 20.0f, "Arrows or mouse   |   TAB next group   |   Q/E floor   |   ESC back", 11, UI_DIM);
    return true;
}

void draw_catalog_card(const Catalog& cat, const Art& art, int sw, int sh) {
    if (!cat.has_card) return;
    const Gear& g = cat.card.gear;
    int t = std::clamp(g.tier, 0, RARITY_N - 1);
    Color rc = rarity_color(t);
    float a = std::clamp(std::min((4.0f - cat.card.t) * 5.0f, cat.card.t * 2.0f), 0.0f, 1.0f);
    unsigned char al = (unsigned char)(240.0f * a);
    Rectangle r{(float)sw * 0.5f - 165.0f, (float)sh - 214.0f + (1.0f - a) * 12.0f, 330.0f, 62.0f};
    box(r, {12, 14, 22, al}, {rc.r, rc.g, rc.b, al}, 8, 2);
    Rectangle ib{r.x + 8.0f, r.y + 8.0f, 46.0f, 46.0f};
    box(ib, dark_col(rc, 0.25f), {rc.r, rc.g, rc.b, al}, 5);
    draw_icon(art, t, items::icon_row(g.kind), {ib.x + 23.0f, ib.y + 23.0f}, 38.0f, {255, 255, 255, al});
    txt(r.x + 64.0f, r.y + 8.0f, cat.card.is_new ? "NEW IN THE CATALOG" : "RARE FIND", 10, cat.card.is_new ? UI_GOLD : UI_DIM);
    txt(r.x, r.y + 8.0f, std::string(RARITIES[t]), 11, {rc.r, rc.g, rc.b, al}, r.width - 12.0f, 2);
    txt(r.x + 64.0f, r.y + 24.0f, g.name, 13, {rc.r, rc.g, rc.b, al});
    std::string pw = power_fmt(g.kind, t);
    txt(r.x + 64.0f, r.y + 42.0f, pw.empty() ? "Press I to see your gear" : pw, 10, {UI_TEXT.r, UI_TEXT.g, UI_TEXT.b, al});
}
