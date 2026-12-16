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
        -P "${CMAKE_CURRENT_SOURCE_DIR}/CliTests.cmake")
set_tests_properties(gyo_ui_editor.cli PROPERTIES LABELS "cpu" TIMEOUT 120)
