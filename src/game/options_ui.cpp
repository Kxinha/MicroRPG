#include "options_ui.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {
const Color UI_BG{15, 14, 18, 245}, UI_CARD{28, 26, 33, 245}, UI_HOVER{51, 41, 31, 250}, UI_LINE{82, 69, 51, 255};
const Color UI_TEXT{242, 237, 224, 255}, UI_DIM{173, 163, 145, 255}, UI_BLUE{102, 199, 255, 255};
const Color UI_GOLD{255, 209, 82, 255}, UI_GREEN{102, 235, 140, 255}, UI_RED{255, 102, 107, 255};

void text(const std::string& t, float x, float y, int size, Color c) { DrawText(t.c_str(), (int)x, (int)y, size, c); }
void text_in(const std::string& t, float x, float y, float w, int size, Color c, int align) {
    int tw = MeasureText(t.c_str(), size);
    float tx = align == 1 ? x + (w - tw) / 2 : align == 2 ? x + w - tw : x;
    DrawText(t.c_str(), (int)tx, (int)y, size, c);
}
void panel(Rectangle r, const std::string& title, Color col) {
    DrawRectangleRec(r, UI_BG);
    DrawRectangleLinesEx(r, 2, col);
    text_in(title, r.x, r.y + 14, r.width, 22, col, 1);
}
float key_cap(float x, float y, const std::string& k) {
    float w = std::max(26.0f, (float)MeasureText(k.c_str(), 14) + 12);
    Rectangle r{x, y - 13, w, 24};
    DrawRectangleRec(r, Color{40, 36, 44, 255});
    DrawRectangleLinesEx(r, 1, UI_LINE);
    text_in(k, r.x, r.y + 5, r.width, 14, UI_TEXT, 1);
    return w;
}
bool hovered(Rectangle r) { return CheckCollisionPointRec(GetMousePosition(), r); }
bool clicked(Rectangle r) { return hovered(r) && IsMouseButtonReleased(MOUSE_BUTTON_LEFT); }

std::string vol_name(int v) { return v <= 0 ? "OFF" : std::to_string(v) + "%"; }

// port: main.gd _vol_row (interactive bar inside a button, drag or mouse wheel 5% a step)
void vol_row(Rectangle br, int& vol, int id, OptionsUI& ui, bool& changed) {
    Rectangle track{br.x + br.width - 178, br.y + br.height * 0.5f - 4, 118, 8};
    Rectangle hit{track.x - 8, track.y - 10, track.width + 16, track.height + 20};
    Vector2 mp = GetMousePosition();
    bool over = CheckCollisionPointRec(mp, hit);

    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && over) ui.vol_drag = id;
    if (ui.vol_drag == id) {
        if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
            int nv = (int)std::lround(std::clamp((mp.x - track.x) / track.width, 0.0f, 1.0f) * 100.0f);
            if (nv != vol) { vol = nv; changed = true; }
        } else {
            ui.vol_drag = 0;
            changed = true;
        }
    } else if (over) {
        float wheel = GetMouseWheelMove();
        if (wheel != 0) {
            int nv = std::clamp(vol + (wheel > 0 ? 5 : -5), 0, 100);
            if (nv != vol) { vol = nv; changed = true; }
        }
    }

    float k = (float)std::clamp(vol, 0, 100) / 100.0f;
    DrawRectangleRec(track, Color{16, 15, 22, 255});
    DrawRectangleLinesEx(track, 1, UI_LINE);
    if (k > 0) DrawRectangleRec({track.x + 1, track.y + 1, (track.width - 2) * k, track.height - 2}, UI_BLUE);
    float kx = track.x + track.width * k;
    DrawCircleV({kx, track.y + track.height * 0.5f}, (ui.vol_drag == id || over) ? 7.0f : 5.5f, UI_GOLD);
    text_in(vol_name(vol), track.x + track.width + 6, br.y + br.height * 0.5f - 6, 46, 12, vol > 0 ? UI_TEXT : UI_DIM, 2);
}

bool opt_button(Rectangle r, const std::string& key, const std::string& label, bool sel, Color col, const std::string& sub, bool allow_click) {
    bool hov = hovered(r) || sel;
    DrawRectangleRec(r, hov ? UI_HOVER : UI_CARD);
    DrawRectangleLinesEx(r, hov ? 2.0f : 1.0f, hov ? col : UI_LINE);
    float my = r.y + r.height * 0.5f;
    float kw = key_cap(r.x + 10, my, key);
    text(label, r.x + std::max(50.0f, kw + 20.0f), my - 9, 18, col);
    if (!sub.empty()) text_in(sub, r.x, my - 6, r.width - 12, 12, UI_DIM, 2);
    return allow_click && clicked(r);
}
} // namespace

// port: main.gd _draw_options
int draw_options(Settings& s, OptionsUI& ui, int sw, int sh, bool& changed) {
    int hit = OPT_NONE;
    Rectangle r{(float)sw * 0.5f - 210, (float)sh * 0.5f - 224, 420, 448};
    panel(r, "OPTIONS", UI_GOLD);
    const char* labels[OPT_N] = {"VSync", "Graphics", "Controls", "Music", "Sounds", "Window", "Back"};
    std::string subs[OPT_N] = {
        s.vsync ? "ON" : "OFF",
        s.gfx_name(),
        "change every key",
        "",
        "",
        s.fullscreen ? "FULL SCREEN" : "WINDOW",
        ""
    };
    for (int i = 0; i < OPT_N; i++) {
        Rectangle br{r.x + 30, r.y + 56 + (float)i * 48 + (i == OPT_BACK ? 12.0f : 0.0f), 360, 40};
        if (hovered(br)) ui.sel = i;
        bool is_vol = (i == OPT_MUSIC || i == OPT_SOUND);
        std::string k = (i == OPT_BACK) ? "ESC" : std::to_string(i + 1);
        Color col = (i == OPT_BACK) ? UI_RED : UI_BLUE;
        // clicking on the left part of a volume row cycles it; dragging the slider handles the bar
        Rectangle track_hit{br.x + br.width - 186, br.y, 186, br.height};
        bool allow = !is_vol || !CheckCollisionPointRec(GetMousePosition(), track_hit);
        if (opt_button(br, k, labels[i], ui.sel == i, col, subs[i], allow && ui.vol_drag == 0)) hit = i;
        if (i == OPT_MUSIC) vol_row(br, s.music_vol, 1, ui, changed);
        if (i == OPT_SOUND) vol_row(br, s.sound_vol, 2, ui, changed);
    }
    text_in("Drag bars or wheel over them (5%)   |   F11 full screen", r.x, r.y + r.height - 22, r.width, 11, UI_DIM, 1);
    return hit;
}

// port: controls.gd draw + key
bool draw_controls(Settings& s, ControlsUI& ui, int sw, int sh, bool& changed) {
    // handle waiting key capture first
    if (ui.waiting) {
        int k = GetKeyPressed();
        if (k != KEY_NULL) {
            ui.waiting = false;
            if (k == KEY_ESCAPE) ui.note.clear();
            else {
                ui.note = s.bind((ActId)ui.sel, k);
                changed = true;
            }
        }
    } else {
        int half = (ACT_N + 1) / 2;
        if (IsKeyPressed(KEY_ESCAPE)) { ui.note.clear(); return false; }
        if (IsKeyPressed(KEY_UP)) ui.sel = (ui.sel - 1 + ACT_N) % ACT_N;
        if (IsKeyPressed(KEY_DOWN)) ui.sel = (ui.sel + 1) % ACT_N;
        if (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_RIGHT)) ui.sel = (ui.sel + half) % ACT_N;
        if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) { ui.waiting = true; ui.note.clear(); }
        if (IsKeyPressed(KEY_BACKSPACE)) { s.reset_keys(); changed = true; ui.note = "Default keys back"; }
    }

    Rectangle r{(float)sw * 0.5f - 330, (float)sh * 0.5f - 250, 660, 500};
    panel(r, "CONTROLS", UI_GOLD);
    int half = (ACT_N + 1) / 2;
    float step = 33.0f;
    for (int i = 0; i < ACT_N; i++) {
        Rectangle b{r.x + 18 + (float)(i / half) * 316.0f, r.y + 50 + (float)(i % half) * step, 308, step - 4.0f};
        bool on = (i == ui.sel && ui.waiting);
        bool hov = hovered(b) || i == ui.sel;
        DrawRectangleRec(b, hov ? UI_HOVER : UI_CARD);
        DrawRectangleLinesEx(b, hov ? 2.0f : 1.0f, hov ? UI_GOLD : UI_LINE);
        if (clicked(b)) { ui.sel = i; ui.waiting = true; ui.note.clear(); }
        text(ACTIONS[i].label, b.x + 12, b.y + 7, 14, UI_TEXT);
        std::string kt = on ? "press a key" : s.key_name((ActId)i);
        float kw = std::max(46.0f, (float)MeasureText(kt.c_str(), 12) + 16.0f);
        Rectangle kr{b.x + b.width - kw - 8, b.y + (b.height - 21.0f) * 0.5f, kw, 21};
        DrawRectangleRec(kr, on ? Color{90, 56, 10, 255} : Color{18, 15, 18, 255});
        DrawRectangleLinesEx(kr, 1, (on || i == ui.sel) ? UI_GOLD : Color{128, 102, 56, 255});
        text_in(kt, kr.x, kr.y + 4, kw, 12, on ? WHITE : UI_GOLD, 1);
    }

    float y = r.y + 50 + (float)half * step + 10;
    std::string msg = ui.note.empty() ? "Left click attacks and right click casts the class skill too" : ui.note;
    text_in(msg, r.x, y, r.width, 12, ui.note.empty() ? UI_DIM : UI_GREEN, 1);

    Rectangle def_r{r.x + 18, r.y + r.height - 68, 308, 36};
    Rectangle back_r{r.x + 334, r.y + r.height - 68, 308, 36};
    if (opt_button(def_r, "BKSP", "Default keys", false, UI_GOLD, "", true)) {
        s.reset_keys(); changed = true; ui.waiting = false; ui.note = "Default keys back";
    }
    if (opt_button(back_r, "ESC", "Back", false, UI_RED, "", true)) {
        ui.waiting = false; ui.note.clear(); return false;
    }
    text_in("Click a row or Enter, then press the new key. ESC cancels", r.x, r.y + r.height - 20, r.width, 11, UI_DIM, 1);
    return true;
}
