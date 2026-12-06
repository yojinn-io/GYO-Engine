# performance_overlay (docs/architecture/target/v2/performance-overlay.zh-Hant.md): the performance overlay's data (the
# frame intervals, the options, the Resources world_performance_overlay and performance_overlay_render share).
add_library(gyo_performance_overlay STATIC
    src/FrameIntervals.cpp
    src/FrameLevel.cpp
)
add_library(GYO::PerformanceOverlay ALIAS gyo_performance_overlay)

target_include_directories(gyo_performance_overlay PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)

# Links to core are written here; links to other Modules come from config/modules.csv (O-6).
target_link_libraries(gyo_performance_overlay PUBLIC GYO::Base GYO::Math GYO::OS)
gyo_link_registered_dependencies(performance_overlay)
target_compile_features(gyo_performance_overlay PUBLIC cxx_std_20)
if(MSVC)
    target_compile_options(gyo_performance_overlay PRIVATE /W4 /permissive- /utf-8)
else()
    target_compile_options(gyo_performance_overlay PRIVATE -Wall -Wextra -Wpedantic)
endif()
