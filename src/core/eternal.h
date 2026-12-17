// Eternal Talents (port of eternal.gd): permanent account tree paid with Soul Embers.
// Stored in $XDG_DATA_HOME/microrpg7/eternal.json. World only reads flat EternalBonuses.
#pragma once
#include <map>
#include <string>
#include <vector>

constexpr int ET_BRANCH_N = 6;

struct EtBranchDef { const char* name; const char* sub; unsigned char r, g, b; };
extern const EtBranchDef ET_BRANCHES[ET_BRANCH_N];

struct EtFx { const char* key; float val; };
struct EtNodeDef {
    const char* id;     // e.g. "root", "0_a", "0_kA", "crown"
    int branch;         // -1 for root/crown, 0..5 for branch
    int tier;           // 0 root, 1..9 branch, 10 crown
    const char* name;
    int max_r;
    int cost;
    const char* req1;   // prerequisite node id ("" if none)
    const char* req2;   // alternate prerequisite (OR with req1)
    const char* mutex;  // mutually exclusive keystone ("" if none)
    EtFx fx[3];
};

const std::vector<EtNodeDef>& et_nodes();
const EtNodeDef* et_find(const std::string& id);
int et_gate(int tier);
std::string et_fx_text(const EtNodeDef& n, int r);

// Flat summed bonuses (with CAPS applied), passed to World::set_eternal
struct EternalBonuses {
    float dmg = 0, boss = 0, elite = 0, crit = 0, critd = 0, exec = 0, onkill = 0, ls = 0;
    float hp = 0, hplv = 0, def = 0, dr = 0, dodge = 0, thorn = 0, cheat = 0, maxhit = 0;
    float mana = 0, spell = 0, cdr = 0, ult = 0, mpcost = 0, ult0 = 0;
    float pot = 0, heal = 0, regen = 0, potfloor = 0, undying = 0;
    float spd = 0, spdcap = 0, aspd = 0, dash = 0, phase = 0, vis = 0;
    float gold = 0, xp = 0, shop = 0, luck = 0, drop = 0, bossdrop = 0, ember = 0;
};

struct EternalTree {
    int embers = 0;
    int earned = 0;
    std::map<std::string, int> ranks;

    int rank(const std::string& id) const;
    int spent() const;
    bool unlocked(const std::string& id) const;
    bool can_buy(const std::string& id) const;
    bool buy(const std::string& id);
    void grant(int n);
    EternalBonuses bonuses() const;
};

bool load_eternal(const std::string& path, EternalTree& et);
bool save_eternal(const std::string& path, const EternalTree& et);
