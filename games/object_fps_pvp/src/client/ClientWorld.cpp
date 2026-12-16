#include "object_fps_pvp/client/ClientWorld.hpp"

#include "client/ClientExchange.hpp"
#include "client/DepartureView.hpp"
#include "client/FixtureView.hpp"
#include "client/FrameEntities.hpp"
#include "client/GroundView.hpp"
#include "client/InteractionView.hpp"
#include "client/ItemRequestsSent.hpp"
#include "client/TargetView.hpp"
#include "object_fps_pvp/client/Gateway.hpp"
#include "object_fps_pvp/client/HitMarks.hpp"
#include "object_fps_pvp/client/Overhead.hpp"
#include "object_fps_pvp/client/Screens.hpp"
#include "object_fps_pvp/client/Stash.hpp"
#include "client/Pages.hpp"
#include "client/ScreenBuilds.hpp"
#include "client/SoundOut.hpp"
#include "client/SystemMounts.hpp"
#include "object_fps_pvp/data/ArenaMap.hpp"
#include "object_fps_pvp/match/AdmissionRefusal.hpp"
#include "object_fps_pvp/present/Controls.hpp"
#include "object_fps_pvp/present/Interpolation.hpp"
#include "object_fps_pvp/sim/CombatRules.hpp"
#include "object_fps_pvp/world/FinalStats.hpp"
#include "object_fps_pvp/world/Fixtures.hpp"
#include "object_fps_pvp/sim/MovementRules.hpp"

#include "engine/asset/AssetStore.hpp"
#include "engine/asset/Catalog.hpp"
#include "engine/asset/ContentPath.hpp"
#include "object_fps_pvp/character/CharacterRig.hpp"
#include "engine/model/FbxLoader.hpp"
#include "engine/model/Animation.hpp"
#include "engine/math/scalar/ColorSpace.hpp"
#include "data/JsonFields.hpp"
#include "sim/RoleClipsJson.hpp"
#include "engine/json/Document.hpp"
#include "engine/io/helpers/ReadAllBytes.hpp"
#include "engine/image/PngLoader.hpp"
#include "engine/asset/LoadContext.hpp"
#include "engine/audio/AudioFormat.hpp"
#include "engine/audio/Clip.hpp"
#include "engine/audio/Mixer.hpp"
#include "engine/audio/WavLoader.hpp"
#include "engine/base/Assert.hpp"
#include "engine/base/Log.hpp"
#include "gyo/GameConfig.hpp"
#include "engine/camera/Camera.hpp"
#include "engine/camera/CameraModule.hpp"
#include "engine/input/Input.hpp"
#include "engine/input/InputModule.hpp"
#include "engine/io/fs/NativeFileSystem.hpp"
#include "engine/io/helpers/ReadAllText.hpp"
#include "engine/math/linear/Quaternion.hpp"
#include "engine/math/linear/Vec2.hpp"
#include "engine/physics_3d/Collider.hpp"
#include "engine/math/scalar/Constants.hpp"
#include "engine/net/NetModule.hpp"
#include "engine/net/Replication.hpp"
#include "engine/render/Drawables.hpp"
#include "engine/render/Presentation.hpp"
#include "engine/render_world/RenderWorldModule.hpp"
#include "engine/rollback/Registrations.hpp"
#include "engine/text/FontLoader.hpp"
#include "engine/ui/UiAsset.hpp"
#include "engine/ui/UiDocumentLoader.hpp"
#include "engine/ui/UiRoot.hpp"
#include "engine/state_machine/RegisterStateMachine.hpp"
#include "engine/text/GlyphAtlas.hpp"
#include "engine/text/TextContext.hpp"
#include "engine/text/TextLayout.hpp"
#include "engine/text/TextStyle.hpp"
#include "engine/timeline/TimelineLoader.hpp"
#include "engine/time/MonotonicClock.hpp"
#include "engine/transform/Transform.hpp"
#include "engine/transform/TransformModule.hpp"
#include "engine/window/Window.hpp"
#include "engine/window/WindowModule.hpp"
#include "engine/mesh_render/MeshRenderModule.hpp"
#include "engine/orchestration/WorldGeneration.hpp"
#include "engine/voxel_map/VoxelMapLoaders.hpp"
#include "engine/world_asset/AssetRequests.hpp"
#include "engine/world_asset/AssetView.hpp"
#include "engine/world_time/TimeTypes.hpp"
#include "engine/world_time/WorldTimeModule.hpp"

#include <algorithm>
#include <chrono>
#include <random>
#include <cmath>
#include <deque>
#include <limits>
#include <map>
#include <numbers>
#include <mutex>
#include <set>
#include <stdexcept>
#include <string_view>
#include <type_traits>
#include <utility>

namespace object_fps_pvp::client {

namespace K = GYO::Kernel;
namespace A = GYO::Engine::Asset;
namespace AU = GYO::Engine::Audio;
namespace Base = GYO::Engine::Base;
namespace C = GYO::Engine::Camera;
namespace I = GYO::Engine::Input;
namespace IM = GYO::Engine::Image;
namespace Math = GYO::Engine::Math;
namespace N = GYO::Engine::Net;
namespace R = GYO::Engine::Render;
namespace RB = GYO::Engine::Rollback;
namespace T = GYO::Engine::Transform;
namespace TM = GYO::Engine::Time;
namespace TL = GYO::Engine::Timeline;
namespace TX = GYO::Engine::Text;
namespace Ui = GYO::Engine::Ui;
namespace SM = GYO::Engine::StateMachine;
namespace W = GYO::Engine::Window;
namespace WA = GYO::Engine::WorldAsset;
namespace WT = GYO::Engine::WorldTime;
namespace PW = object_fps_pvp::world;
namespace VM = GYO::Engine::VoxelMap;

namespace {

// What the player reads for a content mismatch (world::ContentMismatch says what differs; the words are the Client's).
std::string MismatchText(const PW::ContentMismatch& mismatch) {
    switch (mismatch.kind) {
    case PW::MismatchKind::TeamRules: return "Match は別のルール（" + mismatch.matchTeamRules + "）を遊んでいます";
    case PW::MismatchKind::Stage: return "Match は別の場（" + mismatch.matchStage + "）を遊んでいます";
    case PW::MismatchKind::Rules: return "ルール「" + mismatch.matchTeamRules + "」の規則が Match と違います";
    case PW::MismatchKind::Character: return "キャラクター（骨格・アニメーション・当たり判定）が Match と違います";
    case PW::MismatchKind::Arena: return "Match は別のマップ（" + mismatch.matchArena + "）を遊んでいます";
    case PW::MismatchKind::ArenaData: return "マップ「" + mismatch.matchArena + "」のデータ（地図・範囲・床・落下死の高さ・出生点）が Match と違います";
    case PW::MismatchKind::Scene: return "マップ「" + mismatch.matchArena + "」の配置物（ドアなど）が Match と違います";
    case PW::MismatchKind::Walls: return "マップ「" + mismatch.matchArena + "」の壁が Match と違います";
    case PW::MismatchKind::None: break;
    }
    return {};
}

// The 2D layer: 1280 x 720 units, the origin at the centre, y up; drawn by the HUD camera only. The Client's own
// entities and the layers: FrameEntities.hpp.
constexpr float kHudWidth = 1280.0F;
constexpr float kHudHeight = 720.0F;

// The world camera (master's: near 0.05, far 150) and its field of view.
constexpr float kNear = 0.05F;
constexpr float kFar = 150.0F;
constexpr float kVerticalFov = 1.2F;  // about 69 degrees

[[nodiscard]] K::SystemResult Failed(std::string message) {
    return Base::Err(K::KernelError(K::KernelErrorCode::SystemFailed, std::move(message)));
}

// ---- Resources

// The pictures and sounds the Client asks the asset store for, and what it has made of them.
struct ClientAssets final {
    static constexpr bool kInSummary = false;
    bool requested = false;
    std::vector<A::Handle<GYO::Engine::Model::ModelData>> arenaModels;  // by arena index
    A::Handle<GYO::Engine::Model::ModelData> body;       // the character (Player_V20)
    // By weapon (PresentationContent::viewmodels' order): its third-person model (an empty handle: none), and its
    // first-person models (per model of its ViewmodelDefinition::models).
    std::vector<A::Handle<GYO::Engine::Model::ModelData>> heldWeapons;
    // By weapon: the body node its third-person grip hangs from (the character's socket it names; none: no third-person
    // model), found once with the requests.
    std::vector<std::optional<std::uint32_t>> heldSockets;
    std::vector<std::vector<A::Handle<GYO::Engine::Model::ModelData>>> viewmodels;
    A::Handle<TX::FontData> font;
    std::map<std::string, A::Handle<AU::Clip>> clips;  // by asset id
};

struct ClientControls final {
    static constexpr bool kInSummary = false;
    present::Controls controls;
    // This frame asks for the pause: it gave the pointer back (Tab, Esc, the window's focus lost), or without the
    // pointer Esc was pressed or the window lost its focus.
    bool pauseAsked = false;
    // This frame's E while the game had the pointer (an interaction: the Match is sent it too), and its Esc.
    bool interactPressed = false;
    bool escapePressed = false;
    bool focused = true;  // the window had the focus last frame
    // The life the view was turned to (a new life faces its spawn's yaw).
    std::uint32_t facedLife = 0;
    K::EntityId facedPlayer = 0;
};

// Whether the cameras were given their layers back (RevealUnderCover).
struct CoverState final {
    static constexpr bool kInSummary = false;
    bool revealed = false;
};

// The world camera's clear colour once the game shows (black before).
const R::ClearColorConfig kSky{R::ClearColorConfig::Mode::Custom, R::Color8{120, 150, 180, 255}};

// The loading of the game screen (game-flow declaration 3.5). The steps are judged again every frame until ready, so
// a later change (a new model to load) undoes the steps after it; the progress never goes back.
struct GameReadiness final {
    static constexpr bool kInSummary = false;
    double progress = 0.0;
    bool covered = false;                   // the overlay is shown: the game may be drawn under it
    bool assets = false;                    // the game's assets finished, and both Worlds' maps
    std::optional<std::uint64_t> warmFrom;  // DrawnFrames::shown when the assets were done (or a draw was last skipped)
    std::optional<std::uint64_t> warmStart; // ... when they were first done: the warm-up's limit counts from here
    std::uint64_t skippedAt = 0;            // DrawnFrames::skipped at warmFrom
    bool warmed = false;
    bool network = false;                   // the own player is there, and the arena is this Client's
    std::optional<std::uint64_t> lastFrom;  // shown when the rest was done: the next shown frame is the first
    bool ready = false;
};

// The Sim World: the controls the Frame World sent, until a step takes them (WriteStepInput).
//
// The controls go stale when the Frame World has sent none for a while (it is held: a dragged window, a long load).
// Until then the steps keep the last held keys and view; past it the movement is neutral and the presses are dropped,
// the view and the crouch stay (the user's decision 2026-11-25, after master's D30). The limit follows how often the
// Frame World sends: the longest of the recent intervals between two arrivals times kStaleIntervals, and at least
// kStaleMinimum, so one long frame does not stop the player midway. An interval past the limit was a stop, not the
// Frame World's pace, and is not counted. The time is the Sim World's RealTime.
struct SimControls final {
    static constexpr bool kInSummary = false;
    present::StepInput pending;
    std::optional<double> viewTick;              // the time the frame showed (ViewTime); none: the confirmed tick
    std::optional<WT::Nanoseconds> lastArrival;  // when controls last came (none yet: stale)
    std::vector<WT::Nanoseconds> recent;         // the recent intervals between two arrivals, oldest first
    bool stale = true;
};

// The game's own numbers (not master's): 200 ms is four frames at 20 frames a second (taken here as the lowest rate
// the Client plays at); four intervals of the Frame World's own pace; sixteen of them make "recent".
constexpr WT::Nanoseconds kStaleMinimum = 200'000'000;
constexpr WT::Nanoseconds kStaleIntervals = 4;
constexpr std::size_t kRecentIntervals = 16;

WT::Nanoseconds StaleLimit(const SimControls& state) {
    const WT::Nanoseconds longest = state.recent.empty() ? 0 : *std::max_element(state.recent.begin(), state.recent.end());
    return std::max(kStaleMinimum, kStaleIntervals * longest);
}

// The Frame World: the players it shows (the Sim World's, by their ids) and the last picture applied.
struct FrameMirror final {
    static constexpr bool kInSummary = false;
    std::set<K::EntityId> players;
    std::uint64_t seen = 0;
};

// The Frame World: the other players as the Match confirmed them, each state at its tick (PV17; port declaration,
// segment 6). The players' copies are written from here every frame at the timeline's tick (InterpolateRemotes);
// the own player is the Sim World's prediction, written by the exchange.
struct RemoteSample final {
    std::uint64_t tick = 0;
    std::optional<HeldView> held;
    std::optional<PW::PlayerBody> body;
    std::optional<PW::PlayerCombat> combat;
    std::optional<PW::HitLog> hits;
    std::optional<PW::ShotRecord> shot;
    std::optional<PW::PickupRecord> pickup;
};
struct RemoteHistory final {
    std::deque<RemoteSample> samples;          // ascending ticks
    std::optional<std::uint64_t> goneAt;       // the confirmed tick it left the Sim World at
};
struct RemoteView final {
    static constexpr bool kInSummary = false;
    present::InterpolationTimeline timeline;
    std::map<K::EntityId, RemoteHistory> players;
    bool fresh = false;                        // a picture came since the last frame
    WT::Nanoseconds pictureAt = 0;             // the frame's time when the last one came
    std::optional<WT::Nanoseconds> lastFrameAt;
};

const present::TimelineSettings kTimeline{};

// a toward b (present::BlendPose: where it stands and looks, not across a new life); the rest is a's.
RemoteSample Blend(const RemoteSample& a, const RemoteSample& b, const double fraction) {
    RemoteSample out = a;
    if (!a.body || !b.body) return out;
    const auto pose = [](const RemoteSample& sample) {
        return present::RemotePose{sample.body->feet, sample.body->yaw, sample.body->pitch, sample.combat ? sample.combat->lifeTick : 0};
    };
    const present::RemotePose blended = present::BlendPose(pose(a), pose(b), fraction);
    out.body->feet = blended.feet;
    out.body->yaw = blended.yaw;
    out.body->pitch = blended.pitch;
    return out;
}

// One mesh of the body of a player or a corpse (of; its index in the body model), or of the weapon in a player's hand
// (mesh: kHeld; weapon: which, an index into GameRules::weapons).
inline constexpr std::uint32_t kHeld = 0xFFFF'FFFFU;
struct CharacterPart final {
    static constexpr bool kInSummary = false;
    K::EntityId of = 0;
    std::uint32_t mesh = 0;
    std::uint32_t weapon = 0;
};

// One mesh of a first-person model: its weapon (an index into PresentationContent::viewmodels) and its model (an index
// into that ViewmodelDefinition::models).
struct ViewmodelPart final {
    static constexpr bool kInSummary = false;
    std::uint32_t weapon = 0;
    std::uint32_t model = 0;
};

// Each shown player's animation (the Client's own: port declaration PV6), and the first-person weapon's state.
struct ClientCharacters final {
    static constexpr bool kInSummary = false;
    // Each shown player's locomotion and fades of the animation profile, as the Match keeps them (PlayerMotion).
    std::map<K::EntityId, PW::PlayerMotion> motions;
    // The buffers posing a player takes, for the character they were made for.
    character::KeptPoser poser;
    // The reload whose sound has played (its end tick), so it plays once.
    std::uint64_t reloadSounded = 0;
    // The first-person events abandoned so far (each weapon's each event is told once).
    AbandonedEvents abandoned;
    // The own player's last shot as this frame saw it (and whose), and when (the frame's time) a newer one came: the
    // recoil. A shot the prediction takes back (a later lastShotTick going back) kicks nothing.
    K::EntityId shotPlayer = 0;
    std::optional<std::uint64_t> shotSeen;
    std::optional<WT::Nanoseconds> recoilAt;
    // This frame's middle of each shown player's head hit shape (PoseCharacters): where its label stands.
    std::map<K::EntityId, Math::Vec3> heads;
    // This frame's hit shapes of every shown player, as drawn (PoseCharacters): what the crosshair rests on.
    std::vector<AimShape> shapes;
    // This frame's corpses drawn (PoseCharacters): the ones AddCharacters gives a body.
    std::set<K::EntityId> corpses;
};

struct ClientScreen final {
    static constexpr bool kInSummary = false;
    std::shared_ptr<const PresentationContent> presentation;
};

// The Frame World's map while it becomes the arena's picture (ShowArena's state).
struct ArenaPictureLoading final {
    static constexpr bool kInSummary = false;
    // The map's asset id (ArenaContent::map).
    std::string map{};
    A::AssetExecutor* jobs = nullptr;
    A::Handle<VM::VoxelMapAsset> handle{};
    // One job per region (the regions are made on as many threads as the executor has), and what each gave.
    std::vector<PW::WorkerTask<std::optional<data::RegionPicture>>> regions{};
    std::vector<std::optional<std::optional<data::RegionPicture>>> made{};
    std::shared_ptr<const IM::ImageData> palette{};
};

// The HUD's texts: one picture each, made again only when the text changes.
struct HudText final {
    std::string text;
    std::shared_ptr<const IM::ImageData> image;
};
struct ClientHud final {
    static constexpr bool kInSummary = false;
    TX::TextContext text;
    std::optional<TX::FontId> font;
    TX::GlyphAtlas atlas{TX::AtlasOptions{}};
    std::map<K::EntityId, HudText> texts;
    present::LocalHitFeedback feedback;
    // This frame's hit feedback (ShowHud samples it; PlaceCamera shakes the camera by it).
    present::HitFeedbackSample sample;
    // The own shots' hit marker (ShowHud observes the own ShotRecord), and the shot it marks (asked whether it killed
    // until its marker goes, though newer shots come).
    present::HitMarker marker;
    std::optional<PW::ShotRecord> marked;
    // Whether the focus card may show (ShowHud: an own player and no status in the way; ShowFocusCard reads it).
    bool cardShows = false;
};

// How the connection ended, once it did (net's PeerDisconnected: refused, timed out, closed by the Match): in the
// player's words, and net's reason and detail (what ResumeMatch judges by).
struct ClientSessionEnd final {
    static constexpr bool kInSummary = false;
    bool ended = false;
    std::string reason;
    std::optional<N::DisconnectReason> cause;
    std::string detail;
};

// The Sim World's part of the hand-in (save-loadout declaration 6.3) and of the leave (disconnect-keep-seat declaration
// 4.11): what the Frame World asked it to send (the message and the count of sends asked, through the exchange), the
// count it has sent, and the Match's newest receipt and settlement on this connection, and whether it let the player
// leave (the Frame World reads them in the picture: ClientView).
struct SimHandIn final {
    static constexpr bool kInSummary = false;
    std::optional<PW::HandInCarried> asked;
    std::uint64_t askedSends = 0;
    std::uint64_t sent = 0;
    std::optional<PW::CarriedReceived> receipt;
    std::optional<PW::CarriedOut> outcome;
    std::uint64_t leaveAsked = 0;
    std::uint64_t leaveSent = 0;
    bool left = false;
};

// The Sim World's part of following the Match to its next leg (safehouse-phase2 declaration E2-e): the leg the Match
// first told this World (MatchInfo::legsPlayed, once it said its arena), and the one it moved on to (the Frame World
// reads it in the picture: ClientView::movedTo).
struct SimLegs final {
    static constexpr bool kInSummary = false;
    std::optional<std::uint32_t> first;
    std::optional<ClientView::MatchLeg> movedTo;
};

// What the sounds have already played for.
struct ClientSound final {
    static constexpr bool kInSummary = false;
    AU::Submitter* submitter = nullptr;
    std::map<K::EntityId, std::uint64_t> shotsHeard;  // per player: the last shot tick played
    std::uint64_t confirmedHeard = 0;                 // the own ShotRecord tick played
    std::map<K::EntityId, present::FootstepTracker> steps;  // per player
    // Per player: what its state's records of the sound fill have already sounded for (sound-fill declaration 2).
    std::map<K::EntityId, present::PlayerSoundWatch> players;
    // The own player's hits, as the hit feedback sees them (a new hit of a living player sounds).
    present::LocalHitFeedback hits;
    // Sounds at a place, from the last picture (a door's state that changed): played, or dropped without a device.
    std::vector<PlacedCue> cues;
};

// What the Frame World draws that stands between the own player and another thing (client::Occluders; overhead-ui
// declaration 4.3, O9 (a)): the walls of the arena the Sim (or Solo) World plays, from its picture (none before they
// are built), and this frame's boxes of the scene's objects as they are drawn (GatherOccluders). The other things'
// sounds are lowered behind them and the labels over the heads do not show.
struct ClientOccluders final {
    static constexpr bool kInSummary = false;
    std::optional<GYO::Engine::Physics3d::BoxSet> walls;
    std::vector<OccluderBox> boxes;
    [[nodiscard]] Occluders View() const { return Occluders{walls ? &*walls : nullptr, boxes}; }
};

// The own shots' hits as the labels over the heads see them (the own ShotRecord, by its tick): when the own player last
// hit each thing (ActiveTime seconds). The first record seen (a join, a scene) is not a hit.
struct OwnHits final {
    static constexpr bool kInSummary = false;
    std::optional<std::uint64_t> seen;
    std::map<K::EntityId, double> last;
};

// The labels' names as the crosshair shows them: the one thing with a label it last rested on, and when (ActiveTime
// seconds; it is still resting there while that is now). One at a time: aiming at another lets the last one go.
struct AimedName final {
    static constexpr bool kInSummary = false;
    K::EntityId target = 0;
    std::optional<double> last;
};

// The Product's submitter (ConfigureClient).
struct SoundPort final {
    explicit SoundPort(AU::Submitter s) : submitter(std::move(s)) {}
    AU::Submitter submitter;
};

// ---- Helpers

Math::Quaternion ViewRotation(const float yaw, const float pitch) {
    // Left-handed, +Z forward (math.md): yaw about +Y turns +Z toward +X, a positive pitch about +X looks down.
    return Math::Multiply(Math::MakeQuaternionFromAxisAngle({0.0F, 1.0F, 0.0F}, yaw),
                          Math::MakeQuaternionFromAxisAngle({1.0F, 0.0F, 0.0F}, pitch));
}

void Place(K::World& world, const K::EntityId id, const T::Transform& transform) {
    world.Insert(id, transform);
    world.Insert(id, T::GlobalTransform{T::ToMatrix(transform)});
}

std::shared_ptr<const IM::ImageData> PaletteOf(const data::ArenaMap& map) {
    const GYO::Engine::VoxelMap::VoxelPaletteImage image = GYO::Engine::VoxelMap::ExpandVoxelPalette(map.index);
    return std::make_shared<const IM::ImageData>(image.width, image.height, IM::ColorSpace::Srgb, image.pixels);
}

// A text as a white picture with the glyphs' coverage in alpha (tinted by the sprite's colour); a line wider than
// maxWidth goes on in the next line (none: only at a line break).
std::shared_ptr<const IM::ImageData> TextPicture(ClientHud& hud, const std::string& utf8, const float pixelSize,
                                                 const std::optional<float> maxWidth = std::nullopt) {
    const TX::FontId fonts[] = {*hud.font};
    const TX::TextSpan spans[] = {{0, static_cast<std::uint32_t>(utf8.size()), {fonts, pixelSize, TX::LineHeight::Relative(1.2F)}}};
    const TX::ShapedText shaped = hud.text.Shape(utf8, spans, {});
    TX::LayoutOptions options;
    options.maxWidth = maxWidth;
    const TX::TextLayout layout = hud.text.Layout(shaped, options);
    const TX::RasterResult raster = hud.text.Rasterize(layout, hud.atlas);
    const auto width = static_cast<std::uint32_t>(std::ceil(layout.width)) + 4;
    const auto height = static_cast<std::uint32_t>(std::ceil(layout.height)) + 4;
    std::vector<std::uint8_t> pixels(static_cast<std::size_t>(width) * height * 4, 0);
    for (std::size_t i = 0; i < pixels.size(); i += 4) pixels[i] = pixels[i + 1] = pixels[i + 2] = 255;
    for (std::size_t index = 0; index < layout.glyphs.size() && index < raster.placements.size(); ++index) {
        const TX::PositionedGlyph& glyph = layout.glyphs[index];
        const TX::GlyphPlacement& placement = raster.placements[index];
        if (placement.status != TX::GlyphRasterStatus::Placed) continue;
        const TX::AtlasPageView page = hud.atlas.Page(placement.page);
        const float lineX = glyph.line < layout.lines.size() ? layout.lines[glyph.line].x : 0.0F;
        const int left = 2 + static_cast<int>(std::round(glyph.x - lineX)) + placement.left;
        const int top = 2 + static_cast<int>(std::round(glyph.y)) - placement.top;
        for (std::uint32_t y = 0; y < placement.rect.height; ++y) {
            for (std::uint32_t x = 0; x < placement.rect.width; ++x) {
                const int px = left + static_cast<int>(x);
                const int py = top + static_cast<int>(y);
                if (px < 0 || py < 0 || px >= static_cast<int>(width) || py >= static_cast<int>(height)) continue;
                const std::uint8_t coverage =
                    page.pixels[static_cast<std::size_t>(placement.rect.y + y) * page.rowPitch + placement.rect.x + x];
                std::uint8_t& alpha = pixels[(static_cast<std::size_t>(py) * width + static_cast<std::size_t>(px)) * 4 + 3];
                alpha = std::max(alpha, coverage);
            }
        }
    }
    return std::make_shared<const IM::ImageData>(width, height, IM::ColorSpace::Srgb, std::move(pixels));
}

// The picture a HUD text's entity shows for text: none when it is what the entity shows already (nothing to do), else
// the new one (nullptr: the text is empty, or the font is not open yet, and then it is asked for again next time).
std::optional<std::shared_ptr<const IM::ImageData>> HudImage(ClientHud& hud, const K::EntityId id, const std::string& text,
                                                             const float pixelSize, const std::optional<float> maxWidth = std::nullopt) {
    HudText& cached = hud.texts[id];
    if (cached.text == text && (cached.image || text.empty())) return std::nullopt;
    cached.text = text;
    cached.image = text.empty() || !hud.font ? nullptr : TextPicture(hud, text, pixelSize, maxWidth);
    return cached.image;
}

// A sprite shows the picture tinted colour (nullptr: nothing).
void PutPicture(R::Sprite& sprite, const std::shared_ptr<const IM::ImageData>& image, const R::Color8 color) {
    if (image) {
        sprite.image = image;
        sprite.color = color;
    } else {
        sprite.image = std::monostate{};
        sprite.color = R::Color8{0, 0, 0, 0};
    }
}

void Rect(std::vector<R::Vertex2D>& vertices, std::vector<std::uint32_t>& indices, const float x0, const float y0, const float x1,
          const float y1, const R::Color8 color) {
    const auto base = static_cast<std::uint32_t>(vertices.size());
    vertices.push_back({{x0, y0}, {0, 0}, color});
    vertices.push_back({{x1, y0}, {0, 0}, color});
    vertices.push_back({{x1, y1}, {0, 0}, color});
    vertices.push_back({{x0, y1}, {0, 0}, color});
    for (const std::uint32_t i : {0U, 1U, 2U, 0U, 2U, 3U}) indices.push_back(base + i);
}

R::Shape2d Crosshair() {
    R::Shape2d shape;
    const R::Color8 white{255, 255, 255, 220};
    Rect(shape.vertices, shape.indices, -12, -1, -4, 1, white);
    Rect(shape.vertices, shape.indices, 4, -1, 12, 1, white);
    Rect(shape.vertices, shape.indices, -1, -12, 1, -4, white);
    Rect(shape.vertices, shape.indices, -1, 4, 1, 12, white);
    return shape;
}

// An arc of dots around the crosshair toward each attacker (bearing 0 straight up, positive to the right).
R::Shape2d HitDirection(const present::HitFeedbackSettings::Direction& direction,
                        const std::vector<present::HitFeedbackSample::Direction>& shown) {
    R::Shape2d shape;
    if (direction.dots == 0) return shape;
    const auto byte = [](const float v) { return static_cast<std::uint8_t>(std::lround(std::clamp(v, 0.0F, 1.0F) * 255.0F)); };
    const float half = direction.dotPixels / 2;
    for (const present::HitFeedbackSample::Direction& one : shown) {
        if (one.alpha <= 0.0F) continue;
        const R::Color8 color{byte(direction.color[0]), byte(direction.color[1]), byte(direction.color[2]), byte(one.alpha)};
        for (std::uint32_t i = 0; i < direction.dots; ++i) {
            const float t = direction.dots == 1 ? 0.5F : static_cast<float>(i) / static_cast<float>(direction.dots - 1);
            const float angle = one.radians + (t - 0.5F) * direction.arcRadians;
            const float x = direction.radiusPixels * std::sin(angle);
            const float y = direction.radiusPixels * std::cos(angle);
            Rect(shape.vertices, shape.indices, x - half, y - half, x + half, y + half, color);
        }
    }
    return shape;
}

// A stroke from a to b, thickness wide (a quad along the segment).
void Stroke(std::vector<R::Vertex2D>& vertices, std::vector<std::uint32_t>& indices, const Math::Vec2 a, const Math::Vec2 b,
            const float thickness, const R::Color8 color) {
    const Math::Vec2 along = b - a;
    const float length = std::sqrt(along.x * along.x + along.y * along.y);
    if (!(length > 0.0F)) return;
    const Math::Vec2 side{-along.y / length * thickness / 2, along.x / length * thickness / 2};
    const auto base = static_cast<std::uint32_t>(vertices.size());
    vertices.push_back({{a.x + side.x, a.y + side.y}, {0, 0}, color});
    vertices.push_back({{b.x + side.x, b.y + side.y}, {0, 0}, color});
    vertices.push_back({{b.x - side.x, b.y - side.y}, {0, 0}, color});
    vertices.push_back({{a.x - side.x, a.y - side.y}, {0, 0}, color});
    for (const std::uint32_t i : {0U, 1U, 2U, 0U, 2U, 3U}) indices.push_back(base + i);
}

// The hit marker: an X around the crosshair, four strokes out along the diagonals (none while it does not show).
R::Shape2d HitMarkerShape(const present::HitFeedbackSettings::HitMarker& marker, const present::HitMarkerSample& sample) {
    R::Shape2d shape;
    if (sample.alpha <= 0.0F) return shape;
    const auto byte = [](const float v) { return static_cast<std::uint8_t>(std::lround(std::clamp(v, 0.0F, 1.0F) * 255.0F)); };
    const auto& rgb = sample.kill && marker.kill ? marker.kill->color : sample.head ? marker.headColor : marker.color;
    const R::Color8 color{byte(rgb[0]), byte(rgb[1]), byte(rgb[2]), byte(sample.alpha)};
    const float inner = marker.gapPixels / std::numbers::sqrt2_v<float>;
    const float outer = (marker.gapPixels + marker.lengthPixels) / std::numbers::sqrt2_v<float>;
    for (const Math::Vec2 diagonal : {Math::Vec2{1, 1}, Math::Vec2{-1, 1}, Math::Vec2{-1, -1}, Math::Vec2{1, -1}}) {
        Stroke(shape.vertices, shape.indices, diagonal * inner, diagonal * outer, marker.thicknessPixels, color);
    }
    return shape;
}

R::Shape2d Flash(const std::array<float, 3> color, const float alpha) {
    R::Shape2d shape;
    const auto byte = [](const float v) { return static_cast<std::uint8_t>(std::lround(std::clamp(v, 0.0F, 1.0F) * 255.0F)); };
    Rect(shape.vertices, shape.indices, -kHudWidth / 2, -kHudHeight / 2, kHudWidth / 2, kHudHeight / 2,
         R::Color8{byte(color[0]), byte(color[1]), byte(color[2]), byte(alpha)});
    return shape;
}


// ---- Systems

// The models, the font and the sounds, asked for once; the screen and the sounds use them once they are there. A
// model's pictures come with it: the textures its materials name (FbxLoader's references by path) are its
// dependencies.
K::SystemResult RequestAssets(K::Res<WA::AssetRequests> requests, K::Res<ClientScreen> screen, K::Res<PW::GameRules> rules,
                              K::ResMut<ClientAssets> assets) {
    if (assets.Read().requested) return {};
    ClientAssets& a = assets.Get();
    a.requested = true;
    if (rules->character) a.body = requests->Load<GYO::Engine::Model::ModelData>(A::AssetId(rules->character->bodyAssetId));
    for (const ViewmodelDefinition& viewmodel : screen->presentation->viewmodels) {
        // The socket its grip names, in the character the rules play. A grip on a socket the character lacks: that
        // weapon is not drawn in another player's hand (only the picture: the hit shapes do not use it), its model not
        // asked for, told here, once, not while a hand draws it.
        std::optional<std::uint32_t> socket;
        if (viewmodel.held && rules->character) {
            socket = character::SocketNode(*rules->character, viewmodel.held->socket);
            if (!socket) {
                Base::Log(Base::LogLevel::Warning, GYO_GAME_ID,
                          "the grip of " + viewmodel.held->model + " names a socket the character does not have ('" +
                              viewmodel.held->socket + "'): it is not drawn in another player's hand");
            }
        }
        a.heldWeapons.push_back(socket ? requests->Load<GYO::Engine::Model::ModelData>(A::AssetId(viewmodel.held->model))
                                       : A::Handle<GYO::Engine::Model::ModelData>{});
        a.heldSockets.push_back(socket);
        auto& models = a.viewmodels.emplace_back();
        for (const ViewmodelModel& model : viewmodel.models) models.push_back(requests->Load<GYO::Engine::Model::ModelData>(A::AssetId(model.asset)));
        for (const present::EventSound* event : {&viewmodel.reloadSound, viewmodel.shotSound ? &*viewmodel.shotSound : nullptr}) {
            if (event != nullptr && !event->clip.empty() && a.clips.count(event->clip) == 0) {
                a.clips[event->clip] = requests->Load<AU::Clip>(A::AssetId(event->clip));
            }
        }
    }
    a.font = requests->Load<TX::FontData>(A::AssetId(std::string(kUiFont)));
    for (const std::optional<present::SoundSettings::Cue>& cue : screen->presentation->sound.cues) {
        // A shot cue has no clip of its own (its weapon's shot sound is requested above).
        if (cue && !cue->clip.empty() && a.clips.count(cue->clip) == 0) a.clips[cue->clip] = requests->Load<AU::Clip>(A::AssetId(cue->clip));
    }
    return {};
}

// The frame's keys and mouse into the controls (the pointer, the view, the held keys, the presses), and the window
// asked to lock and hide the cursor while the game has it. Main/PreUpdate after the input and window sets: the steps
// of this frame run after it.
K::SystemResult ReadControls(K::Res<I::ButtonInput<I::KeyCode>> keys, K::Res<I::ButtonInput<I::MouseButton>> mouse,
                             K::Res<I::AccumulatedMouseMotion> motion, K::Res<I::CursorPosition> cursor,
                             K::Res<W::WindowState> window, K::Res<PW::LocalUser> user, K::Res<WT::RealTime> real,
                             K::Res<ClientSettings> settings,
                             K::Query<K::Read<PW::Owner>, K::Read<PW::PlayerBody>, K::Read<PW::PlayerCombat>> players,
                             K::Query<K::Read<Ui::UiRoot>, K::Read<Ui::UiRootState>> boxes,
                             K::ResMut<ClientControls> state, K::ResMut<CutsceneSkip> skip, K::ResMut<W::WindowRequest> request) {
    ClientControls& c = state.Get();
    // A new life of the own player (joined or respawned) faces its spawn.
    players.ForEach([&](const K::EntityId id, const PW::Owner& owner, const PW::PlayerBody& body, const PW::PlayerCombat& combat) {
        if (owner.userId != user->userId) return;
        if (id != c.facedPlayer || combat.lives != c.facedLife) {
            c.controls.Face(body.yaw, body.pitch);
            c.facedPlayer = id;
            c.facedLife = combat.lives;
        }
    });
    // A box over the game (a UI root of this World that takes the input and is shown: the loading screen, the pause,
    // the leave's confirmation) has the pointer, whichever way it came up: its clicks and Tab are its own. Derived
    // every frame from the roots. A root whose document is not shown (loading, or failed) is no box: the game keeps
    // its clicks (PlayOnCapture).
    bool boxShown = false;
    boxes.ForEach([&](K::EntityId, const Ui::UiRoot& root, const Ui::UiRootState& shown) {
        boxShown = boxShown || (root.acceptsInput && shown.shown && !shown.failure);
    });
    present::ControlsFrame frame;
    frame.seconds = static_cast<double>(real->elapsed) / 1e9;
    frame.focused = !window->known || window->focused;
    frame.insideWindow = cursor->position.has_value();
    frame.uiHasPointer = boxShown;
    frame.tab = keys->JustPressed(I::KeyCode::Tab);
    frame.escape = keys->JustPressed(I::KeyCode::Escape);
    frame.click = mouse->JustPressed(I::MouseButton::Left);
    frame.jump = keys->JustPressed(I::KeyCode::Space);
    // The departure's cutscene's skip (taken only while it is offered: RunCutscene).
    if (const bool asked = keys->JustPressed(kCutsceneSkipKey.key); skip.Read().asked != asked) skip->asked = asked;
    frame.jumpHeld = keys->Pressed(I::KeyCode::Space);
    frame.reload = keys->JustPressed(I::KeyCode::R);
    frame.interact = keys->JustPressed(kInteractKey.key);
    frame.drop = keys->JustPressed(I::KeyCode::G);
    // The number keys 1 to 9 ask for the equipment slots 1 to 9 (whether a slot holds a weapon is the rules' to say).
    for (std::uint8_t n = 1; n <= 9; ++n) {
        if (keys->JustPressed(static_cast<I::KeyCode>(static_cast<int>(I::KeyCode::Digit1) + n - 1))) frame.select = n;
    }
    frame.fireHeld = mouse->Pressed(I::MouseButton::Left);
    // F held: the holster (unarmed-punch declaration 4.9.1; a short press means nothing).
    frame.holsterHeld = keys->Pressed(I::KeyCode::F);
    frame.forward = keys->Pressed(I::KeyCode::W);
    frame.back = keys->Pressed(I::KeyCode::S);
    frame.left = keys->Pressed(I::KeyCode::A);
    frame.right = keys->Pressed(I::KeyCode::D);
    frame.crouch = keys->Pressed(I::KeyCode::ControlLeft);
    frame.motion = motion->delta;
    frame.mouseSensitivity = static_cast<float>(settings->mouseSensitivity);
    const bool before = c.controls.Captured();
    c.controls.Apply(frame);
    const bool focusLost = c.focused && !frame.focused;
    c.focused = frame.focused;
    c.pauseAsked = (before && !c.controls.Captured()) || frame.escape || focusLost;
    c.interactPressed = frame.interact && before && c.controls.Captured();
    c.escapePressed = frame.escape;
    // The pointer: hidden and held while the game has it (window's Locked: relative motion).
    const bool captured = c.controls.Captured();
    if (request.Read().cursorVisible == captured || (request.Read().cursorGrab == W::CursorGrab::Locked) != captured) {
        request->cursorVisible = !captured;
        request->cursorGrab = captured ? W::CursorGrab::Locked : W::CursorGrab::None;
    }
    return {};
}

// Sim World: the own Peer's input buffer, for WriteStepInput (Main/PreUpdate, after the net Module made the Peer).
K::SystemResult PrepareOwnInput(K::Res<N::NetWorldLink> link, K::Query<K::Read<N::PeerInput<PW::PlayerInput>>> inputs,
                                K::CommandsFor<K::Inserts<N::PeerInput<PW::PlayerInput>>, K::Removes<>> commands) {
    if (link->clientPeer != 0 && !inputs.Contains(link->clientPeer)) commands.Insert(link->clientPeer, N::PeerInput<PW::PlayerInput>{});
    return {};
}

// The input of the step that runs now from the controls the Frame World sent: the held keys and the view as last
// sent; the presses go to this step only, and the jump is the movement rules' (sim::StepJumps: with hold_jump a held
// key asks for a jump every step). Stale controls (SimControls), and those of a player who has set off (locked: its
// cutscene follows, cutscene product-deploy-shot J9): no movement, no press, no held jump; the view and the crouch stay.
// The drop key is no PlayerInput's: a press this step takes is the item requests' (ClientItemRequests::dropAsked).
PW::PlayerInput StepInputOf(SimControls& state, const sim::MovementRules& rules, ClientItemRequests& requests) {
    present::StepInput step = state.pending;
    state.pending.ClearPresses();
    if (state.stale || step.locked) {
        step.forward = step.right = 0.0F;
        step.present = false;
        step.jumpHeld = step.fireHeld = false;
        step.ClearPresses();
    }
    PW::PlayerInput input;
    input.forward = step.forward;
    input.right = step.right;
    input.yaw = step.yaw;
    input.pitch = step.pitch;
    input.present = step.present ? 1 : 0;
    input.Press(PW::kPressJump, sim::StepJumps(step.jump, step.jumpHeld, rules));
    input.Hold(PW::kHoldCrouch, step.crouch);
    input.Press(PW::kPressFire, step.fire);
    input.Hold(PW::kHoldFire, step.fireHeld);
    // The holster asks for the default weapon (over a number key of the same step).
    input.select = step.holster ? PW::kSelectDefaultWeapon : step.select;
    input.Press(PW::kPressReload, step.reload);
    input.Press(PW::kPressInteract, step.interact);
    if (step.drop) requests.dropAsked = true;
    // Readiness is not the player's input: stale controls keep it, and so do locked ones (the readiness to go on is
    // said only once set off).
    input.Hold(PW::kHoldReady, state.pending.ready);
    input.Hold(PW::kHoldReadyToGo, state.pending.readyToGo);
    return input;
}

// The input of the step that runs now, written into the own Peer's slot of this step before the net Module's entry
// (ApplyInput) reads it: each slot is written once, before its step runs and before it is sent (the net Module sends
// a tick's slots once and the Match keeps each (Peer, tick) once). FixedUpdate/First, not while resimulating (the
// rollback writes the recorded inputs back then). lightyear's client input System in FixedPreUpdate
// (crates/inputs/inputs/src/client.rs:41, 186-190, 418-445).
K::SystemResult WriteStepInput(K::Res<WT::Tick> tick, K::Res<N::NetWorldLink> link, K::Res<N::NetReplicaState> replica,
                               K::Res<PW::GameRules> rules, K::Query<K::Write<N::PeerInput<PW::PlayerInput>>> inputs,
                               K::ResMut<SimControls> state, K::ResMut<ClientItemRequests> requests) {
    if (link->clientPeer == 0 || !inputs.Contains(link->clientPeer)) return {};
    const PW::PlayerInput input = StepInputOf(*state, rules->tables.movement, requests.Get());
    // The time the player saw (net F2): the other players' timeline of the frame the controls came from (a tick and
    // its fraction in a byte), or the confirmed point before it is timed.
    N::ViewTime seen{replica->latestConfirmed.value_or(0), 0};
    if (const auto view = state.Read().viewTick; view && *view >= 0.0) {
        const double whole = std::floor(*view);
        seen.tick = static_cast<std::uint32_t>(whole);
        seen.overstep = static_cast<std::uint8_t>(std::clamp(std::floor((*view - whole) * 256.0), 0.0, 255.0));
    }
    inputs.GetMut<N::PeerInput<PW::PlayerInput>>(link->clientPeer)->Set(static_cast<std::uint32_t>(tick->value), input, seen);
    return {};
}

// The Solo World (no net): the step's input straight into the local player's PlayerInput, FixedUpdate/First (before
// the game's Systems read it).
K::SystemResult WriteLocalInput(K::Query<K::Read<PW::Owner>, K::Write<PW::PlayerInput>> players, K::Res<PW::LocalUser> user,
                                K::Res<PW::GameRules> rules, K::ResMut<SimControls> state, K::ResMut<ClientItemRequests> requests) {
    const PW::PlayerInput input = StepInputOf(*state, rules->tables.movement, requests.Get());
    for (const K::EntityId id : players.Entities()) {
        if (players.Get<PW::Owner>(id)->userId == user->userId) *players.GetMut<PW::PlayerInput>(id) = input;
    }
    return {};
}

// Main/Update while the Frame World generates: the arena's picture. The map comes from the asset store (the Sim or
// Solo World reads the same one: the store reads it once); only its faces reach the worker, which makes one model per
// region and the palette picture; then one entity per region, a Mesh3d of the model the Client holds with the region's
// box (the visibility Module culls it). The World generates until they are there; a map that fails keeps it
// generating, and MapLoad says why (LeaveOnEnd leaves).
K::SystemResult ShowArena(K::Res<WA::AssetRequests> requests, K::Res<WA::AssetView> view, K::ResMut<ArenaPictureLoading> loading,
                          K::ResMut<PW::MapLoad> load, K::ResMut<O::WorldGeneration> generation,
                          K::Spawn<K::Bundle<T::Transform, R::Mesh3d, R::Aabb>> spawn) {
    const PW::MapStage stage = load.Read().stage;
    if (stage == PW::MapStage::Done) return {};
    // Every frame but the one the map is done in holds the generation.
    const auto hold = [&generation] {
        generation->Hold();
        return K::SystemResult{};
    };
    if (stage == PW::MapStage::Failed) return hold();
    ArenaPictureLoading& arena = loading.Get();
    if (stage == PW::MapStage::Reading) {
        if (arena.handle.Id().Empty()) arena.handle = requests->Load<VM::VoxelMapAsset>(A::AssetId(arena.map));
        const PW::MapReading reading = PW::ReadMap(*view, arena.handle);
        if (!reading.failure.empty()) {
            arena.handle = {};
            load->stage = PW::MapStage::Failed;
            load->failure = arena.map + ": " + reading.failure;
            return hold();
        }
        if (load.Read().done != reading.done || load.Read().total != reading.total) {
            load->done = reading.done;
            load->total = reading.total;
        }
        if (!reading.complete) return hold();
        auto faces = std::make_shared<const data::ArenaMap>(data::CopyMapPart(*reading.index, reading.regions, data::MapPart::Faces));
        arena.handle = {};
        arena.palette = PaletteOf(*faces);
        arena.made.assign(faces->regions.size(), std::nullopt);
        arena.regions.clear();
        arena.regions.reserve(faces->regions.size());
        for (std::size_t region = 0; region < faces->regions.size(); ++region) {
            arena.regions.push_back(PW::WorkerTask<std::optional<data::RegionPicture>>::Start(
                arena.jobs, [faces, region] { return data::RegionPictureOf(*faces, region); }));
        }
        load->stage = PW::MapStage::Building;
        return hold();
    }
    bool all = true;
    for (std::size_t region = 0; region < arena.regions.size(); ++region) {
        if (!arena.made[region]) arena.made[region] = arena.regions[region].Take();
        all = all && arena.made[region].has_value();
    }
    if (!all) return hold();
    // In region order, whatever order the jobs ended in (the same entities as made on one thread).
    for (std::optional<std::optional<data::RegionPicture>>& made : arena.made) {
        if (!*made) continue;
        data::RegionPicture& region = **made;
        R::Mesh3d mesh;
        // Handed to the render World: once its GPU mesh is made, the region's vertices are only on the GPU.
        mesh.model = std::make_shared<R::HandedModel>(std::move(region.model));
        mesh.image = arena.palette;
        mesh.filter = R::TextureFilter::Nearest;
        auto id = spawn.New(T::Transform{}, std::move(mesh), R::Aabb{region.bounds});
        if (!id) return Base::Err(std::move(id).error());
    }
    arena.made.clear();
    arena.regions.clear();
    load->stage = PW::MapStage::Done;
    return {};
}

// The cameras at the own player's eye (EyeCamera), turned by the Client's own view (the input it sends).
K::SystemResult PlaceCamera(K::Res<PW::GameRules> rules, K::Res<PW::LocalUser> user, K::Res<ClientControls> controls,
                            K::Res<ClientHud> hud, K::Query<K::Read<PW::Owner>, K::Read<PW::PlayerBody>> players,
                            K::Query<K::Write<T::Transform>, K::With<EyeCamera>> cameras) {
    players.ForEach([&](K::EntityId, const PW::Owner& owner, const PW::PlayerBody& body) {
        if (owner.userId != user->userId) return;
        const float eye = sim::EyeHeight(rules->body, body.crouched != 0);
        cameras.ForEach([&](K::EntityId, K::Mut<T::Transform> camera) {
            T::Transform t = camera.Read();
            t.translation = body.feet + Math::Vec3{0.0F, eye, 0.0F};
            // The hit's shake reaches the camera only: the view the player controls (its input, its shots) stays.
            t.rotation = Math::Multiply(ViewRotation(controls->controls.Yaw(), controls->controls.Pitch() + hud->sample.shakePitchRadians),
                                        Math::MakeQuaternionFromAxisAngle({0.0F, 0.0F, 1.0F}, hud->sample.shakeRollRadians));
            camera.Get() = t;
        });
    });
    return {};
}

// ---- The characters: every other living player as the body model, posed by its animation, with the weapon in its
// hand; the own player as the first-person weapon before the viewmodel camera.

// A similarity matrix (rotation, uniform scale, translation) as a Transform.
T::Transform FromSimilarity(const Math::Matrix4& m) {
    T::Transform t;
    const auto& v = m.values;
    t.translation = {v[12], v[13], v[14]};
    const float scale = Math::Length(Math::Vec3{v[0], v[1], v[2]});
    t.scale = {scale, scale, scale};
    // The rotation from the normalized 3x3 (columns are the axes).
    const float r00 = v[0] / scale, r01 = v[4] / scale, r02 = v[8] / scale;
    const float r10 = v[1] / scale, r11 = v[5] / scale, r12 = v[9] / scale;
    const float r20 = v[2] / scale, r21 = v[6] / scale, r22 = v[10] / scale;
    Math::Quaternion q;
    const float trace = r00 + r11 + r22;
    if (trace > 0.0F) {
        const float k = 0.5F / std::sqrt(trace + 1.0F);
        q = {(r21 - r12) * k, (r02 - r20) * k, (r10 - r01) * k, 0.25F / k};
    } else if (r00 > r11 && r00 > r22) {
        const float k = 2.0F * std::sqrt(1.0F + r00 - r11 - r22);
        q = {0.25F * k, (r01 + r10) / k, (r02 + r20) / k, (r21 - r12) / k};
    } else if (r11 > r22) {
        const float k = 2.0F * std::sqrt(1.0F + r11 - r00 - r22);
        q = {(r01 + r10) / k, 0.25F * k, (r12 + r21) / k, (r02 - r20) / k};
    } else {
        const float k = 2.0F * std::sqrt(1.0F + r22 - r00 - r11);
        q = {(r02 + r20) / k, (r12 + r21) / k, 0.25F * k, (r10 - r01) / k};
    }
    t.rotation = Math::NormalizeOrIdentity(q);
    return t;
}

R::Color8 MaterialColor(const GYO::Engine::Model::ModelData& model, const std::uint32_t material) {
    if (material >= model.materials.size()) return R::Color8{255, 255, 255, 255};
    const auto& c = model.materials[material].baseColor;
    const auto byte = [](const float linear) { return static_cast<std::uint8_t>(std::lround(Math::EncodeSrgb(linear) * 255.0F)); };
    return R::Color8{byte(c[0]), byte(c[1]), byte(c[2]), static_cast<std::uint8_t>(std::lround(std::clamp(c[3], 0.0F, 1.0F) * 255.0F))};
}

// Neither loaded nor failed yet: what waits for it waits (a failed one is left out).
bool Pending(const WA::AssetView& view, const A::Handle<GYO::Engine::Model::ModelData>& handle) {
    return view.Get(handle) == nullptr && view.State(handle) != A::AssetState::Failed;
}

// A mesh of a model drawn with its own material: the material's texture when the catalog has it (the image the
// model's file names), else its base colour. With a texture the colour stays white: Blender writes its Base Color
// socket's own value beside a texture linked to that socket, a value it does not draw with.
R::Mesh3d MeshOf(const A::Handle<GYO::Engine::Model::ModelData>& handle, const GYO::Engine::Model::ModelData& model,
                 const std::uint32_t m, const WA::AssetRequests& requests) {
    R::Mesh3d mesh;
    mesh.model = handle;
    mesh.mesh = m;
    const std::uint32_t material = model.meshes[m].material;
    if (material < model.materials.size() && !model.materials[material].baseColorImage.Id().Empty()) {
        mesh.image = requests.Load(model.materials[material].baseColorImage);
    } else {
        mesh.color = MaterialColor(model, material);
    }
    return mesh;
}


// The reload of the weapon a player holds, for its animation (none: no weapon, or a reload not known here).
PW::HeldReload ReloadOf(const HeldView* held) {
    if (held == nullptr || !held->magazine) return {};
    return PW::HeldReload{held->reloadEndTick, held->magazine->reloadSeconds};
}

// Every other living player's body parts follow its pose (the own player's too while its departure's cutscene shows:
// the cutscene sees it, cutscene product-deploy-shot J20); the parts of a player gone or dead... stay for the death (the death
// clip plays), and go with the player. A corpse is drawn as its character in the death clip from its tick, once the
// shown tick reaches it and while its user's player is not here dead (that player is the body drawn then; the own one
// included: the camera is on it); its parts go with it (inventory-i4-death declaration 4.7).
K::SystemResult PoseCharacters(K::Res<PW::GameRules> rules, K::Res<PW::LocalUser> user, K::Res<ClientView> sim, K::Res<DeparturePhase> departure,
                               K::Res<RemoteView> remote,
                               K::Query<K::Read<PW::Owner>, K::Read<PW::PlayerBody>, K::Read<PW::PlayerCombat>, K::Read<PW::HitLog>> players,
                               K::Query<K::Read<PW::Corpse>> corpses,
                               K::Query<K::Read<HeldView>> helds, K::Query<K::Read<CharacterPart>> parts, K::Query<K::Write<T::Transform>> transforms,
                               K::Query<K::Write<R::SkinPose>> poses, K::Res<ClientScreen> screen, K::Res<ClientAssets> assets,
                               K::ResMut<ClientCharacters> characters, K::Despawn despawn) {
    if (!rules->character) return {};
    const character::CharacterRig& rig = *rules->character;
    const std::uint64_t step = sim->stepNanoseconds;
    // The other players are timed on the interpolation timeline (their copies are their states at its tick), not on
    // this Client's predicted step: their shots, hits and lives are timed on it (lightyear: an interpolated entity has
    // its own timeline, crates/replication/interpolation/src/timeline.rs). Before it is timed: the confirmed point.
    const double shownTick = remote->timeline.synced ? std::max(remote->timeline.tick, 0.0)
                                                     : static_cast<double>(sim->latestConfirmed ? *sim->latestConfirmed : sim->tick);
    const auto seen = static_cast<std::uint64_t>(shownTick);
    const double shownSeconds = shownTick * static_cast<double>(step) / 1e9;
    // Each shown player's and corpse's pose this frame, and where it stands.
    struct Placed final {
        Math::Vec3 feet{};
        float yaw = 0.0F;
    };
    std::map<K::EntityId, std::vector<Math::Matrix4>> modelSpace;
    std::map<K::EntityId, Placed> bodies;
    std::set<K::EntityId> living;
    // The users whose player lies dead here, each with the tick of that death: the corpse of that death is its body.
    std::map<std::uint64_t, std::uint64_t> deadSince;
    // Poses the body of a player or a corpse from its input, standing at its feet.
    const auto poseOne = [&](const K::EntityId id, const sim::AnimationInput& input) {
        PW::PlayerMotion& motion = characters->motions[id];
        character::BodyPoser& poser = character::PoserFor(characters->poser, rules->character);
        character::AnimateBody(rig, motion.locomotion, motion.fades, input, poser);
        character::PoseBody(rig, poser, modelSpace[id]);
        bodies[id] = Placed{input.feet, input.yaw};
    };
    players.ForEach([&](const K::EntityId id, const PW::Owner& owner, const PW::PlayerBody& body, const PW::PlayerCombat& combat,
                        const PW::HitLog& hits) {
        if (combat.life == sim::LifeState::Dead) deadSince[owner.userId] = combat.lifeTick;
        if (owner.userId == user->userId && !departure->cutsceneShows) return;
        if (combat.life == sim::LifeState::Alive) living.insert(id);
        // The weapon in its hand: its change of weapons and what it holds, as the Match poses it (none: no weapon, no
        // change).
        const HeldView* held = helds.Get<HeldView>(id);
        sim::AnimationInput input = PW::AnimationInputOf(owner, body, combat, hits, ReloadOf(held), seen, step, held != nullptr ? held->change : PW::HeldChange{},
                                                         PW::HoldingOf(held != nullptr ? std::optional<std::uint32_t>(held->weapon) : std::nullopt));
        input.seconds = shownSeconds;
        poseOne(id, input);
    });
    characters->corpses.clear();
    corpses.ForEach([&](const K::EntityId id, const PW::Corpse& corpse) {
        // Not before its death is shown, nor while its player still lies dead of that death (an older corpse of the user
        // is drawn while the player lies dead again).
        const auto dead = deadSince.find(corpse.user);
        if (shownTick < static_cast<double>(corpse.tick) || (dead != deadSince.end() && dead->second == corpse.tick)) return;
        sim::AnimationInput input;
        input.seconds = shownSeconds;
        input.feet = corpse.at;
        input.yaw = corpse.yaw;
        input.dead = true;
        input.lifeSeconds = static_cast<double>(corpse.tick) * static_cast<double>(step) / 1e9;
        poseOne(id, input);
        characters->corpses.insert(id);
    });
    // The hit shapes, from the same pose (the shapes the Match judges a shot on: port inventory PV2): the head's middle
    // for the label, a living player's every shape for the crosshair (a shot passes the dead: JudgeShots). A corpse has
    // neither.
    characters->heads.clear();
    characters->shapes.clear();
    for (const auto& [id, nodes] : modelSpace) {
        if (characters->corpses.contains(id)) continue;
        for (const character::HitShape& shape : character::PlaceHitShapes(rig, nodes, bodies[id].feet, bodies[id].yaw)) {
            if (shape.part == sim::HitPart::Head) characters->heads.try_emplace(id, (shape.a + shape.b) * 0.5F);
            if (living.count(id) != 0) characters->shapes.push_back(AimShape{shape.a, shape.b, shape.radius, id});
        }
    }
    for (auto it = characters->motions.begin(); it != characters->motions.end();) {
        it = bodies.count(it->first) == 0 ? characters->motions.erase(it) : std::next(it);
    }
    for (const K::EntityId part : parts.Entities()) {
        const CharacterPart& which = *parts.Get<CharacterPart>(part);
        const auto shown = bodies.find(which.of);
        if (shown == bodies.end()) {
            despawn.Entity(part);
            continue;
        }
        // The weapon in its hand is the one it holds: another weapon's parts go (AddCharacters makes the new one's).
        const HeldView* held = helds.Get<HeldView>(which.of);
        if (which.mesh == kHeld && (held == nullptr || held->weapon != which.weapon)) {
            despawn.Entity(part);
            continue;
        }
        const Placed& body = shown->second;
        const std::vector<Math::Matrix4>& nodes = modelSpace[which.of];
        T::Transform t = FromSimilarity(character::BodyToWorld(rig, body.feet, body.yaw));
        if (which.mesh == kHeld) {
            // The weapon hangs from the character's socket its grip names (weapon-switch declaration 3.2 H1; the socket
            // found with the requests). A held part is made only for a weapon with a third-person model.
            const auto& definitions = screen->presentation->viewmodels;
            const std::optional<std::uint32_t> socket = which.weapon < assets->heldSockets.size() ? assets->heldSockets[which.weapon] : std::nullopt;
            if (!socket || which.weapon >= definitions.size() || !definitions[which.weapon].held) continue;
            t = FromSimilarity(character::WeaponToWorld(rig, nodes, body.feet, body.yaw, *socket, definitions[which.weapon].held->grip));
        }
        if (auto transform = transforms.GetMut<T::Transform>(part)) transform.Get() = t;
        if (which.mesh != kHeld) {
            if (auto pose = poses.GetMut<R::SkinPose>(part)) pose->nodes = nodes;
        }
    }
    return {};
}

// The parts of every other player (and of the own player while its departure's cutscene shows): one entity per body mesh
// once the body is loaded, and one per mesh of the weapon in its hand once that is loaded (each made once per player; a
// weapon that fails: the body without it). Each corpse drawn this frame (PoseCharacters) gets a body as well.
K::SystemResult AddCharacters(K::Res<PW::GameRules> rules, K::Res<PW::LocalUser> user, K::Res<DeparturePhase> departure, K::Res<ClientAssets> assets,
                              K::Res<WA::AssetView> view, K::Res<WA::AssetRequests> requests, K::Res<ClientCharacters> characters,
                              K::Query<K::Read<PW::Owner>> players, K::Query<K::Read<HeldView>> helds, K::Query<K::Read<CharacterPart>> parts,
                              K::Spawn<K::Bundle<R::Mesh3d, T::Transform, T::GlobalTransform, R::SkinPose, CharacterPart>> spawnBody,
                              K::Spawn<K::Bundle<R::Mesh3d, T::Transform, T::GlobalTransform, CharacterPart>> spawnHeld) {
    const GYO::Engine::Model::ModelData* body = view->Get(assets->body);
    if (body == nullptr) return {};
    // The poses are the rig's (read from the same file): the drawn copy must have its nodes.
    if (!rules->character || body->nodes.size() != rules->character->body->nodes.size()) {
        return Failed("the body model the store loaded does not have the character's nodes");
    }
    std::set<K::EntityId> withBody, withHeld;
    parts.ForEach([&](K::EntityId, const CharacterPart& part) { (part.mesh == kHeld ? withHeld : withBody).insert(part.of); });
    const auto giveBody = [&](const K::EntityId of) -> K::SystemResult {
        for (std::uint32_t m = 0; withBody.count(of) == 0 && m < body->meshes.size(); ++m) {
            auto spawned = spawnBody.New(MeshOf(assets->body, *body, m, *requests), T::Transform{}, T::GlobalTransform{}, R::SkinPose{},
                                         CharacterPart{of, m});
            if (!spawned) return Base::Err(std::move(spawned).error());
        }
        return {};
    };
    for (const K::EntityId corpse : characters->corpses) {
        if (K::SystemResult given = giveBody(corpse); !given) return given;
    }
    for (const K::EntityId player : players.Entities()) {
        if (players.Get<PW::Owner>(player)->userId == user->userId && !departure->cutsceneShows) continue;
        if (K::SystemResult given = giveBody(player); !given) return given;
        // The weapon it holds (none, or one without a third-person model: nothing in its hand).
        const HeldView* holding = helds.Get<HeldView>(player);
        if (holding == nullptr || holding->weapon >= assets->heldWeapons.size()) continue;
        const A::Handle<GYO::Engine::Model::ModelData>& handle = assets->heldWeapons[holding->weapon];
        const GYO::Engine::Model::ModelData* held = handle.Id().Empty() ? nullptr : view->Get(handle);
        for (std::uint32_t m = 0; held != nullptr && withHeld.count(player) == 0 && m < held->meshes.size(); ++m) {
            auto spawned = spawnHeld.New(MeshOf(handle, *held, m, *requests), T::Transform{}, T::GlobalTransform{},
                                         CharacterPart{player, kHeld, holding->weapon});
            if (!spawned) return Base::Err(std::move(spawned).error());
        }
    }
    return {};
}


// The first-person weapon of the weapon the own player holds (its parts; another weapon's are off the viewmodel
// camera's layer, and all are without a weapon), its pose from the player's state (it hangs under the viewmodel
// camera with a fixed placement: ViewmodelPlacement), hidden while the player is dead, the viewmodel camera's
// projection that weapon's, and the reload's sound at the clip's magazine_in.
K::SystemResult PoseViewmodel(K::Res<PW::LocalUser> user, K::Res<ClientView> sim, K::Res<WT::RealTime> real,
                              K::Res<ClientScreen> screen, K::Res<ClientAssets> assets, K::Res<WA::AssetView> view, K::Res<ClientSound> sound,
                              K::Query<K::Read<PW::Owner>, K::Read<PW::PlayerBody>, K::Read<PW::PlayerCombat>, K::Read<PW::HitLog>> players,
                              K::Query<K::Read<HeldView>> helds,
                              K::Query<K::Read<ViewmodelPart>, K::Write<R::SkinPose>, K::Write<R::RenderLayers>, K::Write<T::Transform>> parts,
                              K::Query<K::Write<C::Projection>> projections, K::ResMut<ClientCharacters> characters) {
    const std::vector<ViewmodelDefinition>& viewmodels = screen->presentation->viewmodels;
    const std::uint64_t step = sim->stepNanoseconds;
    const auto hideAll = [&parts] {
        parts.ForEach([](K::EntityId, const ViewmodelPart&, K::Mut<R::SkinPose>, K::Mut<R::RenderLayers> layers, K::Mut<T::Transform>) {
            if (layers.Read().mask != 0U) layers->mask = 0U;
        });
    };
    players.ForEach([&](const K::EntityId id, const PW::Owner& owner, const PW::PlayerBody& body, const PW::PlayerCombat& combat,
                        const PW::HitLog& hits) {
        if (owner.userId != user->userId) return;
        const HeldView* held = helds.Get<HeldView>(id);
        if (held == nullptr || held->weapon >= viewmodels.size()) {
            hideAll();
            return;
        }
        const ViewmodelDefinition& viewmodel = viewmodels[held->weapon];
        const sim::AnimationInput input =
            PW::AnimationInputOf(owner, body, combat, hits, ReloadOf(held), sim->tick, step, held->change, PW::HoldingOf(held->weapon));
        // The event's clip; one the weapon has no clip for is dropped, told once (also for a weapon not drawn).
        const ViewmodelPick pick = ViewmodelClipAt(viewmodel, input);
        for (const std::string_view event : pick.abandoned) {
            if (!characters->abandoned.Note(held->weapon, event)) continue;
            GYO::Engine::Base::Log(GYO::Engine::Base::LogLevel::Warning, "object_fps_pvp",
                                   "first person: " + viewmodel.weapon + " has no clip for " + std::string{event} + ": the event is dropped");
        }
        if (viewmodel.models.empty()) {
            hideAll();
            return;
        }
        if (auto projection = projections.GetMut<C::Projection>(kViewCamera)) {
            const auto* close = std::get_if<C::PerspectiveProjection>(&projection.Read());
            if (close == nullptr || close->verticalFov != viewmodel.verticalFov || close->nearClip != viewmodel.nearClip ||
                close->farClip != viewmodel.farClip) {
                C::PerspectiveProjection wanted;
                wanted.verticalFov = viewmodel.verticalFov;
                wanted.nearClip = viewmodel.nearClip;
                wanted.farClip = viewmodel.farClip;
                projection.Get() = C::Projection{wanted};
            }
        }
        // The clip file sampled once; its values drive each model's nodes by name. No clip at all: nothing is sampled
        // and the pose stays (as Bevy's player with no clip loaded).
        std::vector<std::vector<Math::Matrix4>> poses;
        if (const ViewmodelClip* clip = pick.clip) {
            std::vector<GYO::Engine::Model::LocalTransform> sampled(clip->source->nodes.size());
            GYO::Engine::Model::SampleClip(clip->source->nodes, clip->source->clips[clip->clip], pick.seconds, clip->wrap, sampled);
            poses.resize(viewmodel.models.size());
            for (std::size_t i = 0; i < poses.size(); ++i) PoseViewmodelModel(*viewmodel.models[i].model, clip->bindings[i], sampled, poses[i]);
        }
        // A dead player's view has no weapon: its parts leave the viewmodel camera's layer.
        const std::uint32_t mask = combat.life == sim::LifeState::Dead ? 0U : 1U << kViewLayer;
        // The recoil: from the frame that first sees a new shot (the prediction's, at once), on the frame's clock.
        if (characters->shotPlayer != id) {
            characters->shotPlayer = id;
            characters->shotSeen.reset();
            characters->recoilAt.reset();
        }
        if (characters->shotSeen && combat.lastShotTick > *characters->shotSeen) characters->recoilAt = real->elapsed;
        characters->shotSeen = combat.lastShotTick;
        const float recoil = characters->recoilAt
                                 ? RecoilRadians(viewmodel, static_cast<double>(real->elapsed - *characters->recoilAt) / 1e9)
                                 : 0.0F;
        const T::Transform placement = ViewmodelPlacement(viewmodel, recoil);
        parts.ForEach([&](K::EntityId, const ViewmodelPart& part, K::Mut<R::SkinPose> pose, K::Mut<R::RenderLayers> layers,
                          K::Mut<T::Transform> transform) {
            if (part.weapon != held->weapon) {
                if (layers.Read().mask != 0U) layers->mask = 0U;
                return;
            }
            if (!poses.empty()) pose->nodes = poses[part.model];
            if (layers.Read().mask != mask) layers->mask = mask;
            // (Written only when it moves: at rest nothing changes.)
            const T::Transform& now = transform.Read();
            const bool same = now.translation.x == placement.translation.x && now.translation.y == placement.translation.y &&
                              now.translation.z == placement.translation.z && now.rotation.x == placement.rotation.x &&
                              now.rotation.y == placement.rotation.y && now.rotation.z == placement.rotation.z &&
                              now.rotation.w == placement.rotation.w;
            if (!same) transform.Get() = placement;
        });
        // The reload's sound: its sync point at the clip's magazine_in, once per reload (none without the event's sound).
        // It starts its sync before the event: sent ahead when that is within the next step (the frames see the
        // simulation a step at a time), or, when that has passed (a reload that begins later, a late frame), that far
        // into its clip, as a shot's (StartOf).
        const std::vector<ViewmodelClip>* reloads = viewmodel.ClipsOf(kViewmodelReload);
        if (!viewmodel.reloadSound.clip.empty() && reloads != nullptr && input.reloadStart && input.reloadEnd &&
            held->reloadEndTick != characters->reloadSounded && sound->submitter != nullptr) {
            const double span = *input.reloadEnd - *input.reloadStart;
            const double eventAt = *input.reloadStart + span * viewmodel.magazineInSeconds / reloads->front().Duration();
            const double stepSeconds = static_cast<double>(step) / 1e9;
            if (const auto start = present::StartOf(viewmodel.reloadSound, input.seconds - eventAt, stepSeconds, AU::kSampleRate)) {
                characters->reloadSounded = held->reloadEndTick;
                const auto found = assets->clips.find(viewmodel.reloadSound.clip);
                if (found != assets->clips.end()) {
                    if (const AU::Clip* reloadClip = view->Get(found->second)) {
                        SendSound(*sound->submitter, *reloadClip, present::CentredGains(viewmodel.reloadSound.gain), viewmodel.reloadSound.group,
                                  screen->presentation->sound,
                                  TM::MonotonicClock::now() + std::chrono::duration_cast<TM::Duration>(std::chrono::duration<double>(start->delaySeconds)),
                                  start->clipFrame);
                    }
                }
            }
        }
    });
    return {};
}

// The first-person weapon's parts, once its models are loaded (a failed one is left out): one entity per mesh.
K::SystemResult AddViewmodel(K::Res<ClientAssets> assets, K::Res<WA::AssetView> view, K::Res<WA::AssetRequests> requests,
                             K::Query<K::Read<ViewmodelPart>> parts, K::Res<ClientScreen> screen,
                             K::Spawn<K::Bundle<R::Mesh3d, T::Transform, T::GlobalTransform, R::SkinPose, ViewmodelPart, R::RenderLayers,
                                                K::ChildOf>> spawn) {
    if (parts.Count() != 0) return {};
    for (const auto& models : assets->viewmodels) {
        for (const auto& handle : models) {
            if (Pending(*view, handle)) return {};
        }
    }
    // Every weapon's, under the viewmodel camera, at its fixed placement: it follows the camera (Bevy's first-person
    // view model, examples/camera/first_person_view_model.rs: the arms are a child of the camera). Off its layer until
    // PoseViewmodel shows the weapon held.
    const std::vector<ViewmodelDefinition>& viewmodels = screen->presentation->viewmodels;
    for (std::uint32_t w = 0; w < assets->viewmodels.size() && w < viewmodels.size(); ++w) {
        const ViewmodelDefinition& viewmodel = viewmodels[w];
        const T::Transform placement = ViewmodelPlacement(viewmodel);
        for (std::uint32_t i = 0; i < assets->viewmodels[w].size(); ++i) {
            const GYO::Engine::Model::ModelData* model = view->Get(assets->viewmodels[w][i]);
            if (model == nullptr) continue;
            // The poses are of the copy the definition read (the same file): the drawn copy must have its nodes.
            if (model->nodes.size() != viewmodel.models[i].model->nodes.size()) {
                return Failed("the first-person model the store loaded does not have the definition's nodes: " + viewmodel.models[i].asset);
            }
            for (std::uint32_t m = 0; m < model->meshes.size(); ++m) {
                auto spawned = spawn.New(MeshOf(assets->viewmodels[w][i], *model, m, *requests), placement,
                                         T::GlobalTransform{T::ToMatrix(placement)}, R::SkinPose{}, ViewmodelPart{w, i}, R::RenderLayers{0U},
                                         K::ChildOf{kViewCamera});
                if (!spawned) return Base::Err(std::move(spawned).error());
            }
        }
    }
    return {};
}

// The HUD's ammunition: the held weapon's name (its item's id), its magazine (rounds / capacity) and the rounds the
// player carries of its caliber, or that it reloads; nothing without a weapon, or for one without a magazine.
std::string AmmoText(const HeldView* held) {
    if (held == nullptr || !held->magazine || !held->rounds) return {};
    if (held->reloadEndTick != 0) return held->item + "  装填中…";
    return held->item + "  " + std::to_string(*held->rounds) + " / " + std::to_string(held->magazine->capacity) + "  予備 " +
           std::to_string(held->carried.value_or(0));
}

// The game's HUD, and the departure's cutscene's skip while it is offered (cutscene product-deploy-shot J7; while the
// cutscene shows, the HUD camera draws only that: CoverHudForCutscene).
K::SystemResult ShowHud(K::Res<PW::LocalUser> user, K::Res<ClientControls> controls,
                        K::Res<ClientAssets> assets, K::Res<WA::AssetView> view, K::Res<ClientView> sim, K::Res<WT::ActiveTime> time,
                        K::Res<ClientScreen> screen, K::Res<CutsceneSkip> skip,
                        K::Query<K::Read<PW::Owner>, K::Read<PW::PlayerBody>, K::Read<PW::PlayerCombat>, K::Read<PW::HitLog>,
                                 K::Read<PW::ShotRecord>> players,
                        K::Query<K::Read<HeldView>> helds, K::Query<K::Read<PW::PlayerCombat>, K::Read<PW::HitLog>> victims,
                        K::Query<K::Read<PW::TargetState>> targets, K::Query<K::Write<R::Sprite>> sprites,
                        K::Query<K::Write<R::Shape2d>> shapes, K::ResMut<ClientHud> hud) {
    ClientHud& h = hud.Get();
    if (!h.font) {
        if (const TX::FontData* font = view->Get(assets->font)) {
            auto added = h.text.AddFont(*font, 0);
            if (!added) return Failed("the UI font did not open: " + Base::Describe(added.error()));
            h.font = *added;
        }
    }
    // The own player's state.
    const PW::PlayerBody* body = nullptr;
    const PW::PlayerCombat* combat = nullptr;
    const PW::HitLog* hits = nullptr;
    const PW::ShotRecord* shot = nullptr;
    const HeldView* held = nullptr;
    K::EntityId ownId = 0;
    std::map<K::EntityId, Math::Vec3> feet;
    players.ForEach([&](const K::EntityId id, const PW::Owner& owner, const PW::PlayerBody& b, const PW::PlayerCombat& c,
                        const PW::HitLog& r, const PW::ShotRecord& s) {
        feet[id] = b.feet;
        if (owner.userId != user->userId) return;
        ownId = id;
        body = &b;
        combat = &c;
        hits = &r;
        shot = &s;
        held = helds.Get<HeldView>(id);
    });
    const double now = static_cast<double>(time->elapsed) / 1e9;
    present::HitFeedbackSample feedback;
    if (body != nullptr) {
        // Each hit of this life with its attacker's place in this state (none: the attacker is not in it).
        present::LifeHitRecord own{combat->lives, {}};
        own.attackers.reserve(hits->hits.size());
        for (const PW::Hit& hit : hits->hits) {
            const auto at = feet.find(hit.attacker);
            own.attackers.push_back(at != feet.end() ? std::optional<Math::Vec3>(at->second) : std::nullopt);
        }
        (void)h.feedback.Observe(own, combat->life, body->feet, now);
        feedback = h.feedback.Sample(now, controls->controls.Yaw(), screen->presentation->hitFeedback);
    }
    h.sample = feedback;
    // A hit on what a shot answers for is marked: the shot named it (a player, or a Shootable: overhead-ui declaration
    // 3.5), as the labels' bars count it (NoteOwnHits).
    if (shot != nullptr && h.marker.Observe(shot->tick, shot->target != 0, shot->part == sim::HitPart::Head, now)) h.marked = *shot;
    // A kill turns it red (overhead-ui-followup declaration 2.2: K1 (a), from the Match's states, which may come a few
    // frames after the shot's, after a newer shot too).
    // No hit marker part: no marker (nor its kill).
    const auto& markerSettings = screen->presentation->hitFeedback.hitMarker;
    if (markerSettings && h.marked &&
        KilledBy(ownId, *h.marked, victims.Get<PW::PlayerCombat>(h.marked->target), victims.Get<PW::HitLog>(h.marked->target),
                 targets.Get<PW::TargetState>(h.marked->target))) {
        h.marker.ConfirmKill(h.marked->tick, now, *markerSettings);
    }
    if (auto marker = shapes.GetMut<R::Shape2d>(kHitMarker)) {
        marker.Get() = markerSettings ? HitMarkerShape(*markerSettings, h.marker.Sample(now, *markerSettings)) : R::Shape2d{};
    }
    if (auto flash = shapes.GetMut<R::Shape2d>(kFlash)) {
        const auto& settings = screen->presentation->hitFeedback.flash;
        flash.Get() = settings ? Flash(settings->color, feedback.flashAlpha) : R::Shape2d{};
    }
    if (auto arc = shapes.GetMut<R::Shape2d>(kHitDirection)) {
        const auto& settings = screen->presentation->hitFeedback.direction;
        arc.Get() = settings ? HitDirection(*settings, feedback.directions) : R::Shape2d{};
    }
    // The texts.
    std::string hpText;
    std::string ammoText;
    std::string status;
    if (sim->mismatch.kind != PW::MismatchKind::None) {
        status = MismatchText(sim->mismatch);
    } else if (!sim->connected) {
        status = "Match に接続しています…";
    } else if (body == nullptr) {
        status = "参加しています…";
    } else {
        hpText = "HP " + std::to_string(sim::DisplayPoints(combat->hp));
        if (combat->life == sim::LifeState::Dead) {
            status = "倒されました。まもなく復活します";
        }
        ammoText = AmmoText(held);
    }
    const auto setText = [&](const K::EntityId id, const std::string& text, const float size) {
        auto sprite = sprites.GetMut<R::Sprite>(id);
        if (!sprite) return;
        const auto image = HudImage(h, id, text, size);
        if (!image) return;
        R::Sprite s = sprite.Read();
        PutPicture(s, *image, R::Color8{255, 255, 255, 255});
        sprite.Get() = s;
    };
    setText(kHpText, hpText, 36.0F);
    setText(kAmmoText, ammoText, 36.0F);
    setText(kStatusText, status, 28.0F);
    // What the player looks at can be used: only while playing (no status in the way).
    h.cardShows = body != nullptr && status.empty();
    setText(kSkipText, skip->offered ? CutsceneSkipPrompt() : std::string(), 28.0F);
    // A fresh hit turns the HP red for a while.
    if (auto sprite = sprites.GetMut<R::Sprite>(kHpText); sprite && h.texts[kHpText].image) {
        const auto byte = [](const float v) { return static_cast<std::uint8_t>(std::lround(std::clamp(v, 0.0F, 1.0F) * 255.0F)); };
        const auto& highlight = screen->presentation->hitFeedback.hpHighlight;
        const R::Color8 color = feedback.hpHighlighted && highlight
                                    ? R::Color8{byte(highlight->color[0]), byte(highlight->color[1]), byte(highlight->color[2]), 255}
                                    : R::Color8{255, 255, 255, 255};
        if (sprite.Read().color.r != color.r || sprite.Read().color.g != color.g || sprite.Read().color.b != color.b) sprite->color = color;
    }
    return {};
}

// The focus card under the crosshair (focus-card declaration 3.4): its action line, then its info lines, each a picture
// of its text in its kind's size and colour, stacked down from the settings' distance under the crosshair with their gap
// between (a line with no text takes no room); an info line wider than the settings' width goes on in the next line.
// Nothing while ShowHud has a status in the way (or no own player), nor without the settings (ui/focus_card.json not
// there). Transform and GlobalTransform are written together (no parent).
K::SystemResult ShowFocusCard(K::Res<FocusCard> card, K::Res<ClientScreen> screen, K::ResMut<ClientHud> hud,
                              K::Query<K::Write<R::Sprite>, K::Write<T::Transform>, K::Write<T::GlobalTransform>> pieces) {
    ClientHud& h = hud.Get();
    const std::optional<present::FocusCardSettings::Layout>& layout = screen->presentation->focusCard.layout;
    const bool shows = layout && h.cardShows;
    const auto byte = [](const float v) { return static_cast<std::uint8_t>(std::lround(std::clamp(v, 0.0F, 1.0F) * 255.0F)); };
    static_assert(kCardLines.size() == 1 + present::kFocusCardInfoLines, "a HUD line for the action and each info line");
    const auto& kLines = kCardLines;
    float top = shows ? -layout->belowCrosshairPixels : 0.0F;
    for (std::size_t i = 0; i < kLines.size(); ++i) {
        const bool action = i == 0;
        std::string text;
        if (shows) text = action ? card->action : i - 1 < card->info.size() ? card->info[i - 1] : std::string();
        // The sprite first: the cached picture is the one its sprite shows.
        auto sprite = pieces.GetMut<R::Sprite>(kLines[i]);
        if (!sprite) continue;
        const present::FocusCardSettings::Text* look = shows ? (action ? &layout->action : &layout->info) : nullptr;
        const auto image = HudImage(h, kLines[i], text, look != nullptr ? look->textPixels : 0.0F,
                                    action || !shows ? std::nullopt : std::optional<float>(layout->maxWidthPixels));
        if (image) {
            R::Sprite s = sprite.Read();
            PutPicture(s, *image, look != nullptr ? R::Color8{byte(look->color[0]), byte(look->color[1]), byte(look->color[2]), 255} : R::Color8{});
            sprite.Get() = s;
        }
        const std::shared_ptr<const IM::ImageData>& shown = h.texts[kLines[i]].image;
        if (!shown) continue;
        T::Transform at;
        at.translation = Math::Vec3{0.0F, top, 2.0F};
        if (auto transform = pieces.GetMut<T::Transform>(kLines[i]); transform && !(transform.Read() == at)) {
            transform.Get() = at;
            if (auto global = pieces.GetMut<T::GlobalTransform>(kLines[i])) global.Get() = T::GlobalTransform{T::ToMatrix(at)};
        }
        top -= static_cast<float>(shown->Height()) + (shows ? layout->lineGapPixels : 0.0F);
    }
    return {};
}

K::SystemResult PlaySounds(K::Res<PW::LocalUser> user, K::Res<ClientAssets> assets, K::Res<WA::AssetView> view,
                           K::Res<ClientScreen> screen, K::Res<ClientControls> controls, K::Res<PW::GameRules> rules,
                           K::Query<K::Read<PW::Owner>, K::Read<PW::PlayerBody>, K::Read<PW::PlayerCombat>, K::Read<PW::ShotRecord>,
                                    K::Read<PW::HitLog>> players,
                           K::Query<K::Read<HeldView>> helds, K::Query<K::Read<PW::PickupRecord>> pickups, K::Res<WT::ActiveTime> time,
                           K::Res<ClientOccluders> occluders, K::ResMut<ClientSound> sound) {
    ClientSound& s = sound.Get();
    // The placed cues are this frame's whether or not they can be played.
    const std::vector<PlacedCue> placedCues = std::exchange(s.cues, {});
    if (s.submitter == nullptr) return {};
    const present::SoundSettings& settings = screen->presentation->sound;
    const TM::TimePoint at = TM::MonotonicClock::now();
    const auto send = [&](const std::string& clipId, const present::StereoGains gains, const std::size_t group,
                          const std::uint32_t clipOffset = 0) {
        const auto found = assets->clips.find(clipId);
        if (found == assets->clips.end()) return;
        const AU::Clip* clip = view->Get(found->second);
        if (clip == nullptr) return;
        SendSound(*s.submitter, *clip, gains, group, settings, at, clipOffset);
    };
    // A cue the settings do not have is not played: each way to play looks it up once, and goes on only with it.
    const auto cueOf = [&](const present::SoundCue cue) -> const std::optional<present::SoundSettings::Cue>& {
        return settings.cues[static_cast<std::size_t>(cue)];
    };
    const auto play = [&](const present::SoundSettings::Cue& c, const present::StereoGains gains) { send(c.clip, gains, c.group); };
    const auto centred = [&](const present::SoundCue cue) {
        if (const auto& c = cueOf(cue)) play(*c, present::CentredGains(c->volume));
    };
    const PW::PlayerBody* own = nullptr;
    std::map<K::EntityId, const PW::PlayerBody*> bodies;
    players.ForEach([&](const K::EntityId id, const PW::Owner& owner, const PW::PlayerBody& body, const PW::PlayerCombat&,
                        const PW::ShotRecord&, const PW::HitLog&) {
        bodies[id] = &body;
        if (owner.userId == user->userId) own = &body;
    });
    // The other players' cues are heard at the own player's ear, from the middle of their body; what is drawn between
    // them lowers them (Occluded: the same as hides a label).
    const auto heardGains = [&](const present::SoundCue cue, const Math::Vec3 source) -> std::optional<present::StereoGains> {
        if (own == nullptr) return std::nullopt;
        const Math::Vec3 ear = own->feet + Math::Vec3{0.0F, sim::EyeHeight(rules->body, own->crouched != 0), 0.0F};
        const bool occluded = Occluded(occluders->View(), ear, source);
        return present::HeardGains(cue, ear, controls->controls.Yaw(), source, occluded, settings);
    };
    const auto heardAt = [&](const present::SoundCue cue, const Math::Vec3 source) {
        const auto& c = cueOf(cue);
        if (!c) return;
        if (const auto gains = heardGains(cue, source)) play(*c, *gains);
    };
    const auto middle = [&](const PW::PlayerBody& body) {
        return body.feet + Math::Vec3{0.0F, 0.5F * sim::BodyHeight(rules->body, body.crouched != 0), 0.0F};
    };
    const auto spatial = [&](const present::SoundCue cue, const PW::PlayerBody& body) { heardAt(cue, middle(body)); };
    // A shot sounds its weapon's shot sound (none: silent, the fists), at its gain times the shot cue's volume and
    // reach: the own at the centre (LocalShot), the others' where they are (RemoteShot). A shot cue the settings do not
    // write is not heard, whatever the weapon's shot sound. It starts at the shot, from its sync point on (what comes
    // before in its clip is not heard).
    const auto shotHeard = [&](const K::EntityId id, const bool mine, const PW::PlayerBody& body) {
        const HeldView* held = helds.Get<HeldView>(id);
        const auto& viewmodels = screen->presentation->viewmodels;
        if (held == nullptr || held->weapon >= viewmodels.size() || !viewmodels[held->weapon].shotSound) return;
        const present::EventSound& shot = *viewmodels[held->weapon].shotSound;
        const auto& c = cueOf(mine ? present::SoundCue::LocalShot : present::SoundCue::RemoteShot);
        if (!c) return;
        const auto gains = mine ? std::optional{present::CentredGains(c->volume)} : heardGains(present::SoundCue::RemoteShot, middle(body));
        if (gains) send(shot.clip, present::Scaled(*gains, shot.gain), shot.group, present::ClipFrameAt(shot, 0.0, AU::kSampleRate));
    };
    // A door is heard from its leaf (its own leaf does not stand between: the cue is inside it).
    for (const auto& [cue, leaf] : placedCues) heardAt(cue, leaf);
    const double now = static_cast<double>(time->elapsed) / 1e9;
    std::set<K::EntityId> seen;
    players.ForEach([&](const K::EntityId id, const PW::Owner& owner, const PW::PlayerBody& body, const PW::PlayerCombat& combat,
                        const PW::ShotRecord& shot, const PW::HitLog& hits) {
        seen.insert(id);
        const bool mine = owner.userId == user->userId;
        auto heard = s.shotsHeard.find(id);
        if (heard == s.shotsHeard.end()) {
            // A player seen for the first time: what it did before is not played.
            s.shotsHeard[id] = combat.lastShotTick;
            if (mine) s.confirmedHeard = shot.tick;
        } else if (combat.lastShotTick > heard->second) {
            heard->second = combat.lastShotTick;
            shotHeard(id, mine, body);
        }
        // A player's own sounds: the own player's at the centre, the others' where they are.
        const auto sounded = [&](const present::SoundCue cue) {
            if (mine) {
                centred(cue);
            } else {
                spatial(cue, body);
            }
        };
        // Every player's steps.
        const auto step = s.steps[id].Observe(body.feet, body.grounded != 0, body.crouched != 0, combat.lives, settings);
        if (step != present::FootstepTracker::Step::None) {
            sounded(step == present::FootstepTracker::Step::Footstep ? present::SoundCue::Footstep : present::SoundCue::Landing);
        }
        // The sound fill's cues (sound-fill declaration 2).
        present::PlayerSoundState state;
        state.dryTick = combat.lastDryTick;
        state.dead = combat.life == sim::LifeState::Dead;
        state.lifeTick = combat.lifeTick;
        if (const HeldView* held = helds.Get<HeldView>(id)) {
            state.held = present::WeaponChangeTicks{held->change.since, held->change.changing, held->change.readyTick};
        }
        if (const PW::PickupRecord* pickup = pickups.Get<PW::PickupRecord>(id)) state.pickupTick = pickup->tick;
        const present::PlayerSoundWatch::Cues cues = s.players[id].Observe(state);
        for (std::size_t cue = 0; cue < cues.size(); ++cue) {
            if (cues[cue]) sounded(static_cast<present::SoundCue>(cue));
        }
        if (mine) {
            if (shot.tick > s.confirmedHeard) {
                s.confirmedHeard = shot.tick;
                // The hit is heard where it lands (the target's body), by the spatial rules: a far hit is not heard
                // (the user's decision of 2026-11-26, playtest item 1: B, by distance). The hit marker is the feedback
                // that does not fade with distance.
                if (shot.kind == sim::ShotHitKind::Player) {
                    if (const auto target = bodies.find(shot.target); target != bodies.end()) {
                        spatial(present::SoundCue::HitConfirmed, *target->second);
                    }
                }
            }
            // The sound needs the count only: no attacker's place.
            const present::LifeHitRecord own{combat.lives, std::vector<std::optional<Math::Vec3>>(hits.hits.size())};
            const present::HitFeedbackObservation taken = s.hits.Observe(own, combat.life, body.feet, now);
            if (present::HitTakenSounds(taken.outcome)) {
                centred(present::SoundCue::HitTaken);
            }
        }
    });
    // A player gone (left, or no longer seen) starts again silently if it comes back.
    std::erase_if(s.steps, [&](const auto& entry) { return seen.count(entry.first) == 0; });
    std::erase_if(s.shotsHeard, [&](const auto& entry) { return seen.count(entry.first) == 0; });
    std::erase_if(s.players, [&](const auto& entry) { return seen.count(entry.first) == 0; });
    return {};
}

// ---- The labels over the heads (overhead-ui declaration, sections 3 and 4): each kind's source System writes Overhead
// on its things; ShowOverheads shows every Overhead the same way.

// When the own player last hit what (the own ShotRecord: a newer tick that names a target). A hit is forgotten once
// it can no longer show a bar (after the engaged hold and fade).
K::SystemResult NoteOwnHits(K::Res<ClientScreen> screen, K::Res<PW::LocalUser> user, K::Res<WT::ActiveTime> time,
                            K::Query<K::Read<PW::Owner>, K::Read<PW::ShotRecord>> players, K::ResMut<OwnHits> hits) {
    OwnHits& h = hits.Get();
    const double now = static_cast<double>(time->elapsed) / 1e9;
    players.ForEach([&](K::EntityId, const PW::Owner& owner, const PW::ShotRecord& shot) {
        if (owner.userId != user->userId) return;
        if (!h.seen) {
            // The record before this Client looked is no hit of the own.
            h.seen = shot.tick;
            return;
        }
        if (shot.tick <= *h.seen) return;
        h.seen = shot.tick;
        if (shot.target != 0) h.last[shot.target] = now;
    });
    const std::optional<present::OverheadSettings::Engaged>& engaged = screen->presentation->overhead.engaged;
    // Without the engaged part no hit shows a bar.
    if (!engaged) {
        h.last.clear();
    } else {
        std::erase_if(h.last, [&](const auto& entry) { return now - entry.second > engaged->holdSeconds + engaged->fadeSeconds; });
    }
    return {};
}

// The other players: the name the room shows (PlayerLabel with the Match's PlayerName; Player N until it came), no
// health bar (the user's decision, overhead-ui declaration O1; teammates the same, O6 (b)). A player whose body is not
// drawn (the own player has none: AddCharacters) and a dead one have none.
K::SystemResult TagPlayerOverheads(K::Res<ClientScreen> screen, K::Res<ClientCharacters> characters,
                                   K::Query<K::Read<PW::Owner>, K::Read<PW::PlayerCombat>> players, K::Query<K::Read<PW::PlayerName>> names,
                                   K::Query<K::Read<CharacterPart>> parts, K::Query<K::Write<Overhead>> labels,
                                   K::CommandsFor<K::Inserts<Overhead>, K::Removes<Overhead>> commands) {
    std::set<K::EntityId> drawn;
    parts.ForEach([&](K::EntityId, const CharacterPart& part) { drawn.insert(part.of); });
    // Neither a name nor a bar: no label (the ones there go).
    const std::optional<present::OverheadSettings::Label>& labelSettings = screen->presentation->overhead.label;
    std::set<K::EntityId> labelled;
    players.ForEach([&](const K::EntityId id, const PW::Owner& owner, const PW::PlayerCombat& combat) {
        if (!labelSettings || combat.life != sim::LifeState::Alive || drawn.count(id) == 0) return;
        const auto head = characters->heads.find(id);
        if (head == characters->heads.end()) return;
        const PW::PlayerName* name = names.Get<PW::PlayerName>(id);
        Overhead label{head->second + Math::Vec3{0.0F, labelSettings->headClearanceMetres, 0.0F}, PlayerLabel(owner.userId, name != nullptr ? name->text : std::string_view{}),
                       std::nullopt, present::OverheadPolicy::Engaged};
        labelled.insert(id);
        if (auto now = labels.GetMut<Overhead>(id)) {
            now.Get() = std::move(label);
        } else {
            commands.Insert(id, std::move(label));
        }
    });
    players.ForEach([&](const K::EntityId id, const PW::Owner&, const PW::PlayerCombat&) {
        if (labelled.count(id) == 0 && labels.Get<Overhead>(id) != nullptr) commands.Remove<Overhead>(id);
    });
    return {};
}

// The scene's targets: the name the scene gives (none: no name) and a bar by their health while the Match sends their
// state (none: no bar), shown as the scene says (engaged or always).
K::SystemResult TagTargetOverheads(K::Res<ClientScreen> screen, K::Query<K::Read<PW::TargetShape>> targets,
                                   K::Query<K::Read<PW::TargetState>> states, K::Query<K::Write<Overhead>> labels,
                                   K::CommandsFor<K::Inserts<Overhead>, K::Removes<>> commands) {
    // Neither a name nor a bar: no label.
    const std::optional<present::OverheadSettings::Label>& labelSettings = screen->presentation->overhead.label;
    if (!labelSettings) return {};
    targets.ForEach([&](const K::EntityId id, const PW::TargetShape& shape) {
        const PW::TargetState* state = states.Get<PW::TargetState>(id);
        Overhead label{shape.at + Math::Vec3{0.0F, shape.size.y + labelSettings->headClearanceMetres, 0.0F}, shape.name,
                       state != nullptr ? std::optional<float>(present::HealthFraction(state->hp, shape.health)) : std::nullopt,
                       shape.bar == PW::TargetBar::Always ? present::OverheadPolicy::Always : present::OverheadPolicy::Engaged};
        if (auto now = labels.GetMut<Overhead>(id)) {
            now.Get() = std::move(label);
        } else {
            commands.Insert(id, std::move(label));
        }
    });
    return {};
}

// Main/Update, after ShowDoors (this frame's swing): the boxes of the scene's objects as they are drawn, for what the
// sounds and the labels ask stands between. A door's leaf where its picture has swung to (one whose picture is not
// made yet is not drawn); a target and a fixture (a merchant, a stash chest, a deploy gate) where it stands.
K::SystemResult GatherOccluders(K::Res<ClientDoors> doors, K::Query<K::Read<PW::TargetShape>> targets, K::Query<K::Read<ShownFixture>> fixtures,
                                K::ResMut<ClientOccluders> occluders) {
    std::vector<OccluderBox> boxes;
    for (const auto& [id, door] : doors->doors) {
        if (door.picture == 0) continue;
        const T::Transform pose = PW::DoorLeafPose(door.shape, door.turned);
        boxes.push_back(OccluderBox{PW::DoorLeaf(door.shape), GYO::Engine::Physics3d::Pose{pose.translation, pose.rotation}, id});
    }
    targets.ForEach([&](const K::EntityId id, const PW::TargetShape& shape) {
        const T::Transform pose = PW::TargetPose(shape);
        boxes.push_back(OccluderBox{PW::TargetBox(shape), GYO::Engine::Physics3d::Pose{pose.translation, pose.rotation}, id});
    });
    fixtures.ForEach([&](const K::EntityId id, const ShownFixture& shown) {
        const T::Transform pose = PW::FixturePose(shown.fixture.shape);
        boxes.push_back(OccluderBox{PW::FixtureBox(shown.fixture.shape), GYO::Engine::Physics3d::Pose{pose.translation, pose.rotation}, id});
    });
    occluders->boxes = std::move(boxes);
    return {};
}

// Main/PostUpdate, after the camera Module's update and the transforms' propagation (this frame's camera), before
// ShowOverheads: what the crosshair rests on this frame (client::AimedAt: the walls, the scene's boxes and the drawn
// bodies, the nearest). Resting on a thing with a label holds its name; anything else lets the name linger and fade.
K::SystemResult AimNames(K::Res<WT::ActiveTime> time, K::Res<ClientOccluders> occluders, K::Res<ClientCharacters> characters,
                         K::Query<K::Read<C::ComputedCamera>> cameras, K::Query<K::Read<T::GlobalTransform>> views,
                         K::Query<K::Read<Overhead>> labels, K::ResMut<AimedName> aimed) {
    const C::ComputedCamera* world = cameras.Get<C::ComputedCamera>(kCamera);
    const T::GlobalTransform* view = views.Get<T::GlobalTransform>(kCamera);
    if (world == nullptr || view == nullptr) return {};
    const std::optional<Math::Ray> ray = CrosshairRay(*world, *view);
    if (!ray) return {};
    const K::EntityId on = AimedAt(*ray, kFar, occluders->View(), characters->shapes);
    const Overhead* label = on != 0 ? labels.Get<Overhead>(on) : nullptr;
    if (label == nullptr || label->label.empty()) return {};
    aimed->target = on;
    aimed->last = static_cast<double>(time->elapsed) / 1e9;
    return {};
}

// A health bar: its back, and its fill from the left by the fraction (the low colour at or below the low mark; none:
// never).
R::Shape2d OverheadBar(const present::OverheadSettings::Bar& s, const std::optional<float> lowHealth, const float fraction, const float alpha) {
    R::Shape2d shape;
    const auto byte = [](const float v) { return static_cast<std::uint8_t>(std::lround(std::clamp(v, 0.0F, 1.0F) * 255.0F)); };
    const float w = s.widthPixels / 2;
    const float h = s.heightPixels / 2;
    Rect(shape.vertices, shape.indices, -w, -h, w, h,
         R::Color8{byte(s.backColor[0]), byte(s.backColor[1]), byte(s.backColor[2]), byte(s.backAlpha * alpha)});
    const auto& rgb = lowHealth && fraction <= *lowHealth ? s.lowColor : s.fillColor;
    if (fraction > 0.0F) {
        Rect(shape.vertices, shape.indices, -w, -h, -w + s.widthPixels * std::clamp(fraction, 0.0F, 1.0F), h,
             R::Color8{byte(rgb[0]), byte(rgb[1]), byte(rgb[2]), byte(alpha)});
    }
    return shape;
}

// Main/PostUpdate, after the camera Module's update and the transforms' propagation (this frame's cameras): every
// Overhead's name and bar on the HUD's layer where the world camera sees its anchor (client::PlaceOverhead), its bar's
// alpha by its policy (present::OverheadBarAlpha), its name's by the crosshair (present::AimedNameAlpha) and its size by
// the distance (present::NameScale); hidden behind the camera, off the picture or behind the walls. Its
// pieces are made for a new one and go with it. Transform and GlobalTransform are written together (no parent): the
// label is drawn where it is this frame.
K::SystemResult ShowOverheads(K::Res<ClientScreen> screen, K::Res<WT::ActiveTime> time, K::Res<OwnHits> hits, K::Res<AimedName> aimed,
                              K::Res<ClientOccluders> occluders,
                              K::Query<K::Read<C::ComputedCamera>> cameras, K::Query<K::Read<Overhead>> labels,
                              K::Query<K::Read<OverheadPart>, K::Write<R::Sprite>> names,
                              K::Query<K::Read<OverheadPart>, K::Write<R::Shape2d>> bars,
                              K::Query<K::Write<T::Transform>, K::Write<T::GlobalTransform>> placed,
                              K::ResMut<ClientHud> hud,
                              K::Spawn<K::Bundle<R::Sprite, T::Transform, T::GlobalTransform, R::RenderLayers, OverheadPart>> spawnName,
                              K::Spawn<K::Bundle<R::Shape2d, T::Transform, T::GlobalTransform, R::RenderLayers, OverheadPart>> spawnBar,
                              K::Despawn despawn) {
    const present::OverheadSettings& settings = screen->presentation->overhead;
    // Neither a name nor a bar: no label is tagged, so none to show.
    if (!settings.label) return {};
    const present::OverheadSettings::Label& s = *settings.label;
    const std::optional<present::OverheadSettings::Engaged>& engaged = settings.engaged;
    const C::ComputedCamera* world = cameras.Get<C::ComputedCamera>(kCamera);
    const T::GlobalTransform* worldView = placed.Get<T::GlobalTransform>(kCamera);
    const C::ComputedCamera* flat = cameras.Get<C::ComputedCamera>(kHudCamera);
    const T::GlobalTransform* flatView = placed.Get<T::GlobalTransform>(kHudCamera);
    if (world == nullptr || worldView == nullptr || flat == nullptr || flatView == nullptr) return {};
    // Copies: the pieces' transforms are written through the same query below.
    const T::GlobalTransform eye = *worldView;
    const T::GlobalTransform flatEye = *flatView;
    ClientHud& h = hud.Get();
    const double now = static_cast<double>(time->elapsed) / 1e9;
    const auto byte = [](const float v) { return static_cast<std::uint8_t>(std::lround(std::clamp(v, 0.0F, 1.0F) * 255.0F)); };
    // Each label's place this frame (none: hidden), its bar's and its name's alpha, and its name's scale.
    struct Shown final {
        std::optional<Math::Vec2> at;
        float barAlpha = 0.0F;
        float nameAlpha = 0.0F;
        float nameScale = 1.0F;
    };
    const Math::Vec3 eyeAt{eye.matrix.values[12], eye.matrix.values[13], eye.matrix.values[14]};
    std::map<K::EntityId, Shown> shown;
    const Occluders view = occluders->View();
    labels.ForEach([&](const K::EntityId id, const Overhead& label) {
        Shown& one = shown[id];
        const auto last = hits->last.find(id);
        // No bar part: no bar; no name part: no name.
        if (s.bar) {
            one.barAlpha = present::OverheadBarAlpha(label.bar, label.health,
                                                     last != hits->last.end() ? std::optional<double>(last->second) : std::nullopt, now, engaged);
        }
        if (s.name) {
            if (aimed->target == id) one.nameAlpha = present::AimedNameAlpha(aimed->last, now, *s.name);
            one.nameScale = present::NameScale(Math::Distance(eyeAt, label.anchor), *s.name);
        }
        if (one.nameAlpha <= 0.0F && one.barAlpha <= 0.0F) return;
        const OverheadPlacement placement = PlaceOverhead(*world, eye, *flat, flatEye, label.anchor, view, id);
        if (const auto* at = std::get_if<Math::Vec2>(&placement)) one.at = *at;
    });
    const auto put = [&placed](const K::EntityId part, const Math::Vec2 at, const float scale = 1.0F) {
        T::Transform t;
        t.translation = {std::round(at.x), std::round(at.y), 0.5F};
        t.scale = {scale, scale, 1.0F};
        if (auto transform = placed.GetMut<T::Transform>(part)) transform.Get() = t;
        if (auto global = placed.GetMut<T::GlobalTransform>(part)) global.Get() = T::GlobalTransform{T::ToMatrix(t)};
    };
    std::set<K::EntityId> withName;
    std::set<K::EntityId> withBar;
    names.ForEach([&](const K::EntityId part, const OverheadPart& which, K::Mut<R::Sprite> sprite) {
        if (which.bar) return;
        const auto found = shown.find(which.target);
        if (found == shown.end()) {
            despawn.Entity(part);
            h.texts.erase(part);
            return;
        }
        withName.insert(which.target);
        const Overhead& label = *labels.Get<Overhead>(which.target);
        HudText& cached = h.texts[part];
        if (cached.text != label.label || (!cached.image && !label.label.empty())) {
            cached.text = label.label;
            cached.image = label.label.empty() || !h.font || !s.name ? nullptr : TextPicture(h, label.label, s.name->textPixels);
        }
        // A name shows only with the settings' name part (its alpha stays 0 without it).
        const bool visible = s.name && found->second.at && cached.image && found->second.nameAlpha > 0.0F;
        const R::Color8 color = visible ? R::Color8{byte(s.name->color[0]), byte(s.name->color[1]), byte(s.name->color[2]), byte(found->second.nameAlpha)}
                                        : R::Color8{0, 0, 0, 0};
        const bool same = sprite.Read().color == color &&
                          (visible ? std::get_if<std::shared_ptr<const IM::ImageData>>(&sprite.Read().image) != nullptr &&
                                         *std::get_if<std::shared_ptr<const IM::ImageData>>(&sprite.Read().image) == cached.image
                                   : std::holds_alternative<std::monostate>(sprite.Read().image));
        if (!same) {
            R::Sprite next = sprite.Read();
            next.color = color;
            next.image = visible ? R::ImageRef{cached.image} : R::ImageRef{std::monostate{}};
            sprite.Get() = next;
        }
        if (visible) {
            // Above the bar when the bar shows, else at the anchor.
            const float lift = found->second.barAlpha > 0.0F && s.bar ? s.bar->heightPixels / 2 + s.bar->gapPixels : 0.0F;
            put(part, *found->second.at + Math::Vec2{0.0F, lift}, found->second.nameScale);
        }
    });
    bars.ForEach([&](const K::EntityId part, const OverheadPart& which, K::Mut<R::Shape2d> shape) {
        if (!which.bar) return;
        const auto found = shown.find(which.target);
        if (found == shown.end()) {
            despawn.Entity(part);
            return;
        }
        withBar.insert(which.target);
        const Overhead& label = *labels.Get<Overhead>(which.target);
        // A bar shows only with the settings' bar part (its alpha stays 0 without it).
        if (!s.bar || !found->second.at || !label.health || found->second.barAlpha <= 0.0F) {
            if (!shape.Read().vertices.empty()) shape.Get() = R::Shape2d{};
            return;
        }
        shape.Get() = OverheadBar(*s.bar, engaged ? std::optional<float>(engaged->lowHealth) : std::nullopt, *label.health,
                                  found->second.barAlpha);
        put(part, *found->second.at);
    });
    // The pieces of a new label: drawn from the next frame.
    for (const auto& [target, one] : shown) {
        const Overhead& label = *labels.Get<Overhead>(target);
        if (withName.count(target) == 0 && !label.label.empty()) {
            R::Sprite sprite;
            sprite.anchor = {0.0F, -0.5F};
            sprite.color = R::Color8{0, 0, 0, 0};
            auto spawned = spawnName.New(std::move(sprite), T::Transform{}, T::GlobalTransform{}, R::RenderLayers{1U << kHudLayer},
                                         OverheadPart{target, false});
            if (!spawned) return Base::Err(std::move(spawned).error());
        }
        if (withBar.count(target) == 0 && label.health) {
            auto spawned = spawnBar.New(R::Shape2d{}, T::Transform{}, T::GlobalTransform{}, R::RenderLayers{1U << kHudLayer}, OverheadPart{target, true});
            if (!spawned) return Base::Err(std::move(spawned).error());
        }
    }
    return {};
}

// The player's words for why the connection ended. A refusal of the Match's admission says the refusal it names (its
// code: match::DecodeAdmissionRefusal); a detail without a code is said as it came.
std::string EndText(const N::PeerDisconnected& end) {
    const auto refusal = end.reason == N::DisconnectReason::Refused ? match::DecodeAdmissionRefusal(end.detail) : std::nullopt;
    const std::string said = refusal ? std::string(match::AdmissionRefusalName(*refusal)) : end.detail;
    const std::string detail = said.empty() ? std::string() : "（" + said + "）";
    switch (end.reason) {
    case N::DisconnectReason::Refused: return "Match に断られました" + detail;
    case N::DisconnectReason::HandshakeTimeout: return "Match から応答がありません。アドレスと Match の起動を確かめてください";
    case N::DisconnectReason::Timeout: return "Match との接続が切れました（応答がなくなりました）";
    case N::DisconnectReason::ClosedByRemote: return "Match が接続を閉じました";
    case N::DisconnectReason::Closed: return "接続を閉じました";
    default: return std::string("Match と合いません: ") + N::ToString(end.reason) + detail;
    }
}

// The connection's end, as the program and the lobby show it (the Frame World's LeaveOnEnd goes back to the lobby with
// the reason).
K::SystemResult NoteSessionEnd(K::MessageReader<N::PeerDisconnected> ends, K::ResMut<ClientSessionEnd> session) {
    for (const N::PeerDisconnected* end : ends.Read()) {
        session->ended = true;
        session->reason = EndText(*end);
        session->cause = end->reason;
        session->detail = end->detail;
    }
    return {};
}

// Sim World, Main/Update: one HandInCarried for each new count of sends the Frame World asked (CollectClientMessages
// sends it to the Match).
K::SystemResult SendHandIn(K::ResMut<SimHandIn> handIn, K::MessageWriter<PW::HandInCarried> messages) {
    const SimHandIn& now = handIn.Read();
    if (!now.asked || now.askedSends == now.sent) return {};
    messages.Send(*now.asked);
    handIn->sent = now.askedSends;
    return {};
}

// Sim World, Main/Update: one LeaveMatch for each new count of sends the Frame World asked.
K::SystemResult SendLeave(K::ResMut<SimHandIn> handIn, K::MessageWriter<PW::LeaveMatch> messages) {
    if (handIn.Read().leaveAsked == handIn.Read().leaveSent) return {};
    messages.Send(PW::LeaveMatch{});
    handIn->leaveSent = handIn.Read().leaveAsked;
    return {};
}

// Sim World, Main/Update: the Match's newest receipt and settlement, and its answer to the leave (net delivers them in
// PreUpdate).
K::SystemResult NoteCarriedReplies(K::MessageReader<PW::CarriedReceived> receipts, K::MessageReader<PW::CarriedOut> settlements,
                                   K::MessageReader<PW::LeftMatch> lefts, K::ResMut<SimHandIn> handIn) {
    for (const PW::CarriedReceived* receipt : receipts.Read()) handIn->receipt = *receipt;
    for (const PW::CarriedOut* out : settlements.Read()) handIn->outcome = *out;
    if (!lefts.Read().empty() && !handIn.Read().left) handIn->left = true;
    return {};
}

// Sim World, Main/Update: the Match's MatchInfo, once it says its arena (its new World says it once its walls are
// built), tells which leg it plays. The first one this World is told is the leg it plays; another one later is the leg
// the Match moved on to. Until the game is built again on it, this World keeps the older leg; what the new World sends
// meanwhile is applied here (and counted).
K::SystemResult NoteLegMove(K::Res<PW::MatchInfo> info, K::ResMut<SimLegs> legs) {
    if (info->arenaId.empty() || legs.Read().movedTo) return {};
    if (!legs.Read().first) {
        legs->first = info->legsPlayed;
        return {};
    }
    if (info->legsPlayed != *legs.Read().first) legs->movedTo = ClientView::MatchLeg{info->arenaId, info->teamRulesId, info->stageId};
    return {};
}

// Which game the screen is and where it goes back to: the Gateway's room the lobby leaves (multiplayer), the player's
// save and whether the rules it plays take the carried items from it (sim::EntryRules); multiplayer's hand-in: its seconds
// (client.json's hand_in), the user it plays as, the Gateway it came through and how long the Match keeps a seat by the
// rules it plays (sim::SeatRules: the save's entry); the leave's and the reconnection's seconds (client.json's reconnect), the
// ResumeMatch whose attempt the game is (none: a game entered), and where the Client would have started
// (ClientStart::afterSplash: a ResumeMatch begun at the start goes on there).
struct GameOrigin final {
    static constexpr bool kInSummary = false;
    Screen screen = Screen::MultiGame;
    std::uint64_t room = 0;
    std::string savePath;
    // Whether the game takes the carried items from the save (the stage's entry rules), and so writes back what the
    // player has when it ends: not, it neither reads nor hands in, nor writes the save in any way.
    bool takesCarried = false;
    std::string expedition;  // the screen's (ScreenChange::expedition): the single player's room comes back to it
    std::optional<N::NetConnectTarget> connect;  // the screen's (ScreenChange::connect): the game again on another arena
    std::shared_ptr<const PW::GameContent> game;  // the arenas and team rules this Client has
    PW::HandInSeconds handIn;
    std::uint64_t user = 0;
    std::string gateway;
    std::optional<double> holdSeconds;
    PW::ReconnectSeconds reconnect;
    std::optional<ResumeState> resume;
    ScreenChange afterStart;
};

// The single player's entry (save-loadout declaration 6.2): the list it entered with (ScreenChange::carried, the save's
// carried list as the room read it), whether the Solo World's player made from it has been seen, whether the entries
// it refused are in the save's stash, and why their write failed (empty: it did not).
struct SoloEntry final {
    static constexpr bool kInSummary = false;
    std::vector<PW::CarriedItem> entered{};
    bool seen = false;
    bool stashed = false;
    std::string problem{};
};

// The menu's leave of a multiplayer game (disconnect-keep-seat declaration 4.11): whether it began (the save written),
// when its first and last LeaveMatch were asked (RealTime) and how many, and why the save could not be written (the
// player stays in the game then).
struct LeaveState final {
    static constexpr bool kInSummary = false;
    bool started = false;
    WT::Nanoseconds firstSent = 0;
    WT::Nanoseconds lastSent = 0;
    std::uint64_t sends = 0;
    std::string problem;
};

// The share of the bar each step reaches, and how many frames the warm-up waits at most for draws to stop being
// skipped (a texture or a pipeline that cannot be made would hold it for ever).
constexpr double kAssetsShare = 0.8;
constexpr double kWarmShare = 0.85;
constexpr double kNetworkShare = 0.9;
constexpr std::uint64_t kWarmFramesAtMost = 120;

// The steps of the loading, in order; each waits for the ones before it.
K::SystemResult TrackReadiness(K::Res<ClientAssets> assets, K::Res<CutsceneAssets> cutscenes, K::Res<WA::AssetView> view, K::Res<ClientView> sim, K::Res<DrawnFrames> drawn,
                               K::Res<PW::MapLoad> map, K::Query<K::Read<Ui::UiRoot>, K::Read<Ui::UiRootState>> roots,
                               K::ResMut<GameReadiness> readiness) {
    if (readiness.Read().ready) return {};
    GameReadiness next = readiness.Read();
    next.covered = next.covered || (roots.Get<Ui::UiRootState>(kOverlay) != nullptr && roots.Get<Ui::UiRootState>(kOverlay)->shown);
    // The assets: the game's (the scene's cutscenes and the sounds of their segments too: cutscene product-deploy-shot J2)
    // and the overlay's document, and the map: this World's picture of it (its regions count in the bar) and the Sim (or
    // Solo) World's walls.
    bool assetsDone = false;
    if (assets->requested) {
        std::vector<WA::UntypedHandle> handles;
        const auto add = [&handles](const WA::UntypedHandle handle) {
            if (!handle.Id().Empty()) handles.push_back(handle);  // an empty Handle names nothing to wait for
        };
        const ClientAssets& a = *assets;
        add(a.body);
        for (const auto& held : a.heldWeapons) add(held);
        for (const auto& models : a.viewmodels) {
            for (const auto& model : models) add(model);
        }
        add(a.font);
        for (const auto& [id, clip] : a.clips) add(clip);
        for (const WA::UntypedHandle& handle : CutsceneHandles(*cutscenes)) add(handle);
        if (const Ui::UiRoot* overlay = roots.Get<Ui::UiRoot>(kOverlay)) {
            if (const auto* document = std::get_if<A::Handle<Ui::UiAsset>>(&overlay->document)) add(*document);
        }
        const WA::AssetReadiness ready = view->Ready(handles);
        // A failed asset does not hold the game: it shows without it (game-flow declaration, revision 4).
        const std::size_t total = handles.size() + map->total;
        const double done = total == 0 ? 0.0 : static_cast<double>(ready.loaded + ready.failed + map->done) / static_cast<double>(total);
        next.progress = std::max(next.progress, kAssetsShare * done);
        assetsDone = ready.allFinished && ready.dependenciesFinished && map->stage == PW::MapStage::Done &&
                     sim->mapLoad.stage == PW::MapStage::Done;
    }
    if (!assetsDone) {
        // Not (or no more): everything after it again.
        next.assets = false;
        next.warmed = next.network = false;
        next.warmFrom.reset();
        next.lastFrom.reset();
        readiness.Get() = std::move(next);
        return {};
    }
    next.assets = true;
    // The warm-up: the game drawn under the overlay until two frames are shown with no draw skipped (the textures,
    // meshes and pipelines made), at most kWarmFramesAtMost frames after the assets were done.
    if (next.covered && !next.warmed) {
        if (!drawn->known) {
            next.warmed = true;
        } else if (!next.warmFrom) {
            next.warmFrom = drawn->shown;
            if (!next.warmStart) next.warmStart = drawn->shown;
            next.skippedAt = drawn->skipped;
        } else if (drawn->skipped != next.skippedAt || drawn->waiting != 0) {
            // A draw skipped, or a mesh still waiting for its frame (mesh_render's bytes a frame): the two frames
            // count again.
            next.warmFrom = drawn->shown;
            next.skippedAt = drawn->skipped;
        }
        if (drawn->known && next.warmFrom &&
            (drawn->shown >= *next.warmFrom + 2 || drawn->shown >= *next.warmStart + kWarmFramesAtMost)) {
            next.warmed = true;
        }
        next.progress = std::max(next.progress, kWarmShare);
    }
    if (next.warmed) {
        next.network = sim->ownPlayer != 0 && sim->mismatch.kind == PW::MismatchKind::None;
        if (next.network) next.progress = std::max(next.progress, kNetworkShare);
    }
    if (next.network) {
        // One more frame drawn with all of it: the first frame the player will see.
        if (!next.lastFrom) {
            next.lastFrom = drawn->known ? drawn->shown : 0;
        } else if (!drawn->known || drawn->shown > *next.lastFrom) {
            next.ready = true;
            next.progress = 1.0;
        }
    } else {
        next.lastFrom.reset();
    }
    readiness.Get() = std::move(next);
    return {};
}

// What the HUD camera draws once the game shows: the game's HUD, or while the own player's departure's cutscene shows
// the cutscene's own (its skip) instead: the game's HUD, its labels over the heads too, goes as one (cutscene
// product-deploy-shot J10).
std::uint32_t HudLayers(const DeparturePhase& departure) { return 1U << (departure.cutsceneShows ? kCutsceneHudLayer : kHudLayer); }

// Nothing of the game is drawn before the overlay covers it (its document loads first): the cameras see no layer and
// the world camera clears to black; then they see theirs.
K::SystemResult RevealUnderCover(K::Res<GameReadiness> readiness, K::Res<DeparturePhase> departure,
                                 K::Query<K::Write<R::RenderLayers>, K::Write<R::ClearColorConfig>> cameras, K::ResMut<CoverState> cover) {
    if (cover.Read().revealed || !readiness->covered) return {};
    cover->revealed = true;
    if (auto layers = cameras.GetMut<R::RenderLayers>(kCamera)) layers->mask = 1U << kWorldLayer;
    if (auto layers = cameras.GetMut<R::RenderLayers>(kCutsceneCamera)) layers->mask = 1U << kWorldLayer;
    if (auto layers = cameras.GetMut<R::RenderLayers>(kViewCamera)) layers->mask = 1U << kViewLayer;
    if (auto layers = cameras.GetMut<R::RenderLayers>(kHudCamera)) layers->mask = HudLayers(*departure);
    if (auto clear = cameras.GetMut<R::ClearColorConfig>(kCamera)) *clear = kSky;
    return {};
}

// Once revealed, the HUD camera draws what the departure's phase says (before: nothing; RevealUnderCover gives it).
K::SystemResult CoverHudForCutscene(K::Res<CoverState> cover, K::Res<DeparturePhase> departure, K::Query<K::Write<R::RenderLayers>> cameras) {
    if (!cover->revealed) return {};
    auto layers = cameras.GetMut<R::RenderLayers>(kHudCamera);
    if (layers && layers.Read().mask != HudLayers(*departure)) layers->mask = HudLayers(*departure);
    return {};
}

// The player's words for where the loading is (resuming: an attempt of ResumeMatch).
std::string LoadingText(const GameReadiness& readiness, const ClientView& sim, const PW::MapLoad& map, const Screen screen, const bool resuming) {
    if (!readiness.assets) {
        if (map.stage == PW::MapStage::Reading && map.total > 0) {
            return "地図を読み込んでいます…（" + std::to_string(map.done) + "/" + std::to_string(map.total) + "）";
        }
        if (map.stage == PW::MapStage::Building || sim.mapLoad.stage == PW::MapStage::Building) return "地図を組み立てています…";
        return "データを読み込んでいます…";
    }
    if (!readiness.warmed) return "描画の準備をしています…";
    if (!readiness.network) return screen != Screen::MultiGame ? "準備しています…" : resuming ? "再接続中…" : "対戦に接続しています…";
    if (!readiness.ready) return "最初の画面を描いています…";
    if (!sim.started) return "ほかのプレイヤーを待っています…";
    return {};
}

// The loading screen's words once the own player has set off and its cutscene is over: what comes next loading, then
// the others waited for when the players go together (the Match lets every one go at once), else its own going.
std::string DepartureText(const DepartureLoad& departure, const bool together) {
    if (!departure.readyToGo) return "データを読み込んでいます…";
    return together ? "ほかのプレイヤーを待っています…" : "出発しています…";
}

// The game shows: loaded, drawn, and the match started (the loading screen gives way to it).
bool GameShows(const GameReadiness& readiness, const ClientView& sim) { return readiness.ready && sim.started; }
bool GameShowsNow(K::Res<GameReadiness> readiness, K::Res<ClientView> sim) { return GameShows(*readiness, *sim); }

// The loading screen's canvas: the game's ("loading", its 中止 the player's way out), or once the own player has set off
// and its cutscene is over, the departure's ("departing": no way out, the departure is not taken back).
std::string_view LoadingCanvas(const DeparturePhase& departure) { return departure.over ? "departing" : "loading"; }

// ---- The game screen's pages (client/Pages.hpp, GamePage; assets/object_fps_pvp/ui/pvp_game.json): Loading (canvas
// "loading") until the game is ready and the match started, then Playing (no overlay), and Paused (canvas "pause")
// while the pointer is the player's. Entering a page puts its root on kOverlay (the HUD camera's), leaving takes it.

// The overlay's document, held for the screen (each page's root finds it loaded), the pause's title and the words of its
// way out (single player: the evacuation; multiplayer: the leave).
struct OverlayDocument final {
    static constexpr bool kInSummary = false;
    A::Handle<Ui::UiAsset> document;
    std::string title;
    std::string evacuate;
};

using OverlayRoots = K::CommandsFor<K::Inserts<Ui::UiRoot, Ui::UiRootState, Ui::UiBindings>, K::Removes<Ui::UiRoot, Ui::UiRootState, Ui::UiBindings>>;

void PutOverlay(OverlayRoots& roots, const OverlayDocument& overlay, std::string canvas, Ui::UiBindings bindings) {
    Ui::UiRoot root;
    root.document = overlay.document;
    root.canvas = std::move(canvas);
    root.camera = kHudCamera;
    roots.Insert(kOverlay, std::move(root));
    roots.Insert(kOverlay, Ui::UiRootState{});
    roots.Insert(kOverlay, std::move(bindings));
}

K::SystemResult TakeOverlay(OverlayRoots roots) {
    roots.Remove<Ui::UiRoot>(kOverlay);
    roots.Remove<Ui::UiRootState>(kOverlay);
    roots.Remove<Ui::UiBindings>(kOverlay);
    return {};
}

// The loading screen's words and bar as it is put.
Ui::UiBindings LoadingBindings() {
    Ui::UiBindings bindings;
    bindings.Set("loading", std::string("データを読み込んでいます…"));
    bindings.Set("progress", 0.0);
    return bindings;
}
// GamePage.Enter.Loading / Enter.Paused (each Exit is TakeOverlay; Playing has no overlay).
K::SystemResult EnterLoading(K::Res<OverlayDocument> overlay, K::Res<DeparturePhase> departure, OverlayRoots roots) {
    PutOverlay(roots, *overlay, std::string(LoadingCanvas(*departure)), LoadingBindings());
    return {};
}
K::SystemResult EnterPaused(K::Res<OverlayDocument> overlay, K::Res<ClientSettings> settings, OverlayRoots roots) {
    Ui::UiBindings bindings;
    bindings.Set("title", overlay->title);
    bindings.Set("resume_label", std::string("続ける"));
    bindings.Set("performance_overlay", PerformanceOverlayLabel(settings->performanceOverlay));
    bindings.Set("evacuate_label", overlay->evacuate);
    PutOverlay(roots, *overlay, "pause", std::move(bindings));
    return {};
}
// GamePage.Enter.Leaving: the leave's confirmation (canvas "leave"; its status: why the save could not be written).
K::SystemResult EnterLeaving(K::Res<OverlayDocument> overlay, K::Res<LeaveState> leave, OverlayRoots roots) {
    Ui::UiBindings bindings;
    bindings.Set("leave_status", leave->problem);
    PutOverlay(roots, *overlay, "leave", std::move(bindings));
    return {};
}

// Loading: the loading screen's words and bar; the game, once it shows. Once the own player has set off and its cutscene
// is over (cutscene product-deploy-shot revision 3, section 8.5: the default progress bar after a skip), the canvas, the
// words and the bar are the departure's, and the page stays until the game ends.
K::SystemResult ShowLoading(K::Res<GameReadiness> readiness, K::Res<ClientView> sim, K::Res<PW::MapLoad> map, K::Res<GameOrigin> origin,
                            K::Res<PW::GameRules> rules, K::Res<DeparturePhase> phase, K::Res<DepartureLoad> departure,
                            K::Res<OverlayDocument> overlay, K::Query<K::Read<Ui::UiRoot>> pages, K::Query<K::Write<Ui::UiBindings>> roots,
                            OverlayRoots put, K::ResMut<GamePageRequest> page) {
    const bool departing = phase->over;
    if (!departing && GameShows(*readiness, *sim)) {
        page->Request(GamePage::Playing);
        return {};
    }
    // Set off and over while the page was already the loading screen (a Client that came back with no cutscene to
    // play): the departure's canvas instead.
    if (const Ui::UiRoot* root = pages.Get<Ui::UiRoot>(kOverlay); root != nullptr && root->canvas != LoadingCanvas(*phase)) {
        PutOverlay(put, *overlay, std::string(LoadingCanvas(*phase)), LoadingBindings());
        return {};
    }
    auto bindings = roots.GetMut<Ui::UiBindings>(kOverlay);
    if (!bindings) return {};
    const std::string text = departing ? DepartureText(*departure, rules->tables.departure.together)
                                       : LoadingText(*readiness, *sim, *map, origin->screen, origin->resume.has_value());
    const double share = departing ? departure->progress : readiness->progress;
    const auto* shown = bindings->Find("loading");
    if (shown == nullptr || std::get<std::string>(*shown) != text) bindings->Set("loading", text);
    const auto* progress = bindings->Find("progress");
    if (progress == nullptr || std::get<double>(*progress) != share) bindings->Set("progress", share);
    return {};
}

// GamePage.Enter.Playing: the game asks for the pointer, whichever way the page was entered (the loading screen gone,
// 続ける, back from the merchant or the stash); the controls take it in the first frame with the focus and no box over
// the game (ReadControls): a window behind another holds no pointer, and the click that brings it to the front is the
// platform's, not the game's.
// Playing -> Paused when the pointer is given back (Tab, Esc, the focus lost) or Esc is pressed: a change, not a pointer
// the game does not have yet (taking it is no pause). The pause drops a request not yet taken (asked in the frame the
// page was entered, it would take the pointer under the pause's box before the box shows). Paused -> Playing by 続ける
// (Resume): the pause's box has the pointer, a click or Tab under it is the box's (ReadControls). PlayOnCapture: a pause
// whose box is not shown (its document failed) is left as the game takes the pointer.
K::SystemResult EnterPlaying(K::ResMut<ClientControls> controls) {
    controls->controls.RequestPointer();
    return {};
}
K::SystemResult PauseOnRelease(K::ResMut<ClientControls> controls, K::ResMut<GamePageRequest> page) {
    if (!controls.Read().pauseAsked) return {};
    controls->controls.CancelPointerRequest();
    page->Request(GamePage::Paused);
    return {};
}
K::SystemResult PlayOnCapture(K::Res<ClientControls> controls, K::ResMut<GamePageRequest> page) {
    if (controls->controls.Captured()) page->Request(GamePage::Playing);
    return {};
}
K::SystemResult Resume(K::MessageReader<Ui::UiAction> actions, K::ResMut<GamePageRequest> page) {
    for (const Ui::UiAction* action : actions.Read()) {
        if (action->action == "pvp.resume") page->Request(GamePage::Playing);
    }
    return {};
}

// The pause's switch of the performance overlay (pvp.pause_performance_overlay): the settings in force change at once and
// are saved (a write that fails is in the game's log; the switch holds for this run). The settings page's switch
// (pvp.performance_overlay) changes only what is chosen there, until it is applied.
K::SystemResult SwitchPerformanceOverlay(K::MessageReader<Ui::UiAction> actions, K::ResMut<ClientSettings> settings, K::Res<SettingsFile> file,
                                         K::Query<K::Write<Ui::UiBindings>> roots) {
    for (const Ui::UiAction* action : actions.Read()) {
        if (action->action != "pvp.pause_performance_overlay") continue;
        settings->performanceOverlay = !settings.Read().performanceOverlay;
        if (auto saved = SaveSettingsFile(*file, settings.Read()); !saved) {
            Base::Log(Base::LogLevel::Warning, GYO_GAME_ID, "the settings were not saved: " + Base::Describe(saved.error()));
        }
        if (auto bindings = roots.GetMut<Ui::UiBindings>(action->root)) {
            bindings->Set("performance_overlay", PerformanceOverlayLabel(settings.Read().performanceOverlay));
        }
    }
    return {};
}

// A write of the save that failed, in the game's log: what was being written and why it failed.
void LogSaveFailure(const std::string_view what, const SaveFailure& failure) {
    Base::Log(Base::LogLevel::Warning, GYO_GAME_ID, "the save was not written (" + std::string(what) + "): " + SaveText(failure));
}

// ---- A merchant's pages (merchant declaration 4.1; canvases "talk" and "shop"): E at a merchant opens its talk, the
// talk's 取引する its shop, whose 戻る goes back to the talk; さようなら and Esc go back to the game, which takes the pointer
// (as 続ける). The world goes on meanwhile (a single player's too: only the pause holds the Solo World). Neither page goes
// through the Match: opening one, and a merchant's giving, change no decision data (D5 A). The talk writes nothing; the
// shop writes the save's carried list (GiveOffer: all of an offer or none; the stash is never touched).

// The merchants (the game screen's content).
struct MerchantShop final {
    static constexpr bool kInSummary = false;
    std::shared_ptr<const MerchantContent> merchants;
};

// The merchant met (its id, as the scene's merchant names it), the offer picked in its shop and the shop's last result.
struct MerchantVisit final {
    static constexpr bool kInSummary = false;
    std::string merchant;
    std::size_t picked = 0;
    std::string result;
};

// The merchant met (nullptr: its id is no installed merchant's, or no merchants were given).
const Merchant* VisitedMerchant(const MerchantShop& shop, const MerchantVisit& visit) {
    return shop.merchants ? shop.merchants->Find(visit.merchant) : nullptr;
}

// The shop's rows: each offer's words, the picked one marked.
Ui::UiList OfferRows(const Merchant* merchant, const std::size_t picked) {
    Ui::UiList list;
    if (merchant == nullptr) return list;
    for (std::size_t i = 0; i < merchant->offers.size(); ++i) {
        Ui::UiListItem item;
        item.fields["line"] = std::string(i == picked ? "▶ " : "　 ") + merchant->offers[i].name;
        list.items.push_back(std::move(item));
    }
    return list;
}

// Where what was given went: each item, its count (a stack's) and the slots it went to.
std::string GivenText(const PW::GameRules& rules, const present::UiLines& lines, const MerchantOffer& offer, const GiveResult& given) {
    std::string text;
    for (std::size_t i = 0; i < offer.items.size() && i < given.given.size(); ++i) {
        const PW::PickupContent& item = offer.items[i];
        if (!text.empty()) text += "、";
        text += present::ItemLabel(lines, rules.items[item.definition].name.text, 0, item.count);
        text += " →";
        for (std::size_t s = 0; s < given.given[i].slots.size(); ++s) text += (s == 0 ? " " : ", ") + given.given[i].slots[s];
    }
    return text;
}

// The fixture of the kind E was pressed at this frame (the picture's focus), or nullptr.
const ShownFixture* PressedAt(const ClientControls& controls, const FocusCard& card, K::Query<K::Read<ShownFixture>>& fixtures,
                              const FixtureKind kind) {
    if (!controls.interactPressed || !card.target) return nullptr;
    const ShownFixture* found = fixtures.Get<ShownFixture>(*card.target);
    return found != nullptr && found->fixture.kind == kind ? found : nullptr;
}

// Playing: E at a merchant (the picture's focus) opens its talk.
K::SystemResult OpenTalk(K::Res<ClientControls> controls, K::Res<FocusCard> card, K::Query<K::Read<ShownFixture>> fixtures,
                         K::ResMut<MerchantVisit> visit, K::ResMut<GamePageRequest> page) {
    const ShownFixture* found = PressedAt(*controls, *card, fixtures, FixtureKind::Merchant);
    if (found == nullptr) return {};
    visit.Get() = MerchantVisit{found->fixture.merchant, 0, {}};
    page->Request(GamePage::Talk);
    return {};
}

// GamePage.Enter.Talk: who speaks and what it says on meeting; a merchant the data does not have says so.
K::SystemResult EnterTalk(K::Res<OverlayDocument> overlay, K::Res<MerchantShop> shop, K::Res<MerchantVisit> visit, OverlayRoots roots) {
    Ui::UiBindings bindings;
    const Merchant* merchant = VisitedMerchant(*shop, *visit);
    bindings.Set("speaker", merchant != nullptr ? merchant->name : visit->merchant);
    bindings.Set("words", merchant != nullptr ? merchant->greeting.text : "商人「" + visit->merchant + "」の資料がありません");
    PutOverlay(roots, *overlay, "talk", std::move(bindings));
    return {};
}

// Talk: 取引する opens the shop; さようなら and Esc go back to the game.
K::SystemResult TalkActions(K::MessageReader<Ui::UiAction> actions, K::Res<ClientControls> controls, K::ResMut<GamePageRequest> page) {
    if (controls->escapePressed) {
        page->Request(GamePage::Playing);
        return {};
    }
    for (const Ui::UiAction* action : actions.Read()) {
        if (action->action == "pvp.trade") page->Request(GamePage::Shop);
        if (action->action == "pvp.talk_end") page->Request(GamePage::Playing);
    }
    return {};
}

// GamePage.Enter.Shop: the merchant's name, its offers (the first picked) and no result yet.
K::SystemResult EnterShop(K::Res<OverlayDocument> overlay, K::Res<MerchantShop> shop, K::ResMut<MerchantVisit> visit, OverlayRoots roots) {
    visit->picked = 0;
    visit->result.clear();
    const Merchant* merchant = VisitedMerchant(*shop, *visit);
    Ui::UiBindings bindings;
    bindings.Set("title", merchant != nullptr ? merchant->name : visit.Read().merchant);
    bindings.Set("offers", OfferRows(merchant, 0));
    bindings.Set("result", std::string(merchant != nullptr ? "" : "取引できるものはありません"));
    PutOverlay(roots, *overlay, "shop", std::move(bindings));
    return {};
}

// What 受け取る says: where the offer went; the merchant's no_room when it does not fit (nothing written); why the save
// was not read or written.
std::string OfferText(const PW::GameRules& rules, const present::UiLines& lines, const Merchant& merchant, const MerchantOffer& offer,
                      const Base::Result<GiveResult, SaveFailure>& given) {
    if (!given) return SaveText(given.error());
    if (given->refused) return merchant.noRoom.text;
    return GivenText(rules, lines, offer, *given);
}

// Shop: ▲ / ▼ pick an offer; 受け取る gives the picked one to the save (GiveOfferToSave: all of it or none); 戻る goes back
// to the talk; Esc to the game. A game whose stage takes the carried items writes them back when it ends (GameOrigin::
// takesCarried): there a merchant gives nothing and says so (a merchant there is RC-MC2's, through the Match).
K::SystemResult ShopActions(K::MessageReader<Ui::UiAction> actions, K::Res<MerchantShop> shop, K::Res<GameOrigin> origin,
                            K::Res<PW::GameRules> rules, K::Res<InterfaceLines> lines, K::ResMut<MerchantVisit> visit, K::Res<ClientControls> controls,
                            K::ResMut<GamePageRequest> page, K::Query<K::Write<Ui::UiBindings>> roots) {
    if (controls->escapePressed) {
        page->Request(GamePage::Playing);
        return {};
    }
    const Merchant* merchant = VisitedMerchant(*shop, *visit);
    for (const Ui::UiAction* action : actions.Read()) {
        const std::string& id = action->action;
        MerchantVisit& v = visit.Get();
        if (id == "pvp.shop_back") {
            page->Request(GamePage::Talk);
            continue;
        }
        if (merchant == nullptr) continue;
        const std::size_t count = merchant->offers.size();
        if (id == "pvp.offer_prev") {
            v.picked = (v.picked + count - 1) % count;
        } else if (id == "pvp.offer_next") {
            v.picked = (v.picked + 1) % count;
        } else if (id == "pvp.offer" && origin->takesCarried) {
            v.result = "ここでは受け取れません";
        } else if (id == "pvp.offer") {
            const MerchantOffer& offer = merchant->offers[v.picked];
            const auto given = GiveOfferToSave(origin->savePath, *rules, offer);
            if (!given) LogSaveFailure("a merchant's offer", given.error());
            v.result = OfferText(*rules, lines->lines, *merchant, offer, given);
        } else {
            continue;
        }
        if (auto bindings = roots.GetMut<Ui::UiBindings>(kOverlay)) {
            bindings->Set("offers", OfferRows(merchant, v.picked));
            bindings->Set("result", v.result);
        }
    }
    return {};
}

// ---- The stash page (safehouse phase 1 declaration section 4; canvas "stash"): E at a stash chest opens it. Its two
// lists are the save's carried list and its stash (after a move, the save it left); ▲ / ▼ pick in each, 預ける puts the
// picked carried item away, 取り出す takes the picked stashed one out (what fits: client/Stash.hpp); 戻る and Esc go back
// to the game. Like a merchant's pages it goes through no Match and the world goes on; a stage that takes the carried
// items (written back when the game ends) moves nothing.

// The rows each list of the page shows (the canvas's max_items): the picked row and the ones before it.
constexpr std::size_t kStashRows = 5;

// The page's lists as last read, the rows picked in them and the last move's result.
struct StashVisit final {
    static constexpr bool kInSummary = false;
    PlayerSave save;
    std::size_t carried = 0;
    std::size_t stashed = 0;
    std::string result;
};

// An item of a save as a row says it: the name it reads as, with a stack's count or a weapon's rounds.
std::string ItemText(const PW::GameRules& rules, const present::UiLines& lines, const std::string& item, const std::uint32_t rounds,
                     const std::uint32_t count) {
    return present::ItemLabel(lines, present::ItemName(rules.items, item), rounds, count);
}

// A list's rows: at most kStashRows of them, the picked one among them and marked.
Ui::UiList StashRows(const std::vector<std::string>& lines, const std::size_t picked) {
    Ui::UiList list;
    const std::size_t first = picked >= kStashRows ? picked - kStashRows + 1 : 0;
    for (std::size_t i = first; i < lines.size() && i < first + kStashRows; ++i) {
        Ui::UiListItem item;
        item.fields["line"] = std::string(i == picked ? "▶ " : "　 ") + lines[i];
        list.items.push_back(std::move(item));
    }
    return list;
}

// The page's lists made the save's, each pick kept in its list.
void ShowStashOf(PlayerSave save, StashVisit& visit) {
    visit.save = std::move(save);
    const auto keep = [](std::size_t& picked, const std::size_t size) { picked = size == 0 ? 0 : std::min(picked, size - 1); };
    keep(visit.carried, visit.save.carried.size());
    keep(visit.stashed, visit.save.stash.size());
}

// The save read into the page; one that does not read: empty lists, and what it says.
std::string ReadStashVisit(const std::string& path, StashVisit& visit) {
    auto save = ReadSave(path);
    ShowStashOf(save ? std::move(*save) : PlayerSave{}, visit);
    return save ? std::string{} : SaveText(save.error());
}

// The page's bindings: its lists and the result.
void BindStash(Ui::UiBindings& bindings, const StashVisit& visit, const PW::GameRules& rules, const present::UiLines& lines) {
    std::vector<std::string> carried;
    for (const PW::CarriedItem& item : visit.save.carried) {
        carried.push_back(item.slot + ": " + ItemText(rules, lines, item.item, item.rounds, item.count));
    }
    std::vector<std::string> stashed;
    for (const StashedItem& item : visit.save.stash) stashed.push_back(ItemText(rules, lines, item.item, item.rounds, item.count));
    bindings.Set("carried", StashRows(carried, visit.carried));
    bindings.Set("stash", StashRows(stashed, visit.stashed));
    bindings.Set("result", visit.result);
}

// What a refused move of item says.
std::string StashRefusalText(const StashRefusal& refusal, const std::string& item) {
    switch (refusal.code) {
    case StashRefusalCode::NoEntry: return "選んだ物がありません";
    case StashRefusalCode::UnknownItem: return "「" + item + "」はこのゲームの物ではありません";
    case StashRefusalCode::BadState: return "「" + item + "」の状態が合いません（" + refusal.detail + "）";
    case StashRefusalCode::NoSlot: return "空いている枠がありません";
    case StashRefusalCode::NoRoom: return "入る場所がありません";
    }
    return "動かせません";
}

// What a move says: where the item went (a taken-out stack: how much, and how much stayed), or why nothing moved.
std::string StashMoveText(const StashMove& moved, const bool out, const PW::GameRules& rules, const present::UiLines& lines) {
    if (moved.refused) return StashRefusalText(*moved.refused, moved.item.item);
    const std::string item = ItemText(rules, lines, moved.item.item, moved.item.rounds, moved.item.count);
    if (!out) return item + " → 倉庫";
    std::string text = item + " →";
    for (std::size_t s = 0; s < moved.slots.size(); ++s) text += (s == 0 ? " " : ", ") + moved.slots[s];
    if (moved.left != 0) text += "（倉庫に " + std::to_string(moved.left) + " 残り）";
    return text;
}

// Playing: E at a stash chest (the picture's focus) opens the stash page.
K::SystemResult OpenStash(K::Res<ClientControls> controls, K::Res<FocusCard> card, K::Query<K::Read<ShownFixture>> fixtures,
                          K::ResMut<GamePageRequest> page) {
    if (PressedAt(*controls, *card, fixtures, FixtureKind::Stash) != nullptr) page->Request(GamePage::Stash);
    return {};
}

// GamePage.Enter.Stash: the save's lists, their first rows picked, no result yet.
K::SystemResult EnterStash(K::Res<OverlayDocument> overlay, K::Res<GameOrigin> origin, K::Res<PW::GameRules> rules, K::Res<InterfaceLines> lines,
                           K::ResMut<StashVisit> visit, OverlayRoots roots) {
    visit.Get() = StashVisit{};
    visit->result = ReadStashVisit(origin->savePath, visit.Get());
    Ui::UiBindings bindings;
    BindStash(bindings, visit.Read(), *rules, lines->lines);
    PutOverlay(roots, *overlay, "stash", std::move(bindings));
    return {};
}

// Stash: ▲ / ▼ pick in a list; 預ける and 取り出す move the picked item (each move one read and, when it moved, one
// write) and the lists become the save the move left; 戻る and Esc go back to the game.
K::SystemResult StashActions(K::MessageReader<Ui::UiAction> actions, K::Res<GameOrigin> origin, K::Res<PW::GameRules> rules,
                             K::Res<InterfaceLines> lines, K::ResMut<StashVisit> visit, K::Res<ClientControls> controls,
                             K::ResMut<GamePageRequest> page, K::Query<K::Write<Ui::UiBindings>> roots) {
    if (controls->escapePressed) {
        page->Request(GamePage::Playing);
        return {};
    }
    for (const Ui::UiAction* action : actions.Read()) {
        const std::string& id = action->action;
        StashVisit& v = visit.Get();
        // One row on (forward) or back, around the list's end.
        const auto step = [](std::size_t& picked, const std::size_t size, const bool forward) {
            if (size != 0) picked = forward ? (picked + 1) % size : (picked + size - 1) % size;
        };
        if (id == "pvp.stash_back") {
            page->Request(GamePage::Playing);
            continue;
        }
        if (id == "pvp.carried_prev" || id == "pvp.carried_next") {
            step(v.carried, v.save.carried.size(), id == "pvp.carried_next");
        } else if (id == "pvp.stashed_prev" || id == "pvp.stashed_next") {
            step(v.stashed, v.save.stash.size(), id == "pvp.stashed_next");
        } else if ((id == "pvp.put_away" || id == "pvp.take_out") && origin->takesCarried) {
            v.result = "ここでは使えません";
        } else if (id == "pvp.put_away" || id == "pvp.take_out") {
            const bool out = id == "pvp.take_out";
            const auto moved = out ? TakeOutOfSave(origin->savePath, *rules, v.stashed) : PutAwayInSave(origin->savePath, v.carried);
            if (moved) {
                v.result = StashMoveText(*moved, out, *rules, lines->lines);
                ShowStashOf(moved->save, v);
            } else {
                // Not read or not written: the lists as the file is now, the result why.
                LogSaveFailure("a stash move", moved.error());
                ReadStashVisit(origin->savePath, v);
                v.result = SaveText(moved.error());
            }
        } else {
            continue;
        }
        if (auto bindings = roots.GetMut<Ui::UiBindings>(kOverlay)) BindStash(bindings.Get(), v, *rules, lines->lines);
    }
    return {};
}

// A status with a note after it (an empty status: the note alone).
std::string WithNote(std::string status, const std::string& note) {
    if (note.empty()) return status;
    return status.empty() ? note : status + "　" + note;
}

// Single player: once the Solo World's player is made from the list it entered with, the entries the entry refused move
// from the save's carried list to its stash, in one write (none refused: no write). A write that fails is logged and
// not tried again here: the settlement does it in its own write (Evacuate), and a game left otherwise says it on the
// next screen (SoloEntry::problem).
K::SystemResult StashRefusedEntries(K::Res<GameOrigin> origin, K::Res<ClientView> sim, K::ResMut<SoloEntry> entry) {
    if (origin->screen != Screen::SoloGame || entry.Read().seen || sim->ownPlayer == 0) return {};
    entry->seen = true;
    if (sim->refused.empty()) {
        entry->stashed = true;
        return {};
    }
    const std::vector<PW::CarriedItem>& entered = entry.Read().entered;
    const auto stashed = RewriteSave(origin->savePath, [&](PlayerSave& save) { StashRefused(save, entered, sim->refused); });
    entry->stashed = stashed.has_value();
    if (!stashed) {
        LogSaveFailure("the refused entries to the stash", stashed.error());
        entry->problem = "拒否された持ち物を倉庫に移せません: " + SaveText(stashed.error());
    }
    return {};
}

// ---- Multiplayer's save (save-loadout declaration 6.3, 6.5, 6.7, 17.3) and its leaving (disconnect-keep-seat
// declaration 4.7, 4.11)

// The hand-in of a multiplayer game, as the Frame World follows it: whether the first send was asked (the save's entry
// written before it), when the first and the last were asked (RealTime), how many were asked (the Sim World sends one
// for each), whether this connection's receipt came (no more sends), and whether the game was settled or its deaths
// written (once).
struct HandInState final {
    static constexpr bool kInSummary = false;
    bool sent = false;
    WT::Nanoseconds firstSent = 0;
    WT::Nanoseconds lastSent = 0;
    std::uint64_t sends = 0;
    bool answered = false;
    bool settled = false;
    bool deathsWritten = false;
};

// Multiplayer: the own player's deaths in this game (world::CountDeath on its copy, as a Local World counts its
// player's).
struct MultiDeaths final {
    static constexpr bool kInSummary = false;
    std::uint64_t count = 0;
    std::uint64_t respawnSeen = 0;
};

WT::Nanoseconds SecondsOf(const double seconds) { return static_cast<WT::Nanoseconds>(seconds * 1e9); }

// Leaves the multiplayer game for the lobby with why (the Sim World of the lobby has no target: the connection
// closes). The save's entry is not cleared here: a game left this way may still hold the player (the next start's
// ResumeMatch takes it up).
void LeaveGame(ScreenRequest& request, std::string why) { request.next = ScreenChange{.screen = Screen::Lobby, .status = std::move(why)}; }

// Whether the game is an attempt of a ResumeMatch not answered yet (its connection has had no receipt): what ends its
// connection is judged by the flow (JudgeAttemptEnd), and the flow's give-up holds.
bool Attempting(const GameOrigin& origin, const HandInState& state) { return origin.resume.has_value() && !state.answered; }

// Whether this game's entry is in the save (written before its first hand-in, or the entry an attempt joins again).
bool EntryInSave(const GameOrigin& origin, const HandInState& state) { return state.sent || origin.resume.has_value(); }

// The ResumeMatch this game is in, elapsed later (an attempt not answered: its flow goes on; else one begins with the
// game's connection).
ResumeState ResumeOf(const GameOrigin& origin, const HandInState& state, const WT::Nanoseconds elapsed) {
    if (Attempting(origin, state)) {
        ResumeState resume = *origin.resume;
        resume.spent += elapsed;
        return resume;
    }
    return ResumeState{.connect = origin.connect};
}

// The game goes to ResumeMatch (disconnect-keep-seat declaration 4.7, entrance 1): the connection timed out, or no
// receipt came within the give-up. Its entry and deaths go along (not written: the flow writes them when the game is
// over, or the game joined again goes on counting).
ScreenChange ResumeChange(const GameOrigin& origin, const HandInState& state, const EntryCarried& entry, const MultiDeaths& deaths,
                          const WT::Nanoseconds elapsed, std::string why) {
    return ScreenChange{.screen = Screen::ResumeMatch, .status = std::move(why), .room = origin.room, .entry = entry,
                        .deaths = deaths.count, .deathSeen = deaths.respawnSeen, .resume = ResumeOf(origin, state, elapsed)};
}

// The attempt's game is over for this Client: EndResume (the entry cleared, the leaving counted, with the deaths; noted
// as written).
void EndAttempt(const GameOrigin& origin, const EntryCarried& entry, const MultiDeaths& deaths, HandInState& state, ScreenRequest& request,
                std::string why) {
    state.deathsWritten = true;
    request.next = EndResume(origin.savePath, entry.request, deaths.count, origin.resume->atStart, origin.afterStart, std::move(why));
}

// The single player's game ends (`what`: how, in the player's words). On a stage that takes the carried items, it is
// settled into the save in one write (save-loadout declaration 6.2, 6.7): one more game and the deaths the Solo World
// counted, the carried list what the player has now, and the refused entries stashed when that was not written yet. On
// a stage that takes nothing, nothing is written. What the player is told: what was written (or why not).
std::string EndSoloGame(const GameOrigin& origin, const SoloEntry& entry, const ClientView& sim, const std::string& what) {
    // A game that took nothing from the save writes nothing into it.
    if (!origin.takesCarried) return what + "（死亡 " + std::to_string(sim.deaths) + " 回）。記録しません";
    const auto settled = RewriteSave(origin.savePath, [&](PlayerSave& save) {
        if (!entry.stashed) StashRefused(save, entry.entered, sim.refused);
        SettleSoloGame(save, sim.carried, sim.deaths);
    });
    return settled ? what + "（死亡 " + std::to_string(sim.deaths) + " 回）。記録しました" : what + "。記録できません: " + SaveText(settled.error());
}

// pvp.evacuate: the game ends here. Single player: EndSoloGame, back to the menu. Multiplayer,
// once seated at the Match (the game's entry in the save; on a stage that takes nothing, once connected): the menu's
// leave, confirmed on the Leaving page (LeaveByMenu); before, back to the lobby at once (the Sim World of the lobby has
// no target: the connection closes; WriteDeathsOnLeave writes the game's deaths).
K::SystemResult Evacuate(K::MessageReader<Ui::UiAction> actions, K::Res<GameOrigin> origin, K::Res<ClientView> sim, K::Res<SoloEntry> entry,
                         K::Res<HandInState> handIn, K::Res<LeaveState> leave, K::ResMut<GatewayClient> gateway, K::ResMut<ScreenRequest> request,
                         K::ResMut<GamePageRequest> page) {
    for (const Ui::UiAction* action : actions.Read()) {
        if (request.Read().next) continue;
        // pvp.abort (the loading screen's 中止): no game was played. Single player: back to its room, nothing settled;
        // multiplayer: as an evacuation.
        if (action->action == "pvp.abort" && origin->screen == Screen::SoloGame) {
            request->next = ScreenChange{.screen = Screen::SoloRoom, .status = WithNote("中止しました", entry->problem), .expedition = origin->expedition};
            continue;
        }
        if (action->action != "pvp.evacuate" && action->action != "pvp.abort") continue;
        if (origin->screen == Screen::MultiGame) {
            if (leave->started) continue;
            // Seated at the Match: its entry in the save, or (a stage that takes nothing seats without a hand-in) connected.
            if (EntryInSave(*origin, *handIn) || (!origin->takesCarried && sim->connected)) {
                page->Request(GamePage::Leaving);
                continue;
            }
            // The player leaves the room too (it gives no connect any more: a later game is a new room). The call
            // goes on in the lobby, which the GatewayClient is carried to.
            if (origin->room != 0) gateway->Ask("leave", LeaveRequest(origin->room, RandomHex(16)));
            request->next = ScreenChange{.screen = Screen::Lobby, .status = "撤退しました"};
            continue;
        }
        request->next = ScreenChange{.screen = Screen::Menu, .status = EndSoloGame(*origin, *entry, *sim, "撤退しました")};
    }
    return {};
}

// The single player has set off (at a deploy gate; safehouse-phase1 declaration S1-J6, cutscene product-deploy-shot J6,
// revision 3) and is ready to go on (run on DepartureReady: the room's document loaded and its cutscene over -- played,
// skipped or none): the game ends (EndSoloGame) and the player is back in the room it came from. The first phase plays
// one leg: the next leg is the second phase's (E2).
K::SystemResult EndSoloLeg(K::Res<GameOrigin> origin, K::Res<ClientView> sim, K::Res<SoloEntry> entry, K::ResMut<ScreenRequest> request) {
    if (origin->screen != Screen::SoloGame || request.Read().next) return {};
    request->next = ScreenChange{.screen = Screen::SoloRoom, .status = EndSoloGame(*origin, *entry, *sim, "出発しました"), .expedition = origin->expedition};
    return {};
}

// The Leaving page (the game's leave confirmed: "この対戦を離れます。持ち物は全部失います") and the leave that follows
// (disconnect-keep-seat declaration 4.11): pvp.leave_cancel goes back (to the pause, or the loading screen); pvp.leave
// first writes the save on a stage that takes the carried items (on one that takes nothing, nothing) -- the entry cleared and the leaving counted, with the game's deaths (AbandonEntry: a crash from
// here on does not join the game again); a write that fails is said and the player stays, nothing sent -- then asks the
// Sim World for a LeaveMatch, again every reconnect.leave_resend_seconds, until the Match's LeftMatch or
// reconnect.leave_wait_seconds from the first: then the game is left (the lobby with a room, which is left too; the menu
// without), the connection closing as the screen changes (its Sim World connects to nothing: net sends its last datagrams
// at once). No other way out (the window's close, a kill) is held: they leave the entry as it is.
K::SystemResult LeaveByMenu(K::MessageReader<Ui::UiAction> actions, K::Res<GameOrigin> origin, K::Res<ClientView> sim, K::Res<EntryCarried> entry,
                            K::Res<MultiDeaths> deaths, K::Res<WT::RealTime> real, K::Res<GameReadiness> readiness, K::ResMut<HandInState> handIn,
                            K::ResMut<LeaveState> leave, K::ResMut<GatewayClient> gateway, K::ResMut<ScreenRequest> request,
                            K::ResMut<GamePageRequest> page, K::Query<K::Write<Ui::UiBindings>> roots) {
    if (origin->screen != Screen::MultiGame || request.Read().next) return {};
    const WT::Nanoseconds now = real->elapsed;
    if (!leave.Read().started) {
        for (const Ui::UiAction* action : actions.Read()) {
            if (action->action == "pvp.leave_cancel") page->Request(readiness->ready && sim->started ? GamePage::Paused : GamePage::Loading);
            if (action->action != "pvp.leave" || leave.Read().started) continue;
            // A stage that takes nothing writes nothing: the leave is only asked.
            if (origin->takesCarried) {
                const auto abandoned = RewriteSave(origin->savePath, [&](PlayerSave& save) { AbandonEntry(save, entry->request, deaths->count); });
                if (!abandoned) {
                    leave->problem = "離れられません: " + SaveText(abandoned.error());
                    if (auto bindings = roots.GetMut<Ui::UiBindings>(kOverlay)) bindings->Set("leave_status", leave.Read().problem);
                    continue;
                }
            }
            handIn->deathsWritten = true;
            LeaveState& begun = leave.Get();
            begun.started = true;
            begun.firstSent = now;
            begun.lastSent = now;
            begun.sends = 1;
        }
        return {};
    }
    const LeaveState& asked = leave.Read();
    if (sim->left || now - asked.firstSent >= SecondsOf(origin->reconnect.leaveWait)) {
        if (origin->room != 0) gateway->Ask("leave", LeaveRequest(origin->room, RandomHex(16)));
        request->next = ScreenChange{.screen = origin->room != 0 ? Screen::Lobby : Screen::Menu, .status = "この対戦を離れました"};
        return {};
    }
    if (now - asked.lastSent >= SecondsOf(origin->reconnect.leaveResend)) {
        leave->lastSent = now;
        ++leave->sends;
    }
    return {};
}

// Frame World, multiplayer: the own player's deaths (CountDeath on the copy the picture gives).
K::SystemResult CountOwnDeaths(K::Query<K::Read<PW::Owner>, K::Read<PW::PlayerCombat>> players, K::Res<PW::LocalUser> user,
                               K::Res<GameOrigin> origin, K::ResMut<MultiDeaths> deaths) {
    if (origin->screen != Screen::MultiGame) return {};
    players.ForEach([&](K::EntityId, const PW::Owner& owner, const PW::PlayerCombat& combat) {
        if (owner.userId != user->userId) return;
        std::uint64_t seen = deaths.Read().respawnSeen;
        if (PW::CountDeath(combat, seen)) {
            deaths->respawnSeen = seen;
            ++deaths->count;
        }
    });
    return {};
}

// Frame World, multiplayer: once connected and the content check passed (the Sim World's FollowMatchContent found
// nothing different, the walls too), the save's entry is written (save-loadout declaration 17.3; an entry of this
// request already there -- the same Match's game built again, or the entry an attempt joins again -- is kept, and the
// Match must be the one it names: another is another game, over for an attempt), then the hand-in is asked of the Sim
// World: nothing of the save is handed in before the check (a Match of other content gets nothing). Without this
// connection's receipt it is asked again every hand_in.resend_seconds, the same request and list; none within
// hand_in.give_up_seconds of the first: ResumeMatch (the entry stays: a failure of the network, not the player's
// leaving). Nothing more is sent once the player leaves.
K::SystemResult HandIn(K::Res<GameOrigin> origin, K::Res<ClientView> sim, K::ResMut<EntryCarried> entry, K::Res<WT::RealTime> real,
                       K::Res<MultiDeaths> deaths, K::Res<LeaveState> leave, K::ResMut<HandInState> state, K::ResMut<ScreenRequest> request) {
    if (origin->screen != Screen::MultiGame || !origin->takesCarried || request.Read().next || state.Read().settled || state.Read().answered ||
        leave->started) {
        return {};
    }
    const WT::Nanoseconds now = real->elapsed;
    if (!state.Read().sent) {
        if (!sim->connected || !sim->mismatch.same) return {};
        auto save = ReadSave(origin->savePath);
        if (!save) {
            LeaveGame(request.Get(), "対戦に入れません: " + SaveText(save.error()));
            return {};
        }
        if (save->entry && save->entry->request == entry.Read().request) {
            const bool sameMatch = save->entry->match == sim->matchId;
            if (!sameMatch && origin->resume) {
                EndAttempt(*origin, entry.Read(), *deaths, state.Get(), request.Get(), "別の対戦になっていました（記録の対戦は終わっています）");
                return {};
            }
            if (!sameMatch) {
                LeaveGame(request.Get(), "別の対戦です（記録の対戦と違います）");
                return {};
            }
        } else if (origin->resume) {
            // The entry an attempt joins again is gone from the save (another Client of this directory ended it).
            request->next = AfterResume(origin->resume->atStart, origin->afterStart, "対戦は終わっています");
            return {};
        } else {
            // A new entry: what is handed in is what the save carries now.
            entry->items = save->carried;
            SaveEntry written{entry.Read().request, sim->matchId, origin->user, EntryAddress{}, origin->holdSeconds, false};
            if (origin->room != 0) {
                written.where = EntryRoom{origin->room, origin->gateway};
            } else if (origin->connect) {
                if (const auto* address = std::get_if<GYO::Engine::OS::SocketAddress>(&origin->connect->server)) {
                    written.where = EntryAddress{address->ToString()};
                }
            }
            const auto changed = RewriteSave(origin->savePath, [&written](PlayerSave& now) { now.entry = written; });
            if (!changed) {
                LeaveGame(request.Get(), "対戦に入れません: " + SaveText(changed.error()));
                return {};
            }
        }
        HandInState& asked = state.Get();
        asked.sent = true;
        asked.firstSent = now;
        asked.lastSent = now;
        asked.sends = 1;
        return {};
    }
    const HandInState& asked = state.Read();
    if (now - asked.firstSent >= SecondsOf(origin->handIn.giveUp)) {
        request->next = ResumeChange(*origin, asked, entry.Read(), *deaths, now, "Match から受け取りの返事がありません");
        return {};
    }
    if (now - asked.lastSent >= SecondsOf(origin->handIn.resend)) {
        state->lastSent = now;
        ++state->sends;
    }
    return {};
}

// Frame World, multiplayer: a receipt of this game's request ends the sends. The first one this game has is taken
// into the save in one write (TakeReceipt: the carried list emptied, the refused entries to the stash, one more game,
// the entry received); a later one changes nothing (nor one after the player left: the entry is cleared, what the save
// carries stays). A write that fails leaves the game, the entry kept (the Match keeps the player; the next start joins
// again and takes the receipt then).
K::SystemResult WriteReceipt(K::Res<GameOrigin> origin, K::Res<ClientView> sim, K::Res<LeaveState> leave, K::ResMut<EntryCarried> entry,
                            K::ResMut<HandInState> state, K::ResMut<ScreenRequest> request) {
    if (origin->screen != Screen::MultiGame || request.Read().next || leave->started || !sim->receipt ||
        sim->receipt->request != entry.Read().request) {
        return {};
    }
    if (!state.Read().answered) state->answered = true;
    if (entry.Read().receipt) return {};
    const EntryCarried& entered = entry.Read();
    const auto written = RewriteSave(origin->savePath, [&](PlayerSave& save) { TakeReceipt(save, entered.request, entered.items, sim->receipt->refused); });
    if (!written) {
        LeaveGame(request.Get(), "記録を書けません: " + SaveText(written.error()));
        return {};
    }
    entry->receipt = true;
    return {};
}

// Frame World, multiplayer: the Match settled the game (CarriedOut). On a stage that takes the carried items, for this
// game's request: one write (SettleMultiGame: the receipt's step first when it was not taken; what the player carried
// out; the game's deaths; the entry cleared), then back to the lobby; on one that takes nothing, back to the lobby.
K::SystemResult WriteOutcome(K::Res<GameOrigin> origin, K::Res<ClientView> sim, K::Res<EntryCarried> entry, K::Res<MultiDeaths> deaths,
                            K::Res<LeaveState> leave, K::ResMut<HandInState> state, K::ResMut<ScreenRequest> request) {
    if (origin->screen != Screen::MultiGame || request.Read().next || leave->started || state.Read().settled || !sim->outcome) return {};
    // On a stage that takes nothing the Match settles the player with no request: the game is over, nothing written.
    if (!origin->takesCarried) {
        LeaveGame(request.Get(), "対戦が終わりました。記録しません");
        return {};
    }
    if (sim->outcome->request != entry->request) return {};
    const PW::CarriedOut& out = *sim->outcome;
    const auto written = RewriteSave(origin->savePath, [&](PlayerSave& save) {
        SettleMultiGame(save, entry->receipt, entry->items, out.refused, out.items, deaths->count);
    });
    HandInState& now = state.Get();
    now.settled = true;
    now.deathsWritten = written.has_value();
    LeaveGame(request.Get(), written ? std::string("対戦が終わりました。記録しました") : "対戦が終わりました。記録できません: " + SaveText(written.error()));
    return {};
}

// Frame World, multiplayer: an attempt of a ResumeMatch not answered by the flow's give-up (the entry's hold_seconds from
// the flow's start; an entry without them gives up at no time): the game is over for this Client (EndResume).
K::SystemResult GiveUpAttempt(K::Res<GameOrigin> origin, K::Res<EntryCarried> entry, K::Res<MultiDeaths> deaths, K::Res<WT::RealTime> real,
                              K::ResMut<HandInState> state, K::ResMut<ScreenRequest> request) {
    if (request.Read().next || !Attempting(*origin, state.Read())) return {};
    const std::optional<double>& hold = origin->resume->entry.holdSeconds;
    if (!hold || origin->resume->spent + real->elapsed < SecondsOf(*hold)) return {};
    EndAttempt(*origin, *entry, *deaths, state.Get(), request.Get(), "待ち時間を過ぎたため、対戦に戻れませんでした");
    return {};
}

// Frame World, multiplayer, Main/Last: a game left otherwise than by its settlement or a leave that wrote them (the
// connection's end, a failure) writes its deaths into the record (one write, the rest as it is). A game built again
// for the same Match is not left, nor one that goes to ResumeMatch (its deaths go along). A write that fails is logged
// and said after the next screen's status; it is not tried again.
K::SystemResult WriteDeathsOnLeave(K::Res<GameOrigin> origin, K::ResMut<ScreenRequest> request, K::Res<MultiDeaths> deaths,
                                   K::ResMut<HandInState> state) {
    const std::optional<ScreenChange>& next = request.Read().next;
    if (origin->screen != Screen::MultiGame || !origin->takesCarried || !next || next->screen == Screen::MultiGame ||
        next->screen == Screen::ResumeMatch) {
        return {};
    }
    if (state.Read().settled || state.Read().deathsWritten || deaths->count == 0) return {};
    state->deathsWritten = true;
    const std::uint64_t count = deaths->count;
    const auto written = RewriteSave(origin->savePath, [count](PlayerSave& save) { save.record.deaths += count; });
    if (!written) {
        LogSaveFailure("the game's deaths", written.error());
        ScreenChange& change = *request->next;
        change.status = WithNote(std::move(change.status), "死亡数を記録できません: " + SaveText(written.error()));
    }
    return {};
}

// Whether the game content has the arena, team rule and stage (all by id).
bool Installs(const PW::GameContent& game, const std::string& arena, const std::string& teamRules, const std::string& stage) {
    return game.FindArena(arena) && game.FindTeamRules(teamRules) && game.FindStage(stage);
}

// The multiplayer game again, on the same connection and room, on another arena, team rule and stage: with its entry
// (save-loadout declaration 6.3 point 1: the same request and list), its deaths and the ResumeMatch it is an attempt of.
ScreenChange GameAgainOn(const GameOrigin& from, const std::string& arena, const std::string& teamRules, const std::string& stage,
                         std::optional<EntryCarried> entry, const MultiDeaths& deaths, const HandInState& handIn, const WT::Nanoseconds elapsed) {
    ScreenChange change{.screen = Screen::MultiGame, .connect = from.connect, .room = from.room, .arena = arena, .teamRules = teamRules,
                        .expedition = from.expedition, .stage = stage, .entry = std::move(entry)};
    change.deaths = deaths.count;
    change.deathSeen = deaths.respawnSeen;
    if (Attempting(from, handIn)) change.resume = ResumeOf(from, handIn, elapsed);
    return change;
}

// Frame World: a map did not load (this World's picture or the Sim World's walls), the Match's content differs, the
// Match moved on to its next leg, or the connection ended (the Sim World's picture says so): back to where the game came from with the reason, noted for the
// program (FrameNotes). The Match plays another arena or team rule this Client has (a Match reached by its address): the
// game again on them, as a World plays one arena and one team rule (big-map declaration 15.3; map-is-map declaration
// 2.3). The same arena and team rule with other content (walls, rules) cannot be played: back with the reason. The game
// built again keeps its entry (save-loadout declaration 6.3 point 1: the same request and list, nothing handed in yet),
// its deaths and the ResumeMatch it is an attempt of.
// Multiplayer (disconnect-keep-seat declaration 4.7): a connection that timed out once the entry is in the save goes to
// ResumeMatch (entrance 1; a Match that closed or refused it does not: back to the lobby, the entry kept). An attempt of a
// ResumeMatch not answered yet: other content is over (EndResume); a connection's end is judged (JudgeAttemptEnd: over, or
// ResumeMatch again); a map that did not load, ResumeMatch again.
K::SystemResult LeaveOnEnd(K::Res<ClientView> sim, K::Res<PW::MapLoad> map, K::Res<GameOrigin> origin, K::Res<EntryCarried> entry,
                           K::Res<SoloEntry> solo, K::Res<MultiDeaths> deaths, K::Res<WT::RealTime> real, K::ResMut<HandInState> handIn,
                           K::ResMut<FrameNotes> notes, K::ResMut<ScreenRequest> request) {
    if (request.Read().next) return {};
    const GameOrigin& from = *origin;
    const bool attempt = Attempting(from, handIn.Read());
    const std::string& mapFailure = !map->failure.empty() ? map->failure : sim->mapLoad.failure;
    std::string reason;
    if (!mapFailure.empty()) {
        notes->map = mapFailure;
        reason = "地図を読み込めません: " + mapFailure;
        if (attempt) {
            request->next = ResumeChange(from, handIn.Read(), *entry, *deaths, real->elapsed, std::move(reason));
            return {};
        }
    } else if (sim->movedTo && from.screen == Screen::MultiGame && from.connect && from.game) {
        // The Match moved on to its next leg (safehouse-phase2 declaration E2-e): the game again on it (nothing handed
        // in on a leg that takes nothing: a leg that takes the carried items hands them in then).
        const ClientView::MatchLeg& leg = *sim->movedTo;
        if (Installs(*from.game, leg.arena, leg.teamRules, leg.stage)) {
            request->next = GameAgainOn(from, leg.arena, leg.teamRules, leg.stage, *entry, *deaths, handIn.Read(), real->elapsed);
            return {};
        }
        notes->mismatch = "the Match moved on to a leg this Client does not have: " + leg.arena + ", " + leg.teamRules + ", " + leg.stage;
        reason = "次の地図がこの Client にありません: " + leg.arena + "（" + leg.stage + "）";
        if (attempt) {
            EndAttempt(from, *entry, *deaths, handIn.Get(), request.Get(), std::move(reason));
            return {};
        }
    } else if (const PW::ContentMismatch& mismatch = sim->mismatch; mismatch.kind != PW::MismatchKind::None) {
        // Another team rule, stage or arena (not the same one with other content): played again on the Match's when
        // this Client has them all.
        const bool another = mismatch.kind == PW::MismatchKind::TeamRules || mismatch.kind == PW::MismatchKind::Stage ||
                             mismatch.kind == PW::MismatchKind::Arena;
        if (from.screen == Screen::MultiGame && from.connect && another && from.game &&
            Installs(*from.game, mismatch.matchArena, mismatch.matchTeamRules, mismatch.matchStage)) {
            request->next = GameAgainOn(from, mismatch.matchArena, mismatch.matchTeamRules, mismatch.matchStage, *entry, *deaths, handIn.Read(),
                                        real->elapsed);
            return {};
        }
        notes->mismatch = mismatch.reason;
        reason = MismatchText(mismatch);
        if (attempt) {
            EndAttempt(from, *entry, *deaths, handIn.Get(), request.Get(), std::move(reason));
            return {};
        }
    } else if (sim->ended) {
        notes->endReason = sim->endReason;
        reason = sim->endReason;
        if (attempt && sim->endCause) {
            if (JudgeAttemptEnd(*sim->endCause, sim->endDetail) == ResumeVerdict::Ended) {
                EndAttempt(from, *entry, *deaths, handIn.Get(), request.Get(), std::move(reason));
            } else {
                request->next = ResumeChange(from, handIn.Read(), *entry, *deaths, real->elapsed, std::move(reason));
            }
            return {};
        }
        if (from.screen == Screen::MultiGame && EntryInSave(from, handIn.Read()) && sim->endCause == N::DisconnectReason::Timeout) {
            request->next = ResumeChange(from, handIn.Read(), *entry, *deaths, real->elapsed, std::move(reason));
            return {};
        }
    } else {
        return {};
    }
    if (from.screen == Screen::SoloGame) {
        request->next = ScreenChange{.screen = Screen::SoloRoom, .status = WithNote(std::move(reason), solo->problem), .expedition = from.expedition};
        return {};
    }
    // The room is not left: the player is still its member, and may come back to the Match (the room gives a new
    // connect while the Match is on; the disconnect rules keep the place).
    request->next = ScreenChange{.screen = Screen::Lobby, .status = std::move(reason)};
    return {};
}

// The client World's Systems that others order against.
struct ShowHudSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.ShowHud";
};
struct PoseCharactersSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.PoseCharacters";
};
struct RequestAssetsSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.RequestAssets";
};
struct PlaceCameraSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.PlaceCamera";
};
struct PoseViewmodelSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.PoseViewmodel";
};
struct GatherOccludersSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.GatherOccluders";
};
struct AddCharactersSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.AddCharacters";
};
struct AimNamesSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.AimNames";
};
struct ShowArenaSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.ShowArena";
};
struct TrackReadinessSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.TrackReadiness";
};
struct RevealUnderCoverSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.RevealUnderCover";
};
struct StashRefusedEntriesSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.StashRefusedEntries";
};
struct EvacuateSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.Evacuate";
};
struct CountOwnDeathsSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.CountOwnDeaths";
};
struct WriteReceiptSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.WriteReceipt";
};
struct HandInSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.HandIn";
};

// ---- The Sim World's exchange: in takes the controls, out puts the picture.
void TakeControls(ClientExchange& exchange, K::World& world) {
    SimControls& state = *world.ResourceMut<SimControls>();
    const auto* real = world.Resource<WT::RealTime>();
    const WT::Nanoseconds now = real != nullptr ? real->elapsed : 0;
    if (const auto controls = exchange.TakeControls()) {
        if (state.lastArrival) {
            const WT::Nanoseconds interval = now - *state.lastArrival;
            if (interval <= StaleLimit(state)) {
                state.recent.push_back(interval);
                if (state.recent.size() > kRecentIntervals) state.recent.erase(state.recent.begin());
            }
        }
        state.lastArrival = now;
        ClientExchange::Merge(state.pending, controls->step);
        state.viewTick = controls->viewTick;
    }
    state.stale = !state.lastArrival || now - *state.lastArrival > StaleLimit(state);
}

// T's value in the World, or null (also when the World does not register T: a Solo World has no net).
template <class T>
const T* Find(const K::World& world) {
    return world.Types().ResourceIdOf<T>() ? world.Resource<T>() : nullptr;
}

// The weapon a player holds as the picture needs it (HeldView): its final values, and what this World has of it
// (another player's magazine and stacks are private: not here, so not known).
std::optional<HeldView> HeldViewOf(K::World& world, const K::EntityId player) {
    const std::optional<PW::Wielded> wielded = PW::WieldedOf(world, player);
    if (!wielded) return std::nullopt;
    const sim::WeaponRules& weapon = wielded->rules;
    HeldView held;
    held.weapon = wielded->weapon;
    if (wielded->item != 0) held.item = world.Resource<PW::GameRules>()->items[world.Get<PW::Item>(wielded->item)->definition].id;
    if (const PW::WeaponTiming* timing = world.Get<PW::WeaponTiming>(wielded->state)) held.reloadEndTick = timing->reloadEndTick;
    if (const PW::ActiveItem* active = world.Get<PW::ActiveItem>(player)) held.change = PW::HeldChangeOf(*active, weapon);
    if (!weapon.magazine) return held;
    held.magazine = HeldView::MagazineView{weapon.magazine->capacity, weapon.magazine->reloadSeconds};
    if (const PW::Magazine* rounds = world.Get<PW::Magazine>(wielded->state)) {
        held.rounds = rounds->rounds;
        held.carried = PW::CarriedRounds(world, player, weapon.magazine->caliber);
    }
    return held;
}

WorldSnapshot SnapshotOf(K::World& world) {
    WorldSnapshot snapshot;
    for (const K::EntityId id : world.Keys<PW::Owner>()) {
        PlayerSnapshot player;
        player.id = id;
        player.owner = *world.Get<PW::Owner>(id);
        const auto copy = [&world, id](auto& into) {
            using T = typename std::remove_reference_t<decltype(into)>::value_type;
            if (const T* value = world.Get<T>(id)) into = *value;
        };
        copy(player.body);
        copy(player.combat);
        player.held = HeldViewOf(world, id);
        copy(player.hits);
        copy(player.shot);
        copy(player.pickup);
        // A World without the net (Solo) has no names.
        if (world.Types().ComponentIdOf<PW::PlayerName>()) copy(player.name);
        snapshot.players.push_back(std::move(player));
    }
    snapshot.doors = DoorsOf(world);
    snapshot.targets = TargetsOf(world);
    snapshot.ground = GroundItemsOf(world);
    snapshot.fixtures = FixturesOf(world);
    if (world.Types().ComponentIdOf<PW::Corpse>()) {
        for (const K::EntityId id : world.Keys<PW::Corpse>()) snapshot.corpses.push_back(CorpseSnapshot{id, *world.Get<PW::Corpse>(id)});
        std::sort(snapshot.corpses.begin(), snapshot.corpses.end(), [](const CorpseSnapshot& a, const CorpseSnapshot& b) { return a.id < b.id; });
    }
    snapshot.focus = FocusOf(world);
    if (const auto* rules = world.Resource<PW::GameRules>()) {
        snapshot.arenaId = rules->arena.id;
        snapshot.wallsDigest = rules->wallsDigest;
    }
    if (const auto* collider = world.Get<GYO::Engine::Physics3d::Collider>(PW::kArenaEntity)) {
        if (const auto* boxes = std::get_if<GYO::Engine::Physics3d::BoxSet>(&collider->shape)) snapshot.walls = *boxes;
    }
    ClientView& view = snapshot.view;
    if (const auto* tick = world.Resource<WT::Tick>()) view.tick = tick->value;
    if (const auto* fixed = world.Resource<WT::FixedTime>()) view.stepNanoseconds = static_cast<std::uint64_t>(fixed->accumulator.Step());
    if (const auto* replica = Find<N::NetReplicaState>(world)) {
        if (replica->latestConfirmed) view.latestConfirmed = *replica->latestConfirmed;
    }
    // Connected: the own Peer is there; a World without net (Solo) has nothing to connect to and is always there.
    const auto* link = Find<N::NetWorldLink>(world);
    view.connected = link == nullptr || (link->clientPeer != 0 && world.Alive(link->clientPeer));
    if (const auto* clock = Find<N::ClockSync>(world); clock != nullptr && clock->synced) {
        view.synced = true;
        view.remoteTick = clock->remoteTick;
        view.rttTicks = clock->rttTicks;
        view.jitterTicks = clock->jitterTicks;
    }
    view.ownPlayer = PW::OwnPlayer(world);
    if (const auto* mismatch = world.Resource<PW::ContentMismatch>()) {
        view.mismatch = *mismatch;
    }
    if (const auto* map = Find<PW::MapLoad>(world)) view.mapLoad = *map;
    if (const auto* deaths = Find<PW::LocalDeaths>(world)) view.deaths = deaths->count;
    // The own player's departure, as its record says (the Match's, replicated; a Solo World's own): from which gate,
    // and the gate's cutscene (the scene's, put at both ends).
    if (view.ownPlayer != 0) {
        if (const auto* record = world.Get<PW::DepartureRecord>(view.ownPlayer)) {
            const auto* cutscene = world.Get<PW::DeployCutscene>(record->gate);
            view.departure = ClientView::Departure{record->gate, cutscene != nullptr ? cutscene->timeline : std::string{}};
        }
        view.carried = PW::CarriedOf(world, view.ownPlayer);
    }
    // The entries of this user's list the World's entry refused (the World keeps every user's).
    const auto* entry = Find<PW::CarriedAtEntry>(world);
    const auto* user = Find<PW::LocalUser>(world);
    if (entry != nullptr && user != nullptr) {
        for (const PW::CarriedRefusal& refusal : entry->refused) {
            if (refusal.userId == user->userId) view.refused.push_back(refusal);
        }
    }
    if (const auto* info = Find<PW::MatchInfo>(world)) {
        view.started = info->phase == PW::MatchPhase::Playing;
        view.matchId = info->matchId;
    }
    if (const auto* legs = Find<SimLegs>(world)) view.movedTo = legs->movedTo;
    if (const auto* handIn = Find<SimHandIn>(world)) {
        view.receipt = handIn->receipt;
        view.outcome = handIn->outcome;
        view.left = handIn->left;
    }
    if (const auto* session = Find<ClientSessionEnd>(world)) {
        view.ended = session->ended;
        view.endReason = session->reason;
        view.endCause = session->cause;
        view.endDetail = session->detail;
    }
    return snapshot;
}

// ---- The Frame World's exchange: in applies the picture, out adds the controls.
void ApplySnapshot(ClientExchange& exchange, K::World& world) {
    FrameMirror& mirror = *world.ResourceMut<FrameMirror>();
    const std::shared_ptr<const WorldSnapshot> snapshot = exchange.TakeSnapshot(mirror.seen);
    if (!snapshot) return;
    // Written only when changed: the Frame World's Systems see what changed as it changes.
    const auto put = [&world](const K::EntityId id, const auto& value) {
        using T = std::remove_cvref_t<decltype(value)>;
        const T* now = world.Get<T>(id);
        if (now == nullptr || !(*now == value)) world.Insert(id, value);
    };
    const auto putOptional = [&world, &put](const K::EntityId id, const auto& value) {
        using T = typename std::remove_cvref_t<decltype(value)>::value_type;
        if (value) {
            put(id, *value);
        } else if (world.Get<T>(id) != nullptr) {
            world.Remove<T>(id);
        }
    };
    // The own player: the prediction, as it is. The others: recorded at the confirmed tick (they are not simulated
    // at the Client, so the picture holds the Match's state of that tick); InterpolateRemotes writes their copies.
    const std::uint64_t localUser = world.Resource<PW::LocalUser>()->userId;
    RemoteView& remote = *world.ResourceMut<RemoteView>();
    remote.fresh = true;
    const std::optional<std::uint64_t> confirmed = snapshot->view.latestConfirmed;
    std::set<K::EntityId> players;
    for (const PlayerSnapshot& player : snapshot->players) {
        players.insert(player.id);
        put(player.id, player.owner);
        // The name does not change in a match: every player's as it is (none until the Match's NamePlayers gave it).
        putOptional(player.id, player.name);
        if (player.owner.userId == localUser) {
            putOptional(player.id, player.held);
            putOptional(player.id, player.body);
            putOptional(player.id, player.combat);
            putOptional(player.id, player.hits);
            putOptional(player.id, player.shot);
            putOptional(player.id, player.pickup);
            continue;
        }
        RemoteHistory& history = remote.players[player.id];
        history.goneAt.reset();
        if (confirmed && (history.samples.empty() || history.samples.back().tick < *confirmed)) {
            history.samples.push_back(RemoteSample{*confirmed, player.held, player.body, player.combat, player.hits, player.shot, player.pickup});
        }
    }
    for (const K::EntityId gone : mirror.players) {
        if (players.contains(gone)) continue;
        // Another player goes when the timeline passes the tick it left at (lightyear's delayed despawn); the own
        // player at once.
        const auto found = remote.players.find(gone);
        if (found != remote.players.end()) {
            if (!found->second.goneAt) found->second.goneAt = confirmed.value_or(0);
        } else {
            world.Despawn(gone);
        }
    }
    mirror.players = std::move(players);
    // The doors and the focus; a door's state that changed is heard.
    auto* sound = world.ResourceMut<ClientSound>();
    std::vector<PlacedCue> heard;
    ApplyDoors(world, *snapshot, sound != nullptr ? sound->cues : heard);
    ApplyTargets(world, *snapshot);
    ApplyGroundItems(world, *snapshot, world.Resource<ClientScreen>()->presentation->itemLooks);
    ApplyFixtures(world, *snapshot);
    // The corpses, each on the entity of its id (one gone from the picture goes).
    std::set<K::EntityId> corpses;
    for (const CorpseSnapshot& corpse : snapshot->corpses) corpses.insert(corpse.id);
    for (const K::EntityId shown : world.Keys<PW::Corpse>()) {
        if (!corpses.contains(shown)) world.Despawn(shown);
    }
    for (const CorpseSnapshot& corpse : snapshot->corpses) put(corpse.id, corpse.corpse);
    // The walls the Sim World built for the arena both Worlds play.
    if (const PW::GameRules* rules = world.Resource<PW::GameRules>();
        snapshot->arenaId == rules->arena.id && rules->wallsDigest != snapshot->wallsDigest) {
        world.ResourceMut<PW::GameRules>()->wallsDigest = snapshot->wallsDigest;
    }
    if (snapshot->walls) world.ResourceMut<ClientOccluders>()->walls = snapshot->walls;
    world.SetResource(snapshot->view);
}

// Frame World, Main/PreUpdate (after AdvanceTime, before the Systems that show the players): the timeline follows
// the newest state this Client can have minus the delay, and every other player's copy is its history at the
// timeline's tick. The newest state is the Match's tick estimated by the Sim World's clock sync less half the RTT
// (the state of the Match's tick now is still on its way). lightyear's objective is the estimate itself less the
// delay (crates/replication/interpolation/src/timeline.rs:189-215): with a one-way time longer than the delay its
// timeline runs past every state it has and holds the newest (a step at a time again); the design review of this
// segment measured that at about 86 ms of RTT, so the half RTT is taken off here. Before the clock sync has an
// estimate the newest state is shown.
K::SystemResult InterpolateRemotes(K::Res<ClientView> sim, K::Res<WT::RealTime> real, K::ResMut<RemoteView> remote,
                                   K::Query<K::Write<PW::PlayerBody>> bodies, K::Query<K::Write<PW::PlayerCombat>> combats,
                                   K::Query<K::Write<PW::HitLog>> hits, K::Query<K::Write<PW::ShotRecord>> shots,
                                   K::Query<K::Write<PW::PickupRecord>> pickups, K::Query<K::Write<HeldView>> helds,
                                   K::CommandsFor<K::Inserts<PW::PlayerBody, PW::PlayerCombat, PW::HitLog, PW::ShotRecord, PW::PickupRecord, HeldView>,
                                                  K::Removes<PW::PlayerBody, PW::PlayerCombat, PW::HitLog, PW::ShotRecord, PW::PickupRecord, HeldView>> commands,
                                   K::Despawn despawn) {
    RemoteView& view = remote.Get();
    const auto step = static_cast<double>(sim->stepNanoseconds);
    if (view.fresh) {
        view.pictureAt = real->elapsed;
        view.fresh = false;
    }
    if (sim->synced && step > 0.0) {
        const double since = static_cast<double>(real->elapsed - view.pictureAt) / step;
        const double objective =
            sim->remoteTick - sim->rttTicks / 2.0 + since - present::InterpolationDelay(kTimeline, sim->jitterTicks, step / 1e9);
        const double delta = view.lastFrameAt ? static_cast<double>(real->elapsed - *view.lastFrameAt) / step : 0.0;
        present::Advance(view.timeline, delta, objective, kTimeline);
    } else {
        view.timeline = {};
    }
    view.lastFrameAt = real->elapsed;
    const bool timed = view.timeline.synced;
    const auto write = [&](const K::EntityId id, auto& query, const auto& value) {
        using T = typename std::remove_cvref_t<decltype(value)>::value_type;
        auto now = query.template GetMut<T>(id);
        if (!value) {
            if (now) commands.template Remove<T>(id);
        } else if (!now) {
            commands.Insert(id, *value);
        } else if (!(now.Read() == *value)) {
            now.Get() = *value;
        }
    };
    for (auto it = view.players.begin(); it != view.players.end();) {
        const K::EntityId id = it->first;
        RemoteHistory& history = it->second;
        if (history.goneAt && (!timed || view.timeline.tick >= static_cast<double>(*history.goneAt))) {
            despawn.Entity(id);
            it = view.players.erase(it);
            continue;
        }
        if (history.samples.empty()) {
            ++it;
            continue;
        }
        std::vector<std::uint64_t> ticks;
        ticks.reserve(history.samples.size());
        for (const RemoteSample& sample : history.samples) ticks.push_back(sample.tick);
        RemoteSample shown = history.samples.back();
        if (timed) {
            const std::size_t drop = present::Drainable(ticks, view.timeline.tick);
            history.samples.erase(history.samples.begin(), history.samples.begin() + static_cast<std::ptrdiff_t>(drop));
            ticks.erase(ticks.begin(), ticks.begin() + static_cast<std::ptrdiff_t>(drop));
            const present::Bracket bracket = present::BracketAt(ticks, view.timeline.tick);
            shown = bracket.end ? Blend(history.samples[bracket.start], history.samples[*bracket.end], bracket.fraction)
                                : history.samples[bracket.start];
        } else if (history.samples.size() > 2) {
            history.samples.erase(history.samples.begin(), history.samples.end() - 2);
        }
        write(id, bodies, shown.body);
        write(id, combats, shown.combat);
        write(id, hits, shown.hits);
        write(id, shots, shown.shot);
        write(id, pickups, shown.pickup);
        write(id, helds, shown.held);
        ++it;
    }
    return {};
}

void BuildSim(O::WorldSetup& setup) {
    K::Registrar& r = setup.Registrar();
    r.Resource<SimControls>({.name = "object_fps_pvp.SimControls"});
    r.Resource<ClientSessionEnd>({.name = "object_fps_pvp.ClientSessionEnd"});
    K::SystemOptions own;
    own.name = "object_fps_pvp.PrepareOwnInput";
    Mount(own, O::DefaultSchedules::frame, O::DefaultSchedules::preUpdate);
    r.AddSystem<&PrepareOwnInput>(std::move(own));
    K::SystemOptions write;
    write.name = "object_fps_pvp.WriteStepInput";
    K::Mount writeMount;
    writeMount.schedule = std::string(O::DefaultSchedules::fixed);
    writeMount.stage = std::string(O::DefaultSchedules::first);
    writeMount.before = {N::ApplyInputSystem<world::PlayerInput>{}};
    write.mounts.push_back(std::move(writeMount));
    RB::RollbackEntry(setup).SkipDuringResimulation(write);
    r.AddSystem<&WriteStepInput>(std::move(write));
    r.AddSystem<&NoteSessionEnd>(InUpdate("object_fps_pvp.NoteSessionEnd"));
    r.Resource<SimHandIn>({.name = "object_fps_pvp.SimHandIn"});
    r.AddSystem<&SendHandIn>(InUpdate("object_fps_pvp.SendHandIn"));
    r.AddSystem<&SendLeave>(InUpdate("object_fps_pvp.SendLeave"));
    r.AddSystem<&NoteCarriedReplies>(InUpdate("object_fps_pvp.NoteCarriedReplies"));
    r.Resource<SimLegs>({.name = "object_fps_pvp.SimLegs"});
    r.AddSystem<&NoteLegMove>(InUpdate("object_fps_pvp.NoteLegMove"));
    BuildInteractionFocus(setup);
    ClientExchange* exchange = setup.ProductBuffer().Find<ClientExchange>();
    GYO_ASSERT(exchange != nullptr && "the Client's Worlds need ConfigureClient (it makes their ClientExchange)");
    BuildItemRequests(setup, exchange);
    setup.Prepare([](K::World& world) -> Base::Result<void, O::OrchestrationError> {
        world.SetResource(SimControls{});
        world.SetResource(ClientSessionEnd{});
        world.SetResource(SimHandIn{});
        world.SetResource(SimLegs{});
        return {};
    });
    setup.ExchangeIn([exchange](K::World& world) -> Base::Result<void, O::OrchestrationError> {
        TakeControls(*exchange, world);
        const SimHandIn& now = *world.Resource<SimHandIn>();
        if (auto asked = exchange->TakeHandIn(now.askedSends)) {
            SimHandIn& handIn = *world.ResourceMut<SimHandIn>();
            handIn.asked = std::move(asked->first);
            handIn.askedSends = asked->second;
        }
        if (const std::uint64_t leaves = exchange->LeaveSends(); leaves != now.leaveAsked) world.ResourceMut<SimHandIn>()->leaveAsked = leaves;
        return {};
    });
    setup.ExchangeOut([exchange](K::World& world) -> Base::Result<void, O::OrchestrationError> {
        exchange->PutSnapshot(SnapshotOf(world));
        return {};
    });
}

// The player of a game screen: the connection's user (the Gateway's user id, or --user with --connect), else this
// Client's own (single player).
std::uint64_t LocalUserOf(const ScreenChange& screen, const ClientOptions& options) {
    return screen.connect ? screen.connect->userId : options.userId;
}

// The Solo World's part: the controls in, the picture out (the same exchange as the Sim World's), and the step's input
// written into the local player.
void BuildSolo(O::WorldSetup& setup) {
    K::Registrar& r = setup.Registrar();
    r.Resource<SimControls>({.name = "object_fps_pvp.SimControls"});
    K::SystemOptions write;
    write.name = "object_fps_pvp.WriteLocalInput";
    Mount(write, O::DefaultSchedules::fixed, O::DefaultSchedules::first);
    r.AddSystem<&WriteLocalInput>(std::move(write));
    BuildInteractionFocus(setup);
    BuildItemRequests(setup, nullptr);
    ClientExchange* exchange = setup.ProductBuffer().Find<ClientExchange>();
    GYO_ASSERT(exchange != nullptr && "the Client's Worlds need ConfigureClient (it makes their ClientExchange)");
    setup.Prepare([](K::World& world) -> Base::Result<void, O::OrchestrationError> {
        world.SetResource(SimControls{});
        return {};
    });
    setup.ExchangeIn([exchange](K::World& world) -> Base::Result<void, O::OrchestrationError> {
        TakeControls(*exchange, world);
        // The pause: virtual time stops (world_time's TimeControl), so do the steps.
        WT::TimeControl& time = *world.ResourceMut<WT::TimeControl>();
        const std::uint8_t paused = exchange->Paused() ? 1 : 0;
        if (time.paused != paused) time.paused = paused;
        return {};
    });
    setup.ExchangeOut([exchange](K::World& world) -> Base::Result<void, O::OrchestrationError> {
        exchange->PutSnapshot(SnapshotOf(world));
        return {};
    });
}

// The game screen's types, registered in every screen: the Render World reads them (an extracted type must be
// registered in the source, R1b declaration section 8 point 3).
void RegisterFrameTypes(O::WorldSetup& setup) {
    K::Registrar& r = setup.Registrar();
    // The Sim World's players, as copies (the same names: one game, two Worlds).
    r.Component<PW::Owner>({.name = "Owner"});
    r.Component<PW::PlayerBody>({.name = "PlayerBody"});
    r.Component<PW::PlayerCombat>({.name = "PlayerCombat"});
    r.Component<PW::HitLog>({.name = "HitLog"});
    r.Component<PW::ShotRecord>({.name = "ShotRecord"});
    r.Component<PW::PickupRecord>({.name = "PickupRecord"});
    r.Component<PW::PlayerName>({.name = "PlayerName"});
    r.Component<PW::Corpse>({.name = "Corpse"});
    r.Component<HeldView>({.name = "object_fps_pvp.HeldView"});
    r.Component<EyeCamera>({.name = "object_fps_pvp.EyeCamera"});
    // The scene's targets, as copies (TargetView).
    r.Component<PW::TargetShape>({.name = "TargetShape"});
    r.Component<PW::TargetState>({.name = "TargetState"});
    r.Resource<PW::GameRules>({.name = "GameRules"});
    r.Resource<PW::LocalUser>({.name = "LocalUser"});
    r.Resource<PW::MapLoad>({.name = "MapLoad"});
    r.Resource<ClientView>({.name = "object_fps_pvp.ClientView"});
    r.Resource<FrameMirror>({.name = "object_fps_pvp.FrameMirror"});
    r.Resource<RemoteView>({.name = "object_fps_pvp.RemoteView"});
    r.Resource<ClientAssets>({.name = "object_fps_pvp.ClientAssets"});
    r.Resource<ClientControls>({.name = "object_fps_pvp.ClientControls"});
    r.Resource<ClientScreen>({.name = "object_fps_pvp.ClientScreen"});
    r.Resource<ClientHud>({.name = "object_fps_pvp.ClientHud"});
    RegisterDepartureViewTypes(setup);
    RegisterDoorViewTypes(setup);
    RegisterGroundViewTypes(setup);
    RegisterFixtureViewTypes(setup);
    r.Resource<ClientSound>({.name = "object_fps_pvp.ClientSound"});
    r.Resource<ClientOccluders>({.name = "object_fps_pvp.ClientOccluders"});
    r.Resource<OwnHits>({.name = "object_fps_pvp.OwnHits"});
    r.Resource<AimedName>({.name = "object_fps_pvp.AimedName"});
    r.Component<Overhead>({.name = "object_fps_pvp.Overhead"});
    r.Component<OverheadPart>({.name = "object_fps_pvp.OverheadPart"});
    r.Resource<ClientCharacters>({.name = "object_fps_pvp.ClientCharacters"});
    r.Component<CharacterPart>({.name = "object_fps_pvp.CharacterPart"});
    r.Component<ViewmodelPart>({.name = "object_fps_pvp.ViewmodelPart"});
    r.Resource<GameOrigin>({.name = "object_fps_pvp.GameOrigin"});
    r.Resource<SoloEntry>({.name = "object_fps_pvp.SoloEntry"});
    r.Resource<GameReadiness>({.name = "object_fps_pvp.GameReadiness"});
    r.Resource<CoverState>({.name = "object_fps_pvp.CoverState"});
    r.Resource<DrawnFrames>({.name = "object_fps_pvp.DrawnFrames"});
}

// The arena a game screen plays: the one its change names when this Client has it, else the Client's own.
std::size_t ArenaOf(const ScreenChange& change, const ClientOptions& options) {
    GYO_ASSERT(options.content->game != nullptr && "a game screen is built after the start screen filled the content");
    return options.content->game->FindArena(change.arena).value_or(options.arena);
}

// The stage a game screen plays: the one its change names when this Client has it, else the first installed one (a
// Match then says which it plays).
std::size_t StageOf(const ScreenChange& change, const ClientOptions& options) {
    GYO_ASSERT(options.content->game != nullptr && "a game screen is built after the start screen filled the content");
    return options.content->game->FindStage(change.stage).value_or(0);
}

// The team rule the room chose: the one its change names when this Client has it, else the Client's own. Only a World
// of the multiplayer end reads it (GameContent::RulesOf: the single player's plays the solo team rule).
std::size_t RoomTeamRulesOf(const ScreenChange& change, const ClientOptions& options) {
    GYO_ASSERT(options.content->game != nullptr && "a game screen is built after the start screen filled the content");
    return options.content->game->FindTeamRules(change.teamRules).value_or(options.teamRules);
}

// The end of the World that plays a game screen: the Solo World where it plays (SoloPlays), else the Sim World.
PW::WorldEnd PlayingEndOf(const ScreenChange& change) noexcept {
    return SoloPlays(change.screen) ? PW::WorldEnd::Local : PW::WorldEnd::Client;
}

void BuildGame(O::WorldSetup& setup, const ClientOptions& options, const ScreenChange& change, const std::string& dataDirectory) {
    K::Registrar& r = setup.Registrar();
    r.AddSystem<&RequestAssets>(InUpdate(std::string(RequestAssetsSystem::kName)));
    K::SystemOptions read;
    read.name = "object_fps_pvp.ReadControls";
    K::Mount readMount;
    readMount.schedule = std::string(O::DefaultSchedules::frame);
    readMount.stage = std::string(O::DefaultSchedules::preUpdate);
    readMount.after = {I::InputSet{}, W::WindowSet{}};
    read.mounts.push_back(std::move(readMount));
    r.AddSystem<&ReadControls>(std::move(read));
    K::SystemOptions interpolate;
    interpolate.name = "object_fps_pvp.InterpolateRemotes";
    Mount(interpolate, O::DefaultSchedules::frame, O::DefaultSchedules::preUpdate);
    r.AddSystem<&InterpolateRemotes>(std::move(interpolate));
    {
        K::SystemOptions show = InUpdate(std::string(ShowArenaSystem::kName));
        show.mounts.front().conditions.push_back(O::WhileGenerating());
        r.AddSystem<&ShowArena>(std::move(show));
    }
    r.Resource<ArenaPictureLoading>({.name = "object_fps_pvp.ArenaPictureLoading"});
    r.AddSystem<&PlaceCamera>(InUpdate(std::string(PlaceCameraSystem::kName), {ShowHudSystem{}}));
    r.AddSystem<&PoseCharacters>(InUpdate(std::string(PoseCharactersSystem::kName)));
    r.AddSystem<&AddCharacters>(InUpdate(std::string(AddCharactersSystem::kName), {PoseCharactersSystem{}, RequestAssetsSystem{}}));
    r.AddSystem<&PoseViewmodel>(InUpdate(std::string(PoseViewmodelSystem::kName), {PlaceCameraSystem{}}));
    r.AddSystem<&AddViewmodel>(InUpdate("object_fps_pvp.AddViewmodel", {PoseViewmodelSystem{}, RequestAssetsSystem{}}));
    BuildDoorView(setup);
    BuildGroundView(setup);
    BuildFixtureView(setup);
    BuildDepartureView(setup, K::Condition<&GameShowsNow>("object_fps_pvp.GameShows"));
    r.AddSystem<&ShowHud>(InUpdate(std::string(ShowHudSystem::kName), {RunCutsceneSystem{}}));
    // After the focus's kinds wrote the card and ShowHud said whether it may show.
    r.AddSystem<&ShowFocusCard>(InUpdate("object_fps_pvp.ShowFocusCard", {ShowHudSystem{}, PromptDoorsSystem{}, PromptPickupsSystem{},
                                                                          PromptDeploySystem{}, PromptMerchantsSystem{}, PromptStashSystem{}}));
    r.AddSystem<&GatherOccluders>(InUpdate(std::string(GatherOccludersSystem::kName), {ShowDoorsSystem{}}));
    r.AddSystem<&PlaySounds>(InUpdate("object_fps_pvp.PlaySounds", {GatherOccludersSystem{}}));
    r.AddSystem<&NoteOwnHits>(InUpdate("object_fps_pvp.NoteOwnHits"));
    r.AddSystem<&TagPlayerOverheads>(InUpdate("object_fps_pvp.TagPlayerOverheads", {PoseCharactersSystem{}, AddCharactersSystem{}}));
    r.AddSystem<&TagTargetOverheads>(InUpdate("object_fps_pvp.TagTargetOverheads"));
    // After this frame's cameras (the camera Module's update, the transforms' propagation); the names after the aim.
    const auto afterCameras = [](std::string name, std::vector<K::OrderTarget> after) {
        K::SystemOptions options;
        options.name = std::move(name);
        K::Mount mount;
        mount.schedule = std::string(O::DefaultSchedules::frame);
        mount.stage = std::string(O::DefaultSchedules::postUpdate);
        mount.after = {C::UpdateSet{}, T::PropagateSet{}};
        mount.after.insert(mount.after.end(), after.begin(), after.end());
        options.mounts.push_back(std::move(mount));
        return options;
    };
    r.AddSystem<&AimNames>(afterCameras(std::string(AimNamesSystem::kName), {}));
    r.AddSystem<&ShowOverheads>(afterCameras("object_fps_pvp.ShowOverheads", {AimNamesSystem{}}));
    r.AddSystem<&LeaveOnEnd>(InUpdate("object_fps_pvp.LeaveOnEnd"));
    r.AddSystem<&TrackReadiness>(InUpdate(std::string(TrackReadinessSystem::kName), {RequestAssetsSystem{}, ShowArenaSystem{}, RequestCutscenesSystem{}}));
    r.AddSystem<&RevealUnderCover>(InUpdate(std::string(RevealUnderCoverSystem::kName), {TrackReadinessSystem{}}));
    r.Resource<OverlayDocument>({.name = "object_fps_pvp.OverlayDocument"});
    SM::RegisterStateMachine<GamePage>(setup);
    // A System on a page: in Main/Update while the page is shown (and on other conditions), after the given Systems.
    const auto inPage = [](std::string name, std::vector<K::ConditionRef> conditions, std::vector<K::OrderTarget> after = {}) {
        return InUpdate(std::move(name), std::move(after), std::move(conditions));
    };
    r.AddSystem<&EnterLoading>(OnState("object_fps_pvp.EnterLoading", SM::EnterScheduleName(GamePage::Loading)));
    r.AddSystem<&TakeOverlay>(OnState("object_fps_pvp.ExitLoading", SM::ExitScheduleName(GamePage::Loading)));
    r.AddSystem<&EnterPaused>(OnState("object_fps_pvp.EnterPaused", SM::EnterScheduleName(GamePage::Paused)));
    r.AddSystem<&TakeOverlay>(OnState("object_fps_pvp.ExitPaused", SM::ExitScheduleName(GamePage::Paused)));
    r.AddSystem<&EnterLeaving>(OnState("object_fps_pvp.EnterLeaving", SM::EnterScheduleName(GamePage::Leaving)));
    r.AddSystem<&TakeOverlay>(OnState("object_fps_pvp.ExitLeaving", SM::ExitScheduleName(GamePage::Leaving)));
    r.AddSystem<&EnterPlaying>(OnState("object_fps_pvp.EnterPlaying", SM::EnterScheduleName(GamePage::Playing)));
    r.AddSystem<&ShowLoading>(inPage("object_fps_pvp.ShowLoading", {SM::InState<GamePage, GamePage::Loading>()}, {TrackReadinessSystem{}}));
    r.AddSystem<&PauseOnRelease>(inPage("object_fps_pvp.PauseOnRelease", {SM::InState<GamePage, GamePage::Playing>()}));
    r.AddSystem<&PlayOnCapture>(inPage("object_fps_pvp.PlayOnCapture", {SM::InState<GamePage, GamePage::Paused>()}));
    r.AddSystem<&Resume>(inPage("object_fps_pvp.Resume", {SM::InState<GamePage, GamePage::Paused>()}));
    r.AddSystem<&SwitchPerformanceOverlay>(inPage("object_fps_pvp.SwitchPerformanceOverlay", {SM::InState<GamePage, GamePage::Paused>()}));
    r.Resource<MerchantShop>({.name = "object_fps_pvp.MerchantShop"});
    r.Resource<MerchantVisit>({.name = "object_fps_pvp.MerchantVisit"});
    // Not once the own player has set off (its departure closes the merchant's pages: DeparturePhase).
    r.AddSystem<&OpenTalk>(inPage("object_fps_pvp.OpenTalk", {SM::InState<GamePage, GamePage::Playing>(), DepartureStaying()}));
    r.AddSystem<&EnterTalk>(OnState("object_fps_pvp.EnterTalk", SM::EnterScheduleName(GamePage::Talk)));
    r.AddSystem<&TakeOverlay>(OnState("object_fps_pvp.ExitTalk", SM::ExitScheduleName(GamePage::Talk)));
    r.AddSystem<&TalkActions>(inPage("object_fps_pvp.TalkActions", {SM::InState<GamePage, GamePage::Talk>()}));
    r.AddSystem<&EnterShop>(OnState("object_fps_pvp.EnterShop", SM::EnterScheduleName(GamePage::Shop)));
    r.AddSystem<&TakeOverlay>(OnState("object_fps_pvp.ExitShop", SM::ExitScheduleName(GamePage::Shop)));
    r.AddSystem<&ShopActions>(inPage("object_fps_pvp.ShopActions", {SM::InState<GamePage, GamePage::Shop>()}));
    r.Resource<StashVisit>({.name = "object_fps_pvp.StashVisit"});
    // Not once the own player has set off (its departure closes the stash's page too: DeparturePhase).
    r.AddSystem<&OpenStash>(inPage("object_fps_pvp.OpenStash", {SM::InState<GamePage, GamePage::Playing>(), DepartureStaying()}));
    r.AddSystem<&EnterStash>(OnState("object_fps_pvp.EnterStash", SM::EnterScheduleName(GamePage::Stash)));
    r.AddSystem<&TakeOverlay>(OnState("object_fps_pvp.ExitStash", SM::ExitScheduleName(GamePage::Stash)));
    r.AddSystem<&StashActions>(inPage("object_fps_pvp.StashActions", {SM::InState<GamePage, GamePage::Stash>()}));
    r.AddSystem<&StashRefusedEntries>(InUpdate(std::string(StashRefusedEntriesSystem::kName)));
    r.AddSystem<&Evacuate>(InUpdate(std::string(EvacuateSystem::kName), {StashRefusedEntriesSystem{}}));
    r.AddSystem<&EndSoloLeg>(InUpdate("object_fps_pvp.EndSoloLeg", {EvacuateSystem{}, TrackDepartureSystem{}}, {DepartureReady()}));
    r.AddSystem<&CoverHudForCutscene>(InUpdate("object_fps_pvp.CoverHudForCutscene", {RevealUnderCoverSystem{}}));
    r.Resource<EntryCarried>({.name = "object_fps_pvp.EntryCarried"});
    r.Resource<HandInState>({.name = "object_fps_pvp.HandInState"});
    r.Resource<MultiDeaths>({.name = "object_fps_pvp.MultiDeaths"});
    r.Resource<LeaveState>({.name = "object_fps_pvp.LeaveState"});
    r.AddSystem<&LeaveByMenu>(InUpdate("object_fps_pvp.LeaveByMenu", {EvacuateSystem{}, CountOwnDeathsSystem{}}));
    r.AddSystem<&CountOwnDeaths>(InUpdate(std::string(CountOwnDeathsSystem::kName)));
    r.AddSystem<&GiveUpAttempt>(InUpdate("object_fps_pvp.GiveUpAttempt", {WriteReceiptSystem{}}));
    r.AddSystem<&HandIn>(InUpdate(std::string(HandInSystem::kName)));
    r.AddSystem<&WriteReceipt>(InUpdate(std::string(WriteReceiptSystem::kName), {HandInSystem{}}));
    r.AddSystem<&WriteOutcome>(InUpdate("object_fps_pvp.WriteOutcome", {WriteReceiptSystem{}, CountOwnDeathsSystem{}}));
    {
        K::SystemOptions deaths;
        deaths.name = "object_fps_pvp.WriteDeathsOnLeave";
        Mount(deaths, O::DefaultSchedules::frame, O::DefaultSchedules::last);
        r.AddSystem<&WriteDeathsOnLeave>(std::move(deaths));
    }
    SoundPort* port = setup.ProductBuffer().Find<SoundPort>();
    ClientExchange* exchange = setup.ProductBuffer().Find<ClientExchange>();
    GYO_ASSERT(exchange != nullptr && "the Client's Worlds need ConfigureClient (it makes their ClientExchange)");
    const PW::RuleTables tables = options.content->game->RulesOf(PlayingEndOf(change), RoomTeamRulesOf(change, options), StageOf(change, options)).tables;
    const auto* start = setup.ProductBuffer().Find<ClientStart>();
    GYO_ASSERT(start != nullptr && "the Client's Worlds need ConfigureClient (it keeps their ClientStart)");
    const std::uint64_t user = LocalUserOf(change, options);
    GameOrigin origin{.screen = change.screen, .room = change.room, .savePath = SavePath(dataDirectory), .takesCarried = tables.entry.carried,
                      .expedition = change.expedition, .connect = change.connect, .game = options.content->game,
                      .handIn = start->config.handIn, .user = user, .gateway = start->gateway.ToString(),
                      .holdSeconds = tables.seat.holdSeconds, .reconnect = start->config.reconnect, .resume = change.resume,
                      .afterStart = start->afterSplash};
    SoloEntry entry{change.carried};
    const EntryCarried multiEntry = change.entry.value_or(EntryCarried{});
    const std::size_t played = ArenaOf(change, options);
    const std::pair<std::uint64_t, std::uint64_t> deaths{change.deaths, change.deathSeen};
    setup.Prepare([options, port, origin, entry, multiEntry, user, played, tables, deaths](K::World& world) -> Base::Result<void, O::OrchestrationError> {
        world.SetResource(origin);
        world.SetResource(entry);
        world.SetResource(multiEntry);
        world.SetResource(HandInState{});
        world.SetResource(MultiDeaths{deaths.first, deaths.second});
        world.SetResource(LeaveState{});
        world.SetResource(GameReadiness{});
        world.SetResource(CoverState{});
        if (world.Resource<DrawnFrames>() == nullptr) world.SetResource(DrawnFrames{});
        // The rules the Sim World starts with (world::BuildWorld); the arena follows the Sim World's.
        const sim::ArenaContent& arena = options.content->game->arenas[played];
        world.SetResource(PW::GameRulesOf(*options.content->game, tables, played));
        world.SetResource(PW::LocalUser{user});
        world.SetResource(PW::MapLoad{});
        world.SetResource(ArenaPictureLoading{.map = arena.map, .jobs = options.jobs});
        world.SetResource(ClientView{});
        world.SetResource(FrameMirror{});
        world.SetResource(RemoteView{});
        world.SetResource(ClientAssets{});
        world.SetResource(ClientControls{present::Controls{options.content->presentation->controls}});
        world.SetResource(ClientScreen{options.content->presentation});
        world.SetResource(ClientHud{});
        world.SetResource(ClientDoors{.settings = options.content->presentation->doors});
        world.SetResource(FocusCard{});
        world.SetResource(InterfaceLines{options.content->presentation->lines});
        world.SetResource(MerchantShop{options.content->merchants});
        world.SetResource(MerchantVisit{});
        world.SetResource(StashVisit{});
        world.SetResource(ClientCharacters{});
        ClientSound sound;
        sound.submitter = port != nullptr ? &port->submitter : nullptr;
        world.SetResource(std::move(sound));
        world.SetResource(ClientOccluders{});
        world.SetResource(OwnHits{});
        world.SetResource(AimedName{});
        // The world camera.
        C::PerspectiveProjection perspective;
        perspective.verticalFov = kVerticalFov;
        perspective.nearClip = kNear;
        perspective.farClip = kFar;
        world.Insert(kCamera, C::Camera{});
        world.Insert(kCamera, C::Camera3d{});
        world.Insert(kCamera, C::CameraTarget{});
        world.Insert(kCamera, C::Projection{perspective});
        world.Insert(kCamera, C::ComputedCamera{});
        world.Insert(kCamera, C::CameraView{});
        // Black, seeing no layer, until the overlay covers the game (RevealUnderCover).
        world.Insert(kCamera, R::ClearColorConfig{R::ClearColorConfig::Mode::Custom, R::Color8{0, 0, 0, 255}});
        world.Insert(kCamera, R::RenderLayers{0});
        world.Insert(kCamera, EyeCamera{});
        Place(world, kCamera, T::Transform{});
        // The viewmodel camera: after the world camera, its own depth, the first-person weapon's layer only; its
        // projection is the held weapon's (PoseViewmodel).
        C::PerspectiveProjection close;
        C::Camera view;
        view.order = 1;
        world.Insert(kViewCamera, view);
        world.Insert(kViewCamera, C::Camera3d{});
        world.Insert(kViewCamera, C::CameraTarget{});
        world.Insert(kViewCamera, C::Projection{close});
        world.Insert(kViewCamera, C::ComputedCamera{});
        world.Insert(kViewCamera, C::CameraView{});
        world.Insert(kViewCamera, R::ClearColorConfig{R::ClearColorConfig::Mode::None, {}});
        world.Insert(kViewCamera, R::RenderLayers{0});
        world.Insert(kViewCamera, EyeCamera{});
        Place(world, kViewCamera, T::Transform{});
        // The own player's departure's cutscene: the scene's cutscenes, asked for with the rest of the game's assets (J2);
        // its camera the world camera's, its pause the single player's.
        std::vector<std::string> cutscenes;
        if (played < options.content->game->scenes.size()) {
            for (const PW::SceneObject& object : options.content->game->scenes[played].objects) {
                cutscenes.insert(cutscenes.end(), object.data.timelines.begin(), object.data.timelines.end());
            }
        }
        const bool solo = origin.screen == Screen::SoloGame;
        PrepareDepartureView(world, DepartureViewSetup{.projection = C::Projection{perspective},
                                                       .clear = kSky,
                                                       .playback = {.stopsOnPause = solo,
                                                                    .submitter = port != nullptr ? &port->submitter : nullptr,
                                                                    .presentation = options.content->presentation},
                                                       .nextDocument = std::string(solo ? SoloRoomDocument() : LobbyDocument()),
                                                       .timelines = std::move(cutscenes)});
        // The HUD camera: 2D, after the world camera, clears nothing, sees the HUD layer only.
        C::OrthographicProjection flat = C::OrthographicProjection::Default2d();
        flat.scalingMode = C::ScalingFixed{kHudWidth, kHudHeight};
        C::Camera hud;
        hud.order = 2;
        world.Insert(kHudCamera, hud);
        world.Insert(kHudCamera, C::Camera2d{});
        world.Insert(kHudCamera, C::CameraTarget{});
        world.Insert(kHudCamera, C::Projection{flat});
        world.Insert(kHudCamera, C::ComputedCamera{});
        world.Insert(kHudCamera, C::CameraView{});
        world.Insert(kHudCamera, R::ClearColorConfig{R::ClearColorConfig::Mode::None, {}});
        world.Insert(kHudCamera, R::RenderLayers{0});
        Place(world, kHudCamera, T::Transform{});
        const auto hudThing = [&world](const K::EntityId id, const Math::Vec3 at) {
            T::Transform t;
            t.translation = at;
            Place(world, id, t);
            world.Insert(id, R::RenderLayers{1U << kHudLayer});
        };
        hudThing(kFlash, {0, 0, 0});
        world.Insert(kFlash, R::Shape2d{});
        hudThing(kCrosshair, {0, 0, 1});
        world.Insert(kCrosshair, Crosshair());
        hudThing(kHitDirection, {0, 0, 1});
        world.Insert(kHitDirection, R::Shape2d{});
        hudThing(kHitMarker, {0, 0, 1});
        world.Insert(kHitMarker, R::Shape2d{});
        const auto text = [&](const K::EntityId id, const Math::Vec3 at, const Math::Vec2 anchor) {
            hudThing(id, at);
            R::Sprite sprite;
            sprite.anchor = anchor;
            sprite.color = R::Color8{0, 0, 0, 0};
            world.Insert(id, sprite);
        };
        text(kHpText, {-kHudWidth / 2 + 24, -kHudHeight / 2 + 20, 2}, {-0.5F, -0.5F});
        text(kAmmoText, {kHudWidth / 2 - 24, -kHudHeight / 2 + 20, 2}, {0.5F, -0.5F});
        text(kStatusText, {0, kHudHeight / 2 - 80, 2}, {0.0F, 0.5F});
        // The focus card's lines (ShowFocusCard places them under the crosshair).
        for (const K::EntityId line : kCardLines) text(line, {0, -60, 2}, {0.0F, 0.5F});
        // The cutscene's skip, where the focus card's action is, on the HUD camera's layer while a cutscene shows.
        text(kSkipText, {0, -60, 2}, {0.0F, 0.5F});
        world.Insert(kSkipText, R::RenderLayers{1U << kCutsceneHudLayer});
        // The overlay's document (the pages put their roots on kOverlay, there from the start: GamePage).
        Place(world, kOverlay, T::Transform{});
        world.SetResource(OverlayDocument{world.ResourceMut<WA::AssetRequests>()->Load<Ui::UiAsset>(A::AssetId("object_fps_pvp.ui.game")),
                                          solo ? "一時停止" : "メニュー（対戦は続いています）", solo ? "撤退する" : "この対戦を離れる"});
        return {};
    });
    setup.ExchangeIn([exchange](K::World& world) -> Base::Result<void, O::OrchestrationError> {
        ApplySnapshot(*exchange, world);
        return {};
    });
    const bool solo = change.screen == Screen::SoloGame;
    setup.ExchangeOut([exchange, solo](K::World& world) -> Base::Result<void, O::OrchestrationError> {
        ClientControls& controls = *world.ResourceMut<ClientControls>();
        present::StepInput step = controls.controls.Take();
        const GameReadiness& readiness = *world.Resource<GameReadiness>();
        step.ready = readiness.ready;
        // Locked once the own player has set off (cutscene product-deploy-shot J9); ready to go on once what comes next
        // has loaded and its cutscene is over (revision 3, section 8.5).
        step.locked = world.Resource<DeparturePhase>()->setOff;
        step.readyToGo = world.Resource<DepartureLoad>()->readyToGo;
        const RemoteView& remote = *world.Resource<RemoteView>();
        exchange->AddControls(step, remote.timeline.synced ? std::optional<double>(remote.timeline.tick) : std::nullopt);
        // Single player's pause: the Solo World stops on the pause page (a Match does not wait; the loading neither:
        // the start waits for the player's readiness in the steps).
        exchange->SetPaused(solo && world.Resource<GamePageState>()->Current() == GamePage::Paused);
        // Multiplayer: the hand-in's sends asked so far (HandIn), and the leave's (LeaveByMenu), for the Sim World to send.
        if (const HandInState& handIn = *world.Resource<HandInState>(); handIn.sends != 0) {
            const EntryCarried& carried = *world.Resource<EntryCarried>();
            exchange->AskHandIn(PW::HandInCarried{carried.request, carried.items}, handIn.sends);
        }
        if (const LeaveState& leave = *world.Resource<LeaveState>(); leave.sends != 0) exchange->AskLeave(leave.sends);
        return {};
    });
}

std::vector<std::byte> ReadBytes(GYO::Engine::IO::FS::NativeFileSystem& fs, const std::string& path) {
    auto uri = GYO::Engine::IO::FS::NativeFileUri(path);
    if (!uri) throw std::runtime_error(path + ": " + Base::Describe(uri.error()));
    auto bytes = GYO::Engine::IO::Helpers::ReadAllBytes(fs, *uri);
    if (!bytes) throw std::runtime_error(path + ": " + Base::Describe(bytes.error()));
    return std::move(*bytes);
}

std::string Text(GYO::Engine::IO::FS::NativeFileSystem& fs, const std::string& path) {
    const auto bytes = ReadBytes(fs, path);
    return std::string(reinterpret_cast<const char*>(bytes.data()), bytes.size());
}

Math::Vec3 VectorOf(const GYO::Engine::Json::Value& value, const std::string& what) {
    auto array = value.AsArray();
    if (!array || array->Size() != 3) throw std::runtime_error(what + " is not three numbers");
    float v[3]{};
    std::size_t i = 0;
    for (const auto item : *array) v[i++] = static_cast<float>(data::Number(item, what));
    return {v[0], v[1], v[2]};
}

// The content as the game's catalogs list it (asset::ReadContent: content.json and its catalogs), read by id. The
// first-person weapon's files are read here, before the Worlds (the store has the drawn copies).
class ContentFiles final {
public:
    ContentFiles(GYO::Engine::IO::FS::NativeFileSystem& fs, std::string root) : fs_(fs), root_(std::move(root)) {
        auto content = A::ReadContent(root_);
        if (!content) throw std::runtime_error(root_ + ": " + Base::Describe(content.error()));
        for (A::Catalog& catalog : content->catalogs) {
            for (A::CatalogEntry& entry : catalog.assets) {
                std::string id = entry.id.Text();
                entries_.emplace(std::move(id), std::move(entry));
            }
        }
    }

    [[nodiscard]] const A::CatalogEntry& Entry(const std::string& id) const {
        const auto found = entries_.find(id);
        if (found == entries_.end()) throw std::runtime_error("the catalog has no '" + id + "'");
        return found->second;
    }
    [[nodiscard]] std::string TextOf(const std::string& id) const { return Text(fs_, A::JoinContentRoot(root_, Entry(id).path)); }
    // The id of the catalog's entry at a content path.
    [[nodiscard]] std::string IdOf(const std::string& path) const {
        for (const auto& [id, entry] : entries_) {
            if (entry.path == path) return id;
        }
        throw std::runtime_error("the catalog has no entry at '" + path + "'");
    }
    // A text file at a content path (not through the catalog).
    [[nodiscard]] std::string TextAt(const std::string& path) const { return Text(fs_, A::JoinContentRoot(root_, path)); }

    // A model with the entry's settings, without its textures (only its nodes, skins and clips are used here); each
    // id read once.
    [[nodiscard]] std::shared_ptr<const GYO::Engine::Model::ModelData> Model(const std::string& id) {
        if (const auto found = models_.find(id); found != models_.end()) return found->second;
        const A::CatalogEntry& entry = Entry(id);
        const std::string path = A::JoinContentRoot(root_, entry.path);
        GYO::Engine::Model::FbxLoader loader;
        auto settings = loader.ParseSettings(entry.settings);
        if (!settings) throw std::runtime_error(path + ": " + Base::Describe(settings.error()));
        settings->textures = false;
        const std::vector<std::byte> bytes = ReadBytes(fs_, path);
        A::LoadContext context(entry.id, entry.path, bytes.size());
        auto model = loader.Load(bytes, *settings, context);
        if (!model) throw std::runtime_error(path + ": " + Base::Describe(model.error()));
        auto shared = std::make_shared<const GYO::Engine::Model::ModelData>(std::move(*model));
        models_.emplace(id, shared);
        return shared;
    }

private:
    GYO::Engine::IO::FS::NativeFileSystem& fs_;
    std::string root_;
    std::map<std::string, A::CatalogEntry> entries_;
    std::map<std::string, std::shared_ptr<const GYO::Engine::Model::ModelData>> models_;
};

// How far two exports' rest scales of one node may differ (relative): what an exporter's rounding leaves (0.999999).
constexpr float kRestScaleTolerance = 1e-4F;
// The gyo.anim_events version read: the events of each clip of a clip file.
constexpr std::int64_t kAnimEventsVersion = 2;
// The viewmodel.animset.json version read: the clips by event, each row optional, a clip or several; each event's
// playing time optional.
constexpr std::int64_t kAnimSetVersion = 2;

// A weapon's first-person definition (its catalog id) and its third-person model, read from its third-person definition
// (its catalog id; none: nothing in the hand).
ViewmodelDefinition LoadViewmodel(ContentFiles& files, const std::string& weaponId, const std::optional<std::string>& heldId,
                                  const present::SoundSettings& sound) {
    ViewmodelDefinition viewmodel;
    const auto definitionDocument = data::ParseDocument(files.TextOf(weaponId));
    const auto definition = data::AsObject(definitionDocument.Root(), weaponId);
    // The models the clips drive: their nodes and skins, to pose.
    for (const char* member : {"model_asset_id", "arms_model_asset_id"}) {
        if (!data::HasMember(definition, member)) continue;
        ViewmodelModel model;
        model.asset = data::String(data::Member(definition, member), member);
        model.model = files.Model(model.asset);
        viewmodel.models.push_back(std::move(model));
    }
    // The clips by event (viewmodel.animset.json version 2): each row a clip or several, bound to every model; any row
    // may be missing (the event is abandoned), and a name no event plays is kept unplayed.
    const std::string setId = data::String(data::Member(definition, "animation_set_asset_id"), "animation_set_asset_id");
    const auto setDocument = data::ParseDocument(files.TextOf(setId));
    const auto set = data::AsObject(setDocument.Root(), setId);
    if (data::Integer(data::Member(set, "version"), "version") != kAnimSetVersion) throw std::runtime_error(setId + ": unsupported version");
    const auto clipOf = [&](const sim::ClipRef& ref) {
        ViewmodelClip clip;
        clip.asset = ref.model;
        clip.source = files.Model(clip.asset);
        const auto found = clip.source->FindClip(ref.clip);
        if (!found) throw std::runtime_error(clip.asset + ": no clip '" + ref.clip + "'");
        clip.clip = *found;
        for (const ViewmodelModel& model : viewmodel.models) {
            std::string error;
            auto bound = BindViewmodelNodes(clip.source->nodes, *model.model, error);
            if (!bound) throw std::runtime_error(clip.asset + " to " + model.asset + ": " + error);
            clip.bindings.push_back(std::move(*bound));
        }
        return clip;
    };
    try {
        for (const sim::RoleClips& row : sim::ReadRoleClips(data::AsObject(data::Member(set, "clips"), setId + " clips"))) {
            std::vector<ViewmodelClip>& clips = viewmodel.clips[row.role];
            for (const sim::ClipRef& ref : row.clips) clips.push_back(clipOf(ref));
        }
    } catch (const std::runtime_error& error) {
        throw std::runtime_error(setId + ": " + error.what());
    }
    // Each event's playing time ("seconds": { "<event>": <seconds> }, optional; none: its clips' own durations): its
    // clips are played over it. A time for an event without a row is kept unread, as a row no event plays.
    if (data::HasMember(set, "seconds")) {
        for (const auto member : data::AsObject(data::Member(set, "seconds"), setId + " seconds")) {
            const std::string event{member.key};
            const double seconds = data::Number(member.value, setId + " seconds of " + event);
            if (!(seconds > 0.0)) throw std::runtime_error(setId + ": the seconds of " + event + " are not above 0");
            if (auto row = viewmodel.clips.find(event); row != viewmodel.clips.end()) {
                for (ViewmodelClip& clip : row->second) clip.seconds = static_cast<float>(seconds);
            }
        }
    }
    if (auto idle = viewmodel.clips.find(kViewmodelIdle); idle != viewmodel.clips.end()) {
        for (ViewmodelClip& clip : idle->second) clip.wrap = GYO::Engine::Model::Wrap::Loop;
    }
    // Where it sits: the anchor node of the idle pose's start (in the Idle clip file's own nodes; no Idle: the first
    // model's node at rest) at the offset, turned (master's ComposeEulerXYZ: X, then Y, then Z). Without a model
    // nothing is drawn and nothing is anchored.
    if (!viewmodel.models.empty()) {
        const std::string anchorName = data::String(data::Member(definition, "anchor_node"), "anchor_node");
        const ViewmodelClip* idleClip = viewmodel.ClipsOf(kViewmodelIdle) != nullptr ? &viewmodel.ClipsOf(kViewmodelIdle)->front() : nullptr;
        const GYO::Engine::Model::ModelData& posed = idleClip != nullptr ? *idleClip->source : *viewmodel.models.front().model;
        const std::string& posedAsset = idleClip != nullptr ? idleClip->asset : viewmodel.models.front().asset;
        const auto anchor = posed.FindNode(anchorName);
        if (!anchor) throw std::runtime_error(posedAsset + ": no node '" + anchorName + "'");
        std::vector<GYO::Engine::Model::LocalTransform> local(posed.nodes.size());
        if (idleClip != nullptr) {
            // It places the weapon: the weapon's node of that name must be the one the clip drives.
            const auto& toWeapon = idleClip->bindings.front();
            if (std::none_of(toWeapon.begin(), toWeapon.end(), [&](const GYO::Engine::Model::JointBinding& b) { return b.source == *anchor; })) {
                throw std::runtime_error(viewmodel.models.front().asset + ": no node '" + anchorName + "' bound to the Idle clip");
            }
            GYO::Engine::Model::SampleClip(posed.nodes, posed.clips[idleClip->clip], 0.0F, GYO::Engine::Model::Wrap::Clamp, local);
        } else {
            GYO::Engine::Model::RestPose(posed.nodes, local);
        }
        std::vector<Math::Matrix4> nodes(local.size());
        GYO::Engine::Model::ComputeModelSpace(posed.nodes, local, nodes);
        viewmodel.anchor = {nodes[*anchor].values[12], nodes[*anchor].values[13], nodes[*anchor].values[14]};
    }
    viewmodel.offset = VectorOf(data::Member(definition, "offset_meters"), "offset_meters");
    const Math::Vec3 degrees = VectorOf(data::Member(definition, "rotation_degrees"), "rotation_degrees");
    const float k = Math::Pi / 180.0F;
    viewmodel.rotation = Math::Multiply(Math::MakeQuaternionFromAxisAngle({0, 0, 1}, degrees.z * k),
                                        Math::Multiply(Math::MakeQuaternionFromAxisAngle({0, 1, 0}, degrees.y * k),
                                                       Math::MakeQuaternionFromAxisAngle({1, 0, 0}, degrees.x * k)));
    viewmodel.verticalFov = static_cast<float>(data::Number(data::Member(definition, "vertical_fov_degrees"), "vertical_fov_degrees")) * k;
    viewmodel.nearClip = static_cast<float>(data::Number(data::Member(definition, "near_clip"), "near_clip"));
    viewmodel.farClip = static_cast<float>(data::Number(data::Member(definition, "far_clip"), "far_clip"));
    const auto recoil = data::AsObject(data::Member(definition, "recoil"), "recoil");
    viewmodel.recoilKickRadians = static_cast<float>(data::Number(data::Member(recoil, "kick_degrees"), "recoil kick_degrees")) * k;
    viewmodel.recoilRecoveryPerSecond = static_cast<float>(data::Number(data::Member(recoil, "recovery_per_second"), "recoil recovery_per_second"));
    // The reload's sound, on its clip's magazine_in event (gyo.anim_events version 2: the events of each clip of a clip
    // file). No Reload row, no events file, no such event on the clip or no sounds file: no reload sound (the reload
    // itself is the rules').
    const std::vector<ViewmodelClip>* reloads = viewmodel.ClipsOf(kViewmodelReload);
    std::optional<float> magazineIn;
    if (reloads != nullptr && data::HasMember(definition, "animation_events_asset_id")) {
        const ViewmodelClip& reload = reloads->front();
        const std::string eventsId = data::String(data::Member(definition, "animation_events_asset_id"), "animation_events_asset_id");
        const auto eventsDocument = data::ParseDocument(files.TextOf(eventsId));
        const auto events = data::AsObject(eventsDocument.Root(), eventsId);
        if (data::Integer(data::Member(events, "version"), "version") != kAnimEventsVersion) throw std::runtime_error(eventsId + ": unsupported version");
        const auto eventClips = data::Member(events, "clips").AsArray();
        if (!eventClips) throw std::runtime_error(eventsId + ": clips is not an array");
        const std::string& reloadName = reload.source->clips[reload.clip].name;
        for (const auto item : *eventClips) {
            const auto entry = data::AsObject(item, "a clip's events");
            if (data::String(data::Member(entry, "model_asset_id"), "model_asset_id") != reload.asset ||
                data::String(data::Member(entry, "clip"), "clip") != reloadName) {
                continue;
            }
            const auto list = data::Member(entry, "events").AsArray();
            if (!list) throw std::runtime_error(eventsId + ": the reload clip's events are not an array");
            for (const auto event : *list) {
                const auto fields = data::AsObject(event, "an event");
                if (data::String(data::Member(fields, "event"), "event") == "magazine_in") {
                    magazineIn = static_cast<float>(data::Number(data::Member(fields, "seconds"), "seconds"));
                }
            }
        }
    }
    if (data::HasMember(definition, "event_sounds_asset_id")) {
        const std::string soundsId = data::String(data::Member(definition, "event_sounds_asset_id"), "event_sounds_asset_id");
        const std::string soundsText = files.TextOf(soundsId);
        const auto soundsDocument = data::ParseDocument(soundsText);
        const auto soundEvents = data::AsObject(data::Member(data::AsObject(soundsDocument.Root(), soundsId), "events"), "events");
        // Sound settings with no groups at all sound none of the weapon's event sounds: each is left out, said once.
        // Groups named, but not the event's: refused.
        const auto eventSound = [&](const char* event) -> std::optional<present::EventSound> {
            if (!sound.groups) {
                GYO::Engine::Base::Log(GYO::Engine::Base::LogLevel::Warning, GYO_GAME_ID,
                                       soundsId + ": the sound settings have no groups: its '" + event + "' sound is not sounded");
                return std::nullopt;
            }
            std::string soundError;
            auto parsed = present::ParseEventSound(soundsText, event, sound, soundError);
            if (!parsed) throw std::runtime_error(soundsId + ": " + soundError);
            return parsed;
        };
        if (magazineIn && data::HasMember(soundEvents, "magazine_in")) {
            viewmodel.magazineInSeconds = *magazineIn;
            if (auto reload = eventSound("magazine_in")) viewmodel.reloadSound = std::move(*reload);
        }
        if (data::HasMember(soundEvents, "shoot")) viewmodel.shotSound = eventSound("shoot");
    }
    // The third-person weapon: its definition names its model.
    if (heldId) {
        std::string error;
        const auto held = sim::ParseHeldWeapon(files.TextOf(*heldId), error);
        if (!held) throw std::runtime_error(*heldId + ": " + error);
        viewmodel.held = ViewmodelDefinition::Held{held->model, held->grip.socket, character::GripMatrix(held->grip)};
    }
    return viewmodel;
}

} // namespace

const std::vector<ViewmodelClip>* ViewmodelDefinition::ClipsOf(const std::string_view event) const {
    const auto found = clips.find(event);
    return found != clips.end() && !found->second.empty() ? &found->second : nullptr;
}

ViewmodelPick ViewmodelClipAt(const ViewmodelDefinition& viewmodel, const sim::AnimationInput& input) {
    ViewmodelPick pick;
    // The event's first clip; none: the event is abandoned (noted in the pick) and the next is looked for -- what the
    // screen would show had the event not been sent.
    const auto clipOf = [&](const std::string_view event) -> const ViewmodelClip* {
        const std::vector<ViewmodelClip>* clips = viewmodel.ClipsOf(event);
        if (clips == nullptr) {
            pick.abandoned.push_back(event);
            return nullptr;
        }
        return &clips->front();
    };
    const auto at = [&pick](const ViewmodelClip& clip, const double seconds) {
        pick.clip = &clip;
        pick.seconds = static_cast<float>(seconds);
        return pick;
    };
    const auto over = [&](const ViewmodelClip& clip, const double start, const double end) {
        const double progress = end > start ? std::clamp((input.seconds - start) / (end - start), 0.0, 1.0) : 1.0;
        return at(clip, progress * clip.Duration());
    };
    // A span of the rules' timing (a change of weapons, a reload) is under way from its start to its end.
    const auto during = [&input](const std::optional<double>& start, const std::optional<double>& end) {
        return start && end && input.seconds >= *start && input.seconds < *end;
    };
    if (during(input.hideStart, input.hideEnd)) {
        if (const ViewmodelClip* hide = clipOf(kViewmodelHide)) return over(*hide, *input.hideStart, *input.hideEnd);
    }
    if (during(input.drawStart, input.drawEnd)) {
        if (const ViewmodelClip* draw = clipOf(kViewmodelDraw)) return over(*draw, *input.drawStart, *input.drawEnd);
    }
    if (during(input.reloadStart, input.reloadEnd)) {
        if (const ViewmodelClip* reload = clipOf(kViewmodelReload)) return over(*reload, *input.reloadStart, *input.reloadEnd);
    }
    if (input.shotSeconds && *input.shotSeconds >= input.lifeSeconds) {
        // The shot's clip: the one the shot picks (the third person picks the same, unarmed-punch declaration 4.6).
        if (const std::vector<ViewmodelClip>* shots = viewmodel.ClipsOf(kViewmodelShoot)) {
            const ViewmodelClip& shot = (*shots)[input.shotClip % shots->size()];
            const double elapsed = input.seconds - *input.shotSeconds;
            if (elapsed < shot.Length()) return at(shot, shot.At(elapsed));
        } else {
            static_cast<void>(clipOf(kViewmodelShoot));
        }
    }
    if (const ViewmodelClip* draw = clipOf(kViewmodelDraw); draw != nullptr && input.seconds - input.lifeSeconds < draw->Length()) {
        return at(*draw, draw->At(input.seconds - input.lifeSeconds));
    }
    if (const ViewmodelClip* idle = clipOf(kViewmodelIdle)) return at(*idle, idle->At(input.seconds));
    return pick;
}

bool AbandonedEvents::Note(const std::uint32_t weapon, const std::string_view event) {
    return told_.emplace(weapon, std::string{event}).second;
}

std::optional<std::vector<GYO::Engine::Model::JointBinding>> BindViewmodelNodes(std::span<const GYO::Engine::Model::Node> source,
                                                                               const GYO::Engine::Model::ModelData& target,
                                                                               std::string& error) {
    namespace M = GYO::Engine::Model;
    auto bound = M::BindByName(source, target.nodes);
    if (!bound) {
        error = Base::Describe(bound.error());
        return std::nullopt;
    }
    // The source node of each target node.
    constexpr std::uint32_t kUnbound = std::numeric_limits<std::uint32_t>::max();
    std::vector<std::uint32_t> sourceOf(target.nodes.size(), kUnbound);
    for (const M::JointBinding& b : bound->bindings) sourceOf[b.target] = b.source;
    for (const M::JointBinding& b : bound->bindings) {
        const std::uint32_t parent = target.nodes[b.target].parent;
        const bool same = parent == M::kNoParent ? source[b.source].parent == M::kNoParent
                                                 : sourceOf[parent] != kUnbound && sourceOf[parent] == source[b.source].parent;
        if (!same) {
            error = "node '" + target.nodes[b.target].name + "' is under another parent than in the clip's nodes";
            return std::nullopt;
        }
        // The clip's local values are copied as they are, so they must mean the same in the model: a rest scale that
        // differs (one file exported with its root scaled by 100, the other not) makes the model 100 times off.
        const Math::Vec3& from = source[b.source].rest.scale;
        const Math::Vec3& to = target.nodes[b.target].rest.scale;
        const auto close = [](const float x, const float y) { return std::abs(x - y) <= kRestScaleTolerance * std::max(std::abs(x), std::abs(y)); };
        if (!close(from.x, to.x) || !close(from.y, to.y) || !close(from.z, to.z)) {
            error = "node '" + target.nodes[b.target].name + "' has another rest scale than in the clip's nodes (" + std::to_string(to.x) +
                    " against " + std::to_string(from.x) + ")";
            return std::nullopt;
        }
    }
    for (const M::Skin& skin : target.skins) {
        for (const std::uint32_t joint : skin.joints) {
            if (sourceOf[joint] == kUnbound) {
                error = "the clip's nodes have no '" + target.nodes[joint].name + "', a joint of the model's skin";
                return std::nullopt;
            }
        }
    }
    return std::move(bound->bindings);
}

void PoseViewmodelModel(const GYO::Engine::Model::ModelData& model, const std::span<const GYO::Engine::Model::JointBinding> bindings,
                        const std::span<const GYO::Engine::Model::LocalTransform> sampled, std::vector<Math::Matrix4>& out) {
    std::vector<GYO::Engine::Model::LocalTransform> local(model.nodes.size());
    GYO::Engine::Model::RestPose(model.nodes, local);
    for (const GYO::Engine::Model::JointBinding& b : bindings) local[b.target] = sampled[b.source];
    out.resize(model.nodes.size());
    GYO::Engine::Model::ComputeModelSpace(model.nodes, local, out);
}

T::Transform ViewmodelPlacement(const ViewmodelDefinition& viewmodel, const float recoilRadians) {
    T::Transform t;
    // (Left-handed, +Z ahead: a positive turn about +X looks down, so up is the negative one.)
    t.rotation = recoilRadians == 0.0F ? viewmodel.rotation
                                       : Math::Multiply(Math::MakeQuaternionFromAxisAngle({1, 0, 0}, -recoilRadians), viewmodel.rotation);
    t.translation = viewmodel.offset - Math::Rotate(t.rotation, viewmodel.anchor);
    return t;
}

float RecoilRadians(const ViewmodelDefinition& viewmodel, const double seconds) {
    if (seconds < 0.0) return 0.0F;
    const double left = std::exp(-static_cast<double>(viewmodel.recoilRecoveryPerSecond) * seconds);
    // Below a thousandth of the kick it is at rest (the weapon stops being written).
    return left < 1e-3 ? 0.0F : viewmodel.recoilKickRadians * static_cast<float>(left);
}

// A presentation file's text (none: it is not there); one that cannot be read throws, naming it.
std::optional<std::string> ReadIfThere(GYO::Engine::IO::FS::NativeFileSystem& fs, const std::string& path) {
    auto uri = GYO::Engine::IO::FS::NativeFileUri(path);
    if (!uri) throw std::runtime_error(path + ": " + Base::Describe(uri.error()));
    auto text = GYO::Engine::IO::Helpers::ReadAllTextUtf8(fs, *uri);
    if (!text) {
        if (text.error().code == GYO::Engine::IO::IOErrorCode::NotFound) return std::nullopt;
        throw std::runtime_error(path + ": " + Base::Describe(text.error()));
    }
    return std::move(*text);
}

std::optional<PresentationContent> LoadPresentation(const std::string& root, std::string& error) {
    error.clear();
    GYO::Engine::IO::FS::NativeFileSystem fs;
    PresentationContent content;
    // A presentation file not there: what it gives does not show (one line in leftOut). There: read whole, what it does
    // not write told too (leftOut: one line each); an error names the file.
    const auto load = [&](const std::string& relative, const char* gives, const auto& parse, const auto& leftOut, auto& into) {
        const std::string path = root + "/" + relative;
        const std::optional<std::string> text = ReadIfThere(fs, path);
        if (!text) {
            content.leftOut.push_back(path + " is not there (" + gives + " are left out)");
            return;
        }
        auto settings = parse(*text, error);
        if (!settings) throw std::runtime_error(path + ": " + error);
        into = std::move(*settings);
        for (const std::string& line : leftOut(into)) content.leftOut.push_back(path + " does not write " + line);
    };
    const auto leftOut = [](const auto& settings) { return present::LeftOut(settings); };
    try {
        load("audio/sfx.json", "the sounds", present::ParseSoundSettings, leftOut, content.sound);
        load("ui/doors.json", "the doors' swings", present::ParseDoorPictureSettings, leftOut, content.doors);
        load("ui/hit_feedback.json", "the hit feedbacks", present::ParseHitFeedbackSettings, leftOut, content.hitFeedback);
        load("ui/overhead.json", "the labels over the heads", present::ParseOverheadSettings, leftOut, content.overhead);
        load("ui/lines.json", "the interface's texts", present::ParseUiLines, leftOut, content.lines);
        load("ui/focus_card.json", "the focus card's settings", present::ParseFocusCardSettings, leftOut, content.focusCard);
        {
            // The controls are no presentation: their file is needed.
            const std::string path = root + "/controls/controls.json";
            const std::optional<std::string> text = ReadIfThere(fs, path);
            if (!text) throw std::runtime_error(path + " is not there");
            auto settings = present::ParseControlsSettings(*text, error);
            if (!settings) throw std::runtime_error(path + ": " + error);
            content.controls = *settings;
        }
        ContentFiles files(fs, root);
        // Every weapon of the weapon table: the definitions its weapon.json names, relative to its folder.
        auto weapons = sim::ParseWeaponList(files.TextAt("weapons/weapons.json"), error);
        if (!weapons) throw std::runtime_error(root + "/weapons/weapons.json: " + error);
        for (const std::string& path : *weapons) {
            auto weapon = sim::ParseWeapon(files.TextAt("weapons/" + path), error);
            if (!weapon) throw std::runtime_error(root + "/weapons/" + path + ": " + error);
            const std::size_t slash = path.rfind('/');
            const std::string folder = "weapons/" + (slash == std::string::npos ? std::string() : path.substr(0, slash + 1));
            const std::optional<std::string> held = weapon->world ? std::optional<std::string>(files.IdOf(folder + *weapon->world)) : std::nullopt;
            content.viewmodels.push_back(LoadViewmodel(files, files.IdOf(folder + weapon->viewmodel), held, content.sound));
            content.viewmodels.back().weapon = path;
        }
        // Every item's look (the picture's part of its file; its definition is the game content's).
        auto items = sim::ParseItemList(files.TextAt("items/items.json"), error);
        if (!items) throw std::runtime_error(root + "/items/items.json: " + error);
        for (const std::string& path : *items) {
            auto look = sim::ParseItemLook(files.TextAt("items/" + path), error);
            if (!look) throw std::runtime_error(root + "/items/" + path + ": " + error);
            content.itemLooks.push_back(std::move(*look));
        }
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
    return content;
}

void ConfigureClient(O::ProductSetup& setup) {
    // First: the Worlds need them whether or not the rest is there. The screen the Product starts in (ClientStart;
    // none: the menu).
    setup.Buffer().Create<ClientExchange>();
    const ClientStart* start = setup.Options<ClientStart>();
    const ClientStart first = start != nullptr ? *start : ClientStart{};
    setup.Buffer().Create<ClientStart>(first);
    setup.Buffer().Create<ScreenDirector>(EnterGame(first.first, Screen::Menu, first.dataDirectory));
    const auto* registry = setup.Buffer().Find<A::AssetLoaderRegistry>();
    if (registry == nullptr) {
        setup.Report("NoAssetStore", "the asset store is not there (world_asset is not carried)");
        return;
    }
    const auto refused = [&setup](const char* what, const auto& result) {
        if (result) return false;
        setup.Report("LoaderRefused", std::string("the ") + what + " loader was refused: " + Base::Describe(result.error()));
        return true;
    };
    PW::ConfigureGame(setup);
    if (refused("fbx", registry->template Register<GYO::Engine::Model::FbxLoader>())) return;
    if (refused("png", registry->template Register<IM::PngLoader>())) return;
    if (refused("font", registry->template Register<TX::FontLoader>())) return;
    if (refused("ui", registry->template Register<GYO::Engine::Ui::UiDocumentLoader>())) return;
    if (refused("wav", registry->template Register<AU::WavLoader>())) return;
    if (refused("timeline", registry->template Register<TL::TimelineLoader>())) return;
    AU::Mixer* mixer = setup.Buffer().Find<AU::Mixer>();
    if (mixer == nullptr) return;  // no sdl_audio: silent
    auto submitter = mixer->CreateSubmitter();
    if (!submitter) {
        setup.Report("NoSubmitter", "the mixer gave no submitter: " + Base::Describe(submitter.error()));
        return;
    }
    setup.Buffer().Create<SoundPort>(std::move(submitter).value());
}

GYO::Engine::PerformanceOverlay::PerformanceOverlayOptions PerformanceOverlayFor(const ClientSettings& settings) {
    GYO::Engine::PerformanceOverlay::PerformanceOverlayOptions options;
    options.visible = settings.performanceOverlay;
    options.font = std::string(kUiFont);
    return options;
}

O::WorldDescription ClientSimWorld(ClientOptions options) {
    // The description's units and options only: its build is replaced below (the content may not be loaded yet, and
    // the build reads it when the screen plays).
    O::WorldDescription world = PW::ClientWorld({.content = options.content->game, .arena = options.arena, .localUser = options.userId});
    world.name = "Sim";
    // The game only in the screen that plays it; elsewhere the World is its units alone, without a target (no
    // connection: net-connect-target). The player is the connection's user (the Gateway's user id).
    world.build = [options](O::WorldSetup& setup) {
        const auto* director = setup.ProductBuffer().Find<ScreenDirector>();
        GYO_ASSERT(director != nullptr && "the Client's Worlds need ConfigureClient (it makes their ScreenDirector)");
        const ScreenChange& screen = director->Current();
        if (!SimPlays(screen.screen)) {
            // The rollback strategy of the description still asks which schedule is the step (RB-E10).
            RB::RollbackEntry(setup).StepSchedule();
            return;
        }
        PW::BuildWorld(setup, {.content = options.content->game, .arena = ArenaOf(screen, options), .teamRules = RoomTeamRulesOf(screen, options),
                               .stage = StageOf(screen, options), .localUser = LocalUserOf(screen, options), .jobs = options.jobs},
                       PW::WorldEnd::Client);
        BuildSim(setup);
        if (screen.connect) {
            setup.Prepare([target = *screen.connect](K::World& w) -> Base::Result<void, O::OrchestrationError> {
                w.SetResource(target);
                return {};
            });
        }
    };
    return world;
}

O::WorldDescription ClientSoloWorld(ClientOptions options) {
    // As ClientSimWorld: the description's units and options; the build is replaced below.
    O::WorldDescription world = PW::LocalWorld({.content = options.content->game, .arena = options.arena, .localUser = options.userId});
    world.name = "Solo";
    // The game only in the single player's game screen; its player at a spawn picked at random for each game.
    world.build = [options](O::WorldSetup& setup) {
        const auto* director = setup.ProductBuffer().Find<ScreenDirector>();
        GYO_ASSERT(director != nullptr && "the Client's Worlds need ConfigureClient (it makes their ScreenDirector)");
        const ScreenChange& screen = director->Current();
        if (!SoloPlays(screen.screen)) return;
        std::random_device device;
        // Its player enters with the save's carried list (the room read it: ScreenChange::carried).
        PW::BuildWorld(setup, {.content = options.content->game, .arena = ArenaOf(screen, options), .stage = StageOf(screen, options),
                               .localUser = options.userId, .spawn = device(), .jobs = options.jobs, .carried = {{options.userId, screen.carried}}},
                       PW::WorldEnd::Local);
        BuildSolo(setup);
    };
    return world;
}

O::WorldDescription ClientFrameWorld(ClientOptions options, const bool window) {
    O::WorldDescription world;
    world.name = "Frame";
    world.units = {"entity_ids", "world_time", "transform", "world_asset", "camera", "input", "window", "window_camera",
                   "world_render", "visibility", "world_picking", "world_ui", "world_timeline", "world_performance_overlay"};
    if (window) world.units.push_back("sdl_window");
    world.options.Set(kFrameIds);
    // Per-frame Systems only: the steps are the Sim World's.
    WT::WorldTimeOptions time;
    time.fixedStep = false;
    world.options.Set(std::move(time));
    world.build = [options = std::move(options)](O::WorldSetup& setup) {
        const auto* director = setup.ProductBuffer().Find<ScreenDirector>();
        GYO_ASSERT(director != nullptr && "the Client's Worlds need ConfigureClient (it makes their ScreenDirector)");
        const ScreenChange& screen = director->Current();
        RegisterFrameTypes(setup);
        BuildScreenCommon(setup);
        const auto* start = setup.ProductBuffer().Find<ClientStart>();
        GYO_ASSERT(start != nullptr && "the Client's Worlds need ConfigureClient (it keeps their ClientStart)");
        const std::string& directory = start->dataDirectory;
        // What a room can be made with: the installed team rules and expeditions (each with its first leg's arena). Not
        // in the start screen: the content is loaded there.
        const auto choices = [&options] {
            const world::GameContent& game = *options.content->game;
            RoomChoices made;
            for (const world::TeamRulesContent& installed : game.rules.teamRules) made.teamRules.push_back(TeamRulesChoice{installed.id, installed.name});
            for (const world::ExpeditionContent& expedition : game.expeditions) {
                const world::ExpeditionContent::Leg& first = expedition.legs.front();
                const bool soloTakesCarried = game.RulesOf(world::WorldEnd::Local, game.rules.solo, first.stage).tables.entry.carried;
                made.expeditions.push_back(ExpeditionChoice{expedition.id, expedition.name, game.arenas[first.arena].id,
                                                            game.rules.stages[first.stage].id, soloTakesCarried});
            }
            made.soloTeamRules = game.rules.solo;
            return made;
        };
        switch (screen.screen) {
        case Screen::Menu: BuildMenu(setup, screen); break;
        case Screen::Splash: BuildSplash(setup, options.content, start->afterSplash, options.jobs); break;
        case Screen::SoloRoom: BuildSoloRoom(setup, screen, directory, choices()); break;
        case Screen::Lobby: BuildLobby(setup, screen, GatewayContext{directory, start->gateway, choices()}); break;
        case Screen::Room: BuildRoom(setup, screen, GatewayContext{directory, start->gateway, choices()}); break;
        case Screen::SoloGame:
        case Screen::MultiGame: BuildGame(setup, options, screen, directory); break;
        case Screen::ResumeMatch: BuildResume(setup, screen, directory); break;
        }
    };
    return world;
}

// Render World, Extract: the player's VSync (the Frame World's ClientSettings) into render's Presentation, written
// only when it differs (sdl_gpu sets the swapchain's present mode when Presentation changes).
K::SystemResult CopyPresentation(K::ExtractRes<ClientSettings> settings, K::ResMut<R::Presentation> presentation) {
    const R::PresentMode wanted = settings->vsync ? R::PresentMode::AutoVsync : R::PresentMode::AutoNoVsync;
    if (presentation.Read().presentMode != wanted) presentation->presentMode = wanted;
    return {};
}

// The bytes of new meshes the Render World makes in a frame (64 MiB: a 250 m map's regions in one or two frames, a
// km^2 map's in about twelve).
constexpr std::uint64_t kMeshBytesPerFrame = 64ULL * 1024 * 1024;

O::WorldDescription ClientRenderWorld(const bool gpu) {
    O::WorldDescription world;
    world.name = "Render";
    world.extractFrom = "Frame";
    // world_time and boot_logo: the engine's boot logo over the start (boot-logo declaration 4.5), on per-frame time;
    // performance_overlay_render: the performance overlay's graph (the Frame World's world_performance_overlay).
    world.units = {"entity_ids", "world_time", "render_world", "camera_render", "sprite_render", "mesh_render", "ui_render", "boot_logo",
                   "performance_overlay_render"};
    WT::WorldTimeOptions time;
    time.fixedStep = false;
    world.options.Set(std::move(time));
    // A map's regions are made over several frames (the loading's warm-up waits for every draw), so the upload buffer
    // stays near this size instead of the whole map's.
    GYO::Engine::MeshRender::MeshRenderOptions meshes;
    meshes.meshBytesPerFrame = kMeshBytesPerFrame;
    world.options.Set(std::move(meshes));
    if (gpu) world.units.push_back("sdl_gpu");
    world.build = [](O::WorldSetup& setup) {
        K::SystemOptions copy;
        copy.name = "object_fps_pvp.CopyPresentation";
        Mount(copy, GYO::Engine::RenderWorld::kExtractSchedule, GYO::Engine::RenderWorld::kExtractSchedule);
        setup.Registrar().AddSystem<&CopyPresentation>(std::move(copy));
    };
    return world;
}

ClientStatus StatusOf(K::World& world) {
    ClientStatus status;
    if (const auto* view = world.Resource<ClientView>()) {
        status.connected = view->connected;
        status.playing = view->ownPlayer != 0;
        status.mismatch = view->mismatch.reason;
        status.ended = view->ended;
        status.endReason = view->endReason;
    }
    if (const auto* controls = world.Resource<ClientControls>()) status.captured = controls->controls.Captured();
    if (world.Types().ResourceIdOf<ClientHud>()) {
        if (const auto* hud = world.Resource<ClientHud>()) {
            if (const auto text = hud->texts.find(kStatusText); text != hud->texts.end()) status.hudStatus = text->second.text;
        }
    }
    if (world.Types().ResourceIdOf<GameReadiness>()) {
        if (const auto* readiness = world.Resource<GameReadiness>()) {
            status.ready = readiness->ready;
            status.progress = readiness->progress;
        }
    }
    if (const auto* view = world.Resource<ClientView>()) status.started = view->started;
    return status;
}

} // namespace object_fps_pvp::client
