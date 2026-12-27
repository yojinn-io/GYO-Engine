# sdl_gpu (config/plugins.csv; docs/architecture/target/v2/sdl.zh-Hant.md, "sdl_gpu"): draws render's RenderCommands
# on the window through SDL_GPU. SDL3 is linked PRIVATE and only src/adapters/sdl/ and tests/adapters/sdl/ include
# SDL3/ (Design Invariant SDL-1).
#
# The shaders: render's HLSL (the GYO_RENDER_SHADER_DIR of GYO::Render) is compiled at build time by sdl_gpu's shader
# tool (shader_tool/, a separate host build) to this platform's formats and written into a generated source that the
# library embeds (src/EmbeddedShaders.hpp). The same host-build arrangement as master's GyoShaders.cmake.
include(ExternalProject)

set(GYO_SHADER_TOOL_EXECUTABLE "" CACHE FILEPATH "An existing native sdl_gpu shader tool (needed when cross compiling)")
set(GYO_SHADER_HOST_BUILD_DIR "${CMAKE_BINARY_DIR}/host-tools" CACHE PATH "The shader tool's own host build directory")
# AUTO: what SDL_GPU uses on the target system (Windows: Direct3D 12 or Vulkan; Linux: Vulkan; macOS: Metal).
set(GYO_SHADER_FORMATS "AUTO" CACHE STRING "Shader formats sdl_gpu embeds: AUTO or a list of spirv, dxil, metallib")

if(GYO_SHADER_TOOL_EXECUTABLE)
    if(NOT EXISTS "${GYO_SHADER_TOOL_EXECUTABLE}")
        message(FATAL_ERROR "GYO_SHADER_TOOL_EXECUTABLE does not exist: ${GYO_SHADER_TOOL_EXECUTABLE}")
    endif()
    set(gyo_shader_tool "${GYO_SHADER_TOOL_EXECUTABLE}")
    set(gyo_shader_tool_dependency "${GYO_SHADER_TOOL_EXECUTABLE}")
else()
    if(CMAKE_CROSSCOMPILING)
        message(FATAL_ERROR "Cross compiling sdl_gpu needs GYO_SHADER_TOOL_EXECUTABLE built for the host")
    endif()
    if(CMAKE_HOST_WIN32)
        set(gyo_shader_tool "${GYO_SHADER_HOST_BUILD_DIR}/bin/gyo_sdl_gpu_shader_tool.exe")
    else()
        set(gyo_shader_tool "${GYO_SHADER_HOST_BUILD_DIR}/bin/gyo_sdl_gpu_shader_tool")
    endif()
    get_target_property(gyo_render_shader_dir GYO::Render GYO_RENDER_SHADER_DIR)
    # The tool reads a catalog entry's settings with the repository's pinned yyjson (third_party/yyjson).
    get_target_property(gyo_yyjson_sources gyo_yyjson SOURCES)
    list(FILTER gyo_yyjson_sources INCLUDE REGEX "yyjson\\.c$")
    set(host_args -DCMAKE_BUILD_TYPE=Release "-DBUILD_TESTING=${BUILD_TESTING}" "-DGYO_RENDER_SHADER_DIR=${gyo_render_shader_dir}"
                  "-DGYO_YYJSON_SOURCE=${gyo_yyjson_sources}")
    # IDE profiles often pick compilers and Ninja by absolute path without exporting CC/CXX: ExternalProject inherits
    # the generator, not these cache values. Native host tools only (cross builds stop above): no target toolchain
    # file, sysroot or compile flags are forwarded.
    foreach(host_tool CMAKE_C_COMPILER CMAKE_CXX_COMPILER CMAKE_MAKE_PROGRAM)
        if(DEFINED ${host_tool} AND NOT "${${host_tool}}" STREQUAL "")
            list(APPEND host_args "-D${host_tool}:FILEPATH=${${host_tool}}")
        endif()
    endforeach()
    # An x86_64 target built on an arm64 Mac still builds and runs one native tool.
    if(CMAKE_HOST_APPLE)
        list(APPEND host_args "-DCMAKE_OSX_ARCHITECTURES:STRING=${CMAKE_HOST_SYSTEM_PROCESSOR}")
    endif()
    # Source caches given explicitly are reused; target binaries are never shared with the host build.
    foreach(dependency SDL3 GYO_SPIRVCROSS GYO_SHADERCROSS GYO_DXC GYO_DXC_SOURCE)
        if(FETCHCONTENT_SOURCE_DIR_${dependency})
            list(APPEND host_args "-DFETCHCONTENT_SOURCE_DIR_${dependency}=${FETCHCONTENT_SOURCE_DIR_${dependency}}")
        endif()
    endforeach()
    # The name gyo_shader_host_tools is what the build layer reports in gyo-build.json (shader_host_tools) and CI
    # caches the host build for.
    # The host build installs nothing (INSTALL_COMMAND ""); take CMake's behaviour of setting its install prefix to
    # <INSTALL_DIR> rather than leave the policy unset.
    if(POLICY CMP0225)
        cmake_policy(SET CMP0225 NEW)
    endif()
    ExternalProject_Add(gyo_shader_host_tools
        SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/shader_tool"
        BINARY_DIR "${GYO_SHADER_HOST_BUILD_DIR}"
        CMAKE_ARGS ${host_args}
        BUILD_COMMAND ${CMAKE_COMMAND} --build <BINARY_DIR> --config Release --target gyo_sdl_gpu_shader_tool
        BUILD_BYPRODUCTS "${gyo_shader_tool}"
        BUILD_ALWAYS TRUE
        INSTALL_COMMAND ""
        USES_TERMINAL_CONFIGURE TRUE USES_TERMINAL_BUILD TRUE)
    set(gyo_shader_tool_dependency gyo_shader_host_tools)
endif()

set(gyo_shader_formats ${GYO_SHADER_FORMATS})
if(gyo_shader_formats STREQUAL "AUTO")
    if(CMAKE_SYSTEM_NAME STREQUAL "Windows")
        set(gyo_shader_formats dxil spirv)
    elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        set(gyo_shader_formats spirv)
    elseif(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
        set(gyo_shader_formats metallib)
    else()
        message(FATAL_ERROR "No AUTO shader formats for ${CMAKE_SYSTEM_NAME}")
    endif()
endif()
# The Metal tools' arguments; each call of the tool gives its own --work directory (tests/ compiles its own shaders).
set(gyo_metal_args)
if("metallib" IN_LIST gyo_shader_formats)
    if(NOT CMAKE_HOST_APPLE)
        message(FATAL_ERROR "Metal libraries need a macOS host and Apple's Metal tools")
    endif()
    find_program(GYO_XCRUN_EXECUTABLE xcrun REQUIRED)
    list(APPEND gyo_metal_args --xcrun "${GYO_XCRUN_EXECUTABLE}")
    # Without a deployment target the library is for the SDK's own macOS version.
    if(CMAKE_OSX_DEPLOYMENT_TARGET)
        list(APPEND gyo_metal_args --deployment-target "${CMAKE_OSX_DEPLOYMENT_TARGET}")
    endif()
endif()
string(JOIN "," gyo_shader_format_list ${gyo_shader_formats})

get_target_property(gyo_render_shader_dir GYO::Render GYO_RENDER_SHADER_DIR)
# The tonemapping methods' values and the lights' limits are one list each for C++ and HLSL, in render's include
# directory (TonemappingMethods.h, LightingLimits.h, ViewTextures.h).
file(GLOB gyo_render_shader_sources CONFIGURE_DEPENDS "${gyo_render_shader_dir}/*.hlsl" "${gyo_render_shader_dir}/*.hlsli"
     "${gyo_render_shader_dir}/../include/engine/render/TonemappingMethods.h"
     "${gyo_render_shader_dir}/../include/engine/render/LightingLimits.h"
     "${gyo_render_shader_dir}/../include/engine/render/ViewTextures.h")
set(gyo_embedded_shaders "${CMAKE_CURRENT_BINARY_DIR}/generated/EmbeddedShaders.cpp")
file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/generated")
add_custom_command(OUTPUT "${gyo_embedded_shaders}"
    COMMAND "${gyo_shader_tool}" --output "${gyo_embedded_shaders}" --include "${gyo_render_shader_dir}"
            --formats "${gyo_shader_format_list}" ${gyo_metal_args} --work "${CMAKE_CURRENT_BINARY_DIR}/shaders"
            --shader pass2d.vert vertex "${gyo_render_shader_dir}/pass2d.vert.hlsl"
            --shader pass2d.frag fragment "${gyo_render_shader_dir}/pass2d.frag.hlsl"
            --shader mesh3d.vert vertex "${gyo_render_shader_dir}/mesh3d.vert.hlsl"
            --shader mesh3d.frag fragment "${gyo_render_shader_dir}/mesh3d.frag.hlsl"
            --shader depth.vert vertex "${gyo_render_shader_dir}/depth.vert.hlsl"
            --shader depth.frag fragment "${gyo_render_shader_dir}/depth.frag.hlsl"
            --shader fullscreen.vert vertex "${gyo_render_shader_dir}/fullscreen.vert.hlsl"
            --shader skybox.vert vertex "${gyo_render_shader_dir}/skybox.vert.hlsl"
            --shader skybox.frag fragment "${gyo_render_shader_dir}/skybox.frag.hlsl"
            --shader skybox_linear.frag fragment "${gyo_render_shader_dir}/skybox_linear.frag.hlsl"
            --shader particle_billboard.vert vertex "${gyo_render_shader_dir}/particle_billboard.vert.hlsl"
            --shader particle_velocity.vert vertex "${gyo_render_shader_dir}/particle_velocity.vert.hlsl"
            --shader trail.vert vertex "${gyo_render_shader_dir}/trail.vert.hlsl"
            --shader pass2d_linear.frag fragment "${gyo_render_shader_dir}/pass2d_linear.frag.hlsl"
            --shader mesh3d_linear.frag fragment "${gyo_render_shader_dir}/mesh3d_linear.frag.hlsl"
            --shader tonemapping.frag fragment "${gyo_render_shader_dir}/tonemapping.frag.hlsl"
            --shader copy.frag fragment "${gyo_render_shader_dir}/copy.frag.hlsl"
            --shader output_linear.frag fragment "${gyo_render_shader_dir}/output_linear.frag.hlsl"
            --shader fxaa.frag fragment "${gyo_render_shader_dir}/fxaa.frag.hlsl"
            --shader bloom_downsample.frag fragment "${gyo_render_shader_dir}/bloom_downsample.frag.hlsl"
            --shader bloom_upsample.frag fragment "${gyo_render_shader_dir}/bloom_upsample.frag.hlsl"
            --shader standard.frag fragment "${gyo_render_shader_dir}/standard.frag.hlsl"
            --shader standard_linear.frag fragment "${gyo_render_shader_dir}/standard_linear.frag.hlsl"
            --shader standard_unlit.frag fragment "${gyo_render_shader_dir}/standard_unlit.frag.hlsl"
            --shader standard_unlit_linear.frag fragment "${gyo_render_shader_dir}/standard_unlit_linear.frag.hlsl"
            --shader standard_decal.frag fragment "${gyo_render_shader_dir}/standard_decal.frag.hlsl"
            --shader standard_decal_linear.frag fragment "${gyo_render_shader_dir}/standard_decal_linear.frag.hlsl"
            --shader standard_unlit_decal.frag fragment "${gyo_render_shader_dir}/standard_unlit_decal.frag.hlsl"
            --shader standard_unlit_decal_linear.frag fragment "${gyo_render_shader_dir}/standard_unlit_decal_linear.frag.hlsl"
            --shader prepass_normal.frag fragment "${gyo_render_shader_dir}/prepass_normal.frag.hlsl"
            --shader mesh3d_dither.vert vertex "${gyo_render_shader_dir}/mesh3d_dither.vert.hlsl"
            --shader mesh3d_dither.frag fragment "${gyo_render_shader_dir}/mesh3d_dither.frag.hlsl"
            --shader mesh3d_linear_dither.frag fragment "${gyo_render_shader_dir}/mesh3d_linear_dither.frag.hlsl"
            --shader screen_texture.frag fragment "${gyo_render_shader_dir}/screen_texture.frag.hlsl"
            --shader screen_texture_linear.frag fragment "${gyo_render_shader_dir}/screen_texture_linear.frag.hlsl"
            --shader screen_texture_dither.frag fragment "${gyo_render_shader_dir}/screen_texture_dither.frag.hlsl"
            --shader screen_texture_linear_dither.frag fragment "${gyo_render_shader_dir}/screen_texture_linear_dither.frag.hlsl"
            --shader standard_dither.frag fragment "${gyo_render_shader_dir}/standard_dither.frag.hlsl"
            --shader standard_linear_dither.frag fragment "${gyo_render_shader_dir}/standard_linear_dither.frag.hlsl"
            --shader standard_unlit_dither.frag fragment "${gyo_render_shader_dir}/standard_unlit_dither.frag.hlsl"
            --shader standard_unlit_linear_dither.frag fragment "${gyo_render_shader_dir}/standard_unlit_linear_dither.frag.hlsl"
            --shader depth_dither.frag fragment "${gyo_render_shader_dir}/depth_dither.frag.hlsl"
            --shader prepass_normal_dither.frag fragment "${gyo_render_shader_dir}/prepass_normal_dither.frag.hlsl"
            --shader prepass_motion.vert vertex "${gyo_render_shader_dir}/prepass_motion.vert.hlsl"
            --shader prepass_motion_dither.vert vertex "${gyo_render_shader_dir}/prepass_motion_dither.vert.hlsl"
            --shader prepass_motion.frag fragment "${gyo_render_shader_dir}/prepass_motion.frag.hlsl"
            --shader prepass_motion_dither.frag fragment "${gyo_render_shader_dir}/prepass_motion_dither.frag.hlsl"
            --shader prepass_motion_static.frag fragment "${gyo_render_shader_dir}/prepass_motion_static.frag.hlsl"
            --shader prepass_motion_static_dither.frag fragment "${gyo_render_shader_dir}/prepass_motion_static_dither.frag.hlsl"
            --shader prepass_normal_motion.frag fragment "${gyo_render_shader_dir}/prepass_normal_motion.frag.hlsl"
            --shader prepass_normal_motion_dither.frag fragment "${gyo_render_shader_dir}/prepass_normal_motion_dither.frag.hlsl"
            --shader prepass_normal_motion_static.frag fragment "${gyo_render_shader_dir}/prepass_normal_motion_static.frag.hlsl"
            --shader prepass_normal_motion_static_dither.frag fragment "${gyo_render_shader_dir}/prepass_normal_motion_static_dither.frag.hlsl"
            --shader taa.frag fragment "${gyo_render_shader_dir}/taa.frag.hlsl"
            --shader dof_gaussian.frag fragment "${gyo_render_shader_dir}/dof_gaussian.frag.hlsl"
            --shader dof_bokeh_first.frag fragment "${gyo_render_shader_dir}/dof_bokeh_first.frag.hlsl"
            --shader dof_bokeh_second.frag fragment "${gyo_render_shader_dir}/dof_bokeh_second.frag.hlsl"
            --shader motion_blur.frag fragment "${gyo_render_shader_dir}/motion_blur.frag.hlsl"
            --shader ssao_preprocess_depth.comp compute "${gyo_render_shader_dir}/ssao_preprocess_depth.comp.hlsl"
            --shader ssao.comp compute "${gyo_render_shader_dir}/ssao.comp.hlsl"
            --shader ssao_spatial_denoise.comp compute "${gyo_render_shader_dir}/ssao_spatial_denoise.comp.hlsl"
    DEPENDS ${gyo_render_shader_sources} ${gyo_shader_tool_dependency} "${gyo_shader_tool}"
    COMMENT "Compiling render's shaders for sdl_gpu (${gyo_shader_format_list})"
    VERBATIM)

# A game's shaders: catalog entries of type "shader" (HLSL in the product's assets), processed by the same tool at
# assembly into render's shader file, one fragment shader per variant (render-pipeline declaration 18.3; the command
# line of asset.zh-Hant.md section 10). Only products carrying sdl_gpu use it (UNIT).
gyo_register_content_processor(NAME sdl_gpu.shader VERSION 4 UNIT sdl_gpu TYPE shader FROM hlsl TO shader
    COMMAND "${gyo_shader_tool}" --process --include "${gyo_render_shader_dir}" --formats "${gyo_shader_format_list}" ${gyo_metal_args}
    DEPENDS ${gyo_shader_tool_dependency})

add_library(gyo_sdl_gpu STATIC
    src/SDLGPUPlugin.cpp
    src/adapters/sdl/GPUDevice.cpp
    "${gyo_embedded_shaders}"
)
add_library(GYO::SDLGPU ALIAS gyo_sdl_gpu)

# The window's Metal layer (client-flicker declaration, section 4): AppKit and Core Animation on Apple platforms, nothing
# elsewhere. The platform picks the file here, so no source branches on it.
if(APPLE)
    target_sources(gyo_sdl_gpu PRIVATE src/adapters/sdl/MetalLayer.mm)
    set_source_files_properties(src/adapters/sdl/MetalLayer.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
    target_link_libraries(gyo_sdl_gpu PRIVATE "-framework AppKit" "-framework QuartzCore")
else()
    target_sources(gyo_sdl_gpu PRIVATE src/adapters/sdl/MetalLayerNone.cpp)
endif()

target_include_directories(gyo_sdl_gpu
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src
)

# The Modules it reads and GYO::SDL come from config/plugins.csv (O-6).
target_link_libraries(gyo_sdl_gpu PUBLIC GYO::Base GYO::Kernel GYO::Orchestration GYO::Math GYO::Time
                      PRIVATE GYO::SDLLog SDL3::SDL3-static)
gyo_link_registered_dependencies(sdl_gpu)
target_compile_features(gyo_sdl_gpu PUBLIC cxx_std_20)
if(MSVC)
    target_compile_options(gyo_sdl_gpu PRIVATE /W4 /permissive-)
    target_compile_definitions(gyo_sdl_gpu PRIVATE NOMINMAX)
else()
    target_compile_options(gyo_sdl_gpu PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
