# world_default_fonts (docs/architecture/target/v2/default-fonts.zh-Hant.md): the World end of default_fonts. It adds
# the engine's fonts (or the author's list) to world_ui's UiText as fallbacks when the World is made.
add_library(gyo_world_default_fonts STATIC
    src/WorldDefaultFontsModule.cpp
)
add_library(GYO::WorldDefaultFonts ALIAS gyo_world_default_fonts)

target_include_directories(gyo_world_default_fonts
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src
)

# Links to core, ecs and orchestration are written here; links to other Modules come from config/modules.csv (O-6).
target_link_libraries(gyo_world_default_fonts PUBLIC GYO::Base GYO::Kernel GYO::Orchestration)
gyo_link_registered_dependencies(world_default_fonts)
target_compile_features(gyo_world_default_fonts PUBLIC cxx_std_20)
if(MSVC)
    target_compile_options(gyo_world_default_fonts PRIVATE /W4 /permissive- /utf-8)
else()
    target_compile_options(gyo_world_default_fonts PRIVATE -Wall -Wextra -Wpedantic)
endif()
