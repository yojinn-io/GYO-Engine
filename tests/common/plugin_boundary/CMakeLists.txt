# The boundaries between engine/, the Plugins and SDL (Design Invariant SDL-1 and section 1 of
# docs/architecture/target/v2/sdl.zh-Hant.md; v8-arch-gyo2-sdl-boundary-scans). They read the sources and the target
# graph, own no unit, and must hold with every Plugin removed, so they sit in tests/common. Their mutants are the
# sdlb-* of docs/architecture/target/v2/scripts/sdl_mutations.json. -B: no bytecode is written into the source tree.
find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_test(NAME plugin_boundary.guard
    COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/plugin_boundary_guard.py"
        --root "${GYO_REPOSITORY_ROOT}")
add_test(NAME plugin_boundary.guard_selftest
    COMMAND "${Python3_EXECUTABLE}" -B -m unittest discover -s "${CMAKE_CURRENT_SOURCE_DIR}"
        -p "test_plugin_boundary_guard.py" -v)
set_tests_properties(plugin_boundary.guard plugin_boundary.guard_selftest PROPERTIES LABELS "cpu" TIMEOUT 60)

# Only the sdl* Plugins link SDL, PRIVATE: checked once the whole project is configured, so a link added later from
# another directory is seen too (the check is a module so cmake.SDLLinkCheck can run it on synthetic projects).
include("${CMAKE_CURRENT_SOURCE_DIR}/SDLLinkCheck.cmake")
cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL gyo_expect_sdl_links)
