cmake_minimum_required(VERSION 3.24)
project(Lilypad VERSION 0.1.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

include(cmake/dependencies.cmake)

add_library(scene STATIC
    src/document.cpp
    src/scene.cpp
    src/lua_members.cpp
    src/level_session.cpp
    src/progress.cpp
    src/playback.cpp
    src/audio.cpp
    src/geometry.cpp
    src/ambient_occlusion.cpp
    src/render_options.cpp
    src/world_lighting.cpp
    src/materials.cpp
    src/material_palette.cpp
    src/texture_sequence.cpp
    src/model.cpp
    src/model_library.cpp
    src/interpolation.cpp
    src/model_render.cpp
    src/gui.cpp
    src/ribbons.cpp
    src/quads.cpp
    src/sprites.cpp
    src/renderer.cpp)
target_include_directories(scene PUBLIC src)
target_compile_definitions(scene PUBLIC NOMINMAX)
target_link_libraries(scene PUBLIC lua51 png_reader OpenGL::GL)
target_link_libraries(scene PRIVATE SDL2::SDL2)
target_compile_definitions(scene PRIVATE SDL_MAIN_HANDLED)
add_executable(Lilypad src/main.cpp)
target_compile_definitions(Lilypad PRIVATE SDL_MAIN_HANDLED)
target_link_libraries(Lilypad PRIVATE scene SDL2::SDL2)
if(MINGW)
    target_link_options(Lilypad PRIVATE -static-libgcc -static-libstdc++ -static)
endif()
if(NOT MSVC)
    target_compile_options(Lilypad PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(scene PRIVATE -Wall -Wextra -Wpedantic)
endif()

set(stage "$<TARGET_FILE_DIR:Lilypad>")
add_custom_target(content ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${PROJECT_SOURCE_DIR}/runtime" "${stage}/runtime"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${PROJECT_SOURCE_DIR}/examples/first.ffs" "${stage}/first.ffs"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${stage}/tools"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${PROJECT_SOURCE_DIR}/tools/archive.py" "${PROJECT_SOURCE_DIR}/tools/install.py"
        "${PROJECT_SOURCE_DIR}/tools/map_data.py" "${PROJECT_SOURCE_DIR}/tools/source_data.py"
        "${PROJECT_SOURCE_DIR}/tools/textures.py" "${PROJECT_SOURCE_DIR}/tools/sounds.py"
        "${PROJECT_SOURCE_DIR}/tools/music.py" "${stage}/tools"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${PROJECT_SOURCE_DIR}/tools/lily.py" "${PROJECT_SOURCE_DIR}/tools/themes.py" "${PROJECT_SOURCE_DIR}/tools/theme_scripts.py"
        "${PROJECT_SOURCE_DIR}/tools/models.py" "${PROJECT_SOURCE_DIR}/tools/sky_land.py"
        "${PROJECT_SOURCE_DIR}/tools/entities.py" "${PROJECT_SOURCE_DIR}/tools/hud.py"
        "${PROJECT_SOURCE_DIR}/tools/divers.py" "${PROJECT_SOURCE_DIR}/tools/script_values.py" "${PROJECT_SOURCE_DIR}/tools/patrols.py"
        "${PROJECT_SOURCE_DIR}/tools/retro.py" "${PROJECT_SOURCE_DIR}/tools/suburbia.py" "${PROJECT_SOURCE_DIR}/tools/jungle.py"
        "${PROJECT_SOURCE_DIR}/tools/swamp.py" "${PROJECT_SOURCE_DIR}/tools/demos.py"
        "${PROJECT_SOURCE_DIR}/tools/caves.py" "${PROJECT_SOURCE_DIR}/tools/transforms.py"
        "${PROJECT_SOURCE_DIR}/tools/level_art.py" "${PROJECT_SOURCE_DIR}/tools/powerpacker.py"
        "${PROJECT_SOURCE_DIR}/tools/rigid.py" "${PROJECT_SOURCE_DIR}/tools/routes.py"
        "${PROJECT_SOURCE_DIR}/tools/camera_zones.py" "${PROJECT_SOURCE_DIR}/tools/contacts.py" "${stage}/tools"
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${PROJECT_SOURCE_DIR}/examples" "${stage}/examples"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${lua_SOURCE_DIR}/COPYRIGHT" "${stage}/Lua-COPYRIGHT"
    VERBATIM)
if(WIN32)
    add_custom_command(TARGET Lilypad POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:SDL2::SDL2>" "${stage}"
        VERBATIM)
endif()
add_subdirectory(studio)
