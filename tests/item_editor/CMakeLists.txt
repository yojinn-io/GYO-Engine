# The item editor: its document gyo.item_db, the values its records take and its text (DocumentTests), and the database
# being edited, its steps, the files it names and its saving (DatabaseTests). Nothing here reads a game's files.
set(_gyo_item_editor_fixtures "${CMAKE_CURRENT_SOURCE_DIR}/fixtures")

add_executable(gyo_item_editor_tests DatabaseTests.cpp DocumentTests.cpp TestMain.cpp)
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
