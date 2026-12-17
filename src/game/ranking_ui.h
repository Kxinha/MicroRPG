// Local Ranking screen (menu key R, --screen ranking). port: ranking.gd + main.gd.
#pragma once
#include "../core/ranking.h"
#include "raylib.h"

// Draws the Ranking leaderboard screen; returns false when Esc or Back is clicked.
bool draw_ranking_screen(const Ranking& rk, int sw, int sh);
