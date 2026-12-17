// The screens around the game: title menu, save slots, class pick, help, pause and death.
// port: main.gd _draw_menu, _draw_slots, _draw_class_select, _draw_help, _draw_pause, _draw_dead.
// Each draw function also returns what the mouse clicked this frame (-1 = nothing); main.cpp maps
// the keys to the same numbers, so mouse and keyboard always do the same thing.
#pragma once
#include <string>
#include "../core/save.h"
#include "render.h"
#include "settings.h"

enum class Screen { Menu, Slots, Mode, Class, Multi, Help, Options, Controls, Eternal, Achievements, Catalog, Ranking, Play };

// title menu: 0 Return, 1 Singleplayer, 2 Multiplayer, 3 Eternal, 4 Achievements, 5 Catalog, 6 Ranking, 7 Help, 8 Options, 9 Quit
constexpr int MENU_RETURN = 0, MENU_SOLO = 1, MENU_MULTI = 2, MENU_ETERNAL = 3, MENU_ACH = 4, MENU_CATALOG = 5, MENU_RANKING = 6, MENU_HELP = 7, MENU_OPTIONS = 8, MENU_QUIT = 9;
int draw_main_menu(const Art& art, int sel, bool can_return, const std::string& return_label, int embers, int sw, int sh);
// slots: returns 1 to 3, or 4 for Daily Challenge
int draw_slots(const SaveMeta metas[MAX_SLOTS], int sel, const std::string& daily_date, const std::string& daily_status, int sw, int sh);
// mode: returns 0 TRIAL, 1 HARD, 2 ENDLESS
int draw_mode_select(int sel, int sw, int sh);
// classes: returns 0 to 7
int draw_class_select(const Art& art, int sel, int sw, int sh);
void draw_help(const Settings& s, int sw, int sh);
// pause: actions in this order
enum PauseAct { P_RESUME, P_HELP, P_OPTIONS, P_SAVE, P_RESTART, P_MENU, P_QUIT, P_N };
int draw_pause(int sel, int slot, const std::string& status, int sw, int sh);
// death: 0 again, 1 menu, 2 quit
int draw_dead(const World& w, int best_floor, int sw, int sh);
// victory: 0 menu, 1 quit, 2 stay
int draw_victory(const World& w, int sw, int sh);
Color class_color(const std::string& cls);
