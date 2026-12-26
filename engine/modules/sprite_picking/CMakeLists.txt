# sprite_picking (docs/architecture/target/v2/picking.zh-Hant.md, section backends): picking's 2D backend. PickSprites
# hits the sprites the 2D cameras draw with world_picking's PointerRays, on render's SpriteBounds. Not carried by
# default (config/modules.csv).
add_library(gyo_sprite_picking STATIC
    src/SpritePickingModule.cpp
)
add_library(GYO::SpritePicking ALIAS gyo_sprite_picking)

target_include_directories(gyo_sprite_picking PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)

# Links to core, ecs and orchestration are written here; links to other Modules come from config/modules.csv (O-6).
target_link_libraries(gyo_sprite_picking PUBLIC GYO::Base GYO::Kernel GYO::Orchestration)
gyo_link_registered_dependencies(sprite_picking)
target_compile_features(gyo_sprite_picking PUBLIC cxx_std_20)
if(MSVC)
    target_compile_options(gyo_sprite_picking PRIVATE /W4 /permissive- /utf-8)
else()
    target_compile_options(gyo_sprite_picking PRIVATE -Wall -Wextra -Wpedantic)
endif()
