#include "eternal.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
#include "json.h"

const EtBranchDef ET_BRANCHES[ET_BRANCH_N] = {
    {"WRATH",     "damage, crits, bosses",   255, 102,  87},
    {"BULWARK",   "life, armor, survival",   128, 173, 255},
    {"ARCANA",    "spells, mana, ultimate",  189, 128, 255},
    {"SPIRIT",    "healing, potions, revives",112, 242, 158},
    {"SWIFTNESS", "speed, dash, attack speed",92, 230, 242},
    {"FORTUNE",   "gold, experience, loot",  255, 204,  77},
};

namespace {
constexpr int GATE[11] = {0, 1, 5, 12, 25, 50, 90, 150, 250, 400, 1200};

const char* fx_fmt(const char* k) {
    struct P { const char* k; const char* f; };
    static const P TBL[] = {
        {"dmg", "+%s%% damage"}, {"boss", "+%s%% boss damage"}, {"elite", "+%s%% elite damage"},
        {"crit", "+%s%% crit chance"}, {"critd", "+%s%% crit damage"}, {"exec", "+%s%% dmg under 25%% HP"},
        {"onkill", "Kills heal %s%% life"}, {"ls", "+%s%% life steal"},
        {"hp", "+%s max life"}, {"hplv", "+%s life per level"}, {"def", "+%s defense"}, {"dr", "%s%% less dmg taken"},
        {"dodge", "%s%% dodge chance"}, {"thorn", "Foes take %s%% ATK"}, {"cheat", "Survive death at %s%% HP"},
        {"maxhit", "Max hit %s%% life"}, {"mana", "+%s%% mana & fury"}, {"spell", "+%s%% spell damage"},
        {"cdr", "%s%% shorter cooldowns"}, {"ult", "+%s%% ultimate charge"}, {"mpcost", "%s%% less spell cost"},
        {"ult0", "Start floor at %s%% ult"}, {"pot", "+%s starting potions"}, {"heal", "+%s%% potion healing"},
        {"regen", "Heal %s%% life / 10s"}, {"potfloor", "+%s potion per floor"}, {"undying", "Full heal on death 1/floor"},
        {"spd", "+%s%% move speed"}, {"spdcap", "+%s%% speed cap"}, {"aspd", "+%s%% attack speed"},
        {"dash", "%s%% shorter dash wait"}, {"phase", "+%ss dash invuln"}, {"vis", "+%s sight"},
        {"gold", "+%s%% gold"}, {"xp", "+%s%% XP"}, {"shop", "%s%% cheaper shop"}, {"luck", "+%s%% gear luck"},
        {"drop", "+%s%% gear drops"}, {"bossdrop", "+%s boss item"}, {"ember", "+%s%% Soul Ember chance"},
    };
    for (const P& p : TBL) if (std::string(k) == p.k) return p.f;
    return "+%s";
}

std::string fmt_num(float v) {
    char b[32];
    if (std::fabs(v - std::round(v)) < 0.001f) std::snprintf(b, sizeof b, "%d", (int)std::lround(v));
    else {
        std::snprintf(b, sizeof b, "%.2f", (double)v);
        size_t l = std::char_traits<char>::length(b);
        while (l > 0 && b[l - 1] == '0') b[--l] = '\0';
        if (l > 0 && b[l - 1] == '.') b[--l] = '\0';
    }
    return b;
}

std::vector<EtNodeDef> build_nodes() {
    std::vector<EtNodeDef> v;
    v.push_back({"root", -1, 0, "Eternal Spark", 1, 1, "", "", "", {{"dmg", 3}, {"hp", 6}, {"gold", 5}}});
    // Branch 0: WRATH
    v.push_back({"0_a",  0, 1, "Sharpened Will", 3, 1,  "root", "",     "",     {{"dmg", 2}}});
    v.push_back({"0_b",  0, 2, "Keen Eye",       3, 2,  "0_a",  "",     "",     {{"crit", 1}}});
    v.push_back({"0_cL", 0, 3, "Brutality",      3, 3,  "0_b",  "",     "",     {{"critd", 10}}});
    v.push_back({"0_cR", 0, 3, "Giant Slayer",   3, 3,  "0_b",  "",     "",     {{"boss", 5}}});
    v.push_back({"0_d",  0, 4, "Bloodletting",   3, 4,  "0_cL", "0_cR", "",     {{"dmg", 3}}});
    v.push_back({"0_eL", 0, 5, "Butcher",        3, 6,  "0_d",  "",     "",     {{"elite", 6}}});
    v.push_back({"0_eR", 0, 5, "Cruelty",        3, 6,  "0_d",  "",     "",     {{"crit", 1}, {"critd", 5}}});
    v.push_back({"0_kA", 0, 6, "Executioner",    1, 15, "0_eL", "",     "0_kB", {{"exec", 60}}});
    v.push_back({"0_kB", 0, 6, "Bloodthirst",    1, 15, "0_eR", "",     "0_kA", {{"onkill", 3}}});
    v.push_back({"0_gL", 0, 7, "Warlord",        2, 10, "0_kA", "0_kB", "",     {{"dmg", 4}}});
    v.push_back({"0_gR", 0, 7, "Deadeye",        2, 10, "0_kA", "0_kB", "",     {{"crit", 2}, {"critd", 10}}});
    v.push_back({"0_h",  0, 8, "Ruin",           3, 12, "0_gL", "0_gR", "",     {{"boss", 8}, {"elite", 8}}});
    v.push_back({"0_G",  0, 9, "Godslayer",      1, 40, "0_h",  "",     "",     {{"dmg", 10}, {"boss", 25}, {"elite", 15}}});
    // Branch 1: BULWARK
    v.push_back({"1_a",  1, 1, "Thick Skin",     3, 1,  "root", "",     "",     {{"hp", 8}}});
    v.push_back({"1_b",  1, 2, "Iron Hide",      3, 2,  "1_a",  "",     "",     {{"dr", 1}}});
    v.push_back({"1_cL", 1, 3, "Stone Blood",    3, 3,  "1_b",  "",     "",     {{"hplv", 1}}});
    v.push_back({"1_cR", 1, 3, "Spiked Mail",    3, 3,  "1_b",  "",     "",     {{"thorn", 20}}});
    v.push_back({"1_d",  1, 4, "Steadfast",      3, 4,  "1_cL", "1_cR", "",     {{"dr", 2}}});
    v.push_back({"1_eL", 1, 5, "Bastion",        3, 6,  "1_d",  "",     "",     {{"def", 2}, {"hp", 15}}});
    v.push_back({"1_eR", 1, 5, "Deflection",     3, 6,  "1_d",  "",     "",     {{"dodge", 2}}});
    v.push_back({"1_kA", 1, 6, "Second Wind",    1, 15, "1_eL", "",     "1_kB", {{"cheat", 30}}});
    v.push_back({"1_kB", 1, 6, "Unbreakable",    1, 15, "1_eR", "",     "1_kA", {{"maxhit", 30}}});
    v.push_back({"1_gL", 1, 7, "Juggernaut",     2, 10, "1_kA", "1_kB", "",     {{"hplv", 2}}});
    v.push_back({"1_gR", 1, 7, "Fortress",       2, 10, "1_kA", "1_kB", "",     {{"dr", 3}}});
    v.push_back({"1_h",  1, 8, "Living Wall",    3, 12, "1_gL", "1_gR", "",     {{"dr", 2}, {"hp", 25}}});
    v.push_back({"1_G",  1, 9, "Aegis Eternal",  1, 40, "1_h",  "",     "",     {{"dr", 8}, {"hplv", 2}, {"thorn", 50}}});
    // Branch 2: ARCANA
    v.push_back({"2_a",  2, 1, "Spark",          3, 1,  "root", "",     "",     {{"mana", 5}}});
    v.push_back({"2_b",  2, 2, "Focus",          3, 2,  "2_a",  "",     "",     {{"spell", 3}}});
    v.push_back({"2_cL", 2, 3, "Gathering Storm",3, 3,  "2_b",  "",     "",     {{"ult", 8}}});
    v.push_back({"2_cR", 2, 3, "Quick Mind",     3, 3,  "2_b",  "",     "",     {{"cdr", 2}}});
    v.push_back({"2_d",  2, 4, "Arcane Mastery", 3, 4,  "2_cL", "2_cR", "",     {{"spell", 4}}});
    v.push_back({"2_eL", 2, 5, "Leyline",        3, 6,  "2_d",  "",     "",     {{"mana", 8}}});
    v.push_back({"2_eR", 2, 5, "Spellweaver",    3, 6,  "2_d",  "",     "",     {{"mpcost", 3}}});
    v.push_back({"2_kA", 2, 6, "Overflow",       1, 15, "2_eL", "",     "2_kB", {{"mpcost", 20}}});
    v.push_back({"2_kB", 2, 6, "Battery",        1, 15, "2_eR", "",     "2_kA", {{"ult0", 50}}});
    v.push_back({"2_gL", 2, 7, "Archmage",       2, 10, "2_kA", "2_kB", "",     {{"spell", 6}}});
    v.push_back({"2_gR", 2, 7, "Chronomancy",    2, 10, "2_kA", "2_kB", "",     {{"cdr", 3}}});
    v.push_back({"2_h",  2, 8, "Astral Tide",    3, 12, "2_gL", "2_gR", "",     {{"mana", 10}, {"ult", 10}}});
    v.push_back({"2_G",  2, 9, "Infinite Well",  1, 40, "2_h",  "",     "",     {{"spell", 15}, {"cdr", 6}, {"mpcost", 10}}});
    // Branch 3: SPIRIT
    v.push_back({"3_a",  3, 1, "Herbalist",      3, 1,  "root", "",     "",     {{"pot", 1}}});
    v.push_back({"3_b",  3, 2, "Mending",        3, 2,  "3_a",  "",     "",     {{"heal", 5}}});
    v.push_back({"3_cL", 3, 3, "Regrowth",       3, 3,  "3_b",  "",     "",     {{"regen", 0.5f}}});
    v.push_back({"3_cR", 3, 3, "Blessed",        3, 3,  "3_b",  "",     "",     {{"heal", 6}}});
    v.push_back({"3_d",  3, 4, "Vampiric Soul",  3, 4,  "3_cL", "3_cR", "",     {{"ls", 1}}});
    v.push_back({"3_eL", 3, 5, "Lifebloom",      3, 6,  "3_d",  "",     "",     {{"regen", 1}}});
    v.push_back({"3_eR", 3, 5, "Sanctuary",      3, 6,  "3_d",  "",     "",     {{"heal", 8}}});
    v.push_back({"3_kA", 3, 6, "Bottomless Flask",1,15, "3_eL", "",     "3_kB", {{"potfloor", 1}}});
    v.push_back({"3_kB", 3, 6, "Undying",        1, 15, "3_eR", "",     "3_kA", {{"undying", 1}}});
    // Branch 4: SWIFTNESS
    v.push_back({"4_a",  4, 1, "Light Feet",     3, 1,  "root", "",     "",     {{"spd", 2}}});
    v.push_back({"4_b",  4, 2, "Quickdraw",      3, 2,  "4_a",  "",     "",     {{"aspd", 2}}});
    v.push_back({"4_cL", 4, 3, "Tumbler",        3, 3,  "4_b",  "",     "",     {{"dash", 6}}});
    v.push_back({"4_cR", 4, 3, "Eagle Eye",      1, 3,  "4_b",  "",     "",     {{"vis", 1}}});
    v.push_back({"4_d",  4, 4, "Flurry",         3, 4,  "4_cL", "4_cR", "",     {{"aspd", 3}}});
    v.push_back({"4_eL", 4, 5, "Shadow Step",    3, 6,  "4_d",  "",     "",     {{"dash", 8}}});
    v.push_back({"4_eR", 4, 5, "Slippery",       3, 6,  "4_d",  "",     "",     {{"dodge", 2}}});
    v.push_back({"4_kA", 4, 6, "Phantom",        1, 15, "4_eL", "",     "4_kB", {{"phase", 0.35f}, {"dash", 10}}});
    v.push_back({"4_kB", 4, 6, "Wind Walker",    1, 15, "4_eR", "",     "4_kA", {{"spdcap", 10}, {"spd", 5}}});
    v.push_back({"4_gL", 4, 7, "Blur",           2, 10, "4_kA", "4_kB", "",     {{"aspd", 4}}});
    v.push_back({"4_gR", 4, 7, "Ghost",          2, 10, "4_kA", "4_kB", "",     {{"dodge", 3}}});
    v.push_back({"4_h",  4, 8, "Tempo",          3, 12, "4_gL", "4_gR", "",     {{"aspd", 3}, {"cdr", 2}}});
    v.push_back({"4_G",  4, 9, "Time Thief",     1, 40, "4_h",  "",     "",     {{"aspd", 10}, {"cdr", 5}, {"dash", 15}}});
    // Branch 5: FORTUNE
    v.push_back({"5_a",  5, 1, "Coin Sense",     3, 1,  "root", "",     "",     {{"gold", 5}}});
    v.push_back({"5_b",  5, 2, "Scholar",        3, 2,  "5_a",  "",     "",     {{"xp", 4}}});
    v.push_back({"5_cL", 5, 3, "Haggler",        3, 3,  "5_b",  "",     "",     {{"shop", 5}}});
    v.push_back({"5_cR", 5, 3, "Lucky Star",     3, 3,  "5_b",  "",     "",     {{"luck", 3}}});
    v.push_back({"5_d",  5, 4, "Treasure Hunter",3, 4,  "5_cL", "5_cR", "",     {{"drop", 8}}});
    v.push_back({"5_eL", 5, 5, "Prospector",     3, 6,  "5_d",  "",     "",     {{"gold", 8}}});
    v.push_back({"5_eR", 5, 5, "Sage",           3, 6,  "5_d",  "",     "",     {{"xp", 6}}});
    v.push_back({"5_kA", 5, 6, "Golden Touch",   1, 15, "5_eL", "",     "5_kB", {{"gold", 40}, {"shop", 10}}});
    v.push_back({"5_kB", 5, 6, "Collector",      1, 15, "5_eR", "",     "5_kA", {{"bossdrop", 1}}});
    v.push_back({"5_gL", 5, 7, "Fortune's Favor",2, 10, "5_kA", "5_kB", "",     {{"luck", 4}}});
    v.push_back({"5_gR", 5, 7, "Hoarder",        2, 10, "5_kA", "5_kB", "",     {{"drop", 10}}});
    v.push_back({"5_h",  5, 8, "Kingmaker",      3, 12, "5_gL", "5_gR", "",     {{"xp", 8}, {"gold", 8}}});
    v.push_back({"5_G",  5, 9, "Ember Seeker",   1, 40, "5_h",  "",     "",     {{"ember", 100}, {"luck", 10}}});
    return v;
}
} // namespace

const std::vector<EtNodeDef>& et_nodes() {
    static const std::vector<EtNodeDef> NODES = build_nodes();
    return NODES;
}

const EtNodeDef* et_find(const std::string& id) {
    for (const EtNodeDef& n : et_nodes()) if (id == n.id) return &n;
    return nullptr;
}

int et_gate(int tier) { return GATE[std::clamp(tier, 0, 10)]; }

std::string et_fx_text(const EtNodeDef& n, int r) {
    int mult = std::max(1, r);
    std::string out;
    for (int i = 0; i < 3; i++) {
        if (!n.fx[i].key || !*n.fx[i].key) continue;
        if (!out.empty()) out += ", ";
        std::string vs = fmt_num(n.fx[i].val * (float)mult);
        const char* fmt = fx_fmt(n.fx[i].key);
        for (size_t j = 0; fmt[j]; j++) {
            if (fmt[j] == '%' && fmt[j + 1] == 's') { out += vs; j++; }
            else if (fmt[j] == '%' && fmt[j + 1] == '%') { out += '%'; j++; }
            else out += fmt[j];
        }
    }
    return out;
}

int EternalTree::rank(const std::string& id) const {
    auto it = ranks.find(id);
    return it == ranks.end() ? 0 : it->second;
}

int EternalTree::spent() const {
    int total = 0;
    for (const auto& kv : ranks)
        if (const EtNodeDef* n = et_find(kv.first)) total += kv.second * n->cost;
    return total;
}

bool EternalTree::unlocked(const std::string& id) const {
    const EtNodeDef* n = et_find(id);
    if (!n) return false;
    if (spent() < et_gate(n->tier)) return false;
    if (n->mutex && *n->mutex && rank(n->mutex) > 0) return false;
    if ((!n->req1 || !*n->req1) && (!n->req2 || !*n->req2)) return true;
    bool ok = false;
    if (n->req1 && *n->req1 && rank(n->req1) > 0) ok = true;
    if (n->req2 && *n->req2 && rank(n->req2) > 0) ok = true;
    return ok;
}

bool EternalTree::can_buy(const std::string& id) const {
    const EtNodeDef* n = et_find(id);
    if (!n) return false;
    return unlocked(id) && rank(id) < n->max_r && embers >= n->cost;
}

bool EternalTree::buy(const std::string& id) {
    if (!can_buy(id)) return false;
    const EtNodeDef* n = et_find(id);
    embers -= n->cost;
    ranks[id]++;
    return true;
}

void EternalTree::grant(int n) {
    if (n <= 0) return;
    embers += n;
    earned += n;
}

EternalBonuses EternalTree::bonuses() const {
    EternalBonuses b;
    for (const auto& kv : ranks) {
        if (kv.second <= 0) continue;
        const EtNodeDef* n = et_find(kv.first);
        if (!n) continue;
        for (int i = 0; i < 3; i++) {
            if (!n->fx[i].key || !*n->fx[i].key) continue;
            float v = n->fx[i].val * (float)kv.second;
            std::string k = n->fx[i].key;
            if (k == "dmg") b.dmg += v; else if (k == "boss") b.boss += v; else if (k == "elite") b.elite += v;
            else if (k == "crit") b.crit += v; else if (k == "critd") b.critd += v; else if (k == "exec") b.exec += v;
            else if (k == "onkill") b.onkill += v; else if (k == "ls") b.ls += v; else if (k == "hp") b.hp += v;
            else if (k == "hplv") b.hplv += v; else if (k == "def") b.def += v; else if (k == "dr") b.dr += v;
            else if (k == "dodge") b.dodge += v; else if (k == "thorn") b.thorn += v; else if (k == "cheat") b.cheat += v;
            else if (k == "maxhit") b.maxhit += v; else if (k == "mana") b.mana += v; else if (k == "spell") b.spell += v;
            else if (k == "cdr") b.cdr += v; else if (k == "ult") b.ult += v; else if (k == "mpcost") b.mpcost += v;
            else if (k == "ult0") b.ult0 += v; else if (k == "pot") b.pot += v; else if (k == "heal") b.heal += v;
            else if (k == "regen") b.regen += v; else if (k == "potfloor") b.potfloor += v; else if (k == "undying") b.undying += v;
            else if (k == "spd") b.spd += v; else if (k == "spdcap") b.spdcap += v; else if (k == "aspd") b.aspd += v;
            else if (k == "dash") b.dash += v; else if (k == "phase") b.phase += v; else if (k == "vis") b.vis += v;
            else if (k == "gold") b.gold += v; else if (k == "xp") b.xp += v; else if (k == "shop") b.shop += v;
            else if (k == "luck") b.luck += v; else if (k == "drop") b.drop += v; else if (k == "bossdrop") b.bossdrop += v;
            else if (k == "ember") b.ember += v;
        }
    }
    // port: eternal.gd CAPS
    b.dr = std::min(40.0f, b.dr);
    b.dodge = std::min(25.0f, b.dodge);
    b.cdr = std::min(30.0f, b.cdr);
    b.shop = std::min(40.0f, b.shop);
    b.mpcost = std::min(40.0f, b.mpcost);
    b.dash = std::min(50.0f, b.dash);
    b.aspd = std::min(50.0f, b.aspd);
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
    if (const Json* v = root.get("earned"); v && v->type == Json::NUM) et.earned = std::max(0, (int)v->n);
    et.ranks.clear();
    if (const Json* rj = root.get("ranks"); rj && rj->type == Json::OBJ) {
        for (const auto& kv : rj->o)
            if (const EtNodeDef* n = et_find(kv.first))
                et.ranks[kv.first] = std::clamp((int)kv.second.n, 0, n->max_r);
    }
    return true;
}

bool save_eternal(const std::string& path, const EternalTree& et) {
    if (path.empty()) return false;
    Json root = Json::object();
    root.o["embers"] = Json::num(et.embers);
    root.o["earned"] = Json::num(et.earned);
    Json rj = Json::object();
    for (const auto& kv : et.ranks) if (kv.second > 0) rj.o[kv.first] = Json::num(kv.second);
    root.o["ranks"] = std::move(rj);
    std::string tmp = path + ".tmp";
    {
        std::ofstream f(tmp, std::ios::trunc);
        if (!f) return false;
        f << root.dump();
        if (!f.good()) return false;
    }
    return std::rename(tmp.c_str(), path.c_str()) == 0;
}
