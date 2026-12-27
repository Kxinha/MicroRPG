// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// See soft_twin.h. Its own file: windows.h and raylib.h cannot share one.
#include "soft_twin.h"

#if defined(_WIN32) && !defined(MRPG_SOFTWARE)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string>

int run_software_twin(int argc, char** argv) {
    char self[MAX_PATH] = {};
    DWORD n = GetModuleFileNameA(nullptr, self, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) return -1;
    std::string exe(self, n);
    size_t cut = exe.find_last_of("\\/");
    exe = (cut == std::string::npos ? std::string() : exe.substr(0, cut + 1)) + "MicroRPG-software.exe";
    if (GetFileAttributesA(exe.c_str()) == INVALID_FILE_ATTRIBUTES) return -1;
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
}
#else
int run_software_twin(int, char**) { return -1; }
#endif
