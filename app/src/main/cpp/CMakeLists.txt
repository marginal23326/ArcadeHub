cmake_minimum_required(VERSION 3.22.1)
project(arcadehub LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Portable code: everything except the Android entry point. It only needs GLES2.
set(ARCADEHUB_CORE_SOURCES
    app/app.cpp
    audio/mixer.cpp
    audio/vorbis.cpp
    gfx/font.cpp
    gfx/renderer.cpp
    storage/save_data.cpp
    ui/game_screen.cpp
    ui/goals.cpp
    ui/mission_screen.cpp
    ui/widgets.cpp
    games/hub/hub_screen.cpp
    games/jelly_jar/jelly_art.cpp
    games/jelly_jar/jelly_jar_game.cpp
    games/jelly_jar/jelly_jar_screen.cpp
    games/block_stack/block_stack_game.cpp
    games/block_stack/block_stack_screen.cpp
    games/block_stack/stack_art.cpp
    games/block_stack/stack_icons.cpp
    games/block_stack/stack_scenery.cpp
    games/echo_runner/echo_runner_art.cpp
    games/echo_runner/echo_runner_game.cpp
    games/echo_runner/echo_runner_screen.cpp
    games/emberdeep/ember_art.cpp
    games/emberdeep/ember_boss.cpp
    games/emberdeep/boss_art/bramble.cpp
    games/emberdeep/boss_art/bramble_hazards.cpp
    games/emberdeep/boss_art/prism.cpp
    games/emberdeep/boss_art/prism_hazards.cpp
    games/emberdeep/boss_art/forge.cpp
    games/emberdeep/boss_art/forge_hazards.cpp
    games/emberdeep/boss_art/moth.cpp
    games/emberdeep/boss_art/moth_hazards.cpp
    games/emberdeep/boss_art/snuffer.cpp
    games/emberdeep/boss_art/snuffer_hazards.cpp
    games/emberdeep/boss_art/draw.cpp
    games/emberdeep/ember_combat.cpp
    games/emberdeep/game/catalog.cpp
    games/emberdeep/game/run.cpp
    games/emberdeep/game/save.cpp
    games/emberdeep/game/testing.cpp
    games/emberdeep/game/input.cpp
    games/emberdeep/game/movement.cpp
    games/emberdeep/game/powers.cpp
    games/emberdeep/game/health.cpp
    games/emberdeep/game/interact.cpp
    games/emberdeep/game/trials.cpp
    games/emberdeep/game/travel.cpp
    games/emberdeep/game/upgrades.cpp
    games/emberdeep/game/update.cpp
    games/emberdeep/ember_icons.cpp
    games/emberdeep/ember_reach.cpp
    games/emberdeep/scenery/tiles.cpp
    games/emberdeep/scenery/undergrowth.cpp
    games/emberdeep/scenery/surfaces.cpp
    games/emberdeep/scenery/ledges.cpp
    games/emberdeep/scenery/hazards.cpp
    games/emberdeep/scenery/backdrop.cpp
    games/emberdeep/scenery/land_moss.cpp
    games/emberdeep/scenery/land_fens.cpp
    games/emberdeep/scenery/land_sky.cpp
    games/emberdeep/scenery/land_cistern.cpp
    games/emberdeep/scenery/land_crystal.cpp
    games/emberdeep/scenery/land_forge.cpp
    games/emberdeep/scenery/land_heart.cpp
    games/emberdeep/screen/run.cpp
    games/emberdeep/screen/input.cpp
    games/emberdeep/screen/events.cpp
    games/emberdeep/screen/audio.cpp
    games/emberdeep/screen/update.cpp
    games/emberdeep/screen/world.cpp
    games/emberdeep/screen/effects.cpp
    games/emberdeep/screen/menus.cpp
    games/emberdeep/screen/map.cpp
    games/emberdeep/screen/hud.cpp
    games/emberdeep/screen/cards.cpp
    games/emberdeep/screen/choices.cpp
    games/emberdeep/screen/pause.cpp
    games/emberdeep/ember_sprites.cpp
    games/emberdeep/ember_world.cpp
    games/emberdeep/worldgen/builder.cpp
    games/emberdeep/worldgen/creatures.cpp
    games/emberdeep/worldgen/drafts.cpp
    games/emberdeep/worldgen/features.cpp
    games/emberdeep/worldgen/furnish.cpp
    games/emberdeep/worldgen/hazards.cpp
    games/emberdeep/worldgen/joins.cpp
    games/emberdeep/worldgen/layout.cpp
    games/emberdeep/worldgen/proof.cpp
    games/emberdeep/worldgen/rooms.cpp
    games/emberdeep/worldgen/ways.cpp
    games/orbit_hop/orbit_hop_art.cpp
    games/orbit_hop/orbit_hop_game.cpp
    games/orbit_hop/orbit_hop_screen.cpp
    games/snake/ai/engine.cpp
    games/snake/ai/eval.cpp
    games/snake/ai/search.cpp
    games/snake/ai_player.cpp
    games/snake/snake_game.cpp
    games/snake/snake_maps.cpp
    games/snake/snake_screen.cpp
)

# Third-party code; its warnings are not ours to fix.
set_source_files_properties(audio/vorbis.cpp PROPERTIES COMPILE_OPTIONS -w)

# On a PC, build the desktop host instead of the Android library.
if(NOT ANDROID)
    include(platform/desktop/desktop.cmake)
    return()
endif()

add_library(arcadehub SHARED
    ${ARCADEHUB_CORE_SOURCES}
    platform/android/audio_output.cpp
    platform/android/egl_surface.cpp
    platform/android/main.cpp
)

target_include_directories(arcadehub PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(arcadehub PRIVATE
    # No fast-math or fused multiply-add: the bot's scores must match its reference.
    -O3 -ffp-contract=off -fno-exceptions -fno-rtti
    -fvisibility=hidden -ffunction-sections -fdata-sections
    -flto=thin -Wall -Wextra
)
if(ANDROID_ABI STREQUAL "armeabi-v7a")
    target_compile_options(arcadehub PRIVATE -mfpu=neon -mtune=cortex-a53)
endif()
# LTO is set by flag: CMake 3.22's INTERPROCEDURAL_OPTIMIZATION asks for the gold
# linker, which current NDKs no longer ship.
target_link_options(arcadehub PRIVATE
    -flto=thin -Wl,--gc-sections -Wl,-z,max-page-size=16384
)
target_link_libraries(arcadehub PRIVATE aaudio android EGL GLESv2 log)
