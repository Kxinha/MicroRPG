/* Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE. */
/* SPDX-License-Identifier: GPL-3.0-or-later */

// Pure helpers for Arsenal (arms.gd), Dual Wield (dual.gd), and Damage Types / Resistances (foes.gd).
// No Raylib here.
#pragma once
#include <string>
#include <string_view>
#include "entities.h"
#include "rng.h"

bool arms_two_handed(std::string_view wt);
int arms_weight_of(std::string_view kind); // 0 Light, 1 Medium, 2 Heavy, -1 none
bool dual_fits_off(const Gear& g);
std::string arms_dt_text(std::string_view wt); // port: Arms.text, "Slash 60%, Pierce 40%" ("" for a weapon with no type)
std::string arms_dt_fx(std::string_view wt);   // port: Arms.fx_text, "bleeding, opens armor"

std::string foe_type(const Enemy& e);
bool foe_is_magic(std::string_view t);
float foe_vs(const Enemy& e, std::string_view t);
float foe_hit_mult(const Enemy& e, std::string_view wt, std::string_view el);
float foe_afflict_chance(const Enemy& e);
void foe_roll_res(Rng& rng, Gear& g);
std::pair<float, float> foe_res_of(const Gear& g); // {phys%, magic%}
