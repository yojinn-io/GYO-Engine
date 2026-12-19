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

# timeline_model through world_asset: the model Module's contract FBX and a gyo.timeline asset as content, loaded by
# their loaders (gyo_timeline_model_tests).
add_executable(gyo_timeline_model_tests TimelineModelTests.cpp)
target_link_libraries(gyo_timeline_model_tests PRIVATE GYO::TimelineModel GYO::WorldTimeline GYO::Timeline GYO::Model
    GYO::WorldTime GYO::WorldAsset GYO::Transform GYO::Camera GYO::EntityIds gyo_test_support doctest::doctest)
target_include_directories(gyo_timeline_model_tests PRIVATE "${GYO_REPOSITORY_ROOT}/tests/common/asset"
    "${GYO_REPOSITORY_ROOT}/tests/common/world_asset")
target_compile_definitions(gyo_timeline_model_tests PRIVATE GYO_ASSET_TEST_BINARY_DIR="${CMAKE_CURRENT_BINARY_DIR}"
    GYO_MODEL_CONTRACT_DIR="${GYO_REPOSITORY_ROOT}/tests/common/model/contract")
if(MSVC)
    target_compile_options(gyo_timeline_model_tests PRIVATE /W4 /permissive-)
    target_compile_definitions(gyo_timeline_model_tests PRIVATE NOMINMAX)
else()
    target_compile_options(gyo_timeline_model_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
add_test(NAME timeline_model.module COMMAND gyo_timeline_model_tests "--test-case=timeline_model:*")
set_tests_properties(timeline_model.module PROPERTIES LABELS "cpu" TIMEOUT 60
    FAIL_REGULAR_EXPRESSION "test cases: +0 [|]")

# timeline_model links world_timeline, model, world_asset, transform and the layers below, nothing else.
function(gyo_expect_timeline_model_links)
    gyo_expect_links(gyo_timeline_model GYO::Base GYO::Kernel GYO::Math GYO::Model GYO::Orchestration GYO::Transform
        GYO::WorldAsset GYO::WorldTimeline)
endfunction()
cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL gyo_expect_timeline_model_links)

# timeline_render: its two kinds write a DepthOfField (render-pipeline G declaration section 3; gyo_timeline_render_tests).
add_executable(gyo_timeline_render_tests TestMain.cpp TimelineRenderTests.cpp)
target_link_libraries(gyo_timeline_render_tests PRIVATE GYO::TimelineRender GYO::WorldTimeline GYO::WorldRender GYO::Render GYO::Timeline
    GYO::WorldTime GYO::WorldAsset GYO::Transform GYO::Camera GYO::EntityIds gyo_test_support doctest::doctest)
if(MSVC)
    target_compile_options(gyo_timeline_render_tests PRIVATE /W4 /permissive-)
    target_compile_definitions(gyo_timeline_render_tests PRIVATE NOMINMAX)
else()
    target_compile_options(gyo_timeline_render_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
add_test(NAME timeline_render.module COMMAND gyo_timeline_render_tests "--test-case=timeline_render:*")
set_tests_properties(timeline_render.module PROPERTIES LABELS "cpu" TIMEOUT 60
    FAIL_REGULAR_EXPRESSION "test cases: +0 [|]")

# timeline_render links world_timeline, render, world_render and the layers below, nothing else.
function(gyo_expect_timeline_render_links)
    gyo_expect_links(gyo_timeline_render GYO::Base GYO::Kernel GYO::Orchestration GYO::Render GYO::WorldRender GYO::WorldTimeline)
endfunction()
cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL gyo_expect_timeline_render_links)
