# world_timeline (docs/architecture/target/v2/timeline.zh-Hant.md section 4): the World end of timeline. It registers
# the players, their bindings and status, the Messages of markers, finishes and segments and the kinds; advances each
# player's playhead and writes each curve into the bound entity through its kind's System.
add_library(gyo_world_timeline STATIC
    src/WorldTimelineModule.cpp
)
add_library(GYO::WorldTimeline ALIAS gyo_world_timeline)

target_include_directories(gyo_world_timeline PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

# Links to core, ecs and orchestration are written here; links to other Modules come from config/modules.csv (O-6).
target_link_libraries(gyo_world_timeline PUBLIC GYO::Base GYO::Math GYO::Kernel GYO::Orchestration)
gyo_link_registered_dependencies(world_timeline)
target_compile_features(gyo_world_timeline PUBLIC cxx_std_20)
if(MSVC)
    target_compile_options(gyo_world_timeline PRIVATE /W4 /permissive-)
else()
    target_compile_options(gyo_world_timeline PRIVATE -Wall -Wextra -Wpedantic)
endif()
