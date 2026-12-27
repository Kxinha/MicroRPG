// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// port: game_audio.gd, the packs and what happens after a download. No Raylib here.
#include "audio_pack.h"

#include <algorithm>
#include <filesystem>
#include <system_error>
#include "update7.h"
#include "updater.h"

const AudioPack AUDIO_PACKS[AUDIO_PACK_N] = {
    {"audio-2.zip", "80f630c3068e1ead4ede842308fec8cdfccad5f05abde6821c584b27b4848665", 38566848, "music and sounds"},
    {"ambience-2.zip", "3159137b030220c4be62ab1a98aefb1a89cf50b9e7f57778ee509949ca3bc864", 19561855, "the sounds of the dungeon"},
};

std::vector<std::string> audio_pack_urls(const AudioPack& p) {
    std::vector<std::string> out;
    for (const UpdateMirror& m : p.v7 ? update_mirrors() : updater_mirrors()) out.push_back(m.raw_url + "update/" + p.file);
    return out;
}

bool audio_pack_install(const std::string& part, const std::string& final_path, const std::string& sha) {
    namespace fs = std::filesystem;
    std::error_code ec;
    if (sha256_file(part) != sha) { fs::remove(part, ec); return false; }
    const fs::path fin(final_path);
    const std::string name = fin.filename().string();
    const std::string kind = name.substr(0, name.find('-') + 1); // "audio-" or "ambience-"
    for (fs::directory_iterator it(fin.parent_path(), ec), end; !ec && it != end; it.increment(ec)) {
        const std::string f = it->path().filename().string();
        bool zip = f.size() > 4 && f.compare(f.size() - 4, 4, ".zip") == 0;
        if (zip && f != name && f.rfind(kind, 0) == 0) { std::error_code e2; fs::remove(it->path(), e2); }
    }
    ec.clear();
    fs::rename(part, fin, ec);
    if (ec) { fs::remove(part, ec); return false; }
    return true;
}

std::string audio_pack_status(const AudioPack& p, long long have) {
    long long pct = p.size > 0 ? std::clamp(have * 100 / p.size, 0LL, 99LL) : 0;
    return std::string("Downloading ") + p.what + ": " + std::to_string(pct) + "%";
}
