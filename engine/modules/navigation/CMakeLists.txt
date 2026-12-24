# The navigation Module: the walkable surface a tool bakes (gyo.nav_mesh and gyo.nav_tile) read and validated, the
# nearest walkable point, the path from one point to another, and the asset loaders of both
# (docs/architecture/target/v2/navigation.zh-Hant.md). Pure functions over an immutable mesh: no World, no clock, no
# physics, no map format and no baking. Not part of any World (library_only in config/modules.csv).
add_library(gyo_navigation STATIC
    src/FindPath.cpp
    src/NavMesh.cpp
    src/NavMeshDocument.cpp
    src/NavMeshLoaders.cpp
)
add_library(GYO::Navigation ALIAS gyo_navigation)

target_include_directories(gyo_navigation PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)

target_compile_features(gyo_navigation PUBLIC cxx_std_20)
# Links to core are written here; links to other Modules come from config/modules.csv (O-6).
target_link_libraries(gyo_navigation PUBLIC GYO::Base GYO::Math)
gyo_link_registered_dependencies(navigation)
if(MSVC)
    target_compile_options(gyo_navigation PRIVATE /W4 /permissive-)
else()
    target_compile_options(gyo_navigation PRIVATE -Wall -Wextra -Wpedantic)
endif()
