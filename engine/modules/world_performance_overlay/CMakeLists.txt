# world_performance_overlay (docs/architecture/target/v2/performance-overlay.zh-Hant.md): the frame rate, the frame
# interval, the memory and the author's lines through a gyo.ui document, in the World the UI lives in.

add_library(gyo_world_performance_overlay STATIC
    src/OverlayDocument.cpp
    src/WorldPerformanceOverlayModule.cpp
)
add_library(GYO::WorldPerformanceOverlay ALIAS gyo_world_performance_overlay)
# The engine's own document (data/performance_overlay.ui.json), carried in the program as bytes: the engine has no
# catalog of its own.
gyo_embed_text(gyo_world_performance_overlay FILE data/performance_overlay.ui.json
    NAMESPACE GYO::Engine::WorldPerformanceOverlay::Detail FUNCTION OverlayDocumentText HEADER OverlayDocument.hpp)

target_include_directories(gyo_world_performance_overlay
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src
)

# Links to core, ecs and orchestration are written here; links to other Modules come from config/modules.csv (O-6).
target_link_libraries(gyo_world_performance_overlay PUBLIC GYO::Base GYO::Kernel GYO::Orchestration GYO::Math PRIVATE GYO::OS)
gyo_link_registered_dependencies(world_performance_overlay)
target_compile_features(gyo_world_performance_overlay PUBLIC cxx_std_20)
if(MSVC)
    target_compile_options(gyo_world_performance_overlay PRIVATE /W4 /permissive- /utf-8)
    target_compile_definitions(gyo_world_performance_overlay PRIVATE NOMINMAX)
else()
    target_compile_options(gyo_world_performance_overlay PRIVATE -Wall -Wextra -Wpedantic)
endif()
