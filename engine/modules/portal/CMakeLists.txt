# The portal Module (docs/architecture/target/v2/portal.zh-Hant.md): a pair of openings that lead to each other, and
# the arithmetic of going through one. No camera and no drawing (portal_view's), so a World without either carries it.
add_library(gyo_portal STATIC
    src/Portal.cpp
    src/PortalModule.cpp
)
add_library(GYO::Portal ALIAS gyo_portal)

target_include_directories(gyo_portal PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)

# Links to core, ecs and orchestration are written here; transform comes from config/modules.csv (O-6).
target_link_libraries(gyo_portal PUBLIC GYO::Base GYO::Kernel GYO::Orchestration GYO::Math)
gyo_link_registered_dependencies(portal)
target_compile_features(gyo_portal PUBLIC cxx_std_20)
if(MSVC)
    target_compile_options(gyo_portal PRIVATE /W4 /permissive-)
else()
    target_compile_options(gyo_portal PRIVATE -Wall -Wextra -Wpedantic)
endif()
