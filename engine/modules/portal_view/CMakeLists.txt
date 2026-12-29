# The portal_view Module (docs/architecture/target/v2/portal-view.zh-Hant.md): what a camera sees through the portals, a camera
# and a picture for each. In the source World; the render World draws it as any camera's. Not carried by default
# (config/modules.csv).
add_library(gyo_portal_view STATIC
    src/PortalViewModule.cpp
)
add_library(GYO::PortalView ALIAS gyo_portal_view)

target_include_directories(gyo_portal_view PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)

# Links to core, ecs and orchestration are written here; links to other Modules (portal, camera, transform, render and its
# source World end) come from config/modules.csv (O-6).
target_link_libraries(gyo_portal_view PUBLIC GYO::Base GYO::Kernel GYO::Orchestration GYO::Math)
gyo_link_registered_dependencies(portal_view)
target_compile_features(gyo_portal_view PUBLIC cxx_std_20)
if(MSVC)
    target_compile_options(gyo_portal_view PRIVATE /W4 /permissive-)
else()
    target_compile_options(gyo_portal_view PRIVATE -Wall -Wextra -Wpedantic)
endif()
