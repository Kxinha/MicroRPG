// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later

#include "ui.h"
#include "ach_ui.h"
#include "render_util.h"

#include <algorithm>
#include <cstdio>
#include <string>

using namespace ui;

namespace {
const Color EMBER_COL{255, 158, 64, 255};
std::string embers_text(int n) { return "+" + std::to_string(n) + " Soul Ember" + (n > 1 ? "s" : ""); }
} // namespace

// port: achievements.gd draw, with the ACHIEVE keys of main.gd
bool draw_achievements_screen(const Achievements& ach, const Art& art, AchUI& st, int sw, int sh) {
    if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_A) || IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_BACKSPACE)) return false;
    float wheel = GetMouseWheelMove();
    if (wheel != 0.0f) st.scroll += wheel > 0 ? -46.0f : 46.0f;
    if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W) || IsKeyPressedRepeat(KEY_UP) || IsKeyPressedRepeat(KEY_W)) st.scroll -= 46.0f;
    if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S) || IsKeyPressedRepeat(KEY_DOWN) || IsKeyPressedRepeat(KEY_S)) st.scroll += 46.0f;
    if (IsKeyPressed(KEY_PAGE_UP)) st.scroll -= 400.0f;
    if (IsKeyPressed(KEY_PAGE_DOWN)) st.scroll += 400.0f;

    menu_back(art);
    float H = std::min(660.0f, (float)sh - 32.0f);
    Rectangle r{(float)sw * 0.5f - 360.0f, (float)sh * 0.5f - std::min(330.0f, (float)sh * 0.5f - 16.0f), 720.0f, H};
    char hdr[64];
    std::snprintf(hdr, sizeof hdr, "ACHIEVEMENTS   %zu / %d", ach.got.size(), ACH_N);
    panel(r, hdr, UI_GOLD);
    const float row = 46.0f;
    Rectangle view{r.x + 14.0f, r.y + 48.0f, r.width - 28.0f, r.height - 100.0f};
    st.scroll = std::clamp(st.scroll, 0.0f, std::max(0.0f, (float)ACH_N * row - view.height));
    for (int i = 0; i < ACH_N; i++) {
        const AchDef& a = ACH_LIST[i];
        float y = view.y + (float)i * row - st.scroll;
        if (y < view.y - 2 || y + row - 4 > view.y + view.height + 2) continue; // only whole rows
        bool has = ach.has(a.id);
        Rectangle b{view.x, y, view.width, row - 4.0f};
        grad(b, has ? gcol(0.22f, 0.17f, 0.07f) : gcol(0.09f, 0.085f, 0.10f), has ? gcol(0.10f, 0.08f, 0.04f) : gcol(0.05f, 0.05f, 0.06f));
        box(b, UI_NONE, has ? UI_GOLD : UI_LINE, 5, 1);
        draw_actor(art, "trophy", {b.x + 22.0f, b.y + b.height * 0.5f}, 30.0f, has ? WHITE : gcol(0.3f, 0.3f, 0.35f, 0.8f));
        t({b.x + 46.0f, b.y + 18.0f}, a.name, 14, has ? UI_GOLD : UI_TEXT);
        t({b.x + 46.0f, b.y + 35.0f}, a.desc, 11, UI_DIM);
        t({b.x, b.y + 18.0f}, has ? ach.got.at(a.id) : std::string(a.group), 11, has ? UI_GREEN : UI_DIM, b.width - 12.0f, 2);
        if (a.embers > 0) t({b.x, b.y + 35.0f}, embers_text(a.embers), 11, has ? UI_DIM : EMBER_COL, b.width - 12.0f, 2);
    }
    char ftr[96];
    std::snprintf(ftr, sizeof ftr, "%d Soul Embers in all, the hard ones pay. Mouse wheel or arrows scroll", ach_embers_total());
    t({r.x, r.y + r.height - 40.0f}, ftr, 11, UI_DIM, r.width, 1);
    return !btn_text({r.x + r.width * 0.5f - 90.0f, r.y + r.height - 34.0f, 180.0f, 28.0f}, "ESC", "Back", false, UI_RED);
}

void draw_achievement_toast(const Art& art, AchUI& st, float dt, int sw) {
    if (st.toast.idx < 0 || st.toast.idx >= ACH_N) return;
    st.toast.age += dt;
    if (st.toast.age > 5.0f) { st.toast.idx = -1; return; }
    const AchDef& a = ACH_LIST[st.toast.idx];
    float slide = std::clamp(st.toast.age * 4.0f, 0.0f, 1.0f) * std::clamp((5.0f - st.toast.age) * 3.0f, 0.0f, 1.0f);
    Rectangle r{(float)sw * 0.5f - 200.0f, 96.0f - (1.0f - slide) * 80.0f, 400.0f, 62.0f};
    grad(r, Color{51, 38, 13, (unsigned char)(245 * slide)}, Color{20, 15, 8, (unsigned char)(245 * slide)}); // port: draw_toast
    box(r, UI_NONE, alpha(UI_GOLD, slide), 8, 2);
    draw_actor(art, "trophy", {r.x + 32.0f, r.y + 31.0f}, 40.0f, ui::alpha(WHITE, slide));
    ui::t({r.x + 60.0f, r.y + 22.0f}, "ACHIEVEMENT UNLOCKED", 11, ui::alpha(UI_GOLD, slide));
    ui::title({r.x + 60.0f, r.y + 44.0f}, a.name, 17, ui::alpha(WHITE, slide));
    if (a.embers > 0) {
        char eb[32];
        std::snprintf(eb, sizeof eb, "+%d Soul Ember%s", a.embers, a.embers > 1 ? "s" : "");
        ui::t({r.x, r.y + 44.0f}, eb, 12, ui::alpha(Color{255, 158, 64, 255}, slide), r.width - 14.0f, 2);
    }
}
