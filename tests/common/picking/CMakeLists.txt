# The picking Module's tests (docs/architecture/target/v2/picking.zh-Hant.md): StepPicking's events, their order and
# the state's queries, frame by frame on pointers, hits and ChildOf trees written in the test, checked against Bevy's
# bevy_picking (gyo_picking_tests). Offline: no World, no device.
add_executable(gyo_picking_tests StepPickingTests.cpp)
target_link_libraries(gyo_picking_tests PRIVATE GYO::Picking gyo_test_support doctest::doctest)
if(MSVC)
    target_compile_options(gyo_picking_tests PRIVATE /W4 /permissive- /utf-8)
    target_compile_definitions(gyo_picking_tests PRIVATE NOMINMAX)
else()
    target_compile_options(gyo_picking_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
add_test(NAME gyo_picking_tests COMMAND gyo_picking_tests)
set_tests_properties(gyo_picking_tests PROPERTIES LABELS "cpu" TIMEOUT 60)

include("${GYO_REPOSITORY_ROOT}/tests/common/support/ExpectLinks.cmake")
# Design Invariant PK-6: the library links Base, Math, Kernel, Time, input and camera only; no World end, no ui, render
# or physics.
function(gyo_expect_picking_links)
    gyo_expect_links(gyo_picking GYO::Base GYO::Math GYO::Kernel GYO::Time GYO::Input GYO::Camera)
endfunction()
cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL gyo_expect_picking_links)
