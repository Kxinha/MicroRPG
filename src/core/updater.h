/* Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE. */
/* SPDX-License-Identifier: GPL-3.0-or-later */

// Updater helpers (port of updater.gd): semver comparison, manifest parsing, mirrors, and SHA-256.
// Zero external dependencies, no Raylib here.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

struct UpdateMirror {
    std::string name;
    std::string raw_url;
    std::string release_url;
};

struct UpdateManifest {
    std::string version;
    int min_build = 0;
    std::string pack_file;
    std::string pack_sha256;
    std::string notes;
};

std::vector<UpdateMirror> updater_mirrors();
int version_cmp(const std::string& a, const std::string& b); // <0, 0, >0
bool parse_update_manifest(const std::string& json_text, UpdateManifest& out);
std::string updater_kind(const std::string& cur_ver, int cur_build, const UpdateManifest& m); // "none", "pack", "build"

// port: main.gd soft_gpu, a "GPU" that is really the processor painting (llvmpipe, SwiftShader, Basic Render)
bool soft_gpu(const std::string& name);

std::string sha256_hex(const uint8_t* data, size_t len);
std::string sha256_hex(const std::string& data);
std::string sha256_file(const std::string& path);
