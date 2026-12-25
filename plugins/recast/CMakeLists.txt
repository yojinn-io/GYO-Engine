# The Recast Plugin (config/plugins.csv, library_only; docs/architecture/target/v2/navigation.zh-Hant.md, "The Recast
# Plugin"): where a body can stand among solid boxes, as convex polygons. For tools that bake navigation data: a tool
# asks the build for it with gyo_request_plugins(recast) and links GYO::Recast; no product carries it. Nothing is
# downloaded or built when no tool asks.
#
# Recast (Zlib) appears only in src/adapters/recast/ and is linked by tools only (Design Invariant NV-5).
include(FetchContent)

# Recast 1.6.0, the tag's commit (the version Godot carries), checked by its SHA-256 so the fetched content cannot
# move. Its own build files (the demo, Detour) are not used: the sources are listed here.
FetchContent_Declare(recast
    URL https://github.com/recastnavigation/recastnavigation/archive/6dc1667f580357e8a2154c28b7867bea7e8ad3a7.tar.gz
    URL_HASH SHA256=f565cc91b85df95a656cfc672e41c02e8aa44ba2363905aa8277ce20ea87491d
    SOURCE_SUBDIR gyo-no-upstream-cmake
)
FetchContent_MakeAvailable(recast)

set(gyo_recast_sources
    Recast.cpp RecastAlloc.cpp RecastArea.cpp RecastAssert.cpp RecastContour.cpp RecastFilter.cpp RecastLayers.cpp
    RecastMesh.cpp RecastMeshDetail.cpp RecastRasterization.cpp RecastRegion.cpp)
list(TRANSFORM gyo_recast_sources PREPEND "${recast_SOURCE_DIR}/Recast/Source/")
add_library(gyo_recast_upstream STATIC ${gyo_recast_sources})
target_include_directories(gyo_recast_upstream SYSTEM PUBLIC "${recast_SOURCE_DIR}/Recast/Include")
target_compile_features(gyo_recast_upstream PUBLIC cxx_std_20)
# Warnings in Recast's own sources are not GYO's to fix.
target_compile_options(gyo_recast_upstream PRIVATE $<IF:$<CXX_COMPILER_ID:MSVC>,/w,-w>)
gyo_third_party_license(gyo_recast_upstream NAME "Recast Navigation" FILES "${recast_SOURCE_DIR}/License.txt")

add_library(gyo_recast STATIC src/adapters/recast/WalkableSurface.cpp)
add_library(GYO::Recast ALIAS gyo_recast)
target_include_directories(gyo_recast PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_features(gyo_recast PUBLIC cxx_std_20)
target_link_libraries(gyo_recast PUBLIC GYO::Base GYO::Math PRIVATE gyo_recast_upstream)
gyo_link_registered_dependencies(recast)
if(MSVC)
    target_compile_options(gyo_recast PRIVATE /W4 /permissive-)
else()
    target_compile_options(gyo_recast PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
