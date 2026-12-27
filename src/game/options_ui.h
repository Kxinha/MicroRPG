/* Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE. */
/* SPDX-License-Identifier: GPL-3.0-or-later */

// Options and Controls screens.
// port: main.gd (_draw_options, _vol_row) and controls.gd (draw, key).
#pragma once
#include <string>
#include "render.h"
#include "settings.h"

enum OptAct {
    OPT_NONE = -1,
    OPT_VSYNC = 0,
    OPT_GFX = 1,
    OPT_CONTROLS = 2,
    OPT_MUSIC = 3,
    OPT_SOUND = 4,
    OPT_WINDOW = 5,
    OPT_FPS = 6,
    OPT_BACK = 7,
    OPT_N = 8,
};

struct OptionsUI {
    int sel = 0;
    int vol_drag = 0; // 0 = none, 1 = music, 2 = sound
};

struct ControlsUI {
    int sel = 0;
    bool waiting = false;
    std::string note;
};

// Draws Options, handles volume slider drag/wheel, returns clicked OptAct (or OPT_NONE).
// Sets changed = true when a volume slider was moved. in_game overlays on the paused dungeon.
int draw_options(const Art& art, Settings& s, OptionsUI& ui, int sw, int sh, bool& changed, bool in_game = false);

// Draws Controls and handles key rebinding when waiting.
// Returns false when the user clicks Back or presses Esc (while not waiting).
bool draw_controls(const Art& art, Settings& s, ControlsUI& ui, int sw, int sh, bool& changed, bool in_game = false);
