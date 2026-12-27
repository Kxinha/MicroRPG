// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// port: main.gd _draw_shop, _draw_icard (with the cards the _draw_* stands fill in) and the door prompt
// of _draw_hud. Everything here is laid out on the 800 x 560 canvas, like the rest of the HUD.
#include "sanctuary_ui.h"
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>
#include "bag_ui.h"
#include "hud.h"
#include "render_util.h"
#include "../core/items.h"
#include "../core/magic.h"

namespace {
using namespace ui;
constexpr float SHOP_Y = 168.0f; // the sanctuary shop strip sits this far over the bottom edge

std::string price(int n) { // port: _price, "1,250 gold"
    std::string t = std::to_string(std::abs(n)), out;
    while (t.size() > 3) { out = "," + t.substr(t.size() - 3) + out; t = t.substr(0, t.size() - 3); }
    return (n < 0 ? "-" : "") + t + out + " gold";
}
std::string cap(std::string s) { if (!s.empty()) s[0] = (char)std::toupper((unsigned char)s[0]); return s; }
std::string upper(std::string s) { for (char& c : s) c = (char)std::toupper((unsigned char)c); return s; }

struct Card { std::string title; Color col = UI_GOLD; std::vector<std::pair<std::string, Color>> lines; std::string key; };

// the one stand the hero stands next to: the nearest of each kind, the last kind found wins (Godot order)
const Item* nearest(const World& w, char k, float reach) {
    const Item* best = nullptr;
    float bd = reach;
    for (const Item& it : w.items) {
        if (it.k != k) continue;
        float d = std::hypot(it.x - w.hero.x, it.y - w.hero.y);
        if (d < bd) { bd = d; best = &it; }
    }
    return best;
}

bool card_for(const World& w, Card& c, int local_pid) {
    const Hero& h = w.hero;
    bool found = false;
    auto money = [&](int cost) { return std::make_pair(price(cost), h.gold >= cost ? UI_GOLD : UI_RED); };
    if (const Item* it = nearest(w, 'M', 0.95f)) { // a pedestal of the Market
        found = true;
        bool bought = w.market_bought(*it, local_pid);
        if (!it->mk.empty()) { // a scroll
            int si = magic_find(it->mk);
            bool mine = bought || w.knows_school_spell(it->mk);
            Color col = si < 0 ? gcol(0.93f, 0.85f, 0.62f) : Color{MAGIC_SCHOOLS[MAGIC_SPELLS[si].school].r, MAGIC_SCHOOLS[MAGIC_SPELLS[si].school].g, MAGIC_SCHOOLS[MAGIC_SPELLS[si].school].b, 255};
            c = {upper(std::string(si < 0 ? "Spell" : MAGIC_SPELLS[si].name) + " scroll"), col, {}, mine ? "" : "Buy"};
            if (si >= 0) c.lines.push_back({std::string(MAGIC_SPELLS[si].words) + ".", UI_TEXT});
            c.lines.push_back({"Reading it teaches the spell for good. Put it on a spell key in the Spellbook (T)", UI_DIM});
            if (mine) c.lines.push_back({"You know this spell", UI_GREEN});
            else c.lines.push_back(money(it->v));
        } else {
            const Gear& g = it->gear;
            Color col = rarity_color(g.tier);
            c = {upper(g.name), col, {}, bought ? "" : "Buy"};
            c.lines.push_back({std::string(RARITIES[std::clamp(g.tier, 0, RARITY_N - 1)]) + " " + std::string(items::kind_name(g.kind)) + "  +" +
                               std::to_string(g.v) + " " + power_line(g), col});
            if (const WeaponDef* wd = weapon_def(g.kind)) c.lines.push_back({wd->ranged ? "Ranged" : "Melee", UI_TEXT});
            std::string pw = power_text(g);
            if (!pw.empty()) { const PowerDef* pd = items::power_def(g.kind); c.lines.push_back({std::string(pd ? pd->name : "Power") + ": " + pw, UI_GOLD}); }
            if (g.slot >= 0 && g.slot < SLOT_N && items::score(g) > items::score(h.gear[(size_t)g.slot]) + 0.01f) c.lines.push_back({"Better than what you wear", UI_GREEN});
            if (bought) c.lines.push_back({"You bought your copy", UI_DIM});
            else { c.lines.push_back(money(it->v)); c.lines.push_back({"Every hero buys their own copy", UI_DIM}); }
        }
    }
    if (const Item* it = nearest(w, 'J', 1.4f)) { // the Gambler
        found = true;
        c = {"THE GAMBLER", gcol(1.0f, 0.78f, 0.25f), {money(w.gambler_cost()), {"A random piece, Uncommon or better", UI_TEXT},
             {"Known sets may return on Epic or better", UI_TEXT}, {"Every wager here costs more than the last", UI_DIM}}, "Wager"};
        (void)it;
    }
    if (w.is_solo()) if (const Item* it = nearest(w, 'H', 1.4f)) { // a mercenary post (solo only)
        found = true;
        const char* nm = it->mk == "archer" ? "Hired Archer" : it->mk == "imp" ? "Bound Imp" : "Sellsword Guard";
        const char* what = it->mk == "archer" ? "Ranged DPS. Rapid piercing arrows from a safe distance"
                         : it->mk == "imp"    ? "Fire bruiser. Roars to peel foes & ignites in AoE"
                                              : "Tank. Taunts enemies, stuns in AoE & shields you (-10% dmg)";
        auto [mhp, mdmg] = w.merc_stats_for(it->mk);
        c = {upper(nm), gcol(1.0f, 0.85f, 0.55f), {money(w.merc_cost()), {what, UI_TEXT},
             {"HP " + short_num(mhp) + "   ·   ATK " + short_num(mdmg) + "   ·   Regens out of combat & heals on potions", UI_BLUE},
             {"Solo companion until floor " + std::to_string(World::merc_until(w.floor_num)), UI_GREEN}}, "Hire"};
        for (const Minion& m : w.minions) if (m.merc) { c.lines.push_back({"Your current mercenary leaves", UI_DIM}); break; }
    }
    if (nearest(w, 'T', 1.4f)) { // the perch of the Bat Familiar
        found = true;
        Color pc = gcol(0.75f, 0.85f, 1.0f);
        if (h.has_pet) c = {"BAT FAMILIAR", pc, {{"Already at your side", UI_GREEN}}, ""};
        else c = {"BAT FAMILIAR", pc, {money(w.pet_cost()), {"Picks up gold, gems and gear for you", UI_TEXT},
                  {"Saves the best pieces left behind on a floor", UI_TEXT}, {"Yours for the rest of the run", UI_GREEN}}, "Buy"};
    }
    if (!w.curse_vote.active) if (const Item* it = nearest(w, 'K', 1.4f)) { // a curse sigil
        CurseInfo ci = curse_info(it->mk);
        if (ci.known) {
            found = true;
            Color col = it->mk == "deathwish" ? gcol(1.0f, 0.26f, 0.1f) : it->mk == "lifeless" ? gcol(0.66f, 0.24f, 1.0f)
                      : ci.is_void ? gcol(0.58f, 0.30f, 1.0f) : gcol(1.0f, 0.22f, 0.18f);
            int until = w.floor_num / 10 * 10 + 10; // curses.gd until
            c = {upper(ci.name), ui::mix(col, WHITE, 0.3f), {{ci.desc, UI_RED}}, "Bind"};
            if (ci.is_wish) {
                bool hell = it->mk == "deathwish";
                int cnt = (hell ? w.hell_wish : w.void_wish) + 1;
                c.lines.push_back({"Only spell buffs, yours or a friend's, still shield you from them", UI_DIM});
                c.lines.push_back({"Holds until floor " + std::to_string(until) + ", the next sanctuary", UI_DIM});
                c.lines.push_back({std::string("With this one ") + (hell ? "Hell" : "the Void") + " comes " + std::to_string(cnt * 10) + "% more often, taken " +
                                   std::to_string(cnt) + (cnt == 1 ? " time" : " times"), UI_GOLD});
                c.lines.push_back({"No gold, XP, drops or Tribute", UI_DIM});
                c.lines.push_back({"Every sanctuary of Hard and Endless offers it again, and it stacks", UI_DIM});
            } else { // port: curses.gd HEAT_HP 0.6, HEAT_ATK 0.4, GOLD_PER 0.75, DROP_PER 0.6, TRIBUTE_PIECES 2
                int n = w.curse_heat() + 1;
                c.lines.push_back({"Holds until floor " + std::to_string(until) + ", the next sanctuary", UI_DIM});
                c.lines.push_back({"Curses stack: with " + std::to_string(n) + " held every monster has +" + std::to_string(n * 60) + "% life and +" +
                                   std::to_string(n * 40) + "% damage", UI_RED});
                c.lines.push_back({"Each curse: +75% gold and XP, +60% drops", UI_GOLD});
                c.lines.push_back({"Tribute on floor " + std::to_string(until) + ", per curse 2 boss pieces and " + price(300 + until * 90), UI_GOLD});
                if (it->mk == "horde") c.lines.push_back({"Each monster pays a third, there are ten times as many", UI_DIM});
                auto embers = [](int k) { return k >= 5 ? 2 : k >= 2 ? 1 : 0; }; // curses.gd embers_for (VOID_N + RED_N = 5)
                int em = embers(n);
                if (em > embers(n - 1))
                    c.lines.push_back({"Curse number " + std::to_string(n) + ": " + std::to_string(em) + " Soul Ember" + (em == 1 ? "" : "s") + " on the Tribute", UI_VIOLET});
            }
            if (!w.party.empty()) c.lines.push_back({"The party votes first, yes must outnumber no", UI_VIOLET});
        }
    }
    if (const Item* it = nearest(w, 'A', 1.4f)) { // a pact altar
        found = true;
        static const char* const P[][4] = {
            {"blood", "Pact of Blood", "monsters hit 60% harder", "gear and gems drop twice as often"},
            {"flesh", "Pact of Flesh", "monsters have 80% more life", "double XP, +50% gold"},
            {"swarm", "Pact of the Swarm", "a pack of elites rises at the altar", "every one of them drops a piece of gear"},
            {"glass", "Pact of Glass", "you take 50% more damage", "a Legendary or better piece for every hero on the stairs"},
            {"greed", "Pact of Greed", "potions do not work", "+150% gold"}}; // port: pacts.gd NAME, COST, GAIN
        std::string k = it->mk.empty() ? "blood" : it->mk;
        for (const auto& p : P) {
            if (k != p[0]) continue;
            bool free = w.pact.empty();
            c = {upper(p[1]), gcol(1.0f, 0.45f, 0.5f), {{cap(p[2]), UI_RED}, {cap(p[3]), UI_GOLD}, {"For the whole party, this floor only", UI_DIM}}, free ? "Take the pact" : ""};
            if (!free) c.lines.push_back({"One pact per floor", UI_DIM});
        }
    }
    return found;
}
} // namespace

int draw_shop(const World& w, int sw, int sh, bool& hover) {
    if (!w.is_safe) return 0;
    const Hero& h = w.hero;
    std::string bag = h.bag >= 50 ? std::to_string(h.bag) + " slots" : std::to_string(h.bag) + " to " + std::to_string(h.bag + 5) + " slots";
    const char* const NAMES[7] = {"Weapon", "Vitality", "Armor", "Boots", "Potion", "Bag", "Ascend"};
    const std::string GAINS[7] = {"+2 Attack", "+6 Life", "+1 Defense", w.spd_full() ? "Sight" : "Speed and sight", "+1 Potion", bag, "Start over, +15% forever"};
    int cnt = w.floor_num >= 100 && w.mode == "ENDLESS" ? 7 : 6;
    float cw = std::min(132.0f, ((float)sw - 100.0f) / (float)cnt); // clear of the I T M ESC buttons on the right
    float x = (float)sw * 0.5f - (float)cnt * cw * 0.5f + 3.0f, y = (float)sh - SHOP_Y;
    int clicked_slot = 0;
    for (int i = 0; i < cnt; i++) { // one slim strip: key, name and price on top, the gain under it
        Rectangle r{x + (float)i * cw, y, cw - 6.0f, 40};
        int cost = i < 6 ? w.shop_cost(i + 1) : 0;
        bool can = h.gold >= cost;
        if (btn(r, false, UI_GOLD)) hover = true;
        if (clicked(r)) clicked_slot = i + 1;
        key({r.x + 5, r.y + 4}, std::to_string(i + 1), 18);
        t({r.x + 28, r.y + 17}, NAMES[i], 12, UI_TEXT);
        std::string pr = cost >= 999999 ? "MAX" : (i < 6 ? short_num(cost) + "G" : "");
        t({r.x, r.y + 17}, pr, 11, cost >= 999999 ? UI_DIM : (can ? UI_GOLD : UI_RED), r.width - 6, 2);
        t({r.x + 8, r.y + 34}, GAINS[i], 10, UI_GREEN, r.width - 12);
    }
    return clicked_slot;
}

void draw_info_card(const World& w, int sw, int sh, int local_pid) {
    Card c;
    if (!card_for(w, c, local_pid)) return;
    float bw = tw_em(c.title, 16);
    for (const auto& l : c.lines) bw = std::max(bw, tw_em(l.first, 14));
    if (!c.key.empty()) bw = std::max(bw, tw_em(c.key, 14) + 40.0f);
    bw = std::min((float)sw - 40.0f, bw + 28.0f);
    float bh = 32.0f + (float)c.lines.size() * 19.0f + (c.key.empty() ? 0.0f : 26.0f);
    Rectangle r{(float)sw * 0.5f - bw * 0.5f, (float)sh - (w.is_safe ? SHOP_Y + 8.0f : 150.0f) - bh, bw, bh};
    box(r, gcol(0.03f, 0.03f, 0.05f, 0.93f), c.col, 8, 2);
    t({r.x, r.y + 21}, c.title, 14, c.col, bw, 1);
    for (size_t i = 0; i < c.lines.size(); i++) t({r.x, r.y + 42 + (float)i * 19}, c.lines[i].first, 12, c.lines[i].second, bw, 1);
    if (!c.key.empty()) {
        float ky = r.y + 34.0f + (float)c.lines.size() * 19.0f;
        float kx = (float)sw * 0.5f - (tw_em(c.key, 14) + 38.0f) * 0.5f;
        key({kx, ky}, "R", 30);
        t({kx + 38, ky + 14}, c.key, 12, UI_TEXT);
    }
}

// port: world.gd door_near and main.gd _draw_hud: "R  Open door" over the hero
void draw_door_prompt(const World& w, int sw, int sh, int local_pid) {
    float hx = w.hero.x, hy = w.hero.y, hfx = w.hero.fx, hfy = w.hero.fy;
    if (local_pid > 1) {
        for (const PartyHero& ph : w.party) if (ph.pid == local_pid) { hx = ph.x; hy = ph.y; hfx = ph.fx; hfy = ph.fy; break; }
    }
    int tx = (int)std::floor(hx), ty = (int)std::floor(hy);
    float bd = 99.0f;
    char best = 0;
    for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++) {
            char ch = w.map.at(tx + dx, ty + dy);
            if (ch != tile::DOOR && ch != tile::DOOR_OPEN) continue;
            if (ch == tile::DOOR_OPEN && dx == 0 && dy == 0) continue; // an open door someone stands in cannot close
            float vx = (float)(tx + dx) + 0.5f - hx, vy = (float)(ty + dy) + 0.5f - hy;
            float d = std::hypot(vx, vy);
            if (ch == tile::DOOR) d -= 0.3f; // a closed door is what the hero most likely wants
            if (d > 0.001f) d -= 0.4f * (vx * hfx + vy * hfy) / std::hypot(vx, vy); // the door it faces
            if (d < bd) { bd = d; best = ch; }
        }
    if (!best) return;
    std::string txt = std::string("R  ") + (best == tile::DOOR ? "Open" : "Close") + " door";
    float bw = tw_em(txt, 14) + 18.0f;
    Vector2 bp{(float)sw * 0.5f - bw * 0.5f, (float)sh * 0.5f - 52.0f};
    box({bp.x, bp.y, bw, 20}, gcol(0.04f, 0.05f, 0.08f, 0.85f), UI_GOLD, 8);
    t({bp.x, bp.y + 15}, txt, 12, UI_GOLD, bw, 1);
}
