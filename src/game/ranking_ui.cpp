#include "ranking_ui.h"
#include "menus.h"

#include <algorithm>
#include <cstdio>
#include <string>

namespace {
const Color UI_BG{15, 14, 18, 245}, UI_CARD{26, 24, 32, 245}, UI_LINE{82, 69, 51, 255};
const Color UI_TEXT{242, 237, 224, 255}, UI_DIM{168, 158, 140, 255};
const Color UI_GOLD{255, 209, 82, 255}, UI_GREEN{102, 235, 140, 255}, UI_RED{255, 102, 107, 255};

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
} // namespace

bool draw_ranking_screen(const Ranking& rk, int sw, int sh) {
    if (IsKeyPressed(KEY_ESCAPE)) return false;

    constexpr float W = 740.0f, H = 540.0f;
    Rectangle r{(float)sw * 0.5f - W * 0.5f, (float)sh * 0.5f - H * 0.5f, W, H};
    box(r, UI_BG, UI_GOLD, 6, 2);
    txt(r.x + 18, r.y + 14, "RANKING   TOP 10 RUNS", 20, UI_GOLD);

    float x = r.x + 20.0f, y = r.y + 52.0f, wd = W - 40.0f;
    txt(x + 8,   y, "#",      11, UI_DIM);
    txt(x + 42,  y, "CLASS",  11, UI_DIM);
    txt(x + 170, y, "MODE",   11, UI_DIM);
    txt(x + 260, y, "DEPTH",  11, UI_DIM);
    txt(x + 370, y, "LEVEL",  11, UI_DIM);
    txt(x + 445, y, "KILLS",  11, UI_DIM);
    txt(x + 530, y, "BOSSES", 11, UI_DIM);
    txt(x + 610, y, "DATE",   11, UI_DIM);

    if (rk.top.empty()) {
        txt(r.x, r.y + 220.0f, "No runs recorded yet. Descend into the dungeon!", 15, UI_DIM, W, 1);
    } else {
        for (size_t i = 0; i < rk.top.size(); i++) {
            const RankEntry& e = rk.top[i];
            Rectangle b{x, y + 18.0f + (float)i * 40.0f, wd, 36.0f};
            Color border = (i == 0) ? UI_GOLD : UI_LINE;
            box(b, UI_CARD, border, 5, i == 0 ? 1.5f : 1.0f);
            char num[32], flb[32], lvb[16], klb[16], bsb[16];
            std::snprintf(num, sizeof num, "#%zu", i + 1);
            if (e.asc > 0) std::snprintf(flb, sizeof flb, "A%d F%d", e.asc, e.floor);
            else std::snprintf(flb, sizeof flb, "Floor %d%s", e.floor, e.won ? " *" : "");
            std::snprintf(lvb, sizeof lvb, "LV %d", e.lv);
            std::snprintf(klb, sizeof klb, "%d", e.kills);
            std::snprintf(bsb, sizeof bsb, "%d", e.bosses);

            txt(b.x + 8,   b.y + 10, num, 14, i == 0 ? UI_GOLD : UI_TEXT);
            txt(b.x + 42,  b.y + 10, e.cls, 14, class_color(e.cls));
            txt(b.x + 170, b.y + 11, e.mode, 12, e.won ? UI_GREEN : UI_DIM);
            txt(b.x + 260, b.y + 10, flb, 14, UI_GOLD);
            txt(b.x + 370, b.y + 11, lvb, 12, UI_TEXT);
            txt(b.x + 445, b.y + 11, klb, 12, UI_TEXT);
            txt(b.x + 530, b.y + 11, bsb, 12, UI_TEXT);
            txt(b.x + 610, b.y + 11, e.date, 11, UI_DIM);
        }
    }

    Rectangle back{r.x + W * 0.5f - 90.0f, r.y + H - 40.0f, 180.0f, 28.0f};
    box(back, hovered(back) ? Color{60, 26, 26, 245} : UI_CARD, UI_RED, 5, 1.5f);
    txt(back.x, back.y + 7.0f, "ESC   Back", 13, UI_RED, back.width, 1);
    if (clicked(back)) return false;
    return true;
}
