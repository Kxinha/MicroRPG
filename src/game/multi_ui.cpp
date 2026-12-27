// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// port: main.gd _draw_multi, _draw_join, _my_addresses, _copy_ip, _paste_ip and the MULTI and JOIN keys.
// 7.0 talks over TCP (Godot used ENet over UDP), so the firewall line says TCP.
#include "multi_ui.h"

#include <algorithm>
#include <cmath>
#include <string>
#include "hud.h"
#include "menus.h"
#include "render_util.h"
#include "ui.h"

using namespace ui;

namespace {
const Color WARM{255, 184, 115, 255}; // Color(1.0, 0.72, 0.45)

std::string upper(std::string s) {
    for (char& c : s) c = (char)std::toupper((unsigned char)c);
    return s;
}

void info_box(Rectangle ib, const char* where, float w) {
    box(ib, gcol(0.12f, 0.08f, 0.03f, 0.85f), UI_GOLD, 6);
    t({ib.x + 12, ib.y + 20}, "LOCAL NETWORK ONLY", 13, UI_GOLD);
    t({ib.x + 12, ib.y + 41}, where, 12, UI_TEXT, w - 24);
    t({ib.x + 12, ib.y + 61}, "The host needs TCP port 7777 open in the firewall.", 12, WARM, w - 24);
}

void copy_ip(MultiUI& st, const std::string& ip) {
    if (ip.empty()) return;
    SetClipboardText(ip.c_str());
    st.copied_ip = ip;
    st.copied_t = GetTime();
}

void paste_ip(MultiUI& st) {
    const char* clip = GetClipboardText();
    std::string out = net_clean_addr(clip ? clip : "");
    if (out.empty()) st.error = "The clipboard has no address. Copy the host's IP first";
    else { st.addr = out; st.error.clear(); }
}

// port: _draw_join
int join_page(const CharRoster& roster, MultiUI& st, const Art& art, int sw, int sh) {
    bool ctrl = IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL);
    if (IsKeyPressed(KEY_ESCAPE)) { st.page = 0; st.error.clear(); return 0; }
    bool go = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER);
    if (IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE)) {
        if (ctrl) st.addr.clear();
        else if (!st.addr.empty()) st.addr.pop_back();
    }
    if (IsKeyPressed(KEY_DELETE)) st.addr.clear();
    if (ctrl && IsKeyPressed(KEY_V)) paste_ip(st);
    bool got_char = false;
    for (int c = GetCharPressed(); c > 0; c = GetCharPressed()) {
        got_char = true;
        if (!ctrl && st.addr.size() < 40 && c < 128 && (std::isalnum(c) || c == '.' || c == '-' || c == ':' || c == '_')) st.addr += (char)c;
    }
    if (!ctrl && !got_char && st.addr.size() < 40) {
        auto kp_hit = [](int k) { return IsKeyPressed(k) || IsKeyPressedRepeat(k); };
        for (int k = 0; k < 10 && st.addr.size() < 40; k++)
            if (kp_hit(KEY_KP_0 + k)) st.addr += (char)('0' + k);
        if (st.addr.size() < 40 && kp_hit(KEY_KP_DECIMAL)) st.addr += '.';
        if (st.addr.size() < 40 && kp_hit(KEY_KP_SUBTRACT)) st.addr += '-';
    }

    menu_back(art);
    Rectangle r{(float)sw * 0.5f - 250, (float)sh * 0.5f - 200, 500, 400};
    panel(r, "JOIN A GAME");
    float x = r.x + 24, w = r.width - 48, y = r.y;
    const RosterChar* rc = st.chosen(roster);
    t({x, y + 64}, "Joining as", 12, UI_DIM);
    t({x + 74, y + 64}, rc ? rc->name : std::string("a new hero"), 14, gcol(1.0f, 0.9f, 0.55f));
    t({x, y + 64}, "Change it in Multiplayer", 11, UI_DIM, w, 2);
    t({x, y + 92}, "HOST ADDRESS", 11, UI_DIM);
    Rectangle b{x, y + 100, w - 116, 40};
    box(b, gcol(0.03f, 0.04f, 0.07f), UI_BLUE, 6, 2);
    bool blink = (int)(GetTime() * 2.0) % 2 == 0;
    std::string shown = (st.addr.empty() ? std::string("26.12.34.56") : st.addr) + (blink ? "_" : "");
    float inner_w = b.width - 24.0f;
    float over = st.addr.empty() ? 0.0f : std::max(0.0f, tw(shown, 17) - inner_w);
    scissor({b.x + 4, b.y + 2, b.width - 8, b.height - 4});
    t({b.x + 12 - over, b.y + 26}, shown, 17, st.addr.empty() ? alpha(UI_DIM, 0.5f) : UI_TEXT);
    scissor_end();
    if (btn_text({x + w - 108, y + 100, 108, 40}, "^V", "Paste", false, UI_GOLD)) paste_ip(st);
    t({x, y + 158}, "IP or IP:port.  Ctrl+V pastes, Delete clears", 11, UI_DIM);
    if (btn_text({x, y + 170, w, 42}, "ENT", "Join", false, UI_GREEN, "connect & choose a saved hero or new (up to 6)")) go = true;
    if (!st.error.empty()) multiline({x, y + 234}, st.error, fs(15), w, 2, UI_RED);
    info_box({x, y + 266, w, 78}, "Same house, or a virtual LAN like Radmin VPN or ZeroTier.", w);
    t({x, r.y + r.height - 16}, "ESC back", 12, UI_DIM, w, 2);
    if (go) { // port: _join_go
        size_t a = st.addr.find_first_not_of(' '), e = st.addr.find_last_not_of(' ');
        st.addr = a == std::string::npos ? "" : st.addr.substr(a, e - a + 1);
        if (st.addr.empty()) { st.error = "Type or paste the host's address first"; return 0; }
        return 2;
    }
    return 0;
}
} // namespace

const RosterChar* MultiUI::chosen(const CharRoster& r) const {
    if (sel_char >= 0 && sel_char < (int)r.list.size()) return &r.list[(size_t)sel_char];
    int a = r.find(r.auto_cid);
    return a >= 0 ? &r.list[(size_t)a] : nullptr;
}

// port: _draw_multi
int draw_multi_screen(const CharRoster& roster, MultiUI& st, const Art& art, int sw, int sh) {
    if (st.page == 1) return join_page(roster, st, art, sw, sh);
    double now = GetTime();
    if (now - st.addr_t > 5.0) { st.addrs = net_local_addresses(); st.addr_t = now; }
    int act = 0;
    bool change = false;
    if (IsKeyPressed(KEY_ONE) || IsKeyPressed(KEY_H)) act = 1;
    if (IsKeyPressed(KEY_TWO) || IsKeyPressed(KEY_J)) { while (GetCharPressed() > 0) {} st.page = 1; st.error.clear(); return 0; }
    if (IsKeyPressed(KEY_N) || IsKeyPressed(KEY_TAB)) change = true;
    if (IsKeyPressed(KEY_C)) copy_ip(st, st.addrs.empty() ? "" : st.addrs[0].ip);
    if (IsKeyPressed(KEY_THREE) || IsKeyPressed(KEY_ESCAPE)) return -1;

    menu_back(art);
    Rectangle r{(float)sw * 0.5f - 260, (float)sh * 0.5f - 262, 520, 524};
    panel(r, "MULTIPLAYER");
    float x = r.x + 24, w = r.width - 48, y = r.y;
    // the character that plays: N or a click takes the next one of the roster
    t({x, y + 62}, roster.user.empty() ? std::string("YOUR CHARACTER") : "CHARACTER OF " + upper(roster.user), 11, UI_DIM);
    t({x, y + 62}, roster.list.empty() ? "" : "N or click to change", 11, UI_DIM, w, 2);
    Rectangle nb{x, y + 68, w, 38};
    btn(nb, false, UI_GOLD);
    if (clicked(nb)) change = true;
    const RosterChar* rc = st.chosen(roster);
    if (!rc) t({nb.x + 12, nb.y + 25}, "You choose one when you host or join (up to 6)", 14, UI_DIM);
    else {
        t({nb.x + 12, nb.y + 25}, rc->name, 17, class_color(rc->cls));
        t({nb.x, nb.y + 25}, rc->cls + " LV " + std::to_string(rc->lv) + (rc->cid == roster.auto_cid ? ", always" : ""), 12, UI_DIM, nb.width - 12, 2);
    }
    if (btn_text({x, y + 116, w, 46}, "1", "Host a game", false, UI_GREEN, "up to 6 heroes, you pick the mode")) act = 1;
    if (btn_text({x, y + 170, w, 46}, "2", "Join by IP", false, UI_BLUE, "type or paste the address")) { while (GetCharPressed() > 0) {} st.page = 1; st.error.clear(); }
    info_box({x, y + 228, w, 78}, "Works in the same house or on a virtual LAN like Radmin VPN or ZeroTier.", w);
    // the addresses of this PC, to send to friends
    t({x, y + 328}, "YOUR ADDRESS FOR FRIENDS (when you host)", 11, UI_DIM);
    if (st.addrs.empty()) t({x, y + 354}, "No network found on this PC", 13, UI_RED);
    for (size_t i = 0; i < st.addrs.size(); i++) {
        float ay = y + 336 + (float)i * 36;
        box({x, ay, w - 104, 30}, UI_CARD, UI_LINE, 5);
        t({x + 10, ay + 20}, st.addrs[i].ip, 15, UI_TEXT);
        t({x + 10, ay + 20}, st.addrs[i].label, 11, UI_BLUE, w - 124, 2);
        bool copied = st.copied_ip == st.addrs[i].ip && now - st.copied_t < 1.5;
        if (btn_text({x + w - 96, ay, 96, 30}, i == 0 ? "C" : "", copied ? "Copied" : "Copy", copied, UI_GREEN)) copy_ip(st, st.addrs[i].ip);
    }
    if (btn_text({x, r.y + r.height - 62, w, 36}, "ESC", "Back", false, UI_RED)) return -1;
    if (!st.error.empty()) t({r.x, r.y + r.height - 10}, st.error, 11, UI_RED, r.width, 1);
    if (change && !roster.list.empty()) {
        int cur = rc ? (int)(rc - roster.list.data()) : -1;
        st.sel_char = (cur + 1) % (int)roster.list.size();
    }
    return act;
}

// port: main.gd _draw_mp_slots
int draw_mp_slots(const SaveMeta metas[MAX_SLOTS], int sel, const std::string& error, const Art& art, int sw, int sh) {
    int hit = -1;
    menu_back(art);
    Rectangle r{(float)sw * 0.5f - 290, (float)sh * 0.5f - 206, 580, 412};
    panel(r, "HOST A GAME", UI_GREEN);
    t({r.x, r.y + 32}, "Multiplayer saves", 12, UI_DIM, r.width - 24, 2);
    for (int s = 1; s <= MAX_SLOTS; s++) {
        const SaveMeta& m = metas[s - 1];
        Rectangle b{r.x + 20, r.y + 52 + (float)(s - 1) * 100, 540, 92};
        btn(b, sel == s, UI_GREEN);
        if (clicked(b)) hit = s;
        key({b.x + 12, b.y + 37}, std::to_string(s));
        float x = b.x + 58;
        if (!m.ok) {
            t({x, b.y + 40}, "New game with friends", 16, UI_DIM);
            t({x, b.y + 62}, "Pick the mode. Every friend who joins is saved here too", 12, UI_DIM);
            continue;
        }
        std::string cls = m.cls.empty() ? std::string("Warrior") : m.cls;
        t({x, b.y + 26}, (m.name.empty() ? std::string("Host") : m.name) + "   " + cls + " LV " + std::to_string(m.lv), 16, class_color(cls));
        t({b.x, b.y + 26}, short_num(m.gold) + " G", 14, UI_GOLD, b.width - 16, 2);
        if (m.won) t({x, b.y + 48}, mode_name(m.mode) + " CLEARED, floor " + std::to_string(m.floor) + "   (pick it for a new game)", 13, UI_GOLD);
        else t({x, b.y + 48}, mode_name(m.mode) + ", floor " + std::to_string(m.floor) + (m.goal > 0 ? " of " + std::to_string(m.goal) : std::string()) + ", " + m.biome, 13, UI_TEXT);
        if (m.friends.empty()) { t({x, b.y + 72}, "No friends saved yet", 12, UI_DIM); continue; }
        std::string names;
        for (size_t i = 0; i < m.friends.size() && i < 3; i++) names += (i ? ",  " : "") + m.friends[i];
        if (m.friends.size() > 3) names += ",  +" + std::to_string(m.friends.size() - 3) + " more";
        t({x, b.y + 72}, "Friends   " + names, 12, UI_GREEN);
    }
    if (!error.empty()) t({r.x, r.y + r.height - 40}, error, 13, UI_RED, r.width, 1);
    t({r.x, r.y + r.height - 16}, "A saved game opens with its friends' heroes   |   Shift + 1, 2, 3 deletes   |   ESC back", 12, UI_DIM, r.width, 1);
    return hit;
}

// port: main.gd _draw_heroes: guest connects first, then picks one of their saved heroes on this host (up to 6) or creates a new one
int draw_heroes_screen(const std::string& addr, bool offers_in, const std::vector<HeroOffer>& offers,
                       int& sel, const std::string& error, const Art& art, int sw, int sh) {
    menu_back(art);
    if (!offers_in) {
        Rectangle r{(float)sw * 0.5f - 280, (float)sh * 0.5f - 105, 560, 210};
        panel(r, "JOIN A GAME", UI_GREEN);
        float x = r.x + 24, w = r.width - 48, y = r.y;
        int nd = 1 + ((int)(GetTime() * 2.5) % 3);
        std::string dots((size_t)nd, '.');
        t({x, y + 84}, "Connecting to " + (addr.empty() ? std::string("host") : addr) + dots, 16, UI_TEXT, w, 1);
        t({x, y + 110}, "Checking your saved heroes on this host (up to 6 slots)", 12, UI_DIM, w, 1);
        if (!error.empty()) t({x, y + 134}, error, 12, UI_RED, w, 1);
        if (btn_text({x, r.y + r.height - 56, w, 36}, "ESC", "Cancel", false, UI_RED) || IsKeyPressed(KEY_ESCAPE)) return -3;
        return -1;
    }

    int n = std::min((int)offers.size(), MAX_GUEST_HERO_SLOTS);
    bool can_new = n < MAX_GUEST_HERO_SLOTS;
    int max_sel = can_new ? n : std::max(0, n - 1);
    if (sel < 0) sel = 0;
    if (sel > max_sel) sel = max_sel;

    if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W)) sel = sel > 0 ? sel - 1 : max_sel;
    if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S)) sel = sel < max_sel ? sel + 1 : 0;

    int act = -1;
    bool shift = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
    for (int i = 0; i < n; i++) {
        if (IsKeyPressed(KEY_ONE + i)) act = shift ? (100 + i) : i;
    }
    if (can_new && IsKeyPressed(KEY_N)) act = -2;
    if (IsKeyPressed(KEY_ESCAPE)) act = -3;
    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) {
        if (sel < n) act = sel;
        else if (can_new) act = -2;
    }

    const float row_h = 46.0f, step = 50.0f;
    int rows = std::max(1, n);
    float panel_h = std::min((float)sh - 24.0f, 196.0f + (float)rows * step);
    Rectangle r{(float)sw * 0.5f - 280, (float)sh * 0.5f - panel_h * 0.5f, 560, panel_h};
    panel(r, "JOIN A GAME", UI_GREEN);
    float x = r.x + 24, w = r.width - 48, y = r.y;

    t({r.x, r.y + 32}, std::to_string(n) + " / " + std::to_string(MAX_GUEST_HERO_SLOTS) + " hero slots", 12, can_new ? UI_DIM : UI_GOLD, r.width - 24, 2);
    if (n > 0) t({x, y + 62}, "This host saved " + std::to_string(n) + (n == 1 ? " hero" : " heroes") + " of yours. Continue one or start fresh.", 12, UI_TEXT, w);
    else t({x, y + 62}, "No saved heroes on this host yet. Start your first hero!", 12, UI_TEXT, w);

    if (n == 0) {
        Rectangle eb{x, y + 72, w, row_h};
        box(eb, gcol(0.05f, 0.06f, 0.09f, 0.75f), UI_LINE, 6, 1);
        t({x, eb.y + 28}, "No heroes saved yet — click New hero below to choose your class", 13, UI_DIM, w, 1);
    }
    for (int i = 0; i < n; i++) {
        const HeroOffer& o = offers[(size_t)i];
        Color col = class_color(o.cls);
        Rectangle b{x, y + 72 + (float)i * step, w, row_h};
        if (hovered(b)) sel = i;
        btn(b, sel == i, col);
        if (clicked(b)) act = shift ? (100 + i) : i;
        key({b.x + 10, b.y + 14}, std::to_string(i + 1));
        draw_doll(art, o.cls, {b.x + 62, b.y + 23}, 32);
        t({b.x + 88, b.y + 20}, o.name + "   " + o.cls + " LV " + std::to_string(o.lv), 15, col);
        t({b.x + 88, b.y + 38}, "Best floor " + std::to_string(o.fl) + "   |   HP " + short_num(o.hp) + "/" + short_num(o.max_hp), 11, UI_DIM);
        t({b.x, b.y + 20}, short_num(o.gold) + " G", 13, UI_GOLD, b.width - 14, 2);
        t({b.x, b.y + 38}, "Continue", 11, UI_GREEN, b.width - 14, 2);
    }

    float ny = y + 72 + (float)rows * step + 6.0f;
    if (can_new) {
        Rectangle nb{x, ny, w, 38};
        if (hovered(nb)) sel = n;
        if (btn_text(nb, "N", "New hero", sel == n, UI_BLUE, "start from zero (slot " + std::to_string(n + 1) + " of " + std::to_string(MAX_GUEST_HERO_SLOTS) + ")"))
            act = -2;
    } else {
        Rectangle fb{x, ny, w, 36};
        box(fb, gcol(0.10f, 0.07f, 0.03f, 0.85f), UI_GOLD, 6, 1);
        t({fb.x, fb.y + 22}, "All 6 hero slots used   |   Hold Shift + 1..6 to delete a hero", 12, UI_GOLD, fb.width, 1);
    }

    if (!error.empty()) t({x, r.y + r.height - 68}, error, 12, UI_RED, w, 1);
    if (btn_text({x, r.y + r.height - 58, w, 34}, "ESC", "Leave", false, UI_RED)) act = -3;
    t({r.x, r.y + r.height - 11}, "1-6 continue   |   N new hero   |   Shift + 1-6 delete   |   ESC leave", 11, UI_DIM, r.width, 1);
    return act;
}

// port: chars.gd draw_welcome and key("WELCOME")
bool draw_welcome(std::string& name, const std::string& note, const Art& art, int sw, int sh) {
    bool go = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER);
    bool ctrl = IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL);
    if ((IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE)) && !name.empty()) {
        size_t i = name.size() - 1;
        while (i > 0 && ((unsigned char)name[i] & 0xC0) == 0x80) i--; // a whole letter, not a byte of it
        name.erase(i);
    }
    if (ctrl && IsKeyPressed(KEY_V)) {
        const char* clip = GetClipboardText();
        if (clip) name = CharRoster::clean_user(name + clip);
    }
    for (int cp = GetCharPressed(); cp > 0; cp = GetCharPressed()) {
        int n = 0;
        const char* u = CodepointToUTF8(cp, &n);
        if (!ctrl) name = CharRoster::clean_user(name + std::string(u, (size_t)n));
    }
    menu_back(art);
    Rectangle r{(float)sw * 0.5f - 250, (float)sh * 0.5f - 150, 500, 300};
    panel(r, "WELCOME TO MICRO RPG", UI_GOLD);
    float x = r.x + 28, w = r.width - 56;
    t({x, r.y + 70}, "What is your name, adventurer?", 16, UI_TEXT);
    t({x, r.y + 92}, "It shows in the online ranking. Asked only this once.", 12, UI_DIM);
    Rectangle nb{x, r.y + 108, w, 44};
    box(nb, Color{8, 10, 18, 255}, UI_GOLD, 6, 2);
    std::string blink = ((long)(GetTime() * 2.0) % 2 == 0) ? "_" : "";
    t({nb.x + 14, nb.y + 29}, name + blink, 20, Color{255, 230, 140, 255});
    int letters = 0;
    for (unsigned char c : name) if ((c & 0xC0) != 0x80) letters++;
    t({nb.x, nb.y + 29}, std::to_string(letters) + "/" + std::to_string(USER_NAME_MAX), 11, UI_DIM, nb.width - 12, 2);
    t({x, r.y + 176}, note.empty() ? "Letters, digits, _ - and . (3 to 16)" : note, 12, note.empty() ? UI_DIM : UI_RED);
    if (btn_text({x, r.y + r.height - 70, w, 42}, "ENTER", "Start", false, UI_GREEN)) go = true;
    return go;
}
