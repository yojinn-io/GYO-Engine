# The editor (tools/editor). The foundation: the contract with a game (contract/, whose examples the game's tests read
# too), a value's checks and a new thing's values, opening a project, asking the game's program (InspectProbe.cpp stands
# for it) and playing (PlayTests.cpp), saving and undo. The objects of a map (LevelTests.cpp) and what connects them
# (LinksTests.cpp) and takes them along (RoutesTests.cpp). The assets (AssetsTests.cpp). The game's data other than its maps (ChancesTests.cpp;
# RecordDescriptionTests.cpp and RecordsTests.cpp, contract/data; DocumentsTests.cpp; with a map, TogetherTests.cpp). What a
# window stands on (ViewTests.cpp), and in the gui variant the window (WindowTests.cpp; WindowGpuTests.cpp on a GPU). No
# game is linked.
add_executable(gyo_editor_tests AssetsTests.cpp BatchTests.cpp ChancesTests.cpp DescriptionTests.cpp DocumentsTests.cpp LevelTests.cpp LinksTests.cpp NewMapTests.cpp PlayTests.cpp ProjectTests.cpp RecordDescriptionTests.cpp RecordsTests.cpp RoutesTests.cpp SaveAllTests.cpp SavingTests.cpp TestMain.cpp TogetherTests.cpp ViewTests.cpp)
target_link_libraries(gyo_editor_tests PRIVATE gyo_editor_foundation_gui gyo_editor_assets gyo_editor_data gyo_editor_level gyo_voxel_map_terrain GYO::Audio GYO::Image GYO::Json GYO::Model doctest::doctest)
target_compile_definitions(gyo_editor_tests PRIVATE
    GYO_EDITOR_CONTRACT="${CMAKE_CURRENT_SOURCE_DIR}/contract"
    GYO_EDITOR_INSPECT_PROBE="$<TARGET_FILE:gyo_editor_inspect_probe>"
    GYO_EDITOR_WORDS="${GYO_REPOSITORY_ROOT}/tools/editor/foundation/words.json"
    GYO_EDITOR_WORK="${CMAKE_CURRENT_BINARY_DIR}/work")
# The description the game's program wrote, when there is one: without the game the editor and its other tests stand
# (AGENTS.md 1.8).
file(GLOB _gyo_editor_description CONFIGURE_DEPENDS "${GYO_REPOSITORY_ROOT}/games/object_fps_pvp/editor/description.json")
if(_gyo_editor_description)
    target_compile_definitions(gyo_editor_tests PRIVATE GYO_EDITOR_GAME_DESCRIPTION="${_gyo_editor_description}")
else()
    message(STATUS "gyo_editor_tests: the game has no editor/description.json; the case that reads it is left out")
endif()
add_executable(gyo_editor_inspect_probe InspectProbe.cpp)
target_compile_features(gyo_editor_inspect_probe PRIVATE cxx_std_20)
add_dependencies(gyo_editor_tests gyo_editor_inspect_probe)
set(_gyo_editor_test_targets gyo_editor_tests gyo_editor_inspect_probe)
if(GYO_TOOL_VARIANT STREQUAL "gui")
    # The window without a backend: the editor's Product with world_imgui, imgui_render and mesh_render and no sdl_* unit.
    add_executable(gyo_editor_window_tests TestMain.cpp WindowTests.cpp)
    target_link_libraries(gyo_editor_window_tests PRIVATE
        gyo_editor_window GYO::Audio GYO::Camera GYO::Input GYO::Render GYO::RenderWorld GYO::WorldImgui gyo_test_support doctest::doctest)
    include("${GYO_REPOSITORY_ROOT}/plugins/imgui_tool_window/ToolProductUnits.cmake")
    gyo_tool_product_units(gyo_editor_window_tests MODULES mesh_render)
    target_compile_definitions(gyo_editor_window_tests PRIVATE
        GYO_EDITOR_CONTRACT="${CMAKE_CURRENT_SOURCE_DIR}/contract"
        GYO_EDITOR_INSPECT_PROBE="$<TARGET_FILE:gyo_editor_inspect_probe>"
        GYO_EDITOR_WORK="${CMAKE_CURRENT_BINARY_DIR}/window-work")
    add_dependencies(gyo_editor_window_tests gyo_editor_inspect_probe)
    if(MSVC)
        # WindowTests.cpp exceeds MSVC's default section limit (C1128).
        target_compile_options(gyo_editor_window_tests PRIVATE /bigobj)
    endif()
    add_test(NAME gyo_editor_window_tests COMMAND gyo_editor_window_tests)
    set_tests_properties(gyo_editor_window_tests PROPERTIES LABELS "cpu" TIMEOUT 120)
    list(APPEND _gyo_editor_test_targets gyo_editor_window_tests)
    # The same Product drawn by sdl_gpu's device on a picture, through the adapter's interface as sdl_gpu's own tests: no
    # window. Label gpu: L1 runs it on Lavapipe and WARP, a machine with a GPU elsewhere.
    add_executable(gyo_editor_gpu_tests TestMain.cpp WindowGpuTests.cpp)
    target_link_libraries(gyo_editor_gpu_tests PRIVATE
        gyo_editor_window GYO::Camera GYO::Render GYO::RenderWorld GYO::SDLGPU GYO::WorldImgui gyo_sdl_unattended_assertions
        gyo_test_support doctest::doctest)
    target_include_directories(gyo_editor_gpu_tests PRIVATE "${GYO_REPOSITORY_ROOT}/plugins/sdl_gpu/src")
    gyo_tool_product_units(gyo_editor_gpu_tests MODULES mesh_render) # not the Plugin: it wants a window
    target_compile_definitions(gyo_editor_gpu_tests PRIVATE
        GYO_EDITOR_CONTRACT="${CMAKE_CURRENT_SOURCE_DIR}/contract"
        GYO_EDITOR_WORK="${CMAKE_CURRENT_BINARY_DIR}/gpu-work")
    add_test(NAME gyo_editor_gpu_tests COMMAND gyo_editor_gpu_tests)
    set_tests_properties(gyo_editor_gpu_tests PROPERTIES LABELS "gpu" TIMEOUT 120)
    list(APPEND _gyo_editor_test_targets gyo_editor_gpu_tests)
endif()
foreach(_target IN LISTS _gyo_editor_test_targets)
    if(MSVC)
        target_compile_options(${_target} PRIVATE /W4 /permissive- /utf-8)
        target_compile_definitions(${_target} PRIVATE NOMINMAX)
    else()
        target_compile_options(${_target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endforeach()
add_test(NAME gyo_editor_tests COMMAND gyo_editor_tests)
set_tests_properties(gyo_editor_tests PROPERTIES LABELS "cpu" TIMEOUT 120)

# The folder for somebody without the repository (tools/pack_editor.py).
find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_test(NAME gyo_editor.pack COMMAND "${Python3_EXECUTABLE}" -B -m unittest discover -s "${CMAKE_CURRENT_SOURCE_DIR}" -p "test_pack_editor.py" -v)
set_tests_properties(gyo_editor.pack PROPERTIES LABELS "cpu" TIMEOUT 60)
