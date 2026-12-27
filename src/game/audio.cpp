// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later

#include "audio.h"
#include "../core/synth.h"
#include "../core/audio_pack.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <sys/stat.h>

namespace {
constexpr float FADE = 2.0f;
constexpr float HEAR = 9.0f;
constexpr float TAU_F = 6.2831853f;

struct MixEntry { const char* name; float db; float gap; float pitch; };
// port: game_audio.gd MIX
const MixEntry MIX[] = {
    {"swing", -10, 0.06f, 1.0f}, {"swing_big", -8, 0.1f, 0.9f}, {"slice", -9, 0.1f, 1.0f}, {"bow", -6, 0.06f, 1.0f},
    {"cast", -11, 0.1f, 1.1f}, {"bolt", -10, 0.08f, 1.0f}, {"magic", -8, 0.2f, 1.0f}, {"holy", -7, 0.5f, 1.0f}, {"fire", -8, 0.3f, 1.0f},
    {"hit", -5, 0.05f, 1.0f}, {"blade", -8, 0.06f, 1.0f}, {"block", -7, 0.1f, 1.0f}, {"hurt", -3, 0.1f, 0.85f}, {"thud", -5, 0.12f, 0.8f},
    {"boom", -2, 0.15f, 0.8f}, {"gong", -3, 1.0f, 0.7f}, {"bell", -9, 1.0f, 0.6f}, {"glass", -9, 0.3f, 0.9f}, {"fall", -2, 1.0f, 0.8f},
    {"step", -17, 0.12f, 1.0f}, {"step_snow", -18, 0.12f, 1.0f}, {"dash", -6, 0.1f, 1.1f}, {"door_open", -6, 0.1f, 1.0f}, {"door_close", -5, 0.1f, 1.0f},
    {"rocks", -4, 0.15f, 0.9f}, {"chest", -5, 0.2f, 1.0f}, {"coin", -14, 0.2f, 1.0f}, {"coins", -7, 0.15f, 1.0f}, {"bottle", -6, 0.1f, 1.0f},
    {"drink", -5, 0.1f, 1.0f}, {"loot", -8, 0.2f, 1.0f}, {"armor", -8, 0.2f, 1.0f}, {"draw", -9, 0.2f, 1.0f}, {"ring", -7, 0.2f, 1.0f},
    {"rare", -5, 0.6f, 1.0f}, {"levelup", -4, 0.5f, 1.0f}, {"shrine", -5, 0.4f, 1.0f}, {"page", -9, 0.08f, 1.0f}, {"book", -7, 0.08f, 1.0f},
    {"book_close", -7, 0.08f, 1.0f}, {"click", -11, 0.05f, 1.0f}, {"tick", -19, 0.04f, 1.15f},
    {"slime", -6, 0.08f, 1.0f}, {"goblin", -8, 0.1f, 1.0f}, {"orc", -7, 0.1f, 1.0f}, {"bones", -6, 0.08f, 1.0f}, {"shade", -8, 0.1f, 1.0f},
    {"giant", -5, 0.1f, 1.0f}, {"beast", -7, 0.1f, 1.0f}, {"imp", -8, 0.1f, 1.1f}, {"roar", -1, 0.8f, 0.85f}, {"bite", -5, 0.2f, 1.0f}, {"chain", -9, 0.2f, 1.0f},
    {"x_drip", -3, 0.3f, 1.0f}, {"x_bone", -4, 0.5f, 0.9f}, {"x_growl", -5, 1.0f, 0.9f}, {"x_moan", -6, 1.0f, 0.9f}, {"x_ghost", -3, 1.0f, 1.0f},
    {"x_laugh", -8, 4.0f, 0.9f}, {"x_gate", -4, 2.0f, 0.9f}, {"x_bubble", -4, 0.5f, 1.0f}, {"x_goblin", -5, 0.8f, 1.0f}, {"x_dragon", 0, 6.0f, 0.8f},
    {"x_breath", -7, 1.0f, 1.0f}, {"x_fire", -6, 0.5f, 1.0f},
    {"x_scream", -9, 22.0f, 0.9f}, {"x_spirit", -6, 6.0f, 0.9f}, {"x_horror", -9, 60.0f, 0.9f}, {"x_crow", -9, 40.0f, 0.9f},
};

const MixEntry* find_mix(const std::string& n) {
    for (const MixEntry& m : MIX) if (n == m.name) return &m;
    return nullptr;
}

float db_to_linear(float db) { return std::pow(10.0f, db / 20.0f); }

bool file_exists(const std::string& p) {
    struct stat st{};
    return stat(p.c_str(), &st) == 0 && S_ISREG(st.st_mode);
}

// port: game_audio.gd BIOMES (10 base biomes)
const char* BIOME_TRACKS[10][2] = {
    {"d_tombs", "d_drone"}, {"d_wind", "d_echoes"}, {"d_apparitions", "mire"}, {"d_temple", "d_tombs"}, {"d_wind", "frozen"},
    {"d_echoes", "crystal"}, {"d_drone", "obsidian"}, {"d_waste", "volcanic"}, {"d_apparitions", "flesh"}, {"d_temple", "abyss"},
};
// fallback tracks in audio-2.zip if ambience-2.zip is absent
const char* BIOME_FALLBACK[10][2] = {
    {"crypt", "crypt2"}, {"goblin", "goblin2"}, {"mire", "mire2"}, {"tomb", "tomb2"}, {"frozen", "frozen2"},
    {"crystal", "crystal2"}, {"obsidian", "obsidian2"}, {"volcanic", "volcanic2"}, {"flesh", "abyss"}, {"abyss", "tomb"},
};
const char* BEDS[10] = {"crypt", "cave", "swamp", "tomb", "frozen", "drips", "obsidian", "lava", "belly", "abyss"};

const std::vector<const char*> NOISES[10] = {
    {"x_drip", "x_bone", "x_moan", "x_ghost", "x_gate", "x_spirit", "x_crow"},
    {"x_goblin", "x_goblin", "x_drip", "x_growl", "x_bone", "x_scream"},
    {"x_bubble", "x_bubble", "x_moan", "x_drip", "x_crow", "x_spirit"},
    {"x_bone", "x_ghost", "x_gate", "x_moan", "x_laugh", "x_spirit"},
    {"x_ghost", "x_bone", "x_growl", "x_drip", "x_spirit", "x_horror"},
    {"x_drip", "x_drip", "x_ghost", "x_gate", "x_spirit"},
    {"x_ghost", "x_growl", "x_gate", "x_laugh", "x_bone", "x_horror", "x_scream"},
    {"x_growl", "x_bone", "x_fire", "x_dragon", "x_scream"},
    {"x_drip", "x_moan", "x_growl", "x_bone", "x_laugh", "x_scream", "x_spirit"},
    {"x_ghost", "x_growl", "x_laugh", "x_moan", "x_dragon", "x_spirit", "x_horror"},
};

// port: game_audio.gd SPELL_SFX
struct SpellSfx { const char* spell; const char* a; const char* b; };
const SpellSfx SPELL_SFX[] = {
    {"Shield Bash", "block", "thud"}, {"War Cry", "gong", "swing_big"}, {"Leap Slam", "boom", "rocks"},
    {"Poison Blade", "draw", "bottle"}, {"Smoke Bomb", "dash", "magic"}, {"Fan of Knives", "blade", "swing"},
    {"Frost Nova", "glass", "magic"}, {"Flame Wave", "fire", "magic"}, {"Chain Lightning", "bolt", "magic"},
    {"Judgment", "holy", "thud"}, {"Consecrate", "holy", "bell"}, {"Divine Shield", "holy", "gong"},
    {"Snare Trap", "click", "chain"}, {"Piercing Shot", "bow", "blade"}, {"Rain of Arrows", "bow", "swing"},
    {"Lightning Bolt", "bolt", "cast"}, {"Healing Wave", "holy", "drink"}, {"Earthquake", "rocks", "boom"},
    {"Raise Archer", "bones", "bow"}, {"Bone Shield", "bones", "armor"}, {"Soul Harvest", "shade", "magic"},
    {"Smite", "holy", "bolt"}, {"Sanctuary", "holy", "bell"}, {"Guardian Angel", "rare", "holy"},
    {"Bladestorm", "swing_big", "blade"}, {"Avatar of War", "gong", "roar"}, {"Shadow Dance", "dash", "slice"}, {"Death Mark", "slice", "gong"},
    {"Meteor", "boom", "fire"}, {"Blizzard", "glass", "shade"}, {"Lay on Hands", "holy", "shrine"}, {"Last Stand", "gong", "holy"},
    {"Explosive Arrow", "bow", "fire"}, {"Call of the Wild", "beast", "x_growl"}, {"Chain Heal", "holy", "drink"}, {"Storm Totem", "bolt", "rocks"},
    {"Bone Golem", "giant", "bones"}, {"Summon Demon", "roar", "fire"}, {"Holy Nova", "holy", "boom"}, {"Divine Hymn", "holy", "bell"},
};

const char* cry_of(char k) { // port: game_audio.gd CRY
    switch (k) {
        case 'S': case 'J': return "slime";
        case 'G': case 'Q': return "goblin";
        case 'O': case 'N': case 'Y': return "orc";
        case 'A': return "bones";
        case 'W': case 'H': case 'R': case 'L': return "shade";
        case 'T': return "giant";
        case 'D': case 'X': case 'B': return "roar";
        case 'E': case 'U': return "imp";
        default: return "beast";
    }
}

bool is_loop_track(const std::string& t) {
    return t == "boss" || t == "boss2" || t == "boss3" || t == "reaper" || t == "hellboss";
}
} // namespace

float GameAudio::randf() {
    rng_st ^= rng_st << 13;
    rng_st ^= rng_st >> 17;
    rng_st ^= rng_st << 5;
    return (float)(rng_st & 0x00ffffffu) / (float)0x01000000u;
}
float GameAudio::randf_range(float a, float b) { return a + (b - a) * randf(); }
int GameAudio::randi(int n) { return n <= 1 ? 0 : (int)(randf() * (float)n) % n; }
float GameAudio::music_gain() const { return music_vol <= 0 ? 0.0f : std::pow((float)music_vol / 100.0f, 1.5f); }
float GameAudio::sound_gain() const { return sound_vol <= 0 ? 0.0f : std::pow((float)sound_vol / 100.0f, 1.5f); }

// the folders with the packs: the game's own (downloads land there), then a Godot 6.x copy
std::string GameAudio::find_pack(const std::string& data_dir, const std::string& file) {
    std::vector<std::string> dirs;
    if (const char* env = std::getenv("MRPG_AUDIO"); env && *env) dirs.push_back(env);
    if (!data_dir.empty()) dirs.push_back(data_dir + "/audio");
    if (const char* app = std::getenv("APPDATA"); app && *app) dirs.push_back(std::string(app) + "/Godot/app_userdata/MicroRPG/audio");
    if (const char* h = std::getenv("HOME"); h && *h) {
        dirs.push_back(std::string(h) + "/.local/share/godot/app_userdata/MicroRPG/audio");
        dirs.push_back(std::string(h) + "/Projects/micro-rpg/update");
    }
    for (const std::string& d : dirs)
        if (file_exists(d + "/" + file)) return d + "/" + file;
    return "";
}

void GameAudio::init(bool enabled, const std::string& data_dir) {
    if (!enabled) return;
    InitAudioDevice();
    if (!IsAudioDeviceReady()) return;
    ready = true;
    for (const AudioPack& p : AUDIO_PACKS) {
        std::string path = find_pack(data_dir, p.file);
        if (!path.empty()) add_pack(path);
    }
}

// a pack found at start or just downloaded: sounds that were missing load on their next use and the
// music is picked again with the new tracks
void GameAudio::add_pack(const std::string& path) {
    if (!ready) return;
    ZipPack& z = path.find("ambience-") != std::string::npos ? amb_pack : audio_pack;
    if (z.is_open() || !z.open(path)) return;
    for (auto it = sfx.begin(); it != sfx.end();) it = it->second.vars.empty() ? sfx.erase(it) : std::next(it);
    theme.clear();
    last_biome = -1;
    check_t = 0.0f;
}

void GameAudio::shutdown() {
    if (!ready) return;
    for (int i = 0; i < 2; i++) unload_slot(mus[i]);
    unload_slot(fanfare);
    for (int i = 0; i < 4; i++) unload_slot(bed[i]);
    for (auto& kv : sfx) {
        for (auto& v : kv.second.vars) {
            for (int a = 0; a < 2; a++) UnloadSoundAlias(v.alias[a]);
            UnloadSound(v.base);
        }
    }
    sfx.clear();
    for (auto& kv : synth) UnloadSound(kv.second);
    synth.clear();
    CloseAudioDevice();
    ready = false;
}

void GameAudio::set_volumes(int mvol, int svol) {
    music_vol = std::clamp(mvol, 0, 100);
    sound_vol = std::clamp(svol, 0, 100);
}

SfxGroup* GameAudio::get_sfx(const std::string& name) {
    auto it = sfx.find(name);
    if (it != sfx.end()) return it->second.vars.empty() ? nullptr : &it->second;
    SfxGroup& g = sfx[name];
    g.loaded = true;
    const ZipPack* pack = nullptr;
    std::string prefix = "sfx/" + name + ".";
    std::vector<std::string> files = audio_pack.list_prefix(prefix);
    if (!files.empty()) pack = &audio_pack;
    else {
        files = amb_pack.list_prefix(prefix);
        if (!files.empty()) pack = &amb_pack;
    }
    if (!pack) return nullptr;
    std::vector<unsigned char> data;
    for (const std::string& f : files) {
        if (!pack->read(f, data) || data.empty()) continue;
        Wave w = LoadWaveFromMemory(".ogg", data.data(), (int)data.size());
        if (w.frameCount == 0) continue;
        SfxGroup::Var v;
        v.base = LoadSoundFromWave(w);
        UnloadWave(w);
        v.alias[0] = LoadSoundAlias(v.base);
        v.alias[1] = LoadSoundAlias(v.base);
        g.vars.push_back(v);
    }
    return g.vars.empty() ? nullptr : &g;
}

void GameAudio::play_raw(const std::string& name, float db, float pitch, float atten, float pan, bool force) {
    if (!ready || sound_vol <= 0) return;
    const MixEntry* m = find_mix(name);
    if (!m) return;
    auto git = gap_until.find(name);
    if (!force && git != gap_until.end() && now_s < git->second) return;
    SfxGroup* g = get_sfx(name);
    if (!g) return;
    gap_until[name] = now_s + (double)m->gap;

    int n = (int)g->vars.size();
    int i = randi(n);
    if (n > 1 && last_var.count(name) && i == last_var[name]) i = (i + 1) % n;
    last_var[name] = i;

    SfxGroup::Var& v = g->vars[(size_t)i];
    Sound& s = v.next == 0 ? v.base : v.alias[v.next - 1];
    v.next = (v.next + 1) % 3;

    float vol = std::clamp(db_to_linear(m->db + db + randf_range(-1.5f, 1.0f)) * atten * sound_gain(), 0.0f, 1.0f);
    float pit = std::clamp(m->pitch * pitch * randf_range(0.94f, 1.07f), 0.35f, 2.5f);
    SetSoundVolume(s, vol);
    SetSoundPitch(s, pit);
    SetSoundPan(s, std::clamp(pan, 0.05f, 0.95f));
    PlaySound(s);
}

void GameAudio::play_synth(const std::string& name, float db) {
    if (!ready || sound_vol <= 0 || !synth_known(name)) return;
    auto it = synth.find(name);
    if (it == synth.end()) {
        std::vector<int16_t> pcm = synth_sfx(name);
        if (pcm.empty()) return;
        Wave wv{(unsigned int)pcm.size(), (unsigned int)SYNTH_RATE, 16, 1, pcm.data()};
        it = synth.emplace(name, LoadSoundFromWave(wv)).first; // copies the samples
    }
    SetSoundVolume(it->second, std::clamp(db_to_linear(-4.0f + db) * sound_gain(), 0.0f, 1.0f));
    SetSoundPitch(it->second, 1.0f);
    SetSoundPan(it->second, 0.5f);
    PlaySound(it->second);
}

// Real recorded boss/monster spawn roars from the audio packs (no synthesized code sounds, no music)
void GameAudio::curse_bound(const std::string& key, bool is_void, bool is_wish) {
    if (is_wish) {
        bool abyss = key == "lifeless";
        if (abyss) {
            play_raw("x_dragon", 2.0f, 0.78f, 1.0f, 0.5f, true);
            play_raw("x_ghost",  2.0f, 0.72f, 1.0f, 0.5f, true);
            play_raw("shade",    4.0f, 0.68f, 1.0f, 0.5f, true);
        } else {
            play_raw("x_dragon", 2.0f, 1.00f, 1.0f, 0.5f, true);
            play_raw("roar",     2.0f, 0.85f, 1.0f, 0.5f, true);
            play_raw("boom",    -1.0f, 0.94f, 1.0f, 0.5f, true);
        }
    } else if (is_void) {
        play_raw("x_ghost",  2.0f, 0.80f, 1.0f, 0.5f, true);
        play_raw("roar",     1.0f, 0.82f, 1.0f, 0.5f, true);
        play_raw("shade",    4.0f, 0.75f, 1.0f, 0.5f, true);
    } else {
        play_raw("x_dragon", 1.0f, 1.18f, 1.0f, 0.5f, true);
        play_raw("roar",     2.0f, 1.00f, 1.0f, 0.5f, true);
        play_raw("giant",    2.0f, 0.80f, 1.0f, 0.5f, true);
    }
}

void GameAudio::play(const std::string& name, float db, float pitch) {
    play_raw(name, db, pitch, 1.0f, 0.5f);
}

void GameAudio::at(const std::string& name, float x, float y, float db, float pitch) {
    float hx = has_old_hero ? old_hero.x : x;
    float hy = has_old_hero ? old_hero.y : y;
    float dx = x - hx, dy = y - hy;
    float dist = std::hypot(dx, dy);
    float max_d = HEAR * 1.4f;
    if (dist > max_d) return;
    float atten = std::pow(std::clamp(1.0f - dist / max_d, 0.0f, 1.0f), 1.3f);
    // Raylib pan: 0.5 center, 1.0 left, 0.0 right
    float pan = 0.5f - (dx / (HEAR * 1.2f)) * 0.45f;
    play_raw(name, db, pitch, atten, pan);
}

void GameAudio::unload_slot(MusicSlot& slot) {
    if (slot.active) {
        StopMusicStream(slot.m);
        UnloadMusicStream(slot.m);
        slot.active = false;
    }
    slot.buf.clear();
    slot.track.clear();
    slot.vol = 0.0f;
}

void GameAudio::load_slot(MusicSlot& slot, const ZipPack& pack, const std::string& entry, bool loops) {
    unload_slot(slot);
    if (!pack.read(entry, slot.buf) || slot.buf.empty()) return;
    slot.m = LoadMusicStreamFromMemory(".ogg", slot.buf.data(), (int)slot.buf.size());
    if (slot.m.frameCount == 0) { slot.buf.clear(); return; }
    slot.m.looping = loops;
    slot.loops = loops;
    slot.active = true;
    slot.vol = 0.0f;
    SetMusicVolume(slot.m, 0.0f);
    PlayMusicStream(slot.m);
}

void GameAudio::start_track(const std::string& track, bool again) {
    if (track.empty()) return;
    if (track == mus[mus_cur].track && mus[mus_cur].active && !again) return;
    std::string entry = "music/" + track + ".ogg";
    const ZipPack* pack = nullptr;
    if (amb_pack.has(entry)) pack = &amb_pack;
    else if (audio_pack.has(entry)) pack = &audio_pack;
    if (!pack) return;
    mus_cur = 1 - mus_cur;
    load_slot(mus[mus_cur], *pack, entry, is_loop_track(track));
    mus[mus_cur].track = track;
}

void GameAudio::hush_music() {
    if (mus[mus_cur].active) mus_cur = 1 - mus_cur;
    unload_slot(mus[mus_cur]);
}

bool GameAudio::music_on() const {
    return mus[mus_cur].active && IsMusicStreamPlaying(mus[mus_cur].m);
}

void GameAudio::play_victory() {
    if (!ready || !audio_pack.is_open()) return;
    quiet_t = 7.5f;
    load_slot(fanfare, audio_pack, "music/victory.ogg", false);
    if (fanfare.active) {
        fanfare.vol = 1.0f;
        SetMusicVolume(fanfare.m, music_gain());
    }
}

void GameAudio::tick_music(float dt, const World& w, bool muffled) {
    quiet_t = std::max(0.0f, quiet_t - dt);
    float mg = music_gain();
    muffle_k += ((muffled ? 0.45f : 1.0f) - muffle_k) * std::min(1.0f, dt * 5.0f);

    if (fanfare.active) {
        UpdateMusicStream(fanfare.m);
        SetMusicVolume(fanfare.m, mg);
        if (!IsMusicStreamPlaying(fanfare.m)) unload_slot(fanfare);
    }

    for (int i = 0; i < 2; i++) {
        if (!mus[i].active) continue;
        UpdateMusicStream(mus[i].m);
        float goal = (i == mus_cur) ? (quiet_t > 0.0f ? 0.12f : 1.0f) : 0.0f;
        float step = dt / FADE;
        if (mus[i].vol < goal) mus[i].vol = std::min(goal, mus[i].vol + step);
        else mus[i].vol = std::max(goal, mus[i].vol - step);
        SetMusicVolume(mus[i].m, mus[i].vol * mg * muffle_k);
        if (i != mus_cur && mus[i].vol <= 0.001f) unload_slot(mus[i]);
    }

    check_t -= dt;
    if (check_t > 0.0f || (!audio_pack.is_open() && !amb_pack.is_open())) return;
    check_t = 0.25f;

    // port: _wanted()
    std::string want;
    int bi = -1;
    if (!in_play) want = "menu";
    else if (w.reaper.active && w.reaper.on) want = "reaper";
    else if (boss_seen && (w.is_hell_end(w.floor_num) || w.biome_idx() == VOID_BIOME)) want = "hellboss";
    else if (boss_seen) {
        if (w.floor_num < 25) want = "boss";
        else if (w.floor_num < 50) want = "boss2";
        else { const char* b3[3] = {"boss3", "boss", "boss2"}; want = b3[(w.floor_num / 5) % 3]; }
    } else if (w.is_safe) want = "safe";
    else { bi = std::clamp(w.biome_idx(), 0, 9); want = "b" + std::to_string(bi); }

    if (want != theme) {
        theme = want;
        playlist.clear();
        if (want == "menu") playlist = {"menu", "menu2"};
        else if (want == "safe") playlist = {"sanctuary", "sanctuary2"};
        else if (bi >= 0) {
            for (int k = 0; k < 2; k++) {
                std::string t = BIOME_TRACKS[bi][k];
                if (amb_pack.has("music/" + t + ".ogg") || audio_pack.has("music/" + t + ".ogg")) playlist.push_back(t);
                else playlist.push_back(BIOME_FALLBACK[bi][k]);
            }
        } else playlist = {want};
        list_idx = (in_play ? w.floor_num : 0) % (int)playlist.size();
        if (bi >= 0 && bi == last_biome) {
            rest_t = randf_range(32.0f, 102.0f);
            hush_music();
        } else {
            rest_t = 0.0f;
            start_track(playlist[(size_t)list_idx]);
        }
        if (bi >= 0) last_biome = bi;
    } else if (rest_t > 0.0f) {
        rest_t -= 0.25f;
        if (rest_t <= 0.0f && !playlist.empty()) {
            list_idx = (list_idx + 1) % (int)playlist.size();
            start_track(playlist[(size_t)list_idx], true);
        }
    } else if (!playlist.empty()) {
        MusicSlot& cur = mus[mus_cur];
        bool ending = false;
        if (cur.active && !cur.loops) {
            float len = GetMusicTimeLength(cur.m);
            float played = GetMusicTimePlayed(cur.m);
            if (!IsMusicStreamPlaying(cur.m) || (len > FADE + 1.0f && played > len - FADE - 0.4f)) ending = true;
        }
        if (cur.active && ending) {
            if (bi >= 0) { rest_t = randf_range(80.0f, 170.0f); hush_music(); }
            else {
                list_idx = (list_idx + 1) % (int)playlist.size();
                start_track(playlist[(size_t)list_idx], true);
            }
        }
    }
}

void GameAudio::tick_beds(float dt, const World& w) {
    if (!amb_pack.is_open()) return;
    std::string want[2];
    if (in_play && !w.is_safe) {
        want[0] = BEDS[std::clamp(w.biome_idx(), 0, 9)];
        if (w.dark) want[1] = "dark";
    }
    float sg = sound_gain();
    for (int l = 0; l < 2; l++) {
        int a = bed_cur[l];
        int b = (a % 2 == 0) ? a + 1 : a - 1;
        if (want[l] != bed_on[l]) {
            bed_on[l] = want[l];
            bed_cur[l] = b;
            if (!want[l].empty()) load_slot(bed[b], amb_pack, "amb/" + want[l] + ".ogg", true);
            else unload_slot(bed[b]);
        }
        float goal = (l == 0 ? 0.55f : 0.40f) * (music_on() ? 0.55f : 1.0f) * (boss_seen ? 0.4f : 1.0f);
        for (int k = l * 2; k <= l * 2 + 1; k++) {
            if (!bed[k].active) continue;
            UpdateMusicStream(bed[k].m);
            float g = (k == bed_cur[l] && !bed_on[l].empty()) ? goal : 0.0f;
            float step = dt / 3.0f;
            if (bed[k].vol < g) bed[k].vol = std::min(g, bed[k].vol + step);
            else bed[k].vol = std::max(g, bed[k].vol - step);
            SetMusicVolume(bed[k].m, bed[k].vol * sg);
            if (g == 0.0f && bed[k].vol <= 0.001f) unload_slot(bed[k]);
        }
    }
}

void GameAudio::tick_noises(float dt, const World& w) {
    if (w.is_safe || !w.hero.alive) return;
    float mx = w.hero.x, my = w.hero.y;
    int bi = std::clamp(w.biome_idx(), 0, 9);
    noise_t -= dt;
    if (noise_t <= 0.0f) {
        noise_t = randf_range(6.0f, 14.0f) * (w.dark ? 0.6f : 1.0f);
        const auto& pool = NOISES[bi];
        std::string n = pool[(size_t)randi((int)pool.size())];
        if (n == "x_laugh" && w.floor_num < 20) n = "x_ghost";
        float ang = randf() * TAU_F, dist = randf_range(5.0f, 10.0f);
        at(n, mx + std::cos(ang) * dist, my + std::sin(ang) * dist, randf_range(-5.0f, 0.0f), randf_range(0.85f, 1.05f));
    }
    lurk_t -= dt;
    if (lurk_t <= 0.0f) {
        lurk_t = randf_range(4.0f, 9.0f);
        std::vector<const Enemy*> near;
        for (const Enemy& e : w.enemies) {
            if (!e.boss && std::fabs(e.x - mx) < 11.0f && std::fabs(e.y - my) < 11.0f && !w.is_visible((int)e.x, (int)e.y))
                near.push_back(&e);
        }
        if (!near.empty()) {
            const Enemy* e = near[(size_t)randi((int)near.size())];
            at(cry_of(e->k), e->x, e->y, -3.0f, 0.8f);
        }
    }
    if (w.boss_alive() && !boss_seen) {
        roar_t -= dt;
        if (roar_t <= 0.0f) {
            roar_t = randf_range(25.0f, 45.0f);
            float ang = randf() * TAU_F;
            at("x_dragon", mx + std::cos(ang) * 9.0f, my + std::sin(ang) * 9.0f, -2.0f, 0.75f);
        }
    }
    breath_t -= dt;
    if (breath_t <= 0.0f && w.hero.hp < (int)(w.hero.max_hp * 0.3f)) {
        breath_t = randf_range(2.6f, 3.6f);
        play("x_breath", w.dark ? -4.0f : -8.0f);
    }
    fire_t -= dt;
    if (fire_t <= 0.0f) {
        fire_t = 1.6f;
        int x0 = std::max(0, (int)mx - 4), x1 = std::min(w.map.w - 1, (int)mx + 4);
        int y0 = std::max(0, (int)my - 4), y1 = std::min(w.map.h - 1, (int)my + 4);
        for (int y = y0; y <= y1; y++)
            for (int x = x0; x <= x1; x++)
                if (w.map.at(x, y) == tile::BRAZIER_LIT) { at("x_fire", (float)x + 0.5f, (float)y + 0.5f, 0.0f, randf_range(0.9f, 1.1f)); return; }
    }
}

void GameAudio::watch_ui(const UiAudioState& ui) {
    if (!has_ui) { old_ui = ui; has_ui = true; return; }
    if (ui == old_ui) return;
    if (ui.screen != old_ui.screen || ui.pause != old_ui.pause) play("click");
    else if (ui.bag != old_ui.bag) play(ui.bag ? "loot" : "book_close");
    else if (ui.map != old_ui.map || ui.tal != old_ui.tal) play((ui.map || ui.tal) ? "page" : "book_close");
    else play("tick");
    old_ui = ui;
}

void GameAudio::on_skill(const std::string& cls, float x, float y) {
    if (cls == "Warrior") { at("swing_big", x, y, 4.0f, 0.8f); at("slice", x, y); }
    else if (cls == "Rogue") { at("dash", x, y); at("slice", x, y, 2.0f); }
    else if (cls == "Mage") { at("cast", x, y, 3.0f, 0.9f); at("magic", x, y); }
    else if (cls == "Paladin" || cls == "Cleric") at("holy", x, y);
    else if (cls == "Ranger") at("bow", x, y, 2.0f);
    else if (cls == "Summoner") at("magic", x, y, 0.0f, 0.7f);
    else at("magic", x, y);
}

void GameAudio::on_slash(const World& w, const Slash& s) {
    const std::string& wt = w.hero.gear[WEAPON].kind;
    if (wt == "Sword" || wt == "Spear" || wt == "Scythe") at("swing", s.x, s.y);
    else if (wt == "Dagger" || wt == "Katana" || wt == "Shortsword") at("swing", s.x, s.y, -2.0f, 1.25f);
    else if (wt == "Axe" || wt == "Hammer" || wt == "Greatsword" || wt == "Flail" || wt == "Club" || wt == "Maul" || wt == "Poleaxe" || wt == "Halberd" || wt == "Mace")
        at("swing_big", s.x, s.y);
    else if (s.rad >= 3.0f) at("boom", s.x, s.y);
    else if (s.rad >= 1.0f) at("thud", s.x, s.y);
    else at("swing", s.x, s.y);
}

void GameAudio::on_shot(const World& w, const Shot& p) {
    if (!p.from_hero) { at("bolt", p.x, p.y, -3.0f, 0.85f); return; }
    const std::string& wt = w.hero.gear[WEAPON].kind;
    if (wt == "Bow" || wt == "Longbow") at("bow", p.x, p.y);
    else if (wt == "Crossbow") at("bow", p.x, p.y, 1.0f, 0.8f);
    else if (wt == "Staff" || wt == "Wand" || wt == "Scepter") at("cast", p.x, p.y);
    else at("bolt", p.x, p.y, -2.0f);
}

void GameAudio::on_text(const World& w, const Float& f) {
    const std::string& t = f.text;
    if (t.empty()) return;
    if (t[0] == '-') {
        if (t.find("BRN") != std::string::npos || t.find("PSN") != std::string::npos) return;
        if (t.find("LAVA") != std::string::npos || t.find("ACID") != std::string::npos || t.find("ICE") != std::string::npos) at("fire", f.x, f.y);
        else if (f.kind == 3) at("hurt", f.x, f.y);
        else at("hit", f.x, f.y);
    } else if (t == "BRAZIER LIT") at("fire", f.x, f.y, 4.0f);
    else if (t.rfind("CRIT", 0) == 0) { at("hit", f.x, f.y, 3.0f, 0.9f); at("blade", f.x, f.y); }
    else if (t == "FURY FULL!") { at("draw", f.x, f.y, 4.0f, 0.8f); at("swing_big", f.x, f.y); }
    else if (t == "BACKSTAB!") at("slice", f.x, f.y);
    else if (t == "BLOCK") at("block", f.x, f.y);
    else if (t.rfind("CHEST", 0) == 0) { at("chest", f.x, f.y); at("coins", f.x, f.y); }
    else if (t == "+1 POT") at("bottle", f.x, f.y);
    else if (t.rfind("LOOT", 0) == 0) at("loot", f.x, f.y);
    else if (t[0] == '*') at("rare", f.x, f.y);
    else if (t.rfind("SHRINE", 0) == 0 || t == "FULL MP!" || t == "RAGE!") at("shrine", f.x, f.y);
    else if (t == "OPEN") at("door_open", f.x, f.y);
    else if (t == "CLOSED") at("door_close", f.x, f.y);
    else if (t == "ENRAGED!") at("roar", f.x, f.y, 3.0f);
    else if (t == "RISE!") at("bones", f.x, f.y);
    (void)w;
}

void GameAudio::watch_hero(const World& w, bool inv_open) {
    const Hero& me = w.hero;
    Hero old = old_hero;
    old_hero = me;
    has_old_hero = true;
    if (old.alive != me.alive) {
        if (me.alive) play("holy");
        else { play("fall"); play("gong", -2.0f, 0.75f); }
    }
    if (!me.alive) return;
    float moved = std::hypot(me.x - old.x, me.y - old.y);
    if (moved < 1.5f) step_acc += moved;
    if (step_acc > 1.15f) {
        step_acc = 0.0f;
        play(w.biome_idx() == 4 && !w.is_safe ? "step_snow" : "step");
    }
    if (me.dash_cd > old.dash_cd + 0.4f) play("dash");
    if (me.pot < old.pot) play("drink");
    if (me.lv > old.lv) play("levelup");
    if (me.skill_cd > old.skill_cd + 0.4f) on_skill(me.cls, me.x, me.y);
    if (me.spell_n > old.spell_n) {
        const char* sname = spell_name(me.cls, me.spell_last);
        bool played = false;
        for (const SpellSfx& sp : SPELL_SFX) {
            if (std::string(sname) == sp.spell) {
                at(sp.a, me.x, me.y, 2.0f, 1.0f);
                if (sp.b) at(sp.b, me.x, me.y, 0.0f, 1.0f);
                played = true; break;
            }
        }
        if (!played) at("magic", me.x, me.y);
    }
    if (me.ult == 0 && old.ult >= 100) {
        play("gong", 0.0f, 0.9f);
        play((me.cls == "Paladin" || me.cls == "Cleric") ? "holy" : "boom");
    }
    if (me.ult >= 100 && old.ult < 100) play("draw");
    if (w.is_safe && me.gold < old.gold) play("coins");
    else if (me.gold > old.gold) play(inv_open ? "coins" : "coin");
    for (int k = 0; k < SLOT_N; k++) {
        if (me.gear[(size_t)k].name != old.gear[(size_t)k].name) {
            play(k == WEAPON ? "draw" : (k == RING || k == NECK) ? "ring" : "armor");
            break;
        }
    }
}

void GameAudio::watch_foes(float dt, const World& w) {
    cry_t -= dt;
    float mx = w.hero.x, my = w.hero.y;
    std::unordered_map<int, FoeSnap> near;
    bool boss = false;
    for (const Enemy& e : w.enemies) {
        if (e.boss && w.is_explored((int)e.x, (int)e.y)) boss = true;
        if (std::fabs(e.x - mx) > 13.0f || std::fabs(e.y - my) > 13.0f) continue;
        near[e.id] = FoeSnap{e.x, e.y, e.k, e.chase};
        auto it = foes.find(e.id);
        if (e.chase && !e.boss && cry_t <= 0.0f && it != foes.end() && !it->second.chase && w.is_visible((int)e.x, (int)e.y)) {
            cry_t = 1.6f;
            at(cry_of(e.k), e.x, e.y, -5.0f, 1.08f);
        }
    }
    for (const auto& kv : foes) {
        if (near.count(kv.first)) continue;
        const FoeSnap& d = kv.second;
        if (std::fabs(d.x - mx) > 10.0f || std::fabs(d.y - my) > 10.0f) continue;
        at(cry_of(d.k), d.x, d.y, 0.0f, 0.88f);
        if (d.k == 'E') at("boom", d.x, d.y, -4.0f);
        else if (d.k == 'T') at("rocks", d.x, d.y);
    }
    foes = std::move(near);
    if (boss && !boss_seen) { play("roar", 2.0f); play("gong"); }
    else if (boss_seen && !boss && !w.boss_alive() && w.hero.alive) play_victory();
    boss_seen = boss;
}

void GameAudio::watch_world(float dt, const World& w) {
    bool fresh = !in_play || w.floor_num < last_floor;
    if (fresh) {
        in_play = true;
        seen_float = 0; seen_slash = 0; seen_shot = 0;
        for (const Float& f : w.floats) seen_float = std::max(seen_float, f.seq);
        for (const Slash& s : w.slashes) seen_slash = std::max(seen_slash, s.seq);
        for (const Shot& p : w.shots) seen_shot = std::max(seen_shot, p.seq);
        last_floor = w.floor_num;
        old_hero = w.hero; has_old_hero = true;
        foes.clear(); boss_seen = false; stairs_open = w.stairs_unlocked();
        return;
    }
    if (w.floor_num != last_floor) {
        last_floor = w.floor_num;
        foes.clear(); boss_seen = false; stairs_open = w.stairs_unlocked();
        play("door_open", 0.0f, 0.8f); play("rocks", -4.0f, 0.8f);
        old_hero = w.hero;
    }
    watch_hero(w, old_ui.bag);
    uint32_t tf = seen_float;
    for (const Float& f : w.floats) if (f.seq > seen_float) { on_text(w, f); tf = std::max(tf, f.seq); }
    seen_float = tf;
    uint32_t ts = seen_slash;
    for (const Slash& s : w.slashes) if (s.seq > seen_slash) { on_slash(w, s); ts = std::max(ts, s.seq); }
    seen_slash = ts;
    uint32_t tp = seen_shot;
    for (const Shot& p : w.shots) if (p.seq > seen_shot) { on_shot(w, p); tp = std::max(tp, p.seq); }
    seen_shot = tp;

    watch_foes(dt, w);
    tick_noises(dt, w);
    bool open = w.stairs_unlocked();
    if (open && !stairs_open && !w.is_safe) { play("door_close", 2.0f, 0.65f); play("chain"); }
    stairs_open = open;
}

void GameAudio::update(float dt, const World& w, bool playing, const UiAudioState& ui) {
    if (!ready) return;
    now_s += (double)dt;
    watch_ui(ui);
    if (playing) watch_world(dt, w);
    else in_play = false;
    bool muffled = in_play && (ui.pause || ui.bag || ui.map || ui.tal || !w.hero.alive);
    tick_music(dt, w, muffled);
    tick_beds(dt, w);
}
