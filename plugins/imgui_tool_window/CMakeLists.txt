# imgui_tool_window (config/plugins.csv; docs/architecture/target/v2/tools-port-declaration.zh-Hant.md, section 4.2, points 5
# and 8): what every tool's window repeats in its document World (the UI camera, the file dialogs' tags and books, the
# prompt before a window with unsaved changes closes) and the tool Product's two Worlds.
add_library(gyo_imgui_tool_window STATIC
    src/ToolProduct.cpp
    src/ImguiToolWindowPlugin.cpp
)
add_library(GYO::ImguiToolWindow ALIAS gyo_imgui_tool_window)

target_include_directories(gyo_imgui_tool_window PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

# GYO::Imgui, GYO::WorldImgui and the Modules it reads and writes come from config/plugins.csv (O-6).
target_link_libraries(gyo_imgui_tool_window PUBLIC GYO::Base GYO::Kernel GYO::Orchestration GYO::Math)
gyo_link_registered_dependencies(imgui_tool_window)
target_compile_features(gyo_imgui_tool_window PUBLIC cxx_std_20)
if(MSVC)
    target_compile_options(gyo_imgui_tool_window PRIVATE /W4 /permissive- /utf-8)
    target_compile_definitions(gyo_imgui_tool_window PRIVATE NOMINMAX)
else()
    target_compile_options(gyo_imgui_tool_window PRIVATE -Wall -Wextra -Wpedantic)
endif()

# The tests run the plugin in a tool's Product without a backend, which needs imgui_render too.
if(BUILD_TESTING AND TARGET GYO::ImguiRender)
    add_subdirectory(tests)
endif()
