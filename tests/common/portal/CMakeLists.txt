# Tests of the portal Module (docs/architecture/target/v2/portal.zh-Hant.md). Synthetic units only.
add_executable(gyo_portal_tests TestMain.cpp PortalTests.cpp)
target_link_libraries(gyo_portal_tests PRIVATE GYO::Portal GYO::EntityIds gyo_test_support doctest::doctest)
if(MSVC)
    target_compile_options(gyo_portal_tests PRIVATE /W4 /permissive-)
    target_compile_definitions(gyo_portal_tests PRIVATE NOMINMAX)
else()
    target_compile_options(gyo_portal_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
add_test(NAME portal.module COMMAND gyo_portal_tests "--test-case=portal:*")
set_tests_properties(portal.module PROPERTIES LABELS "cpu" TIMEOUT 60
    FAIL_REGULAR_EXPRESSION "test cases: +0 [|]")

include("${GYO_REPOSITORY_ROOT}/tests/common/support/ExpectLinks.cmake")
# PT-1: portal links the core and transform, so a World without cameras carries it.
function(gyo_expect_portal_links)
    gyo_expect_links(gyo_portal GYO::Base GYO::Kernel GYO::Math GYO::Orchestration GYO::Transform)
endfunction()
cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL gyo_expect_portal_links)
