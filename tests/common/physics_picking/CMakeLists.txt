# physics_picking's tests (docs/architecture/target/v2/picking.zh-Hant.md, section backends): which colliders a 3D
# camera's ray hits, their hit data, a query error, and the events through StepPicking, in a Game World of the backend
# support (tests/common/world_picking/PickingBackendSupport.hpp) with physics_3d and physics_picking. Offline.
add_executable(gyo_physics_picking_tests TestMain.cpp PhysicsPickingTests.cpp)
target_link_libraries(gyo_physics_picking_tests PRIVATE GYO::PhysicsPicking GYO::WorldPicking GYO::Physics3d
    GYO::WorldAsset GYO::Input GYO::Picking GYO::Camera GYO::Transform gyo_test_support doctest::doctest)
target_include_directories(gyo_physics_picking_tests PRIVATE "${GYO_REPOSITORY_ROOT}/tests/common/world_picking")
if(MSVC)
    target_compile_options(gyo_physics_picking_tests PRIVATE /W4 /permissive- /utf-8)
    target_compile_definitions(gyo_physics_picking_tests PRIVATE NOMINMAX)
else()
    target_compile_options(gyo_physics_picking_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
add_test(NAME physics_picking.module COMMAND gyo_physics_picking_tests "--test-case=physics_picking:*")
set_tests_properties(physics_picking.module PROPERTIES LABELS "cpu" TIMEOUT 120)

include("${GYO_REPOSITORY_ROOT}/tests/common/support/ExpectLinks.cmake")
# Design Invariant PK-14: physics_picking links picking, world_picking, physics_3d, camera and transform only (and the
# core it is built on); no render, ui or sprite.
function(gyo_expect_physics_picking_links)
    gyo_expect_links(gyo_physics_picking GYO::Base GYO::Kernel GYO::Orchestration GYO::Picking GYO::WorldPicking
        GYO::Physics3d GYO::Camera GYO::Transform)
endfunction()
cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL gyo_expect_physics_picking_links)
