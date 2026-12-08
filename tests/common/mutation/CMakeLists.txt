# The mutation runner's own logic (run_mutations.py, find_replace.py), in Python, so it gives the same result on
# every platform:
#   mutation.runner  the text edit on LF, CRLF and mixed files, and the split and check of "cases" filters
find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_test(NAME mutation.runner
    COMMAND "${Python3_EXECUTABLE}" -B -m unittest discover -s "${CMAKE_CURRENT_SOURCE_DIR}" -p "test_*.py" -v)
set_tests_properties(mutation.runner PROPERTIES LABELS "cpu" TIMEOUT 120)
