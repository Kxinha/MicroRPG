// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// MicroRPG 7.0 with a window: title menu, save slots, class pick, the game, pause and death.
//   microrpg                      the title menu
//   microrpg --load N             straight into save slot N
//   microrpg --seed N --floor N --class Warrior [--auto] [--slot N]   straight into a new run (tests)
//   microrpg --shot FILE.png --frames N [--screen menu|slots|class|help|pause|dead] [--size WxH]
// --shot draws N frames (the bot plays when --auto is given), saves the picture and quits; it never
// reads or writes the saves.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <string>
#include <filesystem>
#include <sys/stat.h>
#include "raylib.h"
#include "rlgl.h"
#include "../core/bot.h"
#include "../core/goals.h"
#include "../core/achievements.h"
#include "../core/net.h"
#include "../core/online.h"
#include "../core/save.h"
#include "../core/world.h"
#include "ach_ui.h"
#include "audio.h"
#include "../core/audio_pack.h"
#include "bag_ui.h"
#include "catalog_ui.h"
#include "eternal_ui.h"
#include "menus.h"
#include "minimap.h"
#include "multi_ui.h"
#include "hud.h"
#include "curse_fx.h"
#include "tab_ui.h"
#include "options_ui.h"
#include "online_net.h"
#include "pack_fetch.h"
#include "ranking_ui.h"
#include "render.h"
#include "settings.h"
#include "skills_ui.h"
#include "soft_twin.h"
#include "mesa_win.h"
#include "update_boot.h"
#include "update_net.h"
#include "update_ui.h"
#include "ui.h"
#include "sanctuary_ui.h"

static std::string assets_dir() {
    if (const char* env = std::getenv("MRPG_ASSETS")) return env;
    return std::string(GetApplicationDirectory()) + "assets";
}

static bool save_shot(const std::string& path) {
    Image img = LoadImageFromScreen();
    bool ok = ExportImage(img, path.c_str());
    UnloadImage(img);
    return ok;
}

// where the saves live: $XDG_DATA_HOME/microrpg7, %APPDATA%/microrpg7, or ~/.local/share/microrpg7
static std::string save_dir() {
    const char* x = std::getenv("XDG_DATA_HOME");
    const char* app = std::getenv("APPDATA");
    const char* h = std::getenv("HOME");
    std::string base = (x && *x) ? x : (app && *app) ? app : std::string(h ? h : ".") + "/.local/share";
    std::string d = base + "/microrpg7";
    std::error_code ec;
    std::filesystem::create_directories(d, ec);
    return d;
}

// port: main.gd gpu_id, the name of the GPU the game draws with (vendor and renderer of the GL context)
#if defined(_WIN32)
#define MRPG_GLAPI __stdcall
#else
#define MRPG_GLAPI
#endif
#if defined(MRPG_SOFTWARE)
// MicroRPG-software.exe: the processor paints (Raylib's rlsw), which Auto graphics take as a soft GPU
static std::string gpu_id() { return "raylib software rasterizer"; }
#else
#if defined(_WIN32)
// looked up at run time: an import of opengl32.dll would load Windows' own before the game can point
// Windows at Mesa's (mesa_win.h); GLFW loads opengl32.dll itself in InitWindow
extern "C" __declspec(dllimport) void* __stdcall GetModuleHandleA(const char* name);
extern "C" __declspec(dllimport) void* __stdcall GetProcAddress(void* module, const char* name);
static const unsigned char* gl_string(unsigned int name) {
    void* gl = GetModuleHandleA("opengl32.dll");
    using Fn = const unsigned char*(MRPG_GLAPI*)(unsigned int);
    Fn f = gl ? (Fn)GetProcAddress(gl, "glGetString") : nullptr;
    return f ? f(name) : nullptr;
}
#else
extern "C" const unsigned char* MRPG_GLAPI glGetString(unsigned int name);
static const unsigned char* gl_string(unsigned int name) { return glGetString(name); }
#endif
static std::string gpu_id() {
    const unsigned char* v = gl_string(0x1F00); // GL_VENDOR
    const unsigned char* r = gl_string(0x1F01); // GL_RENDERER
    std::string id = std::string(v ? (const char*)v : "") + " " + (r ? (const char*)r : "");
    while (!id.empty() && id.back() == ' ') id.pop_back();
    while (!id.empty() && id.front() == ' ') id.erase(id.begin());
    return id;
}
#endif

// No OpenGL 2.1 window (no GPU driver, or a GPU older than 2006): say why instead of closing in
// silence. Exit code 3 tells the Linux launcher to try once more with Mesa's software OpenGL.
#if defined(_WIN32)
extern "C" __declspec(dllimport) int __stdcall MessageBoxA(void* wnd, const char* text, const char* caption, unsigned type);
#endif
static constexpr int EXIT_NO_GL = 3;
static void no_gl_message() {
    const char* msg = "MicroRPG could not open its window: the graphics driver gives no OpenGL 2.1.\n\n"
                      "Install or update the driver of your graphics card (Intel, AMD or NVIDIA) and start the game again.";
    std::fprintf(stderr, "%s\n", msg);
#if defined(_WIN32)
    MessageBoxA(nullptr, msg, "MicroRPG", 0x10); // MB_ICONERROR
#endif
}

static bool key_any(std::initializer_list<int> keys) {
    for (int k : keys) if (IsKeyPressed(k)) return true;
    return false;
}
static bool key_rep(std::initializer_list<int> keys) {
    for (int k : keys) if (IsKeyPressed(k) || IsKeyPressedRepeat(k)) return true;
    return false;
}
// arrows and WS move a selection inside [lo, hi]
static void move_sel(int& sel, int lo, int hi) {
    if (key_rep({KEY_DOWN, KEY_S})) sel = std::min(hi, sel + 1);
    if (key_rep({KEY_UP, KEY_W})) sel = std::max(lo, sel - 1);
}

// port: main.gd _cli_update, `--check-update` and `--update` with no window. Exit codes: 0 up to date (or
// --update installed it), 10 an update is pending, 2 offline with no known update, 1 failed, 4 updates off.
static int cli_update(const std::string& data, bool install) {
    if (!updates_enabled()) { std::printf("update: off in this build\n"); return 4; }
    GameUpdater u;
    u.setup(data);
    u.check();
    u.wait();
    GameUpdater::View v = u.view();
    if (v.state == UpdState::Current) { std::printf("update: up to date (%s)\n", MRPG_VERSION); return 0; }
    if (v.state == UpdState::Offline) { std::printf("update: %s\n", v.note.c_str()); return 2; }
    bool retry = install && !v.m.version.empty() && v.m.files.count(update_platform()); // the screen's Try again
    if (v.state == UpdState::Failed && !retry) { std::printf("update: failed: %s\n", v.error.c_str()); return 1; }
    std::printf("update: %s pending (running %s)\n", v.m.version.c_str(), MRPG_VERSION);
    if (!install) return 10;
    u.install();
    u.wait();
    v = u.view();
    if (v.state != UpdState::Restarting) { std::printf("update: failed: %s\n", v.error.c_str()); return 1; }
    std::printf("update: installed %s\n", v.m.version.c_str());
    return 0;
}

int main(int argc, char** argv) {
    { // port: boot.gd, a newer version installed by the in-game updater starts instead of this one
        int booted = update_boot(save_dir(), argc, argv);
        if (booted >= 0) return booted;
    }
    if (argc == 2 && (std::string(argv[1]) == "--version" || std::string(argv[1]) == "--check-update" || std::string(argv[1]) == "--update")) {
        update_boot_ok(save_dir()); // this version started fine
        if (std::string(argv[1]) == "--version") { std::printf("%s\n", MRPG_VERSION); return 0; }
        return cli_update(save_dir(), std::string(argv[1]) == "--update");
    }
    uint64_t seed = (uint64_t)std::time(nullptr);
    int slot = 1, load_slot = 0;
    int floor = 1, frames = 90, sw = 1280, sh = 720;
    std::string cls = "Warrior", shot, shot_screen;
    bool auto_play = false, direct = false;
    bool open_bag_at_start = false; // --bag: screenshots show the bag on their last frame
    bool open_tal_at_start = false; // --talents: same for the ability screen (T)
    bool open_attr_at_start = false;// --attrs: attributes tab of T
    bool open_sb_at_start = false;  // --spellbook: spellbook tab of T
    bool open_map_at_start = false; // --bigmap: same for the big map (M)
    bool open_tab_at_start = false; // --tab: screenshots show the TAB stats & party panel
    int start_lv = 1;               // --lv: debug, the hero starts at this level (spell screenshots)
    int shot_page = 0;              // --page: the page of a screen in a picture (catalog, multi)
    bool near_boss = false;         // --boss: debug, a sturdy hero starts next to the boss (boss screenshots)
    std::string start_wish;
    std::string bind_key;           // --bind KEY: debug, a sigil is bound on the 3rd frame (CURSE BOUND screenshots)         // --wish h|v|hv: debug, the floor starts under Death Wish and/or Lifeless Void
    bool shot_pings = false;        // --pings: pictures of the party marks (one near, one on a monster, one far away)
    bool shot_low = false;          // --low: pictures with the Low graphics (they draw High otherwise)
    bool shot_fps = false;          // --fps: show the FPS & ping pill in pictures
    bool god_mode = false;          // --god: debug, hero stays alive with full HP for stress tests
    bool prof_on = false;           // --profile: print per-phase frame timings at exit
    int cli_host_port = 0;          // --host PORT: start hosting immediately (for MP tests)
    std::string cli_join;           // --join IP:PORT: join a host immediately (for MP tests)
    std::string cli_join_ui;        // --join-ui IP:PORT: connect interactively and open Screen::Heroes (for MP tests)
    std::string cli_name = "Hero";  // --name NAME: character name for --join / --join-ui
    std::string cli_owner;          // --owner ID: persistent player_id for --join / --join-ui tests
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        auto next = [&]() { return i + 1 < argc ? std::string(argv[++i]) : std::string(); };
        if (a == "--seed") { seed = std::strtoull(next().c_str(), nullptr, 10); direct = true; }
        else if (a == "--floor") { floor = std::atoi(next().c_str()); direct = true; }
        else if (a == "--class") { cls = next(); direct = true; }
        else if (a == "--auto") { auto_play = true; direct = true; }
        else if (a == "--shot") shot = next();
        else if (a == "--screen") shot_screen = next();
        else if (a == "--frames") frames = std::atoi(next().c_str());
        else if (a == "--page") shot_page = std::atoi(next().c_str());
        else if (a == "--bag") open_bag_at_start = true;
        else if (a == "--talents") open_tal_at_start = true;
        else if (a == "--attrs") open_attr_at_start = true;
        else if (a == "--spellbook") open_sb_at_start = true;
        else if (a == "--bigmap") open_map_at_start = true;
        else if (a == "--tab") open_tab_at_start = true;
        else if (a == "--pings") { shot_pings = true; direct = true; }
        else if (a == "--low") shot_low = true;
        else if (a == "--fps") shot_fps = true;
        else if (a == "--god") { god_mode = true; direct = true; }
        else if (a == "--profile") prof_on = true;
        else if (a == "--host") { cli_host_port = std::clamp(std::atoi(next().c_str()), 1, 65535); direct = true; }
        else if (a == "--join") { cli_join = next(); direct = true; }
        else if (a == "--join-ui") { cli_join_ui = next(); }
        else if (a == "--name") { cli_name = next(); }
        else if (a == "--owner") { cli_owner = next(); }
        else if (a == "--slot") slot = std::clamp(std::atoi(next().c_str()), 1, MAX_SLOTS);
        else if (a == "--load") { load_slot = std::clamp(std::atoi(next().c_str()), 1, MAX_SLOTS); slot = load_slot; direct = true; }
        else if (a == "--boss") { near_boss = true; direct = true; }
        else if (a == "--wish") { start_wish = next(); direct = true; }
        else if (a == "--bind") { bind_key = next(); direct = true; }
        else if (a == "--lv") { start_lv = std::atoi(next().c_str()); direct = true; }
        else if (a == "--size") { std::string s = next(); std::sscanf(s.c_str(), "%dx%d", &sw, &sh); }
        else { std::fprintf(stderr, "unknown option %s\n", a.c_str()); return 1; }
    }
    if (!shot.empty() && shot_screen.empty() && cli_join_ui.empty()) direct = true; // old screenshot calls go straight to the game

    unsigned flags = FLAG_WINDOW_RESIZABLE | FLAG_MSAA_4X_HINT;
    if (shot.empty()) flags |= FLAG_VSYNC_HINT;
    SetConfigFlags(flags);
    SetTraceLogLevel(LOG_WARNING);
#if defined(_WIN32) && !defined(MRPG_SOFTWARE)
    const bool on_mesa = mesa_use(save_dir()); // MRPG_MESA=1: Mesa's OpenGL from the data folder (mesa_win.h)
#endif
    InitWindow(sw, sh, (std::string("MicroRPG v") + MRPG_VERSION).c_str()); // port: main.gd window_set_title
    if (!IsWindowReady()) {
#if defined(_WIN32) && !defined(MRPG_SOFTWARE)
        // Windows with no GPU driver: Mesa (every core) when it is here, else MicroRPG-software.exe, which
        // plays on one core while it downloads Mesa and then hands back (EXIT_MESA_READY)
        const std::string data = save_dir();
        if (on_mesa) { mesa_mark_bad(data); return EXIT_NO_GL; }
        for (int round = 0; round < 2; round++) {
            if (mesa_ready(data)) {
                int rc = mesa_relaunch(argc, argv);
                if (rc >= 0 && rc != EXIT_NO_GL) return rc;
            }
            int twin = run_software_twin(argc, argv);
            if (twin == EXIT_MESA_READY && mesa_ready(data)) continue;
            if (twin >= 0) return twin == EXIT_MESA_READY ? 0 : twin;
            break;
        }
#else
        int twin = run_software_twin(argc, argv);
        if (twin >= 0) return twin;
#endif
        no_gl_message();
        return EXIT_NO_GL;
    }
    if (!shot.empty()) SetTargetFPS(0);
    SetExitKey(KEY_NULL); // Esc goes back a screen, never closes the game by accident
    Art art;
    if (!art.load(assets_dir()) || !ui::load(assets_dir())) {
        std::fprintf(stderr, "art not found in %s (set MRPG_ASSETS)\n", assets_dir().c_str());
        CloseWindow();
        return 1;
    }

    const bool can_save = shot.empty(); // screenshots never touch the saves
    const std::string sdir = can_save ? save_dir() : "";
    const std::string cfg_path = can_save ? sdir + "/settings.json" : "";
    const std::string et_path = can_save ? sdir + "/eternal.json" : "";
    const std::string daily_path = can_save ? sdir + "/daily.json" : "";
    const std::string ach_path = can_save ? sdir + "/achievements.json" : "";
    const std::string cat_path = can_save ? sdir + "/codex.json" : "";
    const std::string goals_path = can_save ? sdir + "/goals.json" : "";
    const std::string rank_path = can_save ? sdir + "/ranking.json" : "";
    const std::string chars_path = can_save ? sdir + "/characters.json" : "";
    Settings cfg;
    if (can_save) load_settings(cfg_path, cfg);
    if (can_save) { // port: _starts_low, pictures (--shot) always draw the high graphics
        cfg.gpu = gpu_id();
        cfg.gfx_low = cfg.starts_low();
    }
    if (shot_low) cfg.gfx_mode = 2;
    if (shot_fps) cfg.show_fps = true;
    cfg.apply_video(!can_save);
    EternalTree eternal;
    if (can_save) load_eternal(et_path, eternal);
    DailyState daily;
    std::string today = daily_utc_date();
    if (can_save) daily.load_day(daily_path, today);
    Achievements ach;
    if (can_save) ach.load(ach_path);
    Catalog catalog;
    if (can_save) catalog.load(cat_path);
    RunGoals goals;
    if (can_save) goals.load(goals_path);
    Ranking ranking;
    if (can_save) ranking.load(rank_path);
    CharRoster roster;
    if (can_save) roster.load(chars_path);
    roster.path = chars_path;
    // port: main.gd player_id, a random id for this PC (16 hex digits), made once
    if (can_save && !online_pid_ok(cfg.player_id)) {
        cfg.player_id = online_new_pid(((unsigned long long)std::time(nullptr) << 20) ^ (unsigned long long)GetRandomValue(0, 1 << 30) ^ (unsigned long long)(GetTime() * 1e9));
        save_settings(cfg_path, cfg);
    }
    // port: online.gd, the online ranking (off while the address is empty, MICRORPG_RANK_URL for a test server)
    OnlineRank online;
    OnlineNet online_net;
    if (can_save) {
        const char* rank_env = std::getenv("MICRORPG_RANK_URL");
        online.setup(sdir + "/ranking_outbox.json", rank_env && *rank_env ? rank_env : ONLINE_URL);
        if (online.enabled()) online_net.start(sdir + "/online");
    }
    // port: updater.gd, the in-game updates: while one is pending the menu offers only Update and Quit
    GameUpdater upd;
    if (can_save) { upd.setup(sdir); upd.check(); }
    if (shot_screen == "update" || shot_screen == "update-dl") { // a picture of the update screen
        GameUpdater::View fake;
        fake.state = shot_screen == "update" ? UpdState::Needed : UpdState::Downloading;
        fake.m.version = "7.3.0";
        fake.m.notes = {"Much faster on Windows PCs with no graphics driver", "Updates now install from the main menu, no new download from the website",
                        "Fixed: the off hand blow"};
        fake.m.files[update_platform()] = UpdFile{"x.zip", std::string(64, '0'), 2600000};
        fake.from = "raw.githubusercontent.com";
        fake.done = 1100000;
        fake.total = 2600000;
        upd.show(fake);
    }
    bool boot_ok_sent = false;
    // port: main.gd debug_on, the debug keys (F1 bot, Page Down next floor) only for tests and MICRORPG_DEBUG=1;
    // a run with them is never sent to the online ranking
    const char* dbg_env = std::getenv("MICRORPG_DEBUG");
    const bool debug_on = direct || (dbg_env && *dbg_env && std::string(dbg_env) != "0");
    uint64_t deep_run = 0;
    int deep_sent = 0;
    std::string welcome_name, welcome_note;
    NetSession net;
    MultiUI multi_ui;
    EternalUI et_ui;
    EmberToast ember_toast; // port: eternal.gd toast, the Soul Ember card on any screen
    RankUI rank_ui;
    AchUI ach_ui;
    CatalogUI cat_ui;
    GameAudio audio;
    audio.init(can_save, sdir);
    audio.set_volumes(cfg.music_vol, cfg.sound_vol);
    // port: game_audio.gd _find_pack/_download, the recorded music comes once from GitHub or GitLab
    // (never in pictures, never while both volumes are 0)
    PackFetch fetch;
    bool packs_checked = false;
    auto want_packs = [&]() {
        if (!can_save || packs_checked || fetch.started() || cfg.music_vol + cfg.sound_vol == 0) return;
        packs_checked = true;
        std::vector<AudioPack> missing;
        for (int i = 0; i < AUDIO_PACK_N; i++)
            if (GameAudio::find_pack(sdir, AUDIO_PACKS[i].file).empty()) missing.push_back(AUDIO_PACKS[i]);
        fetch.start(sdir + "/audio", missing);
    };
    // MicroRPG-software.exe on Windows: Mesa downloads in the background, then the OpenGL game takes over
    PackFetch mesa_fetch;
    bool mesa_done = false;
#if defined(MRPG_SOFTWARE) && defined(_WIN32)
    if (can_save && mesa_pack() && !mesa_ready(sdir) && !mesa_bad(sdir)) mesa_fetch.start(mesa_dir(sdir), {*mesa_pack()});
#endif
    int exit_code = 0;
    std::string spath = slot_path(sdir, slot);
    const std::string last_file = sdir + "/last_slot.txt";
    if (can_save) {
        std::ifstream f(sdir + "/last_ip.txt");
        std::string raw;
        if (std::getline(f, raw)) multi_ui.addr = net_clean_addr(raw);
    } // port: the last host joined
    auto save_cfg = [&]() { if (can_save) save_settings(cfg_path, cfg); };
    SaveMeta metas[MAX_SLOTS];
    auto read_metas = [&]() {
        for (int s = 1; s <= MAX_SLOTS; s++) {
            std::string text;
            metas[s - 1] = can_save && read_file(slot_path(sdir, s), text) ? read_meta(text) : SaveMeta{};
        }
    };
    auto last_slot = [&]() {
        int s = 0;
        if (std::ifstream f(last_file); f) f >> s;
        return s >= 1 && s <= MAX_SLOTS && metas[s - 1].resumable() ? s : 0;
    };

    World w;
    Bot bot;
    View view;
    view.zoom = cfg.zoom;
    Screen screen = direct ? Screen::Play : Screen::Menu;
    { // port: main.gd _ready, the name is asked once at the first start (MICRORPG_NO_WELCOME skips it)
        const char* nw = std::getenv("MICRORPG_NO_WELCOME");
        if (can_save && !direct && roster.user.empty() && !(nw && *nw)) screen = Screen::Welcome;
    }
    Screen help_back = Screen::Menu, opt_back = Screen::Menu, cat_back = Screen::Menu;
    bool pause_open = false, victory_hidden = false;
    int menu_sel = MENU_SOLO, slot_sel = 1, mode_sel = 0, class_sel = 0, pause_sel = -1, hero_sel = 0;
    bool heroes_auto_routed = false;
    std::string pending_mode = "ENDLESS";
    std::string mp_kind; // "HOST" or "JOIN" while the mode and class screens serve a multiplayer game
    int mp_slot = 1, mp_sel = 1;   // port: net.mp_slot, the multiplayer save hosted (save_mp_N.json)
    SaveMeta mp_metas[MAX_SLOTS];
    float mp_autosave = 0;         // port: net.gd AUTOSAVE_S, the host saves every 120 s too
    OptionsUI opt_ui;
    ControlsUI ctl_ui;
    std::string status;
    int last_floor = 1;
    bool death_handled = false;
    float acc = 0;
    Input pending_in{}; // latches 1-frame key/HUD presses across high-FPS (>60 FPS) render frames until the next 60 Hz tick
    int frame = 0;
    bool bag_open = false, tal_open = false;
    SkillsUI skills_ui;
    BagUI bag;
    MiniMap minimap;
    bool map_open = false;
    Hud hud;
    CurseFx curse_fx; // the CURSE BOUND / DARK WISH moment
    int shop_click = 0; // sanctuary shop slot clicked on the strip, bought on the next tick
    DoubleTapDash dash_tap; // double-tap movement (WW/AA/SS/DD) triggers Dash
    float pending_dash_dx = 0.0f, pending_dash_dy = 0.0f;

    auto mp_path = [&](int s) { return sdir + "/save_mp_" + std::to_string(s) + ".json"; }; // port: SaveMgr.mp_path
    auto read_mp_metas = [&]() {
        for (int s = 1; s <= MAX_SLOTS; s++) {
            std::string text;
            mp_metas[s - 1] = can_save && read_file(mp_path(s), text) ? read_meta(text) : SaveMeta{};
        }
    };
    auto use_slot = [&](int s) {
        slot = s;
        spath = slot_path(sdir, slot);
        if (can_save) { std::ofstream f(last_file); f << slot; }
    };
    auto save_now = [&]() {
        if (!can_save || (net.running && !net.is_host)) return false; // a guest holds the host's world: never on its slots
        if (!w.hero.alive && !net.running) return false; // never save a dead solo run
        bool ok = save_file(w, spath);
        status = !ok ? "Save failed" : w.mode == "DAILY" ? std::string("Saved the Daily Challenge") : "Saved to slot " + std::to_string(slot);
        return ok;
    };
    auto enter_play = [&]() {
        screen = Screen::Play; pause_open = false; bag_open = false; tal_open = false; victory_hidden = false; acc = 0;
        pending_in = Input{};
        last_floor = w.floor_num; death_handled = false; status.clear();
        bot = Bot{};
        curse_fx.reset();
    };
    auto new_run = [&](const std::string& c) { // port: start_solo, a fresh seed every run
        w = World{};
        w.is_multiplayer = net.running;
        w.set_eternal(eternal.bonuses());
        uint64_t rseed = (pending_mode == "DAILY") ? daily_seed(today)
                       : ((uint64_t)std::time(nullptr) ^ ((uint64_t)GetRandomValue(0, 1 << 30) << 20));
        w.init_game(rseed, c, 1, pending_mode);
        w.hero.name = net.running && net.is_host ? net.local_name : (roster.user.size() >= 2 ? roster.user : std::string("Hero"));
        if (pending_mode == "DAILY") { // port: start_solo on SaveMgr.DAILY_SLOT
            w.daily_day = today;
            spath = daily_save_path(sdir);
            if (can_save) w.daily_ranked = daily.begin(daily_path, today, c);
        } else if (!net.running && can_save) {
            std::ofstream f(last_file);
            f << slot;
        }
        save_now(); // the slot is taken at once, so Return finds it
        enter_play();
    };
    // the class of the hero that plays a multiplayer game: the chosen character, or a new one made now
    auto mp_hero = [&](const std::string& hcls) {
        if (const RosterChar* rc = multi_ui.chosen(roster)) return *rc;
        RosterChar nc;
        nc.name = roster.user.size() >= 2 ? roster.user : "Hero";
        nc.cls = hcls;
        std::string cid = roster.create(nc.name, hcls); // kept for the next game when the name is free
        if (!cid.empty()) multi_ui.sel_char = roster.find(cid);
        return nc;
    };
    auto start_host = [&](const std::string& hcls) { // port: hosting a new game, its own save (never a solo slot)
        RosterChar hc = mp_hero(hcls);
        mp_kind.clear();
        if (!net.host(NET_DEFAULT_PORT)) {
            multi_ui.error = "Could not open TCP port " + std::to_string(NET_DEFAULT_PORT) + ". Another game may be hosting on this PC already.";
            read_mp_metas(); screen = Screen::MpSlots; return;
        }
        net.local_name = hc.name; net.local_cls = hc.cls;
        spath = mp_path(mp_slot); // port: net.host(..., mp_pick), its own multiplayer save, never a solo slot
        mp_autosave = 0;
        new_run(hc.cls);
    };
    auto start_join = [&](const std::string& hcls) { // fallback direct join
        RosterChar hc = mp_hero(hcls);
        mp_kind.clear();
        net.auto_join = true;
        net.local_owner = cfg.player_id;
        net.local_name = hc.name; net.local_cls = hc.cls;
        std::string ip; uint16_t port = NET_DEFAULT_PORT;
        net_split_addr(multi_ui.addr, ip, port);
        if (can_save) { std::ofstream f(sdir + "/last_ip.txt"); f << multi_ui.addr; }
        if (!net.join(ip, port)) { multi_ui.error = "Could not connect to " + ip; multi_ui.page = 1; screen = Screen::Multi; return; }
        multi_ui.error.clear();
        enter_play();
    };
    auto start_join_connect = [&]() { // port: main.gd _join_go -> connect first, host offers saved heroes (up to 6 slots)
        std::string ip; uint16_t port = NET_DEFAULT_PORT;
        net_split_addr(multi_ui.addr, ip, port);
        if (can_save) { std::ofstream f(sdir + "/last_ip.txt"); f << multi_ui.addr; }
        const RosterChar* rc = multi_ui.chosen(roster);
        net.auto_join = false;
        net.local_owner = cfg.player_id;
        net.local_name = rc ? rc->name : (roster.user.size() >= 2 ? roster.user : "Hero");
        net.local_cls = rc ? rc->cls : "Warrior";
        if (!net.join(ip, port)) { multi_ui.error = "Could not connect to " + ip; multi_ui.page = 1; screen = Screen::Multi; return; }
        multi_ui.error.clear();
        hero_sel = 0;
        heroes_auto_routed = false;
        mp_kind = "JOIN";
        screen = Screen::Heroes;
    };
    auto load_path_now = [&](const std::string& path) { // port: _resume_solo
        World fresh;
        if (!load_file(path, fresh)) return false;
        fresh.set_eternal(eternal.bonuses());
        w = std::move(fresh);
        spath = path;
        if (w.mode == "DAILY" && can_save) daily.load_day(daily_path, w.daily_day);
        enter_play();
        return true;
    };
    auto load_slot_now = [&](int s) {
        use_slot(s);
        return load_path_now(spath);
    };
    // port: main.gd _pick_mp_slot + net.host_saved: a saved multiplayer game opens at once, its friends
    // wait for their players; an empty or cleared one asks for the mode
    auto pick_mp_slot = [&](int s) {
        mp_slot = s;
        multi_ui.error.clear();
        const SaveMeta& m = mp_metas[s - 1];
        if (!m.resumable()) { mp_kind = "HOST"; mode_sel = 0; screen = Screen::Mode; return; }
        if (!net.host(NET_DEFAULT_PORT)) {
            multi_ui.error = "Could not open TCP port " + std::to_string(NET_DEFAULT_PORT) + ". Another game may be hosting on this PC already.";
            return;
        }
        if (!load_path_now(mp_path(s))) { net.close(); multi_ui.error = "That save could not be read."; screen = Screen::MpSlots; return; }
        w.is_multiplayer = true;
        w.party_to_away();
        w.dismiss_mercs_for_party();
        net.local_name = w.hero.name; net.local_cls = w.hero.cls;
        mp_autosave = 0;
        w.log_line = "Host :" + std::to_string(NET_DEFAULT_PORT) + " | Slot " + std::to_string(s);
    };
    // port: net.gd stop_session, leaving a game for the menu ends the LAN session (guests are told by the link closing)
    auto leave_net = [&]() { if (net.running) net.close(); mp_kind.clear(); };
    // port: main.gd _ping_here, a mark where the mouse points (on the big map too). On a monster it says
    // ATTACK, on loot LOOT, anywhere else GO HERE
    auto ping_here = [&](const std::string& kind) {
        Vector2 mouse = GetMousePosition();
        Vector2 wp = view.to_world(mouse);
        if (map_open && !w.curse_no_map()) {
            Rectangle b = big_map_rect(w, ui::LW, ui::LH);
            if (!CheckCollisionPointRec(mouse, b)) return;
            wp = {(mouse.x - b.x) * (float)w.map.w / b.width, (mouse.y - b.y) * (float)w.map.h / b.height};
        }
        std::string k = kind;
        if (k.empty()) {
            k = "go";
            for (const Enemy& e : w.enemies)
                if (e.hp > 0 && w.is_visible((int)e.x, (int)e.y) && std::hypot(e.x - wp.x, e.y - wp.y) < 1.2f) { k = "foe"; break; }
            if (k == "go")
                for (const Item& it : w.items)
                    if ((it.k == 'G' || it.k == 'M' || it.k == 'C') && std::hypot(it.x - wp.x, it.y - wp.y) < 0.8f) { k = "loot"; break; }
        }
        net.send_ping(w, wp.x, wp.y, k);
    };

    if (direct) {
        if (load_slot && can_save && load_slot_now(load_slot)) std::printf("loaded %s\n", spath.c_str());
        else {
            w.init_game(seed, cls, floor);
            while (w.hero.lv < start_lv) w.grant_xp(w.xp_for_next(w.hero.lv));
            if (!start_wish.empty()) {
                if (start_wish.find('h') != std::string::npos) w.curses.push_back("deathwish");
                if (start_wish.find('v') != std::string::npos) w.curses.push_back("lifeless");
                w.gen_floor();
            }
            if (near_boss) {
                w.hero.hp = w.hero.max_hp = 99999;
                for (const Enemy& e : w.enemies) {
                    if (!e.boss) continue;
                    for (float a = 0; a < 6.3f; a += 0.3f) {
                        float x = e.x + std::cos(a) * 4.0f, y = e.y + std::sin(a) * 4.0f;
                        if (w.can_stand(x, y) && w.has_los(x, y, e.x, e.y)) { w.hero.x = x; w.hero.y = y; break; }
                    }
                }
            }
            if (load_slot) std::fprintf(stderr, "slot %d: no save in %s\n", load_slot, spath.c_str());
            enter_play();
            if (cli_host_port > 0) {
                w.is_multiplayer = true;
                w.dismiss_mercs_for_party();
                net.host((uint16_t)cli_host_port);
            } else if (!cli_join.empty()) {
                w.is_multiplayer = true;
                w.dismiss_mercs_for_party();
                std::string ip; uint16_t port = NET_DEFAULT_PORT;
                net_split_addr(cli_join, ip, port);
                net.auto_join = true;
                net.local_owner = cli_owner.empty() ? cfg.player_id : cli_owner;
                net.local_name = cli_name;
                net.local_cls = cls;
                net.join(ip, port);
            }
            if (shot_pings) {
                w.party_join(2, "Lyra", "Mage");
                w.add_ping(1, w.hero.x + 2.5f, w.hero.y - 1.0f, "go");
                if (!w.enemies.empty()) w.add_ping(2, w.enemies[0].x, w.enemies[0].y, "foe");
                w.add_ping(2, (float)w.stairs.x + 0.5f, (float)w.stairs.y + 0.5f, "help");
            }
        }
        std::printf("seed %llu\n", (unsigned long long)seed);
    }
    if (!cli_join_ui.empty()) {
        multi_ui.addr = cli_join_ui;
        std::string ip; uint16_t port = NET_DEFAULT_PORT;
        net_split_addr(cli_join_ui, ip, port);
        net.auto_join = false;
        net.local_owner = cli_owner.empty() ? cfg.player_id : cli_owner;
        net.local_name = cli_name;
        net.local_cls = cls;
        net.join(ip, port);
        hero_sel = 0;
        heroes_auto_routed = false;
        mp_kind = "JOIN";
        screen = Screen::Heroes;
    }
    read_metas();
    // screenshots of the screens around the game
    if (shot_screen == "slots") screen = Screen::Slots;
    else if (shot_screen == "mode") screen = Screen::Mode;
    else if (shot_screen == "class") { class_sel = std::clamp(shot_page, 0, class_count() - 1); screen = Screen::Class; }
    else if (shot_screen == "help") screen = Screen::Help;
    else if (shot_screen == "options") screen = Screen::Options;
    else if (shot_screen == "controls") screen = Screen::Controls;
    else if (shot_screen == "eternal") { eternal.embers = 25; screen = Screen::Eternal; }
    else if (shot_screen == "achievements") { ach.got["first_blood"] = "2026-12-17"; ach.got["f10"] = "2026-12-17"; screen = Screen::Achievements; }
    else if (shot_screen == "catalog") { catalog.found["Sword:0"] = 1; catalog.found["Sword:4"] = 18; cat_ui.page = std::clamp(shot_page, 0, 2); screen = Screen::Catalog; }
    else if (shot_screen == "ranking") {
        ranking.top = {
            {"1", "Hero", "Paladin", 100, 74, 4120, 19, 1, "ENDLESS", false, "2026-12-17"},
            {"2", "Hero", "Mage", 50, 38, 1280, 9, 0, "TRIAL", true, "2026-12-17"},
        };
        rank_ui.tab = std::clamp(shot_page, 0, 2); // --page 1 or 2: an online board (made up, pictures only)
        if (rank_ui.tab > 0) {
            OnlineBoard b;
            b.top = {{"ana", "Lyra", "Mage", 255, 55, 3600, 30}, {"kxinha", "Zé", "Paladin", 140, 40, 2900, 24}, {"bram_br", "Bram", "Warrior", 37, 37, 1800, 18}};
            b.players = 3; b.me = 2;
            online.base = "pictures";
            online.boards[online_board(rank_ui.tab, daily_utc_date())] = b;
            roster.user = "kxinha";
        }
        screen = Screen::Ranking;
    } else if (shot_screen == "mpslots") { // pictures: a saved game with friends, a cleared one, an empty one
        mp_metas[0].ok = true; mp_metas[0].name = "Aldric"; mp_metas[0].cls = "Paladin"; mp_metas[0].lv = 24; mp_metas[0].gold = 18200;
        mp_metas[0].mode = "ENDLESS"; mp_metas[0].floor = 37; mp_metas[0].biome = "Frozen Depths";
        mp_metas[0].friends = {"Lyra Mage 22", "Bram Warrior 23", "Nyx Rogue 19", "Oren Cleric 21"};
        mp_metas[1].ok = true; mp_metas[1].name = "Aldric"; mp_metas[1].cls = "Ranger"; mp_metas[1].lv = 31; mp_metas[1].gold = 4200;
        mp_metas[1].mode = "TRIAL"; mp_metas[1].floor = 50; mp_metas[1].won = true;
        screen = Screen::MpSlots;
    } else if (shot_screen == "welcome") { welcome_name = "kxinha"; screen = Screen::Welcome;
    } else if (shot_screen == "multi") {
        roster.create("Aldric", "Paladin");
        roster.create("Lyra", "Mage");
        multi_ui.page = std::clamp(shot_page, 0, 1); // --page 1: Join a game
        if (multi_ui.page == 1) { multi_ui.sel_char = 0; multi_ui.addr = "26.12.34.56:7777"; }
        screen = Screen::Multi;
    } else if (shot_screen == "heroes" || shot_screen == "heroes-full" || shot_screen == "heroes-connecting") {
        multi_ui.addr = "26.12.34.56:7777";
        net.offers.clear();
        net.offers_in = (shot_screen != "heroes-connecting");
        if (shot_screen == "heroes") {
            net.offers = {
                {"h1", "Kxinha", "Mage",    28, 124, 124, 42, 18400},
                {"h2", "Kxinha", "Paladin", 21, 140, 140, 29, 9250},
                {"h3", "Kxinha", "Rogue",   14,  76,  76, 17, 3120},
            };
        } else if (shot_screen == "heroes-full") {
            net.offers = {
                {"h1", "Kxinha", "Mage",     28, 124, 124, 42, 18400},
                {"h2", "Kxinha", "Paladin",  24, 152, 152, 35, 12800},
                {"h3", "Kxinha", "Ranger",   19,  98,  98, 25,  7400},
                {"h4", "Kxinha", "Rogue",    16,  84,  84, 19,  4900},
                {"h5", "Kxinha", "Cleric",   12,  72,  72, 14,  2300},
                {"h6", "Kxinha", "Warrior",   8,  60,  60,  9,   950},
            };
        }
        hero_sel = 0;
        screen = Screen::Heroes;
    }
    else if (shot_screen == "pause" || shot_screen == "pause-options" || shot_screen == "dead" || shot_screen == "victory" || shot_screen == "vote") {
        w.init_game(seed, cls, shot_screen == "victory" ? 50 : (shot_screen == "vote" ? 10 : floor), shot_screen == "victory" ? "TRIAL" : "ENDLESS");
        enter_play();
        if (shot_screen == "pause") pause_open = true;
        else if (shot_screen == "pause-options") { pause_open = true; opt_back = Screen::Play; screen = Screen::Options; }
        else if (shot_screen == "victory") { w.won = true; w.hero.lv = 32; w.hero.kills = 480; w.hero.boss_kills = 9; w.hero.gold = 4200; }
        else if (shot_screen == "vote") {
            w.is_multiplayer = true;
            w.party_join(2, "Lyra", "Mage");
            w.party_join(3, "Bram", "Warrior");
            w.with_hero_pid(2, [&]() { w.curse_vote_start("tyrant"); });
        }
        else { w.hero.alive = false; w.hero.hp = 0; w.log_line = "Slain by Orc Brute on floor " + std::to_string(w.floor_num); }
    }
    bool quit = false;

    double t_tick = 0, t_world = 0, t_map = 0, t_hud = 0, t_swap = 0, t_all = 0;
    int prof_frames = 0;
    while (!WindowShouldClose() && !quit) {
        double f_t0 = prof_on ? GetTime() : 0.0;
        // F11 or Alt+Enter toggles full screen anywhere (except while waiting to bind a key)
        bool alt = IsKeyDown(KEY_LEFT_ALT) || IsKeyDown(KEY_RIGHT_ALT);
        if (!(screen == Screen::Controls && ctl_ui.waiting) && (IsKeyPressed(KEY_F11) || (alt && IsKeyPressed(KEY_ENTER)))) {
            cfg.fullscreen = !cfg.fullscreen;
            cfg.apply_video(!can_save);
            save_cfg();
        }
        want_packs();
        for (const std::string& pack : fetch.take_ready()) audio.add_pack(pack);
        for (const std::string& zip : mesa_fetch.take_ready()) mesa_done = mesa_unpack(zip, sdir);
        if (mesa_done && screen == Screen::Menu) { exit_code = EXIT_MESA_READY; quit = true; } // hands over at the menu
        if (online.enabled()) { // port: online.gd _pump and the HTTPRequest answers
            double now = GetTime();
            OnlineReq rq;
            if (online.next_send(now, rq)) online_net.send(rq);
            if (online.next_get(rq)) online_net.send(rq);
            OnlineAnswer an;
            while (online_net.take(an)) {
                if (an.req.post) online.on_sent(an.reached, an.code, now);
                else online.on_top(an.req.board, an.reached, an.code, an.body, now);
            }
        }
        int click = -1;
        BeginDrawing();
        ClearBackground(Color{8, 10, 15, 255}); // port: main.gd _gfx_setup clear color (0.03, 0.04, 0.06)
        // every screen is laid out on Godot's 800 x 560 canvas, stretched to the window; Low graphics draw
        // it at that size and enlarge the picture (port: _apply_gfx CONTENT_SCALE_MODE_VIEWPORT)
        ui::begin_frame(!cfg.gfx_high(), Color{8, 10, 15, 255});
        int cw = ui::LW, ch = ui::LH;
        int my_pid = net.running ? net.local_pid : 1;
        auto draw_paused_bg = [&]() {
            view.follow(w, cw, ch, my_pid);
            view.hi = cfg.gfx_high();
            draw_world(w, art, view, cw, ch);
            if (view.hi) ui::vignette();
            if (!w.curse_no_map()) draw_minimap(w, minimap, cw, ch, my_pid);
            draw_boss_bar(w, cw, ch);
            draw_floor_banner(w, cw, ch);
            draw_enemy_radar(w, cw, ch, my_pid);
            draw_hud(w, art, cfg, hud, cw, ch, auto_play, true, my_pid);
        };

        if (screen == Screen::Welcome) { // port: chars.gd _welcome_ok
            if (draw_welcome(welcome_name, welcome_note, art, cw, ch)) {
                std::string u = CharRoster::clean_user(welcome_name);
                int letters = 0;
                for (unsigned char c : u) if ((c & 0xC0) != 0x80) letters++;
                if (letters < 3) welcome_note = "At least 3 letters or digits";
                else { roster.user = u; roster.save(); welcome_note.clear(); screen = Screen::Menu; }
            }
        } else if (screen == Screen::Menu && upd.blocks_play()) { // port: _draw_update
            GameUpdater::View uv = upd.view();
            int ua = draw_update(art, uv, std::string("v") + MRPG_VERSION, cw, ch);
            if (ua == UPD_INSTALL) upd.install();
            else if (ua == UPD_QUIT) quit = true;
            if (uv.state == UpdState::Restarting) {
                if (update_restart(argc, argv)) quit = true;
                else upd.fail("Update installed, but MicroRPG could not start again. Open it yourself.");
            }
        } else if (screen == Screen::Menu) {
            if (!boot_ok_sent) { update_boot_ok(sdir); boot_ok_sent = true; }
            int ret = last_slot();
            if (ret == 0 && menu_sel == MENU_RETURN) menu_sel = MENU_SOLO;
            std::string label;
            if (ret) label = metas[ret - 1].cls + " LV " + std::to_string(metas[ret - 1].lv) + ", floor " + std::to_string(metas[ret - 1].floor);
            MenuInfo mi;
            mi.can_return = ret != 0;
            mi.return_label = label;
            mi.embers = eternal.embers;
            mi.cat_found = catalog.gear_found_count();
            mi.cat_total = catalog.gear_total_count();
            mi.ach_got = (int)ach.got.size();
            mi.ach_total = ACH_N;
            mi.version = std::string("v") + MRPG_VERSION;
            {
                GameUpdater::View uv = upd.view();
                std::string mnote = mesa_fetch.status();
                if (mesa_done) mnote = "Faster drawing is ready: it starts on the main menu";
                mi.note = !uv.note.empty() ? uv.note : !mnote.empty() ? mnote : fetch.status();
                if (uv.state == UpdState::Current && uv.note.empty()) mi.version += ", up to date";
            }
            click = draw_main_menu(art, menu_sel, mi, cw, ch);
            move_sel(menu_sel, ret ? MENU_RETURN : MENU_SOLO, MENU_QUIT);
            int act = click;
            if (key_any({KEY_ENTER, KEY_KP_ENTER, KEY_SPACE})) act = menu_sel;
            if (ret && IsKeyPressed(KEY_E)) act = MENU_RETURN;
            if (IsKeyPressed(KEY_ONE)) act = MENU_SOLO;
            if (IsKeyPressed(KEY_TWO)) act = MENU_MULTI;
            if (IsKeyPressed(KEY_T)) act = MENU_ETERNAL;
            if (IsKeyPressed(KEY_A)) act = MENU_ACH;
            if (IsKeyPressed(KEY_C)) act = MENU_CATALOG;
            if (IsKeyPressed(KEY_R)) act = MENU_RANKING;
            if (IsKeyPressed(KEY_H)) act = MENU_HELP;
            if (IsKeyPressed(KEY_O)) act = MENU_OPTIONS;
            if (IsKeyPressed(KEY_Q)) act = MENU_QUIT;
            if (IsKeyPressed(KEY_ESCAPE)) menu_sel = MENU_QUIT; // port: lands on Quit, Enter closes the game
            if (act == MENU_RETURN && ret) load_slot_now(ret);
            else if (act == MENU_SOLO) { read_metas(); today = daily_utc_date(); if (can_save) daily.load_day(daily_path, today); screen = Screen::Slots; }
            else if (act == MENU_MULTI) { multi_ui.page = 0; multi_ui.error.clear(); screen = Screen::Multi; }
            else if (act == MENU_ETERNAL) { et_ui = EternalUI{}; screen = Screen::Eternal; }
            else if (act == MENU_ACH) { ach_ui.scroll = 0; screen = Screen::Achievements; }
            else if (act == MENU_CATALOG) { cat_back = Screen::Menu; cat_ui.fl = 1; screen = Screen::Catalog; }
            else if (act == MENU_RANKING) { rank_ui = RankUI{}; screen = Screen::Ranking; }
            else if (act == MENU_HELP) { help_back = Screen::Menu; screen = Screen::Help; }
            else if (act == MENU_OPTIONS) { opt_back = Screen::Menu; opt_ui = OptionsUI{}; screen = Screen::Options; }
            else if (act == MENU_QUIT) quit = true;
        } else if (screen == Screen::Slots) {
            bool daily_open = daily_unlocked(eternal.spent());
            click = draw_slots(art, metas, slot_sel, today, daily_open ? daily.status_text(today) : daily_locked_text(eternal.spent()), cw, ch);
            move_sel(slot_sel, 1, MAX_SLOTS + 1);
            int pick = click;
            if (key_any({KEY_ENTER, KEY_KP_ENTER})) pick = slot_sel;
            bool shift = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
            for (int s = 1; s <= MAX_SLOTS; s++)
                if (IsKeyPressed(KEY_ONE + s - 1)) {
                    if (shift) { if (can_save) std::remove(slot_path(sdir, s).c_str()); read_metas(); } // Shift + number deletes
                    else pick = s;
                }
            if (IsKeyPressed(KEY_FOUR)) pick = 4;
            if (IsKeyPressed(KEY_ESCAPE)) screen = Screen::Menu;
            if (pick == 4 && daily_open) { // port: _pick_daily, today's unfinished Daily goes on where it stopped
                std::string dtext;
                SaveMeta dm = can_save && read_file(daily_save_path(sdir), dtext) ? read_meta(dtext) : SaveMeta{};
                if (!(dm.resumable() && dm.day == today && load_path_now(daily_save_path(sdir)))) {
                    pending_mode = "DAILY";
                    screen = Screen::Class;
                }
            } else if (pick >= 1 && pick <= MAX_SLOTS) {
                use_slot(pick);
                if (!metas[pick - 1].resumable() || !load_slot_now(pick)) { mode_sel = 0; screen = Screen::Mode; }
            }
        } else if (screen == Screen::Mode) {
            click = draw_mode_select(art, mode_sel, cw, ch);
            if (key_any({KEY_RIGHT, KEY_D})) mode_sel = (mode_sel + 1) % 3;
            if (key_any({KEY_LEFT, KEY_A})) mode_sel = (mode_sel + 2) % 3;
            int pick = click;
            if (key_any({KEY_ENTER, KEY_KP_ENTER})) pick = mode_sel;
            for (int k = 0; k < 3; k++) if (IsKeyPressed(KEY_ONE + k)) pick = k;
            if (IsKeyPressed(KEY_ESCAPE)) { screen = mp_kind == "HOST" ? Screen::MpSlots : Screen::Slots; if (mp_kind == "HOST") read_mp_metas(); mp_kind.clear(); }
            if (pick >= 0) {
                const char* mkeys[3] = {"TRIAL", "HARD", "ENDLESS"};
                pending_mode = mkeys[pick];
                if (mp_kind == "HOST" && multi_ui.chosen(roster)) start_host(multi_ui.chosen(roster)->cls);
                else screen = Screen::Class;
            }
        } else if (screen == Screen::Class) {
            click = draw_class_select(art, class_sel, cw, ch);
            int n = class_count();
            if (key_rep({KEY_DOWN, KEY_S, KEY_RIGHT, KEY_D})) class_sel = (class_sel + 1) % n;
            if (key_rep({KEY_UP, KEY_W, KEY_LEFT, KEY_A})) class_sel = (class_sel + n - 1) % n;
            int pick = click >= 0 ? click : -1;
            if (key_any({KEY_ENTER, KEY_KP_ENTER})) pick = class_sel;
            for (int k = 0; k < n; k++) {
                if (IsKeyPressed(KEY_ONE + k)) {
                    if (class_sel == k) pick = k;
                    else class_sel = k;
                }
            }
            if (IsKeyPressed(KEY_ESCAPE) || click == -2) {
                if (mp_kind == "JOIN") {
                    if (net.running && !net.is_host && net.offers_in && !net.offers.empty()) screen = Screen::Heroes;
                    else { leave_net(); multi_ui.page = 1; screen = Screen::Multi; }
                } else screen = Screen::Mode;
            }
            if (pick >= 0) {
                std::string c(class_at(pick).name);
                if (mp_kind == "HOST") start_host(c);
                else if (mp_kind == "JOIN") {
                    if (net.running && !net.is_host && net.connected) {
                        net.pick_new(net.local_name, c);
                        screen = Screen::Heroes;
                    } else start_join(c);
                } else new_run(c);
            }
        } else if (screen == Screen::Help) {
            draw_help(art, cfg, help_back == Screen::Play, cw, ch);
            if (key_any({KEY_ESCAPE, KEY_ENTER, KEY_KP_ENTER}) || cfg.pressed(ACT_HELP) ||
                (help_back != Screen::Play && IsKeyPressed(KEY_H))) screen = help_back;
        } else if (screen == Screen::Options) {
            bool in_game_opt = (opt_back == Screen::Play);
            if (in_game_opt) draw_paused_bg();
            int old_sv = cfg.sound_vol;
            bool changed = false;
            int act = draw_options(art, cfg, opt_ui, cw, ch, changed, in_game_opt);
            move_sel(opt_ui.sel, 0, OPT_N - 1);
            if (key_any({KEY_ENTER, KEY_KP_ENTER})) act = opt_ui.sel;
            for (int k = 0; k < OPT_BACK; k++) if (IsKeyPressed(KEY_ONE + k)) act = k;
            if (IsKeyPressed(KEY_ESCAPE)) act = OPT_BACK;
            // left/right arrows adjust music/sound volume when that row is selected
            if (opt_ui.sel == OPT_MUSIC || opt_ui.sel == OPT_SOUND) {
                int dir = (int)IsKeyPressed(KEY_RIGHT) - (int)IsKeyPressed(KEY_LEFT);
                if (dir != 0) {
                    int& v = (opt_ui.sel == OPT_MUSIC) ? cfg.music_vol : cfg.sound_vol;
                    v = std::clamp(v + dir * 5, 0, 100);
                    changed = true;
                }
            }
            if (act == OPT_VSYNC) { cfg.vsync = !cfg.vsync; cfg.apply_video(!can_save); changed = true; }
            else if (act == OPT_GFX) { cfg.cycle_gfx(); cfg.apply_video(!can_save); changed = true; }
            else if (act == OPT_CONTROLS) { ctl_ui = ControlsUI{}; screen = Screen::Controls; }
            else if (act == OPT_MUSIC) { cfg.music_vol = (cfg.music_vol + 20) % 120; if (cfg.music_vol > 100) cfg.music_vol = 0; changed = true; }
            else if (act == OPT_SOUND) { cfg.sound_vol = (cfg.sound_vol + 20) % 120; if (cfg.sound_vol > 100) cfg.sound_vol = 0; changed = true; }
            else if (act == OPT_WINDOW) { cfg.fullscreen = !cfg.fullscreen; cfg.apply_video(!can_save); changed = true; }
            else if (act == OPT_FPS) { cfg.show_fps = !cfg.show_fps; changed = true; }
            else if (act == OPT_BACK) screen = opt_back;
            if (changed) {
                audio.set_volumes(cfg.music_vol, cfg.sound_vol);
                if (cfg.sound_vol != old_sv && opt_ui.vol_drag == 0) audio.play("hit");
                save_cfg();
            }
        } else if (screen == Screen::Controls) {
            bool in_game_opt = (opt_back == Screen::Play);
            if (in_game_opt) draw_paused_bg();
            bool changed = false;
            if (!draw_controls(art, cfg, ctl_ui, cw, ch, changed, in_game_opt)) screen = Screen::Options;
            if (changed) save_cfg();
        } else if (screen == Screen::Eternal) {
            bool changed = false;
            if (!draw_eternal_screen(eternal, et_ui, art, cw, ch, changed)) screen = Screen::Menu;
            if (changed && can_save) save_eternal(et_path, eternal);
        } else if (screen == Screen::Achievements) {
            if (!draw_achievements_screen(ach, art, ach_ui, cw, ch)) screen = Screen::Menu;
        } else if (screen == Screen::Catalog) {
            std::string hcls = (cat_back == Screen::Play) ? w.hero.cls : "";
            if (!draw_catalog_screen(catalog, art, cat_ui, hcls, cw, ch)) screen = cat_back;
        } else if (screen == Screen::Ranking) {
            int tab_before = rank_ui.tab; // port: _rank_tab, an online tab asks the server
            if (!draw_ranking_screen(ranking, art, rank_ui, roster.user, online, cw, ch)) screen = Screen::Menu;
            if (rank_ui.tab != tab_before && rank_ui.tab > 0) online.fetch(online_board(rank_ui.tab, daily_utc_date()), cfg.player_id, GetTime());
        } else if (screen == Screen::Multi) {
            int ma = draw_multi_screen(roster, multi_ui, art, cw, ch);
            if (ma == -1) { net.close(); multi_ui.error.clear(); screen = Screen::Menu; }
            else if (ma == 1) { multi_ui.error.clear(); read_mp_metas(); mp_sel = 1; screen = Screen::MpSlots; } // port: _multi_go("HOST")
            else if (ma == 2) start_join_connect();
        } else if (screen == Screen::Heroes) {
            if (!net.running && shot_screen.empty() && cli_join_ui.empty()) {
                multi_ui.error = net.error.empty() ? "Disconnected from host" : net.error;
                multi_ui.page = 1; mp_kind.clear(); screen = Screen::Multi;
            } else if (net.picked && net.snapshots_rx >= 1 && shot_screen.empty() && cli_join_ui.empty()) {
                mp_kind.clear();
                enter_play();
            } else if (net.offers_in && !heroes_auto_routed && net.offers.empty() && shot_screen.empty() && cli_join_ui.empty()) {
                heroes_auto_routed = true;
                mp_kind = "JOIN";
                screen = Screen::Class;
            } else {
                int act = draw_heroes_screen(multi_ui.addr, net.offers_in, net.offers, hero_sel, net.pick_error, art, cw, ch);
                if (act >= 0 && act < (int)net.offers.size()) {
                    net.pick_saved(net.offers[(size_t)act].hid);
                } else if (act >= 100 && act < 100 + (int)net.offers.size()) {
                    net.delete_saved(net.offers[(size_t)(act - 100)].hid);
                } else if (act == -2) {
                    if ((int)net.offers.size() < MAX_GUEST_HERO_SLOTS) { heroes_auto_routed = true; mp_kind = "JOIN"; screen = Screen::Class; }
                } else if (act == -3) {
                    leave_net(); multi_ui.page = 1; screen = Screen::Multi;
                }
            }
        } else if (screen == Screen::MpSlots) { // port: main.gd MPSLOTS keys
            click = draw_mp_slots(mp_metas, mp_sel, multi_ui.error, art, cw, ch);
            move_sel(mp_sel, 1, MAX_SLOTS);
            int pick = click;
            if (key_any({KEY_ENTER, KEY_KP_ENTER})) pick = mp_sel;
            bool shift = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
            for (int s = 1; s <= MAX_SLOTS; s++)
                if (IsKeyPressed(KEY_ONE + s - 1)) {
                    if (shift) { if (can_save) std::remove(mp_path(s).c_str()); read_mp_metas(); } // Shift + number deletes
                    else pick = s;
                }
            if (IsKeyPressed(KEY_ESCAPE)) { multi_ui.error.clear(); screen = Screen::Multi; }
            else if (pick >= 1 && pick <= MAX_SLOTS) pick_mp_slot(pick);
        } else { // Play
            view.follow(w, cw, ch, my_pid);
            auto with_local_hero = [&](auto&& fn) {
                PartyHero* swp = nullptr;
                if (my_pid > 1) {
                    for (PartyHero& ph : w.party) if (ph.pid == my_pid && ph.full_init) { swp = &ph; break; }
                }
                if (swp) std::swap(w.hero, swp->full);
                fn();
                if (swp) std::swap(w.hero, swp->full);
            };
            float my_x = w.hero.x, my_y = w.hero.y, my_rev_t = w.hero.rev_t;
            bool my_alive = w.hero.alive;
            if (my_pid > 1) {
                for (const PartyHero& ph : w.party) if (ph.pid == my_pid) { my_x = ph.x; my_y = ph.y; my_alive = ph.alive; my_rev_t = ph.rev_t; break; }
            }
            bool party_wiped = !w.hero.alive;
            if (party_wiped && net.running) {
                for (const PartyHero& ph : w.party) if (ph.alive) { party_wiped = false; break; }
            }
            bool dead_screen = (!net.running && !w.hero.alive) || (net.running && party_wiped);
            bool downed_wait = net.running && !my_alive && !party_wiped;
            Input in;
            bool esc_used = false; // the Esc that opened the pause does not close it in the same frame
            bool tal_now = false;
            bool win_up = w.won && !victory_hidden;
            bool menu_up = pause_open || dead_screen || win_up;
            if (!menu_up && downed_wait) {
                if (IsKeyPressed(KEY_ESCAPE)) { pause_open = true; pause_sel = -1; status.clear(); esc_used = true; }
                float wheel = GetMouseWheelMove();
                if (wheel != 0) {
                    view.zoom = std::clamp(view.zoom + (wheel > 0 ? 0.05f : -0.05f), 0.65f, 1.0f);
                    cfg.zoom = view.zoom;
                    save_cfg();
                }
            } else if (!menu_up) {
                if (auto_play) with_local_hero([&]() { in = bot.think(w); });
                else {
                    bool ar = cfg.action_of(KEY_RIGHT) < 0 && IsKeyDown(KEY_RIGHT);
                    bool al = cfg.action_of(KEY_LEFT) < 0 && IsKeyDown(KEY_LEFT);
                    bool ad = cfg.action_of(KEY_DOWN) < 0 && IsKeyDown(KEY_DOWN);
                    bool au = cfg.action_of(KEY_UP) < 0 && IsKeyDown(KEY_UP);
                    in.dx = (float)((cfg.down(ACT_RIGHT) || ar) - (cfg.down(ACT_LEFT) || al));
                    in.dy = (float)((cfg.down(ACT_DOWN) || ad) - (cfg.down(ACT_UP) || au));
                    in.attack = (IsMouseButtonDown(MOUSE_BUTTON_LEFT) && !hud.over) || cfg.down(ACT_ATTACK); // a HUD button is not an attack
                    if (IsMouseButtonDown(MOUSE_BUTTON_LEFT) && !hud.over) {
                        Vector2 m = view.to_world(GetMousePosition());
                        in.aim_x = m.x - my_x;
                        in.aim_y = m.y - my_y;
                    }
                }
                // the HUD click of the last frame (hud.gd _btns): same as its key
                int hc = (bag_open || tal_open) ? HUD_NONE : hud.click;
                hud.click = HUD_NONE;
                bool bag_now = (cfg.pressed(ACT_INV) || hc == HUD_BAG) && !tal_open && !bag_open; // the key that opens it does not close it
                tal_now = (cfg.pressed(ACT_SKILLS) || hc == HUD_TALENTS) && !bag_open && !tal_open;
                if (!bag_open && !tal_open && cfg.action_of(KEY_C) < 0 && IsKeyPressed(KEY_C)) { cat_back = Screen::Play; cat_ui.fl = w.floor_num; screen = Screen::Catalog; }
                if (hc == HUD_MAP) map_open = !map_open;
                if (bag_now) { bag_open = true; map_open = false; bag = BagUI{}; }
                if (tal_now) { tal_open = true; map_open = false; with_local_hero([&]() { skills_ui.open(w); }); }
                if (cfg.pressed(ACT_MAP) && !bag_open && !tal_open) map_open = !map_open;
                if (cfg.pressed(ACT_HELP) && !bag_open && !tal_open) { help_back = Screen::Play; screen = Screen::Help; }
                if (tal_open) {
                    in = Input{};
                } else if (bag_open) {
                    // the bag pauses the game; the clicks of the last frame and the keys go to World calls
                    in = Input{};
                    if (!bag_now) with_local_hero([&]() { bag_open = bag_keys(w, bag, cfg, &net); });
                    if (bag.want_catalog) { // port: bag.gd act "catalog", the catalog opens at the piece and goes back to the bag
                        bag.want_catalog = false;
                        cat_ui.page = 0;
                        cat_ui.sel_x = std::clamp(bag.cat_tier, 0, RARITY_N - 1);
                        cat_ui.sel_y = 0;
                        for (int k = 0; k < items::CAT_KIND_N; k++) if (items::CAT_KINDS[k] == bag.cat_kind) cat_ui.sel_y = k;
                        cat_back = Screen::Play; cat_ui.fl = w.floor_num; screen = Screen::Catalog;
                    }
                } else {
                    if (IsKeyPressed(KEY_ESCAPE)) {
                        if (map_open) map_open = false;
                        else { pause_open = true; pause_sel = -1; status.clear(); esc_used = true; }
                    } else if (hc == HUD_PAUSE) {
                        pause_open = true; pause_sel = -1; status.clear(); esc_used = true;
                    }
                    // port: main.gd curse vote keyboard shortcuts (Y = yes, N = no)
                    if (w.curse_vote.active) {
                        if (cfg.action_of(KEY_Y) < 0 && IsKeyPressed(KEY_Y)) net.send_bag_act(w, "vote", 1);
                        else if (cfg.action_of(KEY_N) < 0 && IsKeyPressed(KEY_N)) net.send_bag_act(w, "vote", 0);
                    }
                    // port: main.gd _ping_here and the call1..3 shouts (G or middle mouse, F5 F6 F7)
                    if (cfg.pressed(ACT_PING) || (cfg.action_of(BIND_MOUSE_MIDDLE) < 0 && IsMouseButtonPressed(MOUSE_BUTTON_MIDDLE))) ping_here("");
                    if (cfg.pressed(ACT_CALL1)) net.send_shout(w, "Follow me");
                    if (cfg.pressed(ACT_CALL2)) { net.send_shout(w, "Need healing"); net.send_ping(w, my_x, my_y, "help"); }
                    if (cfg.pressed(ACT_CALL3)) { net.send_shout(w, "Boss here"); ping_here("foe"); }
                    // Godot keys (all rebindable in Options > Controls): latch 1-frame presses into pending_in so
                    // high-FPS (>60 Hz, e.g. 144/3000 FPS) render frames where acc < TICK_DT never drop key presses!
                    if (cfg.pressed(ACT_DOOR)) pending_in.door = true;
                    if (cfg.pressed(ACT_POTION) || hc == HUD_POTION) pending_in.potion = true;
                    if (hc == HUD_DASH) pending_in.dash = true;
                    if (hc >= HUD_RANK && hc < HUD_RANK + AB_N) pending_in.rank_up = hc - HUD_RANK + 1;
                    bool ctrl = cfg.action_of(KEY_LEFT_CONTROL) < 0 && (IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL));
                    if (ctrl) { // port: Ctrl + an ability key raises its rank
                        for (int k = 0; k < AB_N; k++) if (cfg.pressed(BAR_ACTS[k])) pending_in.rank_up = k + 1;
                    }
                    if (!auto_play) {
                        // Double-tap movement (WW/AA/SS/DD or unbound arrow keys) triggers Dash
                        bool up_p    = cfg.pressed(ACT_UP)    || (cfg.action_of(KEY_UP) < 0    && IsKeyPressed(KEY_UP));
                        bool down_p  = cfg.pressed(ACT_DOWN)  || (cfg.action_of(KEY_DOWN) < 0  && IsKeyPressed(KEY_DOWN));
                        bool left_p  = cfg.pressed(ACT_LEFT)  || (cfg.action_of(KEY_LEFT) < 0  && IsKeyPressed(KEY_LEFT));
                        bool right_p = cfg.pressed(ACT_RIGHT) || (cfg.action_of(KEY_RIGHT) < 0 && IsKeyPressed(KEY_RIGHT));
                        double now_tap = GetTime();
                        float tap_dx = 0.0f, tap_dy = 0.0f;
                        bool dbl_dash = false;
                        if (up_p    && dash_tap.press(0, now_tap)) { dbl_dash = true; tap_dy -= 1.0f; }
                        if (down_p  && dash_tap.press(1, now_tap)) { dbl_dash = true; tap_dy += 1.0f; }
                        if (left_p  && dash_tap.press(2, now_tap)) { dbl_dash = true; tap_dx -= 1.0f; }
                        if (right_p && dash_tap.press(3, now_tap)) { dbl_dash = true; tap_dx += 1.0f; }
                        if (dbl_dash) {
                            pending_in.dash = true;
                            pending_dash_dx = (tap_dx != 0.0f) ? tap_dx : in.dx;
                            pending_dash_dy = (tap_dy != 0.0f) ? tap_dy : in.dy;
                        }
                        if (cfg.pressed(ACT_DASH)) {
                            pending_in.dash = true;
                            pending_dash_dx = in.dx;
                            pending_dash_dy = in.dy;
                        }
                        in.run = cfg.down(ACT_RUN); // separate configurable Run key (immediate, no hold delay)
                        if ((cfg.pressed(ACT_SKILL) && !ctrl) || (cfg.action_of(BIND_MOUSE_RIGHT) < 0 && IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) || hc == HUD_CAST)
                            pending_in.skill = true;
                        if ((cfg.pressed(ACT_ULT) && !ctrl) || hc == HUD_CAST + 6)
                            pending_in.ult = true;
                    }
                    if (w.is_safe) {
                        for (int k = 0; k < 7; k++) if (IsKeyPressed(KEY_ONE + k)) pending_in.buy = k + 1;
                        if (shop_click) { pending_in.buy = shop_click; shop_click = 0; } // clicked on the strip last frame
                    } else if (!auto_play) {
                        if (hc > HUD_CAST && hc < HUD_CAST + 6) pending_in.spell = hc - HUD_CAST; // clicked: aims where the hero faces
                        if (hc >= HUD_STAFF && hc < HUD_STAFF + 3) pending_in.staff_spell = hc - HUD_STAFF + 1;
                        for (int k = 0; k < 5; k++)
                            if (cfg.pressed((ActId)(ACT_SP1 + k)) && !ctrl) {
                                pending_in.spell = k + 1; // aimed spells land on the cursor
                                Vector2 m = view.to_world(GetMousePosition());
                                pending_in.aim_x = m.x - my_x;
                                pending_in.aim_y = m.y - my_y;
                            }
                        for (int k = 0; k < 3; k++)
                            if (cfg.action_of(KEY_SIX + k) < 0 && IsKeyPressed(KEY_SIX + k)) {
                                pending_in.staff_spell = k + 1;
                                Vector2 m = view.to_world(GetMousePosition());
                                pending_in.aim_x = m.x - my_x;
                                pending_in.aim_y = m.y - my_y;
                            }
                    }
                }
                if (debug_on && IsKeyPressed(KEY_F1)) auto_play = !auto_play;
                // port: games save on every new floor (and Save in the pause); F9 goes back to the last save
                if (IsKeyPressed(KEY_F9) && can_save && !(net.running && !net.is_host)) { // the save of this run: its slot, the Daily or the multiplayer one
                    if (load_path_now(spath)) w.log_line = "Loaded the last save";
                    else w.log_line = "No save to load";
                }
                if (debug_on && IsKeyPressed(KEY_PAGE_DOWN) && !(net.running && !net.is_host)) w.next_floor();
                float wheel = GetMouseWheelMove();
                if (wheel != 0) {
                    view.zoom = std::clamp(view.zoom + (wheel > 0 ? 0.05f : -0.05f), 0.65f, 1.0f); // port: _unhandled_input zoom
                    cfg.zoom = view.zoom;
                    save_cfg();
                }
            }

            // fixed 60 Hz logic, whatever the frame rate (one step per frame while taking a shot)
            // In multiplayer, never freeze the host simulation while any ally is still alive!
            bool frozen = (!net.running && (bag_open || tal_open || pause_open)) || dead_screen || win_up;
            if (menu_up || bag_open || tal_open || downed_wait) dash_tap.reset();
            if (frozen || downed_wait) { pending_in = Input{}; pending_dash_dx = pending_dash_dy = 0.0f; }
            acc += frozen ? 0.0f : (shot.empty() ? GetFrameTime() : TICK_DT);
            if (acc > 0.25f) acc = 0.25f;
            bool first = true;
            double pt0 = prof_on ? GetTime() : 0.0;
            Input net_in = in;
            if (net.running && !net.is_host) {
                net_in.door = net_in.door || pending_in.door;
                net_in.potion = net_in.potion || pending_in.potion;
                net_in.dash = net_in.dash || pending_in.dash;
                if (pending_in.dash && (pending_dash_dx != 0.0f || pending_dash_dy != 0.0f)) {
                    net_in.dx = pending_dash_dx;
                    net_in.dy = pending_dash_dy;
                }
                net_in.skill = net_in.skill || pending_in.skill;
                net_in.ult = net_in.ult || pending_in.ult;
                net_in.sell_junk = net_in.sell_junk || pending_in.sell_junk;
                if (pending_in.buy) net_in.buy = pending_in.buy;
                if (pending_in.spell) net_in.spell = pending_in.spell;
                if (pending_in.staff_spell) net_in.staff_spell = pending_in.staff_spell;
                if (pending_in.rank_up) net_in.rank_up = pending_in.rank_up;
                if (pending_in.aug_pick) net_in.aug_pick = pending_in.aug_pick;
                if (pending_in.attr_up) net_in.attr_up = pending_in.attr_up;
                if (pending_in.slot_code >= 0) net_in.slot_code = pending_in.slot_code;
                if (pending_in.aim_x != 0.0f || pending_in.aim_y != 0.0f) {
                    net_in.aim_x = pending_in.aim_x;
                    net_in.aim_y = pending_in.aim_y;
                }
                pending_in = Input{};
                pending_dash_dx = pending_dash_dy = 0.0f;
            }
            while (acc >= TICK_DT) {
                Input step = in;
                if (auto_play) {
                    if (!first) {
                        step.door = false; step.potion = false; step.dash = false; step.skill = false;
                        step.ult = false; step.spell = 0; step.staff_spell = 0; step.buy = 0;
                        step.sell_junk = false; step.rank_up = 0;
                    }
                } else if (first) {
                    step.door = pending_in.door;
                    step.potion = pending_in.potion;
                    step.dash = pending_in.dash;
                    if (pending_in.dash && (pending_dash_dx != 0.0f || pending_dash_dy != 0.0f)) {
                        step.dx = pending_dash_dx;
                        step.dy = pending_dash_dy;
                    }
                    step.skill = pending_in.skill;
                    step.ult = pending_in.ult;
                    step.sell_junk = pending_in.sell_junk;
                    step.buy = pending_in.buy;
                    step.spell = pending_in.spell;
                    step.staff_spell = pending_in.staff_spell;
                    step.rank_up = pending_in.rank_up;
                    if (pending_in.aim_x != 0.0f || pending_in.aim_y != 0.0f) {
                        step.aim_x = pending_in.aim_x;
                        step.aim_y = pending_in.aim_y;
                    }
                    pending_in = Input{};
                    pending_dash_dx = pending_dash_dy = 0.0f;
                }
                if (god_mode) {
                    w.hero.alive = true; w.hero.hp = w.hero.max_hp;
                    for (PartyHero& ph : w.party) { ph.alive = true; ph.hp = ph.max_hp; }
                }
                if (!net.running || net.is_host) w.tick(step);
                if (god_mode) {
                    w.hero.alive = true; w.hero.hp = w.hero.max_hp;
                    for (PartyHero& ph : w.party) { ph.alive = true; ph.hp = ph.max_hp; }
                }
                first = false;
                acc -= TICK_DT;
            }
            if (prof_on) t_tick += GetTime() - pt0;
            bool was_guest = net.running && !net.is_host;
            if (net.running) {
                net.poll(std::min(GetFrameTime(), 0.1f), w, net_in);
            }
            if (was_guest && !net.running) {
                multi_ui.error = net.error.empty() ? "Disconnected from host" : net.error;
                multi_ui.page = 1;
                mp_kind.clear();
                screen = Screen::Multi;
                pause_open = false; bag_open = false; tal_open = false; map_open = false;
            }
            if (!w.ember_out.empty()) { // port: net embers_won, each with its reason for the history
                for (const EmberGain& g : w.ember_out) eternal.add(g.n, g.why, g.kind);
                w.ember_out.clear();
                if (can_save) save_eternal(et_path, eternal);
            }
            float fdt = std::min(GetFrameTime(), 0.1f);
            if (can_save && !frozen && cfg.watch_fps(fdt, GetFPS(), IsWindowFocused())) { // port: _gfx_watch
                w.log_line = "Low graphics on for this PC";
                cfg.apply_video(false);
                save_cfg();
            }
            ach_ui.check_t += fdt;
            if (ach_ui.check_t >= 1.0f) {
                ach_ui.check_t = 0.0f;
                int before = eternal.embers;
                auto got_new = ach.check(w, &eternal);
                if (!got_new.empty()) {
                    ach_ui.toast = {got_new.back(), 0.0f};
                }
                goals.check(w, &eternal);
                if (can_save && eternal.embers != before) save_eternal(et_path, eternal);
            }
            catalog.watch(fdt, w);
            // port: main.gd _rank_watch, the best of a run goes to the online ranking when it gets better
            if (w.mode == "DAILY" && can_save && daily.track(daily_path, w) && !net.running && !debug_on)
                online.submit({"daily-" + w.daily_day, cfg.player_id, roster.user, w.hero.name, w.hero.cls, daily.best, daily.best, (int)daily.best_t, w.hero.lv});
            if (w.mode != "DAILY" && can_save && !debug_on && !roster.user.empty() && !(net.running && !net.is_host)) {
                if (deep_run != w.map_seed) { deep_run = w.map_seed; deep_sent = 0; }
                int sc = online_deep_score(w.floor_num, w.hero.asc);
                if (sc > deep_sent && sc >= 5) {
                    deep_sent = sc;
                    online.submit({"deep", cfg.player_id, roster.user, w.hero.name, w.hero.cls, w.floor_num, sc, (int)w.time_s, w.hero.lv});
                }
            }
            if (w.floor_num != last_floor && w.hero.alive) {
                last_floor = w.floor_num;
                if (can_save && !(net.running && !net.is_host)) ranking.submit(Ranking::entry_for(w));
                save_now();
                mp_autosave = 0;
            }
            // Permadeath: wipe the run's save as soon as the solo hero dies (or the whole hosted party wipes),
            // so Return and the slot screen cannot reload a lost floor.
            {
                bool wiped = !w.hero.alive;
                if (wiped && net.running) {
                    for (const PartyHero& ph : w.party) if (ph.alive) { wiped = false; break; }
                }
                if (!wiped && death_handled) {
                    death_handled = false;
                    last_floor = w.floor_num;
                    if (!net.running || net.is_host) save_now();
                }
                if (wiped && !death_handled && (!net.running || net.is_host)) {
                    death_handled = true;
                    if (can_save) {
                        ranking.submit(Ranking::entry_for(w));
                        std::remove(spath.c_str());
                        if (!net.running && spath == slot_path(sdir, slot)) std::remove(last_file.c_str());
                        read_metas();
                        if (net.running) read_mp_metas();
                    }
                }
            }
            if (net.running && net.is_host && !frozen && (mp_autosave += fdt) >= 120.0f) { mp_autosave = 0; save_now(); } // port: AUTOSAVE_S
            if (!shot.empty() && open_bag_at_start && frame + 1 >= frames) { // --page N (1 to 4): the weapon picked, lower box Forge, Gems, Aspects, Sets
                bag_open = true;
                if (shot_page > 0 && shot_page <= 4) { bag.sel = 100 + WEAPON; bag.tab = (shot_page - 1) % 4; }
                if (shot_page >= 5) { // --page 5: three pieces in the bag, the first picked (pictures only)
                    w.hero.inv.push_back(w.make_item(WEAPON, 4, "Axe"));
                    w.hero.inv.push_back(w.make_item(ARMOR, 3, "Leather"));
                    w.hero.inv.push_back(w.make_item(RING, 2, "ring"));
                    bag.sel = 0;
                }
            }
            if (!shot.empty() && open_tal_at_start && frame + 1 >= frames) { tal_open = true; skills_ui.tab = 1; }
            if (!shot.empty() && open_attr_at_start && frame + 1 >= frames) { tal_open = true; skills_ui.tab = 0; }
            if (!shot.empty() && open_sb_at_start && frame + 1 >= frames) { tal_open = true; skills_ui.tab = 2; }
            if (!shot.empty() && open_map_at_start && frame + 1 >= frames) map_open = true;

            bool tab_open = (cfg.down(ACT_INFO) || (!shot.empty() && open_tab_at_start && frame + 1 >= frames)) &&
                            !bag_open && !tal_open && !pause_open && !dead_screen && !win_up;
            view.follow(w, cw, ch, my_pid);
            view.hi = cfg.gfx_high(); // port: gfx_high
            view.show_names = tab_open;
            if (!bind_key.empty() && frame == 3 && !w.curse_has(bind_key)) {
                w.curses.push_back(bind_key);
                if (bind_key == "deathwish") w.hell_wish++;
                if (bind_key == "lifeless") w.void_wish++;
            }
            with_local_hero([&]() { curse_fx.watch(w, w.hero.x, w.hero.y, &audio); });
            { Vector2 sk = curse_fx.shake(); view.off.x += sk.x; view.off.y += sk.y; }
            double pw0 = prof_on ? GetTime() : 0.0;
            draw_world(w, art, view, cw, ch);
            curse_fx.draw_world(w, art, view);
            if (view.hi) ui::vignette(); // port: _draw, the dark edges come before the minimap and the HUD
            double pm0 = prof_on ? GetTime() : 0.0;
            if (prof_on) t_world += pm0 - pw0;
            if (!w.curse_no_map()) draw_minimap(w, minimap, cw, ch, my_pid); // port: _draw, Gloom takes the map (the sanctuary shows it too)
            double ph0 = prof_on ? GetTime() : 0.0;
            if (prof_on) t_map += ph0 - pm0;
            draw_boss_bar(w, cw, ch); // port: _draw, boss bar, floor banner and radar come between the map and the HUD
            draw_floor_banner(w, cw, ch);
            with_local_hero([&]() { draw_enemy_radar(w, cw, ch, my_pid); });
            draw_hud(w, art, cfg, hud, cw, ch, auto_play, bag_open || tal_open || pause_open || map_open, my_pid);
            curse_fx.draw_screen(w, view, cw, ch);
            if (!(bag_open || tal_open || pause_open || map_open || dead_screen || win_up)) {
                bool over_vote = false;
                int vact = draw_curse_vote(w, my_pid, cw, ch, over_vote);
                if (over_vote) hud.over = true;
                if (vact == 1 || vact == 0) net.send_bag_act(w, "vote", vact);
            }
            if (prof_on) t_hud += GetTime() - ph0;
            if (!(bag_open || tal_open || pause_open || map_open) && my_alive) { // port: _draw_hud, shop strip, stand card, door prompt
                bool over_shop = false;
                with_local_hero([&]() {
                    if (int sc = draw_shop(w, cw, ch, over_shop)) shop_click = sc;
                    draw_info_card(w, cw, ch, my_pid);
                });
                if (over_shop) hud.over = true; // a click on the shop is not an attack
                draw_door_prompt(w, cw, ch, my_pid);
            }
            if (downed_wait && !pause_open && !win_up) {
                std::string dmsg = my_rev_t > 0.0f
                    ? ("BEING REVIVED...  " + std::to_string((int)std::clamp(my_rev_t * 100.0f / 2.5f, 0.0f, 100.0f)) + "%")
                    : "YOU ARE DOWN  -  an ally can revive you (2.5 s) or reach the stairs   [ESC Menu]";
                float bw = std::min((float)cw - 24.0f, ui::tw(dmsg, 12) + 28.0f);
                Rectangle br{(float)cw * 0.5f - bw * 0.5f, (float)ch - 148.0f, bw, 28.0f};
                ui::box(br, Color{24, 10, 14, 230}, my_rev_t > 0.0f ? ui::UI_GREEN : ui::UI_RED, 6, 2);
                ui::to({br.x, br.y + 19.0f}, dmsg, 12, my_rev_t > 0.0f ? ui::UI_GREEN : ui::UI_GOLD, bw, 1);
            }
            // the big screens cover the HUD in the Godot order: skills, the big map, the bag, TAB stats panel
            if (tal_open) with_local_hero([&]() { tal_open = draw_skills_screen(w, art, cfg, skills_ui, cw, ch, tal_now, &net); });
            if (map_open && !bag_open && !tal_open && !w.curse_no_map()) draw_big_map(w, minimap, cfg.key_name(ACT_MAP), cfg.key_name(ACT_PING), cw, ch, my_pid);
            if (bag_open) with_local_hero([&]() { draw_bag_screen(w, art, cfg, bag, cw, ch); });
            if (tab_open) draw_tab_panel(w, art, cfg, cw, ch, GetFPS(), net.running, net.ping_ms(), my_pid);
            if (w.is_safe && !w.won && !bag_open && !tal_open && !map_open) draw_goals_box(goals, w, cw); // port: main.gd, read in every sanctuary
            draw_catalog_card(catalog, art, cw, ch);

            if (win_up) {
                int act = draw_victory(w, eternal.embers, cw, ch);
                if (IsKeyPressed(KEY_T)) act = 3;
                if (IsKeyPressed(KEY_M)) act = 0;
                if (IsKeyPressed(KEY_Q)) act = 1;
                if (IsKeyPressed(KEY_ESCAPE)) act = 2;
                if (act == 3) { save_now(); leave_net(); read_metas(); et_ui = EternalUI{}; screen = Screen::Eternal; }
                else if (act == 0) { save_now(); leave_net(); read_metas(); screen = Screen::Menu; }
                else if (act == 1) { save_now(); quit = true; }
                else if (act == 2) victory_hidden = true;
            } else if (dead_screen) { // R returns to the last Sanctuary reached alive (works in Solo & MP)
                int act = -1;
                with_local_hero([&]() { act = draw_dead(w, std::max(w.hero.best_fl, w.floor_num), cw, ch); });
                if (IsKeyPressed(KEY_R)) act = 0;
                if (IsKeyPressed(KEY_M)) act = 1;
                if (IsKeyPressed(KEY_Q)) act = 2;
                if (act == 0) {
                    if (!net.running || net.is_host) {
                        w.restart_at_sanctuary();
                        death_handled = false;
                        last_floor = w.floor_num;
                        save_now();
                    } else {
                        net.send_bag_act(w, "restart", 0);
                    }
                }
                else if (act == 1) { leave_net(); read_metas(); screen = Screen::Menu; }
                else if (act == 2) quit = true;
            } else if (pause_open) {
                bool is_guest_mp = net.running && !net.is_host;
                move_sel(pause_sel, 0, P_N - 1);
                PauseInfo pinfo;
                pinfo.slot = slot;
                pinfo.daily = w.mode == "DAILY";
                pinfo.status = status;
                pinfo.cat_found = catalog.gear_found_count();
                pinfo.cat_total = catalog.gear_total_count();
                int act = draw_pause(pause_sel, pinfo, cw, ch);
                if (key_any({KEY_ENTER, KEY_KP_ENTER}) && pause_sel >= 0) act = pause_sel;
                if (IsKeyPressed(KEY_ESCAPE) && !esc_used) act = P_RESUME;
                if (IsKeyPressed(KEY_O)) act = P_OPTIONS;
                if (IsKeyPressed(KEY_C)) act = P_CATALOG;
                if (IsKeyPressed(KEY_H)) act = P_HELP;
                if (IsKeyPressed(KEY_S)) act = P_SAVE;
                if (IsKeyPressed(KEY_R) && !is_guest_mp) act = P_RESTART;
                if (IsKeyPressed(KEY_M)) act = P_MENU;
                if (IsKeyPressed(KEY_Q)) act = P_QUIT;
                if (act == P_RESUME) pause_open = false;
                else if (act == P_OPTIONS) { opt_back = Screen::Play; opt_ui = OptionsUI{}; screen = Screen::Options; }
                else if (act == P_CATALOG) { cat_back = Screen::Play; cat_ui.fl = w.floor_num; screen = Screen::Catalog; }
                else if (act == P_HELP) { help_back = Screen::Play; screen = Screen::Help; }
                else if (act == P_SAVE) { if (is_guest_mp) status = "Host saves the game"; else save_now(); }
                else if (act == P_RESTART && !is_guest_mp) new_run(w.hero.cls);
                else if (act == P_MENU) { save_now(); leave_net(); read_metas(); screen = Screen::Menu; pause_open = false; }
                else if (act == P_QUIT) { save_now(); quit = true; }
            }
        }

        if (net.running && screen != Screen::Play) { Input idle; net.poll(std::min(GetFrameTime(), 0.1f), w, idle); }
        // update music, ambience and world/UI sound effects (watching the local hero for guests)
        bool in_game_screen = (screen == Screen::Play) || (screen == Screen::Help && help_back == Screen::Play) ||
                              ((screen == Screen::Options || screen == Screen::Controls) && opt_back == Screen::Play);
        UiAudioState uis{(int)screen, menu_sel, bag_open, map_open, tal_open, pause_open, bag.sel};
        PartyHero* audio_swp = nullptr;
        if (in_game_screen && my_pid > 1) {
            for (PartyHero& ph : w.party) if (ph.pid == my_pid && ph.full_init) { audio_swp = &ph; break; }
        }
        if (audio_swp) std::swap(w.hero, audio_swp->full);
        audio.update(std::min(GetFrameTime(), 0.1f), w, in_game_screen, uis);
        if (audio_swp) std::swap(w.hero, audio_swp->full);

        if (!(screen == Screen::Play && w.won && !victory_hidden)) { // port: main.gd _draw, over every screen; the victory card already shows the prize
            draw_ember_toast(ember_toast, eternal, cw);
            draw_achievement_toast(art, ach_ui, std::min(GetFrameTime(), 0.1f), cw);
        }
        upd.check_if_stale(0); // port: _recheck_t, a silent look every 15 minutes
        if (screen == Screen::Play && upd.view().state == UpdState::Needed) // port: main.gd _draw, the in-run line
            ui::to({10, 18}, "MicroRPG " + upd.view().m.version + " is out. It installs from the main menu.", 12, ui::UI_GOLD, (float)cw - 20, 1);
        if (cfg.show_fps) draw_perf_hud(GetFPS(), net.running, net.ping_ms(), in_game_screen);
        // F12 is Raylib's own screenshot (screenshot000.png in the working folder)
        ui::end_frame();
        bool take = !shot.empty() && ++frame >= frames;
        if (take) rlDrawRenderBatchActive(); // read the picture before the buffers swap
        bool ok = take && save_shot(shot);
        double ps0 = prof_on ? GetTime() : 0.0;
        EndDrawing();
        if (prof_on) {
            double ps1 = GetTime();
            t_swap += ps1 - ps0;
            t_all += ps1 - f_t0;
            prof_frames++;
        }
        if (take) {
            std::printf("%s %s | %s\n", ok ? "saved" : "FAILED", shot.c_str(), w.status_line().c_str());
            if (prof_on && prof_frames > 0) {
                double n = (double)prof_frames;
                std::printf("PROFILE (%d frames, %.1f FPS): total=%.2fms | tick=%.2fms world=%.2fms minimap=%.2fms hud=%.2fms swap=%.2fms\n",
                            prof_frames, n / std::max(0.001, t_all),
                            t_all * 1000.0 / n, t_tick * 1000.0 / n, t_world * 1000.0 / n,
                            t_map * 1000.0 / n, t_hud * 1000.0 / n, t_swap * 1000.0 / n);
            }
            break;
        }
        if (shot.empty()) frame++;
    }
    fetch.stop();
    mesa_fetch.stop();
    online_net.stop();
    upd.stop();
    audio.shutdown();
    minimap.unload();
    ui::unload();
    art.unload();
    CloseWindow();
    return exit_code;
}
