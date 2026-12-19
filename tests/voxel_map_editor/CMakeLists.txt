# The voxel map editor's headless part: gyo.voxel_grid, orientations and the box merge (grid), the chunked bake read
# back by the voxel_map Module and compared with master's golden map (map), the Goxel import (gox), the operations
# (shell) and the command line.
set(_gyo_voxel_map_editor_fixtures "${CMAKE_CURRENT_SOURCE_DIR}/fixtures")

add_executable(gyo_voxel_map_editor_tests GridTests.cpp MapTests.cpp GoxImportTests.cpp EditingTests.cpp ToolsTests.cpp
    OperationsTests.cpp VisibilityTests.cpp TestMain.cpp)
target_link_libraries(gyo_voxel_map_editor_tests PRIVATE gyo_voxel_map_editor_core GYO::VoxelMap GYO::Camera GYO::Transform
    doctest::doctest)
target_compile_definitions(gyo_voxel_map_editor_tests PRIVATE
    GYO_VOXEL_MAP_FIXTURES="${_gyo_voxel_map_editor_fixtures}"
    GYO_VOXEL_MAP_WORK="${CMAKE_CURRENT_BINARY_DIR}/work")
if(MSVC)
    target_compile_options(gyo_voxel_map_editor_tests PRIVATE /W4 /permissive- /utf-8)
    target_compile_definitions(gyo_voxel_map_editor_tests PRIVATE NOMINMAX)
else()
    target_compile_options(gyo_voxel_map_editor_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
add_test(NAME gyo_voxel_map_editor_tests COMMAND gyo_voxel_map_editor_tests)
set_tests_properties(gyo_voxel_map_editor_tests PROPERTIES LABELS "cpu" TIMEOUT 300)

add_test(NAME gyo_voxel_map_editor.cli
    COMMAND ${CMAKE_COMMAND} "-DEDITOR=$<TARGET_FILE:gyo_voxel_map_editor>"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/cli-work" "-DFIXTURES=${_gyo_voxel_map_editor_fixtures}"
        "-DGUI=$<STREQUAL:${GYO_TOOL_VARIANT},gui>"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/CliTests.cmake")
set_tests_properties(gyo_voxel_map_editor.cli PROPERTIES LABELS "cpu" TIMEOUT 300)

if(GYO_TOOL_VARIANT STREQUAL "gui")
    # The window without a backend: the editor's Product with world_imgui, imgui_render and mesh_render and no sdl_*
    # unit. The key table is read from the window's own source (src/gui).
    add_executable(gyo_voxel_map_editor_gui_tests GuiTests.cpp TestMain.cpp)
    target_include_directories(gyo_voxel_map_editor_gui_tests PRIVATE "${GYO_REPOSITORY_ROOT}/tools/voxel_map_editor/src")
    target_link_libraries(gyo_voxel_map_editor_gui_tests PRIVATE
        gyo_voxel_map_editor_gui GYO::ImguiToolWindow GYO::Camera GYO::Window GYO::Render GYO::RenderWorld GYO::WorldImgui
        GYO::ImguiRender GYO::Imgui gyo_test_support doctest::doctest)
    include("${GYO_REPOSITORY_ROOT}/plugins/imgui_tool_window/ToolProductUnits.cmake")
    gyo_tool_product_units(gyo_voxel_map_editor_gui_tests MODULES mesh_render)
    target_compile_definitions(gyo_voxel_map_editor_gui_tests PRIVATE
        GYO_VOXEL_MAP_FIXTURES="${_gyo_voxel_map_editor_fixtures}"
        GYO_VOXEL_MAP_WORK="${CMAKE_CURRENT_BINARY_DIR}/gui-work")
    if(MSVC)
        target_compile_options(gyo_voxel_map_editor_gui_tests PRIVATE /W4 /permissive- /utf-8)
        target_compile_definitions(gyo_voxel_map_editor_gui_tests PRIVATE NOMINMAX)
    else()
        target_compile_options(gyo_voxel_map_editor_gui_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME gyo_voxel_map_editor.gui COMMAND gyo_voxel_map_editor_gui_tests)
    set_tests_properties(gyo_voxel_map_editor.gui PROPERTIES LABELS "cpu" TIMEOUT 120
                         FAIL_REGULAR_EXPRESSION "test cases: +0 [|]")
endif()
