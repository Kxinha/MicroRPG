/* Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE. */
/* SPDX-License-Identifier: GPL-3.0-or-later */

// Floor rules icon row under the objective box (port: hud_fx.gd): curses, dark wishes, floor mutator,
// pact, rare event, bounty contract, nemesis, hidden shrine, dark floor, Hell/Void and the Reaper.
// Each rule is drawn as a framed debuff-like square with its vector glyph; hovering shows its explanation.
#pragma once
#include "hud.h"

// Draws the floor rule icons row left-aligned at (x0, y0) within max_w.
// Returns the vertical height consumed (0 when no rules are active).
float draw_curse_icons(const World& w, Hud& hud, float x0, float y0, float max_w, bool in_menu);
