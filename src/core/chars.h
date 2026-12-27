/* Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE. */
/* SPDX-License-Identifier: GPL-3.0-or-later */

// Player profile and multiplayer character roster (port of chars.gd).
// Kept in $XDG_DATA_HOME/microrpg7/characters.json. No Raylib here.
#pragma once
#include <string>
#include <vector>

struct World;

constexpr int CHARS_MAX = 6;
constexpr int USER_NAME_MAX = 16;

struct RosterChar {
    std::string cid;
    std::string name;
    std::string cls;
    std::string made;
    int lv = 1;
    int fl = 1;
    std::string snap; // serialized World/Hero snapshot
};

struct CharRoster {
    std::string path;
    std::string user;
    std::string auto_cid;
    std::vector<RosterChar> list;
    std::string note;

    static std::string clean_user(const std::string& s);
    bool load(const std::string& file_path);
    bool save() const;
    int find(const std::string& cid) const;
    std::string create(const std::string& cname, const std::string& cls);
    bool remove(const std::string& cid);
    bool store(const std::string& cid, const World& w);
    bool restore(const std::string& cid, World& w) const;
};
