// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// See update_ui.h.
#include "update_ui.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include "../core/net.h"
#include "ui.h"

using namespace ui;

std::string size_text(long long n) {
    char b[32];
    if (n >= 1048576) std::snprintf(b, sizeof b, "%.1f MB", (double)n / 1048576.0);
    else std::snprintf(b, sizeof b, "%lld KB", std::max(1LL, (n + 1023) / 1024));
    return b;
}

int draw_update(const Art& art, const GameUpdater::View& u, const std::string& version_line, int sw, int sh) {
    int act = UPD_NONE;
    const bool can_update = u.state == UpdState::Needed || u.state == UpdState::Failed;
    if (can_update && (IsKeyPressed(KEY_U) || IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER) || IsKeyPressed(KEY_SPACE)))
        act = UPD_INSTALL;
    if ((IsKeyPressed(KEY_Q) || IsKeyPressed(KEY_ESCAPE)) && u.state != UpdState::Installing && u.state != UpdState::Restarting)
        act = UPD_QUIT;
    menu_back(art);
    Rectangle r{(float)sw * 0.5f - 240, (float)sh * 0.5f - 180, 480, 360};
    std::string title = "UPDATE REQUIRED";
    if (u.state == UpdState::Checking) title = "CHECKING FOR UPDATES";
    else if (u.state == UpdState::Failed) title = "UPDATE FAILED";
    panel(r, title, u.state == UpdState::Failed ? UI_RED : UI_GOLD);
    float x = r.x + 28, w = r.width - 56, y = r.y + 72;
    if (u.state == UpdState::Checking) {
        t({x, y + 10}, "Asking GitHub and GitLab for the newest version.", 14, UI_TEXT, w);
        t({x, y + 34}, "This takes a second.", 13, UI_DIM, w);
        if (btn_text({x, r.y + r.height - 62, w, 40}, "Q", "Quit", false, UI_RED)) act = UPD_QUIT;
    } else if (can_update) {
        t({x, y}, "MicroRPG " + u.m.version + " is out. You have " + MRPG_VERSION + ".", 16, UI_TEXT, w);
        t({x, y + 22}, "Update to keep playing and to join friends.", 13, UI_DIM, w);
        long long size = 0;
        if (auto it = u.m.files.find(update_platform()); it != u.m.files.end()) size = it->second.size;
        t({x, y + 44}, std::string("New game build") + (size > 0 ? ", " + size_text(size) : ""), 13, UI_BLUE, w);
        float ny = y + 62;
        if (u.state == UpdState::Failed) {
            multiline({x, ny}, u.error, fs(15), w, 5, UI_RED);
        } else {
            for (size_t i = 0; i < std::min<size_t>(u.m.notes.size(), 4); i++) {
                int lines = multiline({x, ny}, "* " + u.m.notes[i], fs(14), w, 2, UI_TEXT);
                ny += line_h(fs(14)) * (float)std::max(1, lines) + 4;
            }
        }
        float bw = (w - 12) * 0.5f;
        if (btn_text({x, r.y + r.height - 62, bw, 40}, "U", u.state == UpdState::Failed ? "Try again" : "Update now", true, UI_GREEN))
            act = UPD_INSTALL;
        if (btn_text({x + bw + 12, r.y + r.height - 62, bw, 40}, "Q", "Quit", false, UI_RED)) act = UPD_QUIT;
    } else if (u.state == UpdState::Downloading) {
        t({x, y + 10}, "Downloading MicroRPG " + u.m.version + " from " + u.from, 14, UI_TEXT, w);
        float ratio = u.total > 0 ? std::clamp((float)u.done / (float)u.total, 0.0f, 1.0f) : 0.0f;
        std::string lbl = size_text(u.done) + (u.total > 0 ? " of " + size_text(u.total) : "");
        bar({x, y + 34, w, 20}, ratio, UI_GREEN, lbl);
        t({x, y + 82}, "The file is checked (SHA-256) before it is used.", 12, UI_DIM, w);
    } else if (u.state == UpdState::Installing) {
        t({x, y + 10}, "Installing the new build.", 15, UI_TEXT, w);
    } else if (u.state == UpdState::Restarting) {
        t({x, y + 10}, "Update installed. Restarting MicroRPG.", 15, UI_GREEN, w);
    }
    to({0, (float)sh - 10}, version_line, 11, UI_DIM, (float)sw - 10, 2);
    return act;
}
