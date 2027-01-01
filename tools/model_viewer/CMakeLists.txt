# The model viewer: a window (the gui variant, the default) and a command line in one executable; the cli variant has
# the command line only. It shows a model's clips, edits the events of a clip and the sounds those events play, and
# saves them in its own document (gyo.model_events), which names the model and sound files by path. It reads no
# catalog and writes nothing a game reads: turning the document into the game's data is AssetBuilder's. Models load
# through the model Module's FBX loader (GYO::Model), sounds through the audio Module's WAV loader (GYO::Audio).
add_subdirectory(playback)
add_library(gyo_model_viewer_core STATIC
    src/Commands.cpp
    src/DocumentSounds.cpp
    src/EventHistory.cpp
    src/FileAccess.cpp
    src/Files.cpp
    src/ModelEvents.cpp
    src/Models.cpp
    src/Operations.cpp
    src/References.cpp
    src/Viewer.cpp
)
target_include_directories(gyo_model_viewer_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_features(gyo_model_viewer_core PUBLIC cxx_std_20)
target_link_libraries(gyo_model_viewer_core
    PUBLIC gyo_model_viewer_playback GYO::IO GYO::Shell
    PRIVATE GYO::Asset GYO::Json GYO::OS
)

set(_gyo_model_viewer_targets gyo_model_viewer_playback gyo_model_viewer_core gyo_model_viewer)
add_executable(gyo_model_viewer src/Main.cpp)
target_compile_features(gyo_model_viewer PRIVATE cxx_std_20)
# The UTF-8 command line and console come from the OS layer.
target_link_libraries(gyo_model_viewer PRIVATE gyo_model_viewer_core GYO::OS)
if(GYO_TOOL_VARIANT STREQUAL "gui")
    # The window (plugins/imgui's README): the viewer's Systems on world_imgui in imgui_tool_window's Product, the model
    # drawn by mesh_render into a render target, imgui_render in the render World. The library has no backend; the
    # executable carries sdl_window, sdl_gpu and sdl_audio, the GUI test none (tests/model_viewer).
    add_library(gyo_model_viewer_gui STATIC src/gui/OrbitView.cpp src/gui/ViewerWindow.cpp)
    target_include_directories(gyo_model_viewer_gui PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
    target_link_libraries(gyo_model_viewer_gui
        PUBLIC gyo_model_viewer_core GYO::Orchestration
        PRIVATE GYO::ImguiToolWindow GYO::Imgui GYO::Kernel GYO::Camera GYO::Render GYO::Transform GYO::Json GYO::Window)
    target_sources(gyo_model_viewer PRIVATE src/gui/RunViewer.cpp)
    target_compile_definitions(gyo_model_viewer PRIVATE GYO_MODEL_VIEWER_GUI=1)
    target_link_libraries(gyo_model_viewer PRIVATE gyo_model_viewer_gui GYO::SDLAudio)
    include("${GYO_REPOSITORY_ROOT}/plugins/imgui_tool_window/ToolProductUnits.cmake")
    gyo_tool_product_units(gyo_model_viewer MODULES mesh_render PLUGINS sdl_window sdl_audio sdl_gpu)
    list(APPEND _gyo_model_viewer_targets gyo_model_viewer_gui)
endif()
gyo_tool_install_target(TARGET gyo_model_viewer ROLE main)

foreach(_target IN LISTS _gyo_model_viewer_targets)
    if(MSVC)
        target_compile_options(${_target} PRIVATE /W4 /permissive- /utf-8)
        target_compile_definitions(${_target} PRIVATE NOMINMAX)
    else()
        target_compile_options(${_target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endforeach()
