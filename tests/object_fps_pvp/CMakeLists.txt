# Object_FPS_PVP's own tests, carried over from master's tests/object_fps_pvp
# for the units the logic library carries (porting inventory, section 8), and
# the port's own (port declaration, section 3).
# Headless: no window, GPU, audio device or network socket.
gyo_get_game_target(object_fps_pvp logic object_fps_pvp_logic)
# object_fps_pvp.<name>.<n>: the cases "<name>:*" of a test executable, an entry for each range "<first>:<last>" of them in
# doctest's order (--first/--last). The last range is to be open, so a case added at the end is run.
function(gyo_object_fps_pvp_parts name executable)
    set(part 0)
    foreach(range IN LISTS ARGN)
        math(EXPR part "${part} + 1")
        string(REPLACE ":" ";" bounds "${range}")
        list(GET bounds 0 first)
        list(GET bounds 1 last)
        set(arguments "--test-case=${name}:*" "--first=${first}")
        if(NOT last STREQUAL "")
            list(APPEND arguments "--last=${last}")
        endif()
        add_test(NAME object_fps_pvp.${name}.${part} COMMAND ${executable} ${arguments})
        set_tests_properties(object_fps_pvp.${name}.${part} PROPERTIES LABELS "cpu" TIMEOUT 300
            FAIL_REGULAR_EXPRESSION "test cases: +0 [|]")
    endforeach()
endfunction()

# The arena's map reader (data/ArenaMap) is in the world library, with the voxel_map Module it reads through.
gyo_get_game_target(object_fps_pvp world object_fps_pvp_world)
add_executable(gyo_object_fps_pvp_logic_tests
    TestMain.cpp
    AdmissionTokenTests.cpp
    AnimationTests.cpp
    ArenaTests.cpp
    CharacterFileTests.cpp
    ConfigTests.cpp
    ControlsTests.cpp
    BlockBodyTests.cpp
    BrainTests.cpp
    DoorPictureTests.cpp
    FocusCardTests.cpp
    HitFeedbackTests.cpp
    HudTests.cpp
    InventoryRulesTests.cpp
    InventoryTooltipTests.cpp
    InterpolationTests.cpp
    OverheadTests.cpp
    LoadThreadsTests.cpp
    MeleeAttackTests.cpp
    MonsterVoiceTests.cpp
    NoticingTests.cpp
    PlanarMovementTests.cpp
    PlayerRosterTests.cpp
    RoundTextsTests.cpp
    RulesTests.cpp
    SkiesTests.cpp
    SkyCourseTests.cpp
    SurfacesTests.cpp
    SoundCuesTests.cpp)
# SoundCuesTests loads the shipped sounds with the Engine's WavLoader.
target_link_libraries(gyo_object_fps_pvp_logic_tests PRIVATE ${object_fps_pvp_logic} ${object_fps_pvp_world} GYO::Audio GYO::Json doctest::doctest)
# The game's own content files the parsers are checked against; the sounds and the controls, whose values are their
# authors' to change, are the tests' own (data/content).
target_compile_definitions(gyo_object_fps_pvp_logic_tests PRIVATE
    PVP_CONTENT_ROOT="${GYO_REPOSITORY_ROOT}/assets/object_fps_pvp"
    PVP_HIT_FEEDBACK_PATH="${GYO_REPOSITORY_ROOT}/assets/object_fps_pvp/ui/hit_feedback.json"
    PVP_SOUND_SETTINGS_PATH="${CMAKE_CURRENT_SOURCE_DIR}/data/content/audio/sfx.json"
    PVP_CONTROLS_PATH="${CMAKE_CURRENT_SOURCE_DIR}/data/content/controls/controls.json"
    PVP_ADMISSION_VECTORS="${GYO_REPOSITORY_ROOT}/games/object_fps_pvp/services/token/testdata/admission_vectors.txt"
    PVP_ROSTER_VECTOR="${GYO_REPOSITORY_ROOT}/games/object_fps_pvp/services/matches/testdata/roster_line.txt")
if(MSVC)
    target_compile_options(gyo_object_fps_pvp_logic_tests PRIVATE /W4 /permissive- /utf-8)
    target_compile_definitions(gyo_object_fps_pvp_logic_tests PRIVATE NOMINMAX)
else()
    target_compile_options(gyo_object_fps_pvp_logic_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
add_test(NAME object_fps_pvp.logic COMMAND gyo_object_fps_pvp_logic_tests)
set_tests_properties(object_fps_pvp.logic PROPERTIES LABELS "cpu" TIMEOUT 60)

# The content the game's World and Client tests play (PVP_CONTENT_ROOT): the shipped content with the files of data/content
# in place of the shipped ones -- the weapons, the items, the loot tables, the expeditions, the sounds, the controls and
# the props, whose values are their authors' to change, not a test's to know, and the monster of the shipped scene, without
# the brain that would hunt every test's player. The lists stay the shipped ones, but for the expeditions': a new weapon or
# item is there, as shipped, a new expedition is not. What is checked of the shipped data itself reads it where it is
# (PVP_SHIPPED_ROOT). The list of the files is written to a file of its own: the content is laid out again
# when one goes, too. The editor's drafts are no content: _editor is left out by the pattern, not from the list after it,
# which would configure the build again for every draft.
set(object_fps_pvp_shipped "${GYO_REPOSITORY_ROOT}/assets/object_fps_pvp")
set(object_fps_pvp_tested "${CMAKE_CURRENT_BINARY_DIR}/content")
file(GLOB object_fps_pvp_top_files LIST_DIRECTORIES false CONFIGURE_DEPENDS "${object_fps_pvp_shipped}/*")
file(GLOB_RECURSE object_fps_pvp_tested_files CONFIGURE_DEPENDS "${object_fps_pvp_shipped}/[^_]*/*" "${CMAKE_CURRENT_SOURCE_DIR}/data/content/*")
list(APPEND object_fps_pvp_tested_files ${object_fps_pvp_top_files})
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/content-files.txt" CONTENT "${object_fps_pvp_tested_files}" @ONLY)
add_custom_command(OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/content.stamp"
    COMMAND "${CMAKE_COMMAND}" -E rm -rf "${object_fps_pvp_tested}"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory "${object_fps_pvp_shipped}" "${CMAKE_CURRENT_SOURCE_DIR}/data/content" "${object_fps_pvp_tested}"
    COMMAND "${CMAKE_COMMAND}" -E rm -rf "${object_fps_pvp_tested}/_editor"
    COMMAND "${CMAKE_COMMAND}" -E touch "${CMAKE_CURRENT_BINARY_DIR}/content.stamp"
    DEPENDS ${object_fps_pvp_tested_files} "${CMAKE_CURRENT_BINARY_DIR}/content-files.txt"
    COMMENT "Laying out the content the object_fps_pvp tests play" VERBATIM)
add_custom_target(gyo_object_fps_pvp_tested_content DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/content.stamp")

# The game in a World: a lone Match the test steers, and a Match with Clients over
# the net Module's memory links (no socket), one fixed step a frame.
gyo_get_game_target(object_fps_pvp world object_fps_pvp_world)
add_executable(gyo_object_fps_pvp_world_tests world/TestMain.cpp world/WorldTests.cpp world/AdmissionTests.cpp
    world/ReplaceTests.cpp world/LocalTests.cpp world/MapLoadTests.cpp world/RuleLayerTests.cpp world/ContentTests.cpp world/ExpeditionTests.cpp
    world/NameTests.cpp world/InteractionTests.cpp world/SceneTests.cpp world/DoorTests.cpp world/SafehouseTests.cpp
    world/TargetTests.cpp world/InventoryTests.cpp world/PickupTests.cpp world/PlayerActionTests.cpp world/LootTests.cpp world/ItemRequestTests.cpp world/OutsideRequestTests.cpp world/ItemPlanTests.cpp world/ItemStepTests.cpp world/ItemTreeTests.cpp world/SearchTests.cpp world/HandInTests.cpp world/SwitchTests.cpp world/HoldingTests.cpp world/DryFireTests.cpp world/EffectTests.cpp world/UseItemTests.cpp world/LegSwitchTests.cpp
    world/AnimationBaselineTests.cpp world/AnimationProfileTests.cpp world/CorpseTests.cpp world/BodyHistoryTests.cpp world/LagCompensationTests.cpp world/BodyHitTests.cpp world/WalkTests.cpp
    world/CharacterKindTests.cpp world/MonsterBoltTests.cpp world/MonsterCircleTests.cpp world/MonsterTests.cpp world/MonsterLootTests.cpp world/MonsterGivesTests.cpp world/MonsterMeleeTests.cpp world/MonsterMindTests.cpp world/MonsterNoticeTests.cpp world/MonsterRouteTests.cpp world/MonsterPatrolTests.cpp world/MonsterPlacesTests.cpp world/MonsterStrikeTests.cpp world/MonsterLandingTests.cpp world/MonsterAreaTests.cpp world/ExtractionTests.cpp world/NavigationTests.cpp world/LootChestTests.cpp world/PortalRoomTests.cpp world/PropTests.cpp world/SceneFieldTests.cpp world/SceneBindingTests.cpp world/DescriptionTests.cpp world/ContentCheckTests.cpp world/MonsterModelTests.cpp world/MonsterPoseTests.cpp
    hitbox/ViewGrid.cpp hitbox/HitboxCoverage.cpp hitbox/HitboxCoverageTests.cpp hitbox/HitboxFit.cpp hitbox/HitboxFitTests.cpp)
# The game's src: how a monster's corpse lies (world/Corpses.hpp), asked for directly (world/MonsterPoseTests.cpp).
target_include_directories(gyo_object_fps_pvp_world_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/world" "${GYO_REPOSITORY_ROOT}/games/object_fps_pvp/src")
target_link_libraries(gyo_object_fps_pvp_world_tests PRIVATE ${object_fps_pvp_world} GYO::Json GYO::Navigation doctest::doctest)
gyo_product_units(gyo_object_fps_pvp_world_tests MODULES physics_3d)
add_dependencies(gyo_object_fps_pvp_world_tests gyo_object_fps_pvp_tested_content)
target_compile_definitions(gyo_object_fps_pvp_world_tests PRIVATE
    PVP_CONTENT_ROOT="${object_fps_pvp_tested}"
    PVP_SHIPPED_ROOT="${object_fps_pvp_shipped}"
    PVP_MAPS_SOURCE="${object_fps_pvp_shipped}/maps-src"
    PVP_DESCRIPTION="${GYO_REPOSITORY_ROOT}/games/object_fps_pvp/editor/description.json"
    PVP_TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data")
if(MSVC)
    target_compile_options(gyo_object_fps_pvp_world_tests PRIVATE /W4 /permissive- /utf-8 /bigobj)
    target_compile_definitions(gyo_object_fps_pvp_world_tests PRIVATE NOMINMAX)
else()
    target_compile_options(gyo_object_fps_pvp_world_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
# What the editor's contract has examples of (tools/editor/docs/game-contract.zh-Hant.md 3). Without the editor in the
# tree the game's other tests stand (AGENTS.md 1.8).
set(object_fps_pvp_editor_contract "${GYO_REPOSITORY_ROOT}/tests/editor/contract")
if(EXISTS "${object_fps_pvp_editor_contract}")
    target_compile_definitions(gyo_object_fps_pvp_world_tests PRIVATE PVP_EDITOR_CONTRACT="${object_fps_pvp_editor_contract}")
else()
    message(STATUS "object_fps_pvp: no tests/editor/contract, the tests of the editor's examples are not built")
endif()
# In six entries, cut as the Client's below: of three, the first took over its 300 s on a slow run of the Windows runner
# (#784, 2027-01-01). By the cases' time on a macOS machine and the time each of the three took on that runner, each is
# 101 to 112 s there (864 cases), so under 170 s in such a run. Six since the monsters on models (943 cases, 2027-01-02): by
# the cases' time on a macOS machine, four entries at once, each is 70 to 125 s; not timed on that runner yet. Each starts
# with a file's first case, but the second: world/ContentCheckTests.cpp alone is a third of the whole. A case marked skip
# is not counted by --first and --last.
gyo_object_fps_pvp_parts(world gyo_object_fps_pvp_world_tests "1:60" "61:162" "163:414" "415:528" "529:614" "615:")

# The description the level editor reads is the one the game's program writes (tools-level-objects declaration 3.4).
gyo_get_game_target(object_fps_pvp inspect object_fps_pvp_inspect)
add_test(NAME object_fps_pvp.description
    COMMAND "${CMAKE_COMMAND}" "-DINSPECT=$<TARGET_FILE:${object_fps_pvp_inspect}>"
        "-DCOMMITTED=${GYO_REPOSITORY_ROOT}/games/object_fps_pvp/editor/description.json"
        "-DBAKE=${CMAKE_BINARY_DIR}/content/object_fps_pvp/bake.json"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/description"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/inspect/DescriptionFileTests.cmake")
set_tests_properties(object_fps_pvp.description PROPERTIES LABELS "cpu" TIMEOUT 60)
# How the program answers the level editor's check, and how it ends (tools-level-objects declaration 4).
add_test(NAME object_fps_pvp.check
    COMMAND "${CMAKE_COMMAND}" "-DINSPECT=$<TARGET_FILE:${object_fps_pvp_inspect}>"
        "-DCONTENT=${GYO_REPOSITORY_ROOT}/assets/object_fps_pvp"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/check"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/inspect/CheckProgramTests.cmake")
set_tests_properties(object_fps_pvp.check PROPERTIES LABELS "cpu" TIMEOUT 60)
# How it writes what a map is baked with, and how it ends (pvp-nav-recalculate declaration 3).
add_test(NAME object_fps_pvp.nav_settings
    COMMAND "${CMAKE_COMMAND}" "-DINSPECT=$<TARGET_FILE:${object_fps_pvp_inspect}>"
        "-DCONTENT=${GYO_REPOSITORY_ROOT}/assets/object_fps_pvp"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/nav_settings"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/inspect/NavSettingsTests.cmake")
set_tests_properties(object_fps_pvp.nav_settings PROPERTIES LABELS "cpu" TIMEOUT 60)

# The search's measurement (inventory-i4-search declaration 6): run by hand, not a ctest.
add_executable(gyo_object_fps_pvp_search_budget SearchBudget.cpp)
target_include_directories(gyo_object_fps_pvp_search_budget PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}/world")
target_link_libraries(gyo_object_fps_pvp_search_budget PRIVATE ${object_fps_pvp_world} GYO::Json doctest::doctest)
gyo_product_units(gyo_object_fps_pvp_search_budget MODULES physics_3d)
add_dependencies(gyo_object_fps_pvp_search_budget gyo_object_fps_pvp_tested_content)
target_compile_definitions(gyo_object_fps_pvp_search_budget PRIVATE
    PVP_CONTENT_ROOT="${object_fps_pvp_tested}"
    PVP_SHIPPED_ROOT="${object_fps_pvp_shipped}"
    PVP_TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data")
if(MSVC)
    target_compile_options(gyo_object_fps_pvp_search_budget PRIVATE /W4 /permissive- /utf-8 /bigobj)
    target_compile_definitions(gyo_object_fps_pvp_search_budget PRIVATE NOMINMAX)
else()
    target_compile_options(gyo_object_fps_pvp_search_budget PRIVATE -Wall -Wextra -Wpedantic)
endif()

# The core PvP script (mode-config declaration, section 5): the game's three ends play a fixed sequence of inputs and
# print every World's authority digest at every frame. The A/B of a change runs the build before it and the build
# after it on one machine and compares the lines; here it runs with --check: it went through every path it is for.
add_executable(gyo_object_fps_pvp_core_script script/CorePvpScript.cpp)
target_link_libraries(gyo_object_fps_pvp_core_script PRIVATE ${object_fps_pvp_world})
gyo_product_units(gyo_object_fps_pvp_core_script MODULES physics_3d)
# Its script is written for the weapons as they are there: how many shots a kill takes.
add_dependencies(gyo_object_fps_pvp_core_script gyo_object_fps_pvp_tested_content)
target_compile_definitions(gyo_object_fps_pvp_core_script PRIVATE PVP_CONTENT_ROOT="${object_fps_pvp_tested}")
if(MSVC)
    target_compile_options(gyo_object_fps_pvp_core_script PRIVATE /W4 /permissive- /utf-8 /bigobj)
    target_compile_definitions(gyo_object_fps_pvp_core_script PRIVATE NOMINMAX)
else()
    target_compile_options(gyo_object_fps_pvp_core_script PRIVATE -Wall -Wextra -Wpedantic)
endif()
add_test(NAME object_fps_pvp.core_script COMMAND gyo_object_fps_pvp_core_script --check)
set_tests_properties(object_fps_pvp.core_script PROPERTIES LABELS "cpu" TIMEOUT 120)

# The Client without a window or a GPU: its Game World and its Render World (no sdl_gpu; the picture is read at the
# Submit stage), a Match and a second Client over memory links, the content through the asset Module, the input
# and window Messages written by a test System.
gyo_get_game_target(object_fps_pvp client object_fps_pvp_client)
add_executable(gyo_object_fps_pvp_client_tests world/TestMain.cpp client/ClientTests.cpp client/HitMarkTests.cpp client/HudTests.cpp client/MerchantTests.cpp
    client/InventoryScreenTests.cpp client/MonsterMarkTests.cpp
    client/OverheadTests.cpp client/PlayRequestTests.cpp client/QuestTests.cpp client/SaveTests.cpp client/WireShapeTests.cpp client/ConsoleTests.cpp
    client/DeveloperModeTests.cpp)
# The game's src: which of the HUD's blocks show, tested by itself (client/HudTests.cpp), and SceneLight's materials, asked
# for directly (a model of several materials the test makes itself).
target_include_directories(gyo_object_fps_pvp_client_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/world" "${GYO_REPOSITORY_ROOT}/games/object_fps_pvp/src")
# The Gateway's tests answer as the Gateway through gyo_test_loopback_listener (tests/common/os).
target_link_libraries(gyo_object_fps_pvp_client_tests PRIVATE ${object_fps_pvp_client} GYO::PortalView GYO::Threads GYO::RenderWorld GYO::BootLogo GYO::Timeline GYO::WorldTimeline gyo_test_loopback_listener
    doctest::doctest)
gyo_product_units(gyo_object_fps_pvp_client_tests MODULES physics_3d render_world world_render camera_render sprite_render mesh_render visibility
    portal portal_view world_picking world_ui ui_render world_timeline world_performance_overlay performance_overlay_render)
add_dependencies(gyo_object_fps_pvp_client_tests gyo_object_fps_pvp_tested_content)
target_compile_definitions(gyo_object_fps_pvp_client_tests PRIVATE
    PVP_CONTENT_ROOT="${object_fps_pvp_tested}"
    PVP_SHIPPED_ROOT="${object_fps_pvp_shipped}"
    PVP_TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data")
if(MSVC)
    target_compile_options(gyo_object_fps_pvp_client_tests PRIVATE /W4 /permissive- /utf-8 /bigobj)
    # The tests call the C library's getenv, which MSVC deprecates (C4996) for its own *_s functions.
    target_compile_definitions(gyo_object_fps_pvp_client_tests PRIVATE _CRT_SECURE_NO_WARNINGS)
    target_compile_definitions(gyo_object_fps_pvp_client_tests PRIVATE NOMINMAX)
else()
    target_compile_options(gyo_object_fps_pvp_client_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
# Twenty-six ctest entries that run in parallel, each a range of the "client:" cases in their order (doctest's
# --first/--last; the last range is open, so a case added at the end is run): the cases wait for the maps the asset
# threads read (Setup::Loaded), and one process took up to 118 s on the macOS runner (2026-11-26, big map #364). The
# ranges are cut by the cases' time on the Windows runner, the slowest: it is estimated from each case's time on another
# machine and the time each earlier range took on that runner (615 cases, 2026-12-30, by the times of a Linux host and
# that runner's of #720: at most 115 s, the last 80 s; the eight of a monster in its area are cut out on their own
# since, 201:214 with the two of its voice, not timed there yet; so are the ten of a monster's model, 527:536, 108 s
# there; the three of the lag compensation are in 1:18, one of an item request in 397:402; what was 467: is two since
# the ambience's cases, 92 and 86 s by the estimate, 2027-01-01, and the first of these two again, as 474:515 took 224 s
# there: about 115 and 125 s, 2027-01-02). One run of that runner can take about 1.5 times another: a range is to stay
# under 200 s in such a run too, so under 133 s by the estimate. The order is by file and line; look at it before
# cutting (doctest -ltc -r=xml): a build that names some files by a relative path has another. The last range is the
# shorter of its two, for the cases to come; cut them again when one entry takes about twice another (doctest
# --duration=true gives each case's time).
gyo_object_fps_pvp_parts(client gyo_object_fps_pvp_client_tests "1:18" "19:21" "22:80" "81:108" "109:172" "173:200" "201:214" "215:245" "246:279"
    "280:289" "290:296" "297:321" "322:341" "342:369" "370:382" "383:396" "397:402" "403:408"
    "409:424" "425:449" "450:473" "474:504" "505:516" "517:526" "527:536" "537:")

# The Client program: the window and the GPU device open, the content loads, 30 frames are drawn and shown, and it
# closes its window and exits with 0 -- the lobby (main), and the Client with --connect (no Match: it shows that it
# is connecting; main_connect). Label gpu, as object_connect.main.
gyo_get_game_target(object_fps_pvp main object_fps_pvp_main)
add_test(NAME object_fps_pvp.main COMMAND ${object_fps_pvp_main} --frames 30)
set_tests_properties(object_fps_pvp.main PROPERTIES LABELS "gpu" TIMEOUT 120)
add_test(NAME object_fps_pvp.main_connect COMMAND ${object_fps_pvp_main} --frames 30 --connect 127.0.0.1:40000)
set_tests_properties(object_fps_pvp.main_connect PROPERTIES LABELS "gpu" TIMEOUT 120)
# An SDL assertion ends the run instead of showing SDL's dialog (SDL_ASSERT=abort; render-pipeline declaration 14.9).
set_property(TEST object_fps_pvp.main object_fps_pvp.main_connect APPEND PROPERTY ENVIRONMENT "SDL_ASSERT=abort")

# The changing sky's shader on a GPU, against the light computed from the same formulas (client/SkyShaderTests.cpp): through
# the adapter's interface as sdl_gpu's own tests, no window. The shader is the one the product's content has.
add_executable(gyo_object_fps_pvp_sky_shader_tests TestMain.cpp client/SkyShaderTests.cpp)
target_link_libraries(gyo_object_fps_pvp_sky_shader_tests PRIVATE ${object_fps_pvp_logic}
    GYO::Asset GYO::Image GYO::ImageHdr GYO::Render GYO::SDLGPU gyo_sdl_unattended_assertions doctest::doctest)
target_include_directories(gyo_object_fps_pvp_sky_shader_tests PRIVATE "${GYO_REPOSITORY_ROOT}/plugins/sdl_gpu/src")
target_compile_definitions(gyo_object_fps_pvp_sky_shader_tests PRIVATE
    PVP_CONTENT_ROOT="${GYO_REPOSITORY_ROOT}/assets/object_fps_pvp"
    PVP_STAGED_CONTENT="$<TARGET_FILE_DIR:${object_fps_pvp_main}>/assets/object_fps_pvp")
if(MSVC)
    target_compile_options(gyo_object_fps_pvp_sky_shader_tests PRIVATE /W4 /permissive- /utf-8)
    target_compile_definitions(gyo_object_fps_pvp_sky_shader_tests PRIVATE NOMINMAX)
else()
    target_compile_options(gyo_object_fps_pvp_sky_shader_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
add_dependencies(gyo_object_fps_pvp_sky_shader_tests gyo_object_fps_pvp--content)
add_test(NAME object_fps_pvp.sky_shader COMMAND gyo_object_fps_pvp_sky_shader_tests)
set_tests_properties(object_fps_pvp.sky_shader PROPERTIES LABELS "gpu" TIMEOUT 120)

# What the editor's contract has examples of (tools/editor/docs/game-contract.zh-Hant.md 4). Without the editor in the
# tree the game's other tests stand (AGENTS.md 1.8). --play with a request that is not one: refused before the window
# opens, with 2.
set(object_fps_pvp_editor_contract "${GYO_REPOSITORY_ROOT}/tests/editor/contract")
if(EXISTS "${object_fps_pvp_editor_contract}")
    target_compile_definitions(gyo_object_fps_pvp_client_tests PRIVATE PVP_EDITOR_CONTRACT="${object_fps_pvp_editor_contract}")
    add_test(NAME object_fps_pvp.main_play_request_wrong COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:${object_fps_pvp_main}>"
        "-DREQUEST=${object_fps_pvp_editor_contract}/play_answer.json" -P "${CMAKE_CURRENT_SOURCE_DIR}/client/PlayRefused.cmake")
    set_tests_properties(object_fps_pvp.main_play_request_wrong PROPERTIES LABELS "cpu" TIMEOUT 60)
else()
    message(STATUS "object_fps_pvp: no tests/editor/contract, the tests of the editor's examples are not built")
endif()

# When the editor lets a clip's sounds be heard, against the game's own. Without the tools in the tree the game's other
# tests stand (AGENTS.md 1.8).
set(object_fps_pvp_tool_playback "${GYO_REPOSITORY_ROOT}/tools/model_viewer/playback")
if(EXISTS "${object_fps_pvp_tool_playback}/CMakeLists.txt")
    add_subdirectory("${object_fps_pvp_tool_playback}" model_viewer_playback)
    target_link_libraries(gyo_object_fps_pvp_client_tests PRIVATE gyo_model_viewer_playback)
    target_compile_definitions(gyo_object_fps_pvp_client_tests PRIVATE PVP_HAS_TOOL_PLAYBACK=1)
else()
    message(STATUS "object_fps_pvp: no tools/model_viewer/playback, the test of when the editor plays a clip's sounds is not built")
endif()

# The Match program: it reads the content the tests play, for the expedition it is asked for, listens on a UDP port and
# stops itself after 64 steps (one second). Label network: it opens a socket.
gyo_get_game_target(object_fps_pvp match object_fps_pvp_match)
add_test(NAME object_fps_pvp.match COMMAND ${object_fps_pvp_match} --port 0 --ticks 64 --expedition pvp_training_v1 --content "${object_fps_pvp_tested}")
set_tests_properties(object_fps_pvp.match PROPERTIES LABELS "network" TIMEOUT 60)
# --load-threads outside 1 to 8 (big-map declaration 17.8): the Match still plays, on the machine's choice, and says
# that it ignored the count.
add_test(NAME object_fps_pvp.match_load_threads COMMAND ${object_fps_pvp_match} --port 0 --ticks 1 --load-threads 100)
set_tests_properties(object_fps_pvp.match_load_threads PROPERTIES LABELS "network" TIMEOUT 60
    PASS_REGULAR_EXPRESSION "--load-threads 100 is outside 1 to 8: the map loads on [2-8] threads")

# --team-rules names a team rule that is not installed (map-is-map declaration 2.3): the Match does not start, and says so.
add_test(NAME object_fps_pvp.match_team_rules_unknown COMMAND ${object_fps_pvp_match} --port 0 --ticks 1 --team-rules no_such_team_rules)
set_tests_properties(object_fps_pvp.match_team_rules_unknown PROPERTIES LABELS "cpu" TIMEOUT 60
    PASS_REGULAR_EXPRESSION "no installed team rule has the id 'no_such_team_rules'")

# --saves is gone with the save service (save-loadout declaration 6.7): the Match refuses it as an unknown argument.
add_test(NAME object_fps_pvp.match_saves_unknown COMMAND ${object_fps_pvp_match} --port 0 --ticks 1 --saves 127.0.0.1:40100)
set_tests_properties(object_fps_pvp.match_saves_unknown PROPERTIES LABELS "cpu" TIMEOUT 60
    PASS_REGULAR_EXPRESSION "unknown argument '--saves'")

# The Match executable as the matches service starts it (gateway declaration, segment 2): its key on the standard
# input, listening on its port; a bad key refuses to start. It is asked for expeditions by their ids: the tests' own
# content. Go on the host; label network (a real UDP port).
gyo_get_game_target(object_fps_pvp match object_fps_pvp_match_target)
add_test(NAME object_fps_pvp.match_process
    COMMAND "${CMAKE_COMMAND}" -E env GOWORK=off "GYO_PVP_MATCH=$<TARGET_FILE:${object_fps_pvp_match_target}>"
        "GYO_PVP_CONTENT=${object_fps_pvp_tested}"
        "${GYO_GO_EXECUTABLE}" test -count=1 -v -run "TestTheRealMatch" ./services/matches/
    WORKING_DIRECTORY "${GYO_REPOSITORY_ROOT}/games/object_fps_pvp")
set_tests_properties(object_fps_pvp.match_process PROPERTIES LABELS "network" TIMEOUT 120)

# The whole line (game-flow declaration, segment 3): every service in one Go test process, real Matches, and the
# Client test program's "network:" case through the Gateway over UDP; and its "network-room:" case (two Clients in one
# room). The Matches play the content the Client's tests do: another's rules are refused. Go on the host; label network.
gyo_get_game_target(object_fps_pvp match object_fps_pvp_match_for_client)
add_test(NAME object_fps_pvp.gateway_client
    COMMAND "${CMAKE_COMMAND}" -E env GOWORK=off "GYO_PVP_MATCH=$<TARGET_FILE:${object_fps_pvp_match_for_client}>"
        "GYO_PVP_CONTENT=${object_fps_pvp_tested}"
        "GYO_PVP_CLIENT_TESTS=$<TARGET_FILE:gyo_object_fps_pvp_client_tests>"
        "${GYO_GO_EXECUTABLE}" test -count=1 -v -run "TestTheRealClientPlaysThroughTheGateway|TestTwoClientsInARoom" ./services/stack/
    WORKING_DIRECTORY "${GYO_REPOSITORY_ROOT}/games/object_fps_pvp")
set_tests_properties(object_fps_pvp.gateway_client PROPERTIES LABELS "network" TIMEOUT 240)
# The retired names (v8-arch-gyo2-interact-door step 0): the game-flow Scene was renamed Screen, and this check keeps
# the old identifiers and file names from coming back. -B: no bytecode is written into the source tree.
find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_test(NAME object_fps_pvp.retired_names
    COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/naming/retired_names.py" --root "${GYO_REPOSITORY_ROOT}")
add_test(NAME object_fps_pvp.retired_names_selftest
    COMMAND "${Python3_EXECUTABLE}" -B -m unittest discover -s "${CMAKE_CURRENT_SOURCE_DIR}/naming" -p "test_retired_names.py" -v)
set_tests_properties(object_fps_pvp.retired_names object_fps_pvp.retired_names_selftest PROPERTIES LABELS "cpu" TIMEOUT 60)
