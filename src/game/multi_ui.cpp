#include "multi_ui.h"
#include "menus.h"

#include <algorithm>
#include <cstdio>
#include <string>

namespace {
const Color UI_BG{15, 14, 18, 245}, UI_CARD{26, 24, 32, 245}, UI_HOVER{48, 42, 34, 250}, UI_LINE{82, 69, 51, 255};
const Color UI_TEXT{242, 237, 224, 255}, UI_DIM{168, 158, 140, 255};
const Color UI_GOLD{255, 209, 82, 255}, UI_GREEN{102, 235, 140, 255}, UI_RED{255, 102, 107, 255}, UI_BLUE{110, 180, 255, 255};

void txt(float x, float y, const std::string& s, int sz, Color c, float w = -1, int al = 0) {
    int tw = MeasureText(s.c_str(), sz);
    float tx = (w > 0 && al == 1) ? x + (w - (float)tw) * 0.5f : (w > 0 && al == 2) ? x + w - (float)tw : x;
    DrawText(s.c_str(), (int)tx, (int)y, sz, c);
}
bool hovered(Rectangle r) { return CheckCollisionPointRec(GetMousePosition(), r); }
bool clicked(Rectangle r) { return hovered(r) && IsMouseButtonReleased(MOUSE_BUTTON_LEFT); }
void box(Rectangle r, Color bg, Color line, float rad = 5, float bw = 1) {
    float k = std::min(1.0f, rad * 2.0f / std::max(1.0f, std::min(r.width, r.height)));
    if (bg.a) DrawRectangleRounded(r, k, 4, bg);
    if (line.a) DrawRectangleRoundedLinesEx(r, k, 4, bw, line);
}
} // namespace

int draw_multi_screen(CharRoster& roster, MultiUI& ui, const NetSession& net, int sw, int sh) {
    if (IsKeyPressed(KEY_ESCAPE)) {
        if (ui.edit_ip) { ui.edit_ip = false; return 0; }
        return -1;
    }
    if (ui.edit_ip) {
        int ch = GetCharPressed();
        while (ch > 0) {
            if (((ch >= '0' && ch <= '9') || ch == '.') && ui.ip.size() < 20) ui.ip.push_back((char)ch);
            ch = GetCharPressed();
        }
        if (IsKeyPressed(KEY_BACKSPACE) && !ui.ip.empty()) ui.ip.pop_back();
        if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) ui.edit_ip = false;
    }

    constexpr float W = 680.0f, H = 480.0f;
    Rectangle r{(float)sw * 0.5f - W * 0.5f, (float)sh * 0.5f - H * 0.5f, W, H};
    box(r, UI_BG, UI_BLUE, 6, 2);
    txt(r.x + 18, r.y + 14, "MULTIPLAYER   LAN CO-OP", 20, UI_BLUE);
    txt(r.x, r.y + 18, std::string("Version ") + MRPG_VERSION, 12, UI_DIM, W - 18, 2);

    // Left: Character Roster
    float lx = r.x + 18, ly = r.y + 56, lw = 300;
    txt(lx, ly, "CHARACTER ROSTER (up to 6)", 11, UI_DIM);
    for (size_t i = 0; i < roster.list.size(); i++) {
        const RosterChar& rc = roster.list[i];
        Rectangle cb{lx, ly + 18 + (float)i * 44, lw, 38};
        bool on = ((int)i == ui.sel_char);
        box(cb, (on || hovered(cb)) ? UI_HOVER : UI_CARD, on ? UI_GOLD : UI_LINE, 5, on ? 1.5f : 1.0f);
        txt(cb.x + 10, cb.y + 6, rc.name, 13, UI_TEXT);
        char sub[48];
        std::snprintf(sub, sizeof sub, "%s  LV %d  F%d", rc.cls.c_str(), rc.lv, rc.fl);
        txt(cb.x + 10, cb.y + 22, sub, 10, class_color(rc.cls));
        if (clicked(cb)) ui.sel_char = (int)i;
    }
    if ((int)roster.list.size() < CHARS_MAX) {
        Rectangle nb{lx, ly + 18 + (float)roster.list.size() * 44, lw, 36};
        box(nb, hovered(nb) ? UI_HOVER : UI_CARD, UI_GREEN, 5);
        txt(nb.x, nb.y + 11, "+ Create Warrior", 12, UI_GREEN, lw, 1);
        if (clicked(nb)) {
            std::string nm = "Hero" + std::to_string(roster.list.size() + 1);
            roster.create(nm, "Warrior");
            ui.sel_char = std::max(0, (int)roster.list.size() - 1);
        }
    }

    // Right: Host / Join LAN controls
    float rx = r.x + 340, ry = r.y + 56, rw = 320;
    txt(rx, ry, "HOST A LAN GAME", 11, UI_GOLD);
    Rectangle hb{rx, ry + 18, rw, 48};
    box(hb, hovered(hb) ? UI_HOVER : UI_CARD, UI_GOLD, 6, 1.5f);
    txt(hb.x + 14, hb.y + 8, "Host LAN Game (Port 7777)", 14, UI_GOLD);
    txt(hb.x + 14, hb.y + 28, "Authoritative host, 20 Hz snapshot sync", 10, UI_DIM);
    if (clicked(hb) || (!ui.edit_ip && IsKeyPressed(KEY_H))) return 1;

    txt(rx, ry + 92, "JOIN A LAN HOST", 11, UI_BLUE);
    Rectangle ipb{rx, ry + 110, rw, 34};
    box(ipb, ui.edit_ip ? UI_HOVER : UI_CARD, ui.edit_ip ? UI_BLUE : UI_LINE, 5, ui.edit_ip ? 1.5f : 1.0f);
    txt(ipb.x + 10, ipb.y + 10, "Host IP:  " + ui.ip + (ui.edit_ip ? "_" : ""), 13, UI_TEXT);
    if (clicked(ipb)) ui.edit_ip = !ui.edit_ip;

    Rectangle jb{rx, ry + 154, rw, 48};
    box(jb, hovered(jb) ? UI_HOVER : UI_CARD, UI_BLUE, 6, 1.5f);
    txt(jb.x + 14, jb.y + 8, "Join LAN Game", 14, UI_BLUE);
    txt(jb.x + 14, jb.y + 28, "Click IP box above to edit address", 10, UI_DIM);
    if (clicked(jb) || (!ui.edit_ip && IsKeyPressed(KEY_J))) return 2;

    std::string msg = !net.error.empty() ? net.error : (!ui.note.empty() ? ui.note : net.status);
    if (!msg.empty()) txt(rx, ry + 220, msg, 12, !net.error.empty() ? UI_RED : UI_GREEN);

    Rectangle back{r.x + W * 0.5f - 90.0f, r.y + H - 40.0f, 180.0f, 28.0f};
    box(back, hovered(back) ? Color{60, 26, 26, 245} : UI_CARD, UI_RED, 5, 1.5f);
    txt(back.x, back.y + 7.0f, "ESC   Back", 13, UI_RED, back.width, 1);
    if (clicked(back)) return -1;
    return 0;
}
