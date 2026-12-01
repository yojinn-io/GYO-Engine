# Tests of the maintenance channel (docs/architecture/target/v2/world-inspection-declaration.zh-Hant.md, section 7).
add_executable(gyo_world_inspection_tests
    TestMain.cpp
    InspectTests.cpp
)
target_link_libraries(gyo_world_inspection_tests PRIVATE GYO::WorldInspection gyo_test_support doctest::doctest)
target_compile_definitions(gyo_world_inspection_tests PRIVATE
    GYO_WORLD_INSPECTION_GOLDEN="${CMAKE_CURRENT_SOURCE_DIR}/golden_registry.txt")
if(MSVC)
    target_compile_options(gyo_world_inspection_tests PRIVATE /W4 /permissive- /bigobj)
    target_compile_definitions(gyo_world_inspection_tests PRIVATE NOMINMAX)
else()
    target_compile_options(gyo_world_inspection_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
foreach(group IN ITEMS contract version quiet unchanged golden)
    add_test(NAME world_inspection.${group} COMMAND gyo_world_inspection_tests "--test-case=${group}:*")
    set_tests_properties(world_inspection.${group} PROPERTIES LABELS "cpu" TIMEOUT 60
        FAIL_REGULAR_EXPRESSION "test cases: +0 [|]")
endforeach()

# Design Invariant WI-3: with no Logger installed the Module writes nothing (tests/common/support/SilentProbe.cmake).
gyo_add_silent_probe(world_inspection.silent gyo_world_inspection_tests "${CMAKE_CURRENT_SOURCE_DIR}/silent_cases.txt")

include("${GYO_REPOSITORY_ROOT}/tests/common/support/ExpectLinks.cmake")
# Design Invariant WI-1: the Kernel, the orchestration layer and logging, nothing else.
function(gyo_expect_world_inspection_links)
    gyo_expect_links(gyo_world_inspection GYO::Logging GYO::Kernel GYO::Orchestration)
endfunction()
cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL gyo_expect_world_inspection_links)
