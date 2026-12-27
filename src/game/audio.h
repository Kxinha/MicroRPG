/* Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE. */
/* SPDX-License-Identifier: GPL-3.0-or-later */

// Music, ambience and sound effects. port: game_audio.gd.
// Watches World and UI state without the core knowing anything about audio.
// Reads the Godot OGG packs (audio-2.zip and ambience-2.zip) directly via ZipPack.
#pragma once
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>
#include "raylib.h"
#include "../core/world.h"
#include "zip_pack.h"

struct UiAudioState {
    int screen = 0;
    int menu_sel = 0;
    bool bag = false, map = false, tal = false, pause = false;
    int bag_sel = 0;
    bool operator==(const UiAudioState& o) const {
        return screen == o.screen && menu_sel == o.menu_sel && bag == o.bag &&
               map == o.map && tal == o.tal && pause == o.pause && bag_sel == o.bag_sel;
    }
};

struct SfxGroup {
    struct Var {
        Sound base{};
        Sound alias[2]{};
        int next = 0;
    };
    std::vector<Var> vars;
    bool loaded = false;
};

struct MusicSlot {
    Music m{};
    std::vector<unsigned char> buf; // must stay alive while m is loaded
    bool active = false;
    bool loops = false;
    float vol = 0.0f;
    std::string track;
};

struct FoeSnap { float x, y; char k; bool chase; };

struct GameAudio {
    bool ready = false;
    int music_vol = 60;
    int sound_vol = 80;

    ZipPack audio_pack;
    ZipPack amb_pack;

    std::unordered_map<std::string, SfxGroup> sfx;
    std::unordered_map<std::string, Sound> synth; // made by synth.cpp on first use, no file needed
    std::unordered_map<std::string, double> gap_until;
    std::unordered_map<std::string, int> last_var;

    MusicSlot mus[2]{};
    int mus_cur = 0;
    MusicSlot fanfare{};
    float quiet_t = 0.0f;
    float muffle_k = 1.0f;
    std::string theme;
    std::vector<std::string> playlist;
    int list_idx = 0;
    float rest_t = 0.0f;
    int last_biome = -1;
    float check_t = 0.0f;

    MusicSlot bed[4]{};
    int bed_cur[2] = {0, 2};
    std::string bed_on[2];

    double now_s = 0.0;
    uint32_t rng_st = 0x12345678u;

    // ambience timers
    float noise_t = 8.0f, lurk_t = 5.0f, breath_t = 0.0f, fire_t = 0.0f, roar_t = 20.0f;

    // world watcher state
    bool in_play = false;
    uint32_t seen_float = 0, seen_slash = 0, seen_shot = 0;
    int last_floor = 0;
    Hero old_hero{};
    bool has_old_hero = false;
    float step_acc = 0.0f;
    std::unordered_map<int, FoeSnap> foes;
    bool boss_seen = false;
    bool stairs_open = false;
    float cry_t = 0.0f;
    bool has_ui = false;
    UiAudioState old_ui{};

    void init(bool enabled, const std::string& data_dir);
    // where a pack file is (the game's data folder, or a Godot 6.x copy), empty when nowhere
    static std::string find_pack(const std::string& data_dir, const std::string& file);
    void add_pack(const std::string& path);
    void shutdown();
    void set_volumes(int mvol, int svol);
    void play(const std::string& name, float db = 0.0f, float pitch = 1.0f);
    void at(const std::string& name, float x, float y, float db = 0.0f, float pitch = 1.0f);
    void update(float dt, const World& w, bool playing, const UiAudioState& ui);
    void play_synth(const std::string& name, float db = 0.0f); // one of synth.cpp's sounds
    // a curse sigil or dark wish was just bound: layered real boss/monster spawn roars from the packs
    void curse_bound(const std::string& key, bool is_void, bool is_wish);

private:
    float randf();
    float randf_range(float a, float b);
    int randi(int n);
    float music_gain() const;
    float sound_gain() const;
    SfxGroup* get_sfx(const std::string& name);
    void play_raw(const std::string& name, float db, float pitch, float atten, float pan, bool force = false);
    void load_slot(MusicSlot& slot, const ZipPack& pack, const std::string& entry, bool loops);
    void unload_slot(MusicSlot& slot);
    void start_track(const std::string& track, bool again = false);
    void hush_music();
    bool music_on() const;
    void play_victory();
    void tick_music(float dt, const World& w, bool muffled);
    void tick_beds(float dt, const World& w);
    void tick_noises(float dt, const World& w);
    void watch_world(float dt, const World& w);
    void watch_hero(const World& w, bool inv_open);
    void watch_foes(float dt, const World& w);
    void watch_ui(const UiAudioState& ui);
    void on_skill(const std::string& cls, float x, float y);
    void on_slash(const World& w, const Slash& s);
    void on_shot(const World& w, const Shot& p);
    void on_text(const World& w, const Float& f);
};
