// Floor curse / dark wish icon row under the objective box (port: hud_fx.gd).
// Each active curse is drawn as a framed debuff-like square with its vector glyph; hovering shows
// what the curse does and what rewards / Tribute it pays.
#pragma once
#include "hud.h"

// Draws the curse & dark wish icon row left-aligned at (x0, y0) within max_w.
// Returns the vertical height consumed (0 when no curses or wishes are active).
float draw_curse_icons(const World& w, Hud& hud, float x0, float y0, float max_w, bool in_menu);
