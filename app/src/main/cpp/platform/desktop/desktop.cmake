# The games in a window on a PC, to try them without a device. Needs SDL2.
find_package(SDL2 REQUIRED)

add_executable(arcadehub_desktop ${ARCADEHUB_CORE_SOURCES} platform/desktop/main.cpp)
set_target_properties(arcadehub_desktop PROPERTIES OUTPUT_NAME ArcadeHub WIN32_EXECUTABLE ON)
target_include_directories(arcadehub_desktop PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(arcadehub_desktop PRIVATE
    ARCADEHUB_ASSETS="${CMAKE_CURRENT_SOURCE_DIR}/../assets")
target_compile_options(arcadehub_desktop PRIVATE -O2 -ffp-contract=off -fno-exceptions -fno-rtti)

if(WIN32)
    target_sources(arcadehub_desktop PRIVATE platform/desktop/windows/gl_loader.cpp)
    target_include_directories(arcadehub_desktop PRIVATE platform/desktop/windows)
    # Linked statically where SDL2 allows, so the .exe runs on its own.
    target_link_options(arcadehub_desktop PRIVATE -static)
    if(TARGET SDL2::SDL2-static)
        target_link_libraries(arcadehub_desktop PRIVATE SDL2::SDL2-static opengl32)
    else()
        target_link_libraries(arcadehub_desktop PRIVATE SDL2::SDL2 opengl32)
    endif()
else()
    target_link_libraries(arcadehub_desktop PRIVATE SDL2::SDL2 GLESv2)
endif()
