# Tests of world_imgui and imgui_render in one Product (docs/architecture/target/v2/tools-port-declaration.zh-Hant.md,
# section 7.1, T0-a to T0-e and T0-h to T0-l). They come and go with the two rows. No window and no GPU: input's and
# window's Messages are written by a test System and the render World's commands are read as data.
add_executable(gyo_imgui_tests TestMain.cpp ImguiTests.cpp)
target_link_libraries(gyo_imgui_tests PRIVATE GYO::WorldImgui GYO::ImguiRender GYO::Imgui GYO::Input GYO::Window
                      GYO::WindowCamera GYO::Camera GYO::Transform GYO::WorldTime GYO::WorldRender GYO::RenderWorld
                      GYO::CameraRender GYO::EntityIds GYO::Render GYO::OS gyo_test_support doctest::doctest)
target_compile_definitions(gyo_imgui_tests PRIVATE GYO_IMGUI_TEST_DIR="${CMAKE_CURRENT_BINARY_DIR}"
    GYO_IMGUI_TEST_LATIN_FONT="${GYO_REPOSITORY_ROOT}/tests/common/text/fonts/GyoTextTestLatin.ttf"
    GYO_IMGUI_TEST_KANA_FONT="${GYO_REPOSITORY_ROOT}/tests/common/text/fonts/GyoTextTestKana.otf")
if(MSVC)
    target_compile_options(gyo_imgui_tests PRIVATE /W4 /permissive- /utf-8)
    target_compile_definitions(gyo_imgui_tests PRIVATE NOMINMAX)
else()
    target_compile_options(gyo_imgui_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
add_test(NAME imgui.product COMMAND gyo_imgui_tests)
set_tests_properties(imgui.product PROPERTIES LABELS "cpu" TIMEOUT 120 FAIL_REGULAR_EXPRESSION "test cases: +0 [|]")
