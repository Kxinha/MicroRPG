// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// port: game_audio.gd _download/_downloaded, with curl or wget doing the HTTPS. No Raylib here.
#include "pack_fetch.h"

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <system_error>
#include "../core/audio_pack.h"

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <cerrno>
#include <csignal>
#include <fcntl.h>
#include <spawn.h>
#include <sys/wait.h>
extern char** environ;
#endif

void PackFetch::start(const std::string& dir, const std::vector<AudioPack>& packs) {
    if (run || packs.empty()) return;
    run = true;
    list = packs;
    th = std::thread(&PackFetch::work, this, dir);
}

std::vector<std::string> PackFetch::take_ready() {
    std::lock_guard<std::mutex> lk(mu);
    std::vector<std::string> out;
    out.swap(ready);
    return out;
}

std::string PackFetch::status() const {
    std::lock_guard<std::mutex> lk(mu);
    if (cur < 0) return "";
    std::error_code ec;
    auto have = std::filesystem::file_size(cur_part, ec);
    return audio_pack_status(list[(size_t)cur], ec ? 0 : (long long)have);
}

void PackFetch::stop() {
    {
        std::lock_guard<std::mutex> lk(mu);
        cancel = true;
        if (child) {
#if defined(_WIN32)
            TerminateProcess((HANDLE)(intptr_t)child, 1);
#else
            kill((pid_t)child, SIGTERM);
#endif
        }
    }
    cv.notify_all();
    if (th.joinable()) th.join();
}

bool PackFetch::pause(int seconds) {
    std::unique_lock<std::mutex> lk(mu);
    cv.wait_for(lk, std::chrono::seconds(seconds), [this] { return cancel; });
    return !cancel;
}

void PackFetch::work(std::string dir) {
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    for (int idx = 0; idx < (int)list.size(); idx++) {
        const AudioPack& p = list[(size_t)idx];
        const std::string fin = dir + "/" + p.file, part = fin + ".part";
        const std::vector<std::string> urls = audio_pack_urls(p);
        bool done = false;
        for (int round = 0; round < 3 && !done; round++) { // GitHub, GitLab, a minute of rest, again
            if (round > 0 && !pause(60)) return;
            for (size_t u = 0; u < urls.size() && !done; u++) {
                {
                    std::lock_guard<std::mutex> lk(mu);
                    if (cancel) return;
                    cur = idx;
                    cur_part = part;
                }
                int rc = download(urls[u], part);
                if (rc == -1) { std::lock_guard<std::mutex> lk(mu); cur = -1; return; } // no curl, no wget: silent game
                if (rc == 0 && audio_pack_install(part, fin, p.sha)) {
                    std::lock_guard<std::mutex> lk(mu);
                    ready.push_back(fin);
                    cur = -1;
                    done = true;
                } else {
                    std::filesystem::remove(part, ec);
                    if (!pause(2)) return;
                }
            }
        }
        std::lock_guard<std::mutex> lk(mu);
        cur = -1;
    }
}

int PackFetch::download(const std::string& url, const std::string& out) {
#if defined(_WIN32)
    // C:\Windows\System32\curl.exe (SysWOW64 for the 32-bit game), never a curl.exe from the current folder
    char sys[MAX_PATH] = {};
    UINT n = GetSystemDirectoryA(sys, MAX_PATH);
    std::string curl = (n > 0 && n < MAX_PATH) ? std::string(sys, n) + "\\curl.exe" : "curl.exe";
    return spawn_wait({curl, "-fsSL", "--connect-timeout", "20", "--retry", "2", "-o", out, url});
#else
    int rc = spawn_wait({"curl", "-fsSL", "--connect-timeout", "20", "--retry", "2", "-o", out, url});
    if (rc == -1) rc = spawn_wait({"wget", "-q", "-T", "20", "-t", "2", "-O", out, url});
    return rc;
#endif
}

#if defined(_WIN32)
int PackFetch::spawn_wait(std::vector<std::string> args) {
    std::string cmd;
    for (const std::string& a : args) {
        if (!cmd.empty()) cmd += ' ';
        cmd += '"' + a + '"';
    }
    STARTUPINFOA si{};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi{};
    if (!CreateProcessA(args[0].c_str(), cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi))
        return -1;
    CloseHandle(pi.hThread);
    {
        std::lock_guard<std::mutex> lk(mu);
        child = (long long)(intptr_t)pi.hProcess;
        if (cancel) TerminateProcess(pi.hProcess, 1);
    }
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    {
        std::lock_guard<std::mutex> lk(mu);
        child = 0;
    }
    CloseHandle(pi.hProcess);
    return (int)code;
}
#else
int PackFetch::spawn_wait(std::vector<std::string> args) {
    std::vector<char*> argv;
    for (std::string& a : args) argv.push_back(a.data());
    argv.push_back(nullptr);
    posix_spawn_file_actions_t fa;
    posix_spawn_file_actions_init(&fa);
    posix_spawn_file_actions_addopen(&fa, 0, "/dev/null", O_RDONLY, 0);
    posix_spawn_file_actions_addopen(&fa, 1, "/dev/null", O_WRONLY, 0);
    posix_spawn_file_actions_addopen(&fa, 2, "/dev/null", O_WRONLY, 0);
    pid_t pid = 0;
    int err = posix_spawnp(&pid, argv[0], &fa, nullptr, argv.data(), environ);
    posix_spawn_file_actions_destroy(&fa);
    if (err != 0) return -1;
    {
        std::lock_guard<std::mutex> lk(mu);
        child = pid;
        if (cancel) kill(pid, SIGTERM);
    }
    int st = 0;
    while (waitpid(pid, &st, 0) < 0 && errno == EINTR) {}
    {
        std::lock_guard<std::mutex> lk(mu);
        child = 0;
    }
    if (WIFEXITED(st) && WEXITSTATUS(st) == 127) return -1; // the shell way of saying "not found"
    return WIFEXITED(st) ? WEXITSTATUS(st) : 128;
}
#endif
