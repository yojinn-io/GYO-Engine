# Tests of the cvtt Plugin (docs/architecture/target/v2/cvtt.zh-Hant.md). They come and go with the Plugin's row
# (SDL-2). The processing and the unit in C++; the tool's command line in Python, on the PNGs make_tool_inputs.py wrote.
add_executable(gyo_cvtt_tests TextureProcessTests.cpp)
gyo_product_units(gyo_cvtt_tests PLUGINS cvtt)
target_link_libraries(gyo_cvtt_tests PRIVATE gyo_cvtt_texture doctest::doctest)
if(MSVC)
    target_compile_options(gyo_cvtt_tests PRIVATE /W4 /permissive-)
    target_compile_definitions(gyo_cvtt_tests PRIVATE NOMINMAX)
else()
    target_compile_options(gyo_cvtt_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
add_test(NAME cvtt.texture COMMAND gyo_cvtt_tests)

if(TARGET gyo_cvtt_texture_tool)
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    add_test(NAME cvtt.texture_tool
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/test_texture_tool.py" $<TARGET_FILE:gyo_cvtt_texture_tool>
                "${CMAKE_CURRENT_SOURCE_DIR}/gradient_16x8.png" "${CMAKE_CURRENT_SOURCE_DIR}/gradient_6x8.png")
endif()
set_tests_properties(cvtt.texture PROPERTIES LABELS "cpu" TIMEOUT 120)
if(TEST cvtt.texture_tool)
    set_tests_properties(cvtt.texture_tool PROPERTIES LABELS "cpu" TIMEOUT 120)
endif()
