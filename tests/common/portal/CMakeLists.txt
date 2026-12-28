# Tests of the portal and portal_view Modules (docs/architecture/target/v2/portal.zh-Hant.md, portal-view.zh-Hant.md). Synthetic units only; the
# render World's units and visibility are linked into the test, not into portal_view.
add_executable(gyo_portal_tests TestMain.cpp PortalTests.cpp PortalViewTests.cpp)
target_link_libraries(gyo_portal_tests PRIVATE GYO::Portal GYO::PortalView GYO::EntityIds GYO::RenderWorld GYO::CameraRender
    GYO::MeshRender GYO::Visibility GYO::WorldAsset gyo_test_support doctest::doctest)
target_include_directories(gyo_portal_tests PRIVATE "${GYO_REPOSITORY_ROOT}/tests/common/render")
if(MSVC)
    target_compile_options(gyo_portal_tests PRIVATE /W4 /permissive- /utf-8)
    target_compile_definitions(gyo_portal_tests PRIVATE NOMINMAX)
else()
    target_compile_options(gyo_portal_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
add_test(NAME portal.module COMMAND gyo_portal_tests "--test-case=portal:*")
add_test(NAME portal_view.module COMMAND gyo_portal_tests "--test-case=portal_view:*")
set_tests_properties(portal.module portal_view.module PROPERTIES LABELS "cpu" TIMEOUT 60
    FAIL_REGULAR_EXPRESSION "test cases: +0 [|]")

include("${GYO_REPOSITORY_ROOT}/tests/common/support/ExpectLinks.cmake")
# PT-1: portal links the core and transform, so a World without cameras carries it. PV-1: portal_view links no unit of
# the render World.
function(gyo_expect_portal_links)
    gyo_expect_links(gyo_portal GYO::Base GYO::Kernel GYO::Math GYO::Orchestration GYO::Transform)
    gyo_expect_links(gyo_portal_view GYO::Base GYO::Camera GYO::Kernel GYO::Math GYO::Orchestration GYO::Portal GYO::Render GYO::Transform
                     GYO::WorldRender)
endfunction()
cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL gyo_expect_portal_links)
