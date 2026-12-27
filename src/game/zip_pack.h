/* Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE. */
/* SPDX-License-Identifier: GPL-3.0-or-later */

// Minimal ZIP reader: Stored (method 0) files, used for the Godot audio packs (audio-2.zip and
// ambience-2.zip store OGG Vorbis files with 0% compression), and Deflate (method 8) files through
// Raylib's DecompressData, used for the game updates (the release zips of tools/package.sh).
#pragma once
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

struct ZipEntry {
    uint64_t data_off = 0; // byte offset of raw file data inside the zip
    uint32_t size = 0;  // bytes once read
    uint32_t csize = 0; // bytes inside the zip
    uint16_t method = 0;
};

struct ZipPack {
    std::string path;
    std::unordered_map<std::string, ZipEntry> entries;

    bool open(const std::string& zip_path);
    bool is_open() const { return !entries.empty(); }
    bool has(const std::string& name) const { return entries.count(name) != 0; }
    bool read(const std::string& name, std::vector<unsigned char>& out) const;
    std::vector<std::string> list_prefix(const std::string& prefix) const;
    // writes every file under dir (folders made as needed); false on a bad entry or a write error.
    // Names that climb out of dir ("..", absolute paths) are refused.
    bool extract_all(const std::string& dir) const;
};
