/* Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE. */
/* SPDX-License-Identifier: GPL-3.0-or-later */

// Deterministic random numbers (PCG32). Same seed = same numbers on every PC and compiler.
// Never use rand() or <random> distributions in the game logic: they differ between platforms.
#pragma once
#include <cstdint>

struct Rng {
    uint64_t state = 0;
    uint64_t inc = 1442695040888963407ull;

    Rng() = default;
    explicit Rng(uint64_t s) { seed(s); }

    void seed(uint64_t s) {
        state = 0;
        next();
        state += s;
        next();
    }
    uint32_t next() {
        uint64_t old = state;
        state = old * 6364136223846793005ull + inc;
        uint32_t xorshifted = (uint32_t)(((old >> 18u) ^ old) >> 27u);
        uint32_t rot = (uint32_t)(old >> 59u);
        return (xorshifted >> rot) | (xorshifted << ((-rot) & 31));
    }
    // 0 <= x < 1
    float randf() { return (float)(next() >> 8) * (1.0f / 16777216.0f); }
    // a <= x <= b (if b < a, returns a)
    int range(int a, int b) {
        if (b <= a) return a;
        uint32_t span = (uint32_t)(b - a) + 1u;
        return a + (int)(next() % span);
    }
    // 0 <= x < n
    int below(int n) { return n <= 0 ? 0 : (int)(next() % (uint32_t)n); }
};
