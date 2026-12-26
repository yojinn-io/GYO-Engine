# The editor (tools/editor). The foundation: the contract with a game (contract/, whose examples the game's tests read
# too), a value's checks and a new thing's values, and opening a project. No game is linked.
add_executable(gyo_editor_tests DescriptionTests.cpp ProjectTests.cpp TestMain.cpp)
target_link_libraries(gyo_editor_tests PRIVATE gyo_editor_foundation GYO::Json doctest::doctest)
target_compile_definitions(gyo_editor_tests PRIVATE
    GYO_EDITOR_CONTRACT="${CMAKE_CURRENT_SOURCE_DIR}/contract"
    GYO_EDITOR_WORK="${CMAKE_CURRENT_BINARY_DIR}/work")
# The description the game's program wrote, when there is one: without the game the editor and its other tests stand
# (AGENTS.md 1.8).
set(_gyo_editor_description "${GYO_REPOSITORY_ROOT}/games/object_fps_pvp/editor/description.json")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_gyo_editor_description}")
if(EXISTS "${_gyo_editor_description}")
    target_compile_definitions(gyo_editor_tests PRIVATE GYO_EDITOR_GAME_DESCRIPTION="${_gyo_editor_description}")
else()
    message(STATUS "gyo_editor_tests: no ${_gyo_editor_description}; the case that reads it is left out")
endif()
if(MSVC)
    target_compile_options(gyo_editor_tests PRIVATE /W4 /permissive- /utf-8)
    target_compile_definitions(gyo_editor_tests PRIVATE NOMINMAX)
else()
    target_compile_options(gyo_editor_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
add_test(NAME gyo_editor_tests COMMAND gyo_editor_tests)
set_tests_properties(gyo_editor_tests PROPERTIES LABELS "cpu" TIMEOUT 120)
