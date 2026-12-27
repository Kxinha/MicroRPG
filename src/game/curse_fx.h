/* Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE. */
/* SPDX-License-Identifier: GPL-3.0-or-later */

// The moment a curse sigil or a dark wish is bound (port: hud_fx.gd watch, draw_world, draw_screen, _bleed,
// plus the scares of 7.4: a sound made by synth.cpp, the screen shakes, Hell burns in from the bottom,
// the Void swallows the edges). Only drawing and sound: the rules live in src/core/curses.cpp.
#pragma once
#include <string>
#include <vector>
#include "raylib.h"
#include "../core/world.h"
#include "render.h"

struct GameAudio;

struct CurseFx {
    struct Anim { std::string k; double t0; float x, y; };
    std::vector<std::string> seen; // curses already shown, a new one plays its animation
    bool seen_ok = false;           // false right after a load or a join: what is there was not just taken
    std::vector<std::pair<std::string, Vector2>> sigils; // where each sigil of this sanctuary stands
    std::vector<Anim> anims;
    double lift_t = -99.0;          // THE CURSES LIFT banner
    int lift_n = 0;
    double shake_until = 0.0;
    float shake_amp = 0.0f;

    void reset();
    // every frame of play; hx, hy = the local hero (where a sigil nobody saw was bound)
    void watch(const World& w, float hx, float hy, GameAudio* audio);
    Vector2 shake() const;          // add to the camera offset, canvas units
    void draw_world(const World& w, const Art& art, const View& v) const; // the shockwave out of the sigil
    void draw_screen(const World& w, const View& v, int sw, int sh) const; // flash, glyph, banner, bleed
};

// port: hud_fx.gd draw_vote — multiplayer party vote panel for sanctuary curse sigils & dark wishes.
// Returns 1 if Yes clicked, 0 if No clicked, -1 otherwise; sets hover=true when mouse is over the panel.
int draw_curse_vote(const World& w, int my_pid, int sw, int sh, bool& hover);
