// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The recorded music packs downloaded once (game_audio.gd _download/_downloaded) and SHA-256.
#include <filesystem>
#include <fstream>
#include <string>
#include <unistd.h>
#include "../src/core/audio_pack.h"
#include "../src/core/updater.h"
#include "check.h"

namespace fs = std::filesystem;

static void write_file(const fs::path& p, const std::string& data) {
    std::ofstream f(p, std::ios::binary);
    f << data;
}

TEST(sha256_streams_files_of_any_size) {
    CHECK(sha256_hex("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq") ==
          "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
    const std::string million(1000000, 'a');
    CHECK(sha256_hex(million) == "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
    fs::path f = fs::temp_directory_path() / ("mrpg7-sha-" + std::to_string(getpid()));
    write_file(f, million); // more than one 64 KB read
    CHECK(sha256_file(f.string()) == "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
    fs::remove(f);
    CHECK(sha256_file("/nonexistent/mrpg7").empty());
}

TEST(audio_packs_come_from_github_then_gitlab) {
    if (std::getenv("MICRORPG_UPDATE_URL")) return; // a test server replaces both
    std::vector<std::string> u = audio_pack_urls(AUDIO_PACKS[0]);
    CHECK(u.size() == 2);
    CHECK(u.size() == 2 && u[0] == "https://raw.githubusercontent.com/Kxinha/MicroRPG/main/update/audio-2.zip");
    CHECK(u.size() == 2 && u[1] == "https://gitlab.com/kxinha/MicroRPG/-/raw/main/update/audio-2.zip");
    CHECK(std::string(AUDIO_PACKS[1].file) == "ambience-2.zip");
}

TEST(a_downloaded_pack_stays_only_with_the_right_sha256) {
    fs::path d = fs::temp_directory_path() / ("mrpg7-packs-" + std::to_string(getpid()));
    fs::create_directories(d);
    write_file(d / "audio-1.zip", "old pack");
    write_file(d / "ambience-2.zip", "the other kind stays");
    write_file(d / "audio-2.zip.part", "abc");
    const std::string sha_abc = sha256_hex("abc");
    CHECK(audio_pack_install((d / "audio-2.zip.part").string(), (d / "audio-2.zip").string(), sha_abc));
    CHECK(fs::exists(d / "audio-2.zip"));
    CHECK(!fs::exists(d / "audio-2.zip.part"));
    CHECK(!fs::exists(d / "audio-1.zip"));      // the older pack of the same kind goes away
    CHECK(fs::exists(d / "ambience-2.zip"));
    write_file(d / "ambience-3.zip.part", "abd"); // broken download
    CHECK(!audio_pack_install((d / "ambience-3.zip.part").string(), (d / "ambience-3.zip").string(), sha_abc));
    CHECK(!fs::exists(d / "ambience-3.zip.part"));
    CHECK(!fs::exists(d / "ambience-3.zip"));
    CHECK(fs::exists(d / "ambience-2.zip"));     // a failed download never removes the pack in use
    fs::remove_all(d);
}

TEST(the_menu_shows_how_far_the_download_is) {
    CHECK(audio_pack_status(AUDIO_PACKS[0], AUDIO_PACKS[0].size / 2) == "Downloading music and sounds: 50%");
    CHECK(audio_pack_status(AUDIO_PACKS[1], 0) == "Downloading the sounds of the dungeon: 0%");
    CHECK(audio_pack_status(AUDIO_PACKS[1], AUDIO_PACKS[1].size) == "Downloading the sounds of the dungeon: 99%");
}
