#pragma once

// The game's Client in three Worlds (live-frame-sim-thread declaration 4.3):
//
//   "Sim"    the World of world/PvpWorld.hpp as a client (K3: it predicts its own player) and the net Module; the
//            program lends it to its own thread (SDLWindowOptions::ownThreadWorlds), so a window held by the OS
//            (dragged, resized) does not stop the steps nor the packets.
//   "Frame"  what a player sees, hears and does (none of it writes decision data): the window, the input, the
//            cameras, the HUD, the characters, the sounds. It shows the Sim World's players as copies by their ids.
//   "Render" extracts from "Frame".
//
// They are the game screen of the Client's screens (Screens.hpp): the descriptions below read the Product's
// ScreenDirector, and register the game only in Screen::MultiGame (the Sim World elsewhere is empty; the Frame World is
// the screen's).
//
// Sim and Frame hand each other two things through one object of the Product (ClientExchange, each half behind its
// own lock): the Sim World's "out" puts the newest picture (its players, the arena, ClientView); the Frame World's
// "in" applies it. The Frame World's "out" adds the controls (the held keys and the view: the newest; the presses
// add up); the Sim World's "in" takes them. Neither waits for the other.
//
// Sim:
//   Main/PreUpdate   PrepareOwnInput the own Peer's PeerInput buffer
//   FixedUpdate/First WriteStepInput the controls -> the own Peer's PeerInput slot of the step that runs now, before
//                                   the net Module's ApplyInput (not while resimulating); a press goes to one step
//   Main/Update      NoteSessionEnd  the connection ended: why (ClientView::ended)
//                    SendHandIn      a HandInCarried for each send the Frame World asked (through the exchange)
//                    SendLeave       a LeaveMatch for each send the Frame World asked (through the exchange)
//                    NoteCarriedReplies the Match's newest receipt and settlement, its LeftMatch (ClientView::receipt,
//                                    outcome, left)
// Frame:
//   Main/PreUpdate   ReadControls   keys and mouse -> the controls (pointer taken or given back: window's cursor
//                                   grab; a box over the game, a UI root that takes the input and is shown, has it; the view; the held
//                                   keys; the presses)
//   Main/Update      ShowArena      while the World generates: the arena's map from the asset store (the same one the
//                                   Sim World reads), its regions' models made on the worker, then one Mesh3d per
//                                   region with its box (the visibility Module culls it); MapLoad says how far
//                    DecideHud      which blocks of the HUD show now, by the page and what the player does (HudShown);
//                                   FillHud, ShowRing, CoverHud and FitHudCamera after it: the HUD's document
//                                   (src/client/HudView.hpp), the ring around the crosshair, what the HUD camera
//                                   draws and how much of it it sees
//                    ShowOwnHits    a hit's feedback (present/HitFeedback): the red edge, the arc toward the attacker
//                    PlaceCamera    the first-person camera at the own player's eye, turned by the Client's view
//                                   (and shaken by a hit: the camera only, not the view the player controls)
//                    MoveBodies     a stand-in body for every other living player follows it (or goes)
//                    AddBodies      ... and is made for one that has none
//                    GatherOccluders after ShowDoors: the scene's boxes as drawn (a door's leaf as swung, a target, a portal's shell),
//                                   with the map's walls what the sounds and the labels ask stands between
//                    PlaySounds     shots, hits, footsteps (present/SoundCues), at the moment of the frame
//                    NoteOwnHits    the own ShotRecord: when the own player last hit what (the labels' bars)
//                    TagPlayerOverheads every other living player whose body is drawn: its name over its head
//                                   (client/Overhead.hpp Overhead; PlayerLabel), no bar
//                    TagTargetOverheads every target of the scene: its name, and its bar while its state is sent
//   Main/PostUpdate  ShowOverheads  after the cameras' update and the propagation: every Overhead's name, plate and bar on the
//                                   2D layer where the world camera sees it (client::PlaceOverhead; none behind the
//                                   camera, off the picture or behind what is drawn), the bar's alpha by present/Overhead
//                    ShowOutlines   the developer console's outlines (src/client/DeveloperConsole.hpp), on the same layer
//                    LeaveOnEnd     the connection ended, the Match's content differs, or a map did not load: back to
//                                   the lobby (the Match plays another arena or team rule this Client has, or moved on
//                                   to its next leg: the game again on it, on the same connection); a connection that timed out with the entry in the save: ResumeMatch; an
//                                   attempt's end judged (JudgeAttemptEnd: over, or ResumeMatch again); while the leave is
//                                   being confirmed (GamePage::Leaving) only the Match's next leg is followed
//                    TrackReadiness the loading (game-flow declaration 3.5): the game's assets with their
//                                   dependencies and both Worlds' maps (the progress), the warm-up (two frames shown with no draw skipped
//                                   after them, DrawnFrames), the own player from the Match, then one more frame: ready
//                                   (carried to the Match in the input, PlayerInput::ready)
//                    ShowLoading    GamePage::Loading (client/Pages.hpp: the overlay's pages, Bevy's States): the loading
//                                   screen's words and bar; Playing once ready and the match started
//                    PauseOnRelease Playing -> Paused when the pointer is the player's (single player: the Solo
//                                   World's time stops on the pause page, through the exchange); PlayOnCapture back
//                                   when the pause's box is not shown and the game takes the pointer
//                    Resume         pvp.resume: Playing again; the game takes the pointer once the pause's box is gone
//                                   (as a click does)
//                    OpenSettings   pvp.settings on the pause: the settings page (GamePage::Settings,
//                                   client/SettingsPage.hpp), the single player's game still stopped; closed, the
//                                   pause again (LeaveSettings)
//                    TakeOwnStash   single player: once its player is made, the save's stash is the game's (client/OwnStash.hpp),
//                                   with the entries the entry refused; the file is written as the stash's page closes
//                                   (WriteOwnSave) and as the player is taken out, not before
//                    Evacuate       pvp.evacuate: single player gives the round up (where the stage takes the
//                                   carried items: one more game and its deaths into the save, its carried list as it
//                                   was), back to the expedition's safehouse; from the safehouse, from a stage that takes
//                                   nothing or without a safehouse, to the room (the lobby, come from a multiplayer game);
//                                   multiplayer, once the entry is in the
//                                   save, asks the leave's confirmation (GamePage::Leaving), before it goes back to the lobby
//                                   (the connection closes)
//                    EndSoloLeg     single player: the Solo World's leg ended (its LegEnd: every player set off at a
//                                   deploy gate) settles the game into the save (what the player carries too) and goes on to the expedition's next
//                                   leg, or back to the room (the lobby, as above) after the last
//                    EndSoloRound   single player: its round is over (world::RoundOver): extracted, what it carries is
//                                   written into the save; failed, only the record; then the next leg, or the
//                                   one the expedition says after a failure, where the box says what came of it (client/RoundPage.hpp)
//   Multiplayer's save (save-loadout declaration 6.3, 6.5, 6.7; the game's entry, EntryCarried, from its ScreenChange)
//   and its leaving (disconnect-keep-seat declaration 4.7, 4.11):
//                    LeaveByMenu    the confirmed leave: the save first (the entry cleared, the leaving counted), then
//                                   LeaveMatch asked of the Sim World every reconnect.leave_resend_seconds until LeftMatch,
//                                   the connection's end or reconnect.leave_wait_seconds; then the lobby (a room) or the
//                                   menu
//                    CountOwnDeaths the own player's deaths (world::CountDeath on its copy) on a stage that takes the carried items
//                    HandIn         once the content check passed: the save's entry written, then the hand-in asked of
//                                   the Sim World, again every hand_in.resend_seconds until a receipt; none within
//                                   hand_in.give_up_seconds: ResumeMatch (the entry stays)
//                    JoinAgain      an attempt of ResumeMatch with nothing to hand in: joined once it plays the Match's leg
//                    GiveUpAttempt  an attempt of ResumeMatch not answered by the entry's hold_seconds (if any): the game is over
//                    WriteReceipt   the first receipt: the carried list to the Match, the refused entries to the stash,
//                                   one more game, the entry received, in one write (a write that fails leaves)
//                    WriteOutcome   the settlement (CarriedOut): written when the stage took the carried items, the deaths
//                                   added, the entry cleared, in one write; then the room left and the expedition's
//                                   safehouse (failed: the leg it says after a failure) as a single player, where the box says what came of it (pvp-extraction-loop
//                                   declaration 2.4); an expedition without one, or a write that failed: the lobby. On a leg
//                                   that waits for the others (ClientView::teamWait): the player stays, on the Waiting page
//                                   (client/WaitingPage.hpp), until the Match moves on or lets it go
//                    SendGatewayCalls single player come from a multiplayer game: the call it left behind (the room's leave)
//                                   goes on
//   Main/Last        WriteDeathsOnLeave a game left otherwise: its deaths into the record (one write, the rest as it is)
//
// The pictures are drawn by "Render" (render_world, camera_render, sprite_render, mesh_render and sdl_gpu). The
// Frame World has no rollback: what it makes stays until it takes it away.

#include "object_fps_pvp/data/ArenaMap.hpp"
#include "object_fps_pvp/client/Merchants.hpp"
#include "object_fps_pvp/client/NamedKey.hpp"
#include "object_fps_pvp/present/Controls.hpp"
#include "object_fps_pvp/present/BlockBodies.hpp"
#include "object_fps_pvp/present/DoorPicture.hpp"
#include "object_fps_pvp/present/FocusCard.hpp"
#include "object_fps_pvp/present/HitFeedback.hpp"
#include "object_fps_pvp/present/Hud.hpp"
#include "object_fps_pvp/present/InventoryTooltip.hpp"
#include "object_fps_pvp/present/Overhead.hpp"
#include "object_fps_pvp/present/Skies.hpp"
#include "object_fps_pvp/present/Surfaces.hpp"
#include "object_fps_pvp/present/SoundCues.hpp"
#include "object_fps_pvp/present/UiLines.hpp"
#include "object_fps_pvp/world/Doors.hpp"
#include "object_fps_pvp/world/ItemTree.hpp"
#include "object_fps_pvp/world/OnOff.hpp"
#include "object_fps_pvp/world/PvpWorld.hpp"
#include "object_fps_pvp/world/Quests.hpp"
#include "object_fps_pvp/world/RoundEnd.hpp"

#include "object_fps_pvp/client/Settings.hpp"

#include "engine/image/ImageData.hpp"
#include "engine/math/linear/Quaternion.hpp"
#include "engine/model/Animation.hpp"
#include "engine/model/ModelData.hpp"
#include "engine/model/Retarget.hpp"
#include "engine/net/Handshake.hpp"
#include "engine/transform/Transform.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/performance_overlay/PerformanceOverlay.hpp"

#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <utility>
#include <string>
#include <string_view>
#include <vector>

namespace object_fps_pvp::client {

namespace O = GYO::Engine::Orchestration;

// A model the first-person clips drive: its asset id (the asset store's copy is drawn) and its nodes and skins (the
// copy here is posed).
struct ViewmodelModel final {
    std::string asset;
    std::shared_ptr<const GYO::Engine::Model::ModelData> model;
};

// One clip of the first-person weapon (of an event of its animation set): the clip file it is in (a skeleton and the
// clip, sampled once), how it is sampled past its end, and which of that file's nodes drive the nodes of each model
// (bound by name, as the character's clips are: BindViewmodelNodes).
struct ViewmodelClip final {
    std::string asset;                                           // the clip file's asset id
    std::shared_ptr<const GYO::Engine::Model::ModelData> source;  // its nodes and clips
    std::uint32_t clip = 0;                                      // in source->clips
    GYO::Engine::Model::Wrap wrap = GYO::Engine::Model::Wrap::Clamp;
    // One list per model of ViewmodelDefinition::models, in its order: source node -> that model's node.
    std::vector<std::vector<GYO::Engine::Model::JointBinding>> bindings;
    // Its event's playing time (viewmodel.animset.json's seconds; none: the clip's own duration), when the clip times
    // its event (a shot, a new life's Draw, the idle's loop); over a span of the rules' it is stretched to that span.
    std::optional<float> seconds;
    // What sounds at a time into the clip (gyo.anim_events, gyo.event_sounds): its sync point is at that time.
    struct Sound final {
        float seconds = 0.0F;
        present::EventSound sound;
    };
    std::vector<Sound> sounds;

    [[nodiscard]] float Duration() const { return source->clips[clip].duration; }
    [[nodiscard]] float Length() const { return seconds.value_or(Duration()); }
    // The clip's time after it has played for elapsed seconds.
    [[nodiscard]] double At(const double elapsed) const { return seconds ? elapsed * Duration() / *seconds : elapsed; }
};

// The events the first person plays a clip for (unarmed-punch declaration 14.3): the weapon's rest (looped), a shot,
// a reload, the taking out after a change of weapons (and at a new life) and the putting away before it.
inline constexpr std::string_view kViewmodelIdle = "Idle";
inline constexpr std::string_view kViewmodelShoot = "Shoot";
inline constexpr std::string_view kViewmodelReload = "Reload";
inline constexpr std::string_view kViewmodelDraw = "Draw";
inline constexpr std::string_view kViewmodelHide = "Hide";

// The first-person weapon (weapons/<weapon>/viewmodel/*.json, its models and clip files): where it sits before the
// viewmodel camera, its clips by event, and the reload's sound on the clip's magazine_in event.
struct ViewmodelDefinition final {
    // Its weapon's path in the weapon table (weapons/weapons.json): what a log names.
    std::string weapon;
    // The models the clips drive: the weapon's, then the arms' when the definition names them (arms_model_asset_id;
    // else the weapon's model has them). None: the first person draws nothing.
    std::vector<ViewmodelModel> models;
    // Each event's clips (viewmodel.animset.json's clips, as Bevy's AnimationGraph: the data names them, the game plays
    // an event's): one, or several a shot picks from by sim::AnimationInput::shotClip. An event without a row plays
    // nothing (an abandoned event).
    std::map<std::string, std::vector<ViewmodelClip>, std::less<>> clips;
    // What a kick turns about: the weapon's grip node at the Idle clip's start (no Idle: at rest), and where that is before
    // the camera, in its space. The models' origin is the eye; the definition writes only how far the whole is moved from
    // where it was made (offset_meters, rotation_degrees; left out: not at all).
    GYO::Engine::Math::Vec3 anchor{};
    GYO::Engine::Math::Vec3 offset{};
    GYO::Engine::Math::Quaternion rotation{};
    float verticalFov = 0.96F;
    float nearClip = 0.01F;
    float farClip = 5.0F;
    // The shot's kick (its "recoil": kick_degrees, recovery_per_second): the weapon turns up about the viewmodel
    // camera's X axis by kick x exp(-recovery x seconds since the shot). The view and the aim do not move.
    float recoilKickRadians = 0.0F;
    float recoilRecoveryPerSecond = 0.0F;
    std::optional<present::EventSound> shotSound;              // its event sounds' shoot (none: its shots are silent)
    // The third-person weapon: its weapon.json's world definition (none: nothing in the hand), its model's asset id and
    // its place in the space of the character's weapon node (its own grip node brought there, moved by its file).
    struct Held final {
        std::string model;
        GYO::Engine::Math::Matrix4 grip{};
    };
    std::optional<Held> held;

    // An event's clips (null: no row for it).
    [[nodiscard]] const std::vector<ViewmodelClip>* ClipsOf(std::string_view event) const;
};

// The nodes of a clip file bound to a model's by name (Model::BindByName) for the first-person weapon: every node a
// skin of the model moves must be bound, a bound node's parent bound to its source node's parent (the node sits at the
// same place of the hierarchy, as Bevy's AnimationTargetId, a path of names, ensures), and its rest scale the source
// node's (the clip's local values are copied as they are). nullopt with error naming the node otherwise.
[[nodiscard]] std::optional<std::vector<GYO::Engine::Model::JointBinding>> BindViewmodelNodes(
    std::span<const GYO::Engine::Model::Node> source, const GYO::Engine::Model::ModelData& target, std::string& error);

// The pose of a model the clip drives: the clip file sampled at seconds (the nodes' values in it), copied to the
// bound nodes of the model (the others at rest), in model space.
void PoseViewmodelModel(const GYO::Engine::Model::ModelData& model, std::span<const GYO::Engine::Model::JointBinding> bindings,
                        std::span<const GYO::Engine::Model::LocalTransform> sampled, std::vector<GYO::Engine::Math::Matrix4>& out);

// Where the first-person weapon sits under the viewmodel camera (its local Transform): the anchor at the offset, turned by
// the rotation, and by recoilRadians up about the camera's X axis (the anchor stays where it is).
[[nodiscard]] GYO::Engine::Transform::Transform ViewmodelPlacement(const ViewmodelDefinition& viewmodel, float recoilRadians = 0.0F);

// The clip the first person samples, at seconds into it (none: nothing is sampled, the pose stays), and the events
// passed over for want of a row, in the order they were looked at (empty: none).
struct ViewmodelPick final {
    const ViewmodelClip* clip = nullptr;
    float seconds = 0.0F;
    double start = 0.0; // when it was at its first frame, on the clock of the input
    double rate = 1.0;  // the clip's seconds in one of that clock
    std::vector<std::string_view> abandoned;
};

// The first-person weapon's event and its clip for the own player: while it changes weapons, the weapon in hand's
// Hide and then the new one's Draw, each over the change's span (as the reload, the clip stretched to the rules'
// time); else the reload over its span, a shot (its clip by shotClip), the draw of a new life, else the idle. An
// event the weapon has no clip for is abandoned: the next one is looked for (the timing stays the rules').
[[nodiscard]] ViewmodelPick ViewmodelClipAt(const ViewmodelDefinition& viewmodel, const sim::AnimationInput& input);

// The sounds of the first person's clips: each of a play's sounds once, however fast it goes and whatever is shown in
// between, and none that comes after the play was broken off.
class ClipSounds final {
public:
    struct Due final {
        const present::EventSound* sound = nullptr;
        present::SoundStart start;
    };
    // What to send in a frame that shows pick at now: what starts within lookahead, or should have by now.
    [[nodiscard]] std::vector<Due> At(const ViewmodelPick& pick, double now, double lookahead, std::uint32_t framesPerSecond);

private:
    struct Play final {
        double start = 0.0;
        double rate = 1.0;
        std::vector<bool> isSent; // by ViewmodelClip::sounds
    };
    std::map<const ViewmodelClip*, Play> plays_; // the last of each clip
    const ViewmodelClip* shown_ = nullptr;
};

// The abandoned events told so far (unarmed-punch declaration 14.3, B): each weapon's each event is told once.
class AbandonedEvents final {
public:
    // Whether this is the first time weapon's event is abandoned (then it is told; later ones are not).
    [[nodiscard]] bool Note(std::uint32_t weapon, std::string_view event);

private:
    std::set<std::pair<std::uint32_t, std::string>> told_;
};

// The recoil seconds after a shot (ViewmodelDefinition's recoil), in radians.
[[nodiscard]] float RecoilRadians(const ViewmodelDefinition& viewmodel, double seconds);

// What the Client reads before it starts, besides the game's content: the sound, hit feedback and door picture
// settings, the controls' settings, the interface's texts and the focus card's settings, every weapon's first- and
// third-person definitions, every item's look and every character's sounds.
struct PresentationContent final {
    present::SoundSettings sound;
    present::ControlsSettings controls;
    present::HitFeedbackSettings hitFeedback;
    present::DoorPictureSettings doors;
    present::BlockBodySettings blockBodies;
    present::OverheadSettings overhead;
    present::UiLines lines;
    present::FocusCardSettings focusCard;
    present::HudSettings hud;
    present::InventorySettings inventory;
    present::SkySettings skies;
    present::SurfaceSettings surfaces;
    // By weapon, in the weapon table's order (weapons/weapons.json; an Item's weapon is an index into it).
    std::vector<ViewmodelDefinition> viewmodels;
    // Every item's look (items/items.json's files), found by the item's id.
    std::vector<sim::ItemLook> itemLooks;
    // Every character's sounds (characters/characters.json's), by its name: the Match's content may list others.
    std::map<std::string, present::MonsterCues, std::less<>> monsterCues;
    // What the files do not write and so does not show, one line each naming the file (a file not there, a part a
    // file does not have: the settings' LeftOut); the one who loads tells them.
    std::vector<std::string> leftOut;
};

// Reads it from the game's asset directory (audio/sfx.json, ui/hud.json, ui/hit_feedback.json, ui/doors.json, ui/block_bodies.json, ui/overhead.json,
// ui/lines.json, ui/focus_card.json, ui/inventory.json, skies/skies.json, surfaces/surfaces.json, controls/controls.json, for each weapon of weapons/weapons.json the definitions its
// weapon.json names: viewmodel and world, relative to its folder, through the catalog, each item file's look and each character.json's sounds);
// nullopt with error naming the file. A presentation file
// that is not there, or a part of one it does not have, is no error: what it gives does not show
// (PresentationContent::leftOut). The controls are not presentation: controls/controls.json not there is an error.
[[nodiscard]] std::optional<PresentationContent> LoadPresentation(const std::string& root, std::string& error);

// The game's content, the presentation's, the merchants' and the quests' (Merchants.hpp, Quests.hpp: the Client's alone), shared by every
// World's build (boot-logo declaration 4.6): given at once, or loaded by the start screen behind the boot logo (load
// runs once, on another thread).
struct ClientContent final {
    std::shared_ptr<const world::GameContent> game;
    std::shared_ptr<const PresentationContent> presentation;
    std::shared_ptr<const MerchantContent> merchants;
    std::shared_ptr<const world::QuestContent> quests;
    // What load gives: all of them, or the text of why they did not load (error not empty).
    struct Loaded final {
        std::shared_ptr<const world::GameContent> game;
        std::shared_ptr<const PresentationContent> presentation;
        std::shared_ptr<const MerchantContent> merchants;
        std::shared_ptr<const world::QuestContent> quests;
        std::string error;
    };
    // None: game, presentation, merchants and quests are given.
    std::function<Loaded()> load;
};

struct ClientOptions final {
    // Filled before any screen but the start screen is built (the start screen fills it).
    std::shared_ptr<ClientContent> content;
    std::size_t arena = 0;
    std::uint64_t userId = 0;
    // Where the map's walls and pictures are made (the Product's worker; it outlives the Product). None: in the
    // System, on the World's thread.
    GYO::Engine::Asset::AssetExecutor* jobs = nullptr;
    // The team rule a game screen plays when its change names none this Client has (an index into game->teamRules).
    std::size_t teamRules = 0;
};

// The Product's part (its configure): the ClientExchange and the ScreenDirector (from the product option ClientStart;
// none: the menu), the game's loaders join the asset store (the map's, world::ConfigureGame; fbx, png, ktx2, fonts, sounds,
// gyo.ui documents), and a submitter of sdl_audio's mixer when there is one (none: the Client is silent).
void ConfigureClient(O::ProductSetup& setup);

// The font asset of the game's UI (asset_catalog.json).
inline constexpr std::string_view kUiFont = "object_fps_pvp.font.ui";
// The engine's performance overlay (world_performance_overlay, in the Frame World; its graph: performance_overlay_render, in
// the Render World): the product option a Client program gives, shown as the player's settings say, in the UI's font.
[[nodiscard]] GYO::Engine::PerformanceOverlay::PerformanceOverlayOptions PerformanceOverlayFor(const ClientSettings& settings);

// The Frame World's own entities (the stand-in bodies): outside the Match's and the Sim World's ranges, whose
// players it copies by their ids.
inline constexpr GYO::Engine::EntityIds::EntityIdsOptions kFrameIds{2'000'001, 3'000'000};

// The three Worlds: "Sim" (the client World and the Client's input; its NetConnectTarget is the screen's connect),
// "Frame" (units listed: the Modules it needs and sdl_window when window is true) and "Render" (extracts from "Frame";
// with sdl_gpu when gpu is true, false for a test without a device; its Extract copies the player's VSync into render's
// Presentation). Sim and Frame need ConfigureClient (their
// ClientExchange and ScreenDirector).
[[nodiscard]] O::WorldDescription ClientSimWorld(ClientOptions options);
// "Solo": the game's Local World (world::LocalWorld; no net), the single player's game; the same exchange as "Sim".
[[nodiscard]] O::WorldDescription ClientSoloWorld(ClientOptions options);
[[nodiscard]] O::WorldDescription ClientFrameWorld(ClientOptions options, bool window = true);
[[nodiscard]] O::WorldDescription ClientRenderWorld(bool gpu = true);

// A camera at the own player's eye (a Component of the game screen's Frame World: the world camera and the viewmodel
// camera): the Client's view places them; the departure's cutscene turns them off while it shows.
struct EyeCamera final {
    static constexpr bool kInSummary = false;
};

// What the Frame World knows of the Sim World, as of the last picture it applied (a Resource of the Frame World).
struct ClientView final {
    static constexpr bool kInSummary = false;
    std::uint64_t tick = 0;                         // the Sim World's step
    std::uint64_t stepNanoseconds = 0;              // its length
    std::optional<std::uint64_t> latestConfirmed;   // the newest step the Match confirmed (NetReplicaState)
    bool synced = false;                            // the clock sync has an estimate of the Match's tick (ClockSync)
    double remoteTick = 0.0;                        // the Match's tick now, estimated (ClockSync::remoteTick)
    double rttTicks = 0.0;                          // ClockSync::rttTicks
    double jitterTicks = 0.0;                       // ClockSync::jitterTicks
    bool connected = false;                         // the own Peer is there
    GYO::Kernel::EntityId ownPlayer = 0;            // world::OwnPlayer of the Sim World (0: not yet)
    world::ContentMismatch mismatch;                // what differs from the Match's (kind None: nothing)
    world::MapLoad mapLoad;                         // how far the Sim (or Solo) World has come with its map
    world::LocalStart start;                        // a Local World's: where its player first stood
    std::uint64_t deaths = 0;                       // a Local World's: its player's deaths so far (world::LocalDeaths)
    // The own player's departure (world::DepartureRecord; cutscene product-deploy-shot J5, J6): the gate it set off
    // from and that gate's cutscene (its timeline's asset id, world::DeployCutscene; empty: none). None: not set off.
    struct Departure final {
        GYO::Kernel::EntityId gate = 0;
        std::string cutscene;
    };
    std::optional<Departure> departure;
    std::optional<world::RoundResult> roundOver;    // a Local World's: how its player's round ended (world::RoundOver; none: it goes on)
    std::optional<world::RoundReport> report;       // a Local World's: what the round came to, or would if it failed now
    std::uint32_t exitsAnswered = 0;                // StepInput::exitsAsked as of the last step the authority confirmed
    std::uint32_t stopsAnswered = 0;                // ... and StepInput::stopsAsked
    std::uint32_t searchesAnswered = 0;             // ... and StepInput::searchesAsked
    std::uint64_t startTick = 0;                    // the step the match began on this leg (world::MatchInfo::startTick)
    std::optional<std::uint64_t> limitTick;         // the first step after the leg's time limit (world::LimitTick; none: no limit)
    std::vector<world::CarriedItem> carried;        // what the own player carries now (world::CarriedOf; empty: none yet)
    std::vector<world::HeldEntry> held;             // ... by the ids a request names them by, as world::ItemTree::OfPlayer reads them
    std::vector<world::CarriedRefusal> refused;     // this user's entries the World's entry refused (world::CarriedAtEntry)
    std::uint64_t matchId = 0;                      // the Match's id (world::MatchInfo::matchId; 0: not known yet)
    std::optional<std::uint32_t> generation;        // the Match World this one mirrors (net's NetReplicaState; none: not known yet)
    std::optional<world::CarriedReceived> receipt;  // the newest receipt of the Match's on this connection
    std::optional<world::CarriedOut> outcome;       // the newest settlement of the Match's on this connection
    bool left = false;                              // the Match let the player leave (world::LeftMatch)
    bool started = false;                           // the match has started (world::MatchInfo::phase)
    bool begun = false;                             // ... and its start tick is reached: the players may act (world::IsPlaying)
    // Who the leg waits for (world::MatchInfo): of the users connected, how many rounds are settled. None: nobody waits on this leg.
    struct TeamWait final {
        std::uint32_t settled = 0;
        std::uint32_t connected = 0;
    };
    std::optional<TeamWait> teamWait;
    // The leg to build the game on again (safehouse-phase2 declaration E2-e; world-generation-gate declaration revision
    // 2, 3): the Sim World's world::LegFollow::moveTo. None: it follows the Match World it mirrors.
    struct MatchLeg final {
        std::string arena;
        std::string teamRules;
        std::string stage;
    };
    std::optional<MatchLeg> movedTo;
    bool ended = false;                             // the connection ended (refused, timed out, closed by the Match)
    std::optional<GYO::Engine::Net::DisconnectReason> endCause;  // why: net's reason (none: not ended)
    std::string endDetail;                          // ... and its detail, as it came (a refusal's code and text)
};

// The doors the Frame World shows (a Resource of the Frame World; interact-door declaration section 8), from the Sim
// World's pictures: each door's shape, its last state from the Sim World (none: it never had one; a state the Match
// stops sending stays), how far its picture has swung toward its state (0 shut, 1 open), and its picture's entity (0: not
// made yet); the swing's pace.
struct ShownDoor final {
    world::DoorShape shape;
    std::optional<world::OnOffState> state;
    float turned = 0.0F;
    GYO::Kernel::EntityId picture = 0;
};
struct ClientDoors final {
    static constexpr bool kInSummary = false;
    std::map<GYO::Kernel::EntityId, ShownDoor> doors{};
    present::DoorPictureSettings settings{};
};

// What the own player's view would use now (world::FindInteraction at the Sim World; none: nothing to use). A Resource of the Sim (or Solo) World, and of the Frame World as of its last picture.
struct InteractionFocus final {
    static constexpr bool kInSummary = false;
    std::optional<GYO::Kernel::EntityId> target;
};

// The keys the focus card says, with their names.
inline constexpr NamedKey kInteractKey{GYO::Engine::Input::KeyCode::E, "E"};
inline constexpr NamedKey kReloadKey{GYO::Engine::Input::KeyCode::R, "R"};

// The interface's texts (ui/lines.json) for the Frame World's Systems that say things (a Resource of the Frame World, in
// every screen; none is written in the start screen, whose content may not be loaded yet).
struct InterfaceLines final {
    static constexpr bool kInSummary = false;
    present::UiLines lines;
};

// The focus card (focus-card declaration 3.4; a Resource of the Frame World): the focus, and in the player's words what it
// says of itself (client/ActionFace.hpp): its name (empty: none), whether it is known to hold others, and what the
// interaction key does to it now, a row each (none: nothing is said of it). Of the interaction
// key's hold (present::InteractHold; ReadControls writes them, whatever the focus): how far it has come, 0 to 1 (hold; none:
// no ring), and what came of the last one, while it is said (notice; failed: the pickup did not come). The HUD shows one
// thing of all this (present::CardSaysOf).
struct FocusCard final {
    static constexpr bool kInSummary = false;
    struct Row final {
        std::string words;
        bool keyWorks = true;  // false: the words are why it does not
        friend bool operator==(const Row&, const Row&) = default;
    };
    struct Said final {
        std::string name;
        bool holds = false;
        std::vector<Row> rows;  // at most two: a tap's, then a hold's
        friend bool operator==(const Said&, const Said&) = default;
    };
    std::optional<GYO::Kernel::EntityId> target;
    Said said;
    std::optional<float> hold;
    std::string notice;
    bool failed = false;
};

// What the Client shows, for its program and its tests.
struct ClientStatus final {
    bool connected = false;
    bool ready = false;     // loaded and drawn (the loading screen's work is done; the Match is told)
    double progress = 0.0;  // the loading's share done, 0 to 1
    bool started = false;   // the match has started (the loading screen is gone)
    bool playing = false;  // its own player is there
    bool captured = false; // it has the pointer
    std::string mismatch;  // the content mismatch, if any
    bool ended = false;    // the connection ended (refused, timed out, closed by the Match)
};
// Of the Frame World.
[[nodiscard]] ClientStatus StatusOf(GYO::Kernel::World& world);

// What the World that draws has shown (a Resource of the game screen's Frame World): the program writes it between
// frames from the drawing's status (sdl_gpu's SDLGPUStatus, through an exchange function), for the loading screen's
// warm-up (game-flow declaration 3.5). Not known (a test without a device): the warm-up is not waited for.
struct DrawnFrames final {
    static constexpr bool kInSummary = false;
    bool known = false;
    std::uint64_t shown = 0;    // frames drawn and shown
    std::uint64_t skipped = 0;  // draws skipped (a texture, mesh or pipeline not there yet)
    std::uint64_t waiting = 0;  // meshes not made yet for the bytes a frame may make (mesh_render's MeshRenderStatus)
};

} // namespace object_fps_pvp::client
