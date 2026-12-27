// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// port: main.gd _draw_rank, _draw_rank_local, _draw_rank_online and the RANK keys
#include "ranking_ui.h"

#include <algorithm>
#include <cstdio>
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

std::string clock_text(int t) { // port: main.gd _clock
    char buf[32];
    if (t >= 3600) std::snprintf(buf, sizeof buf, "%d:%02d:%02d", t / 3600, (t / 60) % 60, t % 60);
    else std::snprintf(buf, sizeof buf, "%d:%02d", t / 60, t % 60);
    return buf;
}

// port: main.gd _draw_rank_online
void online_page(int tab, const std::string& user, const OnlineRank& online, Rectangle r) {
    const std::string board = online_board(tab, daily_utc_date());
    float x = r.x + 34, y = r.y + 106;
    std::string foot = "Shown as " + (user.empty() ? std::string("?") : user) + " on this PC   |   1 2 3 or Tab switch   |   ESC back";
    if (tab == 2) foot = "Board of " + daily_utc_date() + " UTC, only the first run of the day counts   |   ESC back";
    t({r.x, r.y + r.height - 14}, foot, 12, UI_DIM, r.width, 1);
    auto it = online.boards.find(board);
    if (it == online.boards.end()) {
        std::string msg = online.loading == board ? "Asking the server..." : (!online.error.empty() ? online.error : "Nothing yet");
        t({r.x, y + 150}, msg, 15, UI_DIM, r.width, 1);
        return;
    }
    const OnlineBoard& d = it->second;
    const float xs[7] = {8, 50, 190, 330, 430, 500, 556};
    const char* heads[7] = {"", "PLAYER", "HERO", "CLASS", "FLOOR", "LV", tab == 2 ? "TIME" : "DEPTH"};
    for (int c = 0; c < 7; c++) t({x + xs[c], y}, heads[c], 11, UI_DIM);
    if (d.top.empty()) t({r.x, y + 150}, tab == 1 ? "No runs yet" : "No runs today yet", 15, UI_GOLD, r.width, 1);
    for (size_t i = 0; i < d.top.size() && i < 11; i++) {
        const OnlineRow& e = d.top[i];
        float by = y + 10 + (float)i * 32;
        bool me = (int)i + 1 == d.me;
        box({x, by, 612, 28}, UI_CARD, i == 0 ? UI_GOLD : (me ? UI_GREEN : UI_LINE), 5);
        std::string cols[7] = {std::to_string(i + 1), e.user.substr(0, 16), e.name.substr(0, 14), e.cls, std::to_string(e.floor),
                               std::to_string(e.lv), tab == 2 ? clock_text(e.t) : std::to_string(e.score)};
        for (int c = 0; c < 7; c++)
            t({x + xs[c], by + 19}, cols[c], 13, (i == 0 || c == 4) ? UI_GOLD : (c == 3 ? class_color(cols[3]) : UI_TEXT));
    }
    std::string line = d.me > 0 ? "You are number " + std::to_string(d.me) + " of " + std::to_string(d.players)
                                : std::to_string(d.players) + " players on this board";
    t({r.x, r.y + r.height - 40}, line, 13, d.me > 0 ? UI_GREEN : UI_DIM, r.width, 1);
}
} // namespace

bool draw_ranking_screen(const Ranking& rk, const Art& art, RankUI& st, const std::string& user, const OnlineRank& online, int sw, int sh) {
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
    else online_page(st.tab, user, online, r);
    if (pick >= 0) st.tab = pick;
    return true;
}
