# effect_render (docs/architecture/target/v2/render-effects-declaration.zh-Hant.md, E.2, E.4 and E.5; Bevy's ecosystem
# has bevy_hanabi): simulates the source World's particle emitters and trails in the render World and queues them as 3D
# draws.
add_library(gyo_effect_render STATIC
    src/EffectRenderModule.cpp
)
add_library(GYO::EffectRender ALIAS gyo_effect_render)

target_include_directories(gyo_effect_render PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

# Links to core, ecs and orchestration are written here; links to other Modules come from config/modules.csv (O-6).
target_link_libraries(gyo_effect_render PUBLIC GYO::Base GYO::Kernel GYO::Orchestration)
gyo_link_registered_dependencies(effect_render)
target_compile_features(gyo_effect_render PUBLIC cxx_std_20)
if(MSVC)
    target_compile_options(gyo_effect_render PRIVATE /W4 /permissive-)
else()
    target_compile_options(gyo_effect_render PRIVATE -Wall -Wextra -Wpedantic)
endif()
