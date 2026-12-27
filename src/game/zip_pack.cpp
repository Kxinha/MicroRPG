// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later

#include "zip_pack.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include "raylib.h"

namespace {
uint16_t u16(const unsigned char* p) { return (uint16_t)(p[0] | ((uint16_t)p[1] << 8)); }
uint32_t u32(const unsigned char* p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
} // namespace

bool ZipPack::open(const std::string& zip_path) {
    entries.clear();
    path.clear();
    std::ifstream f(zip_path, std::ios::binary | std::ios::ate);
    if (!f) return false;
    std::streamoff fsize = f.tellg();
    if (fsize < 22) return false;

    // Locate End of Central Directory (signature 0x06054b50) within last 65 KB
    size_t tail_len = (size_t)std::min<std::streamoff>(fsize, 65557);
    std::vector<unsigned char> tail(tail_len);
    f.seekg(fsize - (std::streamoff)tail_len);
    f.read((char*)tail.data(), (std::streamsize)tail_len);
    if (!f) return false;

    size_t eocd = tail_len;
    for (size_t i = tail_len - 22; ; i--) {
        if (u32(tail.data() + i) == 0x06054b50u) { eocd = i; break; }
        if (i == 0) break;
    }
    if (eocd == tail_len) return false;

    uint16_t count = u16(tail.data() + eocd + 10);
    uint32_t cd_size = u32(tail.data() + eocd + 12);
    uint32_t cd_off = u32(tail.data() + eocd + 16);
    if ((uint64_t)cd_off + cd_size > (uint64_t)fsize) return false;

    std::vector<unsigned char> cd(cd_size);
    f.seekg((std::streamoff)cd_off);
    f.read((char*)cd.data(), (std::streamsize)cd_size);
    if (!f) return false;

    size_t pos = 0;
    for (uint16_t i = 0; i < count && pos + 46 <= cd.size(); i++) {
        const unsigned char* h = cd.data() + pos;
        if (u32(h) != 0x02014b50u) break;
        uint16_t method = u16(h + 10);
        uint32_t csize = u32(h + 20);
        uint32_t usize = u32(h + 24);
        uint16_t nlen = u16(h + 28);
        uint16_t elen = u16(h + 30);
        uint16_t clen = u16(h + 32);
        uint32_t lh_off = u32(h + 42);
        if (pos + 46 + nlen > cd.size()) break;
        std::string name((const char*)(h + 46), nlen);
        pos += 46 + nlen + elen + clen;

        if (name.empty() || name.back() == '/') continue; // folders
        if (method == 0 && csize != usize) continue;
        if (method != 0 && method != 8) continue;           // Stored and Deflate only
        if ((uint64_t)lh_off + 30 > (uint64_t)fsize) continue;
        unsigned char lh[30];
        f.seekg((std::streamoff)lh_off);
        f.read((char*)lh, 30);
        if (!f || u32(lh) != 0x04034b50u) continue;
        uint64_t data_off = (uint64_t)lh_off + 30 + u16(lh + 26) + u16(lh + 28);
        if (data_off + csize > (uint64_t)fsize) continue;
        entries[std::move(name)] = ZipEntry{data_off, usize, csize, method};
    }
    if (entries.empty()) return false;
    path = zip_path;
    return true;
}

bool ZipPack::read(const std::string& name, std::vector<unsigned char>& out) const {
    auto it = entries.find(name);
    if (it == entries.end()) return false;
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    const ZipEntry& e = it->second;
    if (e.method == 0) {
        out.resize(e.size);
        if (e.size == 0) return true;
        f.seekg((std::streamoff)e.data_off);
        f.read((char*)out.data(), (std::streamsize)e.size);
        return (bool)f;
    }
    if (e.csize == 0 || e.size > 60u * 1024 * 1024) return false; // DecompressData's buffer is 64 MB
    std::vector<unsigned char> comp(e.csize);
    f.seekg((std::streamoff)e.data_off);
    f.read((char*)comp.data(), (std::streamsize)e.csize);
    if (!f) return false;
    int got = 0;
    unsigned char* data = DecompressData(comp.data(), (int)comp.size(), &got);
    bool ok = data && got >= 0 && (uint32_t)got == e.size;
    if (ok) out.assign(data, data + got);
    if (data) MemFree(data);
    return ok;
}

bool ZipPack::extract_all(const std::string& dir) const {
    namespace fs = std::filesystem;
    std::error_code ec;
    for (const auto& kv : entries) {
        const std::string& name = kv.first;
        if (name[0] == '/' || name[0] == '\\' || name.find("..") != std::string::npos || name.find(':') != std::string::npos) return false;
        std::vector<unsigned char> data;
        if (!read(name, data)) return false;
        fs::path out = fs::path(dir) / fs::path(name);
        fs::create_directories(out.parent_path(), ec);
        std::ofstream o(out, std::ios::binary | std::ios::trunc);
        if (!o) return false;
        o.write((const char*)data.data(), (std::streamsize)data.size());
        if (!o) return false;
    }
    return true;
}

std::vector<std::string> ZipPack::list_prefix(const std::string& prefix) const {
    std::vector<std::string> out;
    for (const auto& kv : entries)
        if (kv.first.rfind(prefix, 0) == 0) out.push_back(kv.first);
    std::sort(out.begin(), out.end());
    return out;
}
