// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later

#include "settings.h"

#include <filesystem>
#include <algorithm>
#include <cstdio>
#include <fstream>
#include <sstream>
#include "../core/json.h"
#include "../core/updater.h"

// port: controls.gd ACTIONS (the actions that exist in the C++ port so far)
const ActionDef ACTIONS[ACT_N] = {
    {"up", "Move up", KEY_W},
    {"down", "Move down", KEY_S},
    {"left", "Move left", KEY_A},
    {"right", "Move right", KEY_D},
    {"attack", "Attack", KEY_SPACE},
    {"skill", "Class skill", KEY_E},
    {"dash", "Dash (2x move + key)", KEY_NULL},
    {"run", "Run (hold)", KEY_LEFT_SHIFT},
    {"potion", "Potion", KEY_Q},
    {"ult", "Ultimate", KEY_F},
    {"spell1", "Spell 1", KEY_ONE},
    {"spell2", "Spell 2", KEY_TWO},
    {"spell3", "Spell 3", KEY_THREE},
    {"spell4", "Spell 4", KEY_FOUR},
    {"spell5", "Spell 5", KEY_FIVE},
    {"door", "Open door", KEY_R},
    {"inventory", "Inventory", KEY_I},
    {"skills", "Abilities", KEY_T},
    {"map", "Map", KEY_M},
    {"info", "Stats & party (hold)", KEY_TAB},
    {"help", "Help", KEY_H},
    {"call1", "Shout Follow me", KEY_F5},
    {"call2", "Shout Need Heal", KEY_F6},
    {"call3", "Shout Boss here", KEY_F7},
    {"ping", "Ping the map (or middle mouse)", KEY_G},
};

namespace {
int norm_key(int k) {
    if (k == KEY_RIGHT_SHIFT) return KEY_LEFT_SHIFT;
    if (k == KEY_RIGHT_CONTROL) return KEY_LEFT_CONTROL;
    if (k == KEY_RIGHT_ALT) return KEY_LEFT_ALT;
    return k;
}
int pair_key(int k) {
    if (k == KEY_LEFT_SHIFT) return KEY_RIGHT_SHIFT;
    if (k == KEY_LEFT_CONTROL) return KEY_RIGHT_CONTROL;
    if (k == KEY_LEFT_ALT) return KEY_RIGHT_ALT;
    return KEY_NULL;
}
} // namespace

bool is_mouse_bind(int k) {
    return k == BIND_MOUSE_RIGHT || k == BIND_MOUSE_MIDDLE || k == BIND_MOUSE_SIDE || k == BIND_MOUSE_EXTRA;
}

bool is_fixed_key(int k) { // port: controls.gd FIXED
    return k == KEY_ESCAPE || k == KEY_ENTER || k == KEY_KP_ENTER || k == KEY_NULL;
}

// port: controls.gd key_text
std::string key_text(int k) {
    k = norm_key(k);
    switch (k) {
        case BIND_MOUSE_RIGHT: return "RMB";
        case BIND_MOUSE_MIDDLE: return "MMB";
        case BIND_MOUSE_SIDE: return "MB4";
        case BIND_MOUSE_EXTRA: return "MB5";
        case KEY_NULL: return "-";
        case KEY_SPACE: return "SPACE";
        case KEY_LEFT_SHIFT: return "SHIFT";
        case KEY_LEFT_CONTROL: return "CTRL";
        case KEY_LEFT_ALT: return "ALT";
        case KEY_TAB: return "TAB";
        case KEY_BACKSPACE: return "BKSP";
        case KEY_CAPS_LOCK: return "CAPS";
        case KEY_UP: return "UP";
        case KEY_DOWN: return "DOWN";
        case KEY_LEFT: return "LEFT";
        case KEY_RIGHT: return "RIGHT";
        case KEY_GRAVE: return "`";
        case KEY_MINUS: return "-";
        case KEY_EQUAL: return "=";
        case KEY_LEFT_BRACKET: return "[";
        case KEY_RIGHT_BRACKET: return "]";
        case KEY_BACKSLASH: return "\\";
        case KEY_SEMICOLON: return ";";
        case KEY_APOSTROPHE: return "'";
        case KEY_COMMA: return ",";
        case KEY_PERIOD: return ".";
        case KEY_SLASH: return "/";
        case KEY_INSERT: return "INS";
        case KEY_DELETE: return "DEL";
        case KEY_HOME: return "HOME";
        case KEY_END: return "END";
        case KEY_PAGE_UP: return "PGUP";
        case KEY_PAGE_DOWN: return "PGDN";
        default: break;
    }
    if (k >= KEY_A && k <= KEY_Z) return std::string(1, (char)('A' + (k - KEY_A)));
    if (k >= KEY_ZERO && k <= KEY_NINE) return std::string(1, (char)('0' + (k - KEY_ZERO)));
    if (k >= KEY_F1 && k <= KEY_F12) return "F" + std::to_string(1 + (k - KEY_F1));
    if (k >= KEY_KP_0 && k <= KEY_KP_9) return "KP" + std::to_string(k - KEY_KP_0);
    return "K" + std::to_string(k);
}

Settings::Settings() { reset_keys(); }

void Settings::reset_keys() {
    for (int i = 0; i < ACT_N; i++) keys[i] = ACTIONS[i].def_key;
}

bool Settings::pressed(ActId a) const {
    int k = keys[a];
    if (k == KEY_NULL) return false;
    if (is_mouse_bind(k)) return IsMouseButtonPressed(k - BIND_MOUSE_BASE);
    if (IsKeyPressed(k)) return true;
    int p = pair_key(k);
    return p != KEY_NULL && IsKeyPressed(p);
}

bool Settings::down(ActId a) const {
    int k = keys[a];
    if (k == KEY_NULL) return false;
    if (is_mouse_bind(k)) return IsMouseButtonDown(k - BIND_MOUSE_BASE);
    if (IsKeyDown(k)) return true;
    int p = pair_key(k);
    return p != KEY_NULL && IsKeyDown(p);
}

std::string Settings::key_name(ActId a) const {
    if (a == ACT_DASH && keys[a] == KEY_NULL) return "2x";
    return key_text(keys[a]);
}

int Settings::action_of(int k) const {
    k = norm_key(k);
    if (k == KEY_NULL) return -1;
    for (int i = 0; i < ACT_N; i++)
        if (keys[i] == k) return i;
    return -1;
}

// port: controls.gd bind (swaps when another action already uses k)
std::string Settings::bind(ActId a, int raw) {
    if (a == ACT_DASH && raw == KEY_NULL) {
        keys[a] = KEY_NULL;
        return "Dash uses double-tap move (2x) only";
    }
    int k = norm_key(raw);
    if (is_fixed_key(k)) return key_text(k) + " is kept for menus";
    int other = action_of(k);
    std::string note;
    if (other >= 0 && other != (int)a) {
        keys[other] = keys[a];
        note = std::string(ACTIONS[a].label) + " took " + key_text(k) + ", " +
               ACTIONS[other].label + " now uses " + key_name((ActId)other);
    } else {
        note = std::string(ACTIONS[a].label) + " uses " + key_text(k);
    }
    keys[a] = k;
    return note;
}

const char* Settings::gfx_name() const { // port: _gfx_name
    if (gfx_mode == 1) return "HIGH";
    if (gfx_mode == 2) return "LOW (30 FPS)";
    return gfx_high() ? "AUTO (HIGH)" : "AUTO (LOW)";
}

bool Settings::starts_low() const { return !gpu.empty() && (gpu == auto_low_gpu || soft_gpu(gpu)); }

// Auto: six seconds in a row under 40 FPS during play turn the low graphics on (and stay on for this GPU)
bool Settings::watch_fps(float dt, int fps, bool focused) {
    if (gfx_mode != 0 || gfx_low || !focused) return false;
    slow_t = fps < 40 ? slow_t + dt : 0.0f;
    if (slow_t <= 6.0f) return false;
    gfx_low = true;
    auto_low_gpu = gpu;
    return true;
}

void Settings::cycle_gfx() {
    gfx_mode = (gfx_mode + 1) % 3;
    gfx_low = starts_low();
    slow_t = 0;
}

void Settings::apply_video(bool is_shot) const {
    if (is_shot) { SetTargetFPS(0); return; }
    if (vsync) SetWindowState(FLAG_VSYNC_HINT);
    else ClearWindowState(FLAG_VSYNC_HINT);
    if (!gfx_high()) SetTargetFPS(30);
    else SetTargetFPS(0);
#if defined(MRPG_SOFTWARE)
    // Raylib's Win32 backend (MicroRPG-software.exe) has no exclusive full screen: a borderless window
    // over the whole screen looks the same
    bool is_fs = IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE);
    if (fullscreen != is_fs) ToggleBorderlessWindowed();
#else
    bool is_fs = IsWindowFullscreen();
    if (fullscreen != is_fs) ToggleFullscreen();
#endif
}

bool load_settings(const std::string& path, Settings& s) {
    std::ifstream f(path);
    if (!f) return false;
    std::ostringstream ss;
    ss << f.rdbuf();
    Json root;
    if (!Json::parse(ss.str(), root) || root.type != Json::OBJ) return false;
    if (const Json* v = root.get("vsync"); v && v->type == Json::BOOL) s.vsync = v->b;
    if (const Json* v = root.get("gfx_mode"); v && v->type == Json::NUM) s.gfx_mode = std::clamp((int)v->n, 0, 2);
    if (const Json* v = root.get("fullscreen"); v && v->type == Json::BOOL) s.fullscreen = v->b;
    if (const Json* v = root.get("show_fps"); v && v->type == Json::BOOL) s.show_fps = v->b;
    if (const Json* v = root.get("zoom"); v && v->type == Json::NUM) s.zoom = v->n > 1.01 ? 0.7f : std::clamp((float)v->n, 0.65f, 1.0f); // > 1: the old 32 px scale
    if (const Json* v = root.get("music_vol"); v && v->type == Json::NUM) s.music_vol = std::clamp((int)v->n, 0, 100);
    if (const Json* v = root.get("sound_vol"); v && v->type == Json::NUM) s.sound_vol = std::clamp((int)v->n, 0, 100);
    if (const Json* v = root.get("auto_low_gpu"); v && v->type == Json::STR) s.auto_low_gpu = v->s;
    if (const Json* v = root.get("player_id"); v && v->type == Json::STR) s.player_id = v->s.substr(0, 32);
    s.reset_keys();
    if (const Json* kj = root.get("keys"); kj && kj->type == Json::OBJ) {
        bool has_run = kj->get("run") != nullptr;
        for (int i = 0; i < ACT_N; i++) {
            if (const Json* kv = kj->get(ACTIONS[i].id); kv && kv->type == Json::NUM) {
                int k = norm_key((int)kv->n);
                if (i == ACT_DASH && !has_run) {
                    // Migrate pre-7.4.2 settings: old combined "dash" key becomes Run, Dash defaults to 2x move
                    if (((k > 0 && k < BIND_MOUSE_BASE) || is_mouse_bind(k)) && !is_fixed_key(k)) s.keys[ACT_RUN] = k;
                    s.keys[ACT_DASH] = KEY_NULL;
                    continue;
                }
                if (i == ACT_DASH && k == KEY_NULL) { s.keys[i] = KEY_NULL; continue; }
                if (((k > 0 && k < BIND_MOUSE_BASE) || is_mouse_bind(k)) && !is_fixed_key(k)) s.keys[i] = k;
            }
        }
        // resolve duplicates from a hand-edited file, port: controls.gd load_from
        for (int i = 0; i < ACT_N; i++) {
            for (int j = 0; j < i; j++) {
                if (s.keys[i] != KEY_NULL && s.keys[i] == s.keys[j]) {
                    s.keys[i] = s.action_of(ACTIONS[i].def_key) < 0 ? ACTIONS[i].def_key : KEY_NULL;
                    break;
                }
            }
        }
    }
    return true;
}

bool save_settings(const std::string& path, const Settings& s) {
    if (path.empty()) return false;
    Json root = Json::object();
    root.o["vsync"] = Json::boolean(s.vsync);
    root.o["gfx_mode"] = Json::num(s.gfx_mode);
    root.o["fullscreen"] = Json::boolean(s.fullscreen);
    root.o["show_fps"] = Json::boolean(s.show_fps);
    root.o["zoom"] = Json::num((double)s.zoom);
    root.o["music_vol"] = Json::num(s.music_vol);
    root.o["sound_vol"] = Json::num(s.sound_vol);
    if (!s.auto_low_gpu.empty()) root.o["auto_low_gpu"] = Json::str(s.auto_low_gpu);
    if (!s.player_id.empty()) root.o["player_id"] = Json::str(s.player_id);
    Json kj = Json::object();
    for (int i = 0; i < ACT_N; i++) kj.o[ACTIONS[i].id] = Json::num(s.keys[i]);
    root.o["keys"] = std::move(kj);
    std::string tmp = path + ".tmp";
    {
        std::ofstream f(tmp, std::ios::trunc);
        if (!f) return false;
        f << root.dump();
        if (!f.good()) return false;
    }
    std::error_code ec; // std::filesystem::rename replaces the old file on Windows too, C rename() does not
    std::filesystem::rename(tmp, path, ec);
    return !ec;
}
