// MicroRPG 7.0 with a window.
//   microrpg [--seed N] [--floor N] [--class Warrior] [--auto] [--shot FILE.png --frames N] [--size WxH]
// --shot draws N frames (the bot plays when --auto is given), saves the picture and quits.
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <string>
#include "raylib.h"
#include "rlgl.h"
#include "../core/bot.h"
#include "../core/world.h"
#include "render.h"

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

int main(int argc, char** argv) {
    uint64_t seed = (uint64_t)std::time(nullptr);
    int floor = 1, frames = 90, sw = 1280, sh = 720;
    std::string cls = "Warrior", shot;
    bool auto_play = false;
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        auto next = [&]() { return i + 1 < argc ? std::string(argv[++i]) : std::string(); };
        if (a == "--seed") seed = std::strtoull(next().c_str(), nullptr, 10);
        else if (a == "--floor") floor = std::atoi(next().c_str());
        else if (a == "--class") cls = next();
        else if (a == "--auto") auto_play = true;
        else if (a == "--shot") shot = next();
        else if (a == "--frames") frames = std::atoi(next().c_str());
        else if (a == "--size") { std::string s = next(); std::sscanf(s.c_str(), "%dx%d", &sw, &sh); }
        else { std::fprintf(stderr, "unknown option %s\n", a.c_str()); return 1; }
    }

    unsigned flags = FLAG_WINDOW_RESIZABLE | FLAG_MSAA_4X_HINT;
    if (shot.empty()) flags |= FLAG_VSYNC_HINT;
    SetConfigFlags(flags);
    SetTraceLogLevel(LOG_WARNING);
    InitWindow(sw, sh, "MicroRPG 7.0");
    if (!shot.empty()) SetTargetFPS(0);
    Art art;
    if (!art.load(assets_dir())) {
        std::fprintf(stderr, "art not found in %s (set MRPG_ASSETS)\n", assets_dir().c_str());
        CloseWindow();
        return 1;
    }

    World w;
    w.init_game(seed, cls, floor);
    std::printf("seed %llu\n", (unsigned long long)seed);
    Bot bot;
    View view;
    float acc = 0;
    int frame = 0;

    while (!WindowShouldClose()) {
        int cw = GetScreenWidth(), ch = GetScreenHeight();
        view.follow(w, cw, ch);

        Input in;
        if (auto_play) {
            in = bot.think(w);
        } else {
            in.dx = (float)((IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT)) - (IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT)));
            in.dy = (float)((IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN)) - (IsKeyDown(KEY_W) || IsKeyDown(KEY_UP)));
            in.attack = IsMouseButtonDown(MOUSE_BUTTON_LEFT) || IsKeyDown(KEY_SPACE);
            if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
                Vector2 m = view.to_world(GetMousePosition());
                in.aim_x = m.x - w.hero.x;
                in.aim_y = m.y - w.hero.y;
            }
        }
        in.door = in.door || IsKeyPressed(KEY_E);
        in.potion = in.potion || IsKeyPressed(KEY_Q);
        if (IsKeyPressed(KEY_F1)) auto_play = !auto_play;
        if (IsKeyPressed(KEY_PAGE_DOWN)) w.next_floor();
        if (IsKeyPressed(KEY_R) && !w.hero.alive) w.init_game(seed, cls, floor);
        float wheel = GetMouseWheelMove();
        if (wheel != 0) view.zoom = std::max(0.6f, std::min(3.0f, view.zoom + wheel * 0.1f));

        // fixed 60 Hz logic, whatever the frame rate (one step per frame while taking a shot)
        acc += shot.empty() ? GetFrameTime() : TICK_DT;
        if (acc > 0.25f) acc = 0.25f;
        bool first = true;
        while (acc >= TICK_DT) {
            Input step = in;
            if (!first) { step.door = false; step.potion = false; } // one press = one action
            w.tick(step);
            first = false;
            acc -= TICK_DT;
        }

        BeginDrawing();
        ClearBackground(BLACK);
        view.follow(w, cw, ch);
        draw_world(w, art, view, cw, ch);
        draw_hud(w, cw, ch, auto_play);
        // F12 is Raylib's own screenshot (screenshot000.png in the working folder)
        bool take = !shot.empty() && ++frame >= frames;
        if (take) rlDrawRenderBatchActive(); // read the picture before the buffers swap
        bool ok = take && save_shot(shot);
        EndDrawing();
        if (take) {
            std::printf("%s %s | %s\n", ok ? "saved" : "FAILED", shot.c_str(), w.status_line().c_str());
            break;
        }
    }
    art.unload();
    CloseWindow();
    return 0;
}
