# The mutation runner's own logic (run_mutations.py, find_replace.py) and the whole-rerun tool's (container_run.py),
# in Python, so it gives the same result on every platform:
#   mutation.runner  the text edit on LF, CRLF and mixed files, the split and check of "cases" filters, and which
#                    mutants a whole rerun selects, when its run counts and how a mutant left alive is classified
find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_test(NAME mutation.runner
    COMMAND "${Python3_EXECUTABLE}" -B -m unittest discover -s "${CMAKE_CURRENT_SOURCE_DIR}" -p "test_*.py" -v)
set_tests_properties(mutation.runner PROPERTIES LABELS "cpu" TIMEOUT 120)
