/* Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE. */
/* SPDX-License-Identifier: GPL-3.0-or-later */

// What the HUD says about the place: the sanctuary shop strip, the card of the stand the hero is next to,
// and the door prompt. port: main.gd _draw_shop, the _icard of the _draw_* stands with _draw_icard, door_near.
#pragma once
#include "../core/world.h"

int draw_shop(const World& w, int sw, int sh, bool& hover); // sanctuary only; the slot clicked (1 to 7) or 0, hover = mouse on it
void draw_info_card(const World& w, int sw, int sh, int local_pid = 1);
void draw_door_prompt(const World& w, int sw, int sh, int local_pid = 1);
