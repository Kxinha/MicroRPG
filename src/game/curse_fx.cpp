// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// port: hud_fx.gd curse animations (watch, draw_world, draw_screen, _bleed) + the 7.4 scares.
#include "curse_fx.h"

#include <algorithm>
#include <cmath>
#include "audio.h"
#include "render_util.h"

namespace {
constexpr float BOUND_T = 2.6f; // port: hud_fx.gd BOUND_T, FLY_AT, FLY_T
constexpr float FLY_AT = 0.45f, FLY_T = 0.75f;
constexpr float TAU_F = 6.2831853f;

bool is_wish(const std::string& k) { return k == "deathwish" || k == "lifeless"; }
int until_floor(const World& w) { return (w.floor_num / 10) * 10 + 10; }
float hash01(int i) { uint32_t h = (uint32_t)i * 2654435761u; h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; return (float)(h & 0xFFFF) / 65535.0f; }

// port: _bleed, Death Wish: the screen floods red, the edges stay bloody, two heartbeats; then embers rise
void bleed_hell(int sw, int sh, float t) {
    const float W = (float)sw, H = (float)sh;
    if (t < 1.6f) {
        float a = 1.0f - t / 1.6f;
        ui::dot(ui::DOT_SOLID, {0, 0, W, H}, gcol(0.55f, 0.0f, 0.02f, 0.55f * a * a));
        float beat = std::max(0.0f, 1.0f - std::fabs(t - 0.12f) * 7.0f) + std::max(0.0f, 1.0f - std::fabs(t - 0.5f) * 7.0f) * 0.7f;
        float edge = 0.5f * a + 0.35f * beat;
        for (int i = 0; i < 10; i++) {
            float d = (float)(i + 1) * std::min(W, H) * 0.018f;
            Color c = gcol(0.35f, 0.0f, 0.0f, edge * (1.0f - (float)i / 10.0f) * 0.32f);
            ui::dot(ui::DOT_SOLID, {0, 0, W, d}, c); ui::dot(ui::DOT_SOLID, {0, H - d, W, d}, c);
            ui::dot(ui::DOT_SOLID, {0, 0, d, H}, c); ui::dot(ui::DOT_SOLID, {W - d, 0, d, H}, c);
        }
    }
    if (t < BOUND_T) { // fire licks up from the bottom of the screen
        float a = std::clamp(std::min(t * 5.0f, (BOUND_T - t) * 1.5f), 0.0f, 1.0f);
        ui::grad({0, H * 0.6f, W, H * 0.4f}, gcol(1.0f, 0.28f, 0.02f, 0.0f), gcol(1.0f, 0.28f, 0.02f, 0.42f * a));
        for (int i = 0; i < 40; i++) {
            float u = std::fmod(t * (0.45f + 0.35f * hash01(i)) + hash01(i + 99), 1.0f);
            float x = W * hash01(i + 7) + std::sin(t * 3.0f + (float)i) * 14.0f;
            float y = H * (1.02f - u * 0.75f);
            ui::glow({x, y}, 9.0f * (1.0f - u) + 3.0f, gcol(1.0f, 0.55f + 0.35f * u, 0.12f, a * (1.0f - u)));
        }
    }
}

// Lifeless Void: the dark eats the screen from its edges toward the hero, violet cracks of light run
// along it and specks of light fall into the middle; it lets go after two seconds
void swallow_void(int sw, int sh, float t) {
    const float W = (float)sw, H = (float)sh;
    if (t > BOUND_T) return;
    float in = std::clamp(t / 0.35f, 0.0f, 1.0f), out = std::clamp((BOUND_T - t) / 0.9f, 0.0f, 1.0f);
    float a = in * out;
    if (t < 0.25f) ui::dot(ui::DOT_SOLID, {0, 0, W, H}, gcol(0.85f, 0.75f, 1.0f, 0.45f * (1.0f - t / 0.25f))); // a white blink first
    ui::dot(ui::DOT_SOLID, {0, 0, W, H}, gcol(0.02f, 0.0f, 0.05f, 0.28f * a));
    float reach = std::min(W, H) * (0.12f + 0.2f * a); // the dark frame grows
    for (int i = 0; i < 12; i++) {
        float d = reach * (float)(i + 1) / 12.0f;
        Color c = gcol(0.0f, 0.0f, 0.0f, a * 0.09f);
        ui::dot(ui::DOT_SOLID, {0, 0, W, d}, c); ui::dot(ui::DOT_SOLID, {0, H - d, W, d}, c);
        ui::dot(ui::DOT_SOLID, {0, 0, d, H}, c); ui::dot(ui::DOT_SOLID, {W - d, 0, d, H}, c);
    }
    const Vector2 mid{W * 0.5f, H * 0.5f};
    for (int i = 0; i < 6; i++) { // cracks: jagged violet lines from the edge inward
        float ang = (float)i * TAU_F / 6.0f + 0.4f;
        Vector2 p{mid.x + std::cos(ang) * W * 0.75f, mid.y + std::sin(ang) * H * 0.75f};
        float len = std::min(W, H) * 0.35f * a;
        for (int s = 0; s < 6; s++) {
            float j = (hash01(i * 13 + s) - 0.5f) * 0.9f;
            Vector2 q{p.x - std::cos(ang + j) * len / 6.0f, p.y - std::sin(ang + j) * len / 6.0f};
            DrawLineEx(p, q, 2.0f * ui::S, gcol(0.75f, 0.45f, 1.0f, 0.8f * a));
            p = q;
        }
    }
    for (int i = 0; i < 36; i++) { // light falling into the middle
        float u = std::fmod(t * (0.5f + 0.4f * hash01(i)) + hash01(i + 50), 1.0f);
        float ang = TAU_F * hash01(i + 3) + u * 1.5f;
        float r = std::max(W, H) * 0.6f * (1.0f - u);
        ui::circ({mid.x + std::cos(ang) * r, mid.y + std::sin(ang) * r * 0.7f}, 2.6f * (1.0f - u) + 0.8f, gcol(0.9f, 0.8f, 1.0f, a * (0.3f + 0.7f * u)));
    }
}

void banner(float y, float W, Color line, const std::string& title, Color tcol, const std::string& sub, Color scol, float a) {
    ui::dot(ui::DOT_SOLID, {0, y - 36, W, 70}, gcol(0.06f, 0.0f, 0.1f, 0.62f * a));
    ui::dot(ui::DOT_SOLID, {0, y - 36, W, 2}, ui::alpha(line, 0.8f * a));
    ui::dot(ui::DOT_SOLID, {0, y + 32, W, 2}, ui::alpha(line, 0.8f * a));
    ui::title({0, y}, title, 28, ui::alpha(tcol, a), W, 1);
    ui::to({0, y + 23}, sub, 14, ui::alpha(scol, a), W, 1);
}
} // namespace

void CurseFx::reset() {
    seen.clear(); seen_ok = false; anims.clear(); sigils.clear(); lift_t = -99.0; shake_until = 0.0;
}

void CurseFx::watch(const World& w, float hx, float hy, GameAudio* audio) {
    for (const Item& it : w.items) {
        if (it.k != 'K') continue;
        bool known = false;
        for (auto& s : sigils) if (s.first == it.mk) { s.second = {it.x, it.y}; known = true; }
        if (!known) sigils.push_back({it.mk, {it.x, it.y}});
    }
    if (!seen_ok) { seen = w.curses; seen_ok = true; return; }
    const double now = GetTime();
    for (const std::string& k : w.curses) {
        if (std::find(seen.begin(), seen.end(), k) != seen.end()) continue;
        CurseInfo ci = curse_info(k);
        if (!ci.known) continue;
        Vector2 at{hx, hy};
        for (auto& s : sigils) if (s.first == k) at = s.second;
        double t0 = now; // curses bound together play one after the other
        for (const Anim& o : anims) t0 = std::max(t0, o.t0 + (double)BOUND_T * 0.7);
        anims.push_back({k, t0, at.x, at.y});
        bool wish = is_wish(k);
        shake_until = std::max(shake_until, now + (wish ? 0.7 : 0.35));
        shake_amp = std::max(wish ? 9.0f : 4.0f, now < shake_until ? shake_amp : 0.0f);
        if (audio) audio->curse_bound(k, ci.is_void, wish);
    }
    if (w.curses.empty() && !seen.empty() && w.is_safe) {
        lift_t = now + 2.8; // after the floor banner of the sanctuary
        lift_n = 0;
        for (const std::string& q : seen) if (!is_wish(q)) lift_n++;
    }
    if (!w.is_safe) sigils.clear();
    seen = w.curses;
    anims.erase(std::remove_if(anims.begin(), anims.end(), [&](const Anim& a) { return now - a.t0 >= (double)BOUND_T; }), anims.end());
}

Vector2 CurseFx::shake() const {
    const double now = GetTime();
    if (now >= shake_until) return {0, 0};
    float k = (float)(shake_until - now) / 0.7f, a = shake_amp * std::min(1.0f, k);
    return {std::sin((float)now * 71.0f) * a, std::cos((float)now * 53.0f) * a * 0.7f};
}

// port: hud_fx.gd draw_world, the shockwave out of the sigil
void CurseFx::draw_world(const World& w, const Art& art, const View& v) const {
    if (anims.empty()) return;
    const double now = GetTime();
    const float T = v.tile();
    const Pen P{w, art, v, T / 36.0f, T, w.time_s};
    for (const Anim& a : anims) {
        float t = (float)(now - a.t0);
        if (t < 0.0f || t > 1.1f) continue;
        CurseInfo ci = curse_info(a.k);
        Color ac = curse_col(a.k, ci.is_void);
        Vector2 c = P.at(a.x, a.y);
        float k = t / 1.1f;
        for (int j = 0; j < 3; j++) {
            float kk = std::clamp(k * 1.4f - (float)j * 0.18f, 0.0f, 1.0f);
            if (kk <= 0.0f) continue;
            P.ring(c, 20.0f + kk * 300.0f, ui::alpha(ui::mix(ac, WHITE, 0.2f * (float)j), (1.0f - kk) * 0.8f), 6.0f - (float)j * 1.5f);
        }
        P.glow(c, 40.0f + k * 90.0f, ui::alpha(ac, 0.7f * (1.0f - k)));
        for (int i = 0; i < 12; i++) { // dark sparks flung out
            float ang = (float)i * TAU_F / 12.0f + (float)(a.k.size() % 7);
            float d = 18.0f + k * 150.0f * (0.7f + 0.3f * std::sin((float)i * 3.1f));
            P.circ({c.x + std::cos(ang) * d * P.k, c.y + std::sin(ang) * d * P.k}, 3.5f * (1.0f - k), gcol(0.85f, 0.55f, 1.0f, 1.0f - k));
        }
    }
}

// port: hud_fx.gd draw_screen, the flash, the glyph that rises and flies up, the banner
void CurseFx::draw_screen(const World& w, const View& v, int sw, int sh) const {
    const double now = GetTime();
    const float W = (float)sw, H = (float)sh;
    for (const Anim& a : anims) {
        float t = (float)(now - a.t0);
        if (t < 0.0f) continue;
        CurseInfo ci = curse_info(a.k);
        Color ac = curse_col(a.k, ci.is_void);
        bool wish = is_wish(a.k);
        if (a.k == "deathwish") bleed_hell(sw, sh, t);
        else if (a.k == "lifeless") swallow_void(sw, sh, t);
        else if (t < 0.5f) {
            ui::dot(ui::DOT_SOLID, {0, 0, W, H}, ci.is_void ? gcol(0.03f, 0.0f, 0.08f, 0.5f * (1.0f - t / 0.5f)) : gcol(0.5f, 0.03f, 0.03f, 0.25f * (1.0f - t / 0.5f)));
            if (t < 0.3f) // the picture tears for a moment
                for (int i = 0; i < 5; i++) {
                    float y = H * hash01(i + (int)(t * 40.0f) * 7);
                    ui::dot(ui::DOT_SOLID, {0, y, W, 3.0f + 6.0f * hash01(i + 31)}, ui::alpha(ac, 0.35f * (1.0f - t / 0.3f)));
                }
        }
        Vector2 from = v.to_screen(a.x, a.y);
        from.y -= 16.0f * v.zoom;
        const Vector2 to{W * 0.5f, 70.0f};
        const char* gl = curse_glyph(a.k);
        Color gcl = ui::mix(ac, WHITE, 0.35f);
        if (t < FLY_AT) { // the glyph rises out of the sigil, big
            float u = t / FLY_AT;
            Vector2 p{from.x, from.y - 40.0f * u};
            ui::glow(p, 46.0f, ui::alpha(ac, 0.6f));
            glyph(ci.is_void ? "skull" : gl, p, 12.0f + 12.0f * u, gcl);
        } else if (t < FLY_AT + FLY_T) { // then flies up to the curse row
            float u = (t - FLY_AT) / FLY_T, e = 1.0f - std::pow(1.0f - u, 3.0f);
            Vector2 p0{from.x, from.y - 40.0f};
            Vector2 p{p0.x + (to.x - p0.x) * e, p0.y + (to.y - p0.y) * e - 60.0f * std::sin(3.14159265f * e)};
            ui::glow(p, 40.0f - 20.0f * e, ui::alpha(ac, 0.55f));
            glyph(gl, p, 24.0f + (9.5f - 24.0f) * e, gcl);
        }
        float ba = std::clamp(std::min(t * 4.0f, (BOUND_T - t) * 2.5f), 0.0f, 1.0f);
        if (ba <= 0.0f) continue;
        std::string sn = ci.name;
        for (const char* pre : {"Sigil of the ", "Sigil of "})
            if (sn.rfind(pre, 0) == 0) { sn = sn.substr(std::string(pre).size()); break; }
        for (char& ch : sn) ch = (char)std::toupper((unsigned char)ch);
        std::string title = std::string(wish ? "DARK WISH  " : (ci.is_void ? "VOID CURSE BOUND  " : "CURSE BOUND  ")) + sn;
        std::string sub;
        if (wish) {
            int cnt = a.k == "deathwish" ? w.hell_wish : w.void_wish;
            sub = std::string(a.k == "deathwish" ? "Hell" : "The Void") + " now comes " + std::to_string(cnt * 10) + "% more often. " +
                  (a.k == "deathwish" ? "Hellbound" : "Voidbound") + " bosses until floor " + std::to_string(until_floor(w));
        } else {
            sub = ci.desc + " until floor " + std::to_string(until_floor(w));
        }
        banner(H * 0.42f, W, ac, title, ui::mix(ac, WHITE, 0.45f), sub, wish ? gcol(1.0f, 0.7f, 0.66f) : gcol(1.0f, 0.78f, 0.78f), ba);
    }
    float lt = (float)(now - lift_t);
    if (lt >= 0.0f && lt < 3.0f) {
        float la = std::clamp(std::min(lt * 4.0f, (3.0f - lt) * 2.0f), 0.0f, 1.0f);
        std::string sub = lift_n > 0 ? "Tribute paid for " + std::to_string(lift_n) + (lift_n == 1 ? " curse" : " curses")
                                     : "The dark wishes fade. They pay no Tribute";
        banner(H * 0.42f, W, ui::UI_GOLD, "THE CURSES LIFT", gcol(1.0f, 0.85f, 0.4f), sub, gcol(1.0f, 0.92f, 0.7f), la);
    }
}

// port: hud_fx.gd draw_vote — multiplayer curse sigil party vote panel + refused banner
int draw_curse_vote(const World& w, int my_pid, int sw, int sh, bool& hover) {
    const float W = (float)sw, H = (float)sh;
    auto short_upper = [](const std::string& k) {
        CurseInfo ci = curse_info(k);
        std::string sn = ci.known ? ci.name : k;
        for (const char* pre : {"Sigil of the ", "Sigil of "})
            if (sn.rfind(pre, 0) == 0) { sn = sn.substr(std::string(pre).size()); break; }
        for (char& ch : sn) ch = (char)std::toupper((unsigned char)ch);
        return sn;
    };

    if (!w.curse_vote.active) {
        const VoteOut& vo = w.vote_out;
        float age = w.time_s - vo.t;
        if (vo.key.empty() || vo.ok || age < 0.0f || age > 3.0f) return -1;
        CurseInfo ci = curse_info(vo.key);
        if (!ci.known) return -1;
        float la = std::clamp(std::min(age * 4.0f, (3.0f - age) * 2.0f), 0.0f, 1.0f);
        float y0 = H * 0.30f;
        ui::dot(ui::DOT_SOLID, {0, y0 - 26.0f, W, 54.0f}, gcol(0.04f, 0.04f, 0.06f, 0.65f * la));
        ui::to({0, y0}, "THE PARTY REFUSED " + short_upper(vo.key), 22, gcol(0.75f, 0.9f, 1.0f, la), W, 1);
        ui::to({0, y0 + 20.0f}, std::to_string(vo.yes) + " yes, " + std::to_string(vo.no) + " no", 13, gcol(0.8f, 0.8f, 0.85f, la), W, 1);
        return -1;
    }

    const CurseVote& v = w.curse_vote;
    CurseInfo ci = curse_info(v.key);
    if (!ci.known) return -1;
    Color col = curse_col(v.key, ci.is_void);
    bool voted_yes = std::find(v.yes_pids.begin(), v.yes_pids.end(), my_pid) != v.yes_pids.end();
    bool voted_no  = std::find(v.no_pids.begin(), v.no_pids.end(), my_pid) != v.no_pids.end();
    bool voted = voted_yes || voted_no;

    float pw = std::min(560.0f, W - 40.0f);
    std::vector<std::pair<std::string, Color>> lines;
    lines.push_back({ci.desc, ui::UI_RED});
    if (ci.is_wish) {
        lines.push_back({"Only spell buffs, yours or a friend's, still shield you from them", ui::UI_DIM});
        bool hell = v.key == "deathwish";
        int cnt = (hell ? w.hell_wish : w.void_wish) + 1;
        lines.push_back({std::string("With this one ") + (hell ? "Hell" : "the Void") + " comes " + std::to_string(cnt * 10) + "% more often", ui::UI_GOLD});
    }
    float lh = (float)ui::fs(13) + 5.0f;
    float th = 0.0f;
    std::vector<int> nls;
    for (const auto& l : lines) {
        int nl = std::clamp((int)std::ceil(ui::tw(l.first, 13) / std::max(120.0f, pw - 40.0f)), 1, 3);
        nls.push_back(nl);
        th += (float)nl * lh;
    }
    float ph = 82.0f + th + 82.0f;
    Rectangle r{W * 0.5f - pw * 0.5f, H * 0.16f, pw, ph};
    if (ui::hovered(r)) hover = true;

    float pulse = 0.5f + 0.5f * std::sin((float)GetTime() * 4.0f);
    ui::glow({r.x + pw * 0.5f, r.y + ph * 0.5f}, pw * 0.55f, ui::alpha(col, 0.12f + 0.06f * pulse));
    ui::box(r, gcol(0.04f, 0.02f, 0.06f, 0.95f), col, 8, 2);
    glyph(curse_glyph(v.key), {r.x + 36.0f, r.y + 38.0f}, 16.0f, ui::mix(col, WHITE, 0.3f));
    ui::title({r.x + 66.0f, r.y + 34.0f}, "BIND " + short_upper(v.key) + "?", 22, ui::mix(col, WHITE, 0.35f), pw - 80.0f);
    std::string who = v.by_name.empty() ? "A hero" : v.by_name;
    ui::t({r.x + 66.0f, r.y + 56.0f}, who + " wants it. Yes must outnumber no", 13, ui::UI_DIM, pw - 80.0f);

    float ly = r.y + 84.0f;
    for (size_t i = 0; i < lines.size(); i++) {
        ui::multiline({r.x + 20.0f, ly}, lines[i].first, 13, pw - 40.0f, 3, lines[i].second);
        ly += (float)nls[i] * lh;
    }

    float left = std::clamp(v.end_t - w.time_s, 0.0f, 20.0f);
    int total_h = 1 + (int)w.party.size();
    std::string cnt_txt = "Yes " + std::to_string((int)v.yes_pids.size()) + "   No " + std::to_string((int)v.no_pids.size()) +
                          "   of " + std::to_string(total_h) + " heroes";
    ui::t({r.x + 20.0f, r.y + ph - 68.0f}, cnt_txt, 13, ui::UI_TEXT, 320.0f);
    ui::t({r.x + pw - 120.0f, r.y + ph - 68.0f}, std::to_string((int)std::ceil(left)) + " s", 13, ui::UI_DIM, 100.0f, 2);
    Rectangle bar{r.x + 20.0f, r.y + ph - 60.0f, pw - 40.0f, 5.0f};
    ui::dot(ui::DOT_SOLID, bar, gcol(1.0f, 1.0f, 1.0f, 0.12f));
    ui::dot(ui::DOT_SOLID, {bar.x, bar.y, bar.width * (left / 20.0f), bar.height}, ui::alpha(col, 0.85f));

    if (voted) {
        ui::t({r.x, r.y + ph - 20.0f}, std::string("You voted ") + (voted_yes ? "yes" : "no") + ". Waiting for the party", 14, ui::UI_DIM, pw, 1);
        return -1;
    }
    float bw = (pw - 56.0f) * 0.5f;
    int pick = -1;
    if (ui::btn_text({r.x + 20.0f, r.y + ph - 46.0f, bw, 34.0f}, "Y", "Yes, bind it", false, ui::UI_RED)) pick = 1;
    if (ui::btn_text({r.x + 36.0f + bw, r.y + ph - 46.0f, bw, 34.0f}, "N", "No", false, ui::UI_GREEN)) pick = 0;
    return pick;
}
