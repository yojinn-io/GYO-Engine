# world_picking's tests (docs/architecture/target/v2/picking.zh-Hant.md, section World end): its settings from data,
# the mapping of input's mouse Messages, the pointers' places, the two roads of the events and PickingInteraction, in
# a Game World with world_asset, input and world_picking and a backend written in the test. Offline: no device.
add_executable(gyo_world_picking_tests TestMain.cpp WorldPickingTests.cpp)
target_link_libraries(gyo_world_picking_tests PRIVATE GYO::WorldPicking GYO::WorldAsset GYO::Input GYO::Picking GYO::Camera GYO::Transform
    gyo_test_support doctest::doctest)
target_include_directories(gyo_world_picking_tests PRIVATE "${GYO_REPOSITORY_ROOT}/tests/common/asset"
    "${GYO_REPOSITORY_ROOT}/tests/common/world_asset")
target_compile_definitions(gyo_world_picking_tests PRIVATE GYO_ASSET_TEST_BINARY_DIR="${CMAKE_CURRENT_BINARY_DIR}"
    GYO_WORLD_PICKING_SETTINGS="${GYO_REPOSITORY_ROOT}/engine/modules/world_picking/data/picking_settings.defaults.json")
if(MSVC)
    target_compile_options(gyo_world_picking_tests PRIVATE /W4 /permissive- /utf-8)
    target_compile_definitions(gyo_world_picking_tests PRIVATE NOMINMAX)
else()
    target_compile_options(gyo_world_picking_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
add_test(NAME world_picking.module COMMAND gyo_world_picking_tests "--test-case=world_picking:*")
set_tests_properties(world_picking.module PROPERTIES LABELS "cpu" TIMEOUT 120)

include("${GYO_REPOSITORY_ROOT}/tests/common/support/ExpectLinks.cmake")
# Design Invariant PK-10: world_picking links picking, input, camera, transform, asset, world_asset and json only (and
# the core it is built on); no ui, render, physics or window.
function(gyo_expect_world_picking_links)
    gyo_expect_links(gyo_world_picking GYO::Base GYO::Kernel GYO::Orchestration GYO::Time GYO::Picking GYO::Input
        GYO::Camera GYO::Transform GYO::Asset GYO::WorldAsset GYO::Json)
endfunction()
cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL gyo_expect_world_picking_links)
