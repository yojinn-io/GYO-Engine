find_package(Python3 REQUIRED COMPONENTS Interpreter)
# One CTest per test module, so ctest runs them in parallel and one module's time does not count against the
# others' limit. Each runs exactly what discover ran for that file, from the same working directory.
file(GLOB GYO_CI_TEST_MODULES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/test_*.py")
foreach(module_path IN LISTS GYO_CI_TEST_MODULES)
    get_filename_component(module "${module_path}" NAME_WE)
    string(REGEX REPLACE "^test_" "" short "${module}")
    add_test(NAME build.ci.${short}
             COMMAND "${Python3_EXECUTABLE}" -m unittest discover -s "${CMAKE_CURRENT_SOURCE_DIR}" -p "${module}.py" -v)
    set_tests_properties(build.ci.${short} PROPERTIES LABELS "cpu;build" TIMEOUT 180)
endforeach()
