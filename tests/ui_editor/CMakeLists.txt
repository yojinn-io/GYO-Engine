# The UI editor: its document gyo.ui_source and a game's gyo.ui opened as an import (DocumentTests), the paths the
# document names (ReferenceTests), the element kinds and their defaults against the ui Module's codec (ElementKindTests),
# editing with undo, the element operations and the clipboard (EditingTests), the canvas gizmo's rule (GizmoTests), the
# operations (OperationsTests) and the command line (CliTests.cmake). Nothing here reads a catalog; the game's UI the
# import is tried on is a copy (fixtures/README.md).
set(_gyo_ui_editor_fixtures "${CMAKE_CURRENT_SOURCE_DIR}/fixtures")

add_executable(gyo_ui_editor_tests
    DocumentTests.cpp EditingTests.cpp ElementKindTests.cpp GizmoTests.cpp OperationsTests.cpp ReferenceTests.cpp
    TestMain.cpp)
target_link_libraries(gyo_ui_editor_tests PRIVATE gyo_ui_editor_core GYO::Ui GYO::Json doctest::doctest)
target_compile_definitions(gyo_ui_editor_tests PRIVATE
    GYO_UI_EDITOR_FIXTURES="${_gyo_ui_editor_fixtures}"
    GYO_UI_EDITOR_FONT="${GYO_REPOSITORY_ROOT}/tests/common/text/fonts/BIZUDPGothic-Subset.ttf"
    GYO_UI_EDITOR_WORK="${CMAKE_CURRENT_BINARY_DIR}/work")
if(MSVC)
    target_compile_options(gyo_ui_editor_tests PRIVATE /W4 /permissive- /utf-8)
    target_compile_definitions(gyo_ui_editor_tests PRIVATE NOMINMAX)
else()
    target_compile_options(gyo_ui_editor_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
add_test(NAME gyo_ui_editor_tests COMMAND gyo_ui_editor_tests)
set_tests_properties(gyo_ui_editor_tests PROPERTIES LABELS "cpu" TIMEOUT 120)

add_test(NAME gyo_ui_editor.cli
    COMMAND ${CMAKE_COMMAND} "-DEDITOR=$<TARGET_FILE:gyo_ui_editor>"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/cli-work" "-DFIXTURES=${_gyo_ui_editor_fixtures}"
        "-DGUI=$<STREQUAL:${GYO_TOOL_VARIANT},gui>"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/CliTests.cmake")
set_tests_properties(gyo_ui_editor.cli PROPERTIES LABELS "cpu" TIMEOUT 120)

if(GYO_TOOL_VARIANT STREQUAL "gui")
    # The window without a backend: the editor's Product with world_imgui, world_picking, world_ui, imgui_render and
    # ui_render and no sdl_* unit. The preview's picture is a PNG of the boot logo's tests, its font the text tests'.
    add_executable(gyo_ui_editor_gui_tests GuiTests.cpp TestMain.cpp)
    target_link_libraries(gyo_ui_editor_gui_tests PRIVATE
        gyo_ui_editor_gui GYO::ImguiToolWindow GYO::Camera GYO::Window GYO::Render GYO::RenderWorld GYO::WorldImgui
        GYO::ImguiRender GYO::Input GYO::Picking GYO::Time gyo_test_support doctest::doctest)
    include("${GYO_REPOSITORY_ROOT}/plugins/imgui_tool_window/ToolProductUnits.cmake")
    gyo_tool_product_units(gyo_ui_editor_gui_tests MODULES world_picking world_ui ui_render)
    # The window's state, as the window's operations change it (src/gui/EditorAccess.hpp).
    target_include_directories(gyo_ui_editor_gui_tests PRIVATE "${GYO_REPOSITORY_ROOT}/tools/ui_editor/src")
    target_compile_definitions(gyo_ui_editor_gui_tests PRIVATE
        GYO_UI_EDITOR_FIXTURES="${_gyo_ui_editor_fixtures}"
        GYO_UI_EDITOR_FONT="${GYO_REPOSITORY_ROOT}/tests/common/text/fonts/BIZUDPGothic-Subset.ttf"
        GYO_UI_EDITOR_PNG="${GYO_REPOSITORY_ROOT}/tests/common/boot_logo/content/wide_40x4.png"
        GYO_UI_EDITOR_NOT_PNG="${GYO_REPOSITORY_ROOT}/tests/common/boot_logo/content/not_a_png.png"
        GYO_UI_EDITOR_WORK="${CMAKE_CURRENT_BINARY_DIR}/gui-work")
    if(MSVC)
        target_compile_options(gyo_ui_editor_gui_tests PRIVATE /W4 /permissive- /utf-8)
        target_compile_definitions(gyo_ui_editor_gui_tests PRIVATE NOMINMAX)
    else()
        target_compile_options(gyo_ui_editor_gui_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME gyo_ui_editor.gui COMMAND gyo_ui_editor_gui_tests)
    set_tests_properties(gyo_ui_editor.gui PROPERTIES LABELS "cpu" TIMEOUT 120
                         FAIL_REGULAR_EXPRESSION "test cases: +0 [|]")
endif()
