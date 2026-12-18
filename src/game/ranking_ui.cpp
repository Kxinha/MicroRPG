// port: main.gd _draw_rank, _draw_rank_local, _draw_rank_online and the RANK keys
#include "ranking_ui.h"

#include <algorithm>
#include <string>
#include "../core/daily.h"
#include "menus.h"
#include "render_util.h"
#include "ui.h"

using namespace ui;

namespace {
const Color DAILY_COL{255, 82, 97, 255}; // Color(1.0, 0.32, 0.38)

void local_page(const Ranking& rk, Rectangle r) {
    float x = r.x + 34, y = r.y + 106;
    const float xs[8] = {8, 44, 140, 240, 320, 376, 440, 510};
    const char* heads[8] = {"", "NAME", "CLASS", "FLOOR", "LV", "KILLS", "BOSSES", "DATE"};
    for (int c = 0; c < 8; c++) t({x + xs[c], y}, heads[c], 11, UI_DIM);
    if (rk.top.empty()) t({r.x, y + 120}, "No runs yet. Go down and come back with a story.", 14, UI_DIM, r.width, 1);
    for (size_t i = 0; i < rk.top.size(); i++) {
        const RankEntry& e = rk.top[i];
        float by = y + 10 + (float)i * 34;
        box({x, by, 612, 30}, UI_CARD, i == 0 ? UI_GOLD : UI_LINE, 5);
        std::string cols[8] = {std::to_string(i + 1), e.name.substr(0, 11), e.cls,
                               (e.asc > 0 ? "A" + std::to_string(e.asc) + " " : "") + std::to_string(e.floor),
                               std::to_string(e.lv), std::to_string(e.kills), std::to_string(e.bosses), e.date};
        for (int c = 0; c < 8; c++)
            t({x + xs[c], by + 20}, cols[c], 13, (i == 0 || c == 3) ? UI_GOLD : (c == 2 ? class_color(cols[2]) : UI_TEXT));
    }
    t({r.x, r.y + r.height - 14}, "Each ascension is worth 100 floors   |   1 2 3 or Tab switch   |   ESC back", 12, UI_DIM, r.width, 1);
}

// TEMP: 7.0 has no HTTP client yet, so the online boards say what Godot says when its URL is empty
void online_page(int tab, const std::string& user, Rectangle r) {
    float y = r.y + 106;
    std::string foot = "Shown as " + (user.empty() ? std::string("?") : user) + " on this PC   |   1 2 3 or Tab switch   |   ESC back";
    if (tab == 2) foot = "Board of " + daily_utc_date() + " UTC, only the first run of the day counts   |   ESC back";
    t({r.x, r.y + r.height - 14}, foot, 12, UI_DIM, r.width, 1);
    t({r.x, y + 150}, "The online ranking is not set up in this build", 15, UI_DIM, r.width, 1);
}
} // namespace

bool draw_ranking_screen(const Ranking& rk, const Art& art, RankUI& st, const std::string& user, int sw, int sh) {
    if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_R)) return false;
    if (IsKeyPressed(KEY_ONE)) st.tab = 0;
    if (IsKeyPressed(KEY_TWO)) st.tab = 1;
    if (IsKeyPressed(KEY_THREE)) st.tab = 2;
    if (IsKeyPressed(KEY_TAB) || IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D)) st.tab = (st.tab + 1) % 3;
    if (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A)) st.tab = (st.tab + 2) % 3;

    menu_back(art);
    Rectangle r{(float)sw * 0.5f - 340, (float)sh * 0.5f - 270, 680, 540};
    panel(r, "RANKING", UI_GOLD);
    const char* tabs[3] = {"This PC", "Online deepest", "Today's Daily"};
    int pick = -1;
    for (int i = 0; i < 3; i++) {
        Rectangle tb{r.x + 24 + (float)i * 212, r.y + 50, 204, 32};
        if (btn_text(tb, std::to_string(i + 1), tabs[i], i == st.tab, i == 2 ? DAILY_COL : (i == 0 ? UI_GOLD : UI_BLUE))) pick = i;
    }
    if (st.tab == 0) local_page(rk, r);
    else online_page(st.tab, user, r);
    if (pick >= 0) st.tab = pick;
    return true;
}
