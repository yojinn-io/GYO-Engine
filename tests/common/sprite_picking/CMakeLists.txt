# sprite_picking's tests (docs/architecture/target/v2/picking.zh-Hant.md, section backends): which sprites a 2D
# camera's ray hits, their order and hit data, and the events through StepPicking, in a Game World of the backend
# support (tests/common/world_picking/PickingBackendSupport.hpp) with world_render and sprite_picking. Offline.
add_executable(gyo_sprite_picking_tests TestMain.cpp SpritePickingTests.cpp)
target_link_libraries(gyo_sprite_picking_tests PRIVATE GYO::SpritePicking GYO::WorldPicking GYO::WorldRender GYO::WorldAsset
    GYO::Input GYO::Picking GYO::Camera GYO::Transform GYO::Render GYO::Image gyo_test_support doctest::doctest)
target_include_directories(gyo_sprite_picking_tests PRIVATE "${GYO_REPOSITORY_ROOT}/tests/common/world_picking"
    "${GYO_REPOSITORY_ROOT}/tests/common/asset" "${GYO_REPOSITORY_ROOT}/tests/common/world_asset")
target_compile_definitions(gyo_sprite_picking_tests PRIVATE GYO_ASSET_TEST_BINARY_DIR="${CMAKE_CURRENT_BINARY_DIR}"
    GYO_SPRITE_PICKING_TEST_PNG="${GYO_REPOSITORY_ROOT}/tests/common/image/contract/gradient_rgba_16x8.png")
if(MSVC)
    target_compile_options(gyo_sprite_picking_tests PRIVATE /W4 /permissive- /utf-8)
    target_compile_definitions(gyo_sprite_picking_tests PRIVATE NOMINMAX)
else()
    target_compile_options(gyo_sprite_picking_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
add_test(NAME sprite_picking.module COMMAND gyo_sprite_picking_tests "--test-case=sprite_picking:*")
set_tests_properties(sprite_picking.module PROPERTIES LABELS "cpu" TIMEOUT 120)

include("${GYO_REPOSITORY_ROOT}/tests/common/support/ExpectLinks.cmake")
# Design Invariant PK-14: sprite_picking links picking, world_picking, image, render, world_render, camera, transform
# and world_asset only (and the core it is built on); no physics, ui or a renderer's World.
function(gyo_expect_sprite_picking_links)
    gyo_expect_links(gyo_sprite_picking GYO::Base GYO::Kernel GYO::Orchestration GYO::Picking GYO::WorldPicking
        GYO::Image GYO::Render GYO::WorldRender GYO::Camera GYO::Transform GYO::WorldAsset)
endfunction()
cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL gyo_expect_sprite_picking_links)
