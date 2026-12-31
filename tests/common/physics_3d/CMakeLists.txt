# Tests of the physics_3d Module (docs/architecture/target/v2/physics-3d-declaration.zh-Hant.md, section 6; Design
# Invariants P3-1 to P3-6, section 8). Synthetic units only: the pure queries (queries.*), BoxSet equal to a linear
# scan (box_set.*), the literal binary32 bit patterns every platform must give (golden.*), the World side (world.*),
# the move-and-slide mechanism (move_and_slide.*) and a mesh as boxes (mesh_boxes.*); the rollback case links the time and rollback Modules into the
# test, not into physics_3d.
add_executable(gyo_physics_3d_tests
    TestMain.cpp
    QueryTests.cpp
    BoxSetTests.cpp
    GoldenTests.cpp
    WorldTests.cpp
    MoveAndSlideTests.cpp
    MeshBoxesTests.cpp
)
target_link_libraries(gyo_physics_3d_tests PRIVATE GYO::Physics3d GYO::Transform GYO::EntityIds GYO::WorldTime
    GYO::Rollback gyo_test_support doctest::doctest)
if(MSVC)
    target_compile_options(gyo_physics_3d_tests PRIVATE /W4 /permissive-)
    target_compile_definitions(gyo_physics_3d_tests PRIVATE NOMINMAX)
else()
    target_compile_options(gyo_physics_3d_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
foreach(group IN ITEMS queries box_set golden world move_and_slide mesh_boxes)
    add_test(NAME physics_3d.${group} COMMAND gyo_physics_3d_tests "--test-case=${group}:*")
    set_tests_properties(physics_3d.${group} PROPERTIES LABELS "cpu" TIMEOUT 120
        FAIL_REGULAR_EXPRESSION "test cases: +0 [|]")
endforeach()

include("${GYO_REPOSITORY_ROOT}/tests/common/support/ExpectLinks.cmake")
# Design Invariant P3-6: physics_3d links the orchestration layer, the kernel, Base, Math and transform, nothing else.
function(gyo_expect_physics_3d_links)
    gyo_expect_links(gyo_physics_3d GYO::Base GYO::Kernel GYO::Math GYO::Orchestration GYO::Transform)
endfunction()
cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL gyo_expect_physics_3d_links)

# Compile-failure sample (section 4.5): a spatial query whose Query lacks Without<Kernel::ChildOf> does not compile.
# One source, built per variant by a test on every run (tests/common/support/CompileFailSample.cmake); the control
# must compile, and the variant must fail with a static assertion's failure that names its marker
# (tests/common/support/ExpectStaticAssert.cmake).
include("${GYO_REPOSITORY_ROOT}/tests/common/support/CompileFailSample.cmake")
function(gyo_physics_3d_compile_fail_samples)
    gyo_compile_fail_sample(physics_3d.compile_fail_sample
        SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/SpatialQuerySample.cpp"
        CONTROL GYO_PHYSICS3D_SAMPLE_ACCEPTED PREFIX GYO_PHYSICS3D_SAMPLE_
        REASON "a spatial query no longer requires Without<Kernel::ChildOf>"
        INCLUDES "${GYO_REPOSITORY_ROOT}/engine/modules/physics_3d/include" "${GYO_REPOSITORY_ROOT}/engine/modules/transform/include"
            "${GYO_REPOSITORY_ROOT}/engine/ecs/kernel/include" "${GYO_REPOSITORY_ROOT}/engine/ecs/entity_store/include"
            "${GYO_REPOSITORY_ROOT}/engine/core/base/include" "${GYO_REPOSITORY_ROOT}/engine/core/math/include"
        VARIANTS NO_WITHOUT_CHILD_OF:GYO_PHYSICS3D_REQUIRE_WITHOUT_CHILD_OF)
endfunction()
gyo_physics_3d_compile_fail_samples()
