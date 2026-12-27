/* Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE. */
/* SPDX-License-Identifier: GPL-3.0-or-later */

// Hold-TAB (ACT_INFO) full stats, floor, and party overlay (port: main.gd _draw_tab_panel).
#pragma once
#include "../core/world.h"
#include "render.h"
#include "settings.h"

void draw_tab_panel(World& w, const Art& art, const Settings& cfg, int sw, int sh,
                    int fps, bool net_active, int my_ping_ms, int local_pid = 1);
