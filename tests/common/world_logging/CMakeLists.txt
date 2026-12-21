# Tests of the World end of logging (docs/architecture/target/v2/logging-declaration.zh-Hant.md, section 9).
add_executable(gyo_world_logging_tests
    TestMain.cpp
    DiagnosticsTests.cpp
    ForwardTests.cpp
)
target_link_libraries(gyo_world_logging_tests PRIVATE GYO::WorldLogging GYO::WorldTime gyo_test_support doctest::doctest)
if(MSVC)
    target_compile_options(gyo_world_logging_tests PRIVATE /W4 /permissive- /bigobj)
    target_compile_definitions(gyo_world_logging_tests PRIVATE NOMINMAX)
else()
    target_compile_options(gyo_world_logging_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
foreach(group IN ITEMS forward diagnostics)
    add_test(NAME world_logging.${group} COMMAND gyo_world_logging_tests "--test-case=${group}:*")
    set_tests_properties(world_logging.${group} PROPERTIES LABELS "cpu" TIMEOUT 60
        FAIL_REGULAR_EXPRESSION "test cases: +0 [|]")
endforeach()

include("${GYO_REPOSITORY_ROOT}/tests/common/support/ExpectLinks.cmake")
# Design Invariant LG-10: GYO::Logging, GYO::Kernel and GYO::Orchestration, nothing else.
function(gyo_expect_world_logging_links)
    gyo_expect_links(gyo_world_logging GYO::Logging GYO::Kernel GYO::Orchestration)
endfunction()
cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL gyo_expect_world_logging_links)

# Design Invariant LG-3 at compile time: the System Forward registers only reads, and a descriptor has what
# Forward needs. Each variant of compile_fail/ForwardSample.cpp must fail with a static assertion's failure that
# names its own marker on the same line (tests/common/support/ExpectStaticAssert.cmake); the control must compile
# (as the kernel's compile_fail samples; checked by a test on every run, tests/common/support/CompileFailSample.cmake).
include("${GYO_REPOSITORY_ROOT}/tests/common/support/CompileFailSample.cmake")
function(gyo_world_logging_compile_fail_samples)
    set(includes "")
    foreach(unit IN ITEMS world_logging logging kernel orchestration base entity_store)
        get_target_property(unit_includes gyo_${unit} INTERFACE_INCLUDE_DIRECTORIES)
        list(APPEND includes ${unit_includes})
    endforeach()
    gyo_compile_fail_sample(world_logging.compile_fail_sample
        SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/ForwardSample.cpp"
        CONTROL GYO_WORLD_LOGGING_SAMPLE_ACCEPTED PREFIX GYO_WORLD_LOGGING_SAMPLE_ REASON "Forward no longer rejects it"
        INCLUDES ${includes}
        VARIANTS WRITE:GYO_WORLD_LOGGING_REJECT_WRITE DESCRIPTOR:GYO_WORLD_LOGGING_REJECT_DESCRIPTOR)
endfunction()
gyo_world_logging_compile_fail_samples()

# Judgement 7 (declaration section 10; measured only, no threshold): run by hand on one host, Release; not a ctest.
add_executable(gyo_logging_budget LoggingBudget.cpp)
target_link_libraries(gyo_logging_budget PRIVATE GYO::WorldLogging GYO::Logging GYO::Time)
if(MSVC)
    target_compile_options(gyo_logging_budget PRIVATE /W4 /permissive- /bigobj)
    target_compile_definitions(gyo_logging_budget PRIVATE NOMINMAX)
else()
    target_compile_options(gyo_logging_budget PRIVATE -Wall -Wextra -Wpedantic)
endif()
