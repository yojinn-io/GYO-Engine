# Tests of world_timeline (docs/architecture/target/v2/timeline.zh-Hant.md section 4; Design Invariants TL-4, TL-5):
# a Product with world_time (a manual step), world_asset (no content), transform, camera, world_timeline and an
# author's kind, players with timelines made in the test. No window, no device.
add_executable(gyo_world_timeline_tests TestMain.cpp WorldTimelineTests.cpp)
target_link_libraries(gyo_world_timeline_tests PRIVATE GYO::WorldTimeline GYO::Timeline GYO::WorldTime GYO::WorldAsset
    GYO::Transform GYO::Camera GYO::EntityIds gyo_test_support doctest::doctest)
if(MSVC)
    target_compile_options(gyo_world_timeline_tests PRIVATE /W4 /permissive-)
    target_compile_definitions(gyo_world_timeline_tests PRIVATE NOMINMAX)
else()
    target_compile_options(gyo_world_timeline_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
add_test(NAME world_timeline.module COMMAND gyo_world_timeline_tests "--test-case=world_timeline:*")
set_tests_properties(world_timeline.module PROPERTIES LABELS "cpu" TIMEOUT 60
    FAIL_REGULAR_EXPRESSION "test cases: +0 [|]")

include("${GYO_REPOSITORY_ROOT}/tests/common/support/ExpectLinks.cmake")
# world_timeline links the orchestration layer, the kernel, Base, Math, timeline and the source World's Modules it
# writes or reads (world_time, world_asset, transform, camera), nothing else (no audio, ui, render or model).
function(gyo_expect_world_timeline_links)
    gyo_expect_links(gyo_world_timeline GYO::Base GYO::Camera GYO::Kernel GYO::Math GYO::Orchestration GYO::Timeline
        GYO::Transform GYO::WorldAsset GYO::WorldTime)
endfunction()
cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL gyo_expect_world_timeline_links)
