cmake_minimum_required(VERSION 3.24)
project(MicroRPG7 VERSION 7.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# OpenGL of the game: 2.1 runs on old iGPUs (Core 2 Duo era); 3.3 for newer shaders later
set(MRPG_GL "2.1" CACHE STRING "OpenGL version for Raylib: 2.1 or 3.3")
option(MRPG_SANITIZE "AddressSanitizer + UndefinedBehaviorSanitizer (debug builds)" OFF)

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
  src/core/gear.cpp)
target_include_directories(mrpg_core PUBLIC src)
target_compile_options(mrpg_core PRIVATE ${MRPG_WARN})

add_executable(microrpg_sim src/headless/main.cpp)
target_link_libraries(microrpg_sim PRIVATE mrpg_core)
target_compile_options(microrpg_sim PRIVATE ${MRPG_WARN})

add_executable(microrpg_tests tests/test_main.cpp tests/test_floor.cpp tests/test_combat.cpp tests/test_progress.cpp tests/test_gear.cpp)
target_link_libraries(microrpg_tests PRIVATE mrpg_core)
target_compile_options(microrpg_tests PRIVATE ${MRPG_WARN})

# ---- the window, only when asked (tests and the simulation never need it) ----
option(MRPG_GAME "Build the game window (downloads Raylib once)" ON)
if(MRPG_GAME)
  include(FetchContent)
  set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
  set(BUILD_GAMES OFF CACHE BOOL "" FORCE)
  set(CUSTOMIZE_BUILD OFF CACHE BOOL "" FORCE)
  set(OPENGL_VERSION "${MRPG_GL}" CACHE STRING "" FORCE)
  FetchContent_Declare(raylib
    GIT_REPOSITORY https://github.com/raysan5/raylib.git
    GIT_TAG 6.2
    GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(raylib)

  add_executable(microrpg src/game/main.cpp src/game/render.cpp)
  target_link_libraries(microrpg PRIVATE mrpg_core raylib)
  target_compile_options(microrpg PRIVATE ${MRPG_WARN})
  add_custom_command(TARGET microrpg POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/assets $<TARGET_FILE_DIR:microrpg>/assets)
endif()
