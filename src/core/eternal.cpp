// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// port: eternal.gd (the tree, its rules, the profile file). The screen is src/game/eternal_ui.cpp.
#include "eternal.h"

#include <filesystem>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <fstream>
#include <sstream>
#include <string_view>
#include "json.h"

const EtBranchDef ET_BRANCHES[ET_BRANCH_N] = {
    {"WRATH", "damage, crits, bosses", 255, 102, 87},
    {"BULWARK", "life, armor, survival", 128, 173, 255},
    {"ARCANA", "spells, mana, ultimate", 189, 128, 255},
    {"SPIRIT", "healing, potions, revives", 112, 242, 158},
    {"SWIFTNESS", "speed, dash, attack speed", 92, 230, 242},
    {"FORTUNE", "gold, experience, loot", 255, 204, 77},
};

namespace {
// port: GATE, embers that must be spent in the whole tree before a tier opens (tier 10 is the crown)
constexpr int GATE[11] = {0, 1, 5, 12, 25, 50, 90, 150, 250, 400, 1200};
const char* const ROMAN[11] = {"ROOT", "I", "II", "III", "IV", "V", "VI", "VII", "VIII", "IX", "CROWN"};
constexpr float BX = 140, OX = 38, TY = 100; // between branches, left and right nodes, between tiers (tree units)

struct Txt { const char* key; const char* fx; const char* shrt; };
// port: FX (how each bonus reads) and SHORT (the summary), in the FX order
const Txt TEXTS[] = {
    {"dmg", "+%s%% damage", "+%s%% damage"},
    {"boss", "+%s%% damage to bosses", "+%s%% vs bosses"},
    {"elite", "+%s%% damage to elites and deep creatures", "+%s%% vs elites"},
    {"crit", "+%s%% critical chance", "+%s%% crit chance"},
    {"critd", "+%s%% critical damage", "+%s%% crit damage"},
    {"exec", "+%s%% damage to enemies under 25%% life", "+%s%% vs dying foes"},
    {"onkill", "Every kill heals %s%% of your life", "Kills heal %s%%"},
    {"ls", "+%s%% life steal", "+%s%% life steal"},
    {"hp", "+%s life", "+%s life"},
    {"hplv", "+%s life for every level", "+%s life per level"},
    {"def", "+%s defense", "+%s defense"},
    {"dr", "%s%% less damage taken", "%s%% less damage"},
    {"dodge", "%s%% chance to dodge a blow", "%s%% dodge"},
    {"thorn", "Foes that hit you take %s%% of your attack", "Thorns, %s%% of attack"},
    {"cheat", "Once per floor a deadly blow leaves you alive with %s%% life", "Cheat death, %s%% life"},
    {"maxhit", "No single blow takes more than %s%% of your life", "Blows cap at %s%% life"},
    {"mana", "+%s%% mana regeneration and fury gain", "+%s%% mana and fury"},
    {"spell", "+%s%% spell damage (keys 1 to 5)", "+%s%% spell damage"},
    {"cdr", "%s%% shorter skill and spell cooldowns", "%s%% faster cooldowns"},
    {"ult", "+%s%% ultimate charge", "+%s%% ultimate charge"},
    {"mpcost", "Skills and spells cost %s%% less", "Skills cost %s%% less"},
    {"ult0", "Every floor starts with the ultimate %s%% charged", "Ultimate starts %s%%"},
    {"pot", "+%s potions when a run starts", "+%s starting potions"},
    {"heal", "+%s%% healing from potions and allies", "+%s%% healing taken"},
    {"regen", "Regenerate %s%% of your life every 10 s", "Regen %s%% life each 10 s"},
    {"revive", "Revives %s%% faster, yours and your allies'", "Revives %s%% faster"},
    {"revhp", "Revived heroes stand up with %s%% more life", "+%s%% life on revive"},
    {"care", "+%s%% healing you give", "+%s%% healing given"},
    {"potfloor", "+%s potion on every new floor", "+%s potion per floor"},
    {"undying", "Once per floor a deadly blow fully heals you instead", "Undying once per floor"},
    {"spd", "+%s%% move speed, inside the class limit", "+%s%% move speed"},
    {"spdcap", "+%s%% to the speed limit of your class", "+%s%% speed limit"},
    {"aspd", "+%s%% attack speed", "+%s%% attack speed"},
    {"dash", "%s%% shorter dash cooldown", "Dash %s%% sooner"},
    {"phase", "Dashing keeps you untouchable %s s longer", "+%s s dash shield"},
    {"vis", "+%s sight", "+%s sight"},
    {"gold", "+%s%% gold", "+%s%% gold"},
    {"xp", "+%s%% experience", "+%s%% experience"},
    {"shop", "Sanctuary shop %s%% cheaper", "Shop %s%% cheaper"},
    {"luck", "+%s%% luck for rare gear", "+%s%% rare gear luck"},
    {"drop", "+%s%% more gear drops", "+%s%% gear drops"},
    {"bossdrop", "Bosses give you %s more item", "+%s boss item"},
    {"ember", "+%s%% Soul Ember chance from bosses", "+%s%% ember chance"},
    {"crown", "You wear the crown of the Eternal", "Crown of the Eternal"},
};
const Txt* text_of(const std::string& k) {
    for (const Txt& t : TEXTS)
        if (k == t.key) return &t;
    return nullptr;
}
// port: CAPS, the most any bonus may reach
struct Cap { const char* key; float v; };
const Cap CAPS[] = {{"dr", 40}, {"dodge", 25}, {"cdr", 30}, {"shop", 40}, {"mpcost", 40}, {"dash", 50}, {"aspd", 50}};

// port: SLOTS, where a node sits in its branch: tier, side, ranks, embers per rank, the slots that open it
struct Slot { const char* s; int t, side, max, cost; const char* req[2]; };
const Slot SLOTS[] = {
    {"a", 1, 0, 3, 1, {"root", nullptr}}, {"b", 2, 0, 3, 2, {"a", nullptr}},
    {"cL", 3, -1, 3, 3, {"b", nullptr}}, {"cR", 3, 1, 3, 3, {"b", nullptr}},
    {"d", 4, 0, 3, 4, {"cL", "cR"}},
    {"eL", 5, -1, 3, 6, {"d", nullptr}}, {"eR", 5, 1, 3, 6, {"d", nullptr}},
    {"kA", 6, -1, 1, 15, {"eL", nullptr}}, {"kB", 6, 1, 1, 15, {"eR", nullptr}},
    {"gL", 7, -1, 2, 10, {"kA", "kB"}}, {"gR", 7, 1, 2, 10, {"kA", "kB"}},
    {"h", 8, 0, 3, 12, {"gL", "gR"}}, {"G", 9, 0, 1, 40, {"h", nullptr}},
};
const Slot& slot_of(const char* s) {
    for (const Slot& x : SLOTS)
        if (std::string_view(s) == x.s) return x;
    return SLOTS[0];
}

// port: TREE, every branch: slot, name, icon (items.png kind), bonus per rank, ranks (0 = the slot's)
struct Row { const char* s; const char* name; const char* icon; std::vector<EtFx> fx; int max = 0; };
const std::vector<Row> TREE[ET_BRANCH_N] = {
    { // WRATH
        {"a", "Sharpened Will", "Dagger", {{"dmg", 2}}}, {"b", "Keen Eye", "Sword", {{"crit", 1}}},
        {"cL", "Brutality", "Axe", {{"critd", 10}}}, {"cR", "Giant Slayer", "Hammer", {{"boss", 5}}},
        {"d", "Bloodletting", "Katana", {{"dmg", 3}}}, {"eL", "Butcher", "Scythe", {{"elite", 6}}},
        {"eR", "Cruelty", "Club", {{"crit", 1}, {"critd", 5}}}, {"kA", "Executioner", "Greatsword", {{"exec", 60}}},
        {"kB", "Bloodthirst", "Spear", {{"onkill", 3}}}, {"gL", "Warlord", "Flail", {{"dmg", 4}}},
        {"gR", "Deadeye", "Crossbow", {{"crit", 2}, {"critd", 10}}}, {"h", "Ruin", "Greatsword", {{"boss", 8}, {"elite", 8}}},
        {"G", "Godslayer", "Sword", {{"dmg", 10}, {"boss", 25}, {"elite", 15}}},
    },
    { // BULWARK
        {"a", "Thick Skin", "Leather", {{"hp", 8}}}, {"b", "Iron Hide", "armor", {{"dr", 1}}},
        {"cL", "Stone Blood", "Helm", {{"hplv", 1}}}, {"cR", "Spiked Mail", "Buckler", {{"thorn", 20}}},
        {"d", "Steadfast", "Shield", {{"dr", 2}}}, {"eL", "Bastion", "armor", {{"def", 2}, {"hp", 15}}},
        {"eR", "Deflection", "Buckler", {{"dodge", 2}}}, {"kA", "Second Wind", "Talisman", {{"cheat", 30}}},
        {"kB", "Unbreakable", "Shield", {{"maxhit", 30}}}, {"gL", "Juggernaut", "Helm", {{"hplv", 2}}},
        {"gR", "Fortress", "armor", {{"dr", 3}}}, {"h", "Living Wall", "Shield", {{"dr", 2}, {"hp", 25}}},
        {"G", "Aegis Eternal", "Shield", {{"dr", 8}, {"hplv", 2}, {"thorn", 50}}},
    },
    { // ARCANA
        {"a", "Spark", "Wand", {{"mana", 5}}}, {"b", "Focus", "Staff", {{"spell", 3}}},
        {"cL", "Gathering Storm", "Tome", {{"ult", 8}}}, {"cR", "Quick Mind", "Hat", {{"cdr", 2}}},
        {"d", "Arcane Mastery", "Staff", {{"spell", 4}}}, {"eL", "Leyline", "Robe", {{"mana", 8}}},
        {"eR", "Spellweaver", "Wand", {{"mpcost", 3}}}, {"kA", "Overflow", "Phylactery", {{"mpcost", 20}}},
        {"kB", "Battery", "Tome", {{"ult0", 50}}}, {"gL", "Archmage", "Hat", {{"spell", 6}}},
        {"gR", "Chronomancy", "ring", {{"cdr", 3}}}, {"h", "Astral Tide", "Robe", {{"mana", 10}, {"ult", 10}}},
        {"G", "Infinite Well", "Staff", {{"spell", 15}, {"cdr", 6}, {"mpcost", 10}}},
    },
    { // SPIRIT
        {"a", "Herbalist", "Relic", {{"pot", 1}}}, {"b", "Mending", "Talisman", {{"heal", 5}}},
        {"cL", "Regrowth", "Fetish", {{"regen", 0.5f}}}, {"cR", "Kinship", "Amulet", {{"revive", 25}}},
        {"d", "Blessed", "Scepter", {{"heal", 6}}}, {"eL", "Vampiric Soul", "Relic", {{"ls", 1}}},
        {"eR", "Shepherd", "Scepter", {{"care", 8}}}, {"kA", "Guardian Angel", "Relic", {{"revive", 100}, {"revhp", 30}}},
        {"kB", "Bottomless Flask", "Talisman", {{"potfloor", 1}}}, {"gL", "Lifebloom", "Fetish", {{"regen", 1}}},
        {"gR", "Saint", "Scepter", {{"care", 12}}}, {"h", "Sanctuary", "Talisman", {{"heal", 8}, {"regen", 0.5f}}},
        {"G", "Undying", "Relic", {{"undying", 1}}},
    },
    { // SWIFTNESS
        {"a", "Light Feet", "Boots", {{"spd", 2}}}, {"b", "Quickdraw", "Bow", {{"aspd", 2}}},
        {"cL", "Tumbler", "Cloak", {{"dash", 6}}}, {"cR", "Eagle Eye", "Hood", {{"vis", 1}}, 1},
        {"d", "Flurry", "Quiver", {{"aspd", 3}}}, {"eL", "Shadow Step", "Cloak", {{"dash", 8}}},
        {"eR", "Slippery", "Leather", {{"dodge", 2}}}, {"kA", "Phantom", "Hood", {{"phase", 0.35f}, {"dash", 10}}},
        {"kB", "Wind Walker", "Boots", {{"spdcap", 10}, {"spd", 5}}}, {"gL", "Blur", "Longbow", {{"aspd", 4}}},
        {"gR", "Ghost", "Cloak", {{"dodge", 3}}}, {"h", "Tempo", "Quiver", {{"aspd", 3}, {"cdr", 2}}},
        {"G", "Time Thief", "Boots", {{"aspd", 10}, {"cdr", 5}, {"dash", 15}}},
    },
    { // FORTUNE
        {"a", "Coin Sense", "ring", {{"gold", 5}}}, {"b", "Scholar", "Amulet", {{"xp", 4}}},
        {"cL", "Haggler", "Talisman", {{"shop", 5}}}, {"cR", "Lucky Star", "ring", {{"luck", 3}}},
        {"d", "Treasure Hunter", "Amulet", {{"drop", 8}}}, {"eL", "Prospector", "Talisman", {{"gold", 8}}},
        {"eR", "Sage", "Tome", {{"xp", 6}}}, {"kA", "Golden Touch", "ring", {{"gold", 40}, {"shop", 10}}},
        {"kB", "Collector", "Amulet", {{"bossdrop", 1}}}, {"gL", "Fortune's Favor", "ring", {{"luck", 4}}},
        {"gR", "Hoarder", "Talisman", {{"drop", 10}}}, {"h", "Kingmaker", "Amulet", {{"xp", 8}, {"gold", 8}}},
        {"G", "Ember Seeker", "ring", {{"ember", 100}, {"luck", 10}}},
    },
};

// port: BRIDGES, they join two neighbour branches and need both: tier, left branch, name, icon, bonus, ranks, embers
struct Bridge { int t, b; const char* name; const char* icon; std::vector<EtFx> fx; int max, cost; };
const Bridge BRIDGES[] = {
    {4, 0, "Battle Hardened", "Greatsword", {{"dmg", 2}, {"dr", 1}}, 2, 5},
    {4, 1, "Runic Ward", "Fetish", {{"dr", 1}, {"mana", 5}}, 2, 5},
    {4, 2, "Font of Life", "Phylactery", {{"spell", 3}, {"heal", 4}}, 2, 5},
    {4, 3, "Second Breath", "Cloak", {{"regen", 0.5f}, {"dash", 4}}, 2, 5},
    {4, 4, "Opportunist", "Dagger", {{"aspd", 2}, {"gold", 5}}, 2, 5},
    {8, 0, "Warbringer", "Axe", {{"dmg", 6}, {"dr", 2}}, 1, 25},
    {8, 1, "Spellguard", "Tome", {{"dr", 2}, {"cdr", 3}}, 1, 25},
    {8, 2, "Lifeweaver", "Scepter", {{"spell", 8}, {"care", 10}}, 1, 25},
    {8, 3, "Wind of Mercy", "Amulet", {{"revive", 50}, {"dodge", 3}}, 1, 25},
    {8, 4, "Gilded Haste", "Quiver", {{"aspd", 5}, {"luck", 5}}, 1, 25},
};

// port: _build, in the Godot order: the root, the six branches, the bridges, the crown
std::vector<EtNode> build() {
    std::vector<EtNode> v;
    EtNode root;
    root.id = "root"; root.name = "Spark of Eternity"; root.t = 0; root.x = 0; root.y = 30; root.max = 1; root.cost = 1;
    root.icon = "Fetish"; root.kind = EtKind::Root; root.fx = {{"dmg", 3}, {"hp", 10}, {"pot", 1}};
    v.push_back(root);
    for (int b = 0; b < ET_BRANCH_N; b++) {
        for (const Row& row : TREE[b]) {
            const Slot& s = slot_of(row.s);
            std::string sl = row.s;
            EtNode d;
            d.id = std::to_string(b) + sl;
            d.name = row.name; d.b = b; d.t = s.t;
            d.x = ((float)b - 2.5f) * BX + (float)s.side * OX; d.y = -(float)s.t * TY;
            d.max = row.max > 0 ? row.max : s.max; d.cost = s.cost; d.icon = row.icon; d.fx = row.fx;
            for (const char* r : s.req)
                if (r) d.req.push_back(std::string(r) == "root" ? std::string("root") : std::to_string(b) + r);
            d.kind = sl[0] == 'k' ? EtKind::Key : sl == "G" ? EtKind::Grand : EtKind::Node;
            d.ex = sl == "kA" ? std::to_string(b) + "kB" : sl == "kB" ? std::to_string(b) + "kA" : "";
            v.push_back(d);
        }
    }
    for (const Bridge& br : BRIDGES) {
        EtNode d;
        d.id = "x" + std::to_string(br.t) + "_" + std::to_string(br.b);
        d.name = br.name; d.b = br.b; d.b2 = br.b + 1; d.t = br.t;
        d.x = ((float)br.b - 2.0f) * BX; d.y = -(float)br.t * TY - 8;
        d.max = br.max; d.cost = br.cost; d.icon = br.icon; d.fx = br.fx; d.kind = EtKind::Bridge;
        d.need = {std::to_string(br.b) + (br.t == 4 ? "cR" : "gR"), std::to_string(br.b + 1) + (br.t == 4 ? "cL" : "gL")};
        v.push_back(d);
    }
    EtNode crown;
    crown.id = "crown"; crown.name = "The Eternal"; crown.t = 10; crown.x = 0; crown.y = -10 * TY - 50;
    crown.max = 1; crown.cost = 100; crown.icon = "Helm"; crown.kind = EtKind::Crown;
    crown.fx = {{"dmg", 15}, {"dr", 5}, {"xp", 15}, {"gold", 15}, {"crown", 1}};
    for (int b = 0; b < ET_BRANCH_N; b++) crown.need.push_back(std::to_string(b) + "G");
    v.push_back(crown);
    return v;
}

// port: the number of a bonus, "3", "0.5", "0.35"
std::string num_text(float v) {
    char b[32];
    if (std::fabs(v - std::round(v)) < 0.0001f) {
        std::snprintf(b, sizeof b, "%d", (int)v);
        return b;
    }
    std::snprintf(b, sizeof b, "%.2f", (double)v);
    std::string s = b;
    if (!s.empty() && s.back() == '0') s.pop_back(); // trim_suffix("0") takes one
    return s;
}
// Godot "%" with one %s: puts n there and turns %% into %
std::string fill(const char* f, const std::string& n) {
    std::string out;
    for (size_t j = 0; f[j]; j++) {
        if (f[j] == '%' && f[j + 1] == 's') { out += n; j++; }
        else if (f[j] == '%' && f[j + 1] == '%') { out += '%'; j++; }
        else out += f[j];
    }
    return out;
}
bool has_s(const char* f) { return std::string(f).find("%s") != std::string::npos; }

// the date the Eternal history shows (port: Time.get_date_string_from_system)
std::string local_date() {
    std::time_t now = std::time(nullptr);
    std::tm g{};
#ifdef _WIN32
    localtime_s(&g, &now);
#else
    localtime_r(&now, &g);
#endif
    char b[40];
    std::snprintf(b, sizeof b, "%04d-%02d-%02d", g.tm_year + 1900, g.tm_mon + 1, g.tm_mday);
    return b;
}
} // namespace

const std::vector<EtNode>& et_nodes() {
    static const std::vector<EtNode> NODES = build();
    return NODES;
}

const EtNode* et_find(const std::string& id) {
    static std::map<std::string, const EtNode*> by;
    if (by.empty())
        for (const EtNode& d : et_nodes()) by[d.id] = &d;
    auto it = by.find(id);
    return it == by.end() ? nullptr : it->second;
}

int et_gate(int tier) { return GATE[std::clamp(tier, 0, 10)]; }
const char* et_roman(int tier) { return ROMAN[std::clamp(tier, 0, 10)]; }

int et_full_cost() {
    int n = 0;
    for (const EtNode& d : et_nodes()) {
        if (d.id.size() >= 2 && d.id.compare(d.id.size() - 2, 2, "kB") == 0) continue;
        n += d.max * d.cost;
    }
    return n;
}

std::string et_fx_text(const std::string& key, float v) {
    const Txt* t = text_of(key);
    if (!t) return key + " " + num_text(v);
    return has_s(t->fx) ? fill(t->fx, num_text(v)) : fill(t->fx, "");
}

std::string et_short_text(const std::string& key, float v) {
    const Txt* t = text_of(key);
    if (!t) return key + " " + num_text(v);
    return has_s(t->shrt) ? fill(t->shrt, num_text(v)) : fill(t->shrt, "");
}

std::string et_node_text(const EtNode& d, int ranks) {
    std::string out;
    for (const EtFx& f : d.fx) {
        if (!out.empty()) out += ", ";
        out += et_fx_text(f.key, f.val * (float)ranks);
    }
    return out;
}

const std::vector<std::string>& et_fx_order() {
    static std::vector<std::string> keys;
    if (keys.empty())
        for (const Txt& t : TEXTS) keys.push_back(t.key);
    return keys;
}

float et_cap(const std::string& key) {
    for (const Cap& c : CAPS)
        if (key == c.key) return c.v;
    return 0;
}

float et_radius(EtKind k) { // port: RAD
    switch (k) {
    case EtKind::Root: return 20;
    case EtKind::Key: return 21;
    case EtKind::Grand: return 25;
    case EtKind::Bridge: return 16;
    case EtKind::Crown: return 30;
    default: return 17;
    }
}

int et_tier_icon(int tier) { // port: tier_icon, the higher the tier, the rarer the icon
    static const int COL[11] = {0, 0, 1, 1, 2, 3, 4, 4, 5, 6, 6};
    return COL[std::clamp(tier, 0, 10)];
}

std::map<std::string, int> et_clean(const std::map<std::string, int>& r) {
    std::map<std::string, int> out;
    for (const EtNode& d : et_nodes()) { // tree order, so the first keystone of a pair wins like Godot
        auto it = r.find(d.id);
        if (it == r.end()) continue;
        int k = std::clamp(it->second, 0, d.max);
        if (k <= 0 || (!d.ex.empty() && out.count(d.ex))) continue;
        out[d.id] = k;
    }
    return out;
}

int EternalTree::rank(const std::string& id) const {
    auto it = ranks.find(id);
    return it == ranks.end() ? 0 : it->second;
}

int EternalTree::spent() const {
    int n = 0;
    for (const auto& kv : ranks)
        if (const EtNode* d = et_find(kv.first)) n += kv.second * d->cost;
    return n;
}

std::string EternalTree::why_not(const std::string& id) const {
    const EtNode* d = et_find(id);
    if (!d) return "?";
    if (rank(id) >= d->max) return "Mastered";
    if (!d->ex.empty() && rank(d->ex) > 0) return "You walk the path of " + et_find(d->ex)->name + ". Reset to change";
    int sp = spent();
    if (sp < et_gate(d->t))
        return std::string("Tier ") + et_roman(d->t) + " opens after " + std::to_string(et_gate(d->t)) + " embers spent in the tree (" +
               std::to_string(sp) + " now)";
    if (!d->req.empty()) {
        bool ok = false;
        for (const std::string& r : d->req) ok = ok || rank(r) > 0;
        if (!ok) {
            std::string names;
            for (const std::string& r : d->req) names += (names.empty() ? "" : " or ") + et_find(r)->name;
            return "Learn " + names + " first";
        }
    }
    std::vector<std::string> miss;
    for (const std::string& r : d->need)
        if (rank(r) <= 0) miss.push_back(r);
    if (!miss.empty()) {
        if (miss.size() > 3) return "Needs " + std::to_string(miss.size()) + " more nodes below";
        std::string names;
        for (const std::string& r : miss) names += (names.empty() ? "" : ", ") + et_find(r)->name;
        return "Needs " + names;
    }
    if (embers < d->cost)
        return "Needs " + std::to_string(d->cost) + " Soul Ember" + (d->cost > 1 ? "s" : "") + " (you have " + std::to_string(embers) + ")";
    return "";
}

bool EternalTree::reachable(const std::string& id) const {
    std::string w = why_not(id);
    return w.empty() || (w.rfind("Needs ", 0) == 0 && w.find("Soul Ember") != std::string::npos);
}

bool EternalTree::learn(const std::string& id) {
    if (!why_not(id).empty()) return false;
    embers -= et_find(id)->cost;
    ranks[id] = rank(id) + 1;
    return true;
}

void EternalTree::reset() {
    embers += spent();
    ranks.clear();
}

void EternalTree::add(int n, const std::string& why, const std::string& kind) {
    if (n <= 0) return;
    embers += n;
    earned += n;
    if (kind == "trial") st_trial += n;
    else if (kind == "hard") st_hard += n;
    else if (kind == "boss") st_boss += n;
    history.insert(history.begin(), EtHistory{local_date(), n, why});
    if (history.size() > 20) history.resize(20);
}

std::map<std::string, float> EternalTree::bonus_map() const {
    std::map<std::string, float> out;
    for (const auto& kv : et_clean(ranks)) {
        const EtNode* d = et_find(kv.first);
        for (const EtFx& f : d->fx) out[f.key] += f.val * (float)kv.second;
    }
    for (const Cap& c : CAPS) {
        auto it = out.find(c.key);
        if (it != out.end()) it->second = std::min(it->second, c.v);
    }
    return out;
}

EternalBonuses EternalTree::bonuses() const {
    EternalBonuses b;
    struct F { const char* k; float EternalBonuses::*m; };
    static const F FIELDS[] = {
        {"dmg", &EternalBonuses::dmg}, {"boss", &EternalBonuses::boss}, {"elite", &EternalBonuses::elite},
        {"crit", &EternalBonuses::crit}, {"critd", &EternalBonuses::critd}, {"exec", &EternalBonuses::exec},
        {"onkill", &EternalBonuses::onkill}, {"ls", &EternalBonuses::ls}, {"hp", &EternalBonuses::hp},
        {"hplv", &EternalBonuses::hplv}, {"def", &EternalBonuses::def}, {"dr", &EternalBonuses::dr},
        {"dodge", &EternalBonuses::dodge}, {"thorn", &EternalBonuses::thorn}, {"cheat", &EternalBonuses::cheat},
        {"maxhit", &EternalBonuses::maxhit}, {"mana", &EternalBonuses::mana}, {"spell", &EternalBonuses::spell},
        {"cdr", &EternalBonuses::cdr}, {"ult", &EternalBonuses::ult}, {"mpcost", &EternalBonuses::mpcost},
        {"ult0", &EternalBonuses::ult0}, {"pot", &EternalBonuses::pot}, {"heal", &EternalBonuses::heal},
        {"regen", &EternalBonuses::regen}, {"revive", &EternalBonuses::revive}, {"revhp", &EternalBonuses::revhp},
        {"care", &EternalBonuses::care}, {"potfloor", &EternalBonuses::potfloor}, {"undying", &EternalBonuses::undying},
        {"spd", &EternalBonuses::spd}, {"spdcap", &EternalBonuses::spdcap}, {"aspd", &EternalBonuses::aspd},
        {"dash", &EternalBonuses::dash}, {"phase", &EternalBonuses::phase}, {"vis", &EternalBonuses::vis},
        {"gold", &EternalBonuses::gold}, {"xp", &EternalBonuses::xp}, {"shop", &EternalBonuses::shop},
        {"luck", &EternalBonuses::luck}, {"drop", &EternalBonuses::drop}, {"bossdrop", &EternalBonuses::bossdrop},
        {"ember", &EternalBonuses::ember}, {"crown", &EternalBonuses::crown},
    };
    std::map<std::string, float> m = bonus_map();
    for (const F& f : FIELDS) {
        auto it = m.find(f.k);
        if (it != m.end()) b.*(f.m) = it->second;
    }
    return b;
}

bool load_eternal(const std::string& path, EternalTree& et) {
    std::ifstream f(path);
    if (!f) return false;
    std::ostringstream ss;
    ss << f.rdbuf();
    Json root;
    if (!Json::parse(ss.str(), root) || root.type != Json::OBJ) return false;
    if (const Json* v = root.get("embers"); v && v->type == Json::NUM) et.embers = std::max(0, (int)v->n);
    if (const Json* v = root.get("earned"); v && v->type == Json::NUM) et.earned = std::max(et.embers, (int)v->n);
    std::map<std::string, int> raw;
    if (const Json* rj = root.get("ranks"); rj && rj->type == Json::OBJ) {
        for (const auto& kv : rj->o) {
            if (kv.second.type != Json::NUM) continue;
            std::string id = kv.first;
            // the first 7.0 builds wrote "0_a"; Godot and this build write "0a"
            if (id.size() > 2 && std::isdigit((unsigned char)id[0]) && id[1] == '_') id.erase(1, 1);
            raw[id] = (int)kv.second.n;
        }
    }
    et.ranks = et_clean(raw);
    if (const Json* sj = root.get("stats"); sj && sj->type == Json::OBJ) {
        if (const Json* v = sj->get("trial"); v && v->type == Json::NUM) et.st_trial = (int)v->n;
        if (const Json* v = sj->get("hard"); v && v->type == Json::NUM) et.st_hard = (int)v->n;
        if (const Json* v = sj->get("boss"); v && v->type == Json::NUM) et.st_boss = (int)v->n;
    }
    et.history.clear();
    if (const Json* hj = root.get("history"); hj && hj->type == Json::ARR) {
        for (const Json& h : hj->a) {
            if (h.type != Json::ARR || h.a.size() < 3 || et.history.size() >= 20) continue;
            et.history.push_back({h.a[0].s, (int)h.a[1].n, h.a[2].s});
        }
    }
    return true;
}

bool save_eternal(const std::string& path, const EternalTree& et) {
    if (path.empty()) return false;
    Json root = Json::object();
    root.o["embers"] = Json::num(et.embers);
    root.o["earned"] = Json::num(et.earned);
    Json rj = Json::object();
    for (const auto& kv : et.ranks)
        if (kv.second > 0) rj.o[kv.first] = Json::num(kv.second);
    root.o["ranks"] = std::move(rj);
    Json sj = Json::object();
    sj.o["trial"] = Json::num(et.st_trial);
    sj.o["hard"] = Json::num(et.st_hard);
    sj.o["boss"] = Json::num(et.st_boss);
    root.o["stats"] = std::move(sj);
    Json hj = Json::array();
    for (const EtHistory& h : et.history) {
        Json e = Json::array();
        e.a.push_back(Json::str(h.date));
        e.a.push_back(Json::num(h.n));
        e.a.push_back(Json::str(h.why));
        hj.a.push_back(std::move(e));
    }
    root.o["history"] = std::move(hj);
    std::string tmp = path + ".tmp";
    {
        std::ofstream f(tmp, std::ios::trunc);
        if (!f) return false;
        f << root.dump();
        if (!f.good()) return false;
    }
    std::error_code ec; // std::filesystem::rename replaces the old file on Windows too, C rename() does not
    std::filesystem::rename(tmp, path, ec);
    return !ec;
}
