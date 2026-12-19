# Tests of boot_logo (docs/architecture/target/v2/boot-logo.zh-Hant.md): what the World that draws is asked to draw.
# Data only: no backend, no GPU.
add_executable(gyo_boot_logo_tests BootLogoTests.cpp)
target_link_libraries(gyo_boot_logo_tests PRIVATE GYO::BootLogo GYO::RenderWorld GYO::WorldTime GYO::WorldAsset GYO::Camera
    GYO::Transform GYO::EntityIds GYO::Image GYO::Asset doctest::doctest)
target_compile_definitions(gyo_boot_logo_tests PRIVATE
    GYO_BOOT_LOGO_PNG="${GYO_REPOSITORY_ROOT}/engine/modules/boot_logo/assets/gyo_boot_logo.png"
    GYO_BOOT_LOGO_CONTENT="${CMAKE_CURRENT_SOURCE_DIR}/content")
if(MSVC)
    target_compile_options(gyo_boot_logo_tests PRIVATE /W4 /permissive- /utf-8)
    target_compile_definitions(gyo_boot_logo_tests PRIVATE NOMINMAX)
else()
    target_compile_options(gyo_boot_logo_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
add_test(NAME boot_logo.module COMMAND gyo_boot_logo_tests)
set_tests_properties(boot_logo.module PROPERTIES LABELS "cpu" TIMEOUT 60 FAIL_REGULAR_EXPRESSION "test cases: +0 [|]")
