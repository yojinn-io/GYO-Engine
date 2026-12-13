# The item editor: a window (the gui variant, the default) and a command line in one executable; the cli variant has the
# command line only. The editor of an item database, its own document gyo.item_db (the records of what each item is, its
# text, look and numbers). It reads and writes nothing a game reads and no catalog: turning the document into a game's
# data is AssetBuilder's. The core is headless: the document's format, its records edited a step at a time with undo,
# the paths it names, saving. Files and their paths go through engine/io and engine/os (a weapon is written relative to
# the document's folder; whether it is content is AssetBuilder's), JSON through the json Module.
add_library(gyo_item_editor_core STATIC
    src/FileAccess.cpp
    src/ItemDatabase.cpp
    src/ItemDocument.cpp
    src/ItemRecord.cpp
    src/Operations.cpp
    src/References.cpp
)
target_include_directories(gyo_item_editor_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_features(gyo_item_editor_core PUBLIC cxx_std_20)
target_link_libraries(gyo_item_editor_core
    PUBLIC GYO::Base GYO::Json GYO::IO GYO::Shell
    PRIVATE GYO::OS
)

set(_gyo_item_editor_targets gyo_item_editor_core gyo_item_editor)
add_executable(gyo_item_editor src/Main.cpp)
target_compile_features(gyo_item_editor PRIVATE cxx_std_20)
# The UTF-8 command line and console come from the OS layer.
target_link_libraries(gyo_item_editor PRIVATE gyo_item_editor_core GYO::OS)
if(GYO_TOOL_VARIANT STREQUAL "gui")
    # The window (plugins/imgui's README): the editor's System on world_imgui in imgui_tool_window's Product, imgui_render in
    # the render World. The library has no backend; the executable carries sdl_window and sdl_gpu, the GUI test none
    # (tests/item_editor).
    add_library(gyo_item_editor_gui STATIC src/gui/EditorWindow.cpp)
    # src/gui/EditorAccess.hpp, which the GUI test includes too.
    target_include_directories(gyo_item_editor_gui PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
    target_link_libraries(gyo_item_editor_gui
        PUBLIC gyo_item_editor_core GYO::Orchestration
        PRIVATE GYO::ImguiToolWindow GYO::Imgui GYO::Kernel GYO::Window)
    target_sources(gyo_item_editor PRIVATE src/gui/RunEditor.cpp)
    target_compile_definitions(gyo_item_editor PRIVATE GYO_ITEM_EDITOR_GUI=1)
    target_link_libraries(gyo_item_editor PRIVATE gyo_item_editor_gui)
    include("${GYO_REPOSITORY_ROOT}/plugins/imgui_tool_window/ToolProductUnits.cmake")
    gyo_tool_product_units(gyo_item_editor PLUGINS sdl_window sdl_gpu)
    list(APPEND _gyo_item_editor_targets gyo_item_editor_gui)
endif()
gyo_tool_install_target(TARGET gyo_item_editor ROLE main)

foreach(_target IN LISTS _gyo_item_editor_targets)
    if(MSVC)
        target_compile_options(${_target} PRIVATE /W4 /permissive- /utf-8)
        target_compile_definitions(${_target} PRIVATE NOMINMAX)
    else()
        target_compile_options(${_target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endforeach()
