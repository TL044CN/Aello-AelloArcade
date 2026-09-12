cmake_minimum_required(VERSION 3.10)

project(Aello_Arcade)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Aello::Aello / Aello::GUI are expected to already exist as targets by the time
# this is add_subdirectory()'d - the workspace root CMakeLists.txt brings in
# AelloEngine/AelloGUI first. Unlike AelloTest, this project isn't its own git
# repo/standalone-buildable, so it has no submodule fallback.

include_directories(include)

file(GLOB_RECURSE SOURCES "source/*.cpp")

add_executable(Aello_Arcade ${SOURCES})
target_link_libraries(Aello_Arcade PUBLIC Aello::Aello Aello::GUI Aello::Physics)

# Ship-friendly RPATH: search next to this executable itself first, so shipping this
# app is just copying libAello.so/libAello_GUI.so alongside Aello_Arcade, without
# installing anything or setting LD_LIBRARY_PATH.
set(AELLO_ARCADE_LOCAL_RPATH_ORIGIN "$ORIGIN")
if(APPLE)
    set(AELLO_ARCADE_LOCAL_RPATH_ORIGIN "@loader_path")
endif()
set_target_properties(Aello_Arcade PROPERTIES
    BUILD_RPATH "${AELLO_ARCADE_LOCAL_RPATH_ORIGIN}"
    INSTALL_RPATH "${AELLO_ARCADE_LOCAL_RPATH_ORIGIN}"
)

# Compile HLSL shaders to SPIR-V (see AelloEngine/CMakeFiles/shaders.cmake)
aello_add_shaders(Aello_Arcade ${CMAKE_CURRENT_SOURCE_DIR}/shaders)

# Compile the engine's runtime shaders (tonemap, fullscreen quad, shadow cast)
aello_add_engine_runtime_shaders(Aello_Arcade)

# Copy texture assets to the build directory (see AelloEngine/CMakeFiles/textures.cmake)
aello_add_textures(Aello_Arcade ${CMAKE_CURRENT_SOURCE_DIR}/textures)

# Copy texture atlas manifests to the build directory (see AelloEngine/CMakeFiles/atlases.cmake)
aello_add_atlases(Aello_Arcade ${CMAKE_CURRENT_SOURCE_DIR}/atlases)

# Copy material XML files to the build directory (see AelloEngine/CMakeFiles/materials.cmake)
aello_add_materials(Aello_Arcade ${CMAKE_CURRENT_SOURCE_DIR}/materials)

# Copy particle emitter XML manifests to the build directory (see AelloEngine/CMakeFiles/particle_emitters.cmake)
aello_add_particle_emitters(Aello_Arcade ${CMAKE_CURRENT_SOURCE_DIR}/particle_emitters)

# Compile Aello_GUI's own bundled chrome shaders (see AelloGUI/CMakeFiles/shaders.cmake)
aello_gui_add_shaders(Aello_Arcade)

# Copy font (.ttf/.otf) files to the build directory (see AelloEngine/CMakeFiles/fonts.cmake)
aello_add_fonts(Aello_Arcade ${CMAKE_CURRENT_SOURCE_DIR}/fonts)

# Copy audio (.wav/etc) files to the build directory (see AelloEngine/CMakeFiles/audio.cmake)
aello_add_audio(Aello_Arcade ${CMAKE_CURRENT_SOURCE_DIR}/audio)
