# The animation_model Module (docs/architecture/target/v2/animation.zh-Hant.md sections 6 and 7): an animation profile
# on a skeleton. The gyo.bone_masks Data Contract (read through the JSON Module) and its asset loader, Bind (the
# profile's clips and masks to a skeleton and a clip pool), CheckCoverage, and Evaluate, which poses a skeleton from a
# playback plan. Not part of any World (library_only in config/modules.csv).
add_library(gyo_animation_model STATIC
    src/Binding.cpp
    src/BoneMasksCodec.cpp
    src/BoneMasksLoader.cpp
    src/Evaluate.cpp
)
add_library(GYO::AnimationModel ALIAS gyo_animation_model)

target_include_directories(gyo_animation_model
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_compile_features(gyo_animation_model PUBLIC cxx_std_20)
# Links to core, ecs and orchestration are written here; links to other Modules
# come from config/modules.csv (O-6).
target_link_libraries(gyo_animation_model PUBLIC GYO::Base GYO::Math)
gyo_link_registered_dependencies(animation_model)
if(MSVC)
    target_compile_options(gyo_animation_model PRIVATE /W4 /permissive-)
else()
    target_compile_options(gyo_animation_model PRIVATE -Wall -Wextra -Wpedantic)
endif()
