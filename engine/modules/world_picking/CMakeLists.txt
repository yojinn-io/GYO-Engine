# world_picking (docs/architecture/target/v2/picking.zh-Hant.md, section World end): picking's World end. It maps
# input's Messages to PointerInput, keeps where each pointer is for the backends, steps picking and sends its events
# twice, triggered at their targets and as PickingMessage, and keeps PickingInteraction. Its settings are data
# (Design Invariant PK-5): the engine's file below, the author's over it.
# The engine's settings (data/picking_settings.defaults.json), carried in the program as bytes: the engine has no catalog of
# its own. An edit to the file configures again.
set(settings_file "${CMAKE_CURRENT_SOURCE_DIR}/data/picking_settings.defaults.json")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${settings_file}")
file(READ "${settings_file}" settings_hex HEX)
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," settings_bytes "${settings_hex}")
configure_file(src/SettingsText.cpp.in "${CMAKE_CURRENT_BINARY_DIR}/generated/SettingsText.cpp" @ONLY)

add_library(gyo_world_picking STATIC
    src/PickingSettings.cpp
    src/WorldPickingModule.cpp
    "${CMAKE_CURRENT_BINARY_DIR}/generated/SettingsText.cpp"
)
add_library(GYO::WorldPicking ALIAS gyo_world_picking)

target_include_directories(gyo_world_picking
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src
)

# Links to core, ecs and orchestration are written here; links to other Modules come from config/modules.csv (O-6).
target_link_libraries(gyo_world_picking PUBLIC GYO::Base GYO::Kernel GYO::Orchestration GYO::Time)
gyo_link_registered_dependencies(world_picking)
target_compile_features(gyo_world_picking PUBLIC cxx_std_20)
if(MSVC)
    target_compile_options(gyo_world_picking PRIVATE /W4 /permissive- /utf-8)
else()
    target_compile_options(gyo_world_picking PRIVATE -Wall -Wextra -Wpedantic)
endif()
