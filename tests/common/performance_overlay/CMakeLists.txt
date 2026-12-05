# Tests of world_performance_overlay and performance_overlay_render (docs/architecture/target/v2/performance-overlay.zh-Hant.md):
# what the source World's overlay root shows and what the World that draws is asked to draw. Data only: no backend, no GPU.
add_executable(gyo_performance_overlay_tests PerformanceOverlayTests.cpp)
target_link_libraries(gyo_performance_overlay_tests PRIVATE GYO::PerformanceOverlay GYO::WorldPerformanceOverlay GYO::PerformanceOverlayRender GYO::WorldUi
    GYO::RenderWorld GYO::WorldTime GYO::WorldAsset GYO::Camera GYO::Transform GYO::Input GYO::Window GYO::EntityIds doctest::doctest)
# The content root the tests give world_asset: a catalog with no assets, a font and a file that is not a font.
set(performance_overlay_content "${CMAKE_CURRENT_BINARY_DIR}/content")
file(WRITE "${performance_overlay_content}/content.json" "{\"version\": 1, \"catalogs\": [], \"shader_bundles\": []}\n")
configure_file("${GYO_REPOSITORY_ROOT}/tests/common/text/fonts/GyoTextTestLatin.ttf" "${performance_overlay_content}/GyoTextTestLatin.ttf" COPYONLY)
configure_file("${GYO_REPOSITORY_ROOT}/tests/common/text/fonts/README.md" "${performance_overlay_content}/not_a_font.md" COPYONLY)
target_compile_definitions(gyo_performance_overlay_tests PRIVATE GYO_PERFORMANCE_OVERLAY_CONTENT="${performance_overlay_content}")
if(MSVC)
    target_compile_options(gyo_performance_overlay_tests PRIVATE /W4 /permissive- /utf-8)
    target_compile_definitions(gyo_performance_overlay_tests PRIVATE NOMINMAX)
else()
    target_compile_options(gyo_performance_overlay_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
add_test(NAME performance_overlay.module COMMAND gyo_performance_overlay_tests)
set_tests_properties(performance_overlay.module PROPERTIES LABELS "cpu" TIMEOUT 60 FAIL_REGULAR_EXPRESSION "test cases: +0 [|]")
