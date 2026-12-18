// The screens around the game: title menu, save slots, mode, class pick, help, pause, death, victory.
// port: main.gd _draw_menu, _draw_slots, _draw_mode, _draw_class_select, _draw_help, _draw_pause,
// _draw_dead, _draw_victory, drawn with the same kit (ui.h) and the same numbers as the Godot game.
// Each draw function also returns what the mouse clicked this frame (-1 = nothing); main.cpp maps
// the keys to the same numbers, so mouse and keyboard always do the same thing.
#pragma once
#include <string>
#include <utility>
#include "../core/save.h"
#include "render.h"
#include "settings.h"

enum class Screen { Welcome, Menu, Slots, Mode, Class, Multi, MpSlots, Help, Options, Controls, Eternal, Achievements, Catalog, Ranking, Play };

// title menu, in the Godot order: Return, Singleplayer, Multiplayer, Eternal Talents, Item Catalog,
// Achievements, Ranking, Options, Help, Quit (the arrows walk them in this order)
constexpr int MENU_RETURN = 0, MENU_SOLO = 1, MENU_MULTI = 2, MENU_ETERNAL = 3, MENU_CATALOG = 4, MENU_ACH = 5, MENU_RANKING = 6, MENU_OPTIONS = 7, MENU_HELP = 8, MENU_QUIT = 9;
std::string mode_name(const std::string& m); // port: World.MODES[m].name

struct MenuInfo {
    bool can_return = false;
    std::string return_label;   // "Warrior LV 7, floor 12"
    int embers = 0, cat_found = 0, cat_total = 0, ach_got = 0, ach_total = 0;
    std::string version;        // bottom right
    std::string note;           // bottom left (audio download, update)
};
int draw_main_menu(const Art& art, int sel, const MenuInfo& mi, int sw, int sh);
// slots: returns 1 to 3, or 4 for Daily Challenge
int draw_slots(const Art& art, const SaveMeta metas[MAX_SLOTS], int sel, const std::string& daily_date, const std::string& daily_status, int sw, int sh);
// mode: returns 0 TRIAL, 1 HARD, 2 ENDLESS
int draw_mode_select(const Art& art, int sel, int sw, int sh);
// classes: returns 0 to 7
int draw_class_select(const Art& art, int sel, int sw, int sh);
void draw_help(const Art& art, const Settings& s, bool in_game, int sw, int sh);
// pause, in the Godot order
enum PauseAct { P_RESUME, P_HELP, P_CATALOG, P_VSYNC, P_GFX, P_MUSIC, P_SOUND, P_SAVE, P_RESTART, P_MENU, P_QUIT, P_N };
struct PauseInfo {
    int slot = 1;
    bool daily = false;
    std::string status;          // "Saved to slot 1" after a save
    int cat_found = 0, cat_total = 0;
};
// vol_drag / changed: the music and sound bars of the menu move the volumes in s
int draw_pause(int sel, const PauseInfo& pi, Settings& s, int& vol_drag, bool& changed, int sw, int sh);
// death: 0 again, 1 menu, 2 quit
int draw_dead(const World& w, int best_floor, int sw, int sh);
// victory: 0 menu, 1 quit, 2 stay, 3 Eternal Talents
int draw_victory(const World& w, int embers, int sw, int sh);
Color class_color(const std::string& cls);
std::pair<const char*, const char*> passive_of(const std::string& cls); // port: world.gd PASSIVES (name, text)
