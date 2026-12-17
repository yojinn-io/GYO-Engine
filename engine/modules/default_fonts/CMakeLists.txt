# The engine's default fonts (docs/architecture/target/v2/default-fonts.zh-Hant.md): the font files under fonts/,
# inside the library, as Godot embeds its default font (scene/theme/SCsub) and Bevy its FiraMono (bevy_text's
# default_font feature). Bytes only: what puts them into a World's UiText is world_default_fonts; Dear ImGui's
# tools take them through world_imgui's options. A product that links neither carries none of these bytes.
#
# Each font: its file under fonts/ and the function (src/EmbeddedFontBytes.hpp) that gives its bytes.
set(gyo_default_fonts
    "fonts/BIZUDPGothic-Regular.ttf=BizUdpGothicRegular"
    "fonts/NotoSansTC-Regular.otf=NotoSansTcRegular")
set(gyo_default_fonts_sources "")
foreach(entry IN LISTS gyo_default_fonts)
    string(REPLACE "=" ";" entry "${entry}")
    list(GET entry 0 font_file)
    list(GET entry 1 font_function)
    set(font_path "${CMAKE_CURRENT_SOURCE_DIR}/${font_file}")
    set(font_embedded "${CMAKE_CURRENT_BINARY_DIR}/generated/${font_function}.cpp")
    add_custom_command(OUTPUT "${font_embedded}"
        COMMAND "${CMAKE_COMMAND}" -DINPUT=${font_path} -DOUTPUT=${font_embedded} -DFUNCTION=${font_function}
                -P "${CMAKE_CURRENT_SOURCE_DIR}/EmbedFont.cmake"
        DEPENDS "${font_path}" "${CMAKE_CURRENT_SOURCE_DIR}/EmbedFont.cmake"
        COMMENT "Embedding the engine's font ${font_file}"
        VERBATIM)
    list(APPEND gyo_default_fonts_sources "${font_embedded}")
endforeach()

add_library(gyo_default_fonts STATIC
    src/DefaultFonts.cpp
    ${gyo_default_fonts_sources}
)
add_library(GYO::DefaultFonts ALIAS gyo_default_fonts)

target_include_directories(gyo_default_fonts
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src
)

# Links to core are written here; the register row has no Module dependency (O-6).
target_link_libraries(gyo_default_fonts PUBLIC GYO::Base)
gyo_link_registered_dependencies(default_fonts)
target_compile_features(gyo_default_fonts PUBLIC cxx_std_20)
if(MSVC)
    target_compile_options(gyo_default_fonts PRIVATE /W4 /permissive- /bigobj)
else()
    target_compile_options(gyo_default_fonts PRIVATE -Wall -Wextra -Wpedantic)
endif()

# The fonts' licenses, for the package notices (build/cmake/GyoLicenses.cmake): a product that links this library
# ships both fonts.
gyo_third_party_license(gyo_default_fonts NAME "BIZ UDPGothic (font)" FILES fonts/BIZUDPGothic-OFL.txt)
gyo_third_party_license(gyo_default_fonts NAME "Noto Sans CJK TC (font)" FILES fonts/NotoSansTC-OFL.txt)
