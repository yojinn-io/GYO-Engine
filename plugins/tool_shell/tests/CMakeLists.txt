# tool_shell's tests (docs/architecture/target/v2/tools-port-declaration.zh-Hant.md, section 7.2, T2): the file
# dialogs' books, and the plugin in a tool's Product without a backend (DescribeToolProduct, no sdl_* unit): the close
# prompt and the UI camera. Window Messages are written by a test System; the render World's commands are read as data.
add_executable(gyo_tool_shell_tests TestMain.cpp ToolShellTests.cpp)
target_link_libraries(gyo_tool_shell_tests PRIVATE GYO::ToolShell GYO::WorldImgui GYO::ImguiRender GYO::Window
                      GYO::Camera GYO::Render GYO::RenderWorld gyo_test_support doctest::doctest)
include("${CMAKE_CURRENT_SOURCE_DIR}/../ToolProductUnits.cmake")
gyo_tool_product_units(gyo_tool_shell_tests)
if(MSVC)
    target_compile_options(gyo_tool_shell_tests PRIVATE /W4 /permissive- /utf-8)
    target_compile_definitions(gyo_tool_shell_tests PRIVATE NOMINMAX)
else()
    target_compile_options(gyo_tool_shell_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
add_test(NAME tool_shell.product COMMAND gyo_tool_shell_tests)
set_tests_properties(tool_shell.product PROPERTIES LABELS "cpu" TIMEOUT 120 FAIL_REGULAR_EXPRESSION "test cases: +0 [|]")
