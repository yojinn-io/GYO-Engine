# The imgui Plugin (config/plugins.csv, library_only): Dear ImGui itself, the tools' font inside the library and the
# data the two halves hand over (docs/architecture/target/v2/tools-port-declaration.zh-Hant.md, section 4.2). The
# build layer adds this directory only when a product carries an imgui Plugin or GYO_PLUGINS names one, so Dear
# ImGui is neither downloaded nor built otherwise (as SDL-2 asks of SDL).
#
# world_imgui (the source World's half: the context, input, widgets) and imgui_render (the render World's half: the
# extract and the pass) are rows of their own, in plugins/world_imgui and plugins/imgui_render.
include(FetchContent)

# Dear ImGui 1.92.5 (master's version), pinned to the tag's commit so the fetched content cannot move. Its own build
# files (examples) are not used: the four core sources are listed here, with misc/cpp/imgui_stdlib (InputText over a
# std::string, which the tools' text fields use); no platform or renderer backend is built (world_imgui feeds input's
# and window's data in, imgui_render turns the draw data into render's commands).
FetchContent_Declare(imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG 6d910d5487d11ca567b61c7824b0c78c569d62f0
    SOURCE_SUBDIR gyo-no-upstream-cmake
)
FetchContent_MakeAvailable(imgui)

# The tools' CJK font (BIZ UDPGothic 1.051, SIL OFL 1.1, fonts/BIZUDPGothic-OFL.txt) inside the library, as Goxel
# embeds its fonts (tools/create_assets.py): a tool shows Chinese and Japanese with no content root, nothing more to
# package, no game asset read and no system font looked for (declaration section 4.2, point 4; L-4).
set(gyo_imgui_font "${CMAKE_CURRENT_SOURCE_DIR}/fonts/BIZUDPGothic-Regular.ttf")
set(gyo_imgui_font_embedded "${CMAKE_CURRENT_BINARY_DIR}/generated/ToolFont.cpp")
add_custom_command(OUTPUT "${gyo_imgui_font_embedded}"
    COMMAND "${CMAKE_COMMAND}" -DINPUT=${gyo_imgui_font} -DOUTPUT=${gyo_imgui_font_embedded}
            -P "${CMAKE_CURRENT_SOURCE_DIR}/EmbedFont.cmake"
    DEPENDS "${gyo_imgui_font}" "${CMAKE_CURRENT_SOURCE_DIR}/EmbedFont.cmake"
    COMMENT "Embedding the tools' font"
    VERBATIM)

add_library(gyo_imgui STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/misc/cpp/imgui_stdlib.cpp
    src/ImguiFont.cpp
    src/ImguiCurrentContext.cpp
    "${gyo_imgui_font_embedded}"
)
add_library(GYO::Imgui ALIAS gyo_imgui)
target_include_directories(gyo_imgui PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_include_directories(gyo_imgui SYSTEM PUBLIC ${imgui_SOURCE_DIR} ${imgui_SOURCE_DIR}/misc/cpp)
# 32-bit indices (render's Pass2D::indices; declaration section 4.2, point 3, L-1): every unit that includes imgui.h
# sees the same ImDrawIdx.
target_compile_definitions(gyo_imgui PUBLIC "IMGUI_USER_CONFIG=\"plugins/imgui/ImguiConfig.hpp\"")
target_compile_features(gyo_imgui PUBLIC cxx_std_20)
target_link_libraries(gyo_imgui PUBLIC GYO::Base GYO::Math)
gyo_link_registered_dependencies(imgui)
# The licenses of Dear ImGui, of what it carries inside (stb's rectpack, textedit and truetype; its default font
# ProggyClean) and of the font embedded above, for the package notices (build/cmake/GyoLicenses.cmake). licenses/ holds
# the texts upstream keeps only inside its sources, verbatim.
gyo_third_party_license(gyo_imgui NAME "Dear ImGui" FILES "${imgui_SOURCE_DIR}/LICENSE.txt")
gyo_third_party_license(gyo_imgui NAME "Dear ImGui: stb (rectpack, textedit, truetype)"
                        FILES licenses/imstb-LICENSE.txt)
gyo_third_party_license(gyo_imgui NAME "Dear ImGui: ProggyClean (font)" FILES licenses/ProggyClean-NOTICE.txt)
gyo_third_party_license(gyo_imgui NAME "BIZ UDPGothic (font)" FILES fonts/BIZUDPGothic-OFL.txt)
# Warnings in Dear ImGui's own sources are not GYO's to fix; GYO's files keep the usual ones.
set_source_files_properties(${imgui_SOURCE_DIR}/imgui.cpp ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp ${imgui_SOURCE_DIR}/imgui_widgets.cpp ${imgui_SOURCE_DIR}/misc/cpp/imgui_stdlib.cpp
    PROPERTIES COMPILE_OPTIONS "$<IF:$<CXX_COMPILER_ID:MSVC>,/w,-w>")
if(MSVC)
    set_source_files_properties(src/ImguiFont.cpp src/ImguiCurrentContext.cpp PROPERTIES COMPILE_OPTIONS "/W4;/permissive-")
    target_compile_options(gyo_imgui PRIVATE /bigobj)
else()
    set_source_files_properties(src/ImguiFont.cpp src/ImguiCurrentContext.cpp PROPERTIES COMPILE_OPTIONS "-Wall;-Wextra;-Wpedantic")
endif()

