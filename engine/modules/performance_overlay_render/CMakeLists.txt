# performance_overlay_render (docs/architecture/target/v2/performance-overlay.zh-Hant.md): the graph of
# performance_overlay's frame intervals, one 2D pass in the World that draws.
add_library(gyo_performance_overlay_render STATIC
    src/GraphPass.cpp
    src/PerformanceOverlayRenderModule.cpp
)
add_library(GYO::PerformanceOverlayRender ALIAS gyo_performance_overlay_render)

target_include_directories(gyo_performance_overlay_render
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src
)

# Links to core, ecs and orchestration are written here; links to other Modules come from config/modules.csv (O-6).
target_link_libraries(gyo_performance_overlay_render PUBLIC GYO::Base GYO::Kernel GYO::Orchestration GYO::Math)
gyo_link_registered_dependencies(performance_overlay_render)
target_compile_features(gyo_performance_overlay_render PUBLIC cxx_std_20)
if(MSVC)
    target_compile_options(gyo_performance_overlay_render PRIVATE /W4 /permissive- /utf-8)
    target_compile_definitions(gyo_performance_overlay_render PRIVATE NOMINMAX)
else()
    target_compile_options(gyo_performance_overlay_render PRIVATE -Wall -Wextra -Wpedantic)
endif()
