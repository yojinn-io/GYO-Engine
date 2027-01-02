# The editor of a game's content: one program whose workspaces (the maps' objects first) stand on one foundation. It
# links no game: what a game can place and check it learns from files the game's own program writes
# (docs/game-contract.zh-Hant.md). Dependencies go one way: app -> a workspace -> foundation -> the Engine; a workspace
# links the foundation and no other workspace.
add_library(gyo_editor_foundation STATIC
    foundation/src/Description.cpp
    foundation/src/Files.cpp
    foundation/src/GameProgram.cpp
    foundation/src/JsonRead.cpp
    foundation/src/Play.cpp
    foundation/src/Problems.cpp
    foundation/src/Project.cpp
    foundation/src/Saving.cpp
    foundation/src/Settings.cpp
    foundation/src/Values.cpp
    foundation/src/Watch.cpp
    foundation/src/Words.cpp
)
target_include_directories(gyo_editor_foundation
    PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/foundation/include"
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/foundation/src")
target_compile_features(gyo_editor_foundation PUBLIC cxx_std_20)
find_package(Threads REQUIRED)
target_link_libraries(gyo_editor_foundation
    PUBLIC GYO::Asset GYO::Base GYO::Json
    PRIVATE GYO::IO GYO::OS Threads::Threads
)
# The text people see, in both languages.
gyo_embed_text(gyo_editor_foundation FILE foundation/words.json NAMESPACE editor::detail
    FUNCTION FoundationWordsText HEADER WordsText.hpp)

# What a workspace's window stands on; without Dear ImGui it is only computed.
add_library(gyo_editor_foundation_gui STATIC foundation/gui/src/FlyView.cpp)
target_include_directories(gyo_editor_foundation_gui PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/foundation/gui/include")
target_link_libraries(gyo_editor_foundation_gui PUBLIC gyo_editor_foundation GYO::Camera GYO::Math GYO::Transform)
target_compile_features(gyo_editor_foundation_gui PUBLIC cxx_std_20)

# Registration in the catalogs is AssetBuilder's, the grid and its bake the voxel map editor's: neither may be in this
# build itself.
add_subdirectory(../asset_builder/registration asset_builder_registration)
add_subdirectory(../voxel_map_editor/terrain voxel_map_editor_terrain)

add_library(gyo_editor_level STATIC
    level/src/Level.cpp
    level/src/Links.cpp
    level/src/MapChange.cpp
    level/src/MapCommands.cpp
    level/src/MapShape.cpp
    level/src/NewMap.cpp
    level/src/Operations.cpp
    level/src/Picking.cpp
    level/src/Placing.cpp
    level/src/Routes.cpp
    level/src/Scene.cpp
    level/src/Spawns.cpp
    level/src/Terrain.cpp
    level/src/TerrainImport.cpp
)
target_include_directories(gyo_editor_level
    PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/level/include"
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/level/src")
target_link_libraries(gyo_editor_level
    PUBLIC gyo_editor_foundation gyo_asset_builder_registration GYO::Asset GYO::Json GYO::Math GYO::Shell GYO::VoxelMap
    PRIVATE gyo_voxel_map_terrain
)
gyo_embed_text(gyo_editor_level FILE level/words.json NAMESPACE editor::detail
    FUNCTION LevelWordsText HEADER LevelWordsText.hpp)

# The game's data other than its maps: weapons, items, loot tables, merchants, by the kinds its description says.
add_library(gyo_editor_data STATIC data/src/Batch.cpp data/src/Chances.cpp data/src/DataFile.cpp data/src/Documents.cpp
    data/src/Operations.cpp data/src/Records.cpp data/src/SaveAll.cpp)
target_include_directories(gyo_editor_data
    PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/data/include"
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/data/src")
target_link_libraries(gyo_editor_data PUBLIC gyo_editor_foundation gyo_asset_builder_registration GYO::Asset GYO::Json GYO::Shell)
gyo_embed_text(gyo_editor_data FILE data/words.json NAMESPACE editor::detail
    FUNCTION DataWordsText HEADER DataWordsText.hpp)

# The raw material: sounds, models and their pictures, by the kinds its description says.
add_library(gyo_editor_assets STATIC assets/src/Assets.cpp assets/src/Checks.cpp assets/src/Credits.cpp assets/src/Motion.cpp assets/src/Operations.cpp assets/src/Shown.cpp assets/src/Soundings.cpp)
target_include_directories(gyo_editor_assets
    PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/assets/include"
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/assets/src")
# A WAV becomes a clip as the audio editor makes one: that tool may not be in this build itself.
add_subdirectory(../audio_editor/conversion audio_editor_conversion)
target_link_libraries(gyo_editor_assets PUBLIC gyo_editor_foundation GYO::Asset GYO::Audio GYO::Image GYO::Math GYO::Model GYO::Shell
    PRIVATE gyo_asset_builder_registration gyo_audio_editor_conversion GYO::Json GYO::OS)
gyo_embed_text(gyo_editor_assets FILE assets/words.json NAMESPACE editor::detail
    FUNCTION AssetWordsText HEADER AssetWordsText.hpp)

add_executable(gyo_editor app/Main.cpp)
target_link_libraries(gyo_editor PRIVATE gyo_editor_assets gyo_editor_data gyo_editor_level GYO::OS)
set(_gyo_editor_targets gyo_editor_foundation gyo_editor_foundation_gui gyo_editor_level gyo_editor_data gyo_editor_assets gyo_editor)
if(GYO_TOOL_VARIANT STREQUAL "gui")
    # The window: Dear ImGui in imgui_tool_window's Product, the map a 3D camera's picture of Mesh3ds. The libraries have
    # no backend; the executable carries sdl_window and sdl_gpu, the window's test none (tests/editor).
    target_sources(gyo_editor_foundation_gui PRIVATE foundation/gui/src/CameraPicture.cpp foundation/gui/src/EyeHand.cpp
        foundation/gui/src/Fields.cpp foundation/gui/src/Handles.cpp foundation/gui/src/Icons.cpp foundation/gui/src/Look.cpp
        foundation/gui/src/Shapes.cpp)
    gyo_embed_text(gyo_editor_foundation_gui FILE foundation/icons/bootstrap-icons.ttf NAMESPACE editor::detail
        FUNCTION IconsFont HEADER IconsFont.hpp)
    gyo_third_party_license(gyo_editor_foundation_gui NAME "Bootstrap Icons (font)" FILES foundation/icons/bootstrap-icons-LICENSE.txt)
    target_include_directories(gyo_editor_foundation_gui PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/foundation/gui/src")
    target_link_libraries(gyo_editor_foundation_gui PUBLIC GYO::Image GYO::Imgui GYO::Json GYO::Kernel GYO::Model GYO::Render)

    add_library(gyo_editor_level_gui STATIC
        level/gui/src/Hand.cpp
        level/gui/src/LevelWindow.cpp
        level/gui/src/Lines.cpp
        level/gui/src/LinkPanels.cpp
        level/gui/src/MapFile.cpp
        level/gui/src/MapView.cpp
        level/gui/src/Models.cpp
        level/gui/src/Mouse.cpp
        level/gui/src/NewMapPanel.cpp
        level/gui/src/Picture.cpp
        level/gui/src/Route.cpp
        level/gui/src/RoutePanel.cpp
        level/gui/src/TerrainPanel.cpp
        level/gui/src/Wires.cpp)
    target_include_directories(gyo_editor_level_gui
        PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/level/gui/include"
        PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/level/gui/src")
    target_link_libraries(gyo_editor_level_gui
        PUBLIC gyo_editor_level gyo_editor_foundation_gui GYO::Image GYO::Kernel GYO::Model GYO::Orchestration GYO::Render)

    # What plays a sound at the author's click.
    add_subdirectory(../audio_preview audio_preview)
    add_library(gyo_editor_data_gui STATIC data/gui/src/DataWindow.cpp data/gui/src/RecordTable.cpp)
    target_include_directories(gyo_editor_data_gui PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/data/gui/include")
    target_link_libraries(gyo_editor_data_gui PUBLIC gyo_editor_data gyo_editor_foundation_gui)

    # What an asset looks and sounds like, alone and beside another in its place. A clip and its sounds play as in the
    # model viewer: that tool may not be in this build itself.
    add_subdirectory(../model_viewer/playback model_viewer_playback)
    add_library(gyo_editor_assets_gui STATIC assets/gui/src/AssetsWindow.cpp assets/gui/src/Pictures.cpp assets/gui/src/Preview.cpp assets/gui/src/Stage.cpp assets/gui/src/Timeline.cpp)
    target_include_directories(gyo_editor_assets_gui PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/assets/gui/include")
    target_link_libraries(gyo_editor_assets_gui
        PUBLIC gyo_audio_preview gyo_model_viewer_playback gyo_editor_assets gyo_editor_foundation_gui GYO::Audio GYO::Kernel GYO::Orchestration GYO::Render GYO::Transform
        PRIVATE GYO::Camera GYO::Time)

    add_library(gyo_editor_window STATIC app/gui/DataMapFile.cpp app/gui/EditorWindow.cpp)
    target_include_directories(gyo_editor_window PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/app/gui")
    target_link_libraries(gyo_editor_window PUBLIC gyo_editor_assets_gui gyo_editor_data_gui gyo_editor_level_gui gyo_audio_preview_port GYO::ImguiToolWindow GYO::Window)

    target_sources(gyo_editor PRIVATE app/gui/RunEditor.cpp)
    target_compile_definitions(gyo_editor PRIVATE GYO_EDITOR_GUI=1)
    target_link_libraries(gyo_editor PRIVATE gyo_editor_window GYO::SDLAudio)
    include("${GYO_REPOSITORY_ROOT}/plugins/imgui_tool_window/ToolProductUnits.cmake")
    gyo_tool_product_units(gyo_editor MODULES mesh_render PLUGINS sdl_window sdl_audio sdl_gpu)
    list(APPEND _gyo_editor_targets gyo_editor_level_gui gyo_editor_data_gui gyo_editor_assets_gui gyo_editor_window)
endif()
gyo_tool_install_target(TARGET gyo_editor ROLE main)

foreach(_target IN LISTS _gyo_editor_targets)
    if(MSVC)
        target_compile_options(${_target} PRIVATE /W4 /permissive- /utf-8)
        target_compile_definitions(${_target} PRIVATE NOMINMAX)
    else()
        target_compile_options(${_target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endforeach()
