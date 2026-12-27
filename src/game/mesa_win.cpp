// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// See mesa_win.h. Its own file: windows.h and raylib.h cannot share one (zip_pack.cpp unpacks).
#include "mesa_win.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include "zip_pack.h"

namespace fs = std::filesystem;

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

namespace {
// mesa-dist-win 26.3.2 release-msvc (sha256 c84f03ab...0d08 of mesa3d-26.3.2-release-msvc.7z, checked against
// the GitHub release digest): opengl32.dll + libgallium_wgl.dll of x64 or x86, zipped by tools/make-mesa-zips.sh
const AudioPack MESA_X64{"mesa-26.3.2-x64.zip", "1320098d5575d972e4227e243e47f7a320dc32e2daab99c965b3ddf54c4216fc", 23019898,
                         "faster drawing for this PC", true};
const AudioPack MESA_X86{"mesa-26.3.2-x86.zip", "f449907540033bc4d1f6abe052698896fd63b0717e085a4c6a833eaf0920e67c", 19087750,
                         "faster drawing for this PC", true};
const char* MESA_VER = "26.3.2";

std::string ver_dir(const std::string& data) {
    return mesa_dir(data) + "/" + MESA_VER + (sizeof(void*) == 8 ? "-x64" : "-x86");
}
} // namespace

const AudioPack* mesa_pack() { return sizeof(void*) == 8 ? &MESA_X64 : &MESA_X86; }
std::string mesa_dir(const std::string& data) { return data + "/mesa"; }

bool mesa_bad(const std::string& data) {
    std::error_code ec;
    return fs::exists(mesa_dir(data) + "/bad.txt", ec);
}

void mesa_mark_bad(const std::string& data) {
    std::error_code ec;
    fs::create_directories(mesa_dir(data), ec);
    std::ofstream(mesa_dir(data) + "/bad.txt") << "Mesa " << MESA_VER << " could not open a window on this PC\n";
}

bool mesa_ready(const std::string& data) {
    std::error_code ec;
    const std::string d = ver_dir(data);
    return !mesa_bad(data) && fs::exists(d + "/opengl32.dll", ec) && fs::exists(d + "/libgallium_wgl.dll", ec);
}

bool mesa_unpack(const std::string& zip, const std::string& data) {
    std::error_code ec;
    const std::string d = ver_dir(data), tmp = d + ".new";
    fs::remove_all(tmp, ec);
    ZipPack z;
    bool ok = z.open(zip) && z.extract_all(tmp) && fs::exists(tmp + "/opengl32.dll", ec) && fs::exists(tmp + "/libgallium_wgl.dll", ec);
    if (ok) {
        fs::remove_all(d, ec);
        fs::rename(tmp, d, ec);
        ok = !ec;
    }
    fs::remove_all(tmp, ec);
    fs::remove(zip, ec);
    return ok && mesa_ready(data);
}

bool mesa_use(const std::string& data) {
    const char* on = std::getenv("MRPG_MESA");
    if (!on || std::string(on) != "1" || !mesa_ready(data)) return false;
    std::string d = ver_dir(data);
    for (char& c : d) if (c == '/') c = '\\';
    SetDllDirectoryA(d.c_str()); // before System32, where Windows' own opengl32.dll (OpenGL 1.1 at most) lives
    // llvmpipe: Mesa's first choice on a Basic Display Adapter is d3d12, which fails there (0x80070057)
    if (GetEnvironmentVariableA("GALLIUM_DRIVER", nullptr, 0) == 0) SetEnvironmentVariableA("GALLIUM_DRIVER", "llvmpipe");
    return true;
}

int mesa_relaunch(int argc, char** argv) {
    char self[MAX_PATH] = {};
    DWORD n = GetModuleFileNameA(nullptr, self, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) return -1;
    std::string exe(self, n);
    std::string cmd = "\"" + exe + "\"";
    for (int i = 1; i < argc; i++) cmd += std::string(" \"") + argv[i] + "\"";
    SetEnvironmentVariableA("MRPG_MESA", "1");
    STARTUPINFOA si{};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi{};
    BOOL ok = CreateProcessA(exe.c_str(), cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi);
    SetEnvironmentVariableA("MRPG_MESA", nullptr);
    if (!ok) return -1;
    CloseHandle(pi.hThread);
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess);
    return (int)code;
}
#else
const AudioPack* mesa_pack() { return nullptr; }
std::string mesa_dir(const std::string& data) { return data + "/mesa"; }
bool mesa_ready(const std::string&) { return false; }
bool mesa_bad(const std::string&) { return true; }
void mesa_mark_bad(const std::string&) {}
bool mesa_unpack(const std::string&, const std::string&) { return false; }
bool mesa_use(const std::string&) { return false; }
int mesa_relaunch(int, char**) { return -1; }
#endif
