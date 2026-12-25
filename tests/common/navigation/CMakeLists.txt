# The navigation Module's tests (docs/architecture/target/v2/navigation.zh-Hant.md): every rule of gyo.nav_mesh and
# gyo.nav_tile, the nearest point and the paths on surfaces drawn by hand, and both loaders through the asset store.
# Offline: no device, no World, no tool.
add_executable(gyo_navigation_tests NavMeshDocumentTests.cpp QueryTests.cpp TestMain.cpp)
target_link_libraries(gyo_navigation_tests PRIVATE GYO::Navigation GYO::Asset doctest::doctest)
if(MSVC)
    target_compile_options(gyo_navigation_tests PRIVATE /W4 /permissive-)
    target_compile_definitions(gyo_navigation_tests PRIVATE NOMINMAX)
else()
    target_compile_options(gyo_navigation_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
add_test(NAME gyo_navigation_tests COMMAND gyo_navigation_tests)
set_tests_properties(gyo_navigation_tests PROPERTIES LABELS "cpu" TIMEOUT 60)

include("${GYO_REPOSITORY_ROOT}/tests/common/support/ExpectLinks.cmake")
# Design Invariant NV-1: the Module's links are exactly Base, Math, the asset loader interface and JSON (privately,
# through config/modules.csv), so no World, physics, map format or baking library appears.
cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL gyo_expect_links gyo_navigation GYO::Base GYO::Math GYO::Asset GYO::Json)
