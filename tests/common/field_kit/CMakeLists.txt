find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_test(NAME build.field_kit COMMAND "${Python3_EXECUTABLE}" -B -m unittest discover -s "${CMAKE_CURRENT_SOURCE_DIR}" -v)
set_tests_properties(build.field_kit PROPERTIES LABELS "cpu;build" TIMEOUT 300)
