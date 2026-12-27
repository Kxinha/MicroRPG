/* Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE. */
/* SPDX-License-Identifier: GPL-3.0-or-later */

// Sound effects made by the game itself (no file, no download): the scares of the curse sigils and the
// dark wishes. Pure math, no Raylib; src/game/audio.cpp turns the samples into raylib Sounds.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

constexpr int SYNTH_RATE = 22050; // mono, 16 bit

// "curse_void" a Void sigil bound, "curse_red" a Red sigil, "wish_hell" Death Wish (a beast roars out of
// the fire), "wish_void" Lifeless Void (the light is swallowed). Empty for an unknown name.
// Same name = same samples, every time.
std::vector<int16_t> synth_sfx(const std::string& name);
bool synth_known(const std::string& name);
