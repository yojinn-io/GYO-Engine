# physics_picking (docs/architecture/target/v2/picking.zh-Hant.md, section backends): picking's 3D backend.
# PickColliders hits the colliders of physics_3d with world_picking's PointerRays of the 3D cameras. Not carried by
# default (config/modules.csv).
add_library(gyo_physics_picking STATIC
    src/PhysicsPickingModule.cpp
)
add_library(GYO::PhysicsPicking ALIAS gyo_physics_picking)

target_include_directories(gyo_physics_picking PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)

# Links to core, ecs and orchestration are written here; links to other Modules come from config/modules.csv (O-6).
target_link_libraries(gyo_physics_picking PUBLIC GYO::Base GYO::Kernel GYO::Orchestration)
gyo_link_registered_dependencies(physics_picking)
target_compile_features(gyo_physics_picking PUBLIC cxx_std_20)
if(MSVC)
    target_compile_options(gyo_physics_picking PRIVATE /W4 /permissive- /utf-8)
else()
    target_compile_options(gyo_physics_picking PRIVATE -Wall -Wextra -Wpedantic)
endif()
