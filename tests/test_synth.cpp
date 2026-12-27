// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Sound effects made by the game itself (synth.cpp): every scare exists, is loud enough, never clips,
// is the same every time and ends quietly.
#include <cmath>
#include <cstdlib>
#include "../src/core/synth.h"
#include "check.h"

TEST(synth_scares_are_real_sounds) {
    for (const char* n : {"curse_void", "curse_red", "wish_hell", "wish_void"}) {
        CHECK(synth_known(n));
        std::vector<int16_t> a = synth_sfx(n);
        CHECK(a.size() > (size_t)SYNTH_RATE * 2 && a.size() < (size_t)SYNTH_RATE * 4); // short: a scare, not a song
        int peak = 0; double energy = 0;
        for (int16_t v : a) { peak = std::max(peak, std::abs((int)v)); energy += (double)v * v; }
        CHECK(peak > 25000 && peak <= 32767);
        CHECK(std::sqrt(energy / (double)a.size()) > 1500.0); // not a click in silence
        CHECK(std::abs((int)a.back()) < 200);                 // fades out, no pop at the end
        CHECK(synth_sfx(n) == a);                             // same every time
    }
    CHECK(!synth_known("x_scream"));
    CHECK(synth_sfx("nothing").empty());
}
