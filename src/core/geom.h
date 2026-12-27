/* Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE. */
/* SPDX-License-Identifier: GPL-3.0-or-later */

// Small math types. Rect follows Godot's Rect2i rules (center, grow, intersects) so the port stays faithful.
#pragma once
#include <algorithm>
#include <cmath>

struct V2 {
    float x = 0, y = 0;
    V2 operator+(V2 o) const { return {x + o.x, y + o.y}; }
    V2 operator-(V2 o) const { return {x - o.x, y - o.y}; }
    V2 operator*(float k) const { return {x * k, y * k}; }
    float len() const { return std::sqrt(x * x + y * y); }
    float dot(V2 o) const { return x * o.x + y * o.y; }
    V2 norm() const { float l = len(); return l > 1e-6f ? V2{x / l, y / l} : V2{0, 0}; }
};

struct V2i {
    int x = 0, y = 0;
    bool operator==(V2i o) const { return x == o.x && y == o.y; }
    bool operator!=(V2i o) const { return !(*this == o); }
    int dist2(V2i o) const { return (x - o.x) * (x - o.x) + (y - o.y) * (y - o.y); }
    float dist(V2i o) const { return std::sqrt((float)dist2(o)); }
};

struct Rect {
    int x = 0, y = 0, w = 0, h = 0;
    int ex() const { return x + w; } // end, exclusive
    int ey() const { return y + h; }
    V2i center() const { return {x + w / 2, y + h / 2}; }
    int area() const { return w * h; }
    Rect grow(int n) const { return {x - n, y - n, w + 2 * n, h + 2 * n}; }
    bool intersects(const Rect& o) const {
        return x < o.ex() && ex() > o.x && y < o.ey() && ey() > o.y;
    }
    Rect merge(const Rect& o) const {
        int nx = std::min(x, o.x), ny = std::min(y, o.y);
        return {nx, ny, std::max(ex(), o.ex()) - nx, std::max(ey(), o.ey()) - ny};
    }
    Rect intersection(const Rect& o) const {
        int nx = std::max(x, o.x), ny = std::max(y, o.y);
        int nw = std::min(ex(), o.ex()) - nx, nh = std::min(ey(), o.ey()) - ny;
        if (nw <= 0 || nh <= 0) return {};
        return {nx, ny, nw, nh};
    }
    bool operator==(const Rect& o) const { return x == o.x && y == o.y && w == o.w && h == o.h; }
    bool operator!=(const Rect& o) const { return !(*this == o); }
};

inline int sign_i(int v) { return (v > 0) - (v < 0); }
inline int round_i(double v) { return (int)std::lround(v); } // half away from zero, like Godot roundi
inline float clampf(float v, float a, float b) { return std::max(a, std::min(b, v)); }
inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }
