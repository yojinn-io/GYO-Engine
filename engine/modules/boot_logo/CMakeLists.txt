# The engine's boot logo (docs/architecture/target/v2/boot-logo.zh-Hant.md): over the first frames of the World that
# draws, the engine's picture (assets/gyo_boot_logo.png, inside the program) or the author's, then faded out.
set(gyo_boot_logo_png "${CMAKE_CURRENT_SOURCE_DIR}/assets/gyo_boot_logo.png")
set(gyo_boot_logo_embedded "${CMAKE_CURRENT_BINARY_DIR}/generated/EngineLogoPng.cpp")
add_custom_command(OUTPUT "${gyo_boot_logo_embedded}"
    COMMAND "${CMAKE_COMMAND}" -DINPUT=${gyo_boot_logo_png} -DOUTPUT=${gyo_boot_logo_embedded}
            -P "${CMAKE_CURRENT_SOURCE_DIR}/EmbedPng.cmake"
    DEPENDS "${gyo_boot_logo_png}" "${CMAKE_CURRENT_SOURCE_DIR}/EmbedPng.cmake"
    COMMENT "Embedding the engine's boot logo"
    VERBATIM)

add_library(gyo_boot_logo STATIC
    src/BootLogoModule.cpp
    src/BootLogoPass.cpp
    src/BootLogoState.cpp
    "${gyo_boot_logo_embedded}"
)
add_library(GYO::BootLogo ALIAS gyo_boot_logo)

target_include_directories(gyo_boot_logo
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src
)

# Links to core, ecs and orchestration are written here; render, render_world, world_time, image and asset come from
# config/modules.csv (O-6). camera's CameraTargetSizes and world_asset's AssetOptions are types render links PUBLIC.
target_link_libraries(gyo_boot_logo PUBLIC GYO::Base GYO::Kernel GYO::Orchestration GYO::Math)
gyo_link_registered_dependencies(boot_logo)
target_compile_features(gyo_boot_logo PUBLIC cxx_std_20)
if(MSVC)
    target_compile_options(gyo_boot_logo PRIVATE /W4 /permissive- /bigobj)
    target_compile_definitions(gyo_boot_logo PRIVATE NOMINMAX)
else()
    target_compile_options(gyo_boot_logo PRIVATE -Wall -Wextra -Wpedantic)
endif()
