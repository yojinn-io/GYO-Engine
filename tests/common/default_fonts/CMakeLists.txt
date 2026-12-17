# Tests of default_fonts and world_default_fonts (docs/architecture/target/v2/default-fonts.zh-Hant.md): the engine's
# fonts inside the program, and a World's UiText laying out with them. Data only: no backend, no GPU. The units come
# from the real register (gyo_product_units), so world_default_fonts is carried as config/modules.csv says.
add_executable(gyo_default_fonts_tests DefaultFontsTests.cpp)
gyo_product_units(gyo_default_fonts_tests MODULES world_picking world_ui)
target_link_libraries(gyo_default_fonts_tests PRIVATE GYO::DefaultFonts GYO::WorldDefaultFonts GYO::Ui GYO::Text GYO::Asset
    doctest::doctest)
target_compile_definitions(gyo_default_fonts_tests PRIVATE
    GYO_DEFAULT_FONTS_TEST_LATIN_FONT="${GYO_REPOSITORY_ROOT}/tests/common/text/fonts/GyoTextTestLatin.ttf")
if(MSVC)
    target_compile_options(gyo_default_fonts_tests PRIVATE /W4 /permissive- /utf-8)
    target_compile_definitions(gyo_default_fonts_tests PRIVATE NOMINMAX)
else()
    target_compile_options(gyo_default_fonts_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
add_test(NAME default_fonts.module COMMAND gyo_default_fonts_tests "--test-case=default_fonts:*")
set_tests_properties(default_fonts.module PROPERTIES LABELS "cpu" TIMEOUT 60 FAIL_REGULAR_EXPRESSION "test cases: +0 [|]")
