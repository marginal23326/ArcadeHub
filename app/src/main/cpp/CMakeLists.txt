cmake_minimum_required(VERSION 3.22.1)
project(arcadehub LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Portable code: everything except the Android entry point. It only needs GLES2.
set(ARCADEHUB_CORE_SOURCES
    app/app.cpp
    audio/mixer.cpp
    gfx/font.cpp
    gfx/renderer.cpp
    storage/save_data.cpp
    ui/game_screen.cpp
    ui/widgets.cpp
    games/hub/hub_screen.cpp
    games/block_stack/block_stack_game.cpp
    games/block_stack/block_stack_screen.cpp
    games/echo_runner/echo_runner_game.cpp
    games/echo_runner/echo_runner_screen.cpp
    games/orbit_hop/orbit_hop_game.cpp
    games/orbit_hop/orbit_hop_screen.cpp
    games/snake/snake_ai.cpp
    games/snake/snake_game.cpp
    games/snake/snake_maps.cpp
    games/snake/snake_screen.cpp
)

add_library(arcadehub SHARED
    ${ARCADEHUB_CORE_SOURCES}
    platform/android/audio_output.cpp
    platform/android/egl_surface.cpp
    platform/android/main.cpp
)

target_include_directories(arcadehub PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(arcadehub PRIVATE
    -O3 -ffast-math -fno-exceptions -fno-rtti
    -fvisibility=hidden -ffunction-sections -fdata-sections
    -flto=thin -Wall -Wextra
)
# LTO is set by flag: CMake 3.22's INTERPROCEDURAL_OPTIMIZATION asks for the gold
# linker, which current NDKs no longer ship.
target_link_options(arcadehub PRIVATE
    -flto=thin -Wl,--gc-sections -Wl,-z,max-page-size=16384
)
target_link_libraries(arcadehub PRIVATE aaudio android EGL GLESv2 log)
