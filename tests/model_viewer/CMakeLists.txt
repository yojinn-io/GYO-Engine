# The model viewer's document (gyo.model_events), its paths, editing with undo, playback, the sounds' timing and the
# command line. Models are the fixture FBX read by the model Module's loader; nothing reads a catalog.
set(_gyo_model_viewer_fixtures "${CMAKE_CURRENT_SOURCE_DIR}/fixtures")

add_executable(gyo_model_viewer_tests
    DocumentTests.cpp EditingTests.cpp OperationsTests.cpp PlaybackTests.cpp ReferenceTests.cpp SoundTests.cpp TestMain.cpp)
target_link_libraries(gyo_model_viewer_tests PRIVATE gyo_model_viewer_core GYO::Model GYO::Audio doctest::doctest)
target_compile_definitions(gyo_model_viewer_tests PRIVATE
    GYO_MODEL_VIEWER_FIXTURES="${_gyo_model_viewer_fixtures}"
    GYO_MODEL_VIEWER_WORK="${CMAKE_CURRENT_BINARY_DIR}/work")
if(MSVC)
    target_compile_options(gyo_model_viewer_tests PRIVATE /W4 /permissive- /utf-8)
    target_compile_definitions(gyo_model_viewer_tests PRIVATE NOMINMAX)
else()
    target_compile_options(gyo_model_viewer_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
add_test(NAME gyo_model_viewer_tests COMMAND gyo_model_viewer_tests)
set_tests_properties(gyo_model_viewer_tests PROPERTIES LABELS "cpu" TIMEOUT 120)

add_test(NAME gyo_model_viewer.cli
    COMMAND ${CMAKE_COMMAND} "-DVIEWER=$<TARGET_FILE:gyo_model_viewer>"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/cli-work" "-DFIXTURES=${_gyo_model_viewer_fixtures}"
        "-DGUI=$<STREQUAL:${GYO_TOOL_VARIANT},gui>"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/CliTests.cmake")
set_tests_properties(gyo_model_viewer.cli PROPERTIES LABELS "cpu" TIMEOUT 120)

if(GYO_TOOL_VARIANT STREQUAL "gui")
    # The window without a backend: the viewer's Product with world_imgui, imgui_render and mesh_render and no sdl_*
    # unit.
    add_executable(gyo_model_viewer_gui_tests GuiTests.cpp TestMain.cpp)
    target_link_libraries(gyo_model_viewer_gui_tests PRIVATE
        gyo_model_viewer_gui GYO::ImguiToolWindow GYO::Camera GYO::Window GYO::Render GYO::RenderWorld GYO::WorldImgui
        GYO::ImguiRender gyo_test_support doctest::doctest)
    include("${GYO_REPOSITORY_ROOT}/plugins/imgui_tool_window/ToolProductUnits.cmake")
    gyo_tool_product_units(gyo_model_viewer_gui_tests MODULES mesh_render)
    # The window's state, as the window's operations change it (src/gui/ViewerAccess.hpp).
    target_include_directories(gyo_model_viewer_gui_tests PRIVATE "${GYO_REPOSITORY_ROOT}/tools/model_viewer/src")
    target_compile_definitions(gyo_model_viewer_gui_tests PRIVATE
        GYO_MODEL_VIEWER_FIXTURES="${_gyo_model_viewer_fixtures}"
        GYO_MODEL_VIEWER_WORK="${CMAKE_CURRENT_BINARY_DIR}/gui-work")
    if(MSVC)
        target_compile_options(gyo_model_viewer_gui_tests PRIVATE /W4 /permissive- /utf-8)
        target_compile_definitions(gyo_model_viewer_gui_tests PRIVATE NOMINMAX)
    else()
        target_compile_options(gyo_model_viewer_gui_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME gyo_model_viewer.gui COMMAND gyo_model_viewer_gui_tests)
    set_tests_properties(gyo_model_viewer.gui PROPERTIES LABELS "cpu" TIMEOUT 120
                         FAIL_REGULAR_EXPRESSION "test cases: +0 [|]")
endif()
