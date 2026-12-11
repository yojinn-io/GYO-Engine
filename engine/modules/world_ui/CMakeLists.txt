# world_ui (docs/architecture/target/v2/ui.zh-Hant.md, section 4.6): the World end of ui. It registers the roots, the
# actions, the frame's UI input and UiText, maps input to UiInput, spawns each root's canvas as element entities,
# updates, lays out and draws them with the appearance (the engine's, or the author's over it).
# The engine's appearance (data/ui_appearance.defaults.json, Design Invariant UI-11), carried in the program as bytes:
# the engine has no catalog of its own. An edit to the file configures again.
set(appearance_file "${CMAKE_CURRENT_SOURCE_DIR}/data/ui_appearance.defaults.json")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${appearance_file}")
file(READ "${appearance_file}" appearance_hex HEX)
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," appearance_bytes "${appearance_hex}")
configure_file(src/AppearanceText.cpp.in "${CMAKE_CURRENT_BINARY_DIR}/generated/AppearanceText.cpp" @ONLY)

add_library(gyo_world_ui STATIC
    src/WorldUiModule.cpp
    "${CMAKE_CURRENT_BINARY_DIR}/generated/AppearanceText.cpp"
)
add_library(GYO::WorldUi ALIAS gyo_world_ui)

target_include_directories(gyo_world_ui
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src
)

# Links to core, ecs and orchestration are written here; links to other Modules come from config/modules.csv (O-6).
target_link_libraries(gyo_world_ui PUBLIC GYO::Base GYO::Kernel GYO::Orchestration)
gyo_link_registered_dependencies(world_ui)
target_compile_features(gyo_world_ui PUBLIC cxx_std_20)
if(MSVC)
    target_compile_options(gyo_world_ui PRIVATE /W4 /permissive- /utf-8)
else()
    target_compile_options(gyo_world_ui PRIVATE -Wall -Wextra -Wpedantic)
endif()
