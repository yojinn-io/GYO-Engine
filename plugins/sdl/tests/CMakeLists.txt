# Tests of the sdl Plugin (docs/architecture/target/v2/sdl.zh-Hant.md). A
# Plugin's tests live in its directory, so they come and go with its row
# (Design Invariant SDL-2). Only tests/adapters/sdl/ includes SDL3/ (SDL-1).
# Every test executable that starts SDL links this: a failed SDL assertion ends the run, no dialog
# (support/UnattendedAssertions.hpp). An OBJECT library, so its handler's installer is always linked in. Its
# interface header has no SDL type and sits outside adapters/sdl/, its SDL implementation inside (SDL-1).
add_library(gyo_sdl_unattended_assertions OBJECT adapters/sdl/UnattendedAssertions.cpp)
target_include_directories(gyo_sdl_unattended_assertions PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/support)
target_link_libraries(gyo_sdl_unattended_assertions PRIVATE SDL3::SDL3-static)
target_compile_features(gyo_sdl_unattended_assertions PRIVATE cxx_std_20)
add_executable(gyo_sdl_tests TestMain.cpp ClockPairTests.cpp adapters/sdl/SDLBuildTests.cpp adapters/sdl/LogTests.cpp)
target_link_libraries(gyo_sdl_tests PRIVATE GYO::SDL GYO::SDLLog GYO::Base SDL3::SDL3-static gyo_sdl_unattended_assertions doctest::doctest)
if(MSVC)
    target_compile_options(gyo_sdl_tests PRIVATE /W4 /permissive-)
else()
    target_compile_options(gyo_sdl_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
add_test(NAME sdl.build COMMAND gyo_sdl_tests "--test-case=build:*")
set_tests_properties(sdl.build PROPERTIES LABELS "cpu" TIMEOUT 60
    FAIL_REGULAR_EXPRESSION "test cases: +0 [|]")
add_test(NAME sdl.clock COMMAND gyo_sdl_tests "--test-case=clock:*")
set_tests_properties(sdl.clock PROPERTIES LABELS "cpu" TIMEOUT 60
    FAIL_REGULAR_EXPRESSION "test cases: +0 [|]")
# SDL's log written through Base::Log. The assertion's case runs with SDL's own handler, in a process of its own.
add_test(NAME sdl.log COMMAND gyo_sdl_tests "--test-case=log:*")
add_test(NAME sdl.log_assertion COMMAND gyo_sdl_tests --no-skip "--test-case=log_assertion:*")
set_tests_properties(sdl.log sdl.log_assertion PROPERTIES LABELS "cpu" TIMEOUT 60
    FAIL_REGULAR_EXPRESSION "test cases: +0 [|]")
# The judge of the Windows GPU tests reads the lines in this form too.
find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_test(NAME sdl.log_judge
    COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/d3d12_judge_check.py" "$<TARGET_FILE:gyo_sdl_tests>"
            "${GYO_REPOSITORY_ROOT}/build/ci/windows/d3d12_messages.py")
set_tests_properties(sdl.log_judge PROPERTIES LABELS "cpu" TIMEOUT 60)
# A forced SDL assertion ends the process through the unattended handler, with no dialog (the case is skipped in
# other runs; it sets SDL's hint to abort too, so a missing handler also ends without a dialog, and fails on the text).
add_test(NAME sdl.unattended_assertion
    COMMAND ${CMAKE_COMMAND} "-DEXE=$<TARGET_FILE:gyo_sdl_tests>" -P "${CMAKE_CURRENT_SOURCE_DIR}/ExpectUnattendedAbort.cmake")
set_tests_properties(sdl.unattended_assertion PROPERTIES LABELS "cpu" TIMEOUT 60)

# Only the sdl* Plugins link SDL, PRIVATE, and GYO::SDL not at all (SDL-1): checked once the whole project is
# configured, so a link added later from another directory is seen too. sdl.link_check runs the check on synthetic
# projects (configure only).
include("${CMAKE_CURRENT_SOURCE_DIR}/SDLLinkCheck.cmake")
cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL gyo_expect_sdl_links)
add_test(NAME sdl.link_check
    COMMAND "${CMAKE_COMMAND}"
        "-DGENERATOR=${CMAKE_GENERATOR}"
        "-DMAKE_PROGRAM=${CMAKE_MAKE_PROGRAM}"
        "-DPLATFORM=${CMAKE_GENERATOR_PLATFORM}"
        "-DCXX_COMPILER=${CMAKE_CXX_COMPILER}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/SDLLinkCheckTests.cmake")
# Thirteen configures of a small project: room for the Visual Studio generator and MSVC's detection.
set_tests_properties(sdl.link_check PROPERTIES LABELS "cpu;build" TIMEOUT 300)
