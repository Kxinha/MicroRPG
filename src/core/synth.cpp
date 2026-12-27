// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Sound effects made by the game itself. Every sound is built from sines, saws and noise, shaped by
// envelopes and filters, then given a small room (a Schroeder reverb). Nothing here comes from another
// game: the numbers below are the whole recipe. No Raylib here.
#include "synth.h"

#include <algorithm>
#include <cmath>
#include "rng.h"

namespace {
constexpr float PI_F = 3.14159265f, TAU_F = 6.2831853f;
constexpr float SR = (float)SYNTH_RATE;

// ---- building blocks ----
struct Biquad { // RBJ band pass (constant peak) or low pass
    float b0 = 0, b1 = 0, b2 = 0, a1 = 0, a2 = 0, x1 = 0, x2 = 0, y1 = 0, y2 = 0;
    void band(float f, float q) {
        float w = TAU_F * std::clamp(f, 20.0f, SR * 0.45f) / SR, al = std::sin(w) / (2 * q), a0 = 1 + al;
        b0 = al / a0; b1 = 0; b2 = -al / a0; a1 = -2 * std::cos(w) / a0; a2 = (1 - al) / a0;
    }
    void low(float f, float q) {
        float w = TAU_F * std::clamp(f, 20.0f, SR * 0.45f) / SR, al = std::sin(w) / (2 * q), c = std::cos(w), a0 = 1 + al;
        b0 = (1 - c) * 0.5f / a0; b1 = (1 - c) / a0; b2 = b0; a1 = -2 * c / a0; a2 = (1 - al) / a0;
    }
    float run(float x) {
        float y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
        x2 = x1; x1 = x; y2 = y1; y1 = y;
        return y;
    }
};

// envelope: rises in a, holds until h, falls (exponential) with time constant r
float env(float t, float a, float h, float r) {
    if (t < 0) return 0;
    if (t < a) return t / a;
    if (t < h) return 1;
    return std::exp(-(t - h) / r);
}
float saw(float ph) { return 2.0f * (ph - std::floor(ph)) - 1.0f; } // ph in turns

// the room: 4 combs in parallel, 2 all passes in a row (Schroeder), wet mixed into the dry sound
void reverb(std::vector<float>& s, float wet, float size) {
    const int comb_len[4] = {1116, 1188, 1277, 1356}, ap_len[2] = {225, 556};
    std::vector<float> out(s.size(), 0.0f);
    for (int c = 0; c < 4; c++) {
        int n = std::max(1, (int)((float)comb_len[c] * 0.5f * size)); // the classic lengths are for 44.1 kHz
        std::vector<float> buf((size_t)n, 0.0f);
        float fb = 0.80f + 0.04f * size, lp = 0.0f;
        for (size_t i = 0, p = 0; i < s.size(); i++, p = (p + 1) % (size_t)n) {
            float y = buf[p];
            lp = y * 0.75f + lp * 0.25f; // damping: the tail darkens
            buf[p] = s[i] + lp * fb;
            out[i] += y * 0.25f;
        }
    }
    for (int a = 0; a < 2; a++) {
        int n = std::max(1, (int)((float)ap_len[a] * 0.5f * size));
        std::vector<float> buf((size_t)n, 0.0f);
        for (size_t i = 0, p = 0; i < out.size(); i++, p = (p + 1) % (size_t)n) {
            float b = buf[p], x = out[i];
            buf[p] = x + b * 0.5f;
            out[i] = b - x * 0.5f;
        }
    }
    for (size_t i = 0; i < s.size(); i++) s[i] = s[i] * (1.0f - wet * 0.5f) + out[i] * wet;
}

std::vector<int16_t> finish(std::vector<float>& s, float room, float size) {
    reverb(s, room, size);
    float peak = 0.0f;
    for (float v : s) peak = std::max(peak, std::fabs(v));
    float g = peak > 0.0f ? 0.9f / peak : 0.0f;
    size_t fade = std::min(s.size(), (size_t)(SR * 0.25f)); // the tail never ends in a click
    std::vector<int16_t> out(s.size());
    for (size_t i = 0; i < s.size(); i++) {
        float f = i + fade >= s.size() ? (float)(s.size() - i) / (float)fade : 1.0f;
        out[i] = (int16_t)std::lround(std::clamp(s[i] * g * f, -1.0f, 1.0f) * 32767.0f);
    }
    return out;
}

// a boom: a sine that falls from f0 to f1, driven a little
float boom(float t, float f0, float f1, float fall, float decay, float& ph) {
    if (t < 0) return 0;
    float f = f1 + (f0 - f1) * std::exp(-t / fall);
    ph += f / SR;
    return std::tanh(2.2f * std::sin(TAU_F * ph)) * std::exp(-t / decay);
}

// ---- the four sounds ----
// A Void sigil: air rushes in, a deep blow, then a sour chord (a tritone and a half step) that rings out
std::vector<int16_t> curse_void() {
    const float LEN = 2.6f, HIT = 0.38f;
    std::vector<float> s((size_t)(SR * LEN));
    Rng r(9001);
    Biquad whoosh, chord_lp, air;
    chord_lp.low(950, 0.8f);
    float bph = 0, ph[3] = {0, 0, 0};
    const float notes[3] = {110.0f, 116.54f, 155.56f};
    const float bell[4] = {1.0f, 2.76f, 5.40f, 8.93f};
    float bph2[4] = {0, 0, 0, 0};
    for (size_t i = 0; i < s.size(); i++) {
        float t = (float)i / SR, u = t - HIT, v = 0;
        if (t < HIT) { // the rush, rising in pitch and loudness
            whoosh.band(300.0f + 2200.0f * (t / HIT) * (t / HIT), 2.5f);
            v += whoosh.run(r.randf() * 2 - 1) * std::pow(t / HIT, 2.5f) * 1.6f;
        }
        v += boom(u, 95, 30, 0.35f, 0.9f, bph) * 1.1f;
        if (u >= 0) {
            float c = 0;
            for (int k = 0; k < 3; k++) {
                float wob = 1.0f + 0.004f * std::sin(TAU_F * (0.7f + 0.3f * (float)k) * u);
                ph[k] += notes[k] * wob / SR;
                c += saw(ph[k]);
            }
            v += chord_lp.run(c) * 0.35f * env(u, 0.06f, 0.15f, 0.6f);
            float sh = 0;
            for (int k = 0; k < 4; k++) {
                bph2[k] += 220.0f * bell[k] / SR;
                sh += std::sin(TAU_F * bph2[k]) * std::exp(-u * (1.2f + 0.8f * (float)k)) / (1.0f + (float)k);
            }
            v += sh * 0.22f;
            air.band(1800, 1.2f);
            v += air.run(r.randf() * 2 - 1) * 0.08f * env(u, 0.3f, 0.6f, 0.6f);
        }
        s[i] = v;
    }
    return finish(s, 0.45f, 1.3f);
}

// A Red sigil: two heartbeats, a screeching pair of strings a half step apart, two heartbeats more
std::vector<int16_t> curse_red() {
    const float LEN = 2.2f;
    std::vector<float> s((size_t)(SR * LEN));
    Biquad bow1, bow2;
    bow1.band(1250, 3.0f); bow2.band(2300, 4.0f);
    float hb[4] = {0, 0, 0, 0}, p1 = 0, p2 = 0;
    const float beats[4] = {0.0f, 0.26f, 1.05f, 1.31f};
    Rng r(4242);
    for (size_t i = 0; i < s.size(); i++) {
        float t = (float)i / SR, v = 0;
        for (int b = 0; b < 4; b++) v += boom(t - beats[b], 70, 40, 0.05f, 0.13f, hb[b]) * (b < 2 ? 1.0f : 0.55f);
        float u = t - 0.08f;
        if (u >= 0) {
            float vib = 1.0f + 0.012f * std::sin(TAU_F * 7.0f * u);
            float fall = 1.0f - 0.22f * std::min(1.0f, u / 1.3f);
            p1 += 440.0f * vib * fall / SR;
            p2 += 466.16f * vib * fall / SR;
            float str = saw(p1) + saw(p2) + (r.randf() * 2 - 1) * 0.25f; // rosin noise
            v += (bow1.run(str) * 1.1f + bow2.run(str) * 0.6f) * env(u, 0.05f, 0.35f, 0.45f);
        }
        s[i] = v;
    }
    return finish(s, 0.35f, 1.0f);
}

// Death Wish: a beast roars out of the fire (a growling saw through two mouth filters, falling), a blow
// under it and the crackle of flames that lingers
std::vector<int16_t> wish_hell() {
    const float LEN = 2.8f;
    std::vector<float> s((size_t)(SR * LEN));
    Rng r(666);
    Biquad f1, f2, body, crack;
    f1.band(520, 4.0f); f2.band(1150, 5.0f); body.low(380, 0.9f); crack.band(3200, 1.5f);
    float ph[3] = {0, 0, 0}, bph = 0, jit = 0, fire = 0;
    for (size_t i = 0; i < s.size(); i++) {
        float t = (float)i / SR, v = 0;
        v += boom(t, 80, 28, 0.25f, 0.7f, bph) * 1.0f;
        float u = t - 0.05f;
        if (u >= 0) {
            jit += ((r.randf() * 2 - 1) * 0.6f - jit) * 0.002f; // the throat wavers
            float f0 = (62.0f + 40.0f * std::exp(-u / 0.6f)) * (1.0f + jit * 0.08f);
            float g = 0;
            for (int k = 0; k < 3; k++) {
                ph[k] += f0 * (1.0f + 0.011f * (float)k) / SR;
                g += saw(ph[k]);
            }
            float am = 0.55f + 0.45f * std::sin(TAU_F * 27.0f * u + 2.0f * std::sin(TAU_F * 3.1f * u)); // the rattle
            g *= am;
            float mouth = f1.run(g) * 1.4f + f2.run(g) * 0.9f + body.run(g) * 0.8f;
            v += std::tanh(mouth * 2.5f) * 0.8f * env(u, 0.12f, 1.1f, 0.42f);
            if (r.randf() < 0.004f * std::exp(-u / 1.2f)) fire = 1.0f; // sparks pop, fewer as it dies down
            fire *= 0.993f;
            v += crack.run((r.randf() * 2 - 1) * fire) * 0.9f;
        }
        s[i] = v;
    }
    return finish(s, 0.32f, 1.15f);
}

// Lifeless Void: the dark breathes in (a backward swell), a blow, then a bell that should not exist
// (partials of no scale) sinks in pitch while whispers hiss around it
std::vector<int16_t> wish_void() {
    const float LEN = 3.0f, HIT = 0.6f;
    std::vector<float> s((size_t)(SR * LEN));
    Rng r(1313);
    Biquad swell, whisper;
    float bph = 0, sub = 0, bp[5] = {0, 0, 0, 0, 0}, lfo = 0;
    const float part[5] = {1.0f, 2.32f, 4.25f, 6.63f, 9.38f};
    for (size_t i = 0; i < s.size(); i++) {
        float t = (float)i / SR, u = t - HIT, v = 0;
        if (t < HIT) {
            float k = t / HIT;
            swell.low(200.0f + 3500.0f * k * k, 0.9f);
            v += swell.run(r.randf() * 2 - 1) * k * k * k * 1.4f;
            sub += 42.0f / SR;
            v += std::sin(TAU_F * sub) * k * k * 0.6f;
            for (int p = 0; p < 5; p++) { // the bell, backwards: it grows into the blow
                bp[p] += 130.0f * part[p] / SR;
                v += std::sin(TAU_F * bp[p]) * std::pow(k, 4.0f + (float)p) * 0.18f;
            }
        }
        v += boom(u, 70, 24, 0.4f, 1.0f, bph) * 1.1f;
        if (u >= 0) {
            float bend = 1.0f - 0.16f * (1.0f - std::exp(-u / 1.0f)); // it sinks
            float b = 0;
            for (int p = 0; p < 5; p++) {
                bp[p] += 130.0f * part[p] * bend / SR;
                b += std::sin(TAU_F * bp[p]) * std::exp(-u * (0.8f + 0.55f * (float)p)) / (1.0f + 0.6f * (float)p);
            }
            v += b * 0.5f;
            lfo += ((r.randf() * 2 - 1) - lfo) * 0.0008f; // slow random swell of the whispers
            whisper.band(2400.0f + 900.0f * lfo, 6.0f);
            v += whisper.run(r.randf() * 2 - 1) * (0.25f + 0.6f * std::fabs(lfo)) * env(u, 0.4f, 1.0f, 0.6f);
        }
        s[i] = v;
    }
    return finish(s, 0.5f, 1.45f);
}
} // namespace

bool synth_known(const std::string& name) {
    return name == "curse_void" || name == "curse_red" || name == "wish_hell" || name == "wish_void";
}

std::vector<int16_t> synth_sfx(const std::string& name) {
    if (name == "curse_void") return curse_void();
    if (name == "curse_red") return curse_red();
    if (name == "wish_hell") return wish_hell();
    if (name == "wish_void") return wish_void();
    return {};
}
