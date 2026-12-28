# AssetBuilder: the catalog registration, import, the build manifest, build and check with the model_events
# converter, bake, the operations and the command line. The content roots are made by the tests; the model is the model
# Module's contract fixture, the sounds are written by the tests. No game is linked; the alignment with
# object_fps_pvp's readers is the separate target below, built only when that game is.
add_executable(gyo_asset_builder_tests
    BakeTests.cpp BuildTests.cpp ImportTests.cpp ItemDbTests.cpp ManifestTests.cpp OperationsTests.cpp RegistrationTests.cpp TestMain.cpp)
target_link_libraries(gyo_asset_builder_tests PRIVATE
    gyo_asset_builder_core GYO::Asset GYO::Json GYO::Model GYO::Shell doctest::doctest)
target_compile_definitions(gyo_asset_builder_tests PRIVATE
    GYO_ASSET_BUILDER_MODEL="${GYO_REPOSITORY_ROOT}/tests/common/model/contract/skinned_bar.fbx"
    GYO_ASSET_BUILDER_WORK="${CMAKE_CURRENT_BINARY_DIR}/work"
    GYO_ASSET_BUILDER_BAKE_PROBE="$<TARGET_FILE:gyo_asset_builder_bake_probe>"
    GYO_REPOSITORY_ASSETS="${GYO_REPOSITORY_ROOT}/assets"
    GYO_ASSET_BUILDER_TWO_REGION_MAP="${GYO_REPOSITORY_ROOT}/tests/voxel_map_editor/fixtures/sample_map"
    GYO_ASSET_CONTRACT_CATALOG="${GYO_REPOSITORY_ROOT}/tests/common/asset/contract/valid/unknown-members-kept/asset_catalog.json")
if(MSVC)
    target_compile_options(gyo_asset_builder_tests PRIVATE /W4 /permissive- /utf-8)
    target_compile_definitions(gyo_asset_builder_tests PRIVATE NOMINMAX)
else()
    target_compile_options(gyo_asset_builder_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
# The build bake.json's command runs in the bake tests (BakeProbe.cpp).
add_executable(gyo_asset_builder_bake_probe BakeProbe.cpp)
target_compile_features(gyo_asset_builder_bake_probe PRIVATE cxx_std_20)
add_dependencies(gyo_asset_builder_tests gyo_asset_builder_bake_probe)
add_test(NAME gyo_asset_builder_tests COMMAND gyo_asset_builder_tests)
set_tests_properties(gyo_asset_builder_tests PROPERTIES LABELS "cpu" TIMEOUT 120)

add_test(NAME gyo_asset_builder.cli
    COMMAND ${CMAKE_COMMAND} "-DBUILDER=$<TARGET_FILE:gyo_asset_builder>" "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/cli-work"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/CliTests.cmake")
set_tests_properties(gyo_asset_builder.cli PROPERTIES LABELS "cpu" TIMEOUT 120)

# AssetBuilder against object_fps_pvp's reading of what it writes (asset-builder-declaration 4.11): only with that game
# in the build (AGENTS.md 1.8: without the game, AssetBuilder and its other tests stand). The test links the game's
# logic library; AssetBuilder does not (1.7). The content is the game's shipped files the example names.
if("object_fps_pvp" IN_LIST GYO_ACTIVE_GAMES)
    gyo_get_game_target(object_fps_pvp logic _gyo_asset_builder_game_logic)
    add_executable(gyo_asset_builder_alignment_tests AlignmentTests.cpp ItemAlignmentTests.cpp TestMain.cpp)
    target_link_libraries(gyo_asset_builder_alignment_tests PRIVATE
        gyo_asset_builder_core ${_gyo_asset_builder_game_logic} GYO::Asset GYO::Json doctest::doctest)
    target_compile_definitions(gyo_asset_builder_alignment_tests PRIVATE
        GYO_ASSET_BUILDER_MODEL="${GYO_REPOSITORY_ROOT}/tests/common/model/contract/skinned_bar.fbx"
        GYO_ASSET_BUILDER_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/fixtures"
        GYO_ASSET_BUILDER_ITEM_DB="${GYO_REPOSITORY_ROOT}/tests/item_editor/fixtures/shipped/items/items.item_db.json"
        GYO_ASSET_BUILDER_GAME_CONTENT="${GYO_REPOSITORY_ROOT}/assets/object_fps_pvp"
        GYO_ASSET_BUILDER_GAME_ITEMS="${GYO_REPOSITORY_ROOT}/tests/object_fps_pvp/data/content/items"
        GYO_ASSET_BUILDER_WORK="${CMAKE_CURRENT_BINARY_DIR}/alignment-work")
    if(MSVC)
        target_compile_options(gyo_asset_builder_alignment_tests PRIVATE /W4 /permissive- /utf-8)
        target_compile_definitions(gyo_asset_builder_alignment_tests PRIVATE NOMINMAX)
    else()
        target_compile_options(gyo_asset_builder_alignment_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME gyo_asset_builder.alignment COMMAND gyo_asset_builder_alignment_tests)
    set_tests_properties(gyo_asset_builder.alignment PROPERTIES LABELS "cpu" TIMEOUT 120)
endif()
