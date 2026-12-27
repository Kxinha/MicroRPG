// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// See update_boot.h.
#include "update_boot.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <vector>
#include "../core/net.h"
#include "../core/update7.h"
#include "update_net.h"

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <unistd.h>
#endif

namespace fs = std::filesystem;

namespace {
std::string read_file(const std::string& p) {
    std::ifstream f(p, std::ios::binary);
    if (!f) return "";
    std::string s((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    return s.size() > 4096 ? "" : s;
}

void write_state(const std::string& path, const BootState& b) {
    std::error_code ec;
    {
        std::ofstream f(path + ".tmp", std::ios::binary | std::ios::trunc);
        if (!f) return;
        f << boot_state_json(b);
    }
    fs::remove(path, ec);
    fs::rename(path + ".tmp", path, ec);
}

std::string self_exe() {
#if defined(_WIN32)
    char self[MAX_PATH] = {};
    DWORD n = GetModuleFileNameA(nullptr, self, MAX_PATH);
    return (n == 0 || n >= MAX_PATH) ? "" : std::string(self, n);
#else
    std::error_code ec;
    return fs::read_symlink("/proc/self/exe", ec).string();
#endif
}

#if defined(_WIN32)
const char* EXE = "MicroRPG.exe";
#else
const char* EXE = "microrpg";
#endif
} // namespace

int update_boot(const std::string& data_dir, int argc, char** argv) {
    if (std::getenv("MRPG_BOOTED") || !updates_enabled() || data_dir.empty()) return -1;
    const std::string dir = data_dir + "/updates", state = dir + "/state.json";
    BootState b;
    if (!boot_state_parse(read_file(state), b)) return -1;
    std::error_code ec;
    // old update folders (and a newer installed game makes the update itself old)
    for (const auto& e : fs::directory_iterator(dir, ec)) {
        if (!e.is_directory(ec)) continue;
        std::string name = e.path().filename().string();
        bool keep = name == b.version && version_cmp(b.version, MRPG_VERSION) >= 0;
        if (!keep) fs::remove_all(e.path(), ec);
    }
    const std::string exe = dir + "/" + b.version + "/" + EXE;
    BootState before = b;
    std::string pick = boot_pick(b, MRPG_VERSION, !b.version.empty() && fs::exists(exe, ec));
    if (b.tries != before.tries || b.bad != before.bad) write_state(state, b);
    if (pick.empty()) return -1;

    std::string me = self_exe();
#if defined(_WIN32)
    SetEnvironmentVariableA("MRPG_BOOTED", "1");
    if (!me.empty()) SetEnvironmentVariableA("MRPG_BOOT_EXE", me.c_str());
    SetEnvironmentVariableA("MRPG_ASSETS", nullptr); // the update has its own assets next to it
    std::string cmd = "\"" + exe + "\"";
    for (int i = 1; i < argc; i++) cmd += std::string(" \"") + argv[i] + "\"";
    STARTUPINFOA si{};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi{};
    if (!CreateProcessA(exe.c_str(), cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) return -1;
    CloseHandle(pi.hThread);
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess);
    return (int)code;
#else
    setenv("MRPG_BOOTED", "1", 1);
    if (!me.empty()) setenv("MRPG_BOOT_EXE", me.c_str(), 1);
    unsetenv("MRPG_ASSETS");
    std::vector<std::string> args = {exe};
    for (int i = 1; i < argc; i++) args.push_back(argv[i]);
    std::vector<char*> av;
    for (std::string& a : args) av.push_back(a.data());
    av.push_back(nullptr);
    execv(exe.c_str(), av.data()); // same process: the Linux launcher still sees its exit code
    unsetenv("MRPG_BOOTED");
    return -1;
#endif
}

void update_boot_ok(const std::string& data_dir) {
    if (!std::getenv("MRPG_BOOTED") || data_dir.empty()) return;
    const std::string state = data_dir + "/updates/state.json";
    BootState b;
    if (!boot_state_parse(read_file(state), b) || b.tries == 0 || b.version != MRPG_VERSION) return;
    b.tries = 0;
    write_state(state, b);
}
