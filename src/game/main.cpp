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
#include "../core/save.h"
#include "../core/world.h"
#include "ach_ui.h"
#include "audio.h"
#include "bag_ui.h"
#include "catalog_ui.h"
#include "eternal_ui.h"
#include "menus.h"
#include "minimap.h"
#include "multi_ui.h"
#include "hud.h"
#include "options_ui.h"
#include "ranking_ui.h"
#include "render.h"
#include "settings.h"
#include "skills_ui.h"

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

static bool key_any(std::initializer_list<int> keys) {
    for (int k : keys) if (IsKeyPressed(k)) return true;
    return false;
}
// arrows and WS move a selection inside [lo, hi]
static void move_sel(int& sel, int lo, int hi) {
    if (key_any({KEY_DOWN, KEY_S})) sel = std::min(hi, sel + 1);
    if (key_any({KEY_UP, KEY_W})) sel = std::max(lo, sel - 1);
}

int main(int argc, char** argv) {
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
    int start_lv = 1;               // --lv: debug, the hero starts at this level (spell screenshots)
    bool near_boss = false;         // --boss: debug, a sturdy hero starts next to the boss (boss screenshots)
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
        else if (a == "--bag") open_bag_at_start = true;
        else if (a == "--talents") open_tal_at_start = true;
        else if (a == "--attrs") open_attr_at_start = true;
        else if (a == "--spellbook") open_sb_at_start = true;
        else if (a == "--bigmap") open_map_at_start = true;
        else if (a == "--slot") slot = std::clamp(std::atoi(next().c_str()), 1, MAX_SLOTS);
        else if (a == "--load") { load_slot = std::clamp(std::atoi(next().c_str()), 1, MAX_SLOTS); slot = load_slot; direct = true; }
        else if (a == "--boss") { near_boss = true; direct = true; }
        else if (a == "--lv") { start_lv = std::atoi(next().c_str()); direct = true; }
        else if (a == "--size") { std::string s = next(); std::sscanf(s.c_str(), "%dx%d", &sw, &sh); }
        else { std::fprintf(stderr, "unknown option %s\n", a.c_str()); return 1; }
    }
    if (!shot.empty() && shot_screen.empty()) direct = true; // old screenshot calls go straight to the game

    unsigned flags = FLAG_WINDOW_RESIZABLE | FLAG_MSAA_4X_HINT;
    if (shot.empty()) flags |= FLAG_VSYNC_HINT;
    SetConfigFlags(flags);
    SetTraceLogLevel(LOG_WARNING);
    InitWindow(sw, sh, "MicroRPG 7.0");
    if (!shot.empty()) SetTargetFPS(0);
    SetExitKey(KEY_NULL); // Esc goes back a screen, never closes the game by accident
    Art art;
    if (!art.load(assets_dir())) {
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
    NetSession net;
    MultiUI multi_ui;
    EternalUI et_ui;
    AchUI ach_ui;
    CatalogUI cat_ui;
    GameAudio audio;
    audio.init(can_save, sdir);
    audio.set_volumes(cfg.music_vol, cfg.sound_vol);
    std::string spath = slot_path(sdir, slot);
    const std::string last_file = sdir + "/last_slot.txt";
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
        return s >= 1 && s <= MAX_SLOTS && metas[s - 1].ok ? s : 0;
    };

    World w;
    Bot bot;
    View view;
    view.zoom = cfg.zoom;
    Screen screen = direct ? Screen::Play : Screen::Menu;
    Screen help_back = Screen::Menu, opt_back = Screen::Menu, cat_back = Screen::Menu;
    bool pause_open = false, victory_hidden = false;
    int menu_sel = MENU_SOLO, slot_sel = 1, mode_sel = 0, class_sel = 0, pause_sel = 0;
    std::string pending_mode = "ENDLESS";
    OptionsUI opt_ui;
    ControlsUI ctl_ui;
    std::string status;
    int last_floor = 1;
    float acc = 0;
    int frame = 0;
    bool bag_open = false, tal_open = false;
    SkillsUI skills_ui;
    BagUI bag;
    MiniMap minimap;
    bool map_open = false;
    Hud hud;
    float dash_hold = 0; // seconds Shift is held: past 0.22 s the hero runs

    auto use_slot = [&](int s) {
        slot = s;
        spath = slot_path(sdir, slot);
        if (can_save) { std::ofstream f(last_file); f << slot; }
    };
    auto save_now = [&]() {
        if (!can_save) return false;
        bool ok = save_file(w, spath);
        status = ok ? "Saved to slot " + std::to_string(slot) : "Save failed";
        return ok;
    };
    auto enter_play = [&]() {
        screen = Screen::Play; pause_open = false; bag_open = false; tal_open = false; victory_hidden = false; acc = 0;
        last_floor = w.floor_num; status.clear();
        bot = Bot{};
    };
    auto new_run = [&](const std::string& c) { // port: start_solo, a fresh seed every run
        w = World{};
        w.set_eternal(eternal.bonuses());
        uint64_t rseed = (pending_mode == "DAILY") ? daily_seed(today)
                       : ((uint64_t)std::time(nullptr) ^ ((uint64_t)GetRandomValue(0, 1 << 30) << 20));
        w.init_game(rseed, c, 1, pending_mode);
        if (pending_mode == "DAILY" && can_save) w.daily_ranked = daily.begin(daily_path, today, c);
        if (pending_mode != "DAILY") save_now(); // the slot is taken at once, so Return finds it
        enter_play();
    };
    auto load_slot_now = [&](int s) {
        use_slot(s);
        World fresh;
        if (!load_file(spath, fresh)) return false;
        fresh.set_eternal(eternal.bonuses());
        w = std::move(fresh);
        enter_play();
        return true;
    };

    if (direct) {
        if (load_slot && can_save && load_slot_now(load_slot)) std::printf("loaded %s\n", spath.c_str());
        else {
            w.init_game(seed, cls, floor);
            while (w.hero.lv < start_lv) w.grant_xp(w.xp_for_next(w.hero.lv));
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
        }
        std::printf("seed %llu\n", (unsigned long long)seed);
    }
    read_metas();
    // screenshots of the screens around the game
    if (shot_screen == "slots") screen = Screen::Slots;
    else if (shot_screen == "mode") screen = Screen::Mode;
    else if (shot_screen == "class") screen = Screen::Class;
    else if (shot_screen == "help") screen = Screen::Help;
    else if (shot_screen == "options") screen = Screen::Options;
    else if (shot_screen == "controls") screen = Screen::Controls;
    else if (shot_screen == "eternal") { eternal.embers = 25; screen = Screen::Eternal; }
    else if (shot_screen == "achievements") { ach.got["first_blood"] = "2026-12-17"; ach.got["f10"] = "2026-12-17"; screen = Screen::Achievements; }
    else if (shot_screen == "catalog") { catalog.found["Sword:0"] = 1; catalog.found["Sword:4"] = 18; screen = Screen::Catalog; }
    else if (shot_screen == "ranking") {
        ranking.top = {
            {"1", "Hero", "Paladin", 100, 74, 4120, 19, 1, "ENDLESS", false, "2026-12-17"},
            {"2", "Hero", "Mage", 50, 38, 1280, 9, 0, "TRIAL", true, "2026-12-17"},
        };
        screen = Screen::Ranking;
    } else if (shot_screen == "multi") {
        roster.create("Aldric", "Paladin");
        roster.create("Lyra", "Mage");
        screen = Screen::Multi;
    }
    else if (shot_screen == "pause" || shot_screen == "dead" || shot_screen == "victory") {
        w.init_game(seed, cls, shot_screen == "victory" ? 50 : floor, shot_screen == "victory" ? "TRIAL" : "ENDLESS");
        enter_play();
        if (shot_screen == "pause") pause_open = true;
        else if (shot_screen == "victory") { w.won = true; w.hero.lv = 32; w.hero.kills = 480; w.hero.boss_kills = 9; w.hero.gold = 4200; }
        else { w.hero.alive = false; w.hero.hp = 0; w.log_line = "Slain by Orc Brute on floor " + std::to_string(w.floor_num); }
    }
    bool quit = false;

    while (!WindowShouldClose() && !quit) {
        // F11 or Alt+Enter toggles full screen anywhere (except while waiting to bind a key)
        bool alt = IsKeyDown(KEY_LEFT_ALT) || IsKeyDown(KEY_RIGHT_ALT);
        if (!(screen == Screen::Controls && ctl_ui.waiting) && (IsKeyPressed(KEY_F11) || (alt && IsKeyPressed(KEY_ENTER)))) {
            cfg.fullscreen = !cfg.fullscreen;
            cfg.apply_video(!can_save);
            save_cfg();
        }
        int cw = GetScreenWidth(), ch = GetScreenHeight();
        int click = -1;
        BeginDrawing();
        ClearBackground(BLACK);

        if (screen == Screen::Menu) {
            int ret = last_slot();
            if (ret == 0 && menu_sel == MENU_RETURN) menu_sel = MENU_SOLO;
            std::string label;
            if (ret) label = metas[ret - 1].cls + " LV " + std::to_string(metas[ret - 1].lv) + ", floor " + std::to_string(metas[ret - 1].floor);
            click = draw_main_menu(art, menu_sel, ret != 0, label, eternal.embers, cw, ch);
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
            if (key_any({KEY_Q, KEY_ESCAPE})) act = MENU_QUIT;
            if (act == MENU_RETURN && ret) load_slot_now(ret);
            else if (act == MENU_SOLO) { read_metas(); today = daily_utc_date(); if (can_save) daily.load_day(daily_path, today); screen = Screen::Slots; }
            else if (act == MENU_MULTI) { screen = Screen::Multi; }
            else if (act == MENU_ETERNAL) { et_ui = EternalUI{}; screen = Screen::Eternal; }
            else if (act == MENU_ACH) { ach_ui.scroll = 0; screen = Screen::Achievements; }
            else if (act == MENU_CATALOG) { cat_back = Screen::Menu; cat_ui.fl = 1; screen = Screen::Catalog; }
            else if (act == MENU_RANKING) { screen = Screen::Ranking; }
            else if (act == MENU_HELP) { help_back = Screen::Menu; screen = Screen::Help; }
            else if (act == MENU_OPTIONS) { opt_back = Screen::Menu; opt_ui = OptionsUI{}; screen = Screen::Options; }
            else if (act == MENU_QUIT) quit = true;
        } else if (screen == Screen::Slots) {
            click = draw_slots(metas, slot_sel, today, daily.status_text(today), cw, ch);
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
            if (pick == 4) {
                pending_mode = "DAILY";
                screen = Screen::Class;
            } else if (pick >= 1) {
                use_slot(pick);
                if (!metas[pick - 1].ok || metas[pick - 1].won || !load_slot_now(pick)) { mode_sel = 0; screen = Screen::Mode; }
            }
        } else if (screen == Screen::Mode) {
            click = draw_mode_select(mode_sel, cw, ch);
            if (key_any({KEY_RIGHT, KEY_D})) mode_sel = (mode_sel + 1) % 3;
            if (key_any({KEY_LEFT, KEY_A})) mode_sel = (mode_sel + 2) % 3;
            int pick = click;
            if (key_any({KEY_ENTER, KEY_KP_ENTER})) pick = mode_sel;
            for (int k = 0; k < 3; k++) if (IsKeyPressed(KEY_ONE + k)) pick = k;
            if (IsKeyPressed(KEY_ESCAPE)) screen = Screen::Slots;
            if (pick >= 0) {
                const char* mkeys[3] = {"TRIAL", "HARD", "ENDLESS"};
                pending_mode = mkeys[pick];
                screen = Screen::Class;
            }
        } else if (screen == Screen::Class) {
            click = draw_class_select(art, class_sel, cw, ch);
            int n = class_count();
            if (key_any({KEY_RIGHT, KEY_D})) class_sel = std::min(n - 1, class_sel + 1);
            if (key_any({KEY_LEFT, KEY_A})) class_sel = std::max(0, class_sel - 1);
            if (key_any({KEY_DOWN, KEY_S})) class_sel = std::min(n - 1, class_sel + 2);
            if (key_any({KEY_UP, KEY_W})) class_sel = std::max(0, class_sel - 2);
            int pick = click;
            if (key_any({KEY_ENTER, KEY_KP_ENTER})) pick = class_sel;
            for (int k = 0; k < n; k++) if (IsKeyPressed(KEY_ONE + k)) pick = k;
            if (IsKeyPressed(KEY_ESCAPE)) screen = Screen::Mode;
            if (pick >= 0) new_run(std::string(class_at(pick).name));
        } else if (screen == Screen::Help) {
            draw_help(cfg, cw, ch);
            if (key_any({KEY_ESCAPE, KEY_H, KEY_ENTER})) screen = help_back;
        } else if (screen == Screen::Options) {
            int old_sv = cfg.sound_vol;
            bool changed = false;
            int act = draw_options(cfg, opt_ui, cw, ch, changed);
            move_sel(opt_ui.sel, 0, OPT_N - 1);
            if (key_any({KEY_ENTER, KEY_KP_ENTER})) act = opt_ui.sel;
            for (int k = 0; k < 6; k++) if (IsKeyPressed(KEY_ONE + k)) act = k;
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
            else if (act == OPT_BACK) screen = opt_back;
            if (changed) {
                audio.set_volumes(cfg.music_vol, cfg.sound_vol);
                if (cfg.sound_vol != old_sv && opt_ui.vol_drag == 0) audio.play("hit");
                save_cfg();
            }
        } else if (screen == Screen::Controls) {
            bool changed = false;
            if (!draw_controls(cfg, ctl_ui, cw, ch, changed)) screen = Screen::Options;
            if (changed) save_cfg();
        } else if (screen == Screen::Eternal) {
            bool changed = false;
            if (!draw_eternal_screen(eternal, et_ui, cw, ch, changed)) screen = Screen::Menu;
            if (changed && can_save) save_eternal(et_path, eternal);
        } else if (screen == Screen::Achievements) {
            if (!draw_achievements_screen(ach, art, ach_ui, cw, ch)) screen = Screen::Menu;
        } else if (screen == Screen::Catalog) {
            std::string hcls = (cat_back == Screen::Play) ? w.hero.cls : "";
            if (!draw_catalog_screen(catalog, art, cat_ui, hcls, cw, ch)) screen = cat_back;
        } else if (screen == Screen::Ranking) {
            if (!draw_ranking_screen(ranking, cw, ch)) screen = Screen::Menu;
        } else if (screen == Screen::Multi) {
            int ma = draw_multi_screen(roster, multi_ui, net, cw, ch);
            if (ma == -1) { net.close(); screen = Screen::Menu; }
            else if (ma == 1) {
                std::string hc = (!roster.list.empty() && multi_ui.sel_char < (int)roster.list.size()) ? roster.list[(size_t)multi_ui.sel_char].cls : "Warrior";
                pending_mode = "ENDLESS";
                if (net.host((uint16_t)multi_ui.port)) new_run(hc);
            } else if (ma == 2) {
                if (!roster.list.empty() && multi_ui.sel_char < (int)roster.list.size()) {
                    net.local_name = roster.list[(size_t)multi_ui.sel_char].name;
                    net.local_cls = roster.list[(size_t)multi_ui.sel_char].cls;
                }
                if (net.join(multi_ui.ip, (uint16_t)multi_ui.port)) enter_play();
            }
        } else { // Play
            view.follow(w, cw, ch);
            Input in;
            bool esc_used = false; // the Esc that opened the pause does not close it in the same frame
            bool tal_now = false;
            bool win_up = w.won && !victory_hidden;
            bool menu_up = pause_open || !w.hero.alive || win_up;
            if (!menu_up) {
                if (auto_play) in = bot.think(w);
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
                        in.aim_x = m.x - w.hero.x;
                        in.aim_y = m.y - w.hero.y;
                    }
                }
                // the HUD click of the last frame (hud.gd _btns): same as its key
                int hc = (bag_open || tal_open) ? HUD_NONE : hud.click;
                hud.click = HUD_NONE;
                bool bag_now = (cfg.pressed(ACT_INV) || hc == HUD_BAG) && !tal_open && !bag_open; // the key that opens it does not close it
                tal_now = (cfg.pressed(ACT_SKILLS) || hc == HUD_TALENTS) && !bag_open && !tal_open;
                if (!bag_open && !tal_open && IsKeyPressed(KEY_C)) { cat_back = Screen::Play; cat_ui.fl = w.floor_num; screen = Screen::Catalog; }
                if (hc == HUD_MAP) map_open = !map_open;
                if (bag_now) { bag_open = true; bag = BagUI{}; }
                if (tal_now) { tal_open = true; skills_ui.open(w); }
                if (cfg.pressed(ACT_MAP) && !bag_open && !tal_open) map_open = !map_open;
                if (cfg.pressed(ACT_HELP) && !bag_open && !tal_open) { help_back = Screen::Play; screen = Screen::Help; }
                if (tal_open) {
                    in = Input{};
                } else if (bag_open) {
                    // the bag pauses the game; the clicks of the last frame and the keys go to World calls
                    in = Input{};
                    if (!bag_now) bag_open = bag_keys(w, bag);
                } else {
                    if (IsKeyPressed(KEY_ESCAPE) || hc == HUD_PAUSE) { pause_open = true; pause_sel = 0; status.clear(); esc_used = true; }
                    // Godot keys (all rebindable in Options > Controls)
                    in.door = in.door || cfg.pressed(ACT_DOOR);
                    in.potion = in.potion || cfg.pressed(ACT_POTION) || hc == HUD_POTION;
                    if (hc == HUD_DASH) in.dash = true;
                    if (hc >= HUD_RANK && hc < HUD_RANK + AB_N) in.rank_up = hc - HUD_RANK + 1;
                    bool ctrl = IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL);
                    if (ctrl) { // port: Ctrl + an ability key raises its rank
                        for (int k = 0; k < AB_N; k++) if (cfg.pressed(BAR_ACTS[k])) in.rank_up = k + 1;
                    }
                    bool dash_down = cfg.down(ACT_DASH);
                    dash_hold = dash_down ? dash_hold + GetFrameTime() : 0.0f;
                    if (!auto_play) {
                        in.dash = in.dash || cfg.pressed(ACT_DASH);
                        in.run = dash_hold >= 0.22f; // stamina.gd RUN_HOLD
                        in.skill = (cfg.pressed(ACT_SKILL) && !ctrl) || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT) || hc == HUD_CAST;
                        in.ult = (cfg.pressed(ACT_ULT) && !ctrl) || hc == HUD_CAST + 6;
                    }
                    if (w.is_safe) {
                        for (int k = 0; k < 7; k++) if (IsKeyPressed(KEY_ONE + k)) in.buy = k + 1;
                    } else if (!auto_play) {
                        if (hc > HUD_CAST && hc < HUD_CAST + 6) in.spell = hc - HUD_CAST; // clicked: aims where the hero faces
                        for (int k = 0; k < 5; k++)
                            if (cfg.pressed((ActId)(ACT_SP1 + k)) && !ctrl) {
                                in.spell = k + 1; // aimed spells land on the cursor
                                Vector2 m = view.to_world(GetMousePosition());
                                in.aim_x = m.x - w.hero.x;
                                in.aim_y = m.y - w.hero.y;
                            }
                        for (int k = 0; k < 3; k++)
                            if (IsKeyPressed(KEY_SIX + k)) {
                                in.staff_spell = k + 1;
                                Vector2 m = view.to_world(GetMousePosition());
                                in.aim_x = m.x - w.hero.x;
                                in.aim_y = m.y - w.hero.y;
                            }
                    }
                }
                if (IsKeyPressed(KEY_F1)) auto_play = !auto_play;
                // port: games save on every new floor; F5 saves now, F9 goes back to the last save
                if (IsKeyPressed(KEY_F5)) { save_now(); w.log_line = status; }
                if (IsKeyPressed(KEY_F9) && can_save) {
                    if (load_slot_now(slot)) w.log_line = "Loaded slot " + std::to_string(slot);
                    else w.log_line = "No save in slot " + std::to_string(slot);
                }
                if (IsKeyPressed(KEY_PAGE_DOWN)) w.next_floor();
                float wheel = GetMouseWheelMove();
                if (wheel != 0) {
                    view.zoom = std::max(0.6f, std::min(3.0f, view.zoom + wheel * 0.1f));
                    cfg.zoom = view.zoom;
                    save_cfg();
                }
            }

            // fixed 60 Hz logic, whatever the frame rate (one step per frame while taking a shot)
            bool frozen = bag_open || tal_open || pause_open || !w.hero.alive || win_up;
            acc += frozen ? 0.0f : (shot.empty() ? GetFrameTime() : TICK_DT);
            if (acc > 0.25f) acc = 0.25f;
            bool first = true;
            while (acc >= TICK_DT) {
                Input step = in;
                if (!first) { step.door = false; step.potion = false; step.buy = 0; step.sell_junk = false; } // one press = one action
                if (!net.running || net.is_host) w.tick(step);
                first = false;
                acc -= TICK_DT;
            }
            if (net.running) net.poll(std::min(GetFrameTime(), 0.1f), w, in);
            if (w.ember_out > 0) {
                eternal.grant(w.ember_out);
                w.ember_out = 0;
                if (can_save) save_eternal(et_path, eternal);
            }
            float fdt = std::min(GetFrameTime(), 0.1f);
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
            if (w.mode == "DAILY" && can_save) daily.track(daily_path, w);
            if (w.floor_num != last_floor && w.hero.alive) {
                last_floor = w.floor_num;
                if (can_save) ranking.submit(Ranking::entry_for(w));
                if (w.mode != "DAILY") save_now();
            }
            if (!shot.empty() && open_bag_at_start && frame + 1 >= frames) bag_open = true;
            if (!shot.empty() && open_tal_at_start && frame + 1 >= frames) { tal_open = true; skills_ui.tab = 1; }
            if (!shot.empty() && open_attr_at_start && frame + 1 >= frames) { tal_open = true; skills_ui.tab = 0; }
            if (!shot.empty() && open_sb_at_start && frame + 1 >= frames) { tal_open = true; skills_ui.tab = 2; }
            if (!shot.empty() && open_map_at_start && frame + 1 >= frames) map_open = true;

            view.follow(w, cw, ch);
            draw_world(w, art, view, cw, ch);
            draw_shop(w, cw, ch);
            if (!w.is_safe && !w.curse_no_map()) draw_minimap(w, minimap, cw, ch);
            if (map_open && !bag_open && !tal_open && !w.curse_no_map()) draw_big_map(w, minimap, cw, ch);
            if (bag_open) draw_bag_screen(w, art, bag, cw, ch);
            if (tal_open) tal_open = draw_skills_screen(w, art, cfg, skills_ui, cw, ch, tal_now);
            draw_hud(w, art, cfg, hud, cw, ch, auto_play, bag_open || tal_open || pause_open || map_open);
            if ((w.is_safe || pause_open) && !bag_open && !tal_open && !map_open) draw_goals_box(goals, w, cw);
            draw_achievement_toast(art, ach_ui, fdt, cw);
            draw_catalog_card(catalog, art, cw, ch);

            if (win_up) {
                int act = draw_victory(w, cw, ch);
                if (IsKeyPressed(KEY_M)) act = 0;
                if (IsKeyPressed(KEY_Q)) act = 1;
                if (IsKeyPressed(KEY_ESCAPE)) act = 2;
                if (act == 0) { save_now(); read_metas(); screen = Screen::Menu; }
                else if (act == 1) { save_now(); quit = true; }
                else if (act == 2) victory_hidden = true;
            } else if (!w.hero.alive) { // port: _draw_dead, Again keeps the class and the slot
                int act = draw_dead(w, std::max(w.hero.best_fl, w.floor_num), cw, ch);
                if (IsKeyPressed(KEY_R)) act = 0;
                if (IsKeyPressed(KEY_M)) act = 1;
                if (IsKeyPressed(KEY_Q)) act = 2;
                if (act == 0) new_run(w.hero.cls);
                else if (act == 1) { read_metas(); screen = Screen::Menu; }
                else if (act == 2) quit = true;
            } else if (pause_open) { // port: _draw_pause
                move_sel(pause_sel, 0, P_N - 1);
                int act = draw_pause(pause_sel, slot, status, cw, ch);
                if (key_any({KEY_ENTER, KEY_KP_ENTER})) act = pause_sel;
                if (IsKeyPressed(KEY_ESCAPE) && !esc_used) act = P_RESUME;
                if (IsKeyPressed(KEY_H)) act = P_HELP;
                if (IsKeyPressed(KEY_O)) act = P_OPTIONS;
                if (IsKeyPressed(KEY_S)) act = P_SAVE;
                if (IsKeyPressed(KEY_N)) act = P_RESTART;
                if (IsKeyPressed(KEY_M)) act = P_MENU;
                if (IsKeyPressed(KEY_Q)) act = P_QUIT;
                if (act == P_RESUME) pause_open = false;
                else if (act == P_HELP) { help_back = Screen::Play; screen = Screen::Help; }
                else if (act == P_OPTIONS) { opt_back = Screen::Play; opt_ui = OptionsUI{}; screen = Screen::Options; }
                else if (act == P_SAVE) save_now();
                else if (act == P_RESTART) new_run(w.hero.cls);
                else if (act == P_MENU) { save_now(); read_metas(); screen = Screen::Menu; pause_open = false; }
                else if (act == P_QUIT) { save_now(); quit = true; }
            }
        }

        // update music, ambience and world/UI sound effects
        bool in_game_screen = (screen == Screen::Play) || (screen == Screen::Help && help_back == Screen::Play) ||
                              ((screen == Screen::Options || screen == Screen::Controls) && opt_back == Screen::Play);
        UiAudioState uis{(int)screen, menu_sel, bag_open, map_open, tal_open, pause_open, bag.sel};
        audio.update(std::min(GetFrameTime(), 0.1f), w, in_game_screen, uis);

        // F12 is Raylib's own screenshot (screenshot000.png in the working folder)
        bool take = !shot.empty() && ++frame >= frames;
        if (take) rlDrawRenderBatchActive(); // read the picture before the buffers swap
        bool ok = take && save_shot(shot);
        EndDrawing();
        if (take) {
            std::printf("%s %s | %s\n", ok ? "saved" : "FAILED", shot.c_str(), w.status_line().c_str());
            break;
        }
        if (shot.empty()) frame++;
    }
    audio.shutdown();
    minimap.unload();
    art.unload();
    CloseWindow();
    return 0;
}
