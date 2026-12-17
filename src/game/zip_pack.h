// Minimal reader for uncompressed (Stored, method 0) ZIP archives, used for the Godot audio packs
// (audio-2.zip and ambience-2.zip store OGG Vorbis files with 0% compression).
#pragma once
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

struct ZipEntry {
    uint64_t data_off = 0; // byte offset of raw file data inside the zip
    uint32_t size = 0;
};

struct ZipPack {
    std::string path;
    std::unordered_map<std::string, ZipEntry> entries;

    bool open(const std::string& zip_path);
    bool is_open() const { return !entries.empty(); }
    bool has(const std::string& name) const { return entries.count(name) != 0; }
    bool read(const std::string& name, std::vector<unsigned char>& out) const;
    std::vector<std::string> list_prefix(const std::string& prefix) const;
};
