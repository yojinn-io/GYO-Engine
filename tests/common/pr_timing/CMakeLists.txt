find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_test(NAME tools.pr_timing
         COMMAND "${Python3_EXECUTABLE}" -m unittest discover -s "${CMAKE_CURRENT_SOURCE_DIR}" -p "test_*.py" -v)
set_tests_properties(tools.pr_timing PROPERTIES LABELS "cpu;build" TIMEOUT 60)
