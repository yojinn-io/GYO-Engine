# world_imgui (config/plugins.csv; docs/architecture/target/v2/tools-port-declaration.zh-Hant.md, section 4.2): Dear
# ImGui's context in the source World, input's and window's data fed in, the draw data copied out for imgui_render.
add_library(gyo_world_imgui STATIC
    src/WorldImguiPlugin.cpp
)
add_library(GYO::WorldImgui ALIAS gyo_world_imgui)

target_include_directories(gyo_world_imgui PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

# GYO::Imgui and the Modules it reads and writes come from config/plugins.csv (O-6); core/os gives the user's data
# directory for imgui.ini.
target_link_libraries(gyo_world_imgui PUBLIC GYO::Base GYO::Kernel GYO::Orchestration GYO::Math GYO::Time
                      PRIVATE GYO::OS)
gyo_link_registered_dependencies(world_imgui)
target_compile_features(gyo_world_imgui PUBLIC cxx_std_20)
if(MSVC)
    target_compile_options(gyo_world_imgui PRIVATE /W4 /permissive- /utf-8)
    target_compile_definitions(gyo_world_imgui PRIVATE NOMINMAX)
else()
    target_compile_options(gyo_world_imgui PRIVATE -Wall -Wextra -Wpedantic)
endif()
