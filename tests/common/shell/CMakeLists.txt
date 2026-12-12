# The shell Module's tests (docs/architecture/target/v2/shell.zh-Hant.md): the table, the checks of a call, the JSON
# Schema and the command line, on a context and an error type of the test's own (gyo_shell_tests). schema_cases.json
# holds one operation's schema and the arguments a call takes or refuses; check_schema_cases.py runs the same cases
# through a JSON Schema validator, where one is installed (not in CI).
add_executable(gyo_shell_tests ShellTests.cpp)
target_link_libraries(gyo_shell_tests PRIVATE GYO::Shell GYO::Json doctest::doctest)
target_compile_definitions(gyo_shell_tests PRIVATE
    GYO_SHELL_SCHEMA_CASES="${CMAKE_CURRENT_SOURCE_DIR}/schema_cases.json")
if(MSVC)
    target_compile_options(gyo_shell_tests PRIVATE /W4 /permissive- /utf-8)
    target_compile_definitions(gyo_shell_tests PRIVATE NOMINMAX)
else()
    target_compile_options(gyo_shell_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
add_test(NAME gyo_shell_tests COMMAND gyo_shell_tests)
set_tests_properties(gyo_shell_tests PROPERTIES LABELS "cpu" TIMEOUT 60
    FAIL_REGULAR_EXPRESSION "test cases: +0 [|]")

include("${GYO_REPOSITORY_ROOT}/tests/common/support/ExpectLinks.cmake")
# Design Invariant SH-6: the library links Base and json only.
function(gyo_expect_shell_links)
    gyo_expect_links(gyo_shell GYO::Base GYO::Json)
endfunction()
cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL gyo_expect_shell_links)
