// Eternal Talents screen (menu key T). port: eternal.gd.
#pragma once
#include "../core/eternal.h"
#include "raylib.h"

struct EternalUI {
    int branch = 0; // 0..5
    int sel = 0;    // selected node in current view (0 = root, 1.. = branch nodes)
};

// Draws the Eternal Talents screen, handles clicks/keys, sets changed = true when a node is bought.
// Returns false when the user presses Esc or clicks Back.
bool draw_eternal_screen(EternalTree& et, EternalUI& ui, int sw, int sh, bool& changed);
