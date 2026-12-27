/* Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE. */
/* SPDX-License-Identifier: GPL-3.0-or-later */

// Ranking screen (menu key R, --screen ranking). port: main.gd _draw_rank, ranking.gd.
#pragma once
#include <string>
#include "../core/online.h"
#include "../core/ranking.h"
#include "render.h"

struct RankUI {
    int tab = 0; // 0 This PC, 1 Online deepest, 2 Today's Daily
};

// Draws the Ranking screen; returns false when it closes (Esc, Enter, Space, R).
// user: the name this PC shows online (chars.user)
bool draw_ranking_screen(const Ranking& rk, const Art& art, RankUI& st, const std::string& user, const OnlineRank& online, int sw, int sh);
