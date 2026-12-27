// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Player profile and multiplayer character roster (port of chars.gd). No Raylib here.
#include "chars.h"
#include "data.h"
#include "json.h"
#include "rng.h"
#include "save.h"
#include "world.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;

static std::string chars_today() {
    std::time_t now = std::time(nullptr);
    std::tm tm{};
#if defined(_WIN32)
    localtime_s(&tm, &now);
#else
#ifdef _WIN32
    localtime_s(&tm, &now);
#else
    localtime_r(&now, &tm);
#endif
#endif
    char b[32];
    std::snprintf(b, sizeof b, "%04d-%02d-%02d", tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday);
    return b;
}

static std::string lower_str(const std::string& s) {
    std::string out = s;
    for (char& c : out) c = (char)std::tolower((unsigned char)c);
    return out;
}

// port: chars.gd clean_user: letters, digits, _ - . and the accented Latin letters (U+00C0 to U+024F),
// 16 letters at most (letters, not bytes: "João" is 4)
std::string CharRoster::clean_user(const std::string& s) {
    std::string out;
    int n = 0;
    for (size_t i = 0; i < s.size() && n < USER_NAME_MAX;) {
        unsigned char c = (unsigned char)s[i];
        if (c < 0x80) {
            if ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_' || c == '-' || c == '.') {
                out.push_back((char)c);
                n++;
            }
            i++;
            continue;
        }
        int len = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : c >= 0xC0 ? 2 : 1;
        if (len == 2 && i + 1 < s.size() && ((unsigned char)s[i + 1] & 0xC0) == 0x80) {
            int cp = ((c & 0x1F) << 6) | ((unsigned char)s[i + 1] & 0x3F);
            if (cp >= 0xC0 && cp <= 0x24F) { out.append(s, i, 2); n++; }
        }
        i += (size_t)len;
    }
    return out;
}

bool CharRoster::load(const std::string& file_path) {
    path = file_path;
    user.clear();
    auto_cid.clear();
    list.clear();
    std::ifstream f(path);
    if (!f) return false;
    std::ostringstream ss;
    ss << f.rdbuf();
    Json root;
    if (!Json::parse(ss.str(), root) || root.type != Json::OBJ) return false;
    if (auto* v = root.get("user")) user = clean_user(v->s);
    if (auto* v = root.get("auto")) auto_cid = v->s;
    if (auto* arr = root.get("list"); arr && arr->type == Json::ARR) {
        for (const Json& j : arr->a) {
            if (j.type != Json::OBJ) continue;
            RosterChar rc;
            if (auto* v = j.get("cid"))  rc.cid = v->s;
            if (auto* v = j.get("name")) rc.name = v->s;
            if (auto* v = j.get("cls"))  rc.cls = v->s;
            if (auto* v = j.get("made")) rc.made = v->s;
            if (auto* v = j.get("lv"))   rc.lv = (int)v->n;
            if (auto* v = j.get("fl"))   rc.fl = (int)v->n;
            if (auto* v = j.get("snap")) rc.snap = v->s;
            if (!rc.cid.empty() && class_def(rc.cls)) list.push_back(rc);
            if ((int)list.size() >= CHARS_MAX) break;
        }
    }
    if (find(auto_cid) < 0) auto_cid.clear();
    return true;
}

bool CharRoster::save() const {
    if (path.empty()) return false;
    std::error_code ec;
    fs::create_directories(fs::path(path).parent_path(), ec);
    Json arr = Json::array();
    for (const RosterChar& rc : list) {
        Json j = Json::object();
        j.o["cid"] = Json::str(rc.cid);
        j.o["name"] = Json::str(rc.name);
        j.o["cls"] = Json::str(rc.cls);
        j.o["made"] = Json::str(rc.made);
        j.o["lv"] = Json::num(rc.lv);
        j.o["fl"] = Json::num(rc.fl);
        j.o["snap"] = Json::str(rc.snap);
        arr.a.push_back(std::move(j));
    }
    Json root = Json::object();
    root.o["user"] = Json::str(user);
    root.o["auto"] = Json::str(auto_cid);
    root.o["list"] = std::move(arr);
    std::string tmp = path + ".tmp";
    std::ofstream f(tmp, std::ios::trunc);
    if (!f) return false;
    f << root.dump();
    f.close();
    if (!f) return false;
    fs::rename(tmp, path, ec);
    return !ec;
}

int CharRoster::find(const std::string& cid) const {
    for (size_t i = 0; i < list.size(); i++) if (list[i].cid == cid) return (int)i;
    return -1;
}

std::string CharRoster::create(const std::string& cname, const std::string& cls) {
    std::string nm = clean_user(cname);
    if (nm.size() < 2) { note = "The name needs at least 2 letters"; return ""; }
    if ((int)list.size() >= CHARS_MAX) { note = "Six characters at most. Delete one first"; return ""; }
    if (!class_def(cls)) return "";
    std::string low = lower_str(nm);
    for (const RosterChar& rc : list) {
        if (lower_str(rc.name) == low) { note = "You already have " + nm; return ""; }
    }
    Rng r((uint64_t)std::time(nullptr) ^ ((uint64_t)list.size() * 2654435761u) ^ (uint64_t)nm.size());
    char cid[24];
    std::snprintf(cid, sizeof cid, "%08x%08x", r.next(), r.next());
    RosterChar rc;
    rc.cid = cid;
    rc.name = nm;
    rc.cls = cls;
    rc.made = chars_today();
    list.push_back(rc);
    note.clear();
    if (!path.empty()) save();
    return rc.cid;
}

bool CharRoster::remove(const std::string& cid) {
    int i = find(cid);
    if (i < 0) return false;
    list.erase(list.begin() + i);
    if (auto_cid == cid) auto_cid.clear();
    if (!path.empty()) save();
    return true;
}

bool CharRoster::store(const std::string& cid, const World& w) {
    int i = find(cid);
    if (i < 0 || list[(size_t)i].cls != w.hero.cls) return false;
    list[(size_t)i].lv = w.hero.lv;
    list[(size_t)i].fl = std::max(list[(size_t)i].fl, std::max(w.floor_num, w.hero.best_fl));
    list[(size_t)i].snap = save_text(w);
    if (!path.empty()) save();
    return true;
}

bool CharRoster::restore(const std::string& cid, World& w) const {
    int i = find(cid);
    if (i < 0 || list[(size_t)i].snap.empty()) return false;
    return load_text(list[(size_t)i].snap, w);
}
