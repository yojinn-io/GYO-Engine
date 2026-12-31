# The render Module (docs/architecture/target/v2/render.zh-Hant.md; Design Invariants RD-1 to RD-4): what a renderer
# is asked to draw, as data (RenderCommands, RenderTextures), the neutral arithmetic of a 2D pass and the shaders'
# HLSL sources and ABI. No SDL, no GPU object, no backend interface (SDL declaration, B'): a backend Plugin reads the
# data and compiles the sources. A library, in no World (library_only in config/modules.csv).
add_library(gyo_render STATIC
    src/Bloom.cpp
    src/Compose.cpp
    src/DepthOfField.cpp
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
    src/Taa.cpp
    src/CameraHistory.cpp
    src/MotionBlur.cpp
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
# The code ported from others, for the package notices (build/cmake/GyoLicenses.cmake): licenses/ holds each upstream's
# text, verbatim; the ported files name theirs in their first lines. The shaders reach a product compiled, through its
# backend, and every such product links this library.
gyo_third_party_license(gyo_render NAME "Bevy (render)" FILES licenses/Bevy-LICENSE-MIT.txt)
gyo_third_party_license(gyo_render NAME "Bevy: SSAO after XeGTAO" FILES licenses/XeGTAO-LICENSE.txt)
gyo_third_party_license(gyo_render NAME "Bevy: SSAO after SSRT3" FILES licenses/SSRT3-LICENSE.txt)
gyo_third_party_license(gyo_render NAME "Bevy: ACES fit from BakingLab" FILES licenses/BakingLab-LICENSE.txt)
gyo_third_party_license(gyo_render NAME "Bevy: Khronos PBR Neutral" FILES licenses/Khronos-ToneMapping-LICENSE.txt)
gyo_third_party_license(gyo_render NAME "Bevy: TAA after Playdead temporal" FILES licenses/Playdead-temporal-LICENSE.txt)
gyo_third_party_license(gyo_render NAME "Bevy: TAA Catmull-Rom by MJP" FILES licenses/MJP-gists-LICENSE.txt)
gyo_third_party_license(gyo_render NAME "Bevy: FXAA after NVIDIA, Rendu and Fyrox"
                        FILES licenses/NVIDIA-FXAA-LICENSE.txt licenses/Rendu-LICENSE.txt licenses/Fyrox-LICENSE.txt)
gyo_third_party_license(gyo_render NAME "Bevy: BRDF after Filament" FILES licenses/Filament-LICENSE.txt)
gyo_third_party_license(gyo_render NAME "Bevy: gradient noise after demofox" FILES licenses/demofox-LICENSE.txt)
gyo_third_party_license(gyo_render NAME "Godot (particle emission)" FILES licenses/Godot-LICENSE.txt)
# A game's shader is a catalog entry of type "shader" whose HLSL has no runtime loader: a product listing one must carry
# a processor for it (a backend registers one: sdl_gpu's shader tool), else its assembly fails rather than deploy the
# source (render-pipeline declaration 18.3 point 1; asset.zh-Hant.md section 10).
gyo_require_content_processor(TYPE shader FROM hlsl)

# The environment-light processor, render.ibl (C declaration 4.3 point 6; Q-C3-1 A): a recipe ("image"/"ibl") baked from
# its HDR sky into a cube ("image"/"ktx2"), on the build machine (tools/ibl/IblBake.hpp). Its library, linked by the tool
# and the tests; image's HDR decoder (GYO::ImageHdr) only here. The library takes the Modules it uses (image, json,
# asset) through render's own register row (gyo_render's public links, O-6), none written here. The tool and the
# processor are made and registered by the unit that carries a sky (mesh_render, C declaration 4.8 S2 A): render is a
# library in no World and names no unit above it.
find_package(Threads REQUIRED)
add_library(gyo_render_ibl STATIC tools/ibl/IblBake.cpp)
gyo_third_party_license(gyo_render_ibl NAME "Bevy: random numbers after PCG" FILES licenses/PCG-LICENSE-MIT.txt)
target_include_directories(gyo_render_ibl PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/tools/ibl)
target_compile_features(gyo_render_ibl PUBLIC cxx_std_20)
target_link_libraries(gyo_render_ibl PUBLIC gyo_render GYO::ImageHdr GYO::Base PRIVATE Threads::Threads)
if(MSVC)
    target_compile_options(gyo_render_ibl PRIVATE /W4 /permissive-)
else()
    target_compile_options(gyo_render_ibl PRIVATE -Wall -Wextra -Wpedantic)
endif()
# A recipe has no runtime loader: a product listing one must carry the processor.
gyo_require_content_processor(TYPE image FROM ibl)
