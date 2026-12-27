// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later

#include "json.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

const Json* Json::get(const std::string& k) const {
    if (type != OBJ) return nullptr;
    auto it = o.find(k);
    return it == o.end() ? nullptr : &it->second;
}

static void dump_str(const std::string& s, std::string& out) {
    out += '"';
    for (unsigned char c : s) {
        if (c == '"') out += "\\\"";
        else if (c == '\\') out += "\\\\";
        else if (c == '\n') out += "\\n";
        else if (c < 0x20) { char b[8]; std::snprintf(b, sizeof b, "\\u%04x", c); out += b; }
        else out += (char)c;
    }
    out += '"';
}

static void dump_to(const Json& j, std::string& out) {
    switch (j.type) {
    case Json::NUL: out += "null"; break;
    case Json::BOOL: out += j.b ? "true" : "false"; break;
    case Json::NUM: {
        char b[40];
        if (std::isfinite(j.n) && j.n == std::floor(j.n) && std::fabs(j.n) < 1e15) std::snprintf(b, sizeof b, "%.0f", j.n);
        else std::snprintf(b, sizeof b, "%.17g", std::isfinite(j.n) ? j.n : 0.0);
        out += b;
        break;
    }
    case Json::STR: dump_str(j.s, out); break;
    case Json::ARR:
        out += '[';
        for (size_t i = 0; i < j.a.size(); i++) { if (i) out += ','; dump_to(j.a[i], out); }
        out += ']';
        break;
    case Json::OBJ: {
        out += '{';
        bool first = true;
        for (const auto& [k, v] : j.o) {
            if (!first) out += ',';
            first = false;
            dump_str(k, out);
            out += ':';
            dump_to(v, out);
        }
        out += '}';
        break;
    }
    }
}

std::string Json::dump() const {
    std::string out;
    dump_to(*this, out);
    return out;
}

namespace {
struct Parser {
    const std::string& t;
    size_t i = 0;
    int depth = 0;
    void ws() { while (i < t.size() && (t[i] == ' ' || t[i] == '\n' || t[i] == '\r' || t[i] == '\t')) i++; }
    bool lit(const char* w) {
        size_t n = 0;
        while (w[n]) n++;
        if (t.compare(i, n, w) != 0) return false;
        i += n;
        return true;
    }
    bool str(std::string& out) {
        if (i >= t.size() || t[i] != '"') return false;
        i++;
        while (i < t.size() && t[i] != '"') {
            char c = t[i++];
            if (c != '\\') { out += c; continue; }
            if (i >= t.size()) return false;
            char e = t[i++];
            if (e == 'n') out += '\n';
            else if (e == 't') out += '\t';
            else if (e == 'r') out += '\r';
            else if (e == 'u') {
                if (i + 4 > t.size()) return false;
                unsigned v = (unsigned)std::strtoul(t.substr(i, 4).c_str(), nullptr, 16);
                i += 4;
                if (v < 0x80) out += (char)v;
                else if (v < 0x800) { out += (char)(0xC0 | (v >> 6)); out += (char)(0x80 | (v & 0x3F)); }
                else { out += (char)(0xE0 | (v >> 12)); out += (char)(0x80 | ((v >> 6) & 0x3F)); out += (char)(0x80 | (v & 0x3F)); }
            } else out += e;
        }
        if (i >= t.size()) return false;
        i++;
        return true;
    }
    bool value(Json& j) {
        if (++depth > 64) return false;
        ws();
        if (i >= t.size()) return false;
        char c = t[i];
        bool ok = true;
        if (c == '{') {
            j = Json::object(); i++; ws();
            if (i < t.size() && t[i] == '}') i++;
            else while (ok) {
                ws();
                std::string k;
                if (!str(k)) { ok = false; break; }
                ws();
                if (i >= t.size() || t[i] != ':') { ok = false; break; }
                i++;
                if (!value(j.o[k])) { ok = false; break; }
                ws();
                if (i < t.size() && t[i] == ',') { i++; continue; }
                if (i < t.size() && t[i] == '}') { i++; break; }
                ok = false;
            }
        } else if (c == '[') {
            j = Json::array(); i++; ws();
            if (i < t.size() && t[i] == ']') i++;
            else while (ok) {
                j.a.emplace_back();
                if (!value(j.a.back())) { ok = false; break; }
                ws();
                if (i < t.size() && t[i] == ',') { i++; continue; }
                if (i < t.size() && t[i] == ']') { i++; break; }
                ok = false;
            }
        } else if (c == '"') { j = Json::str(""); ok = str(j.s); }
        else if (lit("true")) j = Json::boolean(true);
        else if (lit("false")) j = Json::boolean(false);
        else if (lit("null")) j = Json();
        else {
            const char* start = t.c_str() + i;
            char* end = nullptr;
            double v = std::strtod(start, &end);
            if (end == start) ok = false;
            else { j = Json::num(v); i += (size_t)(end - start); }
        }
        depth--;
        return ok;
    }
};
} // namespace

bool Json::parse(const std::string& text, Json& out) {
    Parser p{text};
    if (!p.value(out)) return false;
    p.ws();
    return p.i == text.size();
}
