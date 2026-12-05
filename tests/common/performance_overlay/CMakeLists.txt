# Tests of world_performance_overlay and performance_overlay_render (docs/architecture/target/v2/performance-overlay.zh-Hant.md):
# what the source World's overlay root shows and what the World that draws is asked to draw. Data only: no backend, no GPU.
add_executable(gyo_performance_overlay_tests PerformanceOverlayTests.cpp)
target_link_libraries(gyo_performance_overlay_tests PRIVATE GYO::PerformanceOverlay GYO::WorldPerformanceOverlay GYO::PerformanceOverlayRender GYO::WorldUi
    GYO::UiRender GYO::CameraRender GYO::WorldRender GYO::RenderWorld GYO::WorldTime GYO::WorldAsset GYO::Text GYO::Camera GYO::Transform GYO::Input
    GYO::Window GYO::EntityIds GYO::Ui GYO::OS doctest::doctest)
target_include_directories(gyo_performance_overlay_tests PRIVATE "${GYO_REPOSITORY_ROOT}/tests/common/asset")
# The content root the tests give world_asset: a catalog with two font assets, a font and a file that is not a font,
# and the author's documents (content/*.ui.json) with one that is not a document.
set(performance_overlay_content "${CMAKE_CURRENT_BINARY_DIR}/content")
file(WRITE "${performance_overlay_content}/content.json" "{\"version\": 1, \"catalogs\": [\"catalog.json\"], \"shader_bundles\": []}\n")
file(WRITE "${performance_overlay_content}/catalog.json" "{\"version\": 1, \"assets\": [
  {\"id\": \"test.performance_overlay.font\", \"type\": \"font\", \"path\": \"GyoTextTestLatin.ttf\"},
  {\"id\": \"test.performance_overlay.not_font\", \"type\": \"font\", \"path\": \"not_a_font.md\"},
  {\"id\": \"test.performance_overlay.document\", \"type\": \"ui\", \"path\": \"author.ui.json\"},
  {\"id\": \"test.performance_overlay.no_graph\", \"type\": \"ui\", \"path\": \"no_graph.ui.json\"},
  {\"id\": \"test.performance_overlay.no_bad\", \"type\": \"ui\", \"path\": \"no_bad.ui.json\"},
  {\"id\": \"test.performance_overlay.not_document\", \"type\": \"ui\", \"path\": \"not_a_font.md\"}
]}\n")
foreach(document author no_graph no_bad)
    configure_file("${CMAKE_CURRENT_SOURCE_DIR}/content/${document}.ui.json" "${performance_overlay_content}/${document}.ui.json" COPYONLY)
endforeach()
configure_file("${GYO_REPOSITORY_ROOT}/tests/common/text/fonts/GyoTextTestLatin.ttf" "${performance_overlay_content}/GyoTextTestLatin.ttf" COPYONLY)
configure_file("${GYO_REPOSITORY_ROOT}/tests/common/text/fonts/README.md" "${performance_overlay_content}/not_a_font.md" COPYONLY)
target_compile_definitions(gyo_performance_overlay_tests PRIVATE GYO_PERFORMANCE_OVERLAY_CONTENT="${performance_overlay_content}"
    GYO_ASSET_TEST_BINARY_DIR="${CMAKE_CURRENT_BINARY_DIR}")
if(MSVC)
    target_compile_options(gyo_performance_overlay_tests PRIVATE /W4 /permissive- /utf-8)
    target_compile_definitions(gyo_performance_overlay_tests PRIVATE NOMINMAX)
else()
    target_compile_options(gyo_performance_overlay_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
add_test(NAME performance_overlay.module COMMAND gyo_performance_overlay_tests)
set_tests_properties(performance_overlay.module PROPERTIES LABELS "cpu" TIMEOUT 60 FAIL_REGULAR_EXPRESSION "test cases: +0 [|]")
