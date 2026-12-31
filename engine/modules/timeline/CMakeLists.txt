# The timeline Module (docs/architecture/target/v2/timeline.zh-Hant.md): tracks
# of values and clips on one time line and markers, as plain data; Validate;
# sampling a curve at a time; the playhead that advances, seeks and skips and
# reports the markers it crosses; the gyo.timeline Data Contract (read through
# the JSON Module) and its asset loader. No World, no clock and no kinds: what a
# track drives is world_timeline's (Design Invariant TL-1). Not part of any
# World (library_only in config/modules.csv).
add_library(gyo_timeline STATIC
    src/Playhead.cpp
    src/Sample.cpp
    src/Timeline.cpp
    src/TimelineCodec.cpp
    src/TimelineLoader.cpp
)
add_library(GYO::Timeline ALIAS gyo_timeline)
gyo_third_party_license(gyo_timeline NAME "Godot (curve interpolation)" FILES licenses/Godot-LICENSE.txt)

target_include_directories(gyo_timeline
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_compile_features(gyo_timeline PUBLIC cxx_std_20)
# Links to core, ecs and orchestration are written here; links to other Modules
# come from config/modules.csv (O-6).
target_link_libraries(gyo_timeline PUBLIC GYO::Base GYO::Math)
gyo_link_registered_dependencies(timeline)
if(MSVC)
    target_compile_options(gyo_timeline PRIVATE /W4 /permissive-)
else()
    target_compile_options(gyo_timeline PRIVATE -Wall -Wextra -Wpedantic)
endif()
