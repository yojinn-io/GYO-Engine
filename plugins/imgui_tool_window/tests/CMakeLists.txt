# imgui_tool_window's tests (docs/architecture/target/v2/tools-port-declaration.zh-Hant.md, section 7.2, T2): the file
# dialogs' books, and the plugin in a tool's Product without a backend (DescribeToolProduct, no sdl_* unit): the close
# prompt and the UI camera. Window Messages are written by a test System; the render World's commands are read as data.
add_executable(gyo_imgui_tool_window_tests TestMain.cpp ImguiToolWindowTests.cpp)
target_link_libraries(gyo_imgui_tool_window_tests PRIVATE GYO::ImguiToolWindow GYO::WorldImgui GYO::ImguiRender GYO::Window
                      GYO::Camera GYO::Render GYO::RenderWorld gyo_test_support doctest::doctest)
include("${CMAKE_CURRENT_SOURCE_DIR}/../ToolProductUnits.cmake")
gyo_tool_product_units(gyo_imgui_tool_window_tests)
if(MSVC)
    target_compile_options(gyo_imgui_tool_window_tests PRIVATE /W4 /permissive- /utf-8)
    target_compile_definitions(gyo_imgui_tool_window_tests PRIVATE NOMINMAX)
else()
    target_compile_options(gyo_imgui_tool_window_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
add_test(NAME imgui_tool_window.product COMMAND gyo_imgui_tool_window_tests)
set_tests_properties(imgui_tool_window.product PROPERTIES LABELS "cpu" TIMEOUT 120 FAIL_REGULAR_EXPRESSION "test cases: +0 [|]")
