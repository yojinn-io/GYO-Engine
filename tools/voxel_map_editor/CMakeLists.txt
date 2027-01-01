# The voxel map editor: a window (the gui variant, the default) and a command line in one executable; the cli variant
# has the command line only. The core is headless: the tool's own grid format gyo.voxel_grid, the editing model
# (EditSession, picking, the tools), the bake of a grid into the chunked map (gyo.voxel_map and gyo.voxel_region) and
# its rebake of the chunks an edit touched, the box and Goxel imports, the synthetic maps, and the bake of where a body
# can walk on a map (gyo.nav_mesh, through the Recast Plugin). The map's only validator is the voxel_map Module
# (GYO::VoxelMap), the navigation data's the navigation Module: the tool writes, the Module reads back. Files go
# through engine/io, JSON through the json Module, PNG through the image Module; no window, no ImGui, no game. The
# operations (the shell Module's table) are the core's: the command line, the window and tests call them.
# The grid and the map it is baked into are a library of their own, which the editor of a game links too.
add_subdirectory(terrain)
add_library(gyo_voxel_map_editor_core STATIC
    src/BoxImport.cpp
    src/Document.cpp
    src/Editing.cpp
    src/GoxImport.cpp
    src/NavBake.cpp
    src/NavCells.cpp
    src/NavFiles.cpp
    src/NavFloors.cpp
    src/NavSeams.cpp
    src/NavSource.cpp
    src/NavTexts.cpp
    src/NavTiles.cpp
    src/Operations.cpp
    src/Synthetic.cpp
    src/Tools.cpp
    src/Visibility.cpp
)
target_include_directories(gyo_voxel_map_editor_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_features(gyo_voxel_map_editor_core PUBLIC cxx_std_20)
target_link_libraries(gyo_voxel_map_editor_core
    PUBLIC gyo_voxel_map_terrain GYO::Base GYO::Math GYO::VoxelMap GYO::Navigation GYO::Shell GYO::Json
    PRIVATE GYO::IO GYO::Image GYO::Asset GYO::Recast
)
# The Recast Plugin has no unit a product carries: the bake links it, so the build has to add it.
gyo_request_plugins(recast)

add_executable(gyo_voxel_map_editor src/Main.cpp)
target_compile_features(gyo_voxel_map_editor PRIVATE cxx_std_20)
# The UTF-8 command line and console come from the OS layer.
target_link_libraries(gyo_voxel_map_editor PRIVATE gyo_voxel_map_editor_core GYO::OS GYO::Json)
set(_gyo_voxel_map_editor_targets gyo_voxel_map_editor_core gyo_voxel_map_editor)
if(GYO_TOOL_VARIANT STREQUAL "gui")
    # The window (plugins/imgui's README): the editor's Systems on world_imgui in imgui_tool_window's Product, the preview a
    # 3D camera drawing the chunks' Mesh3ds into a render target (mesh_render in the render World). The library has no
    # backend; the executable carries sdl_window and sdl_gpu, the GUI test none (tests/voxel_map_editor).
    add_library(gyo_voxel_map_editor_gui STATIC
        src/gui/ChunkModel.cpp
        src/gui/EditorWindow.cpp
        src/gui/OrbitView.cpp
        src/gui/Shortcuts.cpp
    )
    target_include_directories(gyo_voxel_map_editor_gui PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
    target_link_libraries(gyo_voxel_map_editor_gui
        PUBLIC gyo_voxel_map_editor_core GYO::Orchestration GYO::Imgui GYO::Camera GYO::Transform GYO::Kernel
        PRIVATE GYO::ImguiToolWindow GYO::Render GYO::Model GYO::Image GYO::Window)
    target_sources(gyo_voxel_map_editor PRIVATE src/gui/RunEditor.cpp)
    target_compile_definitions(gyo_voxel_map_editor PRIVATE GYO_VOXEL_MAP_EDITOR_GUI=1)
    target_link_libraries(gyo_voxel_map_editor PRIVATE gyo_voxel_map_editor_gui)
    include("${GYO_REPOSITORY_ROOT}/plugins/imgui_tool_window/ToolProductUnits.cmake")
    gyo_tool_product_units(gyo_voxel_map_editor MODULES mesh_render PLUGINS sdl_window sdl_gpu)
    list(APPEND _gyo_voxel_map_editor_targets gyo_voxel_map_editor_gui)
endif()
gyo_tool_install_target(TARGET gyo_voxel_map_editor ROLE main)

foreach(_target IN LISTS _gyo_voxel_map_editor_targets)
    if(MSVC)
        target_compile_options(${_target} PRIVATE /W4 /permissive- /utf-8)
        target_compile_definitions(${_target} PRIVATE NOMINMAX)
    else()
        target_compile_options(${_target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endforeach()
