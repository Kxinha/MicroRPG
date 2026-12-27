/* Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE. */
/* SPDX-License-Identifier: GPL-3.0-or-later */

// A simple autoplayer for the headless simulation and for screenshots with action.
// It only sends Input, like a real player, so it tests the same rules.
#pragma once
#include "world.h"

struct Bot {
    int stuck_ticks = 0;
    float last_x = 0, last_y = 0;
    Input think(const World& w);
};

