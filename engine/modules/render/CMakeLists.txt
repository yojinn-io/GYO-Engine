# The render Module (docs/architecture/target/v2/render.zh-Hant.md; Design Invariants RD-1 to RD-4): what a renderer
# is asked to draw, as data (RenderCommands, RenderTextures), the neutral arithmetic of a 2D pass and the shaders'
# HLSL sources and ABI. No SDL, no GPU object, no backend interface (SDL declaration, B'): a backend Plugin reads the
# data and compiles the sources. A library, in no World (library_only in config/modules.csv).
add_library(gyo_render STATIC
    src/Bloom.cpp
    src/Compose.cpp
    src/Effects.cpp
    src/Environment.cpp
    src/Lights.cpp
    src/Material.cpp
    src/MaterialLoader.cpp
    src/Pipeline2d.cpp
    src/Pipeline3d.cpp
    src/Prepass.cpp
    src/Render.cpp
    src/RenderTargetCache.cpp
    src/RenderTargets.cpp
    src/Shadows.cpp
    src/ShaderLoader.cpp
    src/StandardMaterial.cpp
)
add_library(GYO::Render ALIAS gyo_render)

target_include_directories(gyo_render PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

# Links to core, ecs and orchestration are written here; links to other Modules come from config/modules.csv (O-6).
target_link_libraries(gyo_render PUBLIC GYO::Base GYO::Kernel GYO::Math)
gyo_link_registered_dependencies(render)
target_compile_features(gyo_render PUBLIC cxx_std_20)
if(MSVC)
    target_compile_options(gyo_render PRIVATE /W4 /permissive-)
else()
    target_compile_options(gyo_render PRIVATE -Wall -Wextra -Wpedantic)
endif()

# The shaders' sources, for a backend's shader tool: GYO_RENDER_SHADER_DIR names the directory.
set_property(TARGET gyo_render PROPERTY GYO_RENDER_SHADER_DIR "${CMAKE_CURRENT_SOURCE_DIR}/shaders")
# A game's shader is a catalog entry of type "shader" whose HLSL has no runtime loader: a product listing one must carry
# a processor for it (a backend registers one: sdl_gpu's shader tool), else its assembly fails rather than deploy the
# source (render-pipeline declaration 18.3 point 1; asset.zh-Hant.md section 10).
gyo_require_content_processor(TYPE shader FROM hlsl)

# The environment-light processor, render.ibl (C declaration 4.3 point 6; Q-C3-1 A): a recipe ("image"/"ibl") baked from
# its HDR sky into a cube ("image"/"ktx2"), on the build machine (tools/ibl/IblBake.hpp). Its library, linked by the tool
# and the tests, and the tool; image's HDR decoder (GYO::ImageHdr) only here. The library takes the Modules it uses
# (image, json, asset) through render's own register row (gyo_render's public links, O-6), none written here.
find_package(Threads REQUIRED)
add_library(gyo_render_ibl STATIC tools/ibl/IblBake.cpp)
target_include_directories(gyo_render_ibl PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/tools/ibl)
target_compile_features(gyo_render_ibl PUBLIC cxx_std_20)
target_link_libraries(gyo_render_ibl PUBLIC gyo_render GYO::ImageHdr GYO::Base PRIVATE Threads::Threads)
# The tool runs on the build machine; a cross build is given one built for it.
set(GYO_IBL_TOOL_EXECUTABLE "" CACHE FILEPATH "An existing native environment-light tool (needed when cross compiling)")
if(GYO_IBL_TOOL_EXECUTABLE)
    if(NOT EXISTS "${GYO_IBL_TOOL_EXECUTABLE}")
        message(FATAL_ERROR "GYO_IBL_TOOL_EXECUTABLE does not exist: ${GYO_IBL_TOOL_EXECUTABLE}")
    endif()
    set(gyo_ibl_tool "${GYO_IBL_TOOL_EXECUTABLE}")
    set(gyo_ibl_tool_dependency "${GYO_IBL_TOOL_EXECUTABLE}")
else()
    if(CMAKE_CROSSCOMPILING)
        message(FATAL_ERROR "Cross compiling render needs GYO_IBL_TOOL_EXECUTABLE built for the host")
    endif()
    add_executable(gyo_ibl_tool tools/ibl/IblTool.cpp)
    target_link_libraries(gyo_ibl_tool PRIVATE gyo_render_ibl GYO::IO GYO::OS)
    set(gyo_ibl_tool "$<TARGET_FILE:gyo_ibl_tool>")
    set(gyo_ibl_tool_dependency gyo_ibl_tool)
endif()
foreach(target gyo_render_ibl gyo_ibl_tool)
    if(NOT TARGET ${target})
        continue()
    endif()
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /permissive-)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endforeach()
# render is a library in no World, so the unit that carries a sky is the one that extracts it: products carrying
# mesh_render use the processor. A recipe has no runtime loader.
gyo_register_content_processor(NAME render.ibl VERSION 1 UNIT mesh_render TYPE image FROM ibl TO ktx2
    COMMAND "${gyo_ibl_tool}" --process
    DEPENDS ${gyo_ibl_tool_dependency})
gyo_require_content_processor(TYPE image FROM ibl)
