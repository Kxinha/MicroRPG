// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// See update_net.h. port: updater.gd check/_check_finished/install/_download/restart.
#include "update_net.h"

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <vector>
#include "../core/net.h"
#include "online_net.h"
#include "zip_pack.h"

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <spawn.h>
#include <unistd.h>
extern char** environ;
#endif

namespace fs = std::filesystem;

namespace {
double now_s() {
    using namespace std::chrono;
    return duration<double>(steady_clock::now().time_since_epoch()).count();
}

std::string read_file(const std::string& p, size_t max = 1 << 20) {
    std::ifstream f(p, std::ios::binary);
    if (!f) return "";
    std::string s(max, '\0');
    f.read(s.data(), (std::streamsize)max);
    s.resize((size_t)f.gcount());
    return s;
}

bool write_file(const std::string& p, const std::string& text) {
    std::error_code ec;
    {
        std::ofstream f(p + ".tmp", std::ios::binary | std::ios::trunc);
        if (!f) return false;
        f << text;
        if (!f) return false;
    }
    fs::remove(p, ec); // Windows' rename never replaces a file
    fs::rename(p + ".tmp", p, ec);
    return !ec;
}

std::string curl_path() {
#if defined(_WIN32)
    // C:\Windows\System32\curl.exe (SysWOW64 for the 32-bit game), never a curl.exe from the current folder
    char sys[MAX_PATH] = {};
    UINT n = GetSystemDirectoryA(sys, MAX_PATH);
    return (n > 0 && n < MAX_PATH) ? std::string(sys, n) + "\\curl.exe" : "curl.exe";
#else
    return "curl";
#endif
}

// one file over HTTPS into out: 0 = done, 22 = the server said no, -1 = no curl and no wget, else failed
int fetch(const std::string& url, const std::string& out, bool small, long long* slot, std::mutex* mu) {
    std::vector<std::string> a = {curl_path(), "-fsSL", "--connect-timeout", "8", "-A", std::string("MicroRPG/") + MRPG_VERSION,
                                  "-H", "Cache-Control: no-cache", "-o", out};
    if (small) { a.push_back("--max-time"); a.push_back("10"); }
    else { a.push_back("--speed-limit"); a.push_back("1"); a.push_back("--speed-time"); a.push_back("30"); } // port: STALL_SECONDS
    a.push_back(url);
    int rc = run_program(a, "", "", slot, mu);
#if !defined(_WIN32)
    if (rc == -1) {
        std::vector<std::string> w = {"wget", "-q", "-T", small ? "10" : "30", "-t", "1", "-O", out, url};
        rc = run_program(w, "", "", slot, mu);
    }
#endif
    return rc;
}

std::string host_of(const std::string& url) {
    size_t a = url.find("://");
    a = a == std::string::npos ? 0 : a + 3;
    size_t b = url.find('/', a);
    return url.substr(a, b == std::string::npos ? std::string::npos : b - a);
}

std::string exe_name() {
#if defined(_WIN32)
    return "MicroRPG.exe";
#else
    return "microrpg";
#endif
}
} // namespace

bool updates_enabled() {
    if (const char* off = std::getenv("MICRORPG_NO_UPDATE"); off && std::string(off) == "1") return false;
    if (const char* url = std::getenv("MICRORPG_UPDATE_URL"); url && *url) return true;
#if defined(MRPG_UPDATES)
    return true;
#else
    return false;
#endif
}

void GameUpdater::setup(const std::string& data) {
    dir = data + "/updates";
    std::error_code ec;
    fs::create_directories(dir, ec);
}

GameUpdater::View GameUpdater::view() const {
    std::lock_guard<std::mutex> lk(mu);
    View out = v;
    if (out.state == UpdState::Downloading && !part.empty()) {
        std::error_code ec;
        auto n = fs::file_size(part, ec);
        out.done = ec ? 0 : (long long)n;
    }
    return out;
}

void GameUpdater::set_state(UpdState s) {
    std::lock_guard<std::mutex> lk(mu);
    v.state = s;
}

void GameUpdater::fail(const std::string& msg) {
    std::lock_guard<std::mutex> lk(mu);
    v.error = msg;
    v.state = UpdState::Failed;
}

void GameUpdater::join() {
    if (th.joinable()) th.join();
}

void GameUpdater::stop() {
    {
        std::lock_guard<std::mutex> lk(mu);
        cancel = true;
        if (child) stop_program(child);
        for (long long c : check_slots)
            if (c) stop_program(c);
    }
    join();
}

void GameUpdater::wait() { join(); }

void GameUpdater::check(bool silent) {
    if (!updates_enabled() || dir.empty()) { set_state(UpdState::Off); return; }
    {
        std::lock_guard<std::mutex> lk(mu);
        if (busy || v.state == UpdState::Downloading || v.state == UpdState::Installing || v.state == UpdState::Restarting) return;
        busy = true;
        if (!silent) v.state = UpdState::Checking;
    }
    join();
    th = std::thread(&GameUpdater::run_check, this);
}

void GameUpdater::check_if_stale(double) {
    UpdState s;
    {
        std::lock_guard<std::mutex> lk(mu);
        s = v.state;
    }
    if ((s == UpdState::Current || s == UpdState::Offline) && now_s() - last_check > RECHECK_SECONDS) check(true);
}

void GameUpdater::run_check() {
    std::vector<UpdateMirror> ms = update_mirrors();
    std::vector<MirrorAnswer> answers(ms.size());
    std::vector<std::string> names;
    std::vector<long long>& slots = check_slots;
    {
        std::lock_guard<std::mutex> lk(mu);
        slots.assign(ms.size(), 0);
    }
    std::vector<std::thread> ts;
    long long stamp = (long long)std::time(nullptr);
    for (size_t i = 0; i < ms.size(); i++) {
        names.push_back(ms[i].name);
        ts.emplace_back([&, i] {
            std::string out = dir + "/manifest-" + std::to_string(i) + ".json";
            std::error_code ec;
            fs::remove(out, ec);
            // the query string asks the raw CDNs for a fresh copy
            int rc = fetch(ms[i].raw_url + "update/manifest.json?t=" + std::to_string(stamp), out, true, &slots[i], &mu);
            if (rc == 0) {
                if (parse_manifest7(read_file(out), answers[i].m)) answers[i].ok = true;
                else answers[i].error = "unreadable manifest";
            } else {
                answers[i].error = rc == -1 ? "curl is missing" : rc == 22 ? "no manifest" : rc == 6 ? "no internet (DNS)" :
                                   rc == 7 ? "can't connect" : rc == 28 ? "timed out" : "error " + std::to_string(rc);
            }
            fs::remove(out, ec);
        });
    }
    for (auto& t : ts) t.join();
    Manifest7 pending;
    bool has_pending = parse_manifest7(read_file(dir + "/pending.json"), pending);
    BootState bs;
    boot_state_parse(read_file(dir + "/state.json"), bs);
    UpdDecision d = update_decide(answers, names, has_pending, pending, MRPG_VERSION, bs.bad);
    std::error_code ec;
    if (d.remember) write_file(dir + "/pending.json", manifest7_json(d.m));
    if (d.forget) fs::remove(dir + "/pending.json", ec);
    std::lock_guard<std::mutex> lk(mu);
    busy = false;
    last_check = now_s();
    if (cancel) return;
    // a silent re-check never interrupts a download that started meanwhile
    if (v.state == UpdState::Downloading || v.state == UpdState::Installing || v.state == UpdState::Restarting) return;
    v.state = d.state;
    v.m = d.m;
    v.note = d.note;
    v.error = d.error;
    source = d.source;
}

void GameUpdater::install() {
    Manifest7 m;
    int src = 0;
    {
        std::lock_guard<std::mutex> lk(mu);
        if (busy || (v.state != UpdState::Needed && v.state != UpdState::Failed) || v.m.version.empty()) return;
        if (!v.m.files.count(update_platform())) return;
        busy = true;
        m = v.m;
        src = source < 0 ? 0 : source;
        v.error.clear();
        v.state = UpdState::Downloading;
        v.total = m.files[update_platform()].size;
        v.done = 0;
    }
    join();
    th = std::thread(&GameUpdater::run_install, this, m, src);
}

void GameUpdater::run_install(Manifest7 m, int src) {
    const UpdFile f = m.files[update_platform()];
    std::vector<UpdateMirror> ms = update_mirrors();
    std::vector<std::string> urls;
    // the forge that answered the check first, then the others (port: _order)
    if (src >= 0 && (size_t)src < ms.size()) urls.push_back(ms[(size_t)src].raw_url + "update/" + f.file);
    for (size_t i = 0; i < ms.size(); i++)
        if ((int)i != src) urls.push_back(ms[i].raw_url + "update/" + f.file);
    const std::string zip = dir + "/" + f.file;
    std::error_code ec;
    std::string why = "Download failed.";
    bool got = false;
    for (const std::string& url : urls) {
        {
            std::lock_guard<std::mutex> lk(mu);
            if (cancel) { busy = false; return; }
            v.from = host_of(url);
            part = zip + ".part";
        }
        fs::remove(zip + ".part", ec);
        int rc = fetch(url, zip + ".part", false, &child, &mu);
        if (rc == 0 && sha256_file(zip + ".part") == f.sha256) {
            fs::remove(zip, ec);
            fs::rename(zip + ".part", zip, ec);
            got = !ec;
            if (got) break;
            why = "Could not write " + zip + ".";
        } else {
            why = rc == 0 ? host_of(url) + " sent a file with the wrong checksum." :
                  rc == -1 ? "curl is missing, so MicroRPG cannot download." : host_of(url) + " could not send the file (error " + std::to_string(rc) + ").";
        }
        fs::remove(zip + ".part", ec);
    }
    {
        std::lock_guard<std::mutex> lk(mu);
        part.clear();
        if (cancel) { busy = false; return; }
    }
    if (!got) { fail(why); std::lock_guard<std::mutex> lk(mu); busy = false; return; }

    set_state(UpdState::Installing);
    const std::string fin = dir + "/" + m.version, tmp = fin + ".new";
    fs::remove_all(tmp, ec);
    ZipPack zp;
    bool ok = zp.open(zip) && zp.extract_all(tmp) && fs::exists(tmp + "/" + exe_name());
#if !defined(_WIN32)
    if (ok) fs::permissions(tmp + "/" + exe_name(), fs::perms::owner_all | fs::perms::group_read | fs::perms::group_exec |
                            fs::perms::others_read | fs::perms::others_exec, ec);
#endif
    if (ok) {
        fs::remove_all(fin, ec);
        fs::rename(tmp, fin, ec);
        ok = !ec;
    }
    fs::remove(zip, ec);
    if (!ok) {
        fs::remove_all(tmp, ec);
        fail("The update could not be unpacked into " + dir + ". Check the free disk space and press Update again.");
        std::lock_guard<std::mutex> lk(mu);
        busy = false;
        return;
    }
    BootState bs;
    boot_state_parse(read_file(dir + "/state.json"), bs);
    bs.version = m.version;
    bs.tries = 0;
    if (bs.bad == m.version) bs.bad.clear(); // installed again on purpose: one more chance
    if (!write_file(dir + "/state.json", boot_state_json(bs))) {
        fail("Could not write " + dir + "/state.json.");
        std::lock_guard<std::mutex> lk(mu);
        busy = false;
        return;
    }
    std::lock_guard<std::mutex> lk(mu);
    busy = false;
    v.state = UpdState::Restarting;
}

bool update_restart(int argc, char** argv) {
    // the executable the player started (update_boot.cpp keeps it in MRPG_BOOT_EXE); the AppImage file itself
    std::string exe;
    if (const char* ai = std::getenv("APPIMAGE"); ai && *ai) exe = ai;
    else if (const char* b = std::getenv("MRPG_BOOT_EXE"); b && *b) exe = b;
#if defined(_WIN32)
    if (exe.empty()) {
        char self[MAX_PATH] = {};
        DWORD n = GetModuleFileNameA(nullptr, self, MAX_PATH);
        if (n == 0 || n >= MAX_PATH) return false;
        exe.assign(self, n);
    }
    SetEnvironmentVariableA("MRPG_BOOTED", nullptr);
    SetEnvironmentVariableA("MRPG_BOOT_EXE", nullptr);
    std::string cmd = "\"" + exe + "\"";
    for (int i = 1; i < argc; i++) cmd += std::string(" \"") + argv[i] + "\"";
    STARTUPINFOA si{};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi{};
    if (!CreateProcessA(exe.c_str(), cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) return false;
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return true;
#else
    if (exe.empty()) {
        std::error_code ec;
        exe = fs::read_symlink("/proc/self/exe", ec).string();
        if (ec || exe.empty()) return false;
    }
    unsetenv("MRPG_BOOTED");
    unsetenv("MRPG_BOOT_EXE");
    std::vector<std::string> args = {exe};
    for (int i = 1; i < argc; i++) args.push_back(argv[i]);
    std::vector<char*> av;
    for (std::string& a : args) av.push_back(a.data());
    av.push_back(nullptr);
    pid_t pid = 0;
    return posix_spawn(&pid, exe.c_str(), nullptr, nullptr, av.data(), environ) == 0;
#endif
}
