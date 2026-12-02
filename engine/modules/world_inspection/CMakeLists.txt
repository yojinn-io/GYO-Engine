# The maintenance channel (docs/architecture/target/v2/world-inspection-declaration.zh-Hant.md; Design
# Invariants in docs/architecture/target/v2/world-inspection.zh-Hant.md): an author chooses it by linking it and
# calling Inspect in a World's build; it reads the Kernel's public read surface and writes logging records.
add_library(gyo_world_inspection STATIC
    src/Inspect.cpp
    src/Snapshot.cpp
)
add_library(GYO::WorldInspection ALIAS gyo_world_inspection)

target_include_directories(gyo_world_inspection PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_compile_features(gyo_world_inspection PUBLIC cxx_std_20)
# Links to core, ecs and orchestration are written here; links to other Modules
# come from config/modules.csv (O-6).
target_link_libraries(gyo_world_inspection PUBLIC GYO::Kernel GYO::Orchestration)
gyo_link_registered_dependencies(world_inspection)
if(MSVC)
    target_compile_options(gyo_world_inspection PRIVATE /W4 /permissive-)
else()
    target_compile_options(gyo_world_inspection PRIVATE -Wall -Wextra -Wpedantic)
endif()
