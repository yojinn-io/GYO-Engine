# The UI editor: the screens of a game, each a gyo.ui document (canvases and their elements), edited in the editor's
# own document gyo.ui_source: the gyo.ui document with the font and image files it uses named by path, relative to
# the document. It reads no catalog and writes nothing a game reads: turning the document into the game's gyo.ui is
# AssetBuilder's. A game's gyo.ui is opened as an import (its asset ids kept and marked, to be chosen as files). The
# document is the ui Module's UiDocument, read, checked and written by its codec (GYO::Ui); the editor's own text
# around it goes through the json Module, files and their paths through engine/io and engine/os.
add_library(gyo_ui_editor_core STATIC
    src/Commands.cpp
    src/DocumentHistory.cpp
    src/Editor.cpp
    src/ElementKinds.cpp
    src/ElementTree.cpp
    src/FileAccess.cpp
    src/Fragments.cpp
    src/GizmoMath.cpp
    src/Operations.cpp
    src/References.cpp
    src/UiSource.cpp
)
target_include_directories(gyo_ui_editor_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_features(gyo_ui_editor_core PUBLIC cxx_std_20)
target_link_libraries(gyo_ui_editor_core
    PUBLIC GYO::Base GYO::Math GYO::Ui GYO::IO GYO::Shell
    PRIVATE GYO::Json GYO::OS
)

set(_gyo_ui_editor_targets gyo_ui_editor_core gyo_ui_editor)
add_executable(gyo_ui_editor src/Main.cpp)
target_compile_features(gyo_ui_editor PRIVATE cxx_std_20)
# The UTF-8 command line and console come from the OS layer.
target_link_libraries(gyo_ui_editor PRIVATE gyo_ui_editor_core GYO::OS)
if(GYO_TOOL_VARIANT STREQUAL "gui")
    # The window comes here (the gui library on world_imgui in imgui_tool_window's Product, the preview drawn by
    # world_ui and ui_render into a render target), as model_viewer's and item_editor's do. Until it is written the gui
    # variant is the command line alone, and neither variant is packageable (project.json).
endif()
gyo_tool_install_target(TARGET gyo_ui_editor ROLE main)

foreach(_target IN LISTS _gyo_ui_editor_targets)
    if(MSVC)
        target_compile_options(${_target} PRIVATE /W4 /permissive- /utf-8)
        target_compile_definitions(${_target} PRIVATE NOMINMAX)
    else()
        target_compile_options(${_target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endforeach()
