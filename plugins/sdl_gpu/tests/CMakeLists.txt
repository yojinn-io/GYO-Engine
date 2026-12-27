# Tests of sdl_gpu (docs/architecture/target/v2/sdl.zh-Hant.md, "sdl_gpu"). They come and go with its row (Design
# Invariant SDL-2). None includes SDL3/: they drive the adapter through its interface (src/GPUDevice.hpp) and the
# Plugin through a Product.
#   sdl_gpu.startup, sdl_gpu.shaders, sdl_gpu.present, sdl_gpu.validation (label cpu): the startup errors, the embedded
#     shaders against render's ABI, the present mode's fallback chain and how GYO_GPU_VALIDATION decides where
#     SDLGPUOptions::validation is unset; no GPU, every CI row (sdl_gpu.validation_on, sdl_gpu.validation_off with it set). sdl_gpu.contracts, sdl_gpu.unwritten
#     (label cpu): the checks the backend makes on a frame's data before it draws (RP-3), no GPU. sdl_gpu.framedraws
#     (label cpu): the adapter's account of a frame's drawings until it is handed to the GPU. sdl_gpu.shader_data (label
#     cpu): render's ShaderLoader reads what sdl_gpu's shader processor writes.
#   sdl_gpu.pass2d, sdl_gpu.pass3d, sdl_gpu.targets, sdl_gpu.phases, sdl_gpu.hdr, sdl_gpu.taa, sdl_gpu.dof, sdl_gpu.motion_blur, sdl_gpu.fog, sdl_gpu.bloom, sdl_gpu.material, sdl_gpu.lighting,
#     sdl_gpu.shadow, sdl_gpu.ssao, sdl_gpu.decals, sdl_gpu.environment, sdl_gpu.compute, sdl_gpu.game_shader, sdl_gpu.effects, sdl_gpu.portal, sdl_gpu.frames (label
#     gpu): the 2D, 3D (with materials), full-screen and depth-only passes (and render targets) drawn on a GPU and read back,
#     pixel by pixel, with SDL's GPU validation on; frames on a shown window (at least one must reach it), the present mode set from render's Presentation, World replacement. sdl_gpu.budget (label gpu) prints the frame
#     time of a frame of a common 2D game. L1 runs them on Linux on Lavapipe under Xvfb; elsewhere they run on a machine with a GPU.
#
# The tests' own full-screen and material shaders (shaders/<name>.hlsl and its <name>.settings.json, render-pipeline
# declarations 14, 17 and 18) are processed at build time with the very command sdl_gpu registers for a game's shaders
# (the processor sdl_gpu.shader, asset.zh-Hant.md section 10) into render's shader files; the tests read them with
# render's ShaderLoader (TestShaders.cpp) and hand them over through RenderShaders::Loaded: nothing of them is in the
# Plugin.
get_property(gyo_shader_processor GLOBAL PROPERTY GYO_CONTENT_PROCESSOR_sdl_gpu.shader_COMMAND)
set(gyo_test_shader_dir "${CMAKE_CURRENT_BINARY_DIR}/shaders")
file(MAKE_DIRECTORY "${gyo_test_shader_dir}")
set(gyo_test_shader_files "")
foreach(name test_invert test_shift test_constant test_material_tint test_material_two test_material_swap test_material_view test_material_vertex test_bad_abi test_layout
             test_view_slot_0 test_view_slot_1 test_view_slot_2 test_view_slot_3 test_view_slot_4 test_view_slot_5 test_reads_colour test_reads_position
             test_depth_equal test_motion_bytes test_fog_unshadowed test_ssao_acos)
    set(source "${CMAKE_CURRENT_SOURCE_DIR}/shaders/${name}.hlsl")
    set(settings "${CMAKE_CURRENT_SOURCE_DIR}/shaders/${name}.settings.json")
    # The shaders that read one of the view's textures each share one settings file.
    if(name MATCHES "^test_view_slot_")
        set(settings "${CMAKE_CURRENT_SOURCE_DIR}/shaders/test_view_slot.settings.json")
    endif()
    set(output "${gyo_test_shader_dir}/${name}.shader")
    add_custom_command(OUTPUT "${output}"
        COMMAND ${gyo_shader_processor} --input "${source}" --settings "${settings}" --output "${output}"
                --output-settings "${gyo_test_shader_dir}/${name}.output-settings.json"
                --dependencies "${gyo_test_shader_dir}/${name}.dependencies.json"
        DEPENDS "${source}" "${settings}" ${gyo_render_shader_sources} ${gyo_shader_tool_dependency} "${gyo_shader_tool}"
        COMMENT "Processing sdl_gpu's test shader ${name} (${gyo_shader_format_list})"
        VERBATIM)
    list(APPEND gyo_test_shader_files "${output}")
endforeach()
add_custom_target(gyo_sdl_gpu_test_shaders DEPENDS ${gyo_test_shader_files})
# A game shader through the content pipeline (sdl_gpu.shader_content, label shader): the processor tables the build layer
# makes for a product carrying sdl_gpu and for one carrying no shader processor (render requires shader/hlsl either way).
_gyo_content_processor_table(sdl_gpu_test "sdl_gpu" gyo_shader_content_table gyo_shader_content_depends)
_gyo_content_processor_table(sdl_gpu_test "" gyo_shader_required_table gyo_shader_required_depends)
file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/shader_content/processors.json" CONTENT "${gyo_shader_content_table}\n")
file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/shader_content/required-only.json" CONTENT "${gyo_shader_required_table}\n")
add_executable(gyo_sdl_gpu_tests TestMain.cpp TestShaders.cpp SDLGPUTests.cpp Pass2DTests.cpp UiFrameTests.cpp Pass3DTests.cpp PhaseTests.cpp TimingTests.cpp
               HdrTests.cpp MaterialTests.cpp LightingTests.cpp ShadowTests.cpp SsaoTests.cpp DecalTests.cpp LodFadeTests.cpp EnvironmentTests.cpp ShaderDataTests.cpp AntiAliasTests.cpp PostProcessTests.cpp EffectsTests.cpp
               TaaTests.cpp DepthOfFieldTests.cpp MotionBlurTests.cpp LinkageTests.cpp TextureCompressTests.cpp PortalTests.cpp)
add_dependencies(gyo_sdl_gpu_tests gyo_sdl_gpu_test_shaders)
target_compile_definitions(gyo_sdl_gpu_tests PRIVATE "GYO_SDL_GPU_TEST_SHADER_DIR=\"${gyo_test_shader_dir}\"")
# Whether this build compiled DXIL, so sdl_gpu.linkage knows it has pairs to read (and skips none silently).
if("dxil" IN_LIST gyo_shader_formats)
    target_compile_definitions(gyo_sdl_gpu_tests PRIVATE GYO_SDL_GPU_TEST_DXIL=1)
else()
    target_compile_definitions(gyo_sdl_gpu_tests PRIVATE GYO_SDL_GPU_TEST_DXIL=0)
endif()
# The tests' CPU references of the tonemapping curves (sdl_gpu.hdr) and of the PBR lighting (sdl_gpu.lighting) are
# render's tests' (tests/common/render).
target_include_directories(gyo_sdl_gpu_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../src "${GYO_REPOSITORY_ROOT}/tests/common/render")
# A failed SDL assertion ends the run, no dialog (plugins/sdl/tests/support/UnattendedAssertions.hpp).
target_link_libraries(gyo_sdl_gpu_tests PRIVATE gyo_sdl_unattended_assertions)
target_link_libraries(gyo_sdl_gpu_tests PRIVATE GYO::SDLGPU GYO::SDLWindow GYO::RenderWorld GYO::Render GYO::Input GYO::Window
                      GYO::Camera GYO::Transform GYO::Visibility GYO::Ui GYO::UiRender GYO::PortalView GYO::EntityIds GYO::CameraRender GYO::MeshRender
                      doctest::doctest)
if(MSVC)
    target_compile_options(gyo_sdl_gpu_tests PRIVATE /W4 /permissive-)
    target_compile_definitions(gyo_sdl_gpu_tests PRIVATE NOMINMAX)
else()
    target_compile_options(gyo_sdl_gpu_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
add_test(NAME sdl_gpu.startup COMMAND gyo_sdl_gpu_tests "--test-case=sdl_gpu startup:*")
add_test(NAME sdl_gpu.shaders COMMAND gyo_sdl_gpu_tests "--test-case=sdl_gpu shaders:*")
add_test(NAME sdl_gpu.present COMMAND gyo_sdl_gpu_tests "--test-case=sdl_gpu present:*")
# Every vertex and pixel shader pair of render's ABI links on Direct3D 12, read from the DXIL (LinkageTests.cpp,
# DxilLinkage.hpp; no GPU, label cpu; v8-arch-gyo2-d3d12-pipeline T1a).
add_test(NAME sdl_gpu.linkage COMMAND gyo_sdl_gpu_tests "--test-case=sdl_gpu linkage:*")
# The GPU API's validation (gpu-validation declaration, section 2.3): how GYO_GPU_VALIDATION is read, and the adapter
# reading it through SDL with it set (no device made: no GPU).
add_test(NAME sdl_gpu.validation COMMAND gyo_sdl_gpu_tests "--test-case=sdl_gpu validation:*")
add_test(NAME sdl_gpu.validation_on COMMAND gyo_sdl_gpu_tests "--test-case=sdl_gpu validation_on:*" --no-skip)
add_test(NAME sdl_gpu.validation_off COMMAND gyo_sdl_gpu_tests "--test-case=sdl_gpu validation_off:*" --no-skip)
set_tests_properties(sdl_gpu.validation_on PROPERTIES ENVIRONMENT "GYO_GPU_VALIDATION=1")
set_tests_properties(sdl_gpu.validation_off PROPERTIES ENVIRONMENT "GYO_GPU_VALIDATION=0")
set_tests_properties(sdl_gpu.startup sdl_gpu.shaders sdl_gpu.present sdl_gpu.linkage sdl_gpu.validation sdl_gpu.validation_on
    sdl_gpu.validation_off PROPERTIES LABELS "cpu" TIMEOUT 60 FAIL_REGULAR_EXPRESSION "test cases: +0 [|]")
add_test(NAME sdl_gpu.pass2d COMMAND gyo_sdl_gpu_tests "--test-case=sdl_gpu pass2d:*")
add_test(NAME sdl_gpu.pass3d COMMAND gyo_sdl_gpu_tests "--test-case=sdl_gpu pass3d:*")
add_test(NAME sdl_gpu.frames COMMAND gyo_sdl_gpu_tests "--test-case=sdl_gpu frames:*")
# Render targets and texture formats (render-pipeline declaration section 13).
add_test(NAME sdl_gpu.targets COMMAND gyo_sdl_gpu_tests "--test-case=sdl_gpu targets:*")
# Full-screen and depth-only passes (render-pipeline declaration section 14).
add_test(NAME sdl_gpu.phases COMMAND gyo_sdl_gpu_tests "--test-case=sdl_gpu phases:*")
# A Hdr camera's picture and its tonemapping pass (render-pipeline declaration section 16).
add_test(NAME sdl_gpu.hdr COMMAND gyo_sdl_gpu_tests "--test-case=sdl_gpu hdr:*")
# MSAA and FXAA (render-pipeline D declaration 2.4, D2-5 and D2-6): a multisampled picture resolved and copied, sampled;
# FXAA against its CPU reference (FxaaReference.hpp).
add_test(NAME sdl_gpu.msaa COMMAND gyo_sdl_gpu_tests "--test-case=sdl_gpu msaa:*")
add_test(NAME sdl_gpu.fxaa COMMAND gyo_sdl_gpu_tests "--test-case=sdl_gpu fxaa:*")
# TAA (render-pipeline D declaration 3.4, D3-5): a still edge converging towards the 4-sample picture, the motion the
# prepass writes against the CPU's, a reset frame's picture its scene's.
add_test(NAME sdl_gpu.taa COMMAND gyo_sdl_gpu_tests "--test-case=sdl_gpu taa:*")
add_test(NAME sdl_gpu.dof COMMAND gyo_sdl_gpu_tests "--test-case=sdl_gpu dof:*")
add_test(NAME sdl_gpu.motion_blur COMMAND gyo_sdl_gpu_tests "--test-case=sdl_gpu motion blur:*")
# The distance fog and the bloom (render-pipeline D declaration 1.4, D1-4 and D1-5): each pixel against the CPU
# references (FogReference.hpp, BloomReference.hpp).
add_test(NAME sdl_gpu.fog COMMAND gyo_sdl_gpu_tests "--test-case=sdl_gpu fog:*")
add_test(NAME sdl_gpu.bloom COMMAND gyo_sdl_gpu_tests "--test-case=sdl_gpu bloom:*")
# Materials: a 3D draw's shader, parameters and textures, and its variant on a linear target (render-pipeline
# declaration section 17).
add_test(NAME sdl_gpu.material COMMAND gyo_sdl_gpu_tests "--test-case=sdl_gpu material:*")
# Lights and StandardMaterial (render-pipeline declaration section 19): each pixel against the CPU reference of Bevy's
# formulas (tests/common/render/PbrReference.hpp).
add_test(NAME sdl_gpu.lighting COMMAND gyo_sdl_gpu_tests "--test-case=sdl_gpu lighting:*")
# The directional lights' shadows (C declaration 2.4 L5): two cascades on a Depth array's layers, the overlap, the
# filters, a receiver that takes none, depth clamp; each picture against the scene without the shadow or the sun.
add_test(NAME sdl_gpu.shadow COMMAND gyo_sdl_gpu_tests "--test-case=sdl_gpu shadow:*")
# The prepass and SSAO (C declaration 5.4): the prepass's depth is the 3D pass's, its normals, a compute pass's levels,
# a corner darker than open ground, a material's vertex stage in the prepass and the shadow pass.
add_test(NAME sdl_gpu.ssao COMMAND gyo_sdl_gpu_tests "--test-case=sdl_gpu ssao:*")
# Forward decals (render-effects declaration E.6.3 D4): the wall within the decal's square, the fade along its normal,
# the square projected along it, a camera without a depth prepass, the linear variant.
add_test(NAME sdl_gpu.decals COMMAND gyo_sdl_gpu_tests "--test-case=sdl_gpu decals:*")
# A camera's sky and environment light (C declaration 4.4 L4): the sky's six faces and where it is drawn, StandardMaterial
# lit by the environment's cubes against the CPU reference of Bevy's formulas, a Hdr picture as bytes.
add_test(NAME sdl_gpu.environment COMMAND gyo_sdl_gpu_tests "--test-case=sdl_gpu environment:*")
# The crossfade between levels of detail (render-pipeline F declaration 2.4: F2-T1, F2-T2, F2-T5): each 4x4 block's drawn
# pixels against Bevy's level, the complement of two levels, a depth-only pass's depth, the ends CheckVisibility culls at.
add_test(NAME sdl_gpu.lod_fade COMMAND gyo_sdl_gpu_tests "--test-case=sdl_gpu lod fade:*")
# A compute pass (C declaration 5.5, Q-C4-1 A): a storage target's level written and read back.
add_test(NAME sdl_gpu.compute COMMAND gyo_sdl_gpu_tests "--test-case=sdl_gpu compute:*")
# Compressed textures and their levels (render-pipeline F declaration 1.3 points 7 and 8, F1-T8).
add_test(NAME sdl_gpu.texture_compress COMMAND gyo_sdl_gpu_tests "--test-case=sdl_gpu texture compress:*")
# A game's shaders (render-pipeline declaration 18): the data's errors counted, the shaders let go of with RenderShaders.
add_test(NAME sdl_gpu.game_shader COMMAND gyo_sdl_gpu_tests "--test-case=sdl_gpu game shader:*")
# Effects (render-effects declaration E.4, E.5): BlendMode::Add in each kind of pass, on bytes and on a Hdr picture,
# render's particle vertex stages turning a particle draw's instances to the pass's camera, and its trail vertex stage
# turning a trail's band to it.
add_test(NAME sdl_gpu.effects COMMAND gyo_sdl_gpu_tests "--test-case=sdl_gpu effects:*")
# A viewer in front of a portal (portal-view.zh-Hant.md, PV-2 and PV-4): a Product with portal_view, its frames read back.
add_test(NAME sdl_gpu.portal COMMAND gyo_sdl_gpu_tests "--test-case=sdl_gpu portal:*")
# render's ShaderLoader reads what sdl_gpu's shader processor writes (no GPU, label cpu).
add_test(NAME sdl_gpu.shader_data COMMAND gyo_sdl_gpu_tests "--test-case=sdl_gpu shader data:*")
# The checks the backend makes on a frame's data before it draws (RenderContracts.hpp; no GPU, label cpu): a frame
# that keeps them passes.
add_test(NAME sdl_gpu.contracts COMMAND gyo_sdl_gpu_tests "--test-case=sdl_gpu contracts:*")
# The adapter's account of a frame's drawings until it is handed to the GPU (FrameDraws.hpp; no GPU, label cpu).
add_test(NAME sdl_gpu.framedraws COMMAND gyo_sdl_gpu_tests "--test-case=sdl_gpu frame draws:*")
# RP-3: sampling a render target neither drawn on nor retained with a picture this frame is a Programmer Error the
# backend asserts before it draws (RenderContracts.hpp; no GPU, label cpu). The case is skipped in any other run (it
# ends the process); its own handler prints the tag and exits 0 when the assertion fails.
add_test(NAME sdl_gpu.unwritten COMMAND gyo_sdl_gpu_tests "--test-case=sdl_gpu unwritten:*" --no-skip)
# Prints the declared frame-time budget's measurement (render.zh-Hant.md section 2); judges nothing.
add_test(NAME sdl_gpu.budget COMMAND gyo_sdl_gpu_tests "--test-case=sdl_gpu budget:*" -s)
set_tests_properties(sdl_gpu.pass2d sdl_gpu.pass3d sdl_gpu.frames sdl_gpu.targets sdl_gpu.phases sdl_gpu.hdr sdl_gpu.msaa sdl_gpu.fxaa sdl_gpu.taa sdl_gpu.dof sdl_gpu.motion_blur sdl_gpu.fog sdl_gpu.bloom sdl_gpu.material sdl_gpu.lighting sdl_gpu.shadow sdl_gpu.ssao sdl_gpu.decals sdl_gpu.lod_fade sdl_gpu.environment sdl_gpu.compute sdl_gpu.texture_compress sdl_gpu.game_shader sdl_gpu.effects sdl_gpu.portal sdl_gpu.budget PROPERTIES LABELS "gpu" TIMEOUT 120
    FAIL_REGULAR_EXPRESSION "test cases: +0 [|]")
set_tests_properties(sdl_gpu.contracts sdl_gpu.framedraws sdl_gpu.shader_data PROPERTIES LABELS "cpu" TIMEOUT 60 FAIL_REGULAR_EXPRESSION "test cases: +0 [|]")
set_tests_properties(sdl_gpu.unwritten PROPERTIES LABELS "cpu" TIMEOUT 60 PASS_REGULAR_EXPRESSION "\\[gt-unwritten-asserted\\]")
# The passes' names, debug groups and times (render-pipeline declaration section 15, A3): the names from RenderCommands
# (no GPU, label cpu); a captured frame's timings, groups and GPU time (label gpu; the times printed, not judged).
add_test(NAME sdl_gpu.passlabels COMMAND gyo_sdl_gpu_tests "--test-case=sdl_gpu pass labels:*")
set_tests_properties(sdl_gpu.passlabels PROPERTIES LABELS "cpu" TIMEOUT 60 FAIL_REGULAR_EXPRESSION "test cases: +0 [|]")
# The account of the frames handed to the GPU and seen done (FramesInFlight.hpp; scripted times, no GPU, label cpu).
add_test(NAME sdl_gpu.framesinflight COMMAND gyo_sdl_gpu_tests "--test-case=sdl_gpu frames in flight:*")
set_tests_properties(sdl_gpu.framesinflight PROPERTIES LABELS "cpu" TIMEOUT 60 FAIL_REGULAR_EXPRESSION "test cases: +0 [|]")
add_test(NAME sdl_gpu.timing COMMAND gyo_sdl_gpu_tests "--test-case=sdl_gpu timing:*" -s)
set_tests_properties(sdl_gpu.timing PROPERTIES LABELS "gpu" TIMEOUT 120 FAIL_REGULAR_EXPRESSION "test cases: +0 [|]")
# Hand-written vertex and pixel shader pairs outside render's ABI (linkage/; v8-arch-gyo2-d3d12-pipeline T1b): the
# shader tool's embedding mode compiles them into a source of their own, linked into a small executable with
# DxilLinkage.hpp (not into gyo_sdl_gpu_tests: the source defines EmbeddedShaders(), as the Plugin's does). Each pair
# links on Direct3D 12 (sdl_gpu.linkage_fixtures; matall: a matrix every stage reads, nothing put back, passes as before);
# a declared input that is a matrix or an array, once an input is put back, is refused by the tool:
# it exits non-zero, names the input and writes nothing (sdl_gpu.linkage_refuses_*, linkage/refused.cmake). DXIL only, so only where the build compiles it (label cpu).
if("dxil" IN_LIST gyo_shader_formats)
    set(gyo_linkage_dir "${CMAKE_CURRENT_SOURCE_DIR}/linkage")
    set(gyo_linkage_source "${CMAKE_CURRENT_BINARY_DIR}/linkage/LinkageFixtureShaders.cpp")
    set(gyo_linkage_args)
    set(gyo_linkage_inputs)
    foreach(pair interp nopersp pack22 ints clip posface centroid sample matall)
        list(APPEND gyo_linkage_args --shader ${pair}.vert vertex "${gyo_linkage_dir}/${pair}.vert.hlsl"
                                     --shader ${pair}.frag fragment "${gyo_linkage_dir}/${pair}.frag.hlsl")
        list(APPEND gyo_linkage_inputs "${gyo_linkage_dir}/${pair}.vert.hlsl" "${gyo_linkage_dir}/${pair}.frag.hlsl")
    endforeach()
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/linkage")
    add_custom_command(OUTPUT "${gyo_linkage_source}"
        COMMAND "${gyo_shader_tool}" --output "${gyo_linkage_source}" --include "${gyo_linkage_dir}" --formats dxil
                --work "${CMAKE_CURRENT_BINARY_DIR}/linkage/work" ${gyo_linkage_args}
        DEPENDS ${gyo_linkage_inputs} ${gyo_shader_tool_dependency} "${gyo_shader_tool}"
        COMMENT "Compiling sdl_gpu's linkage fixtures (dxil)"
        VERBATIM)
    add_executable(gyo_sdl_gpu_linkage_fixtures LinkageFixtures.cpp "${gyo_linkage_source}")
    target_include_directories(gyo_sdl_gpu_linkage_fixtures PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../src)
    if(MSVC)
        target_compile_options(gyo_sdl_gpu_linkage_fixtures PRIVATE /W4 /permissive-)
    else()
        target_compile_options(gyo_sdl_gpu_linkage_fixtures PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME sdl_gpu.linkage_fixtures COMMAND gyo_sdl_gpu_linkage_fixtures)
    set_tests_properties(sdl_gpu.linkage_fixtures PROPERTIES LABELS "cpu" TIMEOUT 60
        PASS_REGULAR_EXPRESSION "\\[linkage-fixtures\\] 9 of 9 pairs linked")
    foreach(refused matrix array matread)
        add_test(NAME sdl_gpu.linkage_refuses_${refused}
            COMMAND "${CMAKE_COMMAND}" "-DTOOL=${gyo_shader_tool}" "-DSOURCE=${gyo_linkage_dir}/${refused}.frag.hlsl"
                    "-DINCLUDE=${gyo_linkage_dir}" "-DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/linkage/refused_${refused}.cpp"
                    "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/linkage/work"
                    "-DEXPECT=input in\\.var\\.TEXCOORD1 at location 1 is not a 32-bit scalar or vector"
                    -P "${gyo_linkage_dir}/refused.cmake")
        set_tests_properties(sdl_gpu.linkage_refuses_${refused} PROPERTIES LABELS "cpu" TIMEOUT 180)
    endforeach()
endif()
find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_test(NAME sdl_gpu.shader_content
    COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/shader_content_check.py"
            --assembler "${GYO_REPOSITORY_ROOT}/build/assemble_runtime.py" --assets "${CMAKE_CURRENT_SOURCE_DIR}/content"
            --processors "${CMAKE_CURRENT_BINARY_DIR}/shader_content/processors.json"
            --required-only "${CMAKE_CURRENT_BINARY_DIR}/shader_content/required-only.json"
            --work "${CMAKE_CURRENT_BINARY_DIR}/shader_content/work")
set_tests_properties(sdl_gpu.shader_content PROPERTIES LABELS "shader" TIMEOUT 600)

# The window's Metal layer (src/adapters/sdl/MetalLayer.hpp, client-flicker declaration section 5): adapter tests, so
# they include SDL3/ and sit in adapters/sdl/ (SDL-1). On Apple platforms a Metal view on a hidden Cocoa window, marked
# and read back (no display shown, no GPU drawn on); elsewhere a window of SDL's dummy video driver, nothing marked.
# Label cpu, every CI row.
if(APPLE)
    set(gyo_metal_layer_test adapters/sdl/MetalLayerTests.mm)
    set_source_files_properties(adapters/sdl/MetalLayerTests.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
else()
    set(gyo_metal_layer_test adapters/sdl/MetalLayerNoneTests.cpp)
endif()
add_executable(gyo_sdl_gpu_adapter_tests adapters/sdl/TestMain.cpp adapters/sdl/FenceReuseTests.cpp adapters/sdl/LogTests.cpp ${gyo_metal_layer_test})
target_include_directories(gyo_sdl_gpu_adapter_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../src)
target_link_libraries(gyo_sdl_gpu_adapter_tests PRIVATE gyo_sdl_unattended_assertions GYO::SDLGPU SDL3::SDL3-static doctest::doctest)
if(APPLE)
    target_link_libraries(gyo_sdl_gpu_adapter_tests PRIVATE "-framework QuartzCore")
endif()
if(MSVC)
    target_compile_options(gyo_sdl_gpu_adapter_tests PRIVATE /W4 /permissive-)
    target_compile_definitions(gyo_sdl_gpu_adapter_tests PRIVATE NOMINMAX)
else()
    target_compile_options(gyo_sdl_gpu_adapter_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
add_test(NAME sdl_gpu.metal_layer COMMAND gyo_sdl_gpu_adapter_tests "--test-case=sdl_gpu metal layer:*")
set_tests_properties(sdl_gpu.metal_layer PROPERTIES LABELS "cpu" TIMEOUT 60 FAIL_REGULAR_EXPRESSION "test cases: +0 [|]")
# The SDL linked gives a frame's resources back once the frame's fence, let go as soon as it reads done, is followed by
# the next frame's command buffer (adapters/sdl/FenceReuseTests.cpp; v8-arch-gyo2-move-stutter: SDL 3.4.0's Metal
# backend never took such a frame back). A GPU device, no window (label gpu).
add_test(NAME sdl_gpu.fence_reuse COMMAND gyo_sdl_gpu_adapter_tests "--test-case=sdl_gpu fence reuse:*")
set_tests_properties(sdl_gpu.fence_reuse PROPERTIES LABELS "gpu" TIMEOUT 60 FAIL_REGULAR_EXPRESSION "test cases: +0 [|]")
# SDL's log in the Engine's, and the validation's lines in it (adapters/sdl/LogTests.cpp).
add_test(NAME sdl_gpu.log COMMAND gyo_sdl_gpu_adapter_tests "--test-case=sdl_gpu log:*")
set_tests_properties(sdl_gpu.log PROPERTIES LABELS "gpu" TIMEOUT 60 FAIL_REGULAR_EXPRESSION "test cases: +0 [|]")
