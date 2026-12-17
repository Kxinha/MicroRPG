#include "ach_ui.h"

#include <algorithm>
#include <cstdio>
#include <string>

namespace {
const Color UI_BG{15, 14, 18, 245}, UI_CARD{24, 22, 28, 245}, UI_LINE{82, 69, 51, 255};
const Color UI_TEXT{242, 237, 224, 255}, UI_DIM{168, 158, 140, 255};
const Color UI_GOLD{255, 209, 82, 255}, UI_GREEN{102, 235, 140, 255}, UI_RED{255, 102, 107, 255};
const Color EMBER_COL{255, 158, 64, 255};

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

bool draw_achievements_screen(const Achievements& ach, const Art& art, AchUI& ui, int sw, int sh) {
    if (IsKeyPressed(KEY_ESCAPE)) return false;
    float wheel = GetMouseWheelMove();
    if (wheel != 0.0f) ui.scroll -= wheel * 46.0f;
    if (IsKeyDown(KEY_DOWN) || IsKeyDown(KEY_S)) ui.scroll += 360.0f * GetFrameTime();
    if (IsKeyDown(KEY_UP) || IsKeyDown(KEY_W)) ui.scroll -= 360.0f * GetFrameTime();
    if (IsKeyPressed(KEY_PAGE_DOWN)) ui.scroll += 230.0f;
    if (IsKeyPressed(KEY_PAGE_UP)) ui.scroll -= 230.0f;

    float W = 720.0f, H = std::min(660.0f, (float)sh - 32.0f);
    Rectangle r{(float)sw * 0.5f - W * 0.5f, (float)sh * 0.5f - H * 0.5f, W, H};
    box(r, UI_BG, UI_GOLD, 6, 2);

    char hdr[64];
    std::snprintf(hdr, sizeof hdr, "ACHIEVEMENTS   %zu / %d", ach.got.size(), ACH_N);
    txt(r.x + 18, r.y + 14, hdr, 20, UI_GOLD);

    float row = 46.0f;
    Rectangle view{r.x + 14.0f, r.y + 48.0f, W - 28.0f, H - 106.0f};
    float max_scroll = std::max(0.0f, (float)ACH_N * row - view.height);
    ui.scroll = std::clamp(ui.scroll, 0.0f, max_scroll);

    BeginScissorMode((int)view.x, (int)view.y, (int)view.width, (int)view.height);
    for (int i = 0; i < ACH_N; i++) {
        const AchDef& a = ACH_LIST[i];
        float y = view.y + (float)i * row - ui.scroll;
        if (y + row < view.y || y > view.y + view.height) continue;
        bool has = ach.has(a.id);
        Rectangle b{view.x, y, view.width, row - 4.0f};
        Color bg = has ? Color{46, 36, 16, 245} : UI_CARD;
        box(b, bg, has ? UI_GOLD : UI_LINE, 5, 1);
        draw_actor(art, "trophy", {b.x + 22.0f, b.y + b.height * 0.5f}, 28.0f, has ? WHITE : Color{80, 80, 92, 200});
        txt(b.x + 44.0f, b.y + 6.0f, a.name, 14, has ? UI_GOLD : UI_TEXT);
        txt(b.x + 44.0f, b.y + 23.0f, a.desc, 11, UI_DIM);
        std::string right = has ? ach.got.at(a.id) : std::string(a.group);
        txt(b.x, b.y + 6.0f, right, 11, has ? UI_GREEN : UI_DIM, b.width - 12.0f, 2);
        if (a.embers > 0) {
            char eb[32];
            std::snprintf(eb, sizeof eb, "+%d Soul Ember%s", a.embers, a.embers > 1 ? "s" : "");
            txt(b.x, b.y + 23.0f, eb, 11, has ? UI_DIM : EMBER_COL, b.width - 12.0f, 2);
        }
    }
    EndScissorMode();

    char ftr[96];
    std::snprintf(ftr, sizeof ftr, "%d Soul Embers in all, the hard ones pay. Mouse wheel or arrows scroll", ach_embers_total());
    txt(r.x, r.y + H - 50.0f, ftr, 11, UI_DIM, W, 1);

    Rectangle back{r.x + W * 0.5f - 90.0f, r.y + H - 34.0f, 180.0f, 26.0f};
    box(back, hovered(back) ? Color{60, 26, 26, 245} : UI_CARD, UI_RED, 5, 1.5f);
    txt(back.x, back.y + 6.0f, "ESC   Back", 13, UI_RED, back.width, 1);
    if (clicked(back)) return false;
    return true;
}

void draw_achievement_toast(const Art& art, AchUI& ui, float dt, int sw) {
    if (ui.toast.idx < 0 || ui.toast.idx >= ACH_N) return;
    ui.toast.age += dt;
    if (ui.toast.age > 5.0f) { ui.toast.idx = -1; return; }
    const AchDef& a = ACH_LIST[ui.toast.idx];
    float slide = std::clamp(ui.toast.age * 4.0f, 0.0f, 1.0f) * std::clamp((5.0f - ui.toast.age) * 3.0f, 0.0f, 1.0f);
    unsigned char al = (unsigned char)(245.0f * slide);
    Rectangle r{(float)sw * 0.5f - 200.0f, 96.0f - (1.0f - slide) * 80.0f, 400.0f, 62.0f};
    box(r, {36, 28, 12, al}, {UI_GOLD.r, UI_GOLD.g, UI_GOLD.b, al}, 8, 2);
    draw_actor(art, "trophy", {r.x + 32.0f, r.y + 31.0f}, 38.0f, {255, 255, 255, al});
    txt(r.x + 60.0f, r.y + 10.0f, "ACHIEVEMENT UNLOCKED", 11, {UI_GOLD.r, UI_GOLD.g, UI_GOLD.b, al});
    txt(r.x + 60.0f, r.y + 28.0f, a.name, 17, {255, 255, 255, al});
    if (a.embers > 0) {
        char eb[32];
        std::snprintf(eb, sizeof eb, "+%d Soul Ember%s", a.embers, a.embers > 1 ? "s" : "");
        txt(r.x, r.y + 32.0f, eb, 12, {255, 158, 64, al}, r.width - 14.0f, 2);
    }
}
