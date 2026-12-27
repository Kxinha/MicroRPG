/* Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE. */
/* SPDX-License-Identifier: GPL-3.0-or-later */

// The Eternal Talents screen (menu key T) and the Soul Ember card. port: eternal.gd (open, input, key, draw,
// _top, _bottom, _summary, draw_toast): a star map of the tree that pans and zooms.
#pragma once
#include <string>
#include "../core/eternal.h"
#include "raylib.h"

struct Art;

struct EternalUI {
    bool opened = false;          // open() ran (main.cpp resets the whole struct when the screen opens)
    float cam_x = 0, cam_y = -120; // tree point at the center of the view
    float zoom = 1;
    std::string sel = "root", hov;
    bool summary = false;         // the YOUR ETERNAL POWER panel (TAB)
    bool pressing = false;        // the left button went down on the tree: a drag or a click
    float moved = 0;              // how far the mouse moved while pressed
    Vector2 last_mouse{};
    double reset_t = -99999;      // first R press: a second one within 3 s resets the tree
    std::string flash_id;         // the node just learned rings for 0.7 s
    double flash_t = -100;
};

// The card that tells a Soul Ember arrived, on any screen (port: toast and draw_toast)
struct EmberToast {
    int seen = -1;                // embers ever found when last looked (-1 = not looked yet)
    int n = 0;
    std::string why;
    double t = -100;
};

// Draws the screen and handles its mouse and keys; changed = true when the tree changed (save it).
// Returns false when the player leaves it (Esc or Back).
bool draw_eternal_screen(EternalTree& et, EternalUI& ui, const Art& art, int sw, int sh, bool& changed);
// Shows the card for 7 s each time the tree finds new embers (from the run, goals or achievements)
void draw_ember_toast(EmberToast& toast, const EternalTree& et, int sw);
