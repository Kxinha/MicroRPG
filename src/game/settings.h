// Persistent game settings and rebindable controls.
// port: main.gd (_load_settings / _save_settings) and controls.gd.
// Stored as JSON in $XDG_DATA_HOME/microrpg7/settings.json (never touched during --shot).
#pragma once
#include <string>
#include "raylib.h"

enum ActId {
    ACT_UP, ACT_DOWN, ACT_LEFT, ACT_RIGHT,
    ACT_ATTACK, ACT_SKILL, ACT_DASH, ACT_POTION,
    ACT_ULT, ACT_SP1, ACT_SP2, ACT_SP3, ACT_SP4, ACT_SP5,
    ACT_DOOR, ACT_INV, ACT_SKILLS, ACT_MAP, ACT_HELP,
    ACT_N
};

struct ActionDef { const char* id; const char* label; int def_key; };
extern const ActionDef ACTIONS[ACT_N];

// the 7 ability bar actions in order: skill, spell 1..5, ultimate
constexpr ActId BAR_ACTS[7] = {ACT_SKILL, ACT_SP1, ACT_SP2, ACT_SP3, ACT_SP4, ACT_SP5, ACT_ULT};

struct Settings {
    bool vsync = true;
    int gfx_mode = 0;        // 0 = Auto, 1 = High, 2 = Low (30 FPS cap)
    bool fullscreen = false;
    float zoom = 1.5f;
    int music_vol = 60;      // 0..100
    int sound_vol = 80;      // 0..100
    int keys[ACT_N]{};

    Settings();
    void reset_keys();
    int key_of(ActId a) const { return keys[a]; }
    bool pressed(ActId a) const;
    bool down(ActId a) const;
    std::string key_name(ActId a) const;
    int action_of(int k) const; // -1 if none
    // gives key k to action a; swaps if another action had it. Returns status note.
    std::string bind(ActId a, int k);
    const char* gfx_name() const;
    void cycle_gfx();
    void apply_video(bool is_shot) const;
};

std::string key_text(int k);
bool is_fixed_key(int k);
bool load_settings(const std::string& path, Settings& s);
bool save_settings(const std::string& path, const Settings& s);
