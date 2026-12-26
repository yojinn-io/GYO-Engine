# sdl_gpu's shader tool (docs/architecture/target/v2/sdl.zh-Hant.md, "sdl_gpu", the shader tool): compiles render's
# HLSL to the formats SDL_GPU takes (SPIR-V, DXIL, Metal libraries) and writes them into one C++ source that sdl_gpu
# embeds. A separate HOST build, configured by plugins/sdl_gpu/CMakeLists.txt through ExternalProject: never part of
# a cross-compiled target graph. Its one source is in sdl_gpu's src/adapters/sdl/ (Design Invariant SDL-1: it calls
# SDL and SDL_shadercross); it is runtime code for the os guard (R1 to R4: file and process work through SDL). For
# DXIL it puts back a fragment stage's inputs DXC dropped (Direct3D 12 links by register; v8-arch-gyo2-d3d12-pipeline).
cmake_minimum_required(VERSION 3.30)
project(GyoSDLGPUShaderTool LANGUAGES C CXX)

if(CMAKE_CROSSCOMPILING)
    message(FATAL_ERROR "sdl_gpu's shader tool must be built with a native host toolchain")
endif()
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# No sources use C++ modules; scanning would make compiler-cache lookups uncacheable on GCC.
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
foreach(config DEBUG RELEASE RELWITHDEBINFO MINSIZEREL)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_${config} "${CMAKE_BINARY_DIR}/bin")
endforeach()
include(cmake/Dependencies.cmake)

# The processing mode reads the catalog entry's settings (JSON) with the repository's pinned yyjson
# (third_party/yyjson): the main build hands over that copy's source, so the pin stays in one place.
if(NOT GYO_YYJSON_SOURCE OR NOT EXISTS "${GYO_YYJSON_SOURCE}")
    message(FATAL_ERROR "GYO_YYJSON_SOURCE must name third_party/yyjson's yyjson.c (given: '${GYO_YYJSON_SOURCE}')")
endif()
get_filename_component(gyo_yyjson_include "${GYO_YYJSON_SOURCE}" DIRECTORY)
add_library(gyo_host_yyjson STATIC "${GYO_YYJSON_SOURCE}")
target_include_directories(gyo_host_yyjson SYSTEM PUBLIC "${gyo_yyjson_include}")
set_target_properties(gyo_host_yyjson PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED YES)
target_compile_definitions(gyo_host_yyjson PUBLIC YYJSON_DISABLE_INCR_READER=1 YYJSON_DISABLE_UTILS=1 YYJSON_DISABLE_FILE=1
                           YYJSON_DISABLE_NON_STANDARD=1 YYJSON_DISABLE_WRITER=1)
target_compile_options(gyo_host_yyjson PRIVATE $<IF:$<C_COMPILER_ID:MSVC>,/w,-w>)

add_executable(gyo_sdl_gpu_shader_tool ../src/adapters/sdl/ShaderTool.cpp)
# Every Windows executable of the repository declares UTF-8 as its ANSI code page (docs/architecture/os.md Invariant
# 11); this project is configured apart from the root, whose build layer applies it to the others.
include("${CMAKE_CURRENT_LIST_DIR}/../../../engine/core/os/cmake/GyoProcessCodePage.cmake")
gyo_os_process_code_page(gyo_sdl_gpu_shader_tool)
target_link_libraries(gyo_sdl_gpu_shader_tool PRIVATE gyo_host_shadercross gyo_host_yyjson SDL3::SDL3-static)
# render's ViewTextures.h, the list of the view's textures render's ABI and shaders expand too: a plain C header, the
# only thing of render this tool reads.
target_include_directories(gyo_sdl_gpu_shader_tool PRIVATE "${CMAKE_CURRENT_LIST_DIR}/../../../engine/modules/render/include")
target_compile_features(gyo_sdl_gpu_shader_tool PRIVATE cxx_std_20)
if(MSVC)
    # /Zc:preprocessor matches the rest of GYO (build/cmake/GyoBuild.cmake), which this project does not inherit.
    target_compile_options(gyo_sdl_gpu_shader_tool PRIVATE /W4 /utf-8 /permissive- /Zc:preprocessor)
else()
    target_compile_options(gyo_sdl_gpu_shader_tool PRIVATE -Wall -Wextra -Wpedantic)
endif()
if(WIN32)
    add_custom_command(TARGET gyo_sdl_gpu_shader_tool POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "$<TARGET_FILE:gyo_host_dxcompiler>" "${GYO_DXIL_RUNTIME}"
            "$<TARGET_FILE_DIR:gyo_sdl_gpu_shader_tool>" VERBATIM)
elseif(UNIX)
    set_property(TARGET gyo_sdl_gpu_shader_tool PROPERTY BUILD_RPATH "$<TARGET_FILE_DIR:gyo_host_dxcompiler>")
endif()

# The tool's own tests (label shader; L1 runs them on Linux from this host build): it compiles render's 2D pass for
# this host's formats, and it refuses a shader that does not compile and an unknown format (exit 1, no output); it
# processes a game's shader, and refuses one whose variants disagree and settings it does not know.
if(BUILD_TESTING AND GYO_RENDER_SHADER_DIR)
    enable_testing()
    if(WIN32)
        set(host_formats dxil,spirv)
    elseif(APPLE)
        set(host_formats metallib)
    else()
        set(host_formats spirv)
    endif()
    set(work "${CMAKE_BINARY_DIR}/tool-tests")
    add_test(NAME sdl_gpu.shader_tool.compiles
        COMMAND gyo_sdl_gpu_shader_tool --output "${work}/compiles.cpp" --include "${GYO_RENDER_SHADER_DIR}" --formats ${host_formats}
                --work "${work}/compiles" --shader pass2d.vert vertex "${GYO_RENDER_SHADER_DIR}/pass2d.vert.hlsl"
                --shader pass2d.frag fragment "${GYO_RENDER_SHADER_DIR}/pass2d.frag.hlsl")
    add_test(NAME sdl_gpu.shader_tool.rejects
        COMMAND gyo_sdl_gpu_shader_tool --output "${work}/rejects.cpp" --include "${CMAKE_CURRENT_SOURCE_DIR}/tests" --formats ${host_formats}
                --work "${work}/rejects" --shader broken.frag fragment "${CMAKE_CURRENT_SOURCE_DIR}/tests/broken.frag.hlsl")
    add_test(NAME sdl_gpu.shader_tool.unknown_format
        COMMAND gyo_sdl_gpu_shader_tool --output "${work}/unknown.cpp" --include "${GYO_RENDER_SHADER_DIR}" --formats glsl
                --shader pass2d.vert vertex "${GYO_RENDER_SHADER_DIR}/pass2d.vert.hlsl")
    # The processing mode (a game's shader, render-pipeline declaration 18.3 point 2 and 18.13): one source to both
    # variants, one that reads two of the view's textures, and one that declares them all and reads one; two variants of
    # different parameters, parameters in one variant alone, parameters in the vertex stage alone, a texture read past a
    # gap in the bindings, a texture read without its sampler, and settings it does not know, refused.
    set(tests "${CMAKE_CURRENT_SOURCE_DIR}/tests")
    foreach(case material view_textures variants_differ parameters_one_variant vertex_parameters_alone texture_gap samplers_differ view_unread unknown_key)
        set(source "${tests}/process_${case}.hlsl")
        set(settings "${tests}/process_${case}.settings.json")
        if(case MATCHES "^(view_textures|variants_differ|parameters_one_variant|texture_gap|samplers_differ|view_unread)$")
            set(settings "${tests}/process_material.settings.json")
        elseif(case STREQUAL "unknown_key")
            set(source "${tests}/process_material.hlsl")
        endif()
        add_test(NAME sdl_gpu.shader_tool.process_${case}
            COMMAND gyo_sdl_gpu_shader_tool --process --include "${GYO_RENDER_SHADER_DIR}" --formats ${host_formats}
                    --input "${source}" --settings "${settings}" --output "${work}/process/${case}.shader"
                    --output-settings "${work}/process/${case}.output-settings.json" --dependencies "${work}/process/${case}.dependencies.json")
    endforeach()
    set_tests_properties(sdl_gpu.shader_tool.compiles sdl_gpu.shader_tool.rejects sdl_gpu.shader_tool.unknown_format
                         sdl_gpu.shader_tool.process_material sdl_gpu.shader_tool.process_variants_differ sdl_gpu.shader_tool.process_texture_gap
                         sdl_gpu.shader_tool.process_parameters_one_variant sdl_gpu.shader_tool.process_vertex_parameters_alone
                         sdl_gpu.shader_tool.process_samplers_differ sdl_gpu.shader_tool.process_unknown_key
                         sdl_gpu.shader_tool.process_view_textures sdl_gpu.shader_tool.process_view_unread
        PROPERTIES LABELS "shader" TIMEOUT 300)
    set_tests_properties(sdl_gpu.shader_tool.process_variants_differ PROPERTIES
        PASS_REGULAR_EXPRESSION "gyo_sdl_gpu_shader_tool: .*process_variants_differ\\.hlsl: the encoded and linear variants lay out their parameters")
    set_tests_properties(sdl_gpu.shader_tool.process_parameters_one_variant PROPERTIES
        PASS_REGULAR_EXPRESSION "gyo_sdl_gpu_shader_tool: .*process_parameters_one_variant\\.hlsl: the encoded and linear variants lay out their parameters")
    set_tests_properties(sdl_gpu.shader_tool.process_vertex_parameters_alone PROPERTIES
        PASS_REGULAR_EXPRESSION "gyo_sdl_gpu_shader_tool: .*process_vertex_parameters_alone\\.hlsl: the vertex and fragment stages lay out their parameters differently")
    set_tests_properties(sdl_gpu.shader_tool.process_texture_gap PROPERTIES
        PASS_REGULAR_EXPRESSION "gyo_sdl_gpu_shader_tool: .*process_texture_gap\\.hlsl.*: texture albedo at t1, space2 but sampler slot 0")
    set_tests_properties(sdl_gpu.shader_tool.process_samplers_differ PROPERTIES
        PASS_REGULAR_EXPRESSION "gyo_sdl_gpu_shader_tool: .*process_samplers_differ\\.hlsl.*: 0 samplers but 1 textures in space2")
    set_tests_properties(sdl_gpu.shader_tool.process_unknown_key PROPERTIES PASS_REGULAR_EXPRESSION "gyo_sdl_gpu_shader_tool: unknown settings key \"defines\"")
    # The refusals are judged by the tool's own text (any other failure of the tool is not a refusal).
    set_tests_properties(sdl_gpu.shader_tool.rejects PROPERTIES PASS_REGULAR_EXPRESSION "gyo_sdl_gpu_shader_tool: .*broken\\.frag\\.hlsl to SPIR-V")
    set_tests_properties(sdl_gpu.shader_tool.unknown_format PROPERTIES PASS_REGULAR_EXPRESSION "gyo_sdl_gpu_shader_tool: unknown format glsl")
endif()
