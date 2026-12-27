// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Runs every TEST. Usage: microrpg_tests [part of a test name]
#include <cstring>
#include "check.h"

int main(int argc, char** argv) {
    int ran = 0;
    for (auto& t : all_tests()) {
        if (argc > 1 && !std::strstr(t.name, argv[1])) continue;
        int before = failures();
        t.fn();
        std::printf("%s %s\n", failures() == before ? "ok  " : "FAIL", t.name);
        ran++;
    }
    std::printf("\n%d tests, %d failures\n", ran, failures());
    return failures() == 0 ? 0 : 1;
}
