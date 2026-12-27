# AssetBuilder: a command line that brings files into a content root and makes game data from authors' documents.
# import copies a file in and registers it; build reads the content root's asset_build.json and turns each source
# document into the game's files through a converter chosen by the formats, registering what is new; check says
# what a build would change; bake runs a product's content target in a configured build directory and reports
# what became of each file. The catalog's format and rules are asset's (GYO::Asset); a sound and a model are read
# as the game reads them, with the audio and model Modules' loaders (GYO::Audio, GYO::Model). It links no game: a
# converter holds the knowledge of the formats it writes, and tests/asset_builder holds it equal to the game's.
# Files go through engine/io, JSON through the json Module.
#
# Registration alone, on asset: what a tool that writes a content root of its own links (the editor), without the
# loaders of sounds and models.
add_library(gyo_asset_builder_registration STATIC src/CatalogEdits.cpp src/Registration.cpp)
target_include_directories(gyo_asset_builder_registration PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_features(gyo_asset_builder_registration PUBLIC cxx_std_20)
target_link_libraries(gyo_asset_builder_registration PUBLIC GYO::Base GYO::Asset PRIVATE GYO::Json)

add_library(gyo_asset_builder_core STATIC
    src/Bake.cpp
    src/Build.cpp
    src/ContentAccess.cpp
    src/ContentWrite.cpp
    src/Converter.cpp
    src/converters/ItemDb.cpp
    src/converters/ModelEvents.cpp
    src/FileAccess.cpp
    src/Import.cpp
    src/Loaders.cpp
    src/Manifest.cpp
    src/OutputRecord.cpp
    src/Operations.cpp
    src/StrictJson.cpp
)
target_include_directories(gyo_asset_builder_core
    PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include"
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_compile_features(gyo_asset_builder_core PUBLIC cxx_std_20)
target_link_libraries(gyo_asset_builder_core
    PUBLIC gyo_asset_builder_registration GYO::Base GYO::Asset GYO::Shell GYO::Json
    PRIVATE GYO::Audio GYO::Model GYO::VoxelMap GYO::IO GYO::OS
)

add_executable(gyo_asset_builder src/Main.cpp)
target_compile_features(gyo_asset_builder PRIVATE cxx_std_20)
# The UTF-8 command line and console come from the OS layer.
target_link_libraries(gyo_asset_builder PRIVATE gyo_asset_builder_core GYO::OS)
gyo_tool_install_target(TARGET gyo_asset_builder ROLE main)

foreach(_target IN ITEMS gyo_asset_builder_registration gyo_asset_builder_core gyo_asset_builder)
    if(MSVC)
        target_compile_options(${_target} PRIVATE /W4 /permissive- /utf-8)
        target_compile_definitions(${_target} PRIVATE NOMINMAX)
    else()
        target_compile_options(${_target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endforeach()
