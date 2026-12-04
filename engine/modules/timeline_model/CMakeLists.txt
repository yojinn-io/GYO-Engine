# timeline_model (docs/architecture/target/v2/timeline.zh-Hant.md section 4.1): the glue between world_timeline and
# model. A segment track of kind "model.node" writes a model node's pose, sampled from the segment's clip, into the
# bound entity's Transform.
add_library(gyo_timeline_model STATIC
    src/TimelineModelModule.cpp
)
add_library(GYO::TimelineModel ALIAS gyo_timeline_model)

target_include_directories(gyo_timeline_model PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

# Links to core, ecs and orchestration are written here; links to other Modules come from config/modules.csv (O-6).
target_link_libraries(gyo_timeline_model PUBLIC GYO::Base GYO::Math GYO::Kernel GYO::Orchestration)
gyo_link_registered_dependencies(timeline_model)
target_compile_features(gyo_timeline_model PUBLIC cxx_std_20)
if(MSVC)
    target_compile_options(gyo_timeline_model PRIVATE /W4 /permissive-)
else()
    target_compile_options(gyo_timeline_model PRIVATE -Wall -Wextra -Wpedantic)
endif()
