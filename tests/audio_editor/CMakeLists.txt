# The audio editor's command line: WAV reading, resampling and quantizing (conversion), trim and gain (edit), the
# registration in a content root (registration, export) and the commands. The converted clip is read back by the audio
# Module's sound loader, the catalogs by asset's ReadContent. The operations (shell) are called as the window and
# the command line call them.
set(_gyo_audio_editor_fixtures "${CMAKE_CURRENT_SOURCE_DIR}/fixtures")

add_executable(gyo_audio_editor_tests
    ConversionTests.cpp EditTests.cpp EditorTests.cpp ExportTests.cpp OperationsTests.cpp PreviewTests.cpp
    ProjectTests.cpp RegistrationTests.cpp TestMain.cpp)
target_link_libraries(gyo_audio_editor_tests PRIVATE
    gyo_audio_editor_core GYO::Audio GYO::Asset GYO::Json GYO::Window doctest::doctest)
target_compile_definitions(gyo_audio_editor_tests PRIVATE
    GYO_AUDIO_EDITOR_FIXTURES="${_gyo_audio_editor_fixtures}"
    GYO_AUDIO_EDITOR_WORK="${CMAKE_CURRENT_BINARY_DIR}/work"
    GYO_ASSET_CONTRACT_CATALOG="${GYO_REPOSITORY_ROOT}/tests/common/asset/contract/valid/unknown-members-kept/asset_catalog.json")
if(MSVC)
    target_compile_options(gyo_audio_editor_tests PRIVATE /W4 /permissive- /utf-8)
    target_compile_definitions(gyo_audio_editor_tests PRIVATE NOMINMAX)
else()
    target_compile_options(gyo_audio_editor_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
add_test(NAME gyo_audio_editor_tests COMMAND gyo_audio_editor_tests)
set_tests_properties(gyo_audio_editor_tests PROPERTIES LABELS "cpu" TIMEOUT 120)

add_test(NAME gyo_audio_editor.cli
    COMMAND ${CMAKE_COMMAND} "-DEDITOR=$<TARGET_FILE:gyo_audio_editor>"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/cli-work" "-DFIXTURES=${_gyo_audio_editor_fixtures}"
        "-DGUI=$<STREQUAL:${GYO_TOOL_VARIANT},gui>"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/CliTests.cmake")
set_tests_properties(gyo_audio_editor.cli PROPERTIES LABELS "cpu" TIMEOUT 120)

if(GYO_TOOL_VARIANT STREQUAL "gui")
    # The window without a backend: the editor's Product with world_imgui and imgui_render and no sdl_* unit.
    add_executable(gyo_audio_editor_gui_tests GuiTests.cpp TestMain.cpp)
    target_link_libraries(gyo_audio_editor_gui_tests PRIVATE
        gyo_audio_editor_gui GYO::ImguiToolWindow GYO::Camera GYO::Window GYO::Render GYO::RenderWorld GYO::WorldImgui GYO::ImguiRender
        gyo_test_support doctest::doctest)
    include("${GYO_REPOSITORY_ROOT}/plugins/imgui_tool_window/ToolProductUnits.cmake")
    gyo_tool_product_units(gyo_audio_editor_gui_tests)
    target_compile_definitions(gyo_audio_editor_gui_tests PRIVATE
        GYO_AUDIO_EDITOR_FIXTURES="${_gyo_audio_editor_fixtures}"
        GYO_AUDIO_EDITOR_WORK="${CMAKE_CURRENT_BINARY_DIR}/gui-work")
    if(MSVC)
        target_compile_options(gyo_audio_editor_gui_tests PRIVATE /W4 /permissive- /utf-8)
        target_compile_definitions(gyo_audio_editor_gui_tests PRIVATE NOMINMAX)
    else()
        target_compile_options(gyo_audio_editor_gui_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME gyo_audio_editor.gui COMMAND gyo_audio_editor_gui_tests)
    set_tests_properties(gyo_audio_editor.gui PROPERTIES LABELS "cpu" TIMEOUT 120
                         FAIL_REGULAR_EXPRESSION "test cases: +0 [|]")
endif()
