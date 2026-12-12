# The item editor: its document gyo.item_db, the values its records take and its text (DocumentTests), and the database
# being edited, its steps, the files it names and its saving (DatabaseTests), the operations (OperationsTests) and the
# command line (CliTests.cmake), and in the gui variant the window without a backend (GuiTests). Nothing here reads a
# game's files.
set(_gyo_item_editor_fixtures "${CMAKE_CURRENT_SOURCE_DIR}/fixtures")

add_executable(gyo_item_editor_tests DatabaseTests.cpp DocumentTests.cpp OperationsTests.cpp ReferenceTests.cpp TestMain.cpp)
target_link_libraries(gyo_item_editor_tests PRIVATE gyo_item_editor_core GYO::Json doctest::doctest)
target_compile_definitions(gyo_item_editor_tests PRIVATE
    GYO_ITEM_EDITOR_FIXTURES="${_gyo_item_editor_fixtures}"
    GYO_ITEM_EDITOR_WORK="${CMAKE_CURRENT_BINARY_DIR}/work")
if(MSVC)
    target_compile_options(gyo_item_editor_tests PRIVATE /W4 /permissive- /utf-8)
    target_compile_definitions(gyo_item_editor_tests PRIVATE NOMINMAX)
else()
    target_compile_options(gyo_item_editor_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
add_test(NAME gyo_item_editor_tests COMMAND gyo_item_editor_tests)
set_tests_properties(gyo_item_editor_tests PROPERTIES LABELS "cpu" TIMEOUT 120)

add_test(NAME gyo_item_editor.cli
    COMMAND ${CMAKE_COMMAND} "-DEDITOR=$<TARGET_FILE:gyo_item_editor>"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/cli-work" "-DFIXTURES=${_gyo_item_editor_fixtures}"
        "-DGUI=$<STREQUAL:${GYO_TOOL_VARIANT},gui>"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/CliTests.cmake")
set_tests_properties(gyo_item_editor.cli PROPERTIES LABELS "cpu" TIMEOUT 120)

if(GYO_TOOL_VARIANT STREQUAL "gui")
    # The window without a backend: the editor's Product with world_imgui and imgui_render and no sdl_* unit.
    add_executable(gyo_item_editor_gui_tests GuiTests.cpp TestMain.cpp)
    target_link_libraries(gyo_item_editor_gui_tests PRIVATE
        gyo_item_editor_gui GYO::ImguiToolWindow GYO::Camera GYO::Window GYO::Render GYO::RenderWorld GYO::WorldImgui GYO::ImguiRender
        gyo_test_support doctest::doctest)
    include("${GYO_REPOSITORY_ROOT}/plugins/imgui_tool_window/ToolProductUnits.cmake")
    gyo_tool_product_units(gyo_item_editor_gui_tests)
    # The window's state, as the window's operations change it (src/gui/EditorAccess.hpp).
    target_include_directories(gyo_item_editor_gui_tests PRIVATE "${GYO_REPOSITORY_ROOT}/tools/item_editor/src")
    target_compile_definitions(gyo_item_editor_gui_tests PRIVATE
        GYO_ITEM_EDITOR_FIXTURES="${_gyo_item_editor_fixtures}"
        GYO_ITEM_EDITOR_WORK="${CMAKE_CURRENT_BINARY_DIR}/gui-work")
    if(MSVC)
        target_compile_options(gyo_item_editor_gui_tests PRIVATE /W4 /permissive- /utf-8)
        target_compile_definitions(gyo_item_editor_gui_tests PRIVATE NOMINMAX)
    else()
        target_compile_options(gyo_item_editor_gui_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME gyo_item_editor.gui COMMAND gyo_item_editor_gui_tests)
    set_tests_properties(gyo_item_editor.gui PROPERTIES LABELS "cpu" TIMEOUT 120
                         FAIL_REGULAR_EXPRESSION "test cases: +0 [|]")
endif()
