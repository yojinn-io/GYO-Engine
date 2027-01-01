# Object_FPS_PVP: the networked FPS ported from master's apps/object_fps_pvp.
# The porting inventory is docs/porting-inventory.zh-Hant.md in this directory;
# the port's declaration is docs/port-declaration.zh-Hant.md.
#
# logic: the game's rules that need no World, window, input, renderer, audio
# device or network: the arena files and the baked voxel geometry, the
# movement, stance and combat rules, the planar movement input, the hit
# feedback and the client view, the overhead labels' look, the sound cues, the Match's admission refusals and its admission token
# (include/object_fps_pvp/match/AdmissionToken.hpp, the services' token/token.go in C++).
# character: the player's character for the Match and the Client: the body's skeleton, its clips retargeted from
# the animation library, the pose of a moment (the game's layering over the model library's sampling), the hit
# shapes on its bones and the third-person weapon's mount (include/object_fps_pvp/character/CharacterRig.hpp).
# world: the game in a GYO World, the same at the Match and every Client
# (include/object_fps_pvp/world/PvpWorld.hpp): the players' components and
# input, the fixed-step Systems on physics_3d, the server authority, the
# replication and the rollback the Client predicts with.
# client: the Client's World around the game's (include/object_fps_pvp/client/ClientWorld.hpp): the controls, the
# first-person camera, the arena's model and the other players' stand-in bodies (render's 3D pipeline), the HUD
# (its 2D layer), the sounds, the shot a player's departure plays (world_timeline), and the World that draws (extracts
# from it).
# The client library also has the screens (include/object_fps_pvp/client/Screens.hpp: one Product, its Worlds replaced
# when the screen changes, the window open throughout; docs/game-flow-declaration.zh-Hant.md): the menu, the lobby
# and the room of the Gateway (its HTTP protocol v1: include/object_fps_pvp/client/Gateway.hpp; ui, world_ui,
# ui_render), the single player's room, the game.
# main: the Client (src/client_main.cpp) with the sdl_window, sdl_audio and sdl_gpu Plugins: the menu first; the
# screens change between two frames of sdl_window's runner.
# match: the Match (src/match_main.cpp), headless, listening on UDP.
# inspect: the game answering the level editor (src/inspect_main.cpp), headless; in the package for an editor beside it.
# services: the Gateway and the services behind it (docs/gateway-declaration.zh-Hant.md), a Go module of its own
# (go.mod here, the packages in services/): one executable, a subcommand per service. Native builds never need Go.
gyo_game_project()

gyo_game_add_library(logic OUT_TARGET object_fps_pvp_logic
    PUBLIC_LIBRARIES GYO::Math
    PRIVATE_LIBRARIES GYO::Json
    SOURCES
    src/data/AmbienceFields.cpp
    src/data/AnimEvents.cpp
    src/data/FieldTable.cpp
    src/data/JsonFields.cpp
    src/match/AdmissionRefusal.cpp
    src/match/AdmissionToken.cpp
    src/match/LoadThreads.cpp
    src/match/PlayerRoster.cpp
    src/present/Controls.cpp
    src/present/BlockBodies.cpp
    src/present/DoorPicture.cpp
    src/present/FocusCard.cpp
    src/present/InteractHold.cpp
    src/present/HitFeedback.cpp
    src/present/Hud.cpp
    src/present/Interpolation.cpp
    src/present/InventoryTooltip.cpp
    src/present/MonsterVoice.cpp
    src/present/Overhead.cpp
    src/present/RoundTexts.cpp
    src/present/Skies.cpp
    src/present/SkyCourse.cpp
    src/present/Surfaces.cpp
    src/present/SoundCues.cpp
    src/present/SoundSettings.cpp
    src/present/UiLines.cpp
    src/sim/AfterExtractRules.cpp
    src/sim/Arena.cpp
    src/sim/BlockColors.cpp
    src/sim/BodyParts.cpp
    src/sim/BodySize.cpp
    src/sim/Brain.cpp
    src/sim/CharacterList.cpp
    src/sim/CombatRules.cpp
    src/sim/DamageRules.cpp
    src/sim/DeathRules.cpp
    src/sim/DepartureRules.cpp
    src/sim/EffectDefinition.cpp
    src/sim/EquipmentSlotsJson.cpp
    src/sim/Flight.cpp
    src/sim/ItemDefinition.cpp
    src/sim/GivesField.cpp
    src/sim/MeleeAttack.cpp
    src/sim/Movement.cpp
    src/sim/MovementAbility.cpp
    src/sim/MovementRules.cpp
    src/sim/PlanarMovement.cpp
    src/sim/PlayerAnimation.cpp
    src/sim/EntryRules.cpp
    src/sim/HarmRules.cpp
    src/sim/LagCompensationRules.cpp
    src/sim/PlayerActionRules.cpp
    src/sim/ReachRules.cpp
    src/sim/RecordRules.cpp
    src/sim/SearchRules.cpp
    src/sim/SeatRules.cpp
    src/sim/TeammateRules.cpp
    src/sim/TimeLimitRules.cpp
    src/sim/Moods.cpp
    src/sim/Noticing.cpp
    src/sim/WeaponRules.cpp)
target_include_directories(${object_fps_pvp_logic} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")

gyo_game_add_library(character OUT_TARGET object_fps_pvp_character
    PUBLIC_LIBRARIES ${object_fps_pvp_logic} GYO::Model GYO::Animation GYO::AnimationModel
    PRIVATE_LIBRARIES GYO::Asset GYO::IO GYO::Json
    SOURCES
    src/character/BodyModel.cpp
    src/character/CharacterDefinition.cpp
    src/character/CharacterRig.cpp
    src/character/ModelFiles.cpp
    src/character/MonsterModel.cpp
    src/character/MonsterModelFile.cpp
    src/character/PrivateAssets.cpp
    src/character/Stride.cpp)
target_include_directories(${object_fps_pvp_character} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")

gyo_game_add_library(world OUT_TARGET object_fps_pvp_world
    PUBLIC_LIBRARIES ${object_fps_pvp_character} GYO::Kernel GYO::Orchestration GYO::WorldTime GYO::Rollback
        GYO::Authority GYO::EntityIds GYO::Net GYO::Transform GYO::Physics3d GYO::Portal GYO::VoxelMap GYO::Navigation GYO::Asset GYO::WorldAsset GYO::Json
    PRIVATE_LIBRARIES GYO::IO
    SOURCES
    src/data/ArenaMap.cpp
    src/world/ArenaLoad.cpp
    src/world/AssetKinds.cpp
    src/world/Bindings.cpp
    src/world/BodyHistory.cpp
    src/world/BodyHits.cpp
    src/world/MonsterPose.cpp
    src/world/Carried.cpp
    src/world/CarriedWire.cpp
    src/world/Config.cpp
    src/world/Corpses.cpp
    src/world/Containers.cpp
    src/world/ContentHash.cpp
    src/world/ContentReading.cpp
    src/world/ContentText.cpp
    src/world/Doors.cpp
    src/world/ContentCheck.cpp
    src/world/Fixtures.cpp
    src/world/FixtureShape.cpp
    src/world/FinalStats.cpp
    src/world/Flights.cpp
    src/world/Targets.cpp
    src/world/GameDescription.cpp
    src/world/GameSystems.cpp
    src/world/GroundItems.cpp
    src/world/Hurting.cpp
    src/world/ItemPlans.cpp
    src/world/ItemTree.cpp
    src/world/Loot.cpp
    src/world/Merchants.cpp
    src/world/Quests.cpp
    src/world/DropPlace.cpp
    src/world/LootChests.cpp
    src/world/Brains.cpp
    src/world/MonsterCrowd.cpp
    src/world/MonsterLoot.cpp
    src/world/MonsterMind.cpp
    src/world/MonsterPatrol.cpp
    src/world/MonsterRoute.cpp
    src/world/MonsterSpawns.cpp
    src/world/MonsterStrike.cpp
    src/world/MonsterParts.cpp
    src/world/Monsters.cpp
    src/world/Areas.cpp
    src/world/MoveItems.cpp
    src/world/NavCheck.cpp
    src/world/NavSettings.cpp
    src/world/OnOff.cpp
    src/world/Search.cpp
    src/world/ItemRequests.cpp
    src/world/SceneKinds.cpp
    src/world/Effects.cpp
    src/world/UseItems.cpp
    src/world/Expeditions.cpp
    src/world/Rules.cpp
    src/world/Interaction.cpp
    src/world/Pickups.cpp
    src/world/PlayerActions.cpp
    src/world/PortalRooms.cpp
    src/world/PortalScene.cpp
    src/world/Props.cpp
    src/world/RoundEnd.cpp
    src/world/RouteCheck.cpp
    src/world/RoundReport.cpp
    src/world/PvpWorld.cpp
    src/world/Scene.cpp
    src/world/SceneBindings.cpp
    src/world/Sight.cpp
    src/world/WalkBody.cpp
    src/world/WalkableGround.cpp)
# The rule layers and the team rule files are read with the game's JSON helpers (src/data/JsonFields.hpp, in the logic library).
target_include_directories(${object_fps_pvp_world} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
# PvpWorld.cpp's Systems and their templates pass MSVC's section limit of an object file (C1128).
if(MSVC)
    target_compile_options(${object_fps_pvp_world} PRIVATE /bigobj)
endif()

gyo_game_add_library(client OUT_TARGET object_fps_pvp_client
    PUBLIC_LIBRARIES ${object_fps_pvp_world} GYO::Asset GYO::Audio GYO::Camera GYO::Image GYO::Input GYO::Model GYO::Render
        GYO::Text GYO::Ui GYO::Window GYO::WorldAsset GYO::OS GYO::Http GYO::IO GYO::StateMachine GYO::SaveVersion GYO::PerformanceOverlay GYO::Logging
    PRIVATE_LIBRARIES GYO::Json GYO::Picking GYO::PortalView GYO::RenderWorld GYO::MeshRender GYO::Timeline GYO::WorldTimeline GYO::WorldLogging
    SOURCES
    src/client/ActionFace.cpp
    src/client/Ambience.cpp
    src/client/BoxModel.cpp
    src/client/ClientWorld.cpp
    src/client/Gateway.cpp
    src/client/GatewayScreen.cpp
    src/client/HitMarks.cpp
    src/client/HudShapes.cpp
    src/client/HudView.cpp
    src/client/DepartureView.cpp
    src/client/Console.cpp
    src/client/DeveloperConsole.cpp
    src/client/DeveloperMode.cpp
    src/client/CorpseView.cpp
    src/client/FixtureView.cpp
    src/client/FocusCardView.cpp
    src/client/GameEnd.cpp
    src/client/GroundView.cpp
    src/client/InteractionView.cpp
    src/client/InventoryScreen.cpp
    src/client/InventoryView.cpp
    src/client/ItemRequestsSent.cpp
    src/client/MonsterModelView.cpp
    src/client/MonsterView.cpp
    src/client/MonsterMarks.cpp
    src/client/MonsterSounds.cpp
    src/client/OwnHurt.cpp
    src/client/OwnStash.cpp
    src/client/PortalRoomsView.cpp
    src/client/PropView.cpp
    src/client/RemoteView.cpp
    src/client/TargetView.cpp
    src/client/LobbyScreen.cpp
    src/client/LocalFiles.cpp
    src/client/ModelDraw.cpp
    src/client/CarriedPlacer.cpp
    src/client/Merchants.cpp
    src/client/Overhead.cpp
    src/client/OverlayLines.cpp
    src/client/PlayRequest.cpp
    src/client/Quests.cpp
    src/client/ResumeScreen.cpp
    src/client/RoomScreen.cpp
    src/client/RoomChoices.cpp
    src/client/RoomWords.cpp
    src/client/RoundFigure.cpp
    src/client/RoundPage.cpp
    src/client/WaitingPage.cpp
    src/client/Save.cpp
    src/client/SceneLight.cpp
    src/client/ScreenFigures.cpp
    src/client/Screens.cpp
    src/client/SettingsInForce.cpp
    src/client/SettingsPage.cpp
    src/client/Settings.cpp
    src/client/SkyCourseView.cpp
    src/client/SkyView.cpp
    src/client/SoloScreen.cpp
    src/client/TimeUpPage.cpp
    src/client/WireShapes.cpp)
target_include_directories(${object_fps_pvp_client} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
# ClientWorld.cpp's Systems and their templates pass MSVC's section limit of an object file (C1128), as PvpWorld.cpp's.
if(MSVC)
    target_compile_options(${object_fps_pvp_client} PRIVATE /bigobj)
endif()

gyo_game_add_executable(main MAIN OUT_TARGET object_fps_pvp_main
    LIBRARIES ${object_fps_pvp_client} GYO::OS GYO::Threads GYO::MeshRender
    SOURCES
    src/client_main.cpp)
gyo_product_units(${object_fps_pvp_main} MODULES physics_3d render_world world_render camera_render sprite_render mesh_render visibility
    portal portal_view world_picking world_ui ui_render world_timeline world_performance_overlay performance_overlay_render
    PLUGINS sdl_window sdl_audio sdl_gpu)

gyo_game_add_executable(match OUT_TARGET object_fps_pvp_match
    LIBRARIES ${object_fps_pvp_world} GYO::OS GYO::Time GYO::Threads GYO::WorldAsset
    SOURCES
    src/match_main.cpp)
gyo_product_units(${object_fps_pvp_match} MODULES physics_3d)
# The Match is the product's second program: installed with it, next to the Client, where the Client's target stages
# the content both read.
gyo_install_product_target(TARGET ${object_fps_pvp_match} PRODUCT object_fps_pvp KIND game OWNER object_fps_pvp ROLE match)
add_dependencies(${object_fps_pvp_match} gyo_object_fps_pvp--content)

# inspect: what the level editor asks of the game (src/inspect_main.cpp).
gyo_game_add_executable(inspect OUT_TARGET object_fps_pvp_inspect
    LIBRARIES ${object_fps_pvp_world} GYO::IO GYO::OS
    SOURCES
    src/inspect_main.cpp)
target_include_directories(${object_fps_pvp_inspect} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
gyo_product_units(${object_fps_pvp_inspect} MODULES physics_3d)
# A downloaded editor has no build of the game to ask: tools/pack_editor.py takes this one from the package. A build here
# leaves it where it is, among what a player does not start.
if(GYO_ENABLE_PACKAGING)
    gyo_install_product_target(TARGET ${object_fps_pvp_inspect} PRODUCT object_fps_pvp KIND game OWNER object_fps_pvp ROLE inspect)
endif()

gyo_game_add_go_service(services PACKAGE ./services/cmd/services
    PLATFORMS windows-x64 linux-x64 macos-arm64 macos-x64)
