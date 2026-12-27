// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// port: online.gd's HTTPRequest nodes, with curl (or wget) doing the HTTPS. No Raylib here.
#include "online_net.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <system_error>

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

namespace {
std::string read_some(const std::string& path, size_t max) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return "";
    std::string s(max, '\0');
    f.read(s.data(), (std::streamsize)max);
    s.resize((size_t)f.gcount());
    return s;
}

#if !defined(_WIN32)
// wget -S prints every answer's status line ("  HTTP/1.1 400 Bad Request") on stderr: the last one counts
int wget_status(const std::string& log) {
    int code = 0;
    std::istringstream in(log);
    std::string line;
    while (std::getline(in, line)) {
        size_t p = line.find("HTTP/");
        if (p == std::string::npos) continue;
        size_t sp = line.find(' ', p);
        if (sp != std::string::npos) code = std::atoi(line.c_str() + sp + 1);
    }
    return code;
}
#endif
} // namespace

void OnlineNet::start(const std::string& d) {
    if (running) return;
    running = true;
    dir = d;
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    th = std::thread(&OnlineNet::work, this);
}

void OnlineNet::send(const OnlineReq& r) {
    if (!running) return;
    {
        std::lock_guard<std::mutex> lk(mu);
        todo.push_back(r);
    }
    cv.notify_all();
}

bool OnlineNet::take(OnlineAnswer& out) {
    std::lock_guard<std::mutex> lk(mu);
    if (done.empty()) return false;
    out = std::move(done.front());
    done.pop_front();
    return true;
}

void OnlineNet::stop() {
    if (!running) return;
    {
        std::lock_guard<std::mutex> lk(mu);
        cancel = true;
        if (child) stop_program(child);
    }
    cv.notify_all();
    if (th.joinable()) th.join();
    running = false;
}

void OnlineNet::work() {
    for (;;) {
        OnlineReq r;
        {
            std::unique_lock<std::mutex> lk(mu);
            cv.wait(lk, [this] { return cancel || !todo.empty(); });
            if (cancel) return;
            r = todo.front();
            todo.pop_front();
        }
        OnlineAnswer a = run(r, dir, &child, &mu);
        std::lock_guard<std::mutex> lk(mu);
        if (cancel) return;
        done.push_back(std::move(a));
    }
}

OnlineAnswer OnlineNet::run(const OnlineReq& r, const std::string& dir, long long* child_slot, std::mutex* m) {
    OnlineAnswer a;
    a.req = r;
    const std::string in = dir + "/online-req.json", out = dir + "/online-ans.json", code = dir + "/online-code.txt";
    std::error_code ec;
    std::filesystem::remove(out, ec);
    if (r.post) {
        std::ofstream f(in, std::ios::binary | std::ios::trunc);
        f << r.body;
    }
#if defined(_WIN32)
    // C:\Windows\System32\curl.exe (SysWOW64 for the 32-bit game), never a curl.exe from the current folder
    char sys[MAX_PATH] = {};
    UINT n = GetSystemDirectoryA(sys, MAX_PATH);
    std::string curl = (n > 0 && n < MAX_PATH) ? std::string(sys, n) + "\\curl.exe" : "curl.exe";
#else
    std::string curl = "curl";
#endif
    std::vector<std::string> args = {curl, "-sS", "-o", out, "-w", "%{http_code}", "--connect-timeout", "8", "--max-time", "10",
                                     "--max-filesize", std::to_string(ONLINE_BODY_MAX)};
    if (r.post) {
        args.insert(args.end(), {"-X", "POST", "-H", "Content-Type: application/json", "--data-binary", "@" + in});
    }
    args.push_back(r.url);
    int rc = run_program(args, code, "", child_slot, m);
    if (rc >= 0) {
        a.code = std::atoi(read_some(code, 16).c_str());
        a.reached = a.code > 0; // curl writes 000 when no server answered
    }
#if !defined(_WIN32)
    else { // no curl: wget, which tells the status with -S on stderr
        std::vector<std::string> w = {"wget", "-q", "-S", "-T", "8", "-t", "1", "-O", out};
        if (r.post) { w.push_back("--header=Content-Type: application/json"); w.push_back("--post-file=" + in); }
        w.push_back(r.url);
        if (run_program(w, "", code, child_slot, m) >= 0) {
            a.code = wget_status(read_some(code, 8192));
            a.reached = a.code > 0;
        }
    }
#endif
    if (a.reached && a.code == 200) a.body = read_some(out, ONLINE_BODY_MAX + 1);
    std::filesystem::remove(in, ec);
    std::filesystem::remove(out, ec);
    std::filesystem::remove(code, ec);
    return a;
}

#if defined(_WIN32)
void stop_program(long long child) { TerminateProcess((HANDLE)(intptr_t)child, 1); }

int run_program(const std::vector<std::string>& args, const std::string& out_file, const std::string& err_file,
                long long* child_slot, std::mutex* m) {
    std::string cmd;
    for (const std::string& x : args) {
        if (!cmd.empty()) cmd += ' ';
        cmd += '"' + x + '"';
    }
    SECURITY_ATTRIBUTES sa{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
    auto open_w = [&](const std::string& f) {
        return CreateFileA(f.empty() ? "NUL" : f.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa,
                           f.empty() ? OPEN_EXISTING : CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    };
    HANDLE hin = CreateFileA("NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    HANDLE hout = open_w(out_file), herr = open_w(err_file);
    STARTUPINFOA si{};
    si.cb = sizeof si;
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = hin; si.hStdOutput = hout; si.hStdError = herr;
    PROCESS_INFORMATION pi{};
    BOOL ok = CreateProcessA(args[0].c_str(), cmd.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
    for (HANDLE h : {hin, hout, herr}) if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    if (!ok) return -1;
    CloseHandle(pi.hThread);
    if (child_slot && m) {
        std::lock_guard<std::mutex> lk(*m);
        *child_slot = (long long)(intptr_t)pi.hProcess;
    }
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    if (child_slot && m) {
        std::lock_guard<std::mutex> lk(*m);
        *child_slot = 0;
    }
    CloseHandle(pi.hProcess);
    return (int)code;
}
#else
void stop_program(long long child) { kill((pid_t)child, SIGTERM); }

int run_program(const std::vector<std::string>& args, const std::string& out_file, const std::string& err_file,
                long long* child_slot, std::mutex* m) {
    std::vector<std::string> copy = args;
    std::vector<char*> argv;
    for (std::string& a : copy) argv.push_back(a.data());
    argv.push_back(nullptr);
    posix_spawn_file_actions_t fa;
    posix_spawn_file_actions_init(&fa);
    posix_spawn_file_actions_addopen(&fa, 0, "/dev/null", O_RDONLY, 0);
    posix_spawn_file_actions_addopen(&fa, 1, out_file.empty() ? "/dev/null" : out_file.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
    posix_spawn_file_actions_addopen(&fa, 2, err_file.empty() ? "/dev/null" : err_file.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
    pid_t pid = 0;
    int err = posix_spawnp(&pid, argv[0], &fa, nullptr, argv.data(), environ);
    posix_spawn_file_actions_destroy(&fa);
    if (err != 0) return -1;
    if (child_slot && m) {
        std::lock_guard<std::mutex> lk(*m);
        *child_slot = pid;
    }
    int st = 0;
    while (waitpid(pid, &st, 0) < 0 && errno == EINTR) {}
    if (child_slot && m) {
        std::lock_guard<std::mutex> lk(*m);
        *child_slot = 0;
    }
    if (WIFEXITED(st) && WEXITSTATUS(st) == 127) return -1; // the shell way of saying "not found"
    return WIFEXITED(st) ? WEXITSTATUS(st) : 128;
}
#endif
