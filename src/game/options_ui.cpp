// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later

#include "options_ui.h"

#include <algorithm>
#include <cmath>
#include "ui.h"

using namespace ui;

// port: main.gd _draw_options
int draw_options(const Art& art, Settings& s, OptionsUI& oui, int sw, int sh, bool& changed, bool in_game) {
    int hit = OPT_NONE;
    if (!in_game) menu_back(art);
    Rectangle r{(float)sw * 0.5f - 210, (float)sh * 0.5f - 248, 420, 496};
    panel(r, "OPTIONS", in_game ? UI_GOLD : UI_BLUE, in_game ? 0.6f : 0.0f);
    const char* labels[OPT_N] = {"VSync", "Graphics", "Controls", "Music", "Sounds", "Window", "FPS & Ping", "Back"};
    const std::string subs[OPT_N] = {s.vsync ? "ON" : "OFF", s.gfx_name(), "change every key", "", "", s.fullscreen ? "FULL SCREEN" : "WINDOW", s.show_fps ? "ON" : "OFF", ""};
    for (int i = 0; i < OPT_N; i++) {
        Rectangle br{r.x + 30, r.y + 56 + (float)i * 48 + (i == OPT_BACK ? 12.0f : 0.0f), 360, 40};
        if (hovered(br)) oui.sel = i;
        bool vol = i == OPT_MUSIC || i == OPT_SOUND;
        Rectangle bar_hit{br.x + br.width * 0.38f - 8, br.y, br.width * 0.44f + 16, br.height};
        bool on_bar = vol && hovered(bar_hit);
        std::string k = i == OPT_BACK ? "ESC" : std::to_string(i + 1);
        if (btn_text(br, k, labels[i], oui.sel == i, i == OPT_BACK ? UI_RED : UI_BLUE, vol ? "" : subs[i]) && !on_bar && oui.vol_drag == 0) hit = i;
        if (i == OPT_MUSIC) vol_row(br, s.music_vol, 1, oui.vol_drag, changed);
        if (i == OPT_SOUND) vol_row(br, s.sound_vol, 2, oui.vol_drag, changed);
    }
    t({r.x + 12, r.y + r.height - 16}, "Drag bars or scroll wheel (5% step)   |   F11 full screen", 11, UI_DIM, 396, 1);
    return hit;
}

// port: controls.gd draw + key
bool draw_controls(const Art& art, Settings& s, ControlsUI& cui, int sw, int sh, bool& changed, bool in_game) {
    if (cui.waiting) { // the next key or mouse button pressed takes the action
        int k = GetKeyPressed();
        if (k == KEY_NULL) {
            static const int MODS[] = {KEY_LEFT_SHIFT, KEY_RIGHT_SHIFT, KEY_LEFT_CONTROL, KEY_RIGHT_CONTROL,
                                       KEY_LEFT_ALT, KEY_RIGHT_ALT, KEY_TAB, KEY_CAPS_LOCK, KEY_SPACE};
            for (int mk : MODS) if (IsKeyPressed(mk)) { k = mk; break; }
        }
        if (k == KEY_NULL) {
            static const int MBTNS[] = {MOUSE_BUTTON_RIGHT, MOUSE_BUTTON_MIDDLE, MOUSE_BUTTON_SIDE, MOUSE_BUTTON_EXTRA};
            for (int mb : MBTNS) if (IsMouseButtonPressed(mb)) { k = BIND_MOUSE_BASE + mb; break; }
        }
        if (k != KEY_NULL) {
            cui.waiting = false;
            if (k == KEY_ESCAPE) cui.note.clear();
            else if (cui.sel == ACT_DASH && k == KEY_BACKSPACE) { cui.note = s.bind(ACT_DASH, KEY_NULL); changed = true; }
            else { cui.note = s.bind((ActId)cui.sel, k); changed = true; }
        }
    } else {
        int half = (ACT_N + 1) / 2;
        if (IsKeyPressed(KEY_ESCAPE)) { cui.note.clear(); return false; }
        if (IsKeyPressed(KEY_UP)) cui.sel = (cui.sel - 1 + ACT_N) % ACT_N;
        if (IsKeyPressed(KEY_DOWN)) cui.sel = (cui.sel + 1) % ACT_N;
        if (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_RIGHT)) {
            int col = cui.sel / half, row = cui.sel % half;
            cui.sel = std::min(ACT_N - 1, (1 - col) * half + row);
        }
        if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) { cui.waiting = true; cui.note.clear(); }
        if (IsKeyPressed(KEY_BACKSPACE)) { s.reset_keys(); changed = true; cui.note = "Default keys back"; }
    }
    if (!in_game) menu_back(art);
    float bh = std::min(536.0f, (float)sh - 20.0f);
    Rectangle r{(float)sw * 0.5f - 330, (float)sh * 0.5f - bh * 0.5f, 660, bh};
    panel(r, "CONTROLS", in_game ? UI_GOLD : UI_BLUE, in_game ? 0.6f : 0.0f);
    int half = (ACT_N + 1) / 2;
    float step = std::min(31.0f, (bh - 134.0f) / (float)std::max(1, half));
    for (int i = 0; i < ACT_N; i++) {
        Rectangle b{r.x + 18 + (float)(i / half) * 316, r.y + 48 + (float)(i % half) * step, 308, step - 3};
        bool on = i == cui.sel && cui.waiting;
        btn(b, i == cui.sel, UI_GOLD);
        if (clicked(b)) { cui.sel = i; cui.waiting = true; cui.note.clear(); }
        t({b.x + 12, b.y + 20}, ACTIONS[i].label, 13, UI_TEXT);
        std::string kt = on ? "press key/btn" : s.key_name((ActId)i);
        float kw = std::max(46.0f, 16.0f + tw(kt, 11));
        Rectangle kr{b.x + b.width - kw - 8, b.y + (b.height - 21) * 0.5f, kw, 21};
        box(kr, on ? Color{89, 56, 10, 255} : Color{18, 15, 18, 255}, on || i == cui.sel ? UI_GOLD : Color{128, 102, 56, 255}, 4);
        t({kr.x, kr.y + 15}, kt, 11, on ? WHITE : UI_GOLD, kw, 1);
    }
    float y = r.y + 48 + (float)half * step + 6;
    t({r.x, y + 14}, cui.note.empty() ? "Double-tap move (WW/AA/SS/DD) always dashes. Run is its own key" : cui.note, 12, cui.note.empty() ? UI_DIM : UI_GREEN, r.width, 1);
    if (btn_text({r.x + 18, r.y + r.height - 60, 308, 36}, "BKSP", "Default keys", false, UI_GOLD)) {
        s.reset_keys(); changed = true; cui.waiting = false; cui.note = "Default keys back";
    }
    if (btn_text({r.x + 334, r.y + r.height - 60, 308, 36}, "ESC", "Back", false, UI_RED)) { cui.waiting = false; cui.note.clear(); return false; }
    t({r.x, r.y + r.height - 10}, "Click a row or Enter, then press a key or mouse button. ESC cancels", 11, UI_DIM, r.width, 1);
    return true;
}
