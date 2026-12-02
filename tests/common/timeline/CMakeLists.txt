# The timeline Module's tests (docs/architecture/target/v2/timeline.zh-Hant.md):
# Validate, sampling and the playhead on timelines written in the test
# (gyo_timeline_tests). The model Module is linked to compare the markers'
# crossing with its clip events (one rule, Math::CrossedInstants). Offline: no
# World, no device.
add_executable(gyo_timeline_tests TimelineTests.cpp)
target_link_libraries(gyo_timeline_tests PRIVATE GYO::Timeline GYO::Model gyo_test_support doctest::doctest)
if(MSVC)
    target_compile_options(gyo_timeline_tests PRIVATE /W4 /permissive-)
    target_compile_definitions(gyo_timeline_tests PRIVATE NOMINMAX)
else()
    target_compile_options(gyo_timeline_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
add_test(NAME gyo_timeline_tests COMMAND gyo_timeline_tests)
set_tests_properties(gyo_timeline_tests PROPERTIES LABELS "cpu" TIMEOUT 60)

# The gyo.timeline Data Contract on documents written in the test and the example contract/shot.json, read by the
# loader through the asset store (gyo_timeline_contract_tests).
add_executable(gyo_timeline_contract_tests TimelineContractTests.cpp)
target_link_libraries(gyo_timeline_contract_tests PRIVATE GYO::Timeline GYO::Asset gyo_test_support doctest::doctest)
target_compile_definitions(gyo_timeline_contract_tests PRIVATE
    GYO_TIMELINE_CONTRACT_DIR="${CMAKE_CURRENT_SOURCE_DIR}/contract")
if(MSVC)
    target_compile_options(gyo_timeline_contract_tests PRIVATE /W4 /permissive- /utf-8)
    target_compile_definitions(gyo_timeline_contract_tests PRIVATE NOMINMAX)
else()
    target_compile_options(gyo_timeline_contract_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
add_test(NAME gyo_timeline_contract_tests COMMAND gyo_timeline_contract_tests)
set_tests_properties(gyo_timeline_contract_tests PROPERTIES LABELS "cpu" TIMEOUT 60)

include("${GYO_REPOSITORY_ROOT}/tests/common/support/ExpectLinks.cmake")
# Design Invariant TL-1: the library links GYO::Base, GYO::Math, the asset loader
# interface and JSON only, so no World, clock or other Module appears.
function(gyo_expect_timeline_links)
    gyo_expect_links(gyo_timeline GYO::Base GYO::Math GYO::Asset GYO::Json)
endfunction()
cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL gyo_expect_timeline_links)
