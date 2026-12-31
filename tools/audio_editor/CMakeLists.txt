# The audio editor: a window (the gui variant, the default) and a command line in one executable; the cli variant has
# the command line only. info reads a WAV; convert renders it as a clip the audio Module plays (48000 Hz PCM16) to a
# file. Bringing the clip into a game's content (copying and registering it) is AssetBuilder's import. The clip
# format is the audio Module's (GYO::Audio); asset (GYO::Asset) only joins a version 2 project's content root and path.
# Files go through engine/io, JSON through the json Module.
add_library(gyo_audio_editor_core STATIC
    src/Conversion.cpp
    src/Edit.cpp
    src/Editor.cpp
    src/FileAccess.cpp
    src/Operations.cpp
    src/ProjectFile.cpp
    src/SoundExport.cpp
    src/Wav.cpp
    src/Waveform.cpp
)
target_include_directories(gyo_audio_editor_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_features(gyo_audio_editor_core PUBLIC cxx_std_20)
# The preview's player, which the content editor has too.
add_subdirectory(../audio_preview audio_preview)
target_link_libraries(gyo_audio_editor_core
    PUBLIC gyo_audio_preview GYO::Base GYO::Audio GYO::Time GYO::Window GYO::Shell GYO::Json
    PRIVATE GYO::Asset GYO::IO GYO::OS
)
# Reproducible conversion: no fused multiply-add, so a compiler may not round the filter differently from the plain
# expression (the same source and settings give the same bytes on every platform).
if(NOT MSVC)
    set_source_files_properties(src/Conversion.cpp PROPERTIES COMPILE_OPTIONS "-ffp-contract=off")
endif()

set(_gyo_audio_editor_targets gyo_audio_editor_core gyo_audio_editor)
add_executable(gyo_audio_editor src/Main.cpp)
target_compile_features(gyo_audio_editor PRIVATE cxx_std_20)
# The UTF-8 command line and console come from the OS layer.
target_link_libraries(gyo_audio_editor PRIVATE gyo_audio_editor_core GYO::OS)
if(GYO_TOOL_VARIANT STREQUAL "gui")
    # The window (plugins/imgui's README): the editor's System on world_imgui in imgui_tool_window's Product, imgui_render in
    # the render World. The library has no backend; the executable carries sdl_window, sdl_gpu and sdl_audio, the GUI
    # test none (tests/audio_editor).
    add_library(gyo_audio_editor_gui STATIC src/gui/EditorWindow.cpp)
    # src/gui/EditorAccess.hpp, which the GUI test includes too.
    target_include_directories(gyo_audio_editor_gui PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
    target_link_libraries(gyo_audio_editor_gui
        PUBLIC gyo_audio_editor_core gyo_audio_preview_port GYO::Orchestration
        PRIVATE GYO::ImguiToolWindow GYO::Imgui GYO::Kernel)
    target_sources(gyo_audio_editor PRIVATE src/gui/RunEditor.cpp)
    target_compile_definitions(gyo_audio_editor PRIVATE GYO_AUDIO_EDITOR_GUI=1)
    target_link_libraries(gyo_audio_editor PRIVATE gyo_audio_editor_gui GYO::SDLAudio)
    include("${GYO_REPOSITORY_ROOT}/plugins/imgui_tool_window/ToolProductUnits.cmake")
    gyo_tool_product_units(gyo_audio_editor PLUGINS sdl_window sdl_audio sdl_gpu)
    list(APPEND _gyo_audio_editor_targets gyo_audio_editor_gui)
endif()
gyo_tool_install_target(TARGET gyo_audio_editor ROLE main)

foreach(_target IN LISTS _gyo_audio_editor_targets)
    if(MSVC)
        target_compile_options(${_target} PRIVATE /W4 /permissive- /utf-8)
        target_compile_definitions(${_target} PRIVATE NOMINMAX)
    else()
        target_compile_options(${_target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endforeach()
