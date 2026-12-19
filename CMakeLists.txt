cmake_minimum_required(VERSION 3.24)
project(MicroRPG7 VERSION 7.4.7 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# OpenGL of the game: 2.1 runs on old iGPUs (Core 2 Duo era); 3.3 for newer shaders later
set(MRPG_GL "2.1" CACHE STRING "OpenGL version for Raylib: 2.1 or 3.3")
option(MRPG_SANITIZE "AddressSanitizer + UndefinedBehaviorSanitizer (debug builds)" OFF)
option(MRPG_PORTABLE "Release packages: libstdc++ and libgcc inside the Linux binary" OFF)
# Windows PCs with no GPU driver (Basic Display Adapter, virtual machines) have no OpenGL at all: this build
# draws with Raylib's own software renderer (rlsw) through plain Win32, shipped as MicroRPG-software.exe
# tests/update_e2e.sh: a copy that says it is another version; MRPG_UPDATES: the in-game updater (packages)
set(MRPG_TEST_VERSION "" CACHE STRING "Fake version for the update test")
option(MRPG_UPDATES "In-game updates from the v7 branch (on in tools/package.sh builds)" OFF)
if(MRPG_TEST_VERSION)
  add_compile_definitions(MRPG_TEST_VERSION="${MRPG_TEST_VERSION}")
endif()
if(MRPG_UPDATES)
  add_compile_definitions(MRPG_UPDATES=1)
endif()
option(MRPG_SOFT "Windows: Raylib software renderer instead of OpenGL" OFF)

set(MRPG_WARN -Wall -Wextra -Wpedantic -Wshadow -Wnon-virtual-dtor -Wnull-dereference -Wdouble-promotion -Wformat=2)
if(MRPG_SANITIZE)
  add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=undefined)
  add_link_options(-fsanitize=address,undefined)
endif()

# ---- the rules of the game, no Raylib ----
add_library(mrpg_core STATIC
  src/core/data.cpp
  src/core/floor_gen.cpp
  src/core/world.cpp
  src/core/bot.cpp
  src/core/items.cpp
  src/core/items_data.cpp
  src/core/gear.cpp
  src/core/shop.cpp
  src/core/powers.cpp
  src/core/enemy_ai.cpp src/core/boss.cpp src/core/elites.cpp src/core/mutators.cpp src/core/events.cpp src/core/deep.cpp src/core/forge.cpp src/core/eternal.cpp src/core/daily.cpp src/core/sanctuary.cpp src/core/achievements.cpp src/core/catalog.cpp src/core/magic.cpp src/core/curses.cpp src/core/pylons_pacts.cpp src/core/bounties_nemesis.cpp src/core/goals.cpp src/core/arms.cpp src/core/pet.cpp src/core/ranking.cpp src/core/online.cpp src/core/update7.cpp src/core/chars.cpp src/core/net.cpp src/core/party.cpp src/core/updater.cpp src/core/audio_pack.cpp src/core/synth.cpp src/core/skills.cpp src/core/spells.cpp src/core/minions.cpp src/core/ultimate.cpp src/core/talents.cpp src/core/attrs.cpp src/core/tiles.cpp src/core/sight.cpp src/core/json.cpp src/core/save.cpp)
target_include_directories(mrpg_core PUBLIC src)
target_compile_options(mrpg_core PRIVATE ${MRPG_WARN})
if(WIN32)
  target_link_libraries(mrpg_core PUBLIC ws2_32)
endif()

add_executable(microrpg_sim src/headless/main.cpp)
target_link_libraries(microrpg_sim PRIVATE mrpg_core)
target_compile_options(microrpg_sim PRIVATE ${MRPG_WARN})

# multiplayer stress test, no window: tests/net_stress.sh (a host and 5 guests, here or in podman)
add_executable(microrpg_netstress src/headless/net_stress.cpp)
target_link_libraries(microrpg_netstress PRIVATE mrpg_core)
target_compile_options(microrpg_netstress PRIVATE ${MRPG_WARN})

add_executable(microrpg_tests tests/test_main.cpp tests/test_floor.cpp tests/test_combat.cpp tests/test_progress.cpp tests/test_gear.cpp tests/test_shop.cpp tests/test_powers.cpp tests/test_enemy_ai.cpp tests/test_boss.cpp tests/test_elites.cpp tests/test_mutators.cpp tests/test_events.cpp tests/test_deep.cpp tests/test_forge.cpp tests/test_eternal.cpp tests/test_ach_market.cpp tests/test_magic.cpp tests/test_curses_pylons_pacts.cpp tests/test_bounties_goals_market.cpp tests/test_arms_events.cpp tests/test_pet_trial_ascend.cpp tests/test_ranking_chars.cpp tests/test_net_updater.cpp tests/test_audio_pack.cpp tests/test_skills.cpp tests/test_spells.cpp tests/test_minions.cpp tests/test_ultimate.cpp tests/test_talents.cpp tests/test_attrs.cpp tests/test_bot.cpp tests/test_tiles.cpp tests/test_sight.cpp tests/test_save.cpp tests/test_party.cpp tests/test_online.cpp tests/test_update7.cpp tests/test_synth.cpp tests/test_class_audit.cpp)
target_link_libraries(microrpg_tests PRIVATE mrpg_core)
target_compile_options(microrpg_tests PRIVATE ${MRPG_WARN})

# the online ranking client against a real server (tests/online.sh); no window, no Raylib
if(NOT WIN32)
  find_package(Threads REQUIRED)
  add_executable(microrpg_online_check tests/online_check.cpp src/game/online_net.cpp)
  target_link_libraries(microrpg_online_check PRIVATE mrpg_core Threads::Threads)
  target_compile_options(microrpg_online_check PRIVATE ${MRPG_WARN})
endif()

# ---- the window, only when asked (tests and the simulation never need it) ----
option(MRPG_GAME "Build the game window (downloads Raylib once)" ON)
if(MRPG_GAME)
  include(FetchContent)
  set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
  set(BUILD_GAMES OFF CACHE BOOL "" FORCE)
  set(CUSTOMIZE_BUILD OFF CACHE BOOL "" FORCE)
  set(OPENGL_VERSION "${MRPG_GL}" CACHE STRING "" FORCE)
  if(MRPG_SOFT)
    if(WIN32)
      set(PLATFORM "Win32" CACHE STRING "" FORCE)
    else() # Linux: no window, drawn in memory, only to measure and profile the Windows software path
      set(PLATFORM "Memory" CACHE STRING "" FORCE)
    endif()
    set(OPENGL_VERSION "Software" CACHE STRING "" FORCE)
  endif()
  if(UNIX AND NOT APPLE)
    # libGL.so.1 is on every Linux desktop, libOpenGL.so.0 (GLVND) is not always installed
    set(OpenGL_GL_PREFERENCE LEGACY)
  endif()
  # MRPG_SOFT: Raylib's Win32 backend gets the key and character queues (tools/patch-raylib.sh) before it compiles
  set(MRPG_RAYLIB_PATCH)
  if(MRPG_SOFT)
    set(MRPG_RAYLIB_PATCH PATCH_COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/tools/patch-raylib.sh" <SOURCE_DIR>)
    if(FETCHCONTENT_SOURCE_DIR_RAYLIB) # a shared source folder skips PATCH_COMMAND, patch it here
      execute_process(COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/tools/patch-raylib.sh" "${FETCHCONTENT_SOURCE_DIR_RAYLIB}"
        RESULT_VARIABLE MRPG_PATCH_RC)
      if(NOT MRPG_PATCH_RC EQUAL 0)
        message(FATAL_ERROR "could not patch Raylib in ${FETCHCONTENT_SOURCE_DIR_RAYLIB}")
      endif()
    endif()
  endif()
  FetchContent_Declare(raylib
    GIT_REPOSITORY https://github.com/raysan5/raylib.git
    GIT_TAG 6.2
    GIT_SHALLOW TRUE
    ${MRPG_RAYLIB_PATCH})
  FetchContent_MakeAvailable(raylib)

  add_executable(microrpg src/game/main.cpp src/game/ui.cpp src/game/render.cpp src/game/render_actors.cpp src/game/render_items.cpp src/game/sanctuary_ui.cpp src/game/menus.cpp src/game/bag_ui.cpp src/game/minimap.cpp src/game/hud.cpp src/game/hud_fx.cpp src/game/curse_fx.cpp src/game/tab_ui.cpp src/game/settings.cpp src/game/options_ui.cpp src/game/skills_ui.cpp src/game/eternal_ui.cpp src/game/ach_ui.cpp src/game/catalog_ui.cpp src/game/ranking_ui.cpp src/game/multi_ui.cpp src/game/zip_pack.cpp src/game/audio.cpp src/game/pack_fetch.cpp src/game/online_net.cpp src/game/soft_twin.cpp src/game/update_net.cpp src/game/update_boot.cpp src/game/update_ui.cpp src/game/mesa_win.cpp)
  find_package(Threads REQUIRED)
  target_link_libraries(microrpg PRIVATE mrpg_core raylib Threads::Threads)
  target_compile_options(microrpg PRIVATE ${MRPG_WARN})
  if(MRPG_SOFT)
    target_compile_definitions(microrpg PRIVATE MRPG_SOFTWARE=1)
  endif()
  if(WIN32)
    # one self-contained exe: libstdc++, libgcc and winpthread inside (Windows has no libwinpthread-1.dll),
    # and a window program: no black console window next to the game
    target_link_options(microrpg PRIVATE -static -Wl,--subsystem,windows)
  elseif(UNIX AND NOT APPLE)
    # only the libraries really used (raylib's CMake also lists GLU, SM and ICE)
    target_link_options(microrpg PRIVATE -Wl,--as-needed)
    if(MRPG_PORTABLE)
      target_link_options(microrpg PRIVATE -static-libgcc -static-libstdc++)
    endif()
  endif()
  add_custom_command(TARGET microrpg POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/assets $<TARGET_FILE_DIR:microrpg>/assets)
endif()
