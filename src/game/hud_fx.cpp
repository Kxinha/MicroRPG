// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Floor rules icon row under the objective box (port: hud_fx.gd): curses, dark wishes, floor mutator,
// pact, rare event, bounty contract, nemesis, hidden shrine, dark floor, Hell/Void and the Reaper.
#include "hud_fx.h"
#include "render_util.h"
#include "ui.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

namespace {
constexpr float ICON_SZ = 28.0f;
constexpr float ICON_STEP = 32.0f;

std::string short_curse_name(const std::string& name) {
    for (const char* pre : {"Sigil of the ", "Sigil of "}) {
        std::string p(pre);
        if (name.rfind(p, 0) == 0) return name.substr(p.size());
    }
    return name;
}

const char* mutator_glyph(const std::string& m) { // port: hud_fx.gd MUT_GLYPH + mutators.gd LIST
    static const char* const G[][2] = {
        {"Darkness", "moon"}, {"Swarm", "swarm"}, {"Gold Rush", "coin"}, {"Frenzy", "haste"},
        {"Cursed", "skull"}, {"Brittle", "flask"}, {"Ironhide", "iron"},
        {"Bloodmoon", "moon"}, {"Vengeful", "skull"}, {"Splitter", "swarm"}, {"Thorns", "sword"},
        {"Silence", "cross"}, {"Drought", "flask"}, {"Bleeding", "drop"}, {"Glass Cannon", "diamond"},
        {"Hunted", "eye"}, {"Collapse", "hourglass"}, {"Doom Clock", "hourglass"}, {"Leech Floor", "target"},
        {"Mirror", "star"}, {"No Retreat", "crown"}, {"Elite Pack", "crown"}, {"Pandemonium", "flame"},
    };
    for (const auto& g : G) if (m == g[0]) return g[1];
    return "star";
}

struct FloorIconEntry {
    std::string glyph_kind;
    Color col;
    std::string badge;
    std::string title;
    std::vector<TipLine> lines;
    float pulse = 0.0f;
};

void draw_icon_box(Rectangle r, const FloorIconEntry& e, Hud& hud, bool in_menu) {
    const Color bg = gcol(0.05f, 0.04f, 0.07f, 0.92f);
    Vector2 c{r.x + r.width * 0.5f, r.y + r.height * 0.5f};
    if (e.pulse > 0.0f) {
        ui::glow(c, r.width * (0.75f + e.pulse * 0.2f), ui::alpha(e.col, 0.35f * e.pulse));
    }
    ui::box(r, bg, ui::darker(e.col, 0.15f), 5.0f, 2.0f);
    glyph(e.glyph_kind, c, r.width * 0.34f, ui::lighter(e.col, 0.15f));
    if (!e.badge.empty()) {
        ui::to({r.x, r.y + r.height + 9.0f}, e.badge, 10, WHITE, r.width, 1);
    }
    Rectangle hit{r.x - 1.0f, r.y - 1.0f, r.width + 2.0f, r.height + 2.0f};
    if (!in_menu && CheckCollisionPointRec(GetMousePosition(), hit)) {
        hud.over = true;
        ui::box(hit, {0, 0, 0, 0}, WHITE, 5.0f, 1.0f);
        hud_tip(hud, {c.x, r.y + r.height + 6.0f}, e.title, e.lines, e.col, true);
    }
}
} // namespace

float draw_curse_icons(const World& w, Hud& hud, float x0, float y0, float max_w, bool in_menu) {
    std::vector<FloorIconEntry> list;
    const int until = (w.floor_num / 10) * 10 + 10;
    const int heat = w.curse_heat();
    const int gold_x = heat * 75;
    const int drop_x = heat * 60;
    const int trib_pieces = heat * 2;
    const int trib_gold = (300 + until * 90) * heat;
    const int embers = (heat >= 5) ? 2 : (heat >= 2 ? 1 : 0);

    // 1. Regular Void and Red curses currently bound
    for (const std::string& k : w.curses) {
        CurseInfo ci = curse_info(k);
        if (!ci.known || ci.is_wish) continue;
        Color col = curse_col(k, ci.is_void);
        std::vector<TipLine> lines;
        lines.push_back({ci.desc, ui::UI_RED});
        if (k == "horde") lines.push_back({"Each monster pays a third", ui::UI_DIM});
        lines.push_back({"Until floor " + std::to_string(until), ui::UI_DIM});
        lines.push_back({"Your curses pay +" + std::to_string(gold_x) + "% gold and XP, +" + std::to_string(drop_x) + "% drops", ui::UI_GOLD});
        lines.push_back({"Tribute on floor " + std::to_string(until) + ": " + std::to_string(trib_pieces) + " boss pieces and " + short_num(trib_gold) + "G", ui::UI_GOLD});
        if (embers > 0) {
            lines.push_back({"Tribute bonus: +" + std::to_string(embers) + " Soul Ember" + (embers == 1 ? "" : "s"), ui::UI_VIOLET});
        }
        std::string title = std::string(ci.is_void ? "Void curse  " : "Curse  ") + short_curse_name(ci.name);
        float pulse = 0.5f + 0.5f * std::sin(w.time_s * 2.4f);
        list.push_back({curse_glyph(k), col, "", title, std::move(lines), pulse});
    }

    // 2. Dark Wishes (Death Wish / Lifeless Void)
    for (const char* wk : {"deathwish", "lifeless"}) {
        std::string k(wk);
        bool on = w.curse_has(k);
        bool hell = (k == "deathwish");
        int cnt = hell ? w.hell_wish : w.void_wish;
        if (!on && cnt <= 0) continue;
        CurseInfo ci = curse_info(k);
        if (!ci.known) continue;
        Color col = curse_col(k, ci.is_void);
        std::vector<TipLine> lines;
        if (on) {
            lines.push_back({ci.desc, ui::UI_RED});
            lines.push_back({"Only spell buffs, yours or a friend's, still shield you from them", ui::UI_DIM});
            lines.push_back({"Until floor " + std::to_string(until), ui::UI_DIM});
        }
        if (cnt > 0) {
            lines.push_back({std::string(hell ? "Hell" : "The Void") + " comes +" + std::to_string(cnt * 10) + "% more often, taken " +
                             std::to_string(cnt) + (cnt == 1 ? " time" : " times"), ui::UI_GOLD});
            lines.push_back({"No gold, XP, drops or Tribute", ui::UI_DIM});
        }
        std::string title = "Dark wish  " + short_curse_name(ci.name) + (cnt > 1 ? " x" + std::to_string(cnt) : "");
        std::string badge = cnt > 0 ? (std::to_string(cnt * 10) + "%") : "";
        float pulse = on ? (0.5f + 0.5f * std::sin(w.time_s * 3.1f)) : 0.0f;
        list.push_back({curse_glyph(k), col, badge, title, std::move(lines), pulse});
    }

    // 3. Floor Mutator (port: hud_fx.gd — framed debuff icon with hover explanation, never a giant text bar)
    if (!w.mutator.empty()) {
        if (is_deadly_mutator(w.mutator)) {
            const Color dcol = gcol(1.0f, 0.3f, 0.2f);
            std::vector<TipLine> ml;
            if (w.mutator == "Pandemonium" && !w.mut_sub[0].empty() && !w.mut_sub[1].empty()) {
                for (int s = 0; s < 2; s++) {
                    ml.push_back({w.mut_sub[s], dcol});
                    ml.push_back({mutator_rule_text(w.mut_sub[s]), ui::UI_TEXT});
                }
            } else {
                ml.push_back({w.mutator_text(), ui::UI_TEXT});
            }
            float pulse = 0.4f + 0.4f * std::sin(w.time_s * 3.0f);
            list.push_back({mutator_glyph(w.mutator), dcol, "", w.mutator, std::move(ml), pulse});
        } else {
            const Color orange = gcol(1.0f, 0.62f, 0.28f);
            list.push_back({mutator_glyph(w.mutator), orange, "", w.mutator, {{w.mutator_text(), ui::UI_TEXT}}, 0.0f});
        }
    }

    // 4. Active Pact
    if (!w.pact.empty()) {
        struct PactMeta { const char* k; const char* nm; const char* cost; const char* gain; };
        static const PactMeta PM[5] = {
            {"blood", "Pact of Blood", "Monsters hit 60% harder", "Double gear and gem drops"},
            {"flesh", "Pact of Flesh", "Monsters have 80% more life", "Double XP and +50% gold"},
            {"swarm", "Pact of the Swarm", "Wakes a pack of elites right away", "Every elite drops a piece of gear"},
            {"glass", "Pact of Glass", "You take 50% more damage", "A Legendary+ piece at the stairs"},
            {"greed", "Pact of Greed", "No potions on this floor", "2.5x gold from everything"},
        };
        const PactMeta* pm = &PM[0];
        for (const PactMeta& x : PM) if (w.pact == x.k) { pm = &x; break; }
        list.push_back({"drop", gcol(1.0f, 0.35f, 0.42f), "", pm->nm, {{pm->cost, ui::UI_RED}, {pm->gain, ui::UI_GOLD}}, 0.0f});
    }

    // 5. Active Rare Event
    if (!w.event.k.empty()) {
        const std::string& ek = w.event.k;
        std::string g = "coin", title = "Event", badge;
        Color ec = ui::UI_GOLD;
        std::vector<TipLine> el;
        if (ek == "rain") {
            g = "coin"; ec = gcol(1.0f, 0.82f, 0.3f); title = "Gold rain";
            el.push_back({w.event.t > 45.0f ? "It is over" : "Gold falls from the ceiling for 45 s", w.event.t > 45.0f ? ui::UI_DIM : ui::UI_TEXT});
        } else if (ek == "moon") {
            g = "moon"; ec = gcol(1.0f, 0.3f, 0.3f); title = "Blood moon";
            el.push_back({"Monsters are stronger, double gear and gem drops", ui::UI_TEXT});
        } else if (ek == "horde") {
            g = "swarm"; ec = gcol(1.0f, 0.5f, 0.3f); title = "The horde";
            if (w.event.done) el.push_back({"Broken. The last wave fell", ui::UI_GREEN});
            else if (w.event.wave > 0) {
                el.push_back({"Wave " + std::to_string(w.event.wave) + " of 3, " + std::to_string(w.event.left) + " monsters left", ui::UI_TEXT});
                badge = std::to_string(w.event.wave) + "/3";
            } else {
                int s = std::max(0, (int)(w.event.next - w.event.t));
                el.push_back({"It comes in " + std::to_string(s) + " s", ui::UI_TEXT});
                badge = std::to_string(s) + "s";
            }
        } else if (ek == "merchant") {
            g = "coin"; ec = gcol(0.6f, 0.95f, 1.0f); title = "Ghost merchant";
            el.push_back({"A rare piece for sale somewhere on this floor", ui::UI_TEXT});
        }
        if (!el.empty()) list.push_back({g, ec, badge, title, std::move(el), 0.0f});
    }

    // 6. Active Bounty / Contract
    if (!w.bounty.k.empty()) {
        std::string nm, desc;
        if (w.bounty.k == "wanted") { nm = "Wanted"; desc = "Slay the Wanted monster marked on the map"; }
        else if (w.bounty.k == "elites") { nm = "Elite hunt"; desc = "Slay " + std::to_string(w.bounty.have) + " of " + std::to_string(w.bounty.need) + " elites"; }
        else if (w.bounty.k == "swift") {
            int left = std::max(0, (int)std::ceil(w.bounty.lim - (w.time_s - w.bounty.t0)));
            nm = "Swift descent"; desc = "Reach the stairs within " + std::to_string(left) + " s";
        } else if (w.bounty.k == "sober") { nm = "Sober run"; desc = "Reach the stairs without drinking a potion"; }
        else if (w.bounty.k == "chests") { nm = "Treasure hunt"; desc = "Open " + std::to_string(w.bounty.have) + " of " + std::to_string(w.bounty.need) + " chests"; }
        Color bc = w.bounty.done ? ui::UI_GREEN : (w.bounty.fail ? ui::UI_DIM : ui::UI_GOLD);
        std::string st = w.bounty.done ? "Complete. Cache paid" : (w.bounty.fail ? "Failed" : desc);
        list.push_back({"scroll", bc, "", "Contract  " + nm, {{st, w.bounty.done ? ui::UI_GREEN : (w.bounty.fail ? ui::UI_DIM : ui::UI_TEXT)}}, 0.0f});
    }

    // 7. Nemesis
    if (w.nemesis.active) {
        bool here = false;
        for (const Enemy& e : w.enemies) if (e.nem > 0) { here = true; break; }
        std::string where = here ? "On this floor"
                                 : (w.floor_num < w.nemesis.due ? "Hunts you from floor " + std::to_string(w.nemesis.due) : "Hunts you");
        list.push_back({"target", gcol(1.0f, 0.3f, 0.25f), "", "Nemesis  " + w.nemesis.nm,
                        {{"Level " + std::to_string(w.nemesis.lv), ui::UI_TEXT}, {where, here ? ui::UI_RED : ui::UI_DIM}},
                        here ? 0.6f : 0.0f});
    }

    // 8. Hidden Vault Shrine on floor
    for (const Item& it : w.items) {
        if (it.k == 'B') {
            list.push_back({"diamond", ui::UI_VIOLET, "", "Hidden shrine",
                            {{"A cracked wall hides a party shrine on this floor", ui::UI_TEXT}}, 0.0f});
            break;
        }
    }

    // 9. Dark floor / Void / Hell
    if (w.dark && !w.is_safe) {
        list.push_back({"moon", gcol(0.6f, 0.7f, 1.0f), "", "Dark floor",
                        {{"Light the braziers to see further", ui::UI_TEXT}}, 0.0f});
    }
    if (w.is_void(w.floor_num)) {
        list.push_back({"eye", gcol(0.72f, 0.45f, 1.0f), "", "The Void",
                        {{"Monsters are far stronger and hit much harder", ui::UI_RED},
                         {"Away from a lit brazier the dark eats you", ui::UI_RED},
                         {"Potions are weak, nothing else heals", ui::UI_RED}}, 0.0f});
    } else if (w.is_hell(w.floor_num)) {
        list.push_back({"flame", gcol(1.0f, 0.35f, 0.15f), "", "Hell",
                        {{"Brutal demons with higher life and damage", ui::UI_RED},
                         {"The best loot there is", ui::UI_GOLD}}, 0.0f});
    }

    // 10. The Reaper
    if (w.reaper.active && (w.reaper.on || w.reaper.left < 90.0f)) {
        if (w.reaper.on) {
            list.push_back({"skull", ui::UI_RED, "", "The Reaper",
                            {{"It hunts you. Take the stairs", ui::UI_RED}},
                            0.6f + 0.4f * std::sin(w.time_s * 8.0f)});
        } else {
            int rl = std::max(0, (int)std::ceil(w.reaper.left));
            list.push_back({"hourglass", ui::UI_RED, std::to_string(rl) + "s", "The Reaper",
                            {{"Comes in " + std::to_string(rl) + " s", ui::UI_RED},
                             {"Clear the floor and go down before it", ui::UI_DIM}},
                            rl < 20 ? 0.4f : 0.0f});
        }
    }

    if (list.empty()) return 0.0f;

    int per_row = std::max(1, (int)(max_w / ICON_STEP));
    int rows = ((int)list.size() + per_row - 1) / per_row;
    bool any_badged = false;
    for (const FloorIconEntry& e : list) {
        if (!e.badge.empty()) { any_badged = true; break; }
    }
    const float row_stride = ICON_SZ + (any_badged ? 14.0f : 6.0f);
    for (size_t i = 0; i < list.size(); i++) {
        int col_i = (int)i % per_row;
        int row_i = (int)i / per_row;
        Rectangle r{x0 + (float)col_i * ICON_STEP, y0 + (float)row_i * row_stride, ICON_SZ, ICON_SZ};
        draw_icon_box(r, list[i], hud, in_menu);
    }
    return (float)rows * row_stride - (any_badged ? 2.0f : 6.0f);
}
