// Floor curse / dark wish icon row under the objective box (port: hud_fx.gd).
#include "hud_fx.h"
#include "render_util.h"
#include "ui.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace {
constexpr float ICON_SZ = 28.0f;
constexpr float ICON_STEP = 32.0f;

std::string short_curse_name(const std::string& name) {
    for (const char* pre : {"Sigil of the ", "Sigil of "}) {
        std::string p(pre);
        if (name.rfind(p, 0) == 0) return name.substr(p.size());
    }
    return name;
}

struct CurseIconEntry {
    std::string glyph_kind;
    Color col;
    std::string badge;
    std::string title;
    std::vector<TipLine> lines;
    float pulse = 0.0f;
};

void draw_icon_box(Rectangle r, const CurseIconEntry& e, Hud& hud, bool in_menu) {
    const Color bg = gcol(0.05f, 0.04f, 0.07f, 0.92f);
    Vector2 c{r.x + r.width * 0.5f, r.y + r.height * 0.5f};
    if (e.pulse > 0.0f) {
        ui::glow(c, r.width * (0.75f + e.pulse * 0.2f), ui::alpha(e.col, 0.35f * e.pulse));
    }
    ui::box(r, bg, ui::darker(e.col, 0.15f), 5.0f, 2.0f);
    glyph(e.glyph_kind, c, r.width * 0.34f, ui::lighter(e.col, 0.15f));
    if (!e.badge.empty()) {
        ui::to({r.x, r.y + r.height + 9.0f}, e.badge, 10, WHITE, r.width, 1);
    }
    Rectangle hit{r.x - 1.0f, r.y - 1.0f, r.width + 2.0f, r.height + 2.0f};
    if (!in_menu && CheckCollisionPointRec(GetMousePosition(), hit)) {
        ui::box(hit, {0, 0, 0, 0}, WHITE, 5.0f, 1.0f);
        hud_tip(hud, {c.x, r.y + r.height + 6.0f}, e.title, e.lines, e.col, true);
    }
}
} // namespace

float draw_curse_icons(const World& w, Hud& hud, float x0, float y0, float max_w, bool in_menu) {
    std::vector<CurseIconEntry> list;
    const int until = (w.floor_num / 10) * 10 + 10;
    const int heat = w.curse_heat();
    const int gold_x = heat * 75;
    const int drop_x = heat * 60;
    const int trib_pieces = heat * 2;
    const int trib_gold = (300 + until * 90) * heat;
    const int embers = (heat >= 5) ? 2 : (heat >= 2 ? 1 : 0);

    // Regular Void and Red curses currently bound
    for (const std::string& k : w.curses) {
        CurseInfo ci = curse_info(k);
        if (!ci.known || ci.is_wish) continue;
        Color col = curse_col(k, ci.is_void);
        std::vector<TipLine> lines;
        lines.push_back({ci.desc, ui::UI_RED});
        if (k == "horde") lines.push_back({"Each monster pays a third", ui::UI_DIM});
        lines.push_back({"Until floor " + std::to_string(until), ui::UI_DIM});
        lines.push_back({"Your curses pay +" + std::to_string(gold_x) + "% gold and XP, +" + std::to_string(drop_x) + "% drops", ui::UI_GOLD});
        lines.push_back({"Tribute on floor " + std::to_string(until) + ": " + std::to_string(trib_pieces) + " boss pieces and " + short_num(trib_gold) + "G", ui::UI_GOLD});
        if (embers > 0) {
            lines.push_back({"Tribute bonus: +" + std::to_string(embers) + " Soul Ember" + (embers == 1 ? "" : "s"), ui::UI_VIOLET});
        }
        std::string title = std::string(ci.is_void ? "Void curse  " : "Curse  ") + short_curse_name(ci.name);
        float pulse = 0.5f + 0.5f * std::sin(w.time_s * 2.4f);
        list.push_back({curse_glyph(k), col, "", title, std::move(lines), pulse});
    }

    // Dark Wishes (Death Wish / Lifeless Void)
    for (const char* wk : {"deathwish", "lifeless"}) {
        std::string k(wk);
        bool on = w.curse_has(k);
        bool hell = (k == "deathwish");
        int cnt = hell ? w.hell_wish : w.void_wish;
        if (!on && cnt <= 0) continue;
        CurseInfo ci = curse_info(k);
        if (!ci.known) continue;
        Color col = curse_col(k, ci.is_void);
        std::vector<TipLine> lines;
        if (on) {
            lines.push_back({ci.desc, ui::UI_RED});
            lines.push_back({"Only spell buffs, yours or a friend's, still shield you from them", ui::UI_DIM});
            lines.push_back({"Until floor " + std::to_string(until), ui::UI_DIM});
        }
        if (cnt > 0) {
            lines.push_back({std::string(hell ? "Hell" : "The Void") + " comes +" + std::to_string(cnt * 10) + "% more often, taken " +
                             std::to_string(cnt) + (cnt == 1 ? " time" : " times"), ui::UI_GOLD});
            lines.push_back({"No gold, XP, drops or Tribute", ui::UI_DIM});
        }
        std::string title = "Dark wish  " + short_curse_name(ci.name) + (cnt > 1 ? " x" + std::to_string(cnt) : "");
        std::string badge = cnt > 0 ? (std::to_string(cnt * 10) + "%") : "";
        float pulse = on ? (0.5f + 0.5f * std::sin(w.time_s * 3.1f)) : 0.0f;
        list.push_back({curse_glyph(k), col, badge, title, std::move(lines), pulse});
    }

    if (list.empty()) return 0.0f;

    int per_row = std::max(1, (int)(max_w / ICON_STEP));
    int rows = ((int)list.size() + per_row - 1) / per_row;
    bool any_badged = false;
    for (const CurseIconEntry& e : list) {
        if (!e.badge.empty()) { any_badged = true; break; }
    }
    const float row_stride = ICON_SZ + (any_badged ? 14.0f : 6.0f);
    for (size_t i = 0; i < list.size(); i++) {
        int col_i = (int)i % per_row;
        int row_i = (int)i / per_row;
        Rectangle r{x0 + (float)col_i * ICON_STEP, y0 + (float)row_i * row_stride, ICON_SZ, ICON_SZ};
        draw_icon_box(r, list[i], hud, in_menu);
    }
    return (float)rows * row_stride - (any_badged ? 2.0f : 6.0f);
}
