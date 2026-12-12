# The item editor: a record's fields, limits and rules, reading and writing an item file (RecordTests), and the database
# over a content root, its steps and its saving (DatabaseTests).
set(_gyo_item_editor_fixtures "${CMAKE_CURRENT_SOURCE_DIR}/fixtures")

add_executable(gyo_item_editor_tests DatabaseTests.cpp RecordTests.cpp TestMain.cpp)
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

# The editor against the game's reading of item.json: only with object_fps_pvp in the build (AGENTS.md 1.8: without the
# game, the editor and its other tests stand). The test links the game's logic library; the editor does not (1.7).
if("object_fps_pvp" IN_LIST GYO_ACTIVE_GAMES)
    gyo_get_game_target(object_fps_pvp logic _gyo_item_editor_game_logic)
    add_executable(gyo_item_editor_alignment_tests AlignmentTests.cpp TestMain.cpp)
    target_link_libraries(gyo_item_editor_alignment_tests PRIVATE
        gyo_item_editor_core ${_gyo_item_editor_game_logic} GYO::Json doctest::doctest)
    target_compile_definitions(gyo_item_editor_alignment_tests PRIVATE
        GYO_ITEM_EDITOR_FIXTURES="${_gyo_item_editor_fixtures}"
        GYO_ITEM_EDITOR_WORK="${CMAKE_CURRENT_BINARY_DIR}/alignment-work")
    if(MSVC)
        target_compile_options(gyo_item_editor_alignment_tests PRIVATE /W4 /permissive- /utf-8)
        target_compile_definitions(gyo_item_editor_alignment_tests PRIVATE NOMINMAX)
    else()
        target_compile_options(gyo_item_editor_alignment_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME gyo_item_editor.alignment COMMAND gyo_item_editor_alignment_tests)
    set_tests_properties(gyo_item_editor.alignment PROPERTIES LABELS "cpu" TIMEOUT 120)
endif()
