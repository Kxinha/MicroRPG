/* Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE. */
/* SPDX-License-Identifier: GPL-3.0-or-later */

// Persistent game settings and rebindable controls.
// port: main.gd (_load_settings / _save_settings) and controls.gd.
// Stored as JSON in $XDG_DATA_HOME/microrpg7/settings.json (never touched during --shot).
#pragma once
#include <string>
#include "raylib.h"

enum ActId {
    ACT_UP, ACT_DOWN, ACT_LEFT, ACT_RIGHT,
    ACT_ATTACK, ACT_SKILL, ACT_DASH, ACT_RUN, ACT_POTION,
    ACT_ULT, ACT_SP1, ACT_SP2, ACT_SP3, ACT_SP4, ACT_SP5,
    ACT_DOOR, ACT_INV, ACT_SKILLS, ACT_MAP, ACT_INFO, ACT_HELP,
    ACT_CALL1, ACT_CALL2, ACT_CALL3, ACT_PING,
    ACT_N
};

struct ActionDef { const char* id; const char* label; int def_key; };
extern const ActionDef ACTIONS[ACT_N];

// the 7 ability bar actions in order: skill, spell 1..5, ultimate
constexpr ActId BAR_ACTS[7] = {ACT_SKILL, ACT_SP1, ACT_SP2, ACT_SP3, ACT_SP4, ACT_SP5, ACT_ULT};

struct Settings {
    bool vsync = true;
    int gfx_mode = 0;        // 0 = Auto, 1 = High, 2 = Low (30 FPS cap)
    std::string auto_low_gpu; // port: video/auto_low_gpu, the GPU Auto already found too slow on this PC
    std::string gpu;          // the GPU this session draws with (not saved)
    bool gfx_low = false;     // what Auto decided (not saved)
    float slow_t = 0;         // seconds in a row under 40 FPS while Auto watches
    bool fullscreen = false;
    bool show_fps = false;
    float zoom = 0.7f;       // port: main.gd zoom, 0.65 to 1.0 of a 36 unit tile
    int music_vol = 60;      // 0..100
    int sound_vol = 80;      // 0..100
    int keys[ACT_N]{};
    std::string player_id;   // port: settings.cfg [player] id, 16 hex digits: this PC on the online ranking

    Settings();
    void reset_keys();
    int key_of(ActId a) const { return keys[a]; }
    bool pressed(ActId a) const;
    bool down(ActId a) const;
    std::string key_name(ActId a) const;
    int action_of(int k) const; // -1 if none
    // gives key k to action a; swaps if another action had it. Returns status note.
    std::string bind(ActId a, int k);
    const char* gfx_name() const;
    bool gfx_high() const { return gfx_mode == 1 || (gfx_mode == 0 && !gfx_low); } // port: main.gd gfx_high
    bool starts_low() const; // port: _starts_low, Auto begins on Low without a real GPU or on one already too slow
    bool watch_fps(float dt, int fps, bool focused); // port: _gfx_watch, true when Auto just turned Low on
    void cycle_gfx();
    void apply_video(bool is_shot) const;
};

// Virtual key codes for rebindable mouse buttons (outside Raylib keyboard key range 0..350)
constexpr int BIND_MOUSE_BASE   = 1000;
constexpr int BIND_MOUSE_RIGHT  = BIND_MOUSE_BASE + MOUSE_BUTTON_RIGHT;
constexpr int BIND_MOUSE_MIDDLE = BIND_MOUSE_BASE + MOUSE_BUTTON_MIDDLE;
constexpr int BIND_MOUSE_SIDE   = BIND_MOUSE_BASE + MOUSE_BUTTON_SIDE;
constexpr int BIND_MOUSE_EXTRA  = BIND_MOUSE_BASE + MOUSE_BUTTON_EXTRA;

std::string key_text(int k);
bool is_mouse_bind(int k);
bool is_fixed_key(int k);
bool load_settings(const std::string& path, Settings& s);
bool save_settings(const std::string& path, const Settings& s);
