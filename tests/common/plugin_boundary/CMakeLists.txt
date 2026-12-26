# The include boundaries between engine/, the Plugins and SDL (Design Invariant SDL-1 and section 1 of
# docs/architecture/target/v2/sdl.zh-Hant.md; v8-arch-gyo2-sdl-boundary-scans). The guard reads the sources, owns no
# unit and must hold with every Plugin removed, so it sits in tests/common; the SDL link check, which names the sdl
# Plugins and has nothing to check without them, comes and goes with them (plugins/sdl/tests/SDLLinkCheck.cmake).
# Their mutants are the sdlb-* of docs/architecture/target/v2/scripts/sdl_mutations.json. -B: no bytecode is written
# into the source tree.
find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_test(NAME plugin_boundary.guard
    COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/plugin_boundary_guard.py"
        --root "${GYO_REPOSITORY_ROOT}")
add_test(NAME plugin_boundary.guard_selftest
    COMMAND "${Python3_EXECUTABLE}" -B -m unittest discover -s "${CMAKE_CURRENT_SOURCE_DIR}"
        -p "test_plugin_boundary_guard.py" -v)
set_tests_properties(plugin_boundary.guard plugin_boundary.guard_selftest PROPERTIES LABELS "cpu" TIMEOUT 60)
