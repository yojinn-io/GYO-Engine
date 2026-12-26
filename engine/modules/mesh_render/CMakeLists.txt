# mesh_render (docs/architecture/target/v2/render.zh-Hant.md, section 8; Bevy's bevy_pbr meshes): extracts Mesh3ds,
# keeps their model meshes as retained meshes, skins on the CPU and queues one 3D pass per 3D camera.
add_library(gyo_mesh_render STATIC
    src/MeshRenderModule.cpp
)
add_library(GYO::MeshRender ALIAS gyo_mesh_render)

target_include_directories(gyo_mesh_render PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

# Links to core, ecs and orchestration are written here; links to other Modules come from config/modules.csv (O-6).
target_link_libraries(gyo_mesh_render PUBLIC GYO::Base GYO::Kernel GYO::Orchestration)
gyo_link_registered_dependencies(mesh_render)
target_compile_features(gyo_mesh_render PUBLIC cxx_std_20)
if(MSVC)
    target_compile_options(gyo_mesh_render PRIVATE /W4 /permissive-)
else()
    target_compile_options(gyo_mesh_render PRIVATE -Wall -Wextra -Wpedantic)
endif()

# render's environment-light processor, render.ibl (C declaration 4.3 point 6, 4.8 S2 A): its program is render's
# (tools/ibl, the owner of the cube and its filtering), made and registered here, by the unit that extracts the sky, so
# products carrying mesh_render use it and a build without mesh_render needs no host tool. The tool runs on the build
# machine; a cross build is given one built for it.
set(GYO_IBL_TOOL_EXECUTABLE "" CACHE FILEPATH "An existing native environment-light tool (needed when cross compiling)")
if(GYO_IBL_TOOL_EXECUTABLE)
    if(NOT EXISTS "${GYO_IBL_TOOL_EXECUTABLE}")
        message(FATAL_ERROR "GYO_IBL_TOOL_EXECUTABLE does not exist: ${GYO_IBL_TOOL_EXECUTABLE}")
    endif()
    set(gyo_ibl_tool "${GYO_IBL_TOOL_EXECUTABLE}")
    set(gyo_ibl_tool_dependency "${GYO_IBL_TOOL_EXECUTABLE}")
else()
    if(CMAKE_CROSSCOMPILING)
        message(FATAL_ERROR "Cross compiling mesh_render needs GYO_IBL_TOOL_EXECUTABLE built for the host")
    endif()
    get_target_property(gyo_render_ibl_dir gyo_render_ibl SOURCE_DIR)
    add_executable(gyo_ibl_tool "${gyo_render_ibl_dir}/tools/ibl/IblTool.cpp")
    target_link_libraries(gyo_ibl_tool PRIVATE gyo_render_ibl GYO::IO GYO::OS)
    if(MSVC)
        target_compile_options(gyo_ibl_tool PRIVATE /W4 /permissive-)
    else()
        target_compile_options(gyo_ibl_tool PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    set(gyo_ibl_tool "$<TARGET_FILE:gyo_ibl_tool>")
    set(gyo_ibl_tool_dependency gyo_ibl_tool)
endif()
gyo_register_content_processor(NAME render.ibl VERSION 1 UNIT mesh_render TYPE image FROM ibl TO ktx2
    COMMAND "${gyo_ibl_tool}" --process
    DEPENDS ${gyo_ibl_tool_dependency})
