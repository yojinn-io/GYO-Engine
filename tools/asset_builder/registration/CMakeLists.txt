# Registration alone, on asset: what a tool that writes a content root of its own links, without the loaders of sounds
# and models. Such a tool adds this directory itself, as the builds that leave AssetBuilder out have no other way to it;
# whoever comes second finds it there.
if(TARGET gyo_asset_builder_registration)
    return()
endif()
add_library(gyo_asset_builder_registration STATIC ../src/CatalogEdits.cpp ../src/Registration.cpp)
target_include_directories(gyo_asset_builder_registration PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/../include")
target_compile_features(gyo_asset_builder_registration PUBLIC cxx_std_20)
target_link_libraries(gyo_asset_builder_registration PUBLIC GYO::Base GYO::Asset PRIVATE GYO::Json)
if(MSVC)
    target_compile_options(gyo_asset_builder_registration PRIVATE /W4 /permissive- /utf-8)
    target_compile_definitions(gyo_asset_builder_registration PRIVATE NOMINMAX)
else()
    target_compile_options(gyo_asset_builder_registration PRIVATE -Wall -Wextra -Wpedantic)
endif()
