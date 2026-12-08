# The animation Module (docs/architecture/target/v2/animation.zh-Hant.md): the animation profile's selection. The
# gyo.animation_profile and gyo.animation_rules Data Contracts (read through the JSON Module) and their asset loaders,
# Compile (names to indices, sorted rules, ties refused), and Resolve, which picks each layer's rule from the game's
# dimensions, parameters and clocks, moves the fades and writes the playback plan. No skeleton and no clip data:
# posing a skeleton from a plan is animation_model's. Not part of any World (library_only in config/modules.csv).
add_library(gyo_animation STATIC
    src/Compile.cpp
    src/ProfileCodec.cpp
    src/ProfileLoader.cpp
    src/Resolve.cpp
)
add_library(GYO::Animation ALIAS gyo_animation)

target_include_directories(gyo_animation
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_compile_features(gyo_animation PUBLIC cxx_std_20)
# Links to core, ecs and orchestration are written here; links to other Modules
# come from config/modules.csv (O-6).
target_link_libraries(gyo_animation PUBLIC GYO::Base GYO::Math)
gyo_link_registered_dependencies(animation)
if(MSVC)
    target_compile_options(gyo_animation PRIVATE /W4 /permissive-)
else()
    target_compile_options(gyo_animation PRIVATE -Wall -Wextra -Wpedantic)
endif()
