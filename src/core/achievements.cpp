// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Achievements of this PC, ported from achievements.gd.
#include "achievements.h"
#include "eternal.h"
#include "forge.h"
#include "json.h"
#include "save.h"
#include "world.h"

#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;

const AchDef ACH_LIST[ACH_N] = {
    {"first_blood",  "First Blood",        "Defeat your first enemy",                               0, "Slayer"},
    {"hunter",       "Hunter",             "Defeat 500 enemies in one run",                         0, "Slayer"},
    {"slaughter",    "Slaughter",          "Defeat 5000 enemies in one run",                        1, "Slayer"},
    {"boss1",        "Giant Slayer",       "Defeat a boss",                                         0, "Slayer"},
    {"boss50",       "Boss Hunter",        "Defeat 50 bosses in one run",                           1, "Slayer"},
    {"arch",         "Demon Slayer",       "Defeat the Archdemon Malgoroth",                        1, "Slayer"},
    {"arch_solo",    "Alone Against Hell", "Defeat the Archdemon with no party",                    3, "Slayer"},
    {"unmaker",      "Unmade the Unmaker", "Defeat Nhal'Zeth, the lord of the Void",                3, "Slayer"},
    {"unmaker_solo", "Alone in the Void",  "Defeat Nhal'Zeth with no party",                        5, "Slayer"},
    {"elder",        "Elder Bane",         "Defeat an elder of the deep (floor 195 and deeper)",    2, "Slayer"},
    {"f10",          "Into the Dark",      "Reach floor 10",                                        0, "Depth"},
    {"f25",          "Deeper Still",       "Reach floor 25",                                        0, "Depth"},
    {"f50",          "Halfway to Hell",    "Reach floor 50",                                        0, "Depth"},
    {"f100",         "The Hundredth",      "Reach floor 100",                                       1, "Depth"},
    {"f200",         "Second Realm",       "Reach floor 200",                                       1, "Depth"},
    {"f500",         "Abyss Walker",       "Reach floor 500",                                       2, "Depth"},
    {"f1000",        "Endless",            "Reach floor 1000",                                      3, "Depth"},
    {"hell_clean",   "Teetotaler",         "Cross a whole Hell without drinking a potion",          2, "Depth"},
    {"trial",        "Trial by Fire",      "Win a Trial Altar",                                     0, "Depth"},
    {"trial_win",    "Trial Complete",     "Finish the Trial mode",                                 0, "Depth"},
    {"hard_win",     "Hardened",           "Finish the Hard mode",                                  1, "Depth"},
    {"daily",        "Daily Madness",      "Finish a Daily Challenge",                              2, "Depth"},
    {"lv50",         "Veteran",            "Reach level 50",                                        0, "Hero"},
    {"lv100",        "Legend",             "Reach level 100",                                       1, "Hero"},
    {"rich",         "Dragon Hoard",       "Carry 1,000,000 gold",                                  1, "Hero"},
    {"plus10",       "Master Smith",       "Wear a piece upgraded to +10",                          0, "Hero"},
    {"myth",         "Mythic Find",        "Find a Mythic piece",                                   0, "Loot"},
    {"ancient",      "Ancient Power",      "Find an Ancient piece",                                 1, "Loot"},
    {"gem1",         "Shiny",              "Find a gem",                                            0, "Loot"},
    {"gem5",         "Perfection",         "Fuse a Perfect gem",                                    1, "Loot"},
    {"jeweler",      "Jeweler",            "Fill three sockets of one piece",                       0, "Loot"},
    {"pet100",       "Good Bat",           "Your pet brings you 100 pieces in one run",             0, "Loot"},
    {"horde",        "Horde Breaker",      "Break The Horde",                                       0, "Events"},
    {"ghost",        "Ghostly Deal",       "Buy from the Ghost Merchant",                           0, "Events"},
    {"party6",       "Full Party",         "Play with six heroes on the same floor",                0, "Events"},
    {"boss2",        "Twice Blessed Giant","Defeat a boss with two affixes",                        1, "Slayer"},
    {"pact1",        "Blood Price",        "Seal a pact at a red altar",                            0, "Daring"},
    {"heat5",        "Playing with Fire",  "Bind all five curses of a sanctuary",                   1, "Daring"},
    {"heat15",       "Inferno",            "Survive 10 curses in one run",                          2, "Daring"},
    {"heat27",       "Every Curse",        "Survive 30 curses in one run",                          5, "Daring"},
    {"bounty1",      "Contract Killer",    "Finish a bounty",                                       0, "Daring"},
    {"bounty25",     "Bounty Hunter",      "Finish 25 bounties in one run",                         1, "Daring"},
    {"gamble10",     "High Roller",        "Wager 10 times at the Gambler in one run",              0, "Daring"},
    {"set4",         "Matching Outfit",    "Wear four pieces of one set",                           0, "Loot"},
    {"set6",         "Full Regalia",       "Wear six pieces of one set",                            1, "Loot"},
    {"scholar",      "Scholar",            "Know 10 aspects in your book",                          1, "Loot"},
    {"nemesis",      "Settled the Score",  "Slay your nemesis",                                     1, "Slayer"},
    {"nemesis3",     "Old Rival",          "Slay a nemesis of level 3 or more",                     2, "Slayer"},
};

int ach_find(const std::string& id) {
    for (int i = 0; i < ACH_N; i++) if (id == ACH_LIST[i].id) return i;
    return -1;
}

int ach_embers_total() {
    int n = 0;
    for (int i = 0; i < ACH_N; i++) n += ACH_LIST[i].embers;
    return n;
}

static std::string today_local() {
    std::time_t now = std::time(nullptr);
    std::tm tm{};
#if defined(_WIN32)
    localtime_s(&tm, &now);
#else
#ifdef _WIN32
    localtime_s(&tm, &now);
#else
    localtime_r(&now, &tm);
#endif
#endif
    char b[32];
    std::snprintf(b, sizeof b, "%04d-%02d-%02d", tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday);
    return b;
}

bool Achievements::load(const std::string& file_path) {
    path = file_path;
    got.clear();
    std::ifstream f(path);
    if (!f) return false;
    std::ostringstream ss;
    ss << f.rdbuf();
    Json root;
    if (!Json::parse(ss.str(), root) || root.type != Json::OBJ) return false;
    for (const auto& [k, v] : root.o) {
        if (ach_find(k) >= 0 && v.type == Json::STR) got[k] = v.s;
    }
    return true;
}

bool Achievements::save() const {
    if (path.empty()) return false;
    std::error_code ec;
    fs::create_directories(fs::path(path).parent_path(), ec);
    Json root = Json::object();
    for (const auto& [k, v] : got) root.o[k] = Json::str(v);
    std::string tmp = path + ".tmp";
    std::ofstream f(tmp, std::ios::trunc);
    if (!f) return false;
    f << root.dump();
    f.close();
    if (!f) return false;
    fs::rename(tmp, path, ec);
    return !ec;
}

bool Achievements::done(const std::string& id, const World& w) {
    const Hero& p = w.hero;
    if (id == "first_blood")  return p.kills >= 1;
    if (id == "hunter")       return p.kills >= 500;
    if (id == "slaughter")    return p.kills >= 5000;
    if (id == "boss1")        return p.boss_kills >= 1;
    if (id == "boss50")       return p.boss_kills >= 50;
    if (id == "arch")         return w.stat("arch") >= 1;
    if (id == "arch_solo")    return w.stat("arch_solo") >= 1;
    if (id == "elder")        return w.stat("elder") >= 1;
    if (id == "unmaker")      return w.stat("unmaker") >= 1;
    if (id == "unmaker_solo") return w.stat("unmaker_solo") >= 1;
    if (id == "f10")          return w.floor_num >= 10;
    if (id == "f25")          return w.floor_num >= 25;
    if (id == "f50")          return w.floor_num >= 50;
    if (id == "f100")         return w.floor_num >= 100;
    if (id == "f200")         return w.floor_num >= 200;
    if (id == "f500")         return w.floor_num >= 500;
    if (id == "f1000")        return w.floor_num >= 1000;
    if (id == "hell_clean")   return w.stat("hell_clean") >= 1;
    if (id == "trial")        return w.stat("trial") >= 1;
    if (id == "trial_win")    return w.won && w.mode == "TRIAL";
    if (id == "hard_win")     return w.won && w.mode == "HARD";
    if (id == "daily")        return w.won && w.mode == "DAILY";
    if (id == "lv50")         return p.lv >= 50;
    if (id == "lv100")        return p.lv >= 100;
    if (id == "rich")         return p.gold >= 1000000;
    if (id == "plus10") {
        for (int s = 0; s < SLOT_N; s++) if (p.gear[(size_t)s].up >= 10) return true;
        return false;
    }
    if (id == "myth")         return w.stat("best_r") >= 5;
    if (id == "ancient")      return w.stat("best_r") >= 6;
    if (id == "gem1")         return w.stat("gems") >= 1;
    if (id == "gem5")         return w.stat("gem_tier") >= 5;
    if (id == "jeweler")      return w.stat("full_so") >= 3;
    if (id == "pet100")       return w.stat("pet") >= 100;
    if (id == "horde")        return w.stat("horde") >= 1;
    if (id == "ghost")        return w.stat("ghost") >= 1;
    if (id == "party6")       return w.stat("party6") >= 1;
    if (id == "boss2")        return w.stat("boss2") >= 1;
    if (id == "pact1")        return w.stat("pacts") >= 1;
    if (id == "heat5")        return w.stat("heat5") >= 1;
    if (id == "heat15")       return w.stat("curse_won") >= 10;
    if (id == "heat27")       return w.stat("curse_won") >= 30;
    if (id == "bounty1")      return w.stat("bounties") >= 1;
    if (id == "bounty25")     return w.stat("bounties") >= 25;
    if (id == "gamble10")     return w.stat("gamble") >= 10;
    if (id == "set4" || id == "set6") {
        int need = (id == "set4") ? 4 : 6;
        for (int i = 0; i < SET_N; i++)
            if (w.set_worn(SETS[i].key) >= need) return true;
        return false;
    }
    if (id == "scholar")      return (int)p.aspb.size() >= 10;
    if (id == "nemesis")      return w.stat("nemesis") >= 1;
    if (id == "nemesis3")     return w.stat("nemesis_lv") >= 3;
    return false;
}

std::vector<int> Achievements::check(const World& w, EternalTree* et, const std::string& date_override) {
    std::vector<int> unlocked;
    std::string dt = date_override.empty() ? today_local() : date_override;
    for (int i = 0; i < ACH_N; i++) {
        const AchDef& a = ACH_LIST[i];
        if (has(a.id) || !done(a.id, w)) continue;
        got[a.id] = dt;
        unlocked.push_back(i);
        if (et && a.embers > 0) et->add(a.embers, std::string("Achievement: ") + a.name, "ach");
    }
    if (!unlocked.empty() && !path.empty()) save();
    return unlocked;
}
