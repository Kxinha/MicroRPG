// Tabbed Abilities and Attributes screen (key T). port: skills.gd.
#pragma once
#include <string>
#include "render.h"
#include "settings.h"

struct SkillsUI {
    int tab = 1;    // 0 = Attributes, 1 = Abilities, 2 = Spellbook
    int attr = 0;   // selected attribute group (0..ATTR_GROUP_N-1)
    int sub = 0;    // selected sub-skill inside attr
    int ab_sel = 0; // selected ability row (0..AB_N-1)
    int sb_sel = 0; // selected school spell in Spellbook (0..SCHOOL_SPELL_N-1)
    std::string aug_hint;

    void open(const World& w) { tab = (w.hero.tp > 0 && w.ab_points() <= 0) ? 0 : 1; }
};

// Draws the screen and applies clicks/keys directly to World. Returns false when closed.
bool draw_skills_screen(World& w, const Art& art, const Settings& cfg, SkillsUI& ui, int sw, int sh, bool just_opened);
