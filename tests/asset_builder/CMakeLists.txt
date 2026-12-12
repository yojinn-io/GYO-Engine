# AssetBuilder: the catalog registration, import, the build manifest, build and check with the model_events
# converter, the operations and the command line. The content roots are made by the tests; the model is the model
# Module's contract fixture, the sounds are written by the tests. No game is linked; the alignment with
# object_fps_pvp's readers is the separate target below, built only when that game is.
add_executable(gyo_asset_builder_tests
    BuildTests.cpp ImportTests.cpp ManifestTests.cpp OperationsTests.cpp RegistrationTests.cpp TestMain.cpp)
target_link_libraries(gyo_asset_builder_tests PRIVATE
    gyo_asset_builder_core GYO::Asset GYO::Json GYO::Model GYO::Shell doctest::doctest)
target_compile_definitions(gyo_asset_builder_tests PRIVATE
    GYO_ASSET_BUILDER_MODEL="${GYO_REPOSITORY_ROOT}/tests/common/model/contract/skinned_bar.fbx"
    GYO_ASSET_BUILDER_WORK="${CMAKE_CURRENT_BINARY_DIR}/work"
    GYO_ASSET_CONTRACT_CATALOG="${GYO_REPOSITORY_ROOT}/tests/common/asset/contract/valid/unknown-members-kept/asset_catalog.json")
if(MSVC)
    target_compile_options(gyo_asset_builder_tests PRIVATE /W4 /permissive- /utf-8)
    target_compile_definitions(gyo_asset_builder_tests PRIVATE NOMINMAX)
else()
    target_compile_options(gyo_asset_builder_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
add_test(NAME gyo_asset_builder_tests COMMAND gyo_asset_builder_tests)
set_tests_properties(gyo_asset_builder_tests PROPERTIES LABELS "cpu" TIMEOUT 120)

add_test(NAME gyo_asset_builder.cli
    COMMAND ${CMAKE_COMMAND} "-DBUILDER=$<TARGET_FILE:gyo_asset_builder>" "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/cli-work"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/CliTests.cmake")
set_tests_properties(gyo_asset_builder.cli PROPERTIES LABELS "cpu" TIMEOUT 120)
