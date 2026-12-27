/* Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE. */
/* SPDX-License-Identifier: GPL-3.0-or-later */

// Attributes: 8 groups, 39 sub-skills (port of attrs.gd).
// Points: 1 per level (Hero::tp). Ranks 1..4 cost 1, 5..8 cost 2, 9..10 cost 3 (max 10).
#pragma once
#include <string>

constexpr int ATTR_MAX = 10;
constexpr int ATTR_GROUP_N = 8;

enum AttrSub {
    // Strength
    AT_PHYS, AT_RANGED, AT_SINGLE, AT_HEAVY, AT_DUAL, AT_BLEEDX, AT_IMPACT, AT_APEN, AT_CLEAVE,
    // Combat Agility
    AT_MSPD, AT_RSPD, AT_DODGE,
    // Dexterity
    AT_BLEEDC, AT_IMPACTC, AT_APENC, AT_POISON, AT_ELEM, AT_ELEMX,
    // Resilience
    AT_VIT, AT_RPHYS, AT_RMAG, AT_REGEN, AT_AGGRO,
    // Precision
    AT_CRIT, AT_CRITD,
    // Agility
    AT_WALK, AT_RUN, AT_RUNST, AT_DASHST, AT_DASHCD,
    // Intelligence
    AT_MDMG, AT_CAST, AT_SIZE, AT_COUNT, AT_PSPD, AT_MPIERCE,
    // Schools
    AT_S_FIRE, AT_S_ICE, AT_S_STORM, AT_S_POISON, AT_S_NECRO, AT_S_DEMON, AT_S_HOLY,
    ATTR_SUB_N
};

struct AttrGroupDef {
    const char* key;
    const char* name;
    const char* words;
    unsigned char r, g, b; // UI color (no Raylib dependency in core)
    int first;             // first AttrSub index in this group
    int count;             // number of sub-skills in this group
};

struct AttrSubDef {
    const char* key;
    const char* name;
    float per_rank;
    const char* fmt;       // printf-like with %s for the total value
    int group;
};

extern const AttrGroupDef ATTR_GROUPS[ATTR_GROUP_N];
extern const AttrSubDef ATTR_SUBS[ATTR_SUB_N];

int attr_cost(int r);                      // points to go from rank r to r + 1
int attr_spent_to(int r);                  // total points spent to reach rank r
int attr_find(const std::string& key);     // AttrSub index, or -1 if unknown
std::string attr_words(int sub, int r);    // description with formatted total at rank r
