/* Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE. */
/* SPDX-License-Identifier: GPL-3.0-or-later */

// Achievements screen (menu key A) and unlock toast overlay. port: achievements.gd.
#pragma once
#include "../core/achievements.h"
#include "render.h"

struct AchToast {
    int idx = -1;
    float age = 0.0f;
};

struct AchUI {
    float scroll = 0.0f;
    AchToast toast{};
    float check_t = 0.0f;
};

// Draws the Achievements screen; returns false when Esc or Back is clicked.
bool draw_achievements_screen(const Achievements& ach, const Art& art, AchUI& ui, int sw, int sh);

// Draws the slide-down unlock toast during gameplay (advances toast.age by dt).
void draw_achievement_toast(const Art& art, AchUI& ui, float dt, int sw);
