/* Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE. */
/* SPDX-License-Identifier: GPL-3.0-or-later */

// A small JSON value for the save files: null, bool, number, string, array, object.
// Numbers are kept as double; floats are written with 9 digits so they read back to the same bits.
// No exceptions: parse returns false on bad text.
#pragma once
#include <map>
#include <string>
#include <vector>

struct Json {
    enum Type { NUL, BOOL, NUM, STR, ARR, OBJ };
    Type type = NUL;
    bool b = false;
    double n = 0;
    std::string s;
    std::vector<Json> a;
    std::map<std::string, Json> o;

    static Json num(double v) { Json j; j.type = NUM; j.n = v; return j; }
    static Json str(std::string v) { Json j; j.type = STR; j.s = std::move(v); return j; }
    static Json boolean(bool v) { Json j; j.type = BOOL; j.b = v; return j; }
    static Json array() { Json j; j.type = ARR; return j; }
    static Json object() { Json j; j.type = OBJ; return j; }

    const Json* get(const std::string& k) const; // nullptr when missing or not an object
    std::string dump() const;
    static bool parse(const std::string& text, Json& out);
};
