# The mutation runner's own logic (run_mutations.py, find_replace.py), the whole-rerun tool's (container_run.py) and
# the selection's (selection.py, catalogs.py, ledger.py), in Python, so it gives the same result on every platform:
#   mutation.<module>  the text edit on LF, CRLF and mixed files, the split and check of "cases" filters, which mutants
#                      a whole rerun or a change selects, when a run counts and how a mutant left alive is classified
# One CTest per test module (as tests/common/ci does), so ctest runs them in parallel and one module's time does not
# count against the others' limit: the modules that build git repositories start many git processes, which is slow on
# Windows. Each runs exactly what discover ran for that file, from the same working directory.
find_package(Python3 REQUIRED COMPONENTS Interpreter)
file(GLOB GYO_MUTATION_TEST_MODULES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/test_*.py")
foreach(module_path IN LISTS GYO_MUTATION_TEST_MODULES)
    get_filename_component(module "${module_path}" NAME_WE)
    string(REGEX REPLACE "^test_" "" short "${module}")
    add_test(NAME mutation.${short}
             COMMAND "${Python3_EXECUTABLE}" -B -m unittest discover -s "${CMAKE_CURRENT_SOURCE_DIR}" -p "${module}.py" -v)
    set_tests_properties(mutation.${short} PROPERTIES LABELS "cpu" TIMEOUT 120)
endforeach()
# mutation.catalogs_at_head: the catalogs of the repository can be read and are within their limit at HEAD, and the
# entries that no longer match the program are listed (v8-arch-gyo2-mutation-retirement). The script reads HEAD's blobs, not the working tree, so a mutant the
# runner applied cannot fail it; it is not a test_*.py module, so no unittest discover of a mutant's command runs it.
add_test(NAME mutation.catalogs_at_head
         COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/catalog_finds.py")
set_tests_properties(mutation.catalogs_at_head PROPERTIES LABELS "cpu" TIMEOUT 120)
