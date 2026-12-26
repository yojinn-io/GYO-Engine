# imgui_render (config/plugins.csv; docs/architecture/target/v2/tools-port-declaration.zh-Hant.md, section 4.2): Dear
# ImGui's draw data in the render World, one 2D pass over one camera; it reads the extracted data only.
add_library(gyo_imgui_render STATIC
    src/ImguiRenderPlugin.cpp
)
add_library(GYO::ImguiRender ALIAS gyo_imgui_render)

target_include_directories(gyo_imgui_render PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

# GYO::Imgui and the Modules come from config/plugins.csv (O-6).
target_link_libraries(gyo_imgui_render PUBLIC GYO::Base GYO::Kernel GYO::Orchestration GYO::Math)
gyo_link_registered_dependencies(imgui_render)
target_compile_features(gyo_imgui_render PUBLIC cxx_std_20)
if(MSVC)
    target_compile_options(gyo_imgui_render PRIVATE /W4 /permissive-)
    target_compile_definitions(gyo_imgui_render PRIVATE NOMINMAX)
else()
    target_compile_options(gyo_imgui_render PRIVATE -Wall -Wextra -Wpedantic)
endif()

# The tests need both halves (world_imgui writes what this draws): only when world_imgui is built too.
if(BUILD_TESTING AND TARGET GYO::WorldImgui)
    add_subdirectory(tests)
endif()
