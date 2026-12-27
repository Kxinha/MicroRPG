/* Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE. */
/* SPDX-License-Identifier: GPL-3.0-or-later */

// The screen of key T: the abilities and their ranks, the attributes and the spellbook. port: skills.gd
#pragma once
#include <string>
#include "render.h"
#include "settings.h"
#include "../core/net.h"

struct SkillsUI {
    int tab = 1;      // 0 attributes, 1 abilities, 2 spellbook
    int attr = 0;     // the attribute shown on the attributes page (0..ATTR_GROUP_N-1)
    int sub = 0;      // its sub skill under the keys
    int book_sel = 0; // the spell picked on the spellbook page (index in MAGIC_SPELLS, 0 = Fire Bolt)
    std::string aug_hint; // what the Empower chip under the mouse does, shown on the bottom line

    // port: skills.gd open, the attributes when only they have points
    void open(const World& w) { tab = (w.hero.tp > 0 && w.ab_points() <= 0) ? 0 : 1; }
};

// Draws the screen on the ui canvas (sw x sh) and applies its clicks and keys to World. false = closed.
bool draw_skills_screen(World& w, const Art& art, const Settings& cfg, SkillsUI& ui, int sw, int sh, bool just_opened, NetSession* net = nullptr);
