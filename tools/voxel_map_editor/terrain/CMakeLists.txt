# A grid, what of Goxel's is read into one, and the chunked map it is baked into, alone: what a tool that makes maps of
# its own links, without the bake of where a body can walk and its Plugin. Such a tool adds this directory itself, as the
# builds that leave the voxel map editor out have no other way to it; whoever comes second finds it there.
if(TARGET gyo_voxel_map_terrain)
    return()
endif()
add_library(gyo_voxel_map_terrain STATIC
    ../src/FileAccess.cpp
    ../src/GoxImport.cpp
    ../src/GridDocument.cpp
    ../src/MapBuild.cpp
    ../src/MergeBoxes.cpp
    ../src/Orientation.cpp
)
target_include_directories(gyo_voxel_map_terrain PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/../include")
target_compile_features(gyo_voxel_map_terrain PUBLIC cxx_std_20)
target_link_libraries(gyo_voxel_map_terrain PUBLIC GYO::Base GYO::Math GYO::VoxelMap PRIVATE GYO::Asset GYO::Image GYO::IO GYO::Json)
if(MSVC)
    target_compile_options(gyo_voxel_map_terrain PRIVATE /W4 /permissive- /utf-8)
    target_compile_definitions(gyo_voxel_map_terrain PRIVATE NOMINMAX)
else()
    target_compile_options(gyo_voxel_map_terrain PRIVATE -Wall -Wextra -Wpedantic)
endif()
