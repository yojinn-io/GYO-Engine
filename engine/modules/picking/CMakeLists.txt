# The picking Module (docs/architecture/target/v2/picking.zh-Hant.md): pointers and their inputs, the hits backends
# report, the pointer events and StepPicking, the state machine of hover, presses, clicks, drags, drops and cancels,
# as a pure function. No World, no clock, no backend (Design Invariant PK-1). Not part of any World (library_only in
# config/modules.csv); world_picking is its World end.
add_library(gyo_picking STATIC
    src/PickingState.cpp
    src/StepPicking.cpp
)
add_library(GYO::Picking ALIAS gyo_picking)

target_include_directories(gyo_picking
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_compile_features(gyo_picking PUBLIC cxx_std_20)
# Links to core, ecs and orchestration are written here; links to other Modules come from config/modules.csv (O-6).
target_link_libraries(gyo_picking PUBLIC GYO::Base GYO::Math GYO::Kernel GYO::Time)
gyo_link_registered_dependencies(picking)
# StepPicking.cpp is ported from it: its text, verbatim, for the package notices (build/cmake/GyoLicenses.cmake).
gyo_third_party_license(gyo_picking NAME "Bevy (picking)" FILES licenses/Bevy-LICENSE-MIT.txt)
if(MSVC)
    target_compile_options(gyo_picking PRIVATE /W4 /permissive- /utf-8)
else()
    target_compile_options(gyo_picking PRIVATE -Wall -Wextra -Wpedantic)
endif()
