/* Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE. */
/* SPDX-License-Identifier: GPL-3.0-or-later */

// Magic schools (port of magic.gd): 7 schools x 4 spells = 28 spells, scrolls, custom spell keys 1..5,
// and Staff/Wand/Scepter 3 extra spells (keys 6..8, +20% power). No Raylib here.
#pragma once
#include <string>
#include <string_view>
#include <vector>
#include "attrs.h"
#include "items.h"
#include "rng.h"

constexpr int SCHOOL_N = 7;
constexpr int SCHOOL_SPELL_N = 28;
constexpr int MAGIC_CLASS_SPELL = 63;
constexpr int MAGIC_EMPTY_SLOT = 62;
constexpr float STAFF_SPELL_BONUS = 1.2f;
constexpr float SCHOOL_SUMMON_LIFE = 25.0f;

enum class MagicKind { Bolt, Nova, Zone, Chain, Summon };

struct SchoolDef {
    const char* key;
    const char* name;
    int attr_sub;
    unsigned char r, g, b;
};

struct SchoolSpellDef {
    const char* id;
    const char* name;
    int school;        // 0..SCHOOL_N-1
    int tier;          // 0..3 (learned at school ranks 1, 4, 7, 10)
    MagicKind kind;
    float mana;
    float wait;
    float power;
    const char* icon;
    const char* words;
};

extern const SchoolDef MAGIC_SCHOOLS[SCHOOL_N];
extern const SchoolSpellDef MAGIC_SPELLS[SCHOOL_SPELL_N];
extern const int MAGIC_LEARN_AT[4];

int magic_find(std::string_view id);             // 0..27 or -1
bool magic_is_staff(std::string_view kind);      // Staff, Wand, Scepter
void magic_imbue_staff(Rng& rng, Gear& g);       // assigns 3 spells of one school
std::vector<std::string> magic_staff_spells(const Gear& g); // 3 spells (or empty if not a staff)
int magic_staff_school(const Gear& g);           // 0..6 or -1
const char* magic_summon_mk(std::string_view id);
