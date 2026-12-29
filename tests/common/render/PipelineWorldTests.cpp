// The render World reading a source World (docs/architecture/target/v2/render.zh-Hant.md sections 5 and 7, RD-5 to
// RD-7): render_world's extract schedule, camera_render's ExtractCameras, sprite_render's ExtractSprites2d and
// Queue2dPasses, in a Product of two Worlds ("Game" with transform, camera, world_asset, world_render; "Render" with
// extractFrom "Game"). A recorder System in the Submit stage stands where sdl_gpu's GPUSubmit stands. Tags "[re-...]"
// are the mutants' expectations.
#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <memory>
#include <optional>
#include <ostream>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "engine/camera/Camera.hpp"
#include "engine/camera/CameraModule.hpp"
#include "engine/camera_render/CameraRenderModule.hpp"
#include "engine/entity_ids/EntityIdsModule.hpp"
#include "engine/image/ImageData.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/render/RenderShaders.hpp"
#include "engine/render/Compose.hpp"
#include "engine/render/Drawables.hpp"
#include "engine/render/Lights.hpp"
#include "engine/render/StandardMaterial.hpp"
#include "engine/render/Pipeline2d.hpp"
#include "engine/render/Pipeline3d.hpp"
#include "engine/render/RenderMeshes.hpp"
#include "engine/render/RenderCommands.hpp"
#include "engine/render/RenderTargetCache.hpp"
#include "engine/render/RenderTextures.hpp"
#include "engine/render_world/RenderWorldModule.hpp"
#include "engine/sprite_render/SpriteRenderModule.hpp"
#include "engine/transform/Transform.hpp"
#include "engine/transform/TransformModule.hpp"
#include "engine/world_asset/WorldAssetModule.hpp"
#include "engine/visibility/VisibilityModule.hpp"
#include "engine/world_render/WorldRenderModule.hpp"
#include "engine/render/RenderTargets.hpp"
#include "engine/image/PngLoader.hpp"
#include "engine/mesh_render/MeshRenderModule.hpp"
#include "engine/model/FbxLoader.hpp"
#include "engine/render/MaterialLoader.hpp"
#include "engine/render/ShaderLoader.hpp"
#include "engine/world_asset/AssetRequests.hpp"

#include "Receipts.hpp"
#include "ShaderFileBytes.hpp"
#include "engine/os/Files.hpp"
#include "StoreSupport.hpp"
#include "WorldAssetSupport.hpp"

#include <cstring>
#include <fstream>
#include <thread>
#include <chrono>
#include <iterator>
#include "OrderName.hpp"

using GYO::Test::OrderName;

namespace C = GYO::Engine::Camera;
namespace I = GYO::Engine::Image;
namespace K = GYO::Kernel;
namespace M = GYO::Engine::Math;
namespace O = GYO::Engine::Orchestration;
namespace R = GYO::Engine::Render;
namespace RW = GYO::Engine::RenderWorld;
namespace T = GYO::Engine::Transform;

namespace {

// What the backend would see at Submit, frame by frame.
// all: every pass; clears: the whole-target clears camera_render composed (a Pass2D with a clear); passes: the other
// 2D passes (a camera's content, a later camera's viewport clear).
struct Seen {
    std::vector<R::RenderPass> all;
    std::vector<R::TextureId> retained;
    std::vector<R::Color8> clears;
    std::vector<R::Pass2D> passes;
    std::vector<R::TextureOp> asks;
    std::vector<R::MeshOp> meshAsks;
};
std::vector<Seen> seen;
std::vector<std::string> trail;
// The frames the backend does not get done (a failed upload or submission): FailFrames empties their receipt.
std::vector<std::size_t> failedFrames;
std::size_t submitted = 0;

// At Submit: records what the backend sees.
K::SystemResult Record(K::Res<R::RenderCommands> commands, K::Res<R::RenderTextures> textures, K::Res<R::RenderMeshes> meshes) {
    Seen s;
    s.all = commands->passes;
    s.retained = commands->retained;
    for (const R::RenderPass& pass : commands->passes) {
        const auto* p2 = std::get_if<R::Pass2D>(&pass);
        if (p2 == nullptr) continue;
        if (p2->clear) {
            s.clears.push_back(*p2->clear);
        } else {
            s.passes.push_back(*p2);
        }
    }
    s.asks.assign(textures->Pending().begin(), textures->Pending().end());
    s.meshAsks.assign(meshes->Pending().begin(), meshes->Pending().end());
    seen.push_back(std::move(s));
    return {};
}
// At Submit, after the backend (GYO::Test::AllDoneBackend): a failed frame's receipt has nothing done.
K::SystemResult FailFrames(K::ResMut<R::RenderFrameReceipt> receipt) {
    if (std::find(failedFrames.begin(), failedFrames.end(), submitted) != failedFrames.end()) receipt.Get().Clear();
    ++submitted;
    return {};
}
K::SystemResult MarkExtract(K::Res<R::ExtractedCameras>) {
    trail.push_back("extract");
    return {};
}
K::SystemResult MarkFirst(K::Res<R::ExtractedCameras>) {
    trail.push_back("first");
    return {};
}

K::SystemOptions In(std::string name, std::string schedule, std::string_view stage) {
    K::SystemOptions o;
    o.name = std::move(name);
    K::Mount m;
    m.schedule = std::move(schedule);
    m.stage = std::string(stage);
    o.mounts.push_back(std::move(m));
    return o;
}

O::RegisterRow Row(std::string name, bool library, std::vector<std::string> depends = {}) {
    O::RegisterRow row;
    row.name = std::move(name);
    row.kind = O::UnitKind::Module;
    row.libraryOnly = library;
    row.defaultOn = !library;
    row.depends = std::move(depends);
    return row;
}

template <class M>
void Add(O::RegisteredUnits& units, std::string name, std::vector<std::string> depends = {}) {
    units.rows.push_back(Row(name, false, std::move(depends)));
    units.modules.push_back({std::move(name), std::make_unique<M>()});
}

O::RegisteredUnits Units() {
    O::RegisteredUnits units;
    units.rows.push_back(Row("render", true));
    Add<GYO::Engine::EntityIds::EntityIdsModule>(units, "entity_ids");
    Add<GYO::Engine::WorldAsset::WorldAssetModule>(units, "world_asset");
    Add<T::TransformModule>(units, "transform");
    Add<C::CameraModule>(units, "camera", {"transform"});
    Add<GYO::Engine::WorldRender::WorldRenderModule>(units, "world_render", {"render"});
    Add<RW::RenderWorldModule>(units, "render_world", {"render"});
    Add<GYO::Engine::CameraRender::CameraRenderModule>(units, "camera_render", {"render", "render_world"});
    Add<GYO::Engine::SpriteRender::SpriteRenderModule>(units, "sprite_render", {"render", "render_world", "camera_render"});
    Add<GYO::Engine::MeshRender::MeshRenderModule>(units, "mesh_render", {"render", "render_world", "camera_render"});
    Add<GYO::Engine::Visibility::VisibilityModule>(units, "visibility", {"render", "transform", "camera"});
    return units;
}

O::WorldDescription Game(std::vector<std::string> more = {}) {
    O::WorldDescription w;
    w.name = "Game";
    w.units = {"entity_ids", "world_asset", "transform", "camera", "world_render"};
    for (std::string& unit : more) w.units.push_back(std::move(unit));
    return w;
}

// The render World's backend for these tests: it gets every frame done but the failed ones; Record sees each frame.
void Backend(K::Registrar& r) {
    r.AddSystem<&Record>(In("TestRecord", "Main", RW::kSubmitStage));
    GYO::Test::AddAllDoneBackend(r, "Main");
    K::SystemOptions fail = In("TestFailFrames", "Main", RW::kSubmitStage);
    fail.mounts[0].after = {GYO::Test::AllDoneBackendSystem{}};
    r.AddSystem<&FailFrames>(std::move(fail));
}

O::WorldDescription Render(std::vector<std::string> units = {"entity_ids", "render_world", "camera_render", "sprite_render"}) {
    O::WorldDescription w;
    w.name = "Render";
    w.units = std::move(units);
    w.extractFrom = "Game";
    w.build = [](O::WorldSetup& s) { Backend(s.Registrar()); };
    return w;
}

std::unique_ptr<O::Product> Make(O::WorldDescription render = Render(), const GYO::Engine::WorldAsset::AssetOptions* assets = nullptr,
                                 O::WorldDescription game = Game()) {
    seen.clear();
    trail.clear();
    failedFrames.clear();
    submitted = 0;
    O::ProductDescription d;
    d.name = "draws";
    if (assets != nullptr) d.options.Set(*assets);
    d.worlds.push_back(std::move(game));
    d.worlds.push_back(std::move(render));
    auto built = O::Product::Build(std::move(d), Units());
    REQUIRE_MESSAGE(static_cast<bool>(built), (built ? std::string() : built.error().detail));
    return std::move(*built);
}

K::World& GameOf(O::Product& p) { return p.World("Game").GetWorld(); }

void Frames(O::Product& p, int count = 1) {
    for (int i = 0; i < count; ++i) {
        auto ran = p.RunFrame();
        REQUIRE_MESSAGE(static_cast<bool>(ran), (ran ? std::string() : ran.error().message + "\n" + ran.error().detail));
    }
}

void Place(K::World& world, const K::EntityId id, const float x, const float y, const float z) {
    T::Transform t;
    t.translation = {x, y, z};
    world.Insert(id, t);
    world.Insert(id, T::GlobalTransform{T::ToMatrix(t)});
}

// A 2D camera showing 1280 x 720 units letterboxed into a 2560 x 1600 window (viewport (0, 80) 2560 x 1440).
void Camera2dAt(K::World& world, const K::EntityId id, const std::int32_t order = 0) {
    C::OrthographicProjection o = C::OrthographicProjection::Default2d();
    o.scalingMode = C::ScalingFixed{1280.0F, 720.0F};
    C::Camera camera;
    camera.order = order;
    world.Insert(id, camera);
    world.Insert(id, C::Camera2d{});
    world.Insert(id, C::CameraTarget{});
    world.Insert(id, C::Projection{o});
    world.Insert(id, C::ComputedCamera{});
    world.Insert(id, C::CameraView{});
    world.Insert(id, C::Letterbox{1280.0F, 720.0F});
    Place(world, id, 0.0F, 0.0F, 0.0F);
}

std::shared_ptr<const I::ImageData> Picture() {
    return std::make_shared<const I::ImageData>(2, 2, I::ColorSpace::Srgb, std::vector<std::uint8_t>(16, 200));
}

std::size_t Count(const std::vector<R::TextureOp>& asks, std::size_t index) {
    std::size_t n = 0;
    for (const R::TextureOp& op : asks) n += op.index() == index ? 1 : 0;
    return n;
}

} // namespace

TEST_CASE("render_extract: render_world puts the extract schedule before Main only in a World with extractFrom") {
    seen.clear();
    trail.clear();
    failedFrames.clear();
    submitted = 0;
    O::ProductDescription d;
    d.name = "draws";
    d.worlds.push_back(Game());
    O::WorldDescription render = Render({"entity_ids", "render_world", "camera_render"});
    render.build = [](O::WorldSetup& s) {
        s.Registrar().AddSystem<&MarkExtract>(In("TestExtract", std::string(RW::kExtractSchedule), RW::kExtractSchedule));
        s.Registrar().AddSystem<&MarkFirst>(In("TestFirst", "Main", O::DefaultSchedules::first));
    };
    d.worlds.push_back(std::move(render));
    O::WorldDescription alone;
    alone.name = "Alone";
    alone.units = {"entity_ids", "render_world"};
    alone.build = [](O::WorldSetup& s) {
        const auto& frame = s.Frame().Names();
        CHECK_MESSAGE(std::find(frame.begin(), frame.end(), std::string(RW::kExtractSchedule)) == frame.end(),
                      "[re-no-extract-without-source] no extract schedule without extractFrom");
    };
    d.worlds.push_back(std::move(alone));
    auto built = O::Product::Build(std::move(d), Units());
    REQUIRE_MESSAGE(static_cast<bool>(built), (built ? std::string() : built.error().detail));
    Frames(**built, 2);
    REQUIRE(trail.size() == 4);
    CHECK_MESSAGE((trail[0] == "extract" && trail[1] == "first" && trail[2] == "extract"), "[re-extract-before-main] extract, then Main");
}

TEST_CASE("render_extract: a render World of render_world alone extracts from a source without cameras or drawables") {
    // KeepTool's shape (SDL declaration section 10.1, R2b: "回頭驗 KeepTool"): no camera_render, no R-E4.
    seen.clear();
    O::ProductDescription d;
    d.name = "tool";
    O::WorldDescription document;
    document.name = "Game";
    document.units = {"entity_ids"};
    d.worlds.push_back(std::move(document));
    d.worlds.push_back(Render({"entity_ids", "render_world"}));
    auto built = O::Product::Build(std::move(d), Units());
    CHECK_MESSAGE(static_cast<bool>(built), "[re-keeptool] " << (built ? std::string() : built.error().detail));
}

TEST_CASE("render_extract: a 2D camera's pass draws the source's sprites and shapes back to front, letterboxed") {
    auto p = Make();
    K::World& game = GameOf(*p);
    game.ResourceMut<C::CameraTargetSizes>()->Set(C::CameraTarget{0}, C::TargetSize{{2560, 1600}, 1.0F});
    Camera2dAt(game, 1);
    R::Sprite sprite;
    sprite.image = Picture();
    game.Insert(2, sprite);
    Place(game, 2, 0.0F, 0.0F, 1.0F);
    R::Shape2d ribbon;
    ribbon.topology = R::Topology::TriangleStrip;
    ribbon.vertices = {{{0, 0}, {}, {255, 0, 0, 255}}, {{0, 10}, {}, {255, 0, 0, 255}}, {{10, 0}, {}, {255, 0, 0, 255}},
                       {{10, 10}, {}, {255, 0, 0, 255}}};
    game.Insert(3, ribbon);
    Place(game, 3, 0.0F, 0.0F, 0.0F);
    // The target size is there before frame 1: the source computes the camera in its PostUpdate and the render World
    // extracts it in the same frame.
    Frames(*p, 2);
    REQUIRE(seen.size() == 2);
    CHECK_MESSAGE(seen[0].passes.size() == 1, "[re-same-frame] the first frame already draws");
    REQUIRE(seen[1].passes.size() == 1);
    const R::Pass2D& pass = seen[1].passes[0];
    CHECK_MESSAGE((pass.viewport == R::PixelRect{0, 80, 2560, 1440}), "[re-viewport] the camera's letterbox viewport");
    CHECK_MESSAGE((seen[1].clears.size() == 1 && seen[1].clears[0] == R::Color8{0, 0, 0, 255}), "[re-clear-default] the source's ClearColor (black)");
    CHECK_MESSAGE((seen[1].all.size() == 2 && std::holds_alternative<R::Pass2D>(seen[1].all[0]) &&
                   std::get<R::Pass2D>(seen[1].all[0]).clear.has_value()),
                  "[re-clear-first] the camera's clear comes before its pass");
    REQUIRE(pass.draws.size() == 2);
    CHECK_MESSAGE(pass.draws[0].texture.value == 0, "[re-z-order] the shape (z 0) before the sprite (z 1)");
    CHECK_MESSAGE(pass.draws[0].indexCount == 6, "[re-strip] the strip's two triangles");
    CHECK_MESSAGE(pass.draws[1].texture.value != 0, "[re-sprite-texture] the sprite's picture");
    CHECK_MESSAGE(Count(seen[0].asks, 0) + Count(seen[1].asks, 0) == 1, "[re-texture-once] the picture is made once");
}

namespace {
// In the source World's Last (after its cameras are computed), from the frame after the flag is set: lets the target go.
C::CameraTarget releaseLate{};
bool releaseNow = false;
K::SystemResult ReleaseLate(K::ResMut<R::RenderTargets> targets) {
    if (releaseNow && targets.Read().Find(releaseLate) != nullptr) targets.Get().Release(releaseLate);
    return {};
}
std::size_t PassesOn(const std::vector<R::RenderPass>& passes, const std::optional<R::TextureId> target) {
    std::size_t n = 0;
    for (const R::RenderPass& pass : passes) n += R::TargetOf(pass) == target ? 1 : 0;
    return n;
}
std::vector<R::TextureId> TargetsMade(const std::vector<R::TextureOp>& asks) {
    std::vector<R::TextureId> made;
    for (const R::TextureOp& op : asks) {
        if (const auto* t = std::get_if<R::TextureTargetCreate>(&op)) made.push_back(t->id);
    }
    return made;
}
bool Released(const std::vector<R::TextureOp>& asks, const R::TextureId id) {
    for (const R::TextureOp& op : asks) {
        if (const auto* r = std::get_if<R::TextureRelease>(&op); r != nullptr && r->id == id) return true;
    }
    return false;
}
} // namespace

TEST_CASE("render_extract: a camera on a source render target computes with its size and draws on the render World's target for it") {
    releaseNow = false;
    O::WorldDescription game = Game();
    game.build = [](O::WorldSetup& s) { s.Registrar().AddSystem<&ReleaseLate>(In("TestReleaseLate", "Main", O::DefaultSchedules::last)); };
    auto p = Make(Render(), nullptr, std::move(game));
    K::World& source = GameOf(*p);
    source.ResourceMut<C::CameraTargetSizes>()->Set(C::kMainTarget, C::TargetSize{{2560, 1600}, 2.0F});
    R::RenderTargets& targets = *source.ResourceMut<R::RenderTargets>();
    // A target made and let go first: the source's ids (2, 3, 4) are not the render World's (1, 2, 3).
    targets.Release(targets.Create(R::SourceTargetDesc{}));
    const C::CameraTarget minimap = targets.Create(R::SourceTargetDesc{R::TargetSize{64, 32}});
    const C::CameraTarget hdr = targets.Create(R::SourceTargetDesc{});
    releaseLate = targets.Create(R::SourceTargetDesc{minimap});
    Camera2dAt(source, 1);
    source.Insert(1, minimap);
    source.Remove<C::Letterbox>(1);
    Camera2dAt(source, 2, 1);
    source.Insert(2, hdr);
    Camera2dAt(source, 3, 2);
    source.Insert(3, releaseLate);
    source.Remove<C::Letterbox>(3);
    Frames(*p, 2);
    // world_render copies the sizes (CM-5) before CameraUpdate: the cameras on targets compute in the same frame.
    const C::TargetSize* fixed = source.Resource<C::CameraTargetSizes>()->Find(minimap);
    REQUIRE_MESSAGE(fixed != nullptr, "[wr-target-size] the fixed target's size is in CameraTargetSizes");
    CHECK_MESSAGE((fixed->physicalSize == GYO::Engine::Math::Vec2i{64, 32} && fixed->scaleFactor == 1.0F), "[wr-target-size] 64 x 32, scale 1");
    const C::TargetSize* follows = source.Resource<C::CameraTargetSizes>()->Find(hdr);
    REQUIRE_MESSAGE(follows != nullptr, "[wr-target-size-follows] the following target's size is in CameraTargetSizes");
    CHECK_MESSAGE((follows->physicalSize == GYO::Engine::Math::Vec2i{2560, 1600} && follows->scaleFactor == 2.0F), "[wr-target-size-follows] the window's");
    const C::TargetSize* followsMinimap = source.Resource<C::CameraTargetSizes>()->Find(releaseLate);
    REQUIRE_MESSAGE(followsMinimap != nullptr, "[wr-target-size-follows-other] a target following another has its size");
    CHECK_MESSAGE(followsMinimap->physicalSize == (GYO::Engine::Math::Vec2i{64, 32}), "[wr-target-size-follows-other] the minimap's");
    CHECK_MESSAGE(source.Get<C::ComputedCamera>(1)->viewport.size == (GYO::Engine::Math::Vec2i{64, 32}), "[wr-target-camera] the camera on it computes with its size");
    // The render World made a render target for each and the cameras' passes go to them.
    REQUIRE(seen.size() == 2);
    const std::vector<R::TextureId> made = TargetsMade(seen[0].asks);
    REQUIRE_MESSAGE(made.size() == 3, "[re-target-made] one render target for each source target, in the first frame");
    CHECK_MESSAGE(PassesOn(seen[0].all, made[0]) > 0, "[wr-target-same-frame] the sizes are copied before CameraUpdate: the camera draws in the first frame");
    CHECK_MESSAGE(TargetsMade(seen[1].asks).empty(), "[re-target-kept] not made again the next frame");
    CHECK_MESSAGE((PassesOn(seen[1].all, made[0]) > 0 && PassesOn(seen[1].all, made[1]) > 0 && PassesOn(seen[1].all, made[2]) > 0),
                  "[re-target-pass] each camera draws on the render target made for its source target");
    CHECK_MESSAGE(PassesOn(seen[1].all, std::nullopt) == 0, "[re-target-not-main] no camera draws on the main target");

    // The source lets the third target go in its Last, after its camera was computed: the render World lets its target
    // go and does not extract the camera (nothing to draw on), the main target included.
    releaseNow = true;
    Frames(*p);
    REQUIRE(seen.size() == 3);
    CHECK_MESSAGE(Released(seen[2].asks, made[2]), "[re-target-released] the render World lets its target for it go");
    CHECK_MESSAGE((PassesOn(seen[2].all, made[2]) == 0 && PassesOn(seen[2].all, std::nullopt) == 0),
                  "[re-target-none] a camera whose target the source let go is not drawn");

    // The window grows: the following target's copy follows. The source lets the minimap go: its size and target go.
    source.ResourceMut<C::CameraTargetSizes>()->Set(C::kMainTarget, C::TargetSize{{1280, 800}, 1.0F});
    source.ResourceMut<R::RenderTargets>()->Release(minimap);
    Frames(*p);
    CHECK_MESSAGE(source.Resource<C::CameraTargetSizes>()->Find(hdr)->physicalSize == (GYO::Engine::Math::Vec2i{1280, 800}),
                  "[wr-target-size-follows] a new window size reaches the following target's copy");
    CHECK_MESSAGE((source.Resource<C::CameraTargetSizes>()->Find(minimap) == nullptr &&
                   source.Resource<C::CameraTargetSizes>()->Find(releaseLate) == nullptr),
                  "[wr-target-size-removed] a released target's size goes");
    REQUIRE(seen.size() == 4);
    CHECK_MESSAGE(Released(seen[3].asks, made[0]), "[re-target-released] the render World lets its target for it go");
}

namespace {

bool Retains(const Seen& frame, const R::TextureId target) {
    return std::find(frame.retained.begin(), frame.retained.end(), target) != frame.retained.end();
}

} // namespace

TEST_CASE("render_extract: a camera that does not update leaves its target retained; a target without a picture is drawn") {
    auto p = Make();
    K::World& source = GameOf(*p);
    source.ResourceMut<C::CameraTargetSizes>()->Set(C::kMainTarget, C::TargetSize{{640, 360}, 1.0F});
    R::RenderTargets& targets = *source.ResourceMut<R::RenderTargets>();
    // A monitor following the window's size, its camera Disabled from the start.
    const C::CameraTarget monitor = targets.Create(R::SourceTargetDesc{});
    Camera2dAt(source, 1);
    source.Insert(1, monitor);
    source.Remove<C::Letterbox>(1);
    source.Insert(1, R::TargetUpdate{R::TargetUpdate::Mode::Disabled});
    Frames(*p);
    const std::vector<R::TextureId> made = TargetsMade(seen[0].asks);
    REQUIRE(made.size() == 1);
    const R::TextureId screen = made[0];
    CHECK_MESSAGE((PassesOn(seen[0].all, screen) > 0 && !Retains(seen[0], screen)), "[re-update-first-drawn] a target with no picture is drawn, Disabled or not");
    Frames(*p);
    CHECK_MESSAGE((Retains(seen[1], screen) && PassesOn(seen[1].all, screen) == 0), "[re-update-reused] then it is retained, nothing drawn on it");
    // The window grows: the monitor follows it, is made again and has no picture: drawn this frame (the forced draw).
    source.ResourceMut<C::CameraTargetSizes>()->Set(C::kMainTarget, C::TargetSize{{1280, 720}, 1.0F});
    Frames(*p);
    CHECK_MESSAGE((!Retains(seen[2], screen) && PassesOn(seen[2].all, screen) > 0), "[re-update-resized-drawn] made again at the new size: drawn, not retained");
    Frames(*p);
    CHECK_MESSAGE(Retains(seen[3], screen), "[re-update-reused-again] and retained after that");
    // Once: drawn in the frame it is seen, Disabled from the next one.
    source.Insert(1, R::TargetUpdate{R::TargetUpdate::Mode::Once});
    Frames(*p);
    CHECK_MESSAGE((!Retains(seen[4], screen) && PassesOn(seen[4].all, screen) > 0), "[re-update-once-drawn] Once draws");
    Frames(*p);
    CHECK_MESSAGE(Retains(seen[5], screen), "[re-update-once-then-disabled] then it is Disabled");
    CHECK_MESSAGE(source.Get<R::TargetUpdate>(1)->mode == R::TargetUpdate::Mode::Disabled, "[wr-update-once-settled] world_render set it Disabled");
    // An inactive camera does not draw either: its target, with its picture, is retained (as Bevy's is_active false
    // leaves its image as it is).
    source.Insert(1, R::TargetUpdate{R::TargetUpdate::Mode::Always});
    source.GetMut<C::Camera>(1)->active = false;
    Frames(*p);
    CHECK_MESSAGE((Retains(seen[6], screen) && PassesOn(seen[6].all, screen) == 0), "[re-update-inactive-retained] an inactive camera's target is retained");
}

TEST_CASE("render_extract: a frame the backend did not get done leaves no picture: the camera that does not update draws again") {
    auto p = Make();
    K::World& source = GameOf(*p);
    source.ResourceMut<C::CameraTargetSizes>()->Set(C::kMainTarget, C::TargetSize{{640, 360}, 1.0F});
    const C::CameraTarget monitor = source.ResourceMut<R::RenderTargets>()->Create(R::SourceTargetDesc{R::TargetSize{64, 32}});
    Camera2dAt(source, 1);
    source.Insert(1, monitor);
    source.Remove<C::Letterbox>(1);
    source.Insert(1, R::TargetUpdate{R::TargetUpdate::Mode::Disabled});
    // The first frame draws on the target (it has no picture) but the backend does not get it done.
    failedFrames = {0};
    Frames(*p, 3);
    const R::TextureId screen = TargetsMade(seen[0].asks).at(0);
    CHECK_MESSAGE((PassesOn(seen[0].all, screen) > 0 && PassesOn(seen[1].all, screen) > 0 && !Retains(seen[1], screen)),
                  "[re-receipt-failed-drawn-again] the failed frame left no picture: drawn again, not retained");
    CHECK_MESSAGE((Retains(seen[2], screen) && PassesOn(seen[2].all, screen) == 0), "[re-receipt-retained-after] then retained");
}

TEST_CASE("render_extract: an inactive camera's target after a frame the backend did not get done is retained, as the program drew it") {
    // H1: the program drew on it; the GPU did not get it. The camera, inactive, cannot draw it again: its target
    // stands as drawn (the backend skips what samples a picture it does not have, and counts it).
    auto p = Make();
    K::World& source = GameOf(*p);
    source.ResourceMut<C::CameraTargetSizes>()->Set(C::kMainTarget, C::TargetSize{{640, 360}, 1.0F});
    const C::CameraTarget monitor = source.ResourceMut<R::RenderTargets>()->Create(R::SourceTargetDesc{R::TargetSize{64, 32}});
    Camera2dAt(source, 1);
    source.Insert(1, monitor);
    source.Remove<C::Letterbox>(1);
    failedFrames = {0};
    Frames(*p);
    source.GetMut<C::Camera>(1)->active = false;
    Frames(*p);
    const R::TextureId screen = TargetsMade(seen[0].asks).at(0);
    CHECK_MESSAGE((PassesOn(seen[0].all, screen) > 0 && Retains(seen[1], screen) && PassesOn(seen[1].all, screen) == 0),
                  "[re-receipt-inactive-retained] retained, not a target nobody drew");
}

TEST_CASE("render_extract: a target two cameras draw is drawn when one of them draws; retained when neither does") {
    auto p = Make();
    K::World& source = GameOf(*p);
    source.ResourceMut<C::CameraTargetSizes>()->Set(C::kMainTarget, C::TargetSize{{640, 360}, 1.0F});
    const C::CameraTarget monitor = source.ResourceMut<R::RenderTargets>()->Create(R::SourceTargetDesc{R::TargetSize{64, 32}});
    // The background (Always) and the writing over it (Disabled) on one target.
    for (const K::EntityId id : {K::EntityId{1}, K::EntityId{2}}) {
        Camera2dAt(source, id, static_cast<std::int32_t>(id));
        source.Insert(id, monitor);
        source.Remove<C::Letterbox>(id);
    }
    source.Insert(2, R::TargetUpdate{R::TargetUpdate::Mode::Disabled});
    Frames(*p, 2);
    const R::TextureId screen = TargetsMade(seen[0].asks).at(0);
    // The first frame both draw (no picture yet); the second, the Always one draws, so the Disabled one draws too.
    CHECK_MESSAGE((!Retains(seen[1], screen) && PassesOn(seen[0].all, screen) > 0 && PassesOn(seen[1].all, screen) == PassesOn(seen[0].all, screen)),
                  "[re-update-shared-drawn] one camera draws the target: both draw, nothing retained");
    source.Insert(1, R::TargetUpdate{R::TargetUpdate::Mode::Disabled});
    Frames(*p);
    CHECK_MESSAGE((Retains(seen[2], screen) && PassesOn(seen[2].all, screen) == 0), "[re-update-shared-retained] neither draws: retained once");
    CHECK_MESSAGE(std::count(seen[2].retained.begin(), seen[2].retained.end(), screen) == 1, "[re-update-shared-once] one retain for the target");
}

TEST_CASE("render_extract: a HUD camera on another layer draws after, without clearing; a gone entity is not drawn") {
    auto p = Make();
    K::World& game = GameOf(*p);
    game.ResourceMut<C::CameraTargetSizes>()->Set(C::CameraTarget{0}, C::TargetSize{{1280, 720}, 1.0F});
    Camera2dAt(game, 1);
    Camera2dAt(game, 4, 1);
    game.Insert(4, R::ClearColorConfig{R::ClearColorConfig::Mode::None, {}});
    game.Insert(4, R::RenderLayers{2});
    R::Sprite world;
    world.image = Picture();
    game.Insert(2, world);
    Place(game, 2, 0.0F, 0.0F, 0.0F);
    R::Sprite hud;
    hud.customSize = GYO::Engine::Math::Vec2{10.0F, 10.0F};
    game.Insert(3, hud);
    game.Insert(3, R::RenderLayers{2});
    Place(game, 3, 0.0F, 0.0F, 0.0F);
    Frames(*p, 2);
    // The world camera's clear, its pass, then the HUD camera's pass (no clear of its own).
    const std::vector<R::RenderPass>& all = seen.back().all;
    const auto pass2d = [&](std::size_t i) { return i < all.size() ? std::get_if<R::Pass2D>(&all[i]) : nullptr; };
    CHECK_MESSAGE((all.size() == 3 && pass2d(0) != nullptr && pass2d(0)->clear.has_value() && pass2d(1) != nullptr &&
                   pass2d(1)->draws.size() == 1 && pass2d(1)->draws[0].texture.value != 0),
                  "[re-camera-order] the world camera first, with its sprite");
    CHECK_MESSAGE((all.size() == 3 && pass2d(2) != nullptr && !pass2d(2)->clear.has_value() && pass2d(2)->draws.size() == 1 &&
                   pass2d(2)->draws[0].texture.value == 0),
                  "[re-hud] the HUD camera second, no clear, only its layer");
    REQUIRE(seen.back().passes.size() == 2);
    game.Remove<R::Sprite>(2);
    Frames(*p);
    CHECK_MESSAGE(seen.back().passes[0].draws.empty(), "[re-gone] a sprite taken away is not drawn");
    // The frame no drawable showed it lets it go at its end: the next frame's backend sees the release.
    Frames(*p);
    CHECK_MESSAGE(Count(seen.back().asks, 2) == 1, "[re-held-released] its held picture's texture is let go");
}

TEST_CASE("render_extract: no target size, an inactive camera or no GlobalTransform: no pass") {
    auto p = Make();
    K::World& game = GameOf(*p);
    Camera2dAt(game, 1);
    Frames(*p, 2);
    CHECK_MESSAGE(seen.back().passes.empty(), "[re-no-size] a camera without a target size draws nothing");
    game.ResourceMut<C::CameraTargetSizes>()->Set(C::CameraTarget{0}, C::TargetSize{{1280, 720}, 1.0F});
    C::Camera off;
    off.active = false;
    game.Insert(1, off);
    Frames(*p, 2);
    CHECK_MESSAGE(seen.back().passes.empty(), "[re-inactive] an inactive camera draws nothing");
    game.Insert(1, C::Camera{});
    Frames(*p);
    CHECK(seen.back().passes.size() == 1);
}

TEST_CASE("render_extract: a shape given new vertices each frame draws only this frame's; a resize moves the letterbox") {
    auto p = Make();
    K::World& game = GameOf(*p);
    game.ResourceMut<C::CameraTargetSizes>()->Set(C::CameraTarget{0}, C::TargetSize{{2560, 1600}, 1.0F});
    Camera2dAt(game, 1);
    Place(game, 2, 0.0F, 0.0F, 0.0F);
    for (std::size_t n = 3; n <= 6; ++n) {
        R::Shape2d ribbon;
        ribbon.topology = R::Topology::TriangleStrip;
        for (std::size_t i = 0; i < n; ++i) ribbon.vertices.push_back({{static_cast<float>(i), static_cast<float>(i % 2)}, {}, {}});
        game.Insert(2, ribbon);
        Frames(*p);
        REQUIRE(seen.back().passes.size() == 1);
        CHECK_MESSAGE((seen.back().passes[0].vertices.size() == n && seen.back().passes[0].indices.size() == (n - 2) * 3),
                      "[re-dynamic] frame with " << n << " vertices drew " << seen.back().passes[0].vertices.size());
    }
    game.ResourceMut<C::CameraTargetSizes>()->Set(C::CameraTarget{0}, C::TargetSize{{1000, 720}, 1.0F});
    Frames(*p);
    // 1000 x 720 is narrower than 16:9: full width, height round(1000 * 9 / 16) = 563 (562.5 rounded), bars of 78 and 79.
    CHECK_MESSAGE((seen.back().passes[0].viewport == R::PixelRect{0, 78, 1000, 563}), "[re-resize] the letterbox follows the window");
}

TEST_CASE("render_extract: a split screen's second camera clears its own half, not the first camera's") {
    auto p = Make();
    K::World& game = GameOf(*p);
    game.ResourceMut<C::CameraTargetSizes>()->Set(C::CameraTarget{0}, C::TargetSize{{2560, 1600}, 1.0F});
    Camera2dAt(game, 1);
    Camera2dAt(game, 2, 1);
    C::Camera left;
    left.viewport = C::Viewport{{0, 0}, {1280, 1600}};
    game.Insert(1, left);
    C::Camera right;
    right.order = 1;
    right.viewport = C::Viewport{{1280, 0}, {1280, 1600}};
    game.Insert(2, right);
    Frames(*p);
    // The first camera's clear, its pass, the second camera's viewport clear, its pass.
    REQUIRE(seen.back().all.size() == 4);
    const auto* a = std::get_if<R::Pass2D>(&seen.back().all[0]);
    const auto* b = std::get_if<R::Pass2D>(&seen.back().all[2]);
    REQUIRE((a != nullptr && b != nullptr));
    CHECK_MESSAGE(a->clear.has_value(), "[re-split-first] the first camera clears the window");
    CHECK_MESSAGE((!b->clear.has_value() && b->draws.size() == 1 && b->draws[0].blend == R::BlendMode::Opaque &&
                   b->viewport.has_value() && b->viewport->x >= 1280),
                  "[re-split-second] the second camera clears only its viewport");
}

TEST_CASE("render_extract: a sprite of an image asset is skipped until loaded, then drawn in the frame the source sees it") {
    WorldAssetTest::Content content("render-sprite-asset");
    std::ifstream file(GYO_RENDER_TEST_PNG, std::ios::binary);
    REQUIRE(file.good());
    const std::string bytes{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
    content.Add("pic.gradient", "image", "pic/gradient.png", bytes).Write();
    AssetTest::ControlledExecutor executor;
    GYO::Engine::WorldAsset::AssetOptions options;
    options.contentRoot = content.Root();
    options.executor = &executor;
    auto p = Make(Render(), &options);
    const auto* registry = std::as_const(p->Buffer()).Find<GYO::Engine::Asset::AssetLoaderRegistry>();
    REQUIRE(registry != nullptr);
    REQUIRE(static_cast<bool>(registry->Register<I::PngLoader>()));
    K::World& game = GameOf(*p);
    game.ResourceMut<C::CameraTargetSizes>()->Set(C::CameraTarget{0}, C::TargetSize{{1280, 720}, 1.0F});
    Camera2dAt(game, 1);
    R::Sprite sprite;
    sprite.image = game.ResourceMut<GYO::Engine::WorldAsset::AssetRequests>()->Load<I::ImageData>(GYO::Engine::Asset::AssetId("pic.gradient"));
    game.Insert(2, sprite);
    Place(game, 2, 0.0F, 0.0F, 0.0F);
    Frames(*p);
    REQUIRE(seen.back().passes.size() == 1);
    CHECK_MESSAGE(seen.back().passes[0].draws.empty(), "[re-asset-wait] not loaded yet: skipped");
    executor.RunAll();
    Frames(*p);
    REQUIRE(seen.back().passes.size() == 1);
    CHECK_MESSAGE((seen.back().passes[0].draws.size() == 1 && seen.back().passes[0].draws[0].texture.value != 0),
                  "[re-asset-drawn] drawn in the frame the source's view has it");
    CHECK_MESSAGE(Count(seen.back().asks, 0) == 1, "[re-asset-texture] its texture made that frame");
    const auto* made = seen.back().asks.empty() ? nullptr : std::get_if<R::TextureCreate>(&seen.back().asks.front());
    CHECK_MESSAGE((made != nullptr && made->desc.width == 16 && made->desc.height == 8), "[re-asset-size] the picture's pixels");
}

TEST_CASE("render_extract: a 3D camera's mesh, then a HUD camera's sprite: composed in camera order whatever ran first") {
    WorldAssetTest::Content content("render-mesh-asset");
    std::ifstream file(GYO_RENDER_TEST_FBX, std::ios::binary);
    REQUIRE(file.good());
    const std::string bytes{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
    content.Add("model.bar", "model", "model/skinned_bar.fbx", bytes).Write();
    AssetTest::ControlledExecutor executor;
    GYO::Engine::WorldAsset::AssetOptions options;
    options.contentRoot = content.Root();
    options.executor = &executor;
    auto p = Make(Render({"entity_ids", "render_world", "camera_render", "sprite_render", "mesh_render"}), &options);
    const auto* registry = std::as_const(p->Buffer()).Find<GYO::Engine::Asset::AssetLoaderRegistry>();
    REQUIRE(registry != nullptr);
    REQUIRE(static_cast<bool>(registry->Register<GYO::Engine::Model::FbxLoader>()));
    K::World& game = GameOf(*p);
    game.ResourceMut<C::CameraTargetSizes>()->Set(C::CameraTarget{0}, C::TargetSize{{1280, 720}, 1.0F});
    // The HUD camera has the smaller entity id: only the order puts it after the 3D camera.
    Camera2dAt(game, 1, 1);
    game.Insert(1, R::ClearColorConfig{R::ClearColorConfig::Mode::None, {}});
    game.Insert(1, R::RenderLayers{2});
    game.Insert(2, C::Camera{});
    game.Insert(2, C::Camera3d{});
    game.Insert(2, C::CameraTarget{});
    game.Insert(2, C::Projection{C::PerspectiveProjection{}});
    game.Insert(2, C::ComputedCamera{});
    game.Insert(2, C::CameraView{});
    Place(game, 2, 0.0F, 0.0F, -5.0F);
    R::Mesh3d mesh;
    mesh.model = game.ResourceMut<GYO::Engine::WorldAsset::AssetRequests>()->Load<GYO::Engine::Model::ModelData>(GYO::Engine::Asset::AssetId("model.bar"));
    mesh.blend = R::BlendMode::Alpha;
    game.Insert(3, mesh);
    Place(game, 3, 0.0F, 0.0F, 0.0F);
    R::Sprite hud;
    hud.customSize = GYO::Engine::Math::Vec2{10.0F, 10.0F};
    game.Insert(4, hud);
    game.Insert(4, R::RenderLayers{2});
    Place(game, 4, 0.0F, 0.0F, 0.0F);
    Frames(*p);
    executor.RunAll();
    Frames(*p);
    const std::vector<R::RenderPass>& all = seen.back().all;
    REQUIRE(all.size() == 3);
    CHECK_MESSAGE((std::holds_alternative<R::Pass2D>(all[0]) && std::get<R::Pass2D>(all[0]).clear.has_value()), "[re-3d-clear] the 3D camera's clear first");
    const auto* scene = std::get_if<R::Pass3D>(&all[1]);
    REQUIRE_MESSAGE(scene != nullptr, "[re-3d-order] then the 3D camera's pass");
    CHECK_MESSAGE(scene->draws.size() == 1, "[re-3d-mesh] the mesh is drawn");
    CHECK_MESSAGE((scene->draws.size() == 1 && scene->draws[0].blend == R::BlendMode::Alpha && !scene->draws[0].depthWrite),
                  "[re-3d-alpha-no-depth-write] a blended mesh writes no depth unless asked");
    const auto* overlay = std::get_if<R::Pass2D>(&all[2]);
    CHECK_MESSAGE((overlay != nullptr && overlay->draws.size() == 1 && !overlay->clear.has_value()), "[re-3d-hud] the HUD camera's 2D pass last");
}

namespace {

// Queues a full-screen pass into the first camera's PostProcess phase and a depth-only pass as a view of no camera,
// ordered before the pipelines' Systems: what comes out is in the phases' order, not the Systems'.
K::SystemResult QueueEarly(K::ResMut<R::CameraPasses> passes, K::ResMut<R::RenderShaders> shaders) {
    R::CameraPasses& slots = passes.Get();
    if (slots.byCamera.empty()) return {};
    R::PassFullscreen post;
    post.shader = shaders.Get().Named("post");
    slots.byCamera[0][R::CameraPhase::PostProcess].push_back(std::move(post));
    R::PassDepth shadow;
    shadow.target = R::TextureId{99};
    slots.beforeCameras.push_back(std::move(shadow));
    return {};
}

// An author's post-processing pass on the first camera, by its System's place among camera_render's (D declaration 3.10
// point 2): a pass that writes nothing of the camera's pictures (a read of them, as an effect's).
K::SystemResult QueuePost(K::ResMut<R::CameraPasses> passes, K::ResMut<R::RenderShaders> shaders) {
    R::CameraPasses& slots = passes.Get();
    if (slots.byCamera.empty()) return {};
    R::PassFullscreen post;
    post.shader = shaders.Get().Named("post");
    slots.byCamera[0][R::CameraPhase::PostProcess].push_back(std::move(post));
    return {};
}

// An author's read-and-write post-processing pass on the first camera (D declaration 3.10 point 2): it takes a write of
// its pictures (render's TakePostProcessWrite) and writes the whole destination with its own shader; the write it took
// is kept for the case to check.
std::optional<R::PostProcessWrite> authorWrite;
K::SystemResult QueueAuthorWrite(K::ResMut<R::ExtractedCameras> cameras, K::ResMut<R::CameraPasses> passes, K::ResMut<R::RenderShaders> shaders,
                                 K::ResMut<R::CameraPictures> pictures, K::ResMut<R::RenderTextures> textures) {
    authorWrite.reset();
    if (cameras.Get().cameras.empty() || passes.Get().byCamera.empty()) return {};
    authorWrite = R::TakePostProcessWrite(cameras.Get().cameras[0], pictures.Get(), textures.Get());
    if (!authorWrite) return {};
    R::PassFullscreen crt;
    crt.shader = shaders.Get().Named("crt");
    crt.inputs = {authorWrite->source};
    crt.target = authorWrite->destination;
    passes.Get().byCamera[0][R::CameraPhase::PostProcess].push_back(std::move(crt));
    return {};
}

} // namespace

TEST_CASE("render_extract: a pass queued before the pipelines' Systems is composed by its phase; a view of no camera first") {
    O::WorldDescription render = Render({"entity_ids", "render_world", "camera_render", "sprite_render", "mesh_render"});
    render.build = [](O::WorldSetup& s) {
        Backend(s.Registrar());
        K::SystemOptions early = In("TestQueueEarly", "Main", O::DefaultSchedules::update);
        early.mounts[0].before = {GYO::Engine::MeshRender::Queue3dPassesSystem{}, GYO::Engine::SpriteRender::Queue2dPassesSystem{}};
        s.Registrar().AddSystem<&QueueEarly>(std::move(early));
    };
    auto p = Make(std::move(render));
    K::World& game = GameOf(*p);
    game.ResourceMut<C::CameraTargetSizes>()->Set(C::CameraTarget{0}, C::TargetSize{{64, 32}, 1.0F});
    // One camera with both markers: mesh_render's and sprite_render's passes (Queue2dPasses registered first).
    game.Insert(1, C::Camera{});
    game.Insert(1, C::Camera3d{});
    game.Insert(1, C::Camera2d{});
    game.Insert(1, C::CameraTarget{});
    game.Insert(1, C::Projection{C::PerspectiveProjection{}});
    game.Insert(1, C::ComputedCamera{});
    game.Insert(1, C::CameraView{});
    Place(game, 1, 0.0F, 0.0F, -5.0F);
    Frames(*p);
    const std::vector<R::RenderPass>& all = seen.back().all;
    REQUIRE_MESSAGE(all.size() == 5, "[re-phase-all] the view of no camera, the clear, the 3D and 2D passes, the post-processing");
    CHECK_MESSAGE(std::holds_alternative<R::PassDepth>(all[0]), "[re-phase-non-camera-first] the view of no camera first");
    CHECK_MESSAGE((std::holds_alternative<R::Pass2D>(all[1]) && std::get<R::Pass2D>(all[1]).clear.has_value()), "[re-phase-clear] the camera's clear");
    CHECK_MESSAGE(std::holds_alternative<R::Pass3D>(all[2]), "[re-phase-scene] its Opaque phase: mesh_render's pass");
    CHECK_MESSAGE((std::holds_alternative<R::Pass2D>(all[3]) && !std::get<R::Pass2D>(all[3]).clear.has_value()),
                  "[re-phase-2d-after-3d] its Transparent phase: sprite_render's pass, though its System ran first");
    CHECK_MESSAGE(std::holds_alternative<R::PassFullscreen>(all[4]), "[re-phase-post-after] its PostProcess phase after, though queued first");
}

TEST_CASE("render_extract: with the visibility Module a mesh whose box is out of the camera's frustum is not drawn") {
    WorldAssetTest::Content content("render-mesh-visibility");
    std::ifstream file(GYO_RENDER_TEST_FBX, std::ios::binary);
    REQUIRE(file.good());
    const std::string bytes{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
    content.Add("model.bar", "model", "model/skinned_bar.fbx", bytes).Write();
    AssetTest::ControlledExecutor executor;
    GYO::Engine::WorldAsset::AssetOptions options;
    options.contentRoot = content.Root();
    options.executor = &executor;
    auto p = Make(Render({"entity_ids", "render_world", "camera_render", "mesh_render"}), &options, Game({"visibility"}));
    const auto* registry = std::as_const(p->Buffer()).Find<GYO::Engine::Asset::AssetLoaderRegistry>();
    REQUIRE(registry != nullptr);
    REQUIRE(static_cast<bool>(registry->Register<GYO::Engine::Model::FbxLoader>()));
    K::World& game = GameOf(*p);
    game.ResourceMut<C::CameraTargetSizes>()->Set(C::CameraTarget{0}, C::TargetSize{{1280, 720}, 1.0F});
    game.Insert(1, C::Camera{});
    game.Insert(1, C::Camera3d{});
    game.Insert(1, C::CameraTarget{});
    game.Insert(1, C::Projection{C::PerspectiveProjection{}});
    game.Insert(1, C::ComputedCamera{});
    game.Insert(1, C::CameraView{});
    Place(game, 1, 0.0F, 0.0F, -5.0F);
    const auto model = game.ResourceMut<GYO::Engine::WorldAsset::AssetRequests>()->Load<GYO::Engine::Model::ModelData>(
        GYO::Engine::Asset::AssetId("model.bar"));
    const R::Aabb box{{{-1.0F, -1.0F, -1.0F}, {1.0F, 1.0F, 1.0F}}};
    const auto mesh = [&](const K::EntityId id, const float z) {
        R::Mesh3d m;
        m.model = model;
        game.Insert(id, m);
        Place(game, id, 0.0F, 0.0F, z);
    };
    mesh(2, 0.0F);    // in front, with a box: drawn
    game.Insert(2, box);
    mesh(3, -20.0F);  // behind, with a box: left out
    game.Insert(3, box);
    mesh(4, -20.0F);  // behind, with a box and NoFrustumCulling: drawn
    game.Insert(4, box);
    game.Insert(4, R::NoFrustumCulling{});
    mesh(5, -20.0F);  // behind, without a box: drawn (nothing to test)
    Frames(*p);
    executor.RunAll();
    Frames(*p);
    const R::Pass3D* scene = nullptr;
    for (const R::RenderPass& pass : seen.back().all) {
        if (const auto* p3 = std::get_if<R::Pass3D>(&pass)) scene = p3;
    }
    REQUIRE(scene != nullptr);
    CHECK_MESSAGE(scene->instances.size() == 3, "[vs-extract] the mesh behind the camera with a box is left out, the other three drawn");
}

namespace {

// A model the game makes at run time: one node at the origin, one mesh of one triangle (no skin).
std::shared_ptr<const GYO::Engine::Model::ModelData> HeldTriangle(const float size) {
    GYO::Engine::Model::ModelData model;
    model.nodes.push_back(GYO::Engine::Model::Node{});
    GYO::Engine::Model::Mesh mesh;
    mesh.positions = {{0.0F, 0.0F, 0.0F}, {size, 0.0F, 0.0F}, {0.0F, size, 0.0F}};
    mesh.indices = {0, 1, 2};
    model.meshes.push_back(std::move(mesh));
    return std::make_shared<const GYO::Engine::Model::ModelData>(std::move(model));
}

// How many of this frame's mesh asks (what the backend is told at Submit) are of each kind: 0 MeshCreate, 1 MeshRelease.
std::size_t MeshAsks(const std::size_t kind) {
    std::size_t n = 0;
    for (const R::MeshOp& op : seen.back().meshAsks) n += op.index() == kind ? 1 : 0;
    return n;
}

std::size_t Draws3d() {
    std::size_t draws = 0;
    for (const R::RenderPass& pass : seen.back().all) {
        if (const auto* p3 = std::get_if<R::Pass3D>(&pass)) draws += p3->draws.size();
    }
    return draws;
}

} // namespace

TEST_CASE("render_extract: a Mesh3d of a model the author holds is drawn without an asset; its GPU mesh is kept while drawn, let go after") {
    auto p = Make(Render({"entity_ids", "render_world", "camera_render", "mesh_render"}));
    K::World& game = GameOf(*p);
    K::World& render = p->World("Render").GetWorld();
    game.ResourceMut<C::CameraTargetSizes>()->Set(C::CameraTarget{0}, C::TargetSize{{1280, 720}, 1.0F});
    game.Insert(1, C::Camera{});
    game.Insert(1, C::Camera3d{});
    game.Insert(1, C::CameraTarget{});
    game.Insert(1, C::Projection{C::PerspectiveProjection{}});
    game.Insert(1, C::ComputedCamera{});
    game.Insert(1, C::CameraView{});
    Place(game, 1, 0.0F, 0.0F, -5.0F);
    R::Mesh3d mesh;
    mesh.model = HeldTriangle(1.0F);
    game.Insert(2, mesh);
    Place(game, 2, 0.0F, 0.0F, 0.0F);
    const auto kept = [&render] { return render.Resource<R::RenderModelMeshes>()->Count(); };
    const auto live = [&render] { return render.Resource<R::RenderMeshes>()->LiveCount(); };

    Frames(*p, 2);
    CHECK_MESSAGE(Draws3d() == 1, "[mh-held-drawn] a held model is drawn with no asset store");
    CHECK_MESSAGE((kept() == 1 && live() == 1), "[mh-held-kept] its GPU mesh is made once and kept while it is drawn");

    // A new ModelData is a new model: its mesh is made, the old one's let go after the frame.
    mesh.model = HeldTriangle(2.0F);
    game.Insert(2, mesh);
    Frames(*p);
    CHECK_MESSAGE(Draws3d() == 1, "[mh-held-replaced] the new model is drawn");
    CHECK_MESSAGE((kept() == 1 && live() == 1), "[mh-held-let-go] the old model's GPU mesh is let go after the frame");
    CHECK_MESSAGE((MeshAsks(0) == 1 && MeshAsks(1) == 1), "[mh-held-released] the backend is told: the new mesh made, the old one released");

    // No Mesh3d draws it any more: its mesh goes too.
    game.Remove<R::Mesh3d>(2);
    Frames(*p);
    CHECK_MESSAGE((kept() == 0 && live() == 0), "[mh-held-let-go] a held model no Mesh3d draws is let go");
    CHECK_MESSAGE(MeshAsks(1) == 1, "[mh-held-released] the backend is told its mesh is released");
}

TEST_CASE("render_extract: ranges that crossfade go into the pass's table once each, their instances naming them; abrupt ones and none do not; no distance (F2-T3)") {
    // F declaration 2.4 F2-T3, Design Invariant VS-1: the CPU side puts the ranges and indices in, whatever the distance.
    auto p = Make(Render({"entity_ids", "render_world", "camera_render", "mesh_render"}), nullptr, Game({"visibility"}));
    K::World& game = GameOf(*p);
    game.ResourceMut<C::CameraTargetSizes>()->Set(C::CameraTarget{0}, C::TargetSize{{1280, 720}, 1.0F});
    game.Insert(1, C::Camera{});
    game.Insert(1, C::Camera3d{});
    game.Insert(1, C::CameraTarget{});
    game.Insert(1, C::Projection{C::PerspectiveProjection{}});
    game.Insert(1, C::ComputedCamera{});
    game.Insert(1, C::CameraView{});
    Place(game, 1, 0.0F, 0.0F, -5.0F);
    const auto range = [](const float x, const float y, const float z, const float w) {
        R::VisibilityRange r;
        r.startMargin = {x, y};
        r.endMargin = {z, w};
        return r;
    };
    const R::VisibilityRange fadeOut = range(0.0F, 0.0F, 10.0F, 30.0F);
    const R::VisibilityRange fadeIn = range(1.0F, 3.0F, 40.0F, 50.0F);
    const R::VisibilityRange abrupt = range(0.0F, 0.0F, 60.0F, 60.0F);
    R::Mesh3d mesh;
    mesh.model = HeldTriangle(1.0F);
    // One model, one material: entity n at x = n. 2 and 3 share a range; 4 another; 5 an abrupt one; 6 none.
    for (const K::EntityId id : {2U, 3U, 4U, 5U, 6U}) {
        game.Insert(id, mesh);
        Place(game, id, static_cast<float>(id), 0.0F, 0.0F);
    }
    game.Insert(2, fadeOut);
    game.Insert(3, fadeOut);
    game.Insert(4, fadeIn);
    game.Insert(5, abrupt);
    struct Seen {
        std::vector<M::Vec4> ranges;
        // Each entity's instance (by its x): its draw's crossfade and its range's value (none when it does not crossfade).
        std::vector<std::pair<bool, std::optional<M::Vec4>>> byEntity = std::vector<std::pair<bool, std::optional<M::Vec4>>>(7);
        std::size_t draws = 0;
    };
    const auto look = [] {
        const R::Pass3D* scene = nullptr;
        for (const R::RenderPass& pass : seen.back().all) {
            if (const auto* p3 = std::get_if<R::Pass3D>(&pass)) scene = p3;
        }
        REQUIRE(scene != nullptr);
        Seen out;
        out.ranges = scene->visibilityRanges;
        out.draws = scene->draws.size();
        for (const R::Draw3D& draw : scene->draws) {
            for (std::uint32_t i = draw.instanceOffset; i < draw.instanceOffset + draw.instanceCount; ++i) {
                const R::Instance3D& instance = scene->instances[i];
                const auto entity = static_cast<std::size_t>(std::lround(instance.world.values[12]));
                REQUIRE(entity < out.byEntity.size());
                std::optional<M::Vec4> value;
                if (draw.crossfade) {
                    REQUIRE(instance.visibilityRange < scene->visibilityRanges.size());
                    value = scene->visibilityRanges[instance.visibilityRange];
                }
                out.byEntity[entity] = {draw.crossfade, value};
            }
        }
        return out;
    };
    const auto same = [](const std::optional<M::Vec4>& a, const R::VisibilityRange& b) {
        const M::Vec4 v = R::VisibilityRangeVec4(b);
        return a.has_value() && a->x == v.x && a->y == v.y && a->z == v.z && a->w == v.w;
    };
    Frames(*p, 2);
    const Seen before = look();
    CHECK_MESSAGE(before.ranges.size() == 2, "[lf-table-once] two ranges that crossfade, each once; the abrupt one not in");
    CHECK_MESSAGE((before.byEntity[2].first && same(before.byEntity[2].second, fadeOut) && before.byEntity[3].first && same(before.byEntity[3].second, fadeOut)),
                  "[lf-table-index] the two entities of one range name its value");
    CHECK_MESSAGE((before.byEntity[4].first && same(before.byEntity[4].second, fadeIn)), "[lf-table-index] the other range's entity names its value");
    CHECK_MESSAGE((!before.byEntity[5].first && !before.byEntity[6].first), "[lf-abrupt-whole] an abrupt range and none do not crossfade");
    CHECK_MESSAGE(before.draws == 2, "[lf-key-crossfade] one mesh and material: the instances that crossfade one draw, the others another");

    // The camera in fadeOut's margin, 15 away: nothing on the CPU side changes (the level is the vertex stage's).
    Place(game, 1, 0.0F, 0.0F, -15.0F);
    Frames(*p);
    const Seen after = look();
    CHECK_MESSAGE(after.ranges.size() == before.ranges.size(), "[lf-no-distance] the table does not depend on the distance");
    bool unchanged = after.draws == before.draws;
    for (std::size_t e = 2; e < 7; ++e) {
        unchanged = unchanged && after.byEntity[e].first == before.byEntity[e].first && after.byEntity[e].second.has_value() == before.byEntity[e].second.has_value();
        if (after.byEntity[e].second && before.byEntity[e].second) {
            const M::Vec4 a = *after.byEntity[e].second;
            const M::Vec4 b = *before.byEntity[e].second;
            unchanged = unchanged && a.x == b.x && a.y == b.y && a.z == b.z && a.w == b.w;
        }
    }
    CHECK_MESSAGE(unchanged, "[lf-no-distance] nor do the instances' ranges and crossfade");
}

TEST_CASE("render_extract: a material file and a C++ material of one value are one material; its named parameters laid out by the game shader") {
    // render-pipeline declaration 18.3 points 4, 6 and 7.
    WorldAssetTest::Content content("render-material-file");
    RenderTest::LayoutBytes layout;  // no texture; one float4 parameter, tint
    layout.textures.clear();
    const RenderTest::VariantBytes variant;
    const std::vector<std::byte> shaderFile = RenderTest::File(1, layout, &variant, nullptr);
    content.Add("shader.panel", "shader", "shaders/panel.shader", std::string(reinterpret_cast<const char*>(shaderFile.data()), shaderFile.size()))
        .Add("material.panel", "material", "materials/panel.json", std::string(R"({"version": 1, "shader": "shader.panel", "parameters": {"tint": [0.5, 0.25, 1, 1]}})"))
        .Add("material.plain", "material", "materials/plain.json",
             std::string(R"({"version": 1, "shader": {"builtin": {"encoded": "mesh3d.frag", "linear": "mesh3d_linear.frag"}}})"))
        .Write();
    AssetTest::ControlledExecutor executor;
    GYO::Engine::WorldAsset::AssetOptions options;
    options.contentRoot = content.Root();
    options.executor = &executor;
    auto p = Make(Render({"entity_ids", "render_world", "camera_render", "mesh_render"}), &options);
    const auto* registry = std::as_const(p->Buffer()).Find<GYO::Engine::Asset::AssetLoaderRegistry>();
    REQUIRE(registry != nullptr);
    REQUIRE(static_cast<bool>(registry->Register<R::ShaderLoader>()));
    REQUIRE(static_cast<bool>(registry->Register<R::MaterialLoader>()));
    K::World& game = GameOf(*p);
    K::World& render = p->World("Render").GetWorld();
    game.ResourceMut<C::CameraTargetSizes>()->Set(C::CameraTarget{0}, C::TargetSize{{1280, 720}, 1.0F});
    game.Insert(1, C::Camera{});
    game.Insert(1, C::Camera3d{});
    game.Insert(1, C::CameraTarget{});
    game.Insert(1, C::Projection{C::PerspectiveProjection{}});
    game.Insert(1, C::ComputedCamera{});
    game.Insert(1, C::CameraView{});
    Place(game, 1, 0.0F, 0.0F, -5.0F);
    auto& requests = *game.ResourceMut<GYO::Engine::WorldAsset::AssetRequests>();
    const auto shader = requests.Load<R::ShaderData>(GYO::Engine::Asset::AssetId("shader.panel"));
    R::Mesh3d mesh;
    mesh.model = HeldTriangle(1.0F);
    // 2: a C++ material (the shader asset by its Handle, tint by name). 3: the material file of its value. 4: named
    // parameters for a built-in shader. 5: the game shader with a name it has no member for. 6: a C++ material of the
    // built-in shader's names, no texture; 7: the material file of its value (after it in entity order: one material,
    // the data's all the same). 8: a full-screen shader as a material.
    const auto cxx = [&](R::ShaderRef ref, std::vector<R::NamedParameter> named) {
        auto material = std::make_shared<R::Material3d>();
        material->shader = std::move(ref);
        material->parameters = std::move(named);
        return R::MeshMaterial3d{std::shared_ptr<const R::Material3d>(std::move(material))};
    };
    for (const K::EntityId id : {K::EntityId{2}, K::EntityId{3}, K::EntityId{4}, K::EntityId{5}, K::EntityId{6}, K::EntityId{7}, K::EntityId{8}}) {
        game.Insert(id, mesh);
        Place(game, id, static_cast<float>(id), 0.0F, 0.0F);
    }
    game.Insert(2, cxx(shader, {{"tint", {0.5, 0.25, 1, 1}}}));
    game.Insert(3, R::MeshMaterial3d{nullptr, requests.Load<R::Material3d>(GYO::Engine::Asset::AssetId("material.panel"))});
    game.Insert(4, cxx(R::MaterialShaderOf("mesh3d.frag", "mesh3d_linear.frag"), {{"tint", {1, 1, 1, 1}}}));
    game.Insert(5, cxx(shader, {{"glow", {1}}}));
    auto builtin = std::make_shared<R::Material3d>();
    builtin->shader = R::MaterialShaderOf("mesh3d.frag", "mesh3d_linear.frag");
    game.Insert(6, R::MeshMaterial3d{std::shared_ptr<const R::Material3d>(std::move(builtin))});
    game.Insert(7, R::MeshMaterial3d{nullptr, requests.Load<R::Material3d>(GYO::Engine::Asset::AssetId("material.plain"))});
    auto fullscreen = std::make_shared<R::ShaderData>();
    fullscreen->use = R::ShaderUse::Fullscreen;
    RenderTest::AddVariant(*fullscreen, R::FragmentKey(R::ColourSpace::Encoded));
    game.Insert(8, cxx(std::shared_ptr<const R::ShaderData>(std::move(fullscreen)), {}));
    const R::Extracted3dItems& extracted = *render.Resource<R::Extracted3dItems>();
    const auto itemOf = [&](const std::uint32_t id) -> const R::Extracted3dItem* {
        for (const R::Extracted3dItem& item : extracted.items) {
            if (item.entity == K::EntityId{id}) return &item;
        }
        return nullptr;
    };
    Frames(*p);
    CHECK_MESSAGE((itemOf(2) == nullptr && itemOf(3) == nullptr), "[mt-file-waits] the material file and the shader not loaded yet: not drawn");
    executor.RunAll();
    Frames(*p);
    const R::Extracted3dItem* value = itemOf(2);
    const R::Extracted3dItem* file = itemOf(3);
    REQUIRE_MESSAGE((file != nullptr && value != nullptr), "[mt-file-drawn] both drawn once loaded");
    CHECK_MESSAGE(file->material == value->material, "[mt-file-one-material] one value, one material, whatever it came from");
    const R::ExtractedMaterial& material = extracted.materials[file->material];
    const R::RenderShaders& shaders = *render.Resource<R::RenderShaders>();
    const R::ShaderId encoded = R::ShaderIdFor(material, R::FragmentKey(R::ColourSpace::Encoded));
    CHECK_MESSAGE((shaders.DataOf(encoded).has_value() && shaders.NameOf(encoded) == nullptr &&
                   R::ShaderIdFor(material, R::FragmentKey(R::ColourSpace::Linear)) == R::ShaderId{}),
                  "[mt-file-loaded-shader] the game shader's variant by RenderShaders::Loaded; no linear variant: none");
    float tint[4]{};
    REQUIRE(material.parameters.size() == 16);
    std::memcpy(tint, material.parameters.data(), sizeof tint);
    CHECK_MESSAGE((tint[0] == 0.5F && tint[1] == 0.25F && tint[2] == 1.0F && tint[3] == 1.0F), "[mt-file-packed] tint laid out by the shader's reflection");
    CHECK_MESSAGE(material.fromContent, "[mt-file-from-content] a material file's material is the data's");
    CHECK_MESSAGE(itemOf(4) == nullptr, "[mt-named-builtin-refused] named parameters for a built-in shader: not drawn");
    CHECK_MESSAGE(itemOf(5) != nullptr, "[mt-named-not-used-drawn] a name the shader does not have: drawn all the same");
    CHECK_MESSAGE((itemOf(5) != nullptr && extracted.materials[itemOf(5)->material].fromContent),
                  "[mt-game-shader-content] a C++ material of a game shader is content all the same (its misfits are the data's)");
    const R::Extracted3dItem* cxxPlain = itemOf(6);
    const R::Extracted3dItem* filePlain = itemOf(7);
    REQUIRE((cxxPlain != nullptr && filePlain != nullptr));
    CHECK_MESSAGE((cxxPlain->material == filePlain->material && extracted.materials[filePlain->material].fromContent),
                  "[mt-file-builtin-merged] a material file of a built-in shader and its C++ twin: one material, the data's");
    CHECK_MESSAGE(itemOf(8) == nullptr, "[mt-fullscreen-shader-refused] a full-screen shader as a material: not drawn");
    const auto* status = std::as_const(p->Buffer()).Find<GYO::Engine::MeshRender::MeshRenderStatus>();
    REQUIRE(status != nullptr);
    const R::MaterialReport report = status->Materials();
    CHECK_MESSAGE((report.materialsRefused == 2 && !report.lastRefusal.empty() && report.parametersNotUsed == 1 && report.lastParameterNotUsed == "glow"),
                  "[mt-material-report] told through MeshRenderStatus: two refused, glow not used");
}

TEST_CASE("render_extract: a Mesh3d without a MeshMaterial3d draws the unlit material of its own image and state; with one, the material's") {
    // render-pipeline declaration 17.3 points 5 and 7.
    auto p = Make(Render({"entity_ids", "render_world", "camera_render", "mesh_render"}));
    K::World& game = GameOf(*p);
    K::World& render = p->World("Render").GetWorld();
    game.ResourceMut<C::CameraTargetSizes>()->Set(C::CameraTarget{0}, C::TargetSize{{1280, 720}, 1.0F});
    game.Insert(1, C::Camera{});
    game.Insert(1, C::Camera3d{});
    game.Insert(1, C::CameraTarget{});
    game.Insert(1, C::Projection{C::PerspectiveProjection{}});
    game.Insert(1, C::ComputedCamera{});
    game.Insert(1, C::CameraView{});
    Place(game, 1, 0.0F, 0.0F, -5.0F);
    const std::shared_ptr<const GYO::Engine::Model::ModelData> model = HeldTriangle(1.0F);
    const std::shared_ptr<const I::ImageData> wood = Picture();
    const std::shared_ptr<const I::ImageData> paint = Picture();
    // 2 and 5: no material, the same image and state; 3: a material (its texture the wood), its Mesh3d's image the
    // paint; 4: a material whose texture is not there.
    R::Mesh3d plain;
    plain.model = model;
    plain.image = wood;
    plain.blend = R::BlendMode::Alpha;
    plain.cull = R::CullMode::Back;
    game.Insert(2, plain);
    Place(game, 2, 0.0F, 0.0F, 0.0F);
    game.Insert(5, plain);
    Place(game, 5, 1.0F, 0.0F, 0.0F);
    R::Mesh3d covered;
    covered.model = model;
    covered.image = paint;
    covered.blend = R::BlendMode::Opaque;
    covered.cull = R::CullMode::Back;
    covered.depthTest = false;
    auto material = std::make_shared<R::Material3d>();
    material->shader = R::MaterialShaderOf("panel.frag", "panel_linear.frag");
    material->parameters = std::vector<std::uint8_t>(16, 7);
    material->textures = {R::MaterialTexture{wood, R::TextureFilter::Linear}};
    material->blend = R::BlendMode::Alpha;
    material->depthWrite = true;
    material->cull = R::CullMode::None;
    game.Insert(3, covered);
    game.Insert(3, R::MeshMaterial3d{material});
    Place(game, 3, 2.0F, 0.0F, 0.0F);
    auto waiting = std::make_shared<R::Material3d>(*material);
    waiting->textures = {R::MaterialTexture{std::shared_ptr<const I::ImageData>{}, R::TextureFilter::Linear}};
    game.Insert(4, plain);
    game.Insert(4, R::MeshMaterial3d{waiting});
    Place(game, 4, 3.0F, 0.0F, 0.0F);
    Frames(*p);

    const R::Extracted3dItems& extracted = *render.Resource<R::Extracted3dItems>();
    const R::RenderShaders& shaders = *render.Resource<R::RenderShaders>();
    const auto itemOf = [&](const K::EntityId id) -> const R::Extracted3dItem* {
        for (const R::Extracted3dItem& item : extracted.items) {
            if (item.entity == id) return &item;
        }
        return nullptr;
    };
    const auto named = [&](const R::ShaderId id, const char* name) { return shaders.NameOf(id) != nullptr && *shaders.NameOf(id) == name; };
    const R::Extracted3dItem* two = itemOf(2);
    const R::Extracted3dItem* three = itemOf(3);
    REQUIRE((two != nullptr && three != nullptr && itemOf(5) != nullptr));
    CHECK_MESSAGE(itemOf(4) == nullptr, "[mt-texture-waits] a material whose texture is not there is not drawn this frame");
    const R::ExtractedMaterial& unlit = extracted.materials[two->material];
    const auto encodedOf = [](const R::ExtractedMaterial& m) { return R::ShaderIdFor(m, R::FragmentKey(R::ColourSpace::Encoded)); };
    const auto linearOf = [](const R::ExtractedMaterial& m) { return R::ShaderIdFor(m, R::FragmentKey(R::ColourSpace::Linear)); };
    CHECK_MESSAGE((named(encodedOf(unlit), "mesh3d.frag") && named(linearOf(unlit), "mesh3d_linear.frag") && unlit.parameters.empty() &&
                   unlit.textures.size() == 1 && unlit.textures[0] != R::TextureId{}),
                  "[mt-unlit-default] no MeshMaterial3d: the unlit material of the Mesh3d's image");
    CHECK_MESSAGE((two->blend == R::BlendMode::Alpha && two->cull == R::CullMode::Back && two->depthTest && !two->depthWrite),
                  "[mt-unlit-state] its blend, depth and cull the Mesh3d's (blended: no depth written)");
    CHECK_MESSAGE(itemOf(5)->material == two->material, "[mt-material-value] two meshes of one image and state: one material");
    const R::ExtractedMaterial& panel = extracted.materials[three->material];
    CHECK_MESSAGE((named(encodedOf(panel), "panel.frag") && named(linearOf(panel), "panel_linear.frag") && panel.parameters == std::get<std::vector<std::uint8_t>>(material->parameters) &&
                   panel.textures == unlit.textures),
                  "[mt-material-used] a MeshMaterial3d: its shaders, parameters and textures");
    CHECK_MESSAGE((three->blend == R::BlendMode::Alpha && three->depthTest && three->depthWrite && three->cull == R::CullMode::None),
                  "[mt-material-state] its blend, depth and cull, not the Mesh3d's");
    CHECK_MESSAGE(render.Resource<R::RenderImages>()->Count() == 1, "[mt-mesh-image-unused] the Mesh3d's own image is not loaded under a material");
}

TEST_CASE("render_extract: a handed model's vertices are taken once its GPU meshes are made, and it is still drawn") {
    auto p = Make(Render({"entity_ids", "render_world", "camera_render", "mesh_render"}));
    K::World& game = GameOf(*p);
    K::World& render = p->World("Render").GetWorld();
    game.ResourceMut<C::CameraTargetSizes>()->Set(C::CameraTarget{0}, C::TargetSize{{1280, 720}, 1.0F});
    game.Insert(1, C::Camera{});
    game.Insert(1, C::Camera3d{});
    game.Insert(1, C::CameraTarget{});
    game.Insert(1, C::Projection{C::PerspectiveProjection{}});
    game.Insert(1, C::ComputedCamera{});
    game.Insert(1, C::CameraView{});
    Place(game, 1, 0.0F, 0.0F, -5.0F);
    // Two meshes; the Mesh3d draws the first only.
    GYO::Engine::Model::ModelData model = *HeldTriangle(1.0F);
    model.meshes.push_back(model.meshes.front());
    auto whole = std::make_shared<const GYO::Engine::Model::ModelData>(std::move(model));
    const std::weak_ptr<const GYO::Engine::Model::ModelData> original = whole;
    auto handed = std::make_shared<R::HandedModel>(std::move(whole));
    R::Mesh3d mesh;
    mesh.model = handed;
    game.Insert(2, mesh);
    Place(game, 2, 0.0F, 0.0F, 0.0F);

    Frames(*p);
    CHECK_MESSAGE(handed->Taken(), "[mh-handed-taken] its vertices are taken in the frame its GPU meshes are made");
    CHECK_MESSAGE(render.Resource<R::RenderModelMeshes>()->Count() == 2, "[mh-handed-all-meshes] every mesh without a skin is made, drawn or not");
    CHECK_MESSAGE(MeshAsks(0) == 2, "[mh-handed-all-meshes] the backend is told to make both");
    const auto left = handed->Model();
    CHECK_MESSAGE((left->meshes.size() == 2 && left->meshes[0].positions.empty() && left->meshes[0].indices.empty() &&
                   left->meshes[1].positions.empty() && left->nodes.size() == 1),
                  "[mh-handed-left] what stays: the nodes, the meshes without their vertices and indices");
    CHECK_MESSAGE(original.expired(), "[mh-handed-freed] the whole model is gone once nothing else holds it");
    Frames(*p, 2);
    CHECK_MESSAGE(Draws3d() == 1, "[mh-handed-drawn] it is still drawn, from its GPU mesh");
    CHECK_MESSAGE(MeshAsks(0) == 0, "[mh-handed-once] no mesh is made again");
    CHECK_MESSAGE(render.Resource<R::RenderModelMeshes>()->Count() == 2, "[mh-handed-kept] the mesh no Mesh3d draws stays too");
    // Taken off for a while (the author still holds the model): its GPU meshes stay, and it is drawn again.
    game.Remove<R::Mesh3d>(2);
    Frames(*p, 2);
    CHECK_MESSAGE(render.Resource<R::RenderModelMeshes>()->Count() == 2, "[mh-handed-kept] held by the author, its meshes stay undrawn");
    game.Insert(2, mesh);
    Frames(*p);
    CHECK_MESSAGE((Draws3d() == 1 && MeshAsks(0) == 0), "[mh-handed-back] put back, it is drawn again from the same GPU mesh");
    // Nothing holds it any more: its meshes go (Bevy's last Handle).
    game.Remove<R::Mesh3d>(2);
    mesh.model = HeldTriangle(1.0F);
    handed.reset();
    Frames(*p);
    CHECK_MESSAGE((render.Resource<R::RenderModelMeshes>()->Count() == 0 && MeshAsks(1) == 2), "[mh-handed-released] its GPU meshes go");

    // With room for one mesh a frame (MeshRenderOptions::meshBytesPerFrame): the second mesh waits a frame, and the
    // vertices are taken only once it is made.
    O::WorldDescription limited = Render({"entity_ids", "render_world", "camera_render", "mesh_render"});
    GYO::Engine::MeshRender::MeshRenderOptions options;
    options.meshBytesPerFrame = 1;
    limited.options.Set(options);
    auto q = Make(std::move(limited));
    K::World& game2 = GameOf(*q);
    game2.ResourceMut<C::CameraTargetSizes>()->Set(C::CameraTarget{0}, C::TargetSize{{1280, 720}, 1.0F});
    game2.Insert(1, C::Camera{});
    game2.Insert(1, C::Camera3d{});
    game2.Insert(1, C::CameraTarget{});
    game2.Insert(1, C::Projection{C::PerspectiveProjection{}});
    game2.Insert(1, C::ComputedCamera{});
    game2.Insert(1, C::CameraView{});
    Place(game2, 1, 0.0F, 0.0F, -5.0F);
    GYO::Engine::Model::ModelData two = *HeldTriangle(1.0F);
    two.meshes.push_back(two.meshes.front());
    auto slow = std::make_shared<R::HandedModel>(std::make_shared<const GYO::Engine::Model::ModelData>(std::move(two)));
    R::Mesh3d drawn;
    drawn.model = slow;
    game2.Insert(2, drawn);
    Place(game2, 2, 0.0F, 0.0F, 0.0F);
    Frames(*q);
    CHECK_MESSAGE((!slow->Taken() && q->World("Render").GetWorld().Resource<R::RenderModelMeshes>()->Count() == 1),
                  "[mh-handed-all-meshes] one mesh made: the vertices stay until the other is");
    const auto* status = std::as_const(q->Buffer()).Find<GYO::Engine::MeshRender::MeshRenderStatus>();
    REQUIRE(status != nullptr);
    CHECK_MESSAGE(status->MeshesWaiting() == 1, "[mh-status-waiting] the program is told one mesh waits");
    Frames(*q);
    CHECK_MESSAGE((slow->Taken() && q->World("Render").GetWorld().Resource<R::RenderModelMeshes>()->Count() == 2),
                  "[mh-handed-all-meshes] both made: taken");
    CHECK_MESSAGE(status->MeshesWaiting() == 0, "[mh-status-waiting] none waits any more");
}

TEST_CASE("render_extract: a scene of one model repeated is one instanced draw per model and image; culled copies are not instances") {
    // big-map declaration section 16, I1 to I3: crates (one model the game holds, one image), a few of them with
    // another image, one lamp of another model; crates behind the camera carry a box and the visibility Module culls
    // them.
    auto p = Make(Render({"entity_ids", "render_world", "camera_render", "mesh_render"}), nullptr, Game({"visibility"}));
    K::World& game = GameOf(*p);
    K::World& render = p->World("Render").GetWorld();
    game.ResourceMut<C::CameraTargetSizes>()->Set(C::CameraTarget{0}, C::TargetSize{{1280, 720}, 1.0F});
    game.Insert(1, C::Camera{});
    game.Insert(1, C::Camera3d{});
    game.Insert(1, C::CameraTarget{});
    game.Insert(1, C::Projection{C::PerspectiveProjection{}});
    game.Insert(1, C::ComputedCamera{});
    game.Insert(1, C::CameraView{});
    Place(game, 1, 0.0F, 0.0F, -5.0F);
    const std::shared_ptr<const GYO::Engine::Model::ModelData> crate = HeldTriangle(0.5F);
    const std::shared_ptr<const I::ImageData> wood = Picture();
    const std::shared_ptr<const I::ImageData> paint = Picture();
    const R::Aabb box{{{-1.0F, -1.0F, -1.0F}, {1.0F, 1.0F, 1.0F}}};
    const auto put = [&](const K::EntityId id, const std::shared_ptr<const GYO::Engine::Model::ModelData>& model,
                         const std::shared_ptr<const I::ImageData>& image, const float x, const float z) {
        R::Mesh3d m;
        m.model = model;
        m.image = image;
        m.color = R::Color8{static_cast<std::uint8_t>(id), 255, 255, 255};
        game.Insert(id, m);
        game.Insert(id, box);
        Place(game, id, x, 0.0F, z);
    };
    for (K::EntityId id = 10; id < 30; ++id) put(id, crate, wood, static_cast<float>(id % 5) - 2.0F, 5.0F + static_cast<float>(id - 10));
    for (K::EntityId id = 30; id < 35; ++id) put(id, crate, wood, 0.0F, -20.0F);  // behind the camera
    for (K::EntityId id = 40; id < 43; ++id) put(id, crate, paint, 1.0F, 3.0F);
    put(50, HeldTriangle(0.25F), wood, 0.0F, 4.0F);
    Frames(*p, 2);

    const R::Pass3D* scene = nullptr;
    for (const R::RenderPass& pass : seen.back().all) {
        if (const auto* p3 = std::get_if<R::Pass3D>(&pass)) scene = p3;
    }
    REQUIRE(scene != nullptr);
    CHECK_MESSAGE(scene->draws.size() == 3, "[in-scene-draws] one draw for the wooden crates, one for the painted, one for the lamp");
    CHECK_MESSAGE(scene->instances.size() == 24, "[in-scene-culled] 20 + 3 + 1 instances: the crates behind the camera are none");
    const R::Draw3D* crates = nullptr;
    for (const R::Draw3D& d : scene->draws) {
        if (d.instanceCount == 20) crates = &d;
    }
    REQUIRE_MESSAGE(crates != nullptr, "[in-scene-one-draw] the twenty wooden crates in front are one draw");
    std::vector<std::uint8_t> tints;
    for (std::uint32_t i = 0; i < crates->instanceCount; ++i) {
        const R::Instance3D& instance = scene->instances[crates->instanceOffset + i];
        tints.push_back(instance.color.r);
        CHECK_MESSAGE(instance.world.values[14] >= 5.0F, "[in-scene-instance-world] each instance placed where its crate stands");
    }
    std::sort(tints.begin(), tints.end());
    std::vector<std::uint8_t> expected;
    for (std::uint8_t id = 10; id < 30; ++id) expected.push_back(id);
    CHECK_MESSAGE(tints == expected, "[in-scene-instance-color] each crate's own colour, every front crate once");
    CHECK_MESSAGE(render.Resource<R::RenderModelMeshes>()->Count() == 2, "[in-scene-mesh-once] one retained mesh per model");

    // Five more crates in front: still three draws.
    for (K::EntityId id = 60; id < 65; ++id) put(id, crate, wood, 0.0F, 30.0F);
    Frames(*p, 2);
    std::size_t draws = 0;
    std::size_t instances = 0;
    for (const R::RenderPass& pass : seen.back().all) {
        if (const auto* p3 = std::get_if<R::Pass3D>(&pass)) {
            draws += p3->draws.size();
            instances += p3->instances.size();
        }
    }
    CHECK_MESSAGE((draws == 3 && instances == 29), "[in-scene-draws-constant] more copies are more instances, not more draws");
}


// ---- Hdr cameras (render-pipeline declaration section 16, revision 16.8, v8-arch-gyo2-render-a4).

namespace {

// A 3D camera on the main target.
void Camera3dAt(K::World& world, const K::EntityId id, const std::int32_t order) {
    C::Camera camera;
    camera.order = order;
    world.Insert(id, camera);
    world.Insert(id, C::Camera3d{});
    world.Insert(id, C::CameraTarget{});
    world.Insert(id, C::Projection{C::PerspectiveProjection{}});
    world.Insert(id, C::ComputedCamera{});
    world.Insert(id, C::CameraView{});
    Place(world, id, 0.0F, 0.0F, -5.0F);
}

const R::ExtractedCamera* ExtractedOf(O::Product& p, const K::EntityId id) {
    const auto* cameras = p.World("Render").GetWorld().Resource<R::ExtractedCameras>();
    if (cameras == nullptr) return nullptr;
    for (const R::ExtractedCamera& camera : cameras->cameras) {
        if (camera.entity == id) return &camera;
    }
    return nullptr;
}

// The tonemapping passes of picture (shaders: the render World's, which named their shader).
std::size_t TonemapsOf(const std::vector<R::RenderPass>& passes, const R::TextureId picture, const R::RenderShaders& shaders) {
    return static_cast<std::size_t>(std::count_if(passes.begin(), passes.end(), [&](const R::RenderPass& pass) {
        const auto* f = std::get_if<R::PassFullscreen>(&pass);
        const std::string* name = f != nullptr ? shaders.NameOf(f->shader) : nullptr;
        return f != nullptr && f->inputs == std::vector<R::TextureId>{picture} && name != nullptr && *name == "tonemapping.frag";
    }));
}

bool Unwritten(const std::vector<R::RenderPass>& passes, const std::vector<R::TextureId>& retained, const R::RenderTextures& textures) {
    R::RenderCommands commands;
    commands.passes = passes;
    commands.retained = retained;
    return R::FirstUnwrittenRead(commands, textures).has_value();
}

} // namespace

TEST_CASE("render_extract: Hdr 3D cameras have a picture each and share their target's depth with its 3D cameras; let go after") {
    auto p = Make(Render({"entity_ids", "render_world", "camera_render", "sprite_render", "mesh_render"}));
    K::World& game = GameOf(*p);
    game.ResourceMut<C::CameraTargetSizes>()->Set(C::CameraTarget{0}, C::TargetSize{{16, 16}, 1.0F});
    Camera3dAt(game, 1, 0);
    game.Insert(1, R::Hdr{});
    game.Insert(1, R::Tonemapping{R::Tonemapping::Method::AcesFitted});
    // A viewmodel camera over it that keeps the world's depth.
    Camera3dAt(game, 2, 1);
    game.Insert(2, R::Hdr{});
    game.Insert(2, R::ClearColorConfig{R::ClearColorConfig::Mode::None, {}});
    game.Insert(2, R::Camera3dDepth{false});
    Camera3dAt(game, 3, 2);
    game.Insert(3, R::ClearColorConfig{R::ClearColorConfig::Mode::None, {}});
    Camera2dAt(game, 4, 3);
    game.Insert(4, R::Hdr{});
    game.Insert(4, R::ClearColorConfig{R::ClearColorConfig::Mode::None, {}});
    Frames(*p);
    const R::ExtractedCamera* world = ExtractedOf(*p, 1);
    const R::ExtractedCamera* viewmodel = ExtractedOf(*p, 2);
    const R::ExtractedCamera* plain = ExtractedOf(*p, 3);
    const R::ExtractedCamera* flat = ExtractedOf(*p, 4);
    REQUIRE((world != nullptr && viewmodel != nullptr && plain != nullptr && flat != nullptr));
    REQUIRE_MESSAGE((world->picture.has_value() && viewmodel->picture.has_value()), "[re-hdr-picture] a Hdr 3D camera has a picture");
    CHECK_MESSAGE(world->picture->colour != viewmodel->picture->colour, "[re-hdr-picture-each] each Hdr camera its own");
    const R::TextureId picture = world->picture->colour;
    const R::RenderTextures& textures = *p->World("Render").GetWorld().Resource<R::RenderTextures>();
    const R::RenderShaders& shaders = *p->World("Render").GetWorld().Resource<R::RenderShaders>();
    const R::RenderTargetDesc* desc = textures.FindTarget(picture);
    const auto* follows = desc != nullptr ? std::get_if<R::FollowTarget>(&desc->size) : nullptr;
    CHECK_MESSAGE((desc != nullptr && desc->format == R::RenderTargetFormat::Rgba16Float && follows != nullptr && !follows->target),
                  "[re-hdr-picture] a linear target of the render World's that follows the camera's target");
    REQUIRE_MESSAGE(world->depth.has_value(), "[re-hdr-depth-shared] the target's depth");
    CHECK_MESSAGE((viewmodel->depth == world->depth && plain->depth == world->depth),
                  "[re-hdr-depth-shared] every 3D camera on the target tests the one depth, Hdr or not");
    CHECK_MESSAGE(!plain->picture.has_value(), "[re-hdr-without] a camera without Hdr has no picture");
    CHECK_MESSAGE((!flat->hdr && !flat->picture.has_value() && !flat->depth.has_value()), "[re-hdr-2d-ignored] Hdr on a 2D camera is not looked at");
    CHECK_MESSAGE((world->tonemapping == R::Tonemapping::Method::AcesFitted && plain->tonemapping == R::Tonemapping{}.method),
                  "[re-hdr-tonemapping] each camera's Tonemapping, or the default");
    const std::vector<R::RenderPass>& all = seen.back().all;
    const auto drawsOn = [&](const R::TextureId target) {
        return std::count_if(all.begin(), all.end(), [&](const R::RenderPass& pass) {
            const auto* p3 = std::get_if<R::Pass3D>(&pass);
            return p3 != nullptr && p3->target == target && p3->depth == world->depth;
        });
    };
    CHECK_MESSAGE((drawsOn(picture) == 1 && drawsOn(viewmodel->picture->colour) == 1 && TonemapsOf(all, picture, shaders) == 1 && TonemapsOf(all, viewmodel->picture->colour, shaders) == 1),
                  "[re-hdr-composed] each Hdr camera's scene on its picture with the shared depth, tonemapped onto the target");
    CHECK_MESSAGE(!Unwritten(all, seen.back().retained, textures), "[re-hdr-rp3] the pictures are drawn before they are sampled");
    Frames(*p);
    CHECK_MESSAGE((ExtractedOf(*p, 1)->picture && ExtractedOf(*p, 1)->picture->colour == picture && Count(seen.back().asks, 3) == 0), "[re-hdr-kept] the same targets the next frame, none made");
    const R::TextureId depth = *world->depth;
    game.Remove<R::Hdr>(1);
    game.Remove<R::Hdr>(2);
    Frames(*p);
    CHECK_MESSAGE((!ExtractedOf(*p, 1)->picture.has_value() && !ExtractedOf(*p, 3)->depth.has_value() && textures.FindTarget(picture) == nullptr &&
                   textures.FindTarget(depth) == nullptr && Released(seen.back().asks, picture)),
                  "[re-hdr-let-go] no Hdr camera on the target: its pictures and its depth are let go");
}

TEST_CASE("render_extract: Msaa and Fxaa give a 3D camera a picture; its depth is its target's of its samples; Off and 2D cameras keep none") {
    auto p = Make(Render({"entity_ids", "render_world", "camera_render", "sprite_render", "mesh_render"}));
    K::World& game = GameOf(*p);
    game.ResourceMut<C::CameraTargetSizes>()->Set(C::CameraTarget{0}, C::TargetSize{{16, 16}, 1.0F});
    Camera3dAt(game, 1, 0);
    game.Insert(1, R::Msaa{});
    Camera3dAt(game, 2, 1);
    game.Insert(2, R::Fxaa{R::Fxaa::Sensitivity::Low, R::Fxaa::Sensitivity::Extreme});
    game.Insert(2, R::ClearColorConfig{R::ClearColorConfig::Mode::None, {}});
    Camera3dAt(game, 3, 2);
    game.Insert(3, R::Hdr{});
    game.Insert(3, R::Fxaa{});
    game.Insert(3, R::ClearColorConfig{R::ClearColorConfig::Mode::None, {}});
    Camera3dAt(game, 4, 3);
    game.Insert(4, R::Msaa{R::Msaa::Samples::Off});
    game.Insert(4, R::ClearColorConfig{R::ClearColorConfig::Mode::None, {}});
    Camera2dAt(game, 5, 4);
    game.Insert(5, R::Msaa{});
    game.Insert(5, R::Fxaa{});
    game.Insert(5, R::ClearColorConfig{R::ClearColorConfig::Mode::None, {}});
    Frames(*p);
    const R::ExtractedCamera* msaa = ExtractedOf(*p, 1);
    const R::ExtractedCamera* fxaa = ExtractedOf(*p, 2);
    const R::ExtractedCamera* both = ExtractedOf(*p, 3);
    const R::ExtractedCamera* off = ExtractedOf(*p, 4);
    const R::ExtractedCamera* flat = ExtractedOf(*p, 5);
    REQUIRE((msaa != nullptr && fxaa != nullptr && both != nullptr && off != nullptr && flat != nullptr));
    const R::RenderTextures& textures = *p->World("Render").GetWorld().Resource<R::RenderTextures>();
    const auto desc = [&](const std::optional<R::TextureId> id) { return id ? textures.FindTarget(*id) : nullptr; };
    const auto colour = [](const R::ExtractedCamera* c) { return c->picture ? std::optional<R::TextureId>{c->picture->colour} : std::nullopt; };
    const auto multisampledOf = [](const R::ExtractedCamera* c) { return c->picture ? c->picture->multisampled : std::nullopt; };
    const auto secondOf = [](const R::ExtractedCamera* c) { return c->picture ? c->picture->second : std::nullopt; };
    REQUIRE_MESSAGE((msaa->picture && multisampledOf(msaa) && !secondOf(msaa) && !msaa->hdr), "[aa-extract-msaa] Msaa alone: a picture and a multisampled one, no second (no post-processing)");
    CHECK_MESSAGE((desc(colour(msaa))->format == R::RenderTargetFormat::Rgba8Unorm && desc(colour(msaa))->samples == 1 &&
                   desc(multisampledOf(msaa))->format == R::RenderTargetFormat::Rgba8Unorm && desc(multisampledOf(msaa))->samples == 4),
                  "[aa-extract-msaa-formats] bytes without Hdr; the multisampled one of Msaa's samples");
    REQUIRE_MESSAGE((fxaa->picture && !multisampledOf(fxaa) && fxaa->fxaa), "[aa-extract-fxaa] Fxaa alone: a picture, none multisampled");
    CHECK_MESSAGE((fxaa->fxaa->edgeThreshold == R::Fxaa::Sensitivity::Low && fxaa->fxaa->edgeThresholdMin == R::Fxaa::Sensitivity::Extreme),
                  "[aa-extract-fxaa-values] its thresholds as put");
    REQUIRE_MESSAGE((both->picture && secondOf(both) && both->hdr), "[aa-extract-hdr-fxaa] Hdr and Fxaa: a picture and a second its post-processing writes");
    CHECK_MESSAGE((desc(colour(both))->format == R::RenderTargetFormat::Rgba16Float && desc(secondOf(both))->format == R::RenderTargetFormat::Rgba16Float &&
                   R::CurrentPicture(*both) == colour(both)),
                  "[aa-extract-hdr-fxaa-formats] both of linear light; after its tonemapping and its FXAA the first is current again");
    CHECK_MESSAGE((!off->picture && !multisampledOf(off)), "[aa-extract-off] Msaa Off is no picture");
    CHECK_MESSAGE((!flat->picture && !flat->fxaa && !flat->depth), "[aa-extract-2d-ignored] Msaa and Fxaa on a 2D camera are not looked at");
    REQUIRE((msaa->depth && fxaa->depth));
    CHECK_MESSAGE((desc(msaa->depth)->samples == 4 && desc(fxaa->depth)->samples == 1 && *msaa->depth != *fxaa->depth),
                  "[aa-extract-depth-samples] each depth of its cameras' samples: two samples, two depths on one target");
    CHECK_MESSAGE((both->depth == fxaa->depth && off->depth == fxaa->depth), "[aa-extract-depth-shared] cameras of one samples share it, a picture or not");
    const std::vector<R::RenderPass>& all = seen.back().all;
    CHECK_MESSAGE((!Unwritten(all, seen.back().retained, textures)), "[aa-extract-rp3] every picture drawn before it is read");
    R::RenderCommands commands;
    commands.passes = all;
    CHECK_MESSAGE((!R::FirstMultisampledRead(commands, textures) && !R::FirstMismatchedResolve(commands, textures) &&
                   !R::FirstDepthOfOtherSamples(commands, textures)),
                  "[aa-extract-contracts] nothing samples the multisampled picture, the resolve fits, each scene's depth of its samples");
    const R::TextureId multisampled = *multisampledOf(msaa);
    const R::TextureId deep = *msaa->depth;
    game.Insert(1, R::Msaa{R::Msaa::Samples::Sample2});
    Frames(*p);
    const R::ExtractedCamera* two = ExtractedOf(*p, 1);
    CHECK_MESSAGE((multisampledOf(two) && desc(multisampledOf(two))->samples == 2 && textures.FindTarget(multisampled) == nullptr &&
                   textures.FindTarget(deep) == nullptr && desc(two->depth)->samples == 2),
                  "[aa-extract-samples-changed] other samples: the pictures and depth made again, the old let go");
    game.Remove<R::Msaa>(1);
    Frames(*p);
    CHECK_MESSAGE((!ExtractedOf(*p, 1)->picture && ExtractedOf(*p, 1)->depth == ExtractedOf(*p, 2)->depth),
                  "[aa-extract-msaa-removed] no Msaa: no picture, the depth of one sample");
}

TEST_CASE("render_extract: post-processing in its Systems' order: tonemapping, an author's pass after it, FXAA, each reading what the one before wrote; the output reads the last") {
    O::WorldDescription render = Render({"entity_ids", "render_world", "camera_render", "sprite_render", "mesh_render"});
    render.build = [](O::WorldSetup& s) {
        Backend(s.Registrar());
        K::SystemOptions crt = In("TestQueueAuthorWrite", "Main", O::DefaultSchedules::postUpdate);
        crt.mounts[0].after = {GYO::Engine::CameraRender::QueueTonemappingPassesSystem{}};
        crt.mounts[0].before = {GYO::Engine::CameraRender::QueueFxaaPassesSystem{}};
        s.Registrar().AddSystem<&QueueAuthorWrite>(std::move(crt));
    };
    auto p = Make(std::move(render));
    K::World& game = GameOf(*p);
    game.ResourceMut<C::CameraTargetSizes>()->Set(C::CameraTarget{0}, C::TargetSize{{16, 16}, 1.0F});
    // 1: Hdr (its default curve) and Fxaa, the author's pass after its tonemapping; 2: Hdr, Tonemapping None and Fxaa;
    // 3: Msaa alone (no post-processing pass).
    Camera3dAt(game, 1, 0);
    game.Insert(1, R::Hdr{});
    game.Insert(1, R::Fxaa{});
    Camera3dAt(game, 2, 1);
    game.Insert(2, R::Hdr{});
    game.Insert(2, R::Tonemapping{R::Tonemapping::Method::None});
    game.Insert(2, R::Fxaa{});
    game.Insert(2, R::ClearColorConfig{R::ClearColorConfig::Mode::None, {}});
    Camera3dAt(game, 3, 2);
    game.Insert(3, R::Msaa{});
    game.Insert(3, R::ClearColorConfig{R::ClearColorConfig::Mode::None, {}});
    Frames(*p);
    const R::ExtractedCamera* graded = ExtractedOf(*p, 1);
    const R::ExtractedCamera* none = ExtractedOf(*p, 2);
    const R::ExtractedCamera* msaa = ExtractedOf(*p, 3);
    REQUIRE((graded != nullptr && none != nullptr && msaa != nullptr && graded->picture && none->picture && msaa->picture));
    REQUIRE_MESSAGE((graded->picture->second && none->picture->second), "[pp-world-second] a camera a pass takes a write of has a second picture");
    CHECK_MESSAGE(!msaa->picture->second, "[pp-world-no-second] none for a camera no pass takes a write of");
    const R::RenderTextures& textures = *p->World("Render").GetWorld().Resource<R::RenderTextures>();
    const R::RenderShaders& shaders = *p->World("Render").GetWorld().Resource<R::RenderShaders>();
    CHECK_MESSAGE((textures.FindTarget(graded->picture->colour)->format == textures.FindTarget(*graded->picture->second)->format),
                  "[pp-world-same-format] the two pictures of one format");
    const std::vector<R::RenderPass>& all = seen.back().all;
    const auto findIn = [&](const std::vector<R::RenderPass>& passes, const std::string_view name, const R::TextureId input) -> const R::PassFullscreen* {
        for (const R::RenderPass& pass : passes) {
            const auto* f = std::get_if<R::PassFullscreen>(&pass);
            const std::string* n = f != nullptr ? shaders.NameOf(f->shader) : nullptr;
            if (n != nullptr && *n == name && f->inputs == std::vector<R::TextureId>{input}) return f;
        }
        return nullptr;
    };
    const auto find = [&](const std::string_view name, const R::TextureId input) { return findIn(all, name, input); };
    const R::TextureId a = graded->picture->colour;
    const R::TextureId b = *graded->picture->second;
    const R::PassFullscreen* tonemapping = find("tonemapping.frag", a);
    const R::PassFullscreen* crt = find("crt", b);
    const R::PassFullscreen* fxaa = find("fxaa.frag", a);
    const R::PassFullscreen* output = find("output_linear.frag", b);
    CHECK_MESSAGE((tonemapping != nullptr && tonemapping->target == b), "[pp-world-tonemapping] tonemapping reads the first picture, writes the second");
    CHECK_MESSAGE((crt != nullptr && crt->target == a && authorWrite == R::PostProcessWrite{b, a}),
                  "[pp-world-author] the author's pass after it takes what the tonemapping wrote and writes the first");
    CHECK_MESSAGE((fxaa != nullptr && fxaa->target == b), "[pp-world-fxaa] FXAA reads what the author's pass wrote");
    CHECK_MESSAGE((output != nullptr && !output->target && R::CurrentPicture(*graded) == b), "[pp-world-output] the output pass reads what FXAA wrote");
    const auto at = [&](const R::PassFullscreen* f) {
        for (std::size_t i = 0; i < all.size(); ++i) {
            if (std::get_if<R::PassFullscreen>(&all[i]) == f) return i;
        }
        return all.size();
    };
    CHECK_MESSAGE((at(tonemapping) < at(crt) && at(crt) < at(fxaa) && at(fxaa) < at(output)), "[pp-world-order] in that order");
    const R::TextureId noneA = none->picture->colour;
    const R::TextureId noneB = *none->picture->second;
    const R::PassFullscreen* noneFxaa = find("fxaa.frag", noneA);
    CHECK_MESSAGE((find("tonemapping.frag", noneA) == nullptr && noneFxaa != nullptr && noneFxaa->target == noneB && find("output_linear.frag", noneB) != nullptr),
                  "[pp-world-none] Tonemapping None: no tonemapping; FXAA reads the first, writes the second, the output reads that");
    CHECK_MESSAGE(!Unwritten(all, seen.back().retained, textures), "[pp-world-rp3] every picture written before it is read");
    Frames(*p);
    // The next frame's passes: seen may have grown (and moved) since all was taken.
    CHECK_MESSAGE((ExtractedOf(*p, 1)->picture->second == b && findIn(seen.back().all, "tonemapping.frag", a) != nullptr),
                  "[pp-world-next-frame] the next frame starts again from the first picture, the second kept");
}

TEST_CASE("render_extract: a Hdr camera's Bloom draws its mip chain after the resolve, then an author's pass placed after it, then the tonemapping") {
    O::WorldDescription render = Render({"entity_ids", "render_world", "camera_render", "sprite_render", "mesh_render"});
    render.build = [](O::WorldSetup& s) {
        Backend(s.Registrar());
        K::SystemOptions post = In("TestQueuePost", "Main", O::DefaultSchedules::postUpdate);
        post.mounts[0].after = {GYO::Engine::CameraRender::QueueBloomPassesSystem{}};
        post.mounts[0].before = {GYO::Engine::CameraRender::QueueTonemappingPassesSystem{}};
        s.Registrar().AddSystem<&QueuePost>(std::move(post));
    };
    auto p = Make(std::move(render));
    K::World& game = GameOf(*p);
    game.ResourceMut<C::CameraTargetSizes>()->Set(C::CameraTarget{0}, C::TargetSize{{64, 32}, 1.0F});
    Camera3dAt(game, 1, 0);
    game.Insert(1, R::Hdr{});
    game.Insert(1, R::Msaa{});
    R::Bloom bloom;
    bloom.prefilter.threshold = 1.0F;
    bloom.prefilter.thresholdSoftness = 0.5F;
    game.Insert(1, bloom);
    // Bloom without Hdr, and on a 2D camera: not extracted.
    Camera3dAt(game, 2, 1);
    game.Insert(2, R::Bloom{});
    game.Insert(2, R::ClearColorConfig{R::ClearColorConfig::Mode::None, {}});
    Camera2dAt(game, 3, 2);
    game.Insert(3, R::Hdr{});
    game.Insert(3, R::Bloom{});
    game.Insert(3, R::ClearColorConfig{R::ClearColorConfig::Mode::None, {}});
    Frames(*p);
    const R::ExtractedCamera* world = ExtractedOf(*p, 1);
    const R::ExtractedCamera* plain = ExtractedOf(*p, 2);
    const R::ExtractedCamera* flat = ExtractedOf(*p, 3);
    REQUIRE((world != nullptr && plain != nullptr && flat != nullptr));
    REQUIRE_MESSAGE((world->bloom && world->picture && world->bloomMips.size() == 8), "[bloom-extract] a Hdr 3D camera's Bloom and its eight levels (512)");
    CHECK_MESSAGE((world->bloom->prefilter.threshold == 1.0F && world->bloom->prefilter.thresholdSoftness == 0.5F), "[bloom-extract-values] its Bloom as put");
    CHECK_MESSAGE((!plain->bloom && plain->bloomMips.empty()), "[bloom-extract-no-hdr] Bloom without Hdr is not extracted");
    CHECK_MESSAGE((!flat->bloom && flat->bloomMips.empty()), "[bloom-extract-2d] Bloom on a 2D camera is not looked at");
    const R::RenderTextures& textures = *p->World("Render").GetWorld().Resource<R::RenderTextures>();
    const R::RenderShaders& shaders = *p->World("Render").GetWorld().Resource<R::RenderShaders>();
    bool shaped = true;
    for (std::size_t mip = 0; mip < world->bloomMips.size(); ++mip) {
        const R::RenderTargetDesc* desc = textures.FindTarget(world->bloomMips[mip]);
        const auto* size = desc != nullptr ? std::get_if<R::TargetSize>(&desc->size) : nullptr;
        shaped = shaped && size != nullptr && desc->format == R::RenderTargetFormat::Rgba16Float && desc->filter == R::TextureFilter::Linear &&
                 *size == R::TargetSize{1024U >> mip, 512U >> mip};
    }
    CHECK_MESSAGE(shaped, "[bloom-extract-chain] a fixed linear target per level: the 64 x 32 viewport scaled to 512 high, halved each level");

    const std::vector<R::RenderPass>& all = seen.back().all;
    const auto nameOf = [&](const R::RenderPass& pass) {
        const auto* f = std::get_if<R::PassFullscreen>(&pass);
        const std::string* name = f != nullptr ? shaders.NameOf(f->shader) : nullptr;
        return name != nullptr ? *name : std::string();
    };
    std::vector<std::size_t> blooms;
    std::size_t resolve = all.size();
    std::size_t post = all.size();
    std::size_t tonemap = all.size();
    for (std::size_t i = 0; i < all.size(); ++i) {
        const std::string name = nameOf(all[i]);
        if (name == "bloom_downsample.frag" || name == "bloom_upsample.frag") blooms.push_back(i);
        if (name == "post") post = i;
        if (name == "tonemapping.frag" && std::get<R::PassFullscreen>(all[i]).inputs == std::vector<R::TextureId>{world->picture->colour}) tonemap = i;
        if (const auto* r = std::get_if<R::PassResolve>(&all[i]); r != nullptr && r->target == world->picture->colour) resolve = i;
    }
    REQUIRE_MESSAGE(blooms.size() == 16, "[bloom-passes-count] eight downsamples, seven upsamples, the last onto the picture: the one camera's");
    CHECK_MESSAGE((resolve < blooms.front() && blooms.back() < post && post < tonemap && blooms.back() - blooms.front() == 15),
                  "[bloom-order] after the resolve, together, before the author's pass placed after its System, then the tonemapping");
    const auto& firstDown = std::get<R::PassFullscreen>(all[blooms.front()]);
    const auto& last = std::get<R::PassFullscreen>(all[blooms.back()]);
    CHECK_MESSAGE((firstDown.inputs == std::vector<R::TextureId>{world->picture->colour} && firstDown.target == world->bloomMips[0]),
                  "[bloom-extract-first] the first downsample reads the resolved picture into level 0");
    CHECK_MESSAGE((last.target == world->picture->colour && last.inputs == std::vector<R::TextureId>{world->bloomMips[0]} &&
                   last.viewport == R::PixelRect{0, 0, 64, 32} && last.blend == R::BlendMode::Premultiplied),
                  "[bloom-extract-last] the last upsample over the picture's viewport, premultiplied");
    CHECK_MESSAGE(!Unwritten(all, seen.back().retained, textures), "[bloom-rp3] every level drawn before it is read");

    const std::vector<R::TextureId> mips = world->bloomMips;
    Frames(*p);
    CHECK_MESSAGE((ExtractedOf(*p, 1)->bloomMips == mips && Count(seen.back().asks, 3) == 0), "[bloom-targets-kept] the same chain the next frame, none made");
    game.ResourceMut<C::CameraTargetSizes>()->Set(C::CameraTarget{0}, C::TargetSize{{64, 64}, 1.0F});
    Frames(*p);
    const R::ExtractedCamera* resized = ExtractedOf(*p, 1);
    const R::RenderTargetDesc* level0 = resized->bloomMips.empty() ? nullptr : textures.FindTarget(resized->bloomMips[0]);
    CHECK_MESSAGE((resized->bloomMips.size() == 8 && resized->bloomMips != mips && textures.FindTarget(mips[0]) == nullptr && Released(seen.back().asks, mips[7]) &&
                   level0 != nullptr && std::get<R::TargetSize>(level0->size) == R::TargetSize{512, 512}),
                  "[bloom-targets-resized] another viewport: the chain made again at its size, the old let go");
    const std::vector<R::TextureId> square = resized->bloomMips;
    game.Remove<R::Bloom>(1);
    Frames(*p);
    const std::vector<R::RenderPass>& after = seen.back().all;
    CHECK_MESSAGE((ExtractedOf(*p, 1)->bloomMips.empty() && textures.FindTarget(square[0]) == nullptr &&
                   std::none_of(after.begin(), after.end(), [&](const R::RenderPass& pass) { return nameOf(pass).rfind("bloom", 0) == 0; })),
                  "[bloom-targets-let-go] no Bloom: no chain, no bloom pass");
}

TEST_CASE("render_extract: a Hdr camera on a render target that does not update: drawn with a picture, then its target retained") {
    auto p = Make(Render({"entity_ids", "render_world", "camera_render", "sprite_render", "mesh_render"}));
    K::World& source = GameOf(*p);
    source.ResourceMut<C::CameraTargetSizes>()->Set(C::kMainTarget, C::TargetSize{{640, 360}, 1.0F});
    const C::CameraTarget monitor = source.ResourceMut<R::RenderTargets>()->Create(R::SourceTargetDesc{R::TargetSize{64, 32}});
    Camera3dAt(source, 1, 0);
    source.Insert(1, monitor);
    source.Insert(1, R::Hdr{});
    source.Insert(1, R::TargetUpdate{R::TargetUpdate::Mode::Disabled});
    Frames(*p);
    const R::TextureId* found = p->World("Render").GetWorld().Resource<R::TargetTextures>()->Find(monitor);
    REQUIRE(found != nullptr);
    const R::TextureId screen = *found;
    const R::ExtractedCamera* camera = ExtractedOf(*p, 1);
    REQUIRE_MESSAGE((camera != nullptr && camera->picture.has_value()), "[re-hdr-update-first-drawn] a target with no picture is drawn, its camera with its picture");
    const R::TextureId picture = camera->picture->colour;
    const R::RenderTextures& textures = *p->World("Render").GetWorld().Resource<R::RenderTextures>();
    const R::RenderShaders& shaders = *p->World("Render").GetWorld().Resource<R::RenderShaders>();
    CHECK_MESSAGE((PassesOn(seen[0].all, screen) > 0 && TonemapsOf(seen[0].all, picture, shaders) == 1 && !Retains(seen[0], screen) &&
                   !Unwritten(seen[0].all, seen[0].retained, textures)),
                  "[re-hdr-update-first-drawn] tonemapped onto the monitor, nothing retained, every sample drawn first");
    Frames(*p);
    CHECK_MESSAGE((Retains(seen[1], screen) && PassesOn(seen[1].all, screen) == 0 && ExtractedOf(*p, 1) == nullptr &&
                   Released(seen[1].asks, picture) && !Retains(seen[1], picture)),
                  "[re-hdr-update-waits] waiting, the monitor is retained and the camera's picture let go (not retained)");
    CHECK_MESSAGE(!Unwritten(seen[1].all, seen[1].retained, textures), "[re-hdr-update-rp3] nothing samples what was not drawn");
    source.Insert(1, R::TargetUpdate{R::TargetUpdate::Mode::Once});
    Frames(*p);
    const R::ExtractedCamera* again = ExtractedOf(*p, 1);
    CHECK_MESSAGE((again != nullptr && again->picture.has_value() && again->picture->colour != picture && TonemapsOf(seen[2].all, again->picture->colour, shaders) == 1 &&
                   !Unwritten(seen[2].all, seen[2].retained, textures)),
                  "[re-hdr-update-once-drawn] Once draws again, on a picture made again");
    Frames(*p);
    CHECK_MESSAGE(Retains(seen[3], screen), "[re-hdr-update-once-then-retained] then the monitor is retained");
}

namespace {

// A 3D camera at (0, 0, -5) looking along +Z on the main target, 100 x 100.
void Camera3dAt(K::World& world, const K::EntityId id) {
    world.ResourceMut<C::CameraTargetSizes>()->Set(C::CameraTarget{0}, C::TargetSize{{100, 100}, 1.0F});
    world.Insert(id, C::Camera{});
    world.Insert(id, C::Camera3d{});
    world.Insert(id, C::CameraTarget{});
    world.Insert(id, C::Projection{C::PerspectiveProjection{}});
    world.Insert(id, C::ComputedCamera{});
    world.Insert(id, C::CameraView{});
    Place(world, id, 0.0F, 0.0F, -5.0F);
}

const R::Pass3D* ScenePass() {
    for (const R::RenderPass& pass : seen.back().all) {
        if (const auto* p3 = std::get_if<R::Pass3D>(&pass)) return p3;
    }
    return nullptr;
}

} // namespace

TEST_CASE("render_extract: a 3D camera's pass holds the source's lights of its layers; its exposure and its ambient light") {
    auto p = Make(Render({"entity_ids", "render_world", "camera_render", "mesh_render"}));
    K::World& game = GameOf(*p);
    Camera3dAt(game, 2);
    game.Insert(2, R::Exposure{8.0F});
    R::Mesh3d mesh;
    mesh.model = HeldTriangle(1.0F);
    game.Insert(3, mesh);
    Place(game, 3, 0.0F, 0.0F, 0.0F);
    game.Insert(4, R::DirectionalLight{R::Color8{255, 255, 255, 255}, 2.0F});
    Place(game, 4, 0.0F, 10.0F, 0.0F);
    game.Insert(5, R::SpotLight{});
    Place(game, 5, 0.0F, 0.0F, 1.0F);
    game.Insert(6, R::PointLight{});
    Place(game, 6, 1.0F, 0.0F, 1.0F);
    game.Insert(7, R::PointLight{});
    game.Insert(7, R::RenderLayers{2});
    Place(game, 7, 0.0F, 0.0F, 1.0F);
    // A light without a GlobalTransform is not anywhere: not extracted.
    game.Insert(8, R::PointLight{});
    game.ResourceMut<R::GlobalAmbientLight>()->brightness = 20.0F;
    Frames(*p);
    const R::Pass3D* scene = ScenePass();
    REQUIRE(scene != nullptr);
    CHECK_MESSAGE(scene->lighting.directional.size() == 1, "[re-lights-directional] the directional light");
    REQUIRE_MESSAGE(scene->lighting.points.size() == 2, "[re-lights-layers] the point and spot lights of its layer that have a place");
    CHECK_MESSAGE((scene->lighting.points[0].spotScale == 0.0F && scene->lighting.points[1].spotScale > 0.0F),
                  "[re-lights-order] the point light (entity 6) before the spot light (entity 5)");
    CHECK_MESSAGE(scene->lighting.exposure == R::Exposure{8.0F}.Scale(), "[re-exposure] its Exposure's scale");
    CHECK_MESSAGE(scene->lighting.ambient.x == 20.0F, "[re-ambient-global] the source's GlobalAmbientLight");
    CHECK_MESSAGE(scene->lighting.tonemapping == static_cast<std::uint8_t>(R::Tonemapping{}.method), "[re-lights-curve] its curve: the default");
    game.Insert(2, R::AmbientLight{R::Color8{255, 255, 255, 255}, 3.0F});
    for (K::EntityId e = 20; e < 20 + 11; ++e) {
        game.Insert(e, R::DirectionalLight{});
        Place(game, e, 0.0F, 0.0F, 0.0F);
    }
    Frames(*p);
    scene = ScenePass();
    REQUIRE(scene != nullptr);
    CHECK_MESSAGE(scene->lighting.ambient.x == 3.0F, "[re-ambient-own] its own AmbientLight");
    CHECK_MESSAGE(scene->lighting.directional.size() == 10, "[re-lights-limit] ten directional lights at most");
    const auto* status = std::as_const(p->Buffer()).Find<GYO::Engine::MeshRender::MeshRenderStatus>();
    REQUIRE(status != nullptr);
    CHECK_MESSAGE(status->LightsDropped() == 2, "[re-lights-dropped] the two left out are counted for the program");
}

TEST_CASE("render_extract: a shadowed sun draws its cascades in the camera's Prepass before its scene; its casters; receivers and bounds extracted") {
    auto p = Make(Render({"entity_ids", "render_world", "camera_render", "mesh_render"}));
    K::World& game = GameOf(*p);
    Camera3dAt(game, 2);
    game.Insert(2, R::ShadowFilteringMethod{R::ShadowFilteringMethod::Method::Hardware2x2});
    R::Mesh3d mesh;
    mesh.model = HeldTriangle(1.0F);
    game.Insert(3, mesh);
    Place(game, 3, 0.0F, 0.0F, 0.0F);
    game.Insert(3, R::NotShadowReceiver{});
    game.Insert(3, R::Aabb{GYO::Engine::Math::Aabb{{0.0F, 0.0F, 0.0F}, {1.0F, 1.0F, 0.0F}}});
    game.Insert(5, mesh);
    Place(game, 5, 0.5F, 0.0F, 0.0F);
    game.Insert(5, R::NotShadowCaster{});
    R::DirectionalLight sun;
    sun.shadowMapsEnabled = true;
    game.Insert(4, sun);
    R::CascadeShadowConfigBuilder two;
    two.numCascades = 2;
    game.Insert(4, R::CascadeShadowConfigOf(two));
    Place(game, 4, 0.0F, 10.0F, 0.0F);
    game.SetResource(R::DirectionalLightShadowMap{1000});
    Frames(*p);
    std::vector<const R::PassDepth*> shadows;
    std::size_t sceneAt = 0;
    const std::vector<R::RenderPass>& all = seen.back().all;
    for (std::size_t i = 0; i < all.size(); ++i) {
        if (const auto* depth = std::get_if<R::PassDepth>(&all[i])) shadows.push_back(depth);
        if (std::holds_alternative<R::Pass3D>(all[i])) sceneAt = i;
    }
    REQUIRE_MESSAGE(shadows.size() == 2, "[re-shadow-passes] one depth-only pass per cascade of its CascadeShadowConfig");
    CHECK_MESSAGE((shadows[0]->layer == 0 && shadows[1]->layer == 1 && shadows[0]->target == shadows[1]->target && sceneAt > 1),
                  "[re-shadow-prepass] layers 0 and 1 of one array, before the scene");
    CHECK_MESSAGE((shadows[0]->draws.size() == 1 && shadows[0]->instances.size() == 1), "[re-shadow-casters] the caster drawn, the NotShadowCaster not");
    const R::Pass3D* scene = ScenePass();
    REQUIRE(scene != nullptr);
    REQUIRE(scene->lighting.directional.size() == 1);
    CHECK_MESSAGE((scene->lighting.shadows == shadows[0]->target && scene->lighting.directional[0].shadow &&
                   scene->lighting.directional[0].shadow->cascades.size() == 2 && scene->lighting.directional[0].shadow->firstLayer == 0),
                  "[re-shadow-view] the scene's view has the array and the sun's two cascades");
    const auto* status = std::as_const(p->Buffer()).Find<GYO::Engine::MeshRender::MeshRenderStatus>();
    CHECK_MESSAGE((status != nullptr && status->ShadowCascadesDropped() == 0), "[re-shadow-none-dropped] every cascade cut: none counted for the program");
    CHECK_MESSAGE(scene->lighting.shadowFiltering == GYO_SHADOW_FILTER_HARDWARE_2X2, "[re-shadow-filter] its camera's ShadowFilteringMethod");
    bool flagged = false;
    for (const R::Instance3D& instance : scene->instances) flagged = flagged || instance.flags == R::kInstanceNotShadowReceiver;
    CHECK_MESSAGE(flagged, "[re-shadow-receiver] the NotShadowReceiver's instance flagged");
    const R::RenderTextures& textures = *p->World("Render").GetWorld().Resource<R::RenderTextures>();
    const R::RenderTargetDesc* array = textures.FindTarget(shadows[0]->target);
    CHECK_MESSAGE((array != nullptr && std::get<R::TargetSize>(array->size) == R::TargetSize{1024, 1024} && array->layers == 2),
                  "[re-shadow-map-size] the DirectionalLightShadowMap's size, up to a power of two");
    const auto& items = p->World("Render").GetWorld().Resource<R::Extracted3dItems>()->items;
    REQUIRE(items.size() == 2);
    CHECK_MESSAGE((items[0].worldBounds.has_value() && items[0].worldBounds->maximum.x == 1.0F && !items[1].worldBounds.has_value()),
                  "[re-shadow-bounds] its Aabb through its GlobalTransform; none without one");
}

TEST_CASE("render_extract: two cameras share the shadow array: each draws its cascades in its own Prepass; then its scene reads them") {
    auto p = Make(Render({"entity_ids", "render_world", "camera_render", "mesh_render"}));
    K::World& game = GameOf(*p);
    Camera3dAt(game, 2);
    Camera3dAt(game, 8, 1);
    game.Insert(8, R::ClearColorConfig{R::ClearColorConfig::Mode::None, {}});
    R::Mesh3d mesh;
    mesh.model = HeldTriangle(1.0F);
    game.Insert(3, mesh);
    Place(game, 3, 0.0F, 0.0F, 0.0F);
    R::DirectionalLight sun;
    sun.shadowMapsEnabled = true;
    game.Insert(4, sun);
    R::CascadeShadowConfigBuilder two;
    two.numCascades = 2;
    game.Insert(4, R::CascadeShadowConfigOf(two));
    Place(game, 4, 0.0F, 10.0F, 0.0F);
    Frames(*p);
    // The passes in order: 'D' a cascade's depth-only pass (its layer), 'S' a scene.
    std::string order;
    std::vector<std::uint32_t> layers;
    std::vector<R::TextureId> arrays;
    for (const R::RenderPass& pass : seen.back().all) {
        if (const auto* depth = std::get_if<R::PassDepth>(&pass)) {
            order += 'D';
            layers.push_back(depth->layer);
            arrays.push_back(depth->target);
        } else if (const auto* scene = std::get_if<R::Pass3D>(&pass)) {
            order += 'S';
            if (scene->lighting.shadows) arrays.push_back(*scene->lighting.shadows);
        }
    }
    CHECK_MESSAGE(order == "DDSDDS", "[re-shadow-cameras] each camera's two cascades, then its scene, camera by camera");
    CHECK_MESSAGE((layers == std::vector<std::uint32_t>{0, 1, 0, 1}), "[re-shadow-cameras-layers] each camera from layer 0");
    CHECK_MESSAGE((arrays.size() == 6 && std::all_of(arrays.begin(), arrays.end(), [&](const R::TextureId id) { return id == arrays.front(); })),
                  "[re-shadow-cameras-array] one array for both, each scene reading it");
    // No frame takes it once the sun's shadows are off: render_world's RenderTargetCache lets it go kCachedTargetFrames
    // frames later.
    const R::TextureId array = arrays.front();
    const R::RenderTextures& textures = *p->World("Render").GetWorld().Resource<R::RenderTextures>();
    sun.shadowMapsEnabled = false;
    game.Insert(4, sun);
    Frames(*p);
    CHECK_MESSAGE(textures.FindTarget(array) != nullptr, "[re-shadow-array-kept] kept the frame after");
    Frames(*p, static_cast<int>(R::kCachedTargetFrames));
    CHECK_MESSAGE(textures.FindTarget(array) == nullptr, "[re-shadow-array-released] let go when no frame takes it");
}

TEST_CASE("render_extract: a shadowed point and spot light draw their views once before the cameras; both scenes read them") {
    auto p = Make(Render({"entity_ids", "render_world", "camera_render", "mesh_render"}));
    K::World& game = GameOf(*p);
    Camera3dAt(game, 2);
    Camera3dAt(game, 8, 1);
    game.Insert(8, R::ClearColorConfig{R::ClearColorConfig::Mode::None, {}});
    R::Mesh3d mesh;
    mesh.model = HeldTriangle(1.0F);
    game.Insert(3, mesh);
    Place(game, 3, 0.0F, 0.0F, 0.0F);
    // Bounded: culled by each view (one without bounds reaches every face).
    game.Insert(3, R::Aabb{GYO::Engine::Math::Aabb{{0.0F, 0.0F, 0.0F}, {1.0F, 1.0F, 0.0F}}});
    R::PointLight point;
    point.shadowMapsEnabled = true;
    game.Insert(4, point);
    Place(game, 4, 0.5F, 3.0F, 0.0F);
    R::SpotLight spot;
    spot.shadowMapsEnabled = true;
    game.Insert(6, spot);
    Place(game, 6, 0.0F, 0.0F, -2.0F);
    game.SetResource(R::PointLightShadowMap{300});
    Frames(*p);
    // The passes in order: 'D' a depth-only pass, 'S' a scene.
    std::string order;
    std::vector<const R::PassDepth*> depths;
    std::vector<const R::Pass3D*> scenes;
    for (const R::RenderPass& pass : seen.back().all) {
        if (const auto* depth = std::get_if<R::PassDepth>(&pass)) {
            order += 'D';
            depths.push_back(depth);
        } else if (const auto* scene = std::get_if<R::Pass3D>(&pass)) {
            order += 'S';
            scenes.push_back(scene);
        }
    }
    REQUIRE_MESSAGE(order == "DDDDDDDSS", "[re-punctual-before] the point light's six faces and the spot light's view once, before both cameras");
    const R::TextureId cubes = depths[0]->target;
    bool faces = true;
    for (std::uint32_t f = 0; f < 6; ++f) faces = faces && depths[f]->target == cubes && depths[f]->layer == f;
    CHECK_MESSAGE((faces && depths[6]->target != cubes && depths[6]->layer == 0), "[re-punctual-layers] the faces on cube 0's layers; the spot on the array's layer 0");
    CHECK_MESSAGE((depths[3]->draws.size() == 1 && depths[2]->draws.empty()), "[re-punctual-casters] the mesh below the light drawn in face -Y, not in +Y");
    bool read = scenes.size() == 2;
    for (const R::Pass3D* scene : scenes) {
        read = read && scene->lighting.pointShadows == cubes && scene->lighting.shadows == depths[6]->target && scene->lighting.points.size() == 2 &&
               std::holds_alternative<R::ViewCubeShadow>(scene->lighting.points[0].shadow) &&
               std::holds_alternative<R::ViewSpotShadow>(scene->lighting.points[1].shadow);
    }
    CHECK_MESSAGE(read, "[re-punctual-view] each scene's view: the point shadows, the array, each light its shadow");
    const R::RenderTextures& textures = *p->World("Render").GetWorld().Resource<R::RenderTextures>();
    const R::RenderTargetDesc* desc = textures.FindTarget(cubes);
    CHECK_MESSAGE((desc != nullptr && desc->shape == R::TargetShape::CubeArray && desc->layers == 6 &&
                   std::get<R::TargetSize>(desc->size) == R::TargetSize{512, 512}),
                  "[re-punctual-map-size] a cube array of one cube, the PointLightShadowMap's size up to a power of two");
    const auto* status = std::as_const(p->Buffer()).Find<GYO::Engine::MeshRender::MeshRenderStatus>();
    CHECK_MESSAGE((status != nullptr && status->ShadowMapsDropped() == 0), "[re-punctual-none-dropped] room for both: none counted");
}

TEST_CASE("render_extract: a shadowed spot light takes the shadow array's layer after the cameras' cascades") {
    auto p = Make(Render({"entity_ids", "render_world", "camera_render", "mesh_render"}));
    K::World& game = GameOf(*p);
    Camera3dAt(game, 2);
    R::Mesh3d mesh;
    mesh.model = HeldTriangle(1.0F);
    game.Insert(3, mesh);
    Place(game, 3, 0.0F, 0.0F, 0.0F);
    R::DirectionalLight sun;
    sun.shadowMapsEnabled = true;
    game.Insert(4, sun);
    R::CascadeShadowConfigBuilder two;
    two.numCascades = 2;
    game.Insert(4, R::CascadeShadowConfigOf(two));
    Place(game, 4, 0.0F, 10.0F, 0.0F);
    R::SpotLight spot;
    spot.shadowMapsEnabled = true;
    game.Insert(6, spot);
    Place(game, 6, 0.0F, 0.0F, -2.0F);
    Frames(*p);
    std::vector<const R::PassDepth*> depths;
    for (const R::RenderPass& pass : seen.back().all) {
        if (const auto* depth = std::get_if<R::PassDepth>(&pass)) depths.push_back(depth);
    }
    REQUIRE_MESSAGE(depths.size() == 3, "[re-spot-passes] the spot light's view, then the sun's two cascades");
    CHECK_MESSAGE((depths[0]->layer == 2 && depths[1]->layer == 0 && depths[2]->layer == 1 && depths[0]->target == depths[1]->target),
                  "[re-spot-after-cascades] the spot light on layer 2 of the same array, after the cascades' 0 and 1");
    const R::RenderTextures& textures = *p->World("Render").GetWorld().Resource<R::RenderTextures>();
    const R::RenderTargetDesc* array = textures.FindTarget(depths[0]->target);
    CHECK_MESSAGE((array != nullptr && array->layers == 3), "[re-spot-array-layers] the array holds the cascades and the spot light");
}

TEST_CASE("render_extract: SSAO draws the opaque meshes' prepass, its three compute passes, then the scene on the prepass depth reading the occlusion") {
    auto p = Make(Render({"entity_ids", "render_world", "camera_render", "mesh_render"}));
    K::World& game = GameOf(*p);
    game.ResourceMut<C::CameraTargetSizes>()->Set(C::CameraTarget{0}, C::TargetSize{{40, 24}, 1.0F});
    Camera3dAt(game, 2, 0);
    game.Insert(2, R::ScreenSpaceAmbientOcclusion{});
    R::Mesh3d opaque;
    opaque.model = HeldTriangle(1.0F);
    game.Insert(3, opaque);
    Place(game, 3, 0.0F, 0.0F, 0.0F);
    R::Mesh3d blended = opaque;
    blended.blend = R::BlendMode::Alpha;
    game.Insert(4, blended);
    Place(game, 4, 0.5F, 0.0F, 0.0F);
    Frames(*p);
    const std::vector<R::RenderPass>& all = seen.back().all;
    const R::RenderShaders& shaders = *p->World("Render").GetWorld().Resource<R::RenderShaders>();
    const R::RenderTextures& textures = *p->World("Render").GetWorld().Resource<R::RenderTextures>();
    std::size_t prepassAt = all.size();
    std::size_t sceneAt = all.size();
    std::vector<std::size_t> computesAt;
    for (std::size_t i = 0; i < all.size(); ++i) {
        if (std::holds_alternative<R::PassDepth>(all[i])) prepassAt = i;
        if (std::holds_alternative<R::PassCompute>(all[i])) computesAt.push_back(i);
        if (std::holds_alternative<R::Pass3D>(all[i])) sceneAt = i;
    }
    REQUIRE_MESSAGE((prepassAt < all.size() && sceneAt < all.size() && computesAt.size() == 3), "[pp-world-passes] a prepass, three compute passes, a scene");
    CHECK_MESSAGE((prepassAt < computesAt[0] && computesAt[2] < sceneAt), "[pp-world-order] the prepass, then SSAO, then the scene (its Prepass phase)");
    const auto& prepass = std::get<R::PassDepth>(all[prepassAt]);
    const auto& scene = std::get<R::Pass3D>(all[sceneAt]);
    const R::ExtractedCamera* camera = ExtractedOf(*p, 2);
    REQUIRE(camera != nullptr);
    CHECK_MESSAGE((scene.depth && prepass.target == *scene.depth && prepass.clearDepth && !scene.clearDepth),
                  "[pp-world-depth] the prepass clears the scene's depth; the scene keeps it");
    CHECK_MESSAGE((prepass.normals && prepass.normals == camera->normals && textures.FindTarget(*prepass.normals) != nullptr &&
                   textures.FindTarget(*prepass.normals)->format == R::RenderTargetFormat::Rgb10a2Unorm),
                  "[pp-world-normals] SSAO asks for the normals: the camera's normal target");
    CHECK_MESSAGE((scene.draws.size() == 2 && prepass.draws.size() == 1 && prepass.instances.size() == scene.instances.size()),
                  "[pp-world-opaque] the opaque mesh in the prepass, the blended one not");
    REQUIRE(camera->ssaoPictures.has_value());
    const auto names = [&](const std::size_t i) {
        const std::string* name = shaders.NameOf(std::get<R::PassCompute>(all[i]).shader);
        return name != nullptr ? *name : std::string();
    };
    CHECK_MESSAGE((names(computesAt[0]) == "ssao_preprocess_depth.comp" && names(computesAt[1]) == "ssao.comp" && names(computesAt[2]) == "ssao_spatial_denoise.comp"),
                  "[pp-world-shaders] Bevy's three: the depth chain, the occlusion, the denoise");
    const auto& denoise = std::get<R::PassCompute>(all[computesAt[2]]);
    CHECK_MESSAGE((camera->depthCopy && prepass.depthCopy == camera->depthCopy && scene.lighting.prepassDepth == camera->depthCopy &&
                   textures.FindTarget(*camera->depthCopy) != nullptr && textures.FindTarget(*camera->depthCopy)->format == R::RenderTargetFormat::Depth),
                  "[pp-world-depth-copy] the prepass copies its depth to the camera's copy; the scene's view samples it (E3)");
    CHECK_MESSAGE((scene.lighting.ambientOcclusion == camera->ssaoPictures->occlusion && denoise.outputs.size() == 1 &&
                   denoise.outputs[0].target == camera->ssaoPictures->occlusion),
                  "[pp-world-occlusion] the scene's view reads what the denoise writes");
    CHECK_MESSAGE(std::get<R::PassCompute>(all[computesAt[0]]).inputs == std::vector<R::TextureId>{prepass.target}, "[pp-world-chain-input] the chain from the prepass depth");
    CHECK_MESSAGE(!Unwritten(all, seen.back().retained, textures), "[pp-world-rp3] every picture written before it is read");
    const auto* status = std::as_const(p->Buffer()).Find<GYO::Engine::MeshRender::MeshRenderStatus>();
    CHECK_MESSAGE((status != nullptr && status->SsaoSkipped() == 0), "[pp-world-none-skipped] none skipped");

    // Multisampled: the prepass is drawn, SSAO is not (Bevy's SSAO wants one sample), counted for the program.
    const R::SsaoPictures gone = *camera->ssaoPictures;
    game.Insert(2, R::Msaa{});
    Frames(*p);
    const std::vector<R::RenderPass>& msaa = seen.back().all;
    CHECK_MESSAGE((std::none_of(msaa.begin(), msaa.end(), [](const R::RenderPass& pass) { return std::holds_alternative<R::PassCompute>(pass); }) &&
                   std::any_of(msaa.begin(), msaa.end(), [](const R::RenderPass& pass) { return std::holds_alternative<R::PassDepth>(pass); }) &&
                   status->SsaoSkipped() == 1 && textures.FindTarget(gone.occlusion) == nullptr),
                  "[pp-world-msaa-skipped] no SSAO with Msaa, counted; its pictures let go");

    // A depth prepass alone: no normals, no compute pass; the scene keeps its depth.
    game.Remove<R::Msaa>(2);
    game.Remove<R::ScreenSpaceAmbientOcclusion>(2);
    game.Insert(2, R::DepthPrepass{});
    Frames(*p);
    const std::vector<R::RenderPass>& depthOnly = seen.back().all;
    const auto prepassOnly = std::find_if(depthOnly.begin(), depthOnly.end(), [](const R::RenderPass& pass) { return std::holds_alternative<R::PassDepth>(pass); });
    REQUIRE(prepassOnly != depthOnly.end());
    CHECK_MESSAGE((!std::get<R::PassDepth>(*prepassOnly).normals &&
                   std::none_of(depthOnly.begin(), depthOnly.end(), [](const R::RenderPass& pass) { return std::holds_alternative<R::PassCompute>(pass); }) &&
                   ScenePass() != nullptr && !ScenePass()->clearDepth && !ScenePass()->lighting.ambientOcclusion && status->SsaoSkipped() == 0),
                  "[pp-world-depth-only] DepthPrepass: the depth alone");
    CHECK_MESSAGE((ScenePass()->lighting.prepassDepth && ScenePass()->lighting.prepassDepth == std::get<R::PassDepth>(*prepassOnly).depthCopy),
                  "[pp-world-depth-only-copy] DepthPrepass alone: its copy all the same, for the decals");

    // None: no prepass, the scene clears its own depth.
    game.Remove<R::DepthPrepass>(2);
    Frames(*p);
    const std::vector<R::RenderPass>& none = seen.back().all;
    CHECK_MESSAGE((std::none_of(none.begin(), none.end(), [](const R::RenderPass& pass) { return std::holds_alternative<R::PassDepth>(pass); }) &&
                   ScenePass() != nullptr && ScenePass()->clearDepth && !ScenePass()->lighting.prepassDepth),
                  "[pp-world-none] no marker: no prepass, no depth to sample");
}

TEST_CASE("render_extract: a material's picture sampled decoded and as stored is two textures; each format once") {
    auto p = Make(Render({"entity_ids", "render_world", "camera_render", "mesh_render"}));
    K::World& game = GameOf(*p);
    Camera3dAt(game, 2);
    R::StandardMaterial material;
    material.baseColorTexture = Picture();
    material.ormTexture = std::get<std::shared_ptr<const I::ImageData>>(material.baseColorTexture);
    const auto made = std::make_shared<const R::Material3d>(R::StandardMaterialOf(material));
    const auto triangle = HeldTriangle(1.0F);
    for (K::EntityId e = 3; e < 5; ++e) {
        R::Mesh3d mesh;
        mesh.model = triangle;
        game.Insert(e, mesh);
        game.Insert(e, R::MeshMaterial3d{made});
        Place(game, e, 0.0F, 0.0F, 0.0F);
    }
    Frames(*p);
    std::vector<R::TextureFormat> formats;
    for (const R::TextureOp& op : seen.back().asks) {
        if (const auto* create = std::get_if<R::TextureCreate>(&op)) formats.push_back(create->desc.format);
    }
    REQUIRE_MESSAGE(formats.size() == 2, "[re-texture-formats] one picture in two formats: two textures, once for both meshes");
    CHECK_MESSAGE((std::count(formats.begin(), formats.end(), R::TextureFormat::Rgba8UnormSrgb) == 1 &&
                   std::count(formats.begin(), formats.end(), R::TextureFormat::Rgba8Unorm) == 1),
                  "[re-texture-formats-kinds] the base colour decoded, the ORM as stored");
    const R::Pass3D* scene = ScenePass();
    REQUIRE(scene != nullptr);
    CHECK_MESSAGE((scene->draws.size() == 1 && scene->draws[0].instanceCount == 2), "[re-standard-batched] one material's two meshes: one draw");
}

// ---- Temporal anti-aliasing (render-pipeline D declaration section 3, D3-2 and D3-3).

namespace {

// The TAA pass of a frame's passes (the full-screen pass with another target), or nullptr; at its index.
const R::PassFullscreen* TaaPassOf(const std::vector<R::RenderPass>& passes, std::size_t* at = nullptr) {
    for (std::size_t i = 0; i < passes.size(); ++i) {
        const auto* f = std::get_if<R::PassFullscreen>(&passes[i]);
        if (f != nullptr && !f->moreTargets.empty()) {
            if (at != nullptr) *at = i;
            return f;
        }
    }
    return nullptr;
}

template <class Pass>
const Pass* FirstOf(const std::vector<R::RenderPass>& passes) {
    for (const R::RenderPass& pass : passes) {
        if (const auto* p = std::get_if<Pass>(&pass)) return p;
    }
    return nullptr;
}

bool SameMatrix(const M::Matrix4& a, const M::Matrix4& b) { return a.values == b.values; }

} // namespace

TEST_CASE("render_extract: TAA: a prepass with motion, the TAA pass first in PostProcess, then bloom, tonemapping and FXAA; its reset written back in the next First") {
    auto p = Make(Render({"entity_ids", "render_world", "camera_render", "mesh_render"}));
    K::World& game = GameOf(*p);
    game.ResourceMut<C::CameraTargetSizes>()->Set(C::CameraTarget{0}, C::TargetSize{{40, 24}, 1.0F});
    Camera3dAt(game, 2, 0);
    game.Insert(2, R::Hdr{});
    game.Insert(2, R::Bloom{});
    game.Insert(2, R::Fxaa{});
    game.Insert(2, R::TemporalAntiAliasing{});
    game.Insert(2, R::CameraCut{true});
    R::Mesh3d mesh;
    mesh.model = HeldTriangle(1.0F);
    game.Insert(3, mesh);
    Place(game, 3, 0.0F, 0.0F, 0.0F);
    Frames(*p);
    const R::RenderTextures& textures = *p->World("Render").GetWorld().Resource<R::RenderTextures>();
    const R::RenderShaders& shaders = *p->World("Render").GetWorld().Resource<R::RenderShaders>();
    const R::ExtractedCamera* camera = ExtractedOf(*p, 2);
    REQUIRE((camera != nullptr && camera->taa.has_value() && camera->motion.has_value()));
    const std::vector<R::RenderPass>& first = seen.back().all;
    const auto* prepass = FirstOf<R::PassDepth>(first);
    REQUIRE_MESSAGE(prepass != nullptr, "[taa-world-prepass] TAA brings a depth prepass (Bevy's required DepthPrepass)");
    CHECK_MESSAGE((prepass->motion == camera->motion && textures.FindTarget(*camera->motion) != nullptr &&
                   textures.FindTarget(*camera->motion)->format == R::RenderTargetFormat::Rg16Float && !prepass->normals),
                  "[taa-world-motion] its motion target, Rg16Float; no normals asked");
    CHECK_MESSAGE((prepass->previousInstances.size() == prepass->instances.size() && SameMatrix(prepass->motionClipFromWorld, camera->view.clipFromWorld)),
                  "[taa-world-motion-views] the frame before's instances beside its own; this frame's view unjittered");
    std::size_t taaAt = first.size();
    const R::PassFullscreen* taa = TaaPassOf(first, &taaAt);
    REQUIRE_MESSAGE(taa != nullptr, "[taa-world-pass] a TAA pass");
    CHECK_MESSAGE((camera->taa->reset && taa->inputs[1] == taa->inputs[0] && taa->moreTargets == std::vector<R::TextureId>{camera->taa->write}),
                  "[taa-world-first-reset] the first frame resets: no history read");
    std::size_t tonemapAt = first.size();
    std::size_t bloomAt = first.size();
    std::size_t fxaaAt = first.size();
    for (std::size_t i = 0; i < first.size(); ++i) {
        const auto* f = std::get_if<R::PassFullscreen>(&first[i]);
        const std::string* name = f != nullptr ? shaders.NameOf(f->shader) : nullptr;
        if (name == nullptr) continue;
        if (*name == "tonemapping.frag" && tonemapAt == first.size()) tonemapAt = i;
        if (*name == "bloom_downsample.frag" && bloomAt == first.size()) bloomAt = i;
        if (*name == "fxaa.frag" && fxaaAt == first.size()) fxaaAt = i;
    }
    CHECK_MESSAGE((taaAt < bloomAt && bloomAt < tonemapAt && tonemapAt < fxaaAt && fxaaAt < first.size()), "[taa-world-order] TAA, then bloom, then tonemapping, then FXAA");
    const auto* bloomPass = bloomAt < first.size() ? std::get_if<R::PassFullscreen>(&first[bloomAt]) : nullptr;
    CHECK_MESSAGE((bloomPass != nullptr && !bloomPass->inputs.empty() && bloomPass->inputs[0] == taa->target),
                  "[taa-world-bloom-reads] bloom reads what TAA wrote (the camera's current picture)");
    const auto* tonemapPass = tonemapAt < first.size() ? std::get_if<R::PassFullscreen>(&first[tonemapAt]) : nullptr;
    CHECK_MESSAGE((tonemapPass != nullptr && !tonemapPass->inputs.empty() && tonemapPass->inputs[0] == taa->target),
                  "[taa-world-tonemapping-reads] tonemapping reads the current picture (TAA's, bloom added onto it), not the scene's");
    CHECK_MESSAGE(!Unwritten(first, seen.back().retained, textures), "[taa-world-rp3-reset] every picture written before it is read");
    CHECK_MESSAGE(game.Get<R::CameraCut>(2)->reset, "[taa-world-reset-kept] still reset at the end of the frame it was extracted in");

    Frames(*p);
    camera = ExtractedOf(*p, 2);
    REQUIRE((camera != nullptr && camera->taa.has_value()));
    const std::vector<R::RenderPass>& second = seen.back().all;
    const R::PassFullscreen* taa2 = TaaPassOf(second);
    REQUIRE(taa2 != nullptr);
    CHECK_MESSAGE((!game.Get<R::CameraCut>(2)->reset && !camera->taa->reset), "[taa-world-reset-settled] false from the next First on");
    CHECK_MESSAGE((taa2->inputs[1] == camera->taa->read &&
                   std::find(seen.back().retained.begin(), seen.back().retained.end(), camera->taa->read) != seen.back().retained.end()),
                  "[taa-world-retained] the history the frame before wrote is read, retained");
    CHECK_MESSAGE(!Unwritten(second, seen.back().retained, textures), "[taa-world-rp3] every picture written before it is read");
    const auto* scene = FirstOf<R::Pass3D>(second);
    REQUIRE(scene != nullptr);
    CHECK_MESSAGE((SameMatrix(scene->clipFromWorld, camera->taa->jitteredClipFromWorld) && !SameMatrix(scene->clipFromWorld, camera->view.clipFromWorld)),
                  "[taa-world-jittered] the scene is drawn jittered (jitter 1); the camera's view is not");
    const auto* prepass2 = FirstOf<R::PassDepth>(second);
    REQUIRE(prepass2 != nullptr);
    CHECK_MESSAGE((SameMatrix(prepass2->clipFromWorld, scene->clipFromWorld) && SameMatrix(prepass2->motionClipFromWorld, camera->view.clipFromWorld)),
                  "[taa-world-prepass-jittered] the prepass's depth jittered as the scene's; its motion by the unjittered views");

    game.Insert(2, R::CameraCut{true});
    Frames(*p);
    camera = ExtractedOf(*p, 2);
    REQUIRE((camera != nullptr && camera->taa.has_value()));
    CHECK_MESSAGE(camera->taa->reset, "[taa-world-reset-again] the game's reset (a cut): the history starts again");
    Frames(*p);
    CHECK_MESSAGE(!game.Get<R::CameraCut>(2)->reset, "[taa-world-reset-again-settled] and is written back");
}

TEST_CASE("render_extract: TAA on a multisampled camera is not drawn, counted; taken off, its histories are let go; back, new ones") {
    auto p = Make(Render({"entity_ids", "render_world", "camera_render", "mesh_render"}));
    K::World& game = GameOf(*p);
    game.ResourceMut<C::CameraTargetSizes>()->Set(C::CameraTarget{0}, C::TargetSize{{40, 24}, 1.0F});
    Camera3dAt(game, 2, 0);
    game.Insert(2, R::TemporalAntiAliasing{});
    R::Mesh3d mesh;
    mesh.model = HeldTriangle(1.0F);
    game.Insert(3, mesh);
    Place(game, 3, 0.0F, 0.0F, 0.0F);
    Frames(*p, 2);
    const auto* histories = p->World("Render").GetWorld().Resource<R::CameraHistories>();
    const R::RenderTextures& textures = *p->World("Render").GetWorld().Resource<R::RenderTextures>();
    REQUIRE((histories != nullptr && histories->Of(2) != nullptr));
    const R::CameraHistories::Entry drawn = *histories->Of(2);
    const auto* status = std::as_const(p->Buffer()).Find<GYO::Engine::MeshRender::MeshRenderStatus>();
    REQUIRE(status != nullptr);
    CHECK_MESSAGE(status->TaaSkipped() == 0, "[taa-world-none-skipped] drawn, none skipped");

    game.Insert(2, R::Msaa{});
    Frames(*p);
    const R::ExtractedCamera* camera = ExtractedOf(*p, 2);
    REQUIRE(camera != nullptr);
    CHECK_MESSAGE((!camera->taa && camera->taaSkipped && status->TaaSkipped() == 1 && TaaPassOf(seen.back().all) == nullptr &&
                   FirstOf<R::PassDepth>(seen.back().all) == nullptr),
                  "[taa-world-msaa-skipped] Msaa: no TAA, no prepass of its own (Bevy asks for Msaa::Off), counted");
    CHECK_MESSAGE((histories->Of(2) == nullptr && textures.FindTarget((*drawn.taa)[0]) == nullptr), "[taa-world-msaa-let-go] its histories let go");

    game.Remove<R::Msaa>(2);
    game.Remove<R::TemporalAntiAliasing>(2);
    Frames(*p);
    camera = ExtractedOf(*p, 2);
    REQUIRE(camera != nullptr);
    const auto* scene = FirstOf<R::Pass3D>(seen.back().all);
    REQUIRE(scene != nullptr);
    CHECK_MESSAGE((!camera->taa && !camera->taaSkipped && status->TaaSkipped() == 0 && !camera->picture && SameMatrix(scene->clipFromWorld, camera->view.clipFromWorld)),
                  "[taa-world-off] no TAA: no picture of its own, the scene unjittered");

    game.Insert(2, R::TemporalAntiAliasing{});
    game.Insert(2, R::CameraCut{false});
    Frames(*p);
    camera = ExtractedOf(*p, 2);
    REQUIRE((camera != nullptr && camera->taa.has_value()));
    CHECK_MESSAGE((camera->taa->reset && histories->Of(2) != nullptr), "[taa-world-back] back: new histories, reset whatever its CameraCut says");
}

TEST_CASE("render_extract: world_render keeps a TAA camera's meshes' frame before in First; none without a TAA camera; a skinned mesh's pose too") {
    auto p = Make(Render({"entity_ids", "render_world", "camera_render", "mesh_render"}));
    K::World& game = GameOf(*p);
    game.ResourceMut<C::CameraTargetSizes>()->Set(C::CameraTarget{0}, C::TargetSize{{40, 24}, 1.0F});
    Camera3dAt(game, 2, 0);
    R::Mesh3d mesh;
    mesh.model = HeldTriangle(1.0F);
    game.Insert(3, mesh);
    // Off the origin, so its place is not the identity a default frame before would be.
    Place(game, 3, 0.0F, 0.5F, 0.0F);
    game.Insert(3, R::SkinPose{{M::MakeTranslation(M::Vec3{0.25F, 0.0F, 0.0F})}});
    Frames(*p, 2);
    CHECK_MESSAGE((game.Get<R::PreviousGlobalTransform>(3) == nullptr && game.Get<R::PreviousSkinPose>(3) == nullptr),
                  "[taa-world-previous-none] no TAA camera: nothing kept (a World without one pays nothing)");

    game.Insert(2, R::TemporalAntiAliasing{});
    Frames(*p);
    const R::PreviousGlobalTransform* kept = game.Get<R::PreviousGlobalTransform>(3);
    const R::PreviousSkinPose* pose = game.Get<R::PreviousSkinPose>(3);
    REQUIRE_MESSAGE((kept != nullptr && pose != nullptr), "[taa-world-previous-made] a TAA camera: each Mesh3d gets its frame before");
    CHECK_MESSAGE((SameMatrix(kept->matrix, game.Get<T::GlobalTransform>(3)->matrix) && pose->nodes.size() == 1 &&
                   SameMatrix(pose->nodes[0], M::MakeTranslation(M::Vec3{0.25F, 0.0F, 0.0F}))),
                  "[taa-world-previous-current] new: the value it had (not zeros)");

    // It moves (its Transform, propagated after First, as a game's Update moves it): this frame's prepass draws it where
    // it is and where it was.
    T::Transform moved;
    moved.translation = {1.0F, 0.0F, 0.0F};
    game.Insert(3, moved);
    Frames(*p);
    CHECK_MESSAGE(game.Get<R::PreviousGlobalTransform>(3)->matrix.values[12] == 0.0F, "[taa-world-previous-kept] at the frame's end, the frame before's place");
    const auto* prepass = FirstOf<R::PassDepth>(seen.back().all);
    REQUIRE((prepass != nullptr && prepass->previousInstances.size() == 1 && prepass->instances.size() == 1));
    // Its node posed 0.25 along x (its SkinPose, kept as its PreviousSkinPose) on top of its place.
    CHECK_MESSAGE((prepass->instances[0].world.values[12] == 1.25F && prepass->previousInstances[0].world.values[12] == 0.25F),
                  "[taa-world-previous-instance] the prepass's instance and the frame before's, side by side");
    Frames(*p);
    CHECK_MESSAGE(game.Get<R::PreviousGlobalTransform>(3)->matrix.values[12] == 1.0F, "[taa-world-previous-copied] copied each First");
}


namespace {

// The pose a game's animation puts on entity 3 in its Update (after world_render's First kept the frame before's).
std::vector<M::Matrix4> gAnimatedPose;

K::SystemResult Animate(K::Query<K::Write<R::SkinPose>> poses) {
    if (K::Mut<R::SkinPose> pose = poses.GetMut<R::SkinPose>(3)) pose.Get().nodes = gAnimatedPose;
    return {};
}

// Two nodes, joint 1 at y 1 at bind time; a triangle whose second vertex follows joint 1 (Pipeline3dTests' skin).
std::shared_ptr<const GYO::Engine::Model::ModelData> HeldSkinned() {
    namespace Md = GYO::Engine::Model;
    Md::ModelData model;
    model.nodes.resize(2);
    model.nodes[1].parent = 0;
    Md::Skin skin;
    skin.joints = {0, 1};
    skin.inverseBindMatrices = {M::MakeTranslation(M::Vec3{0.0F, 0.0F, 0.0F}), M::MakeTranslation(M::Vec3{0.0F, -1.0F, 0.0F})};
    model.skins.push_back(skin);
    Md::Mesh mesh;
    mesh.skin = 0;
    mesh.positions = {{0, 0, 0}, {0, 1, 0}, {1, 1, 0}};
    mesh.indices = {0, 1, 2};
    mesh.vertexJoints = {{0, 0, 0, 0}, {1, 0, 0, 0}, {0, 1, 0, 0}};
    mesh.vertexWeights = {{1, 0, 0, 0}, {1, 0, 0, 0}, {0.5F, 0.5F, 0, 0}};
    model.meshes.push_back(std::move(mesh));
    return std::make_shared<const Md::ModelData>(std::move(model));
}

} // namespace

TEST_CASE("render_extract: a skinned mesh's frame before in a TAA camera's prepass is skinned by its PreviousSkinPose") {
    O::WorldDescription game = Game();
    game.build = [](O::WorldSetup& s) {
        s.Registrar().AddSystem<&Animate>(In("TestAnimate", "Main", O::DefaultSchedules::update));
    };
    auto p = Make(Render({"entity_ids", "render_world", "camera_render", "mesh_render"}), nullptr, std::move(game));
    K::World& source = GameOf(*p);
    source.ResourceMut<C::CameraTargetSizes>()->Set(C::CameraTarget{0}, C::TargetSize{{40, 24}, 1.0F});
    Camera3dAt(source, 2, 0);
    source.Insert(2, R::TemporalAntiAliasing{});
    R::Mesh3d mesh;
    mesh.model = HeldSkinned();
    source.Insert(3, mesh);
    Place(source, 3, 0.0F, 0.0F, 0.0F);
    const M::Matrix4 still = M::MakeTranslation(M::Vec3{0.0F, 0.0F, 0.0F});
    gAnimatedPose = {still, M::MakeTranslation(M::Vec3{2.0F, 1.0F, 0.0F})};
    source.Insert(3, R::SkinPose{gAnimatedPose});
    Frames(*p);
    // Joint 1 moves on to x 4 in the next frame's Update; its First kept x 2.
    gAnimatedPose = {still, M::MakeTranslation(M::Vec3{4.0F, 1.0F, 0.0F})};
    Frames(*p);
    const auto* prepass = FirstOf<R::PassDepth>(seen.back().all);
    REQUIRE((prepass != nullptr && prepass->vertices.size() == 3 && prepass->previousVertices.size() == 3));
    CHECK_MESSAGE((prepass->vertices[1].position.x == 4.0F && prepass->previousVertices[1].position.x == 2.0F &&
                   prepass->vertices[0].position.x == 0.0F && prepass->previousVertices[0].position.x == 0.0F),
                  "[taa-world-previous-skin] this frame's vertices by its SkinPose, the frame before's by its PreviousSkinPose");
}

// ---- Hot reload (render-pipeline declaration section 20, judgement R2): the content watched, a file replaced as the
// assembler does it; the frames run until the reload is seen (no sleep), given up after 20 s with a "[waited]"
// failure. ----

#if GYO_TEST_FILE_WATCH

namespace {

// The assembler's way, its modification time moved on (the same bytes replaced are a change to the store's stamp).
void ReplaceContentFile(const WorldAssetTest::Content& content, const std::string& path, const std::string& bytes) {
    content.WriteFile(path + ".tmp", bytes);
    const std::filesystem::path temporary = std::filesystem::path(content.Root()) / (path + ".tmp");
    std::filesystem::last_write_time(temporary, std::filesystem::last_write_time(temporary) + std::chrono::seconds{5});
    REQUIRE(GYO::Engine::OS::Files::RenameReplacing(content.Root() + "/" + path + ".tmp", content.Root() + "/" + path));
}

GYO::Engine::WorldAsset::AssetOptions WatchedOptions(const WorldAssetTest::Content& content, GYO::Engine::Asset::AssetExecutor& executor) {
    GYO::Engine::WorldAsset::AssetOptions options;
    options.contentRoot = content.Root();
    options.executor = &executor;
    options.watch.enabled = true;
    return options;
}

// Runs frames until done holds; after 20 s, fails naming what did not happen.
template <class Done>
void FramesUntil(O::Product& p, Done done, const std::string& what) {
    const auto until = std::chrono::steady_clock::now() + std::chrono::seconds{20};
    while (!done()) {
        if (std::chrono::steady_clock::now() > until) {
            FAIL("[waited] " << what);
        }
        Frames(p);
        std::this_thread::yield();
    }
}

std::string FileBytes(const char* path) {
    std::ifstream file(path, std::ios::binary);
    REQUIRE(file.good());
    return std::string{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

} // namespace

TEST_CASE("render_extract: a reloaded image asset is drawn with a new texture and the old one is let go") {
    WorldAssetTest::Content content("render-reload-image");
    content.Add("pic.gradient", "image", "pic/gradient.png", FileBytes(GYO_RENDER_TEST_PNG)).Write();
    AssetTest::ControlledExecutor executor(AssetTest::ControlledExecutor::Mode::RunNow);
    const auto options = WatchedOptions(content, executor);
    auto p = Make(Render(), &options);
    const auto* registry = std::as_const(p->Buffer()).Find<GYO::Engine::Asset::AssetLoaderRegistry>();
    REQUIRE(static_cast<bool>(registry->Register<I::PngLoader>()));
    K::World& game = GameOf(*p);
    game.ResourceMut<C::CameraTargetSizes>()->Set(C::CameraTarget{0}, C::TargetSize{{1280, 720}, 1.0F});
    Camera2dAt(game, 1);
    R::Sprite sprite;
    sprite.image = game.ResourceMut<GYO::Engine::WorldAsset::AssetRequests>()->Load<I::ImageData>(GYO::Engine::Asset::AssetId("pic.gradient"));
    game.Insert(2, sprite);
    Place(game, 2, 0.0F, 0.0F, 0.0F);
    const auto drawn = [&]() -> std::optional<R::TextureId> {
        if (seen.empty() || seen.back().passes.size() != 1 || seen.back().passes[0].draws.size() != 1) return std::nullopt;
        return seen.back().passes[0].draws[0].texture;
    };
    Frames(*p);
    FramesUntil(*p, [&] { return drawn().has_value(); }, "the picture drawn");
    const R::TextureId first = *drawn();

    ReplaceContentFile(content, "pic/gradient.png", FileBytes(GYO_RENDER_TEST_PNG));
    std::size_t released = 0;
    FramesUntil(*p, [&] {
        released += Count(seen.back().asks, 2);
        return drawn() && *drawn() != first;
    }, "[re-reload-image] the reloaded picture drawn");
    CHECK_MESSAGE(*drawn() != first, "[re-reload-image] the same Sprite draws the reloaded picture's new texture");
    Frames(*p);
    released += Count(seen.back().asks, 2);
    // One change may arrive in two drains (two reloads): what holds is that every old picture's texture went.
    CHECK_MESSAGE((released >= 1 && p->World("Render").GetWorld().Resource<R::RenderImages>()->Count() == 1),
                  "[re-reload-image-released] the old pictures' textures let go; one kept");
}

// A model without a skin, as an asset: type "model", format "testmodel"; the file's text is the triangle's size.
// skinned_bar.fbx is skinned, and a skinned mesh is given its vertices each frame, not retained (RD-9).
struct StaticModelLoader {
    using Output = GYO::Engine::Model::ModelData;
    using Settings = AssetTest::TestSettings;
    using Code = AssetTest::TestLoaderCode;
    static constexpr std::string_view kTypeName = "model";
    static constexpr std::array<std::string_view, 1> kFormats{"testmodel"};
    static constexpr std::size_t kDefaultMaxBytes = 64;

    GYO::Engine::Base::Result<Settings, AssetTest::TestFailure> ParseSettings(std::optional<std::string_view> json) const {
        return AssetTest::ParseTestSettings(json);
    }
    GYO::Engine::Base::Result<Output, AssetTest::TestFailure> Load(std::span<const std::byte> bytes, const Settings&,
                                                                   GYO::Engine::Asset::LoadContext&) const {
        return *HeldTriangle(std::stof(AssetTest::BytesText(bytes)));
    }
};

TEST_CASE("render_extract: a reloaded model asset is drawn with a new mesh and the old one is let go") {
    WorldAssetTest::Content content("render-reload-model");
    content.Add("model.tri", "model", "model/tri.testmodel", std::string("1.0"), std::string("testmodel")).Write();
    AssetTest::ControlledExecutor executor(AssetTest::ControlledExecutor::Mode::RunNow);
    const auto options = WatchedOptions(content, executor);
    auto p = Make(Render({"entity_ids", "render_world", "camera_render", "mesh_render"}), &options);
    const auto* registry = std::as_const(p->Buffer()).Find<GYO::Engine::Asset::AssetLoaderRegistry>();
    REQUIRE(static_cast<bool>(registry->Register<StaticModelLoader>()));
    K::World& game = GameOf(*p);
    K::World& render = p->World("Render").GetWorld();
    game.ResourceMut<C::CameraTargetSizes>()->Set(C::CameraTarget{0}, C::TargetSize{{1280, 720}, 1.0F});
    game.Insert(1, C::Camera{});
    game.Insert(1, C::Camera3d{});
    game.Insert(1, C::CameraTarget{});
    game.Insert(1, C::Projection{C::PerspectiveProjection{}});
    game.Insert(1, C::ComputedCamera{});
    game.Insert(1, C::CameraView{});
    Place(game, 1, 0.0F, 0.0F, -5.0F);
    R::Mesh3d mesh;
    mesh.model = game.ResourceMut<GYO::Engine::WorldAsset::AssetRequests>()->Load<GYO::Engine::Model::ModelData>(GYO::Engine::Asset::AssetId("model.tri"));
    game.Insert(2, mesh);
    Place(game, 2, 0.0F, 0.0F, 0.0F);
    const auto drawnMesh = [&]() -> std::optional<R::MeshId> {
        for (const R::RenderPass& pass : seen.back().all) {
            if (const auto* p3 = std::get_if<R::Pass3D>(&pass); p3 != nullptr && p3->draws.size() == 1) return p3->draws[0].mesh;
        }
        return std::nullopt;
    };
    Frames(*p);
    FramesUntil(*p, [&] { return drawnMesh().has_value(); }, "the model drawn");
    const R::MeshId first = *drawnMesh();

    ReplaceContentFile(content, "model/tri.testmodel", "2.0");
    std::size_t released = 0;
    FramesUntil(*p, [&] {
        released += MeshAsks(1);
        return drawnMesh() && *drawnMesh() != first;
    }, "[re-reload-model] the reloaded model drawn");
    Frames(*p);
    released += MeshAsks(1);
    CHECK_MESSAGE(*drawnMesh() != first, "[re-reload-model] the same Mesh3d draws the reloaded model's new mesh");
    CHECK_MESSAGE((released >= 1 && render.Resource<R::RenderModelMeshes>()->Count() == 1),
                  "[re-reload-model-released] the old values' meshes let go; one mesh kept");
}

TEST_CASE("render_extract: a reloaded material file gives the same MeshMaterial3d new parameters; a reloaded shader a new id") {
    WorldAssetTest::Content content("render-reload-material");
    RenderTest::LayoutBytes layout;  // no texture; one float4 parameter, tint
    layout.textures.clear();
    const RenderTest::VariantBytes variant;
    const std::vector<std::byte> shaderFile = RenderTest::File(1, layout, &variant, nullptr);
    const std::string shaderBytes(reinterpret_cast<const char*>(shaderFile.data()), shaderFile.size());
    content.Add("shader.panel", "shader", "shaders/panel.shader", shaderBytes)
        .Add("material.panel", "material", "materials/panel.json",
             std::string(R"({"version": 1, "shader": "shader.panel", "parameters": {"tint": [0.5, 0.25, 1, 1]}})"))
        .Write();
    AssetTest::ControlledExecutor executor(AssetTest::ControlledExecutor::Mode::RunNow);
    const auto options = WatchedOptions(content, executor);
    auto p = Make(Render({"entity_ids", "render_world", "camera_render", "mesh_render"}), &options);
    const auto* registry = std::as_const(p->Buffer()).Find<GYO::Engine::Asset::AssetLoaderRegistry>();
    REQUIRE(static_cast<bool>(registry->Register<R::ShaderLoader>()));
    REQUIRE(static_cast<bool>(registry->Register<R::MaterialLoader>()));
    K::World& game = GameOf(*p);
    K::World& render = p->World("Render").GetWorld();
    game.ResourceMut<C::CameraTargetSizes>()->Set(C::CameraTarget{0}, C::TargetSize{{1280, 720}, 1.0F});
    game.Insert(1, C::Camera{});
    game.Insert(1, C::Camera3d{});
    game.Insert(1, C::CameraTarget{});
    game.Insert(1, C::Projection{C::PerspectiveProjection{}});
    game.Insert(1, C::ComputedCamera{});
    game.Insert(1, C::CameraView{});
    Place(game, 1, 0.0F, 0.0F, -5.0F);
    R::Mesh3d mesh;
    mesh.model = HeldTriangle(1.0F);
    game.Insert(2, mesh);
    Place(game, 2, 0.0F, 0.0F, 0.0F);
    game.Insert(2, R::MeshMaterial3d{nullptr, game.ResourceMut<GYO::Engine::WorldAsset::AssetRequests>()->Load<R::Material3d>(
                                                  GYO::Engine::Asset::AssetId("material.panel"))});
    const auto material = [&]() -> const R::ExtractedMaterial* {
        const R::Extracted3dItems& extracted = *render.Resource<R::Extracted3dItems>();
        for (const R::Extracted3dItem& item : extracted.items) {
            if (item.entity == K::EntityId{2}) return &extracted.materials[item.material];
        }
        return nullptr;
    };
    const auto tint0 = [&]() {
        float tint[4]{};
        std::memcpy(tint, material()->parameters.data(), sizeof tint);
        return tint[0];
    };
    Frames(*p);
    FramesUntil(*p, [&] { return material() != nullptr; }, "the material drawn");
    REQUIRE(material()->parameters.size() == 16);
    CHECK(tint0() == 0.5F);
    const auto encodedOf = [&]() { return R::ShaderIdFor(*material(), R::FragmentKey(R::ColourSpace::Encoded)); };
    const R::ShaderId shader = encodedOf();

    ReplaceContentFile(content, "materials/panel.json",
                       std::string(R"({"version": 1, "shader": "shader.panel", "parameters": {"tint": [0.75, 0.25, 1, 1]}})"));
    FramesUntil(*p, [&] { return material() != nullptr && tint0() == 0.75F; }, "[re-reload-material] the reloaded parameters");
    CHECK_MESSAGE(encodedOf() == shader, "[re-reload-material] new parameters; the shader it names did not change: the same id");

    ReplaceContentFile(content, "shaders/panel.shader", shaderBytes);
    FramesUntil(*p, [&] { return material() != nullptr && encodedOf() != shader; }, "[re-reload-shader] the reloaded shader's id");
    const R::RenderShaders& shaders = *render.Resource<R::RenderShaders>();
    CHECK_MESSAGE(shaders.DataOf(encodedOf()).has_value(), "[re-reload-shader] the reloaded shader: a new id that stands for it");
    Frames(*p);
    CHECK_MESSAGE(!shaders.DataOf(shader).has_value(), "[re-reload-shader-released] the old value's id stands for nothing after a frame");
}

#endif

TEST_CASE("render_extract: a camera's Skybox and EnvironmentMapLight: their cubes made textures, the sky on the scene, the environment in its view") {
    auto p = Make(Render({"entity_ids", "render_world", "camera_render", "mesh_render"}));
    K::World& game = GameOf(*p);
    Camera3dAt(game, 2);
    // The sky: a PNG's six faces of 2 x 2 stacked (2 x 12, bytes, sRGB). The environment: two cubes of half floats.
    R::Skybox sky;
    sky.image = std::make_shared<const I::ImageData>(2, 12, I::ColorSpace::Srgb, std::vector<std::uint8_t>(std::size_t{2} * 12 * 4, 90));
    sky.brightness = 500.0F;
    game.Insert(2, sky);
    const auto halfCube = [](const std::uint32_t size, const std::uint32_t levels) {
        std::size_t bytes = 0;
        for (std::uint32_t level = 0; level < levels; ++level) bytes += I::LevelBytes(I::ImageFormat::Rgba16Float, size >> level, size >> level) * 6;
        return std::make_shared<const I::ImageData>(size, size, I::ColorSpace::Linear, I::ImageFormat::Rgba16Float, levels,
                                                    std::vector<std::uint8_t>(bytes, 0), I::ImageShape::Cube);
    };
    R::EnvironmentMapLight light;
    light.diffuseMap = halfCube(2, 1);
    light.specularMap = halfCube(4, 3);
    light.intensity = 250.0F;
    game.Insert(2, light);
    R::Mesh3d mesh;
    mesh.model = HeldTriangle(1.0F);
    game.Insert(3, mesh);
    Place(game, 3, 0.0F, 0.0F, 0.0F);
    Frames(*p);
    const R::Pass3D* scene = ScenePass();
    REQUIRE(scene != nullptr);
    const R::RenderTextures& textures = *p->World("Render").GetWorld().Resource<R::RenderTextures>();
    const R::ExtractedCamera* camera = ExtractedOf(*p, 2);
    REQUIRE(camera != nullptr);
    REQUIRE_MESSAGE(scene->skybox.has_value(), "[env-world-sky] the camera's Skybox on its scene");
    const R::TextureDesc* skyTexture = textures.Find(scene->skybox->cube);
    CHECK_MESSAGE((skyTexture != nullptr && skyTexture->shape == R::TextureShape::Cube && skyTexture->width == 2 && skyTexture->height == 2 &&
                   skyTexture->format == R::TextureFormat::Rgba8UnormSrgb),
                  "[env-world-stacked] the six stacked faces a cube of their width, sRGB");
    CHECK_MESSAGE(scene->skybox->brightness == doctest::Approx(500.0F * camera->exposure), "[env-world-sky-exposure] its brightness times the exposure");
    REQUIRE_MESSAGE(scene->lighting.environment.has_value(), "[env-world-environment] the camera's EnvironmentMapLight in its scene's view");
    const R::ViewEnvironment& environment = *scene->lighting.environment;
    const R::TextureDesc* diffuse = textures.Find(environment.diffuse);
    const R::TextureDesc* specular = textures.Find(environment.specular);
    CHECK_MESSAGE((diffuse != nullptr && diffuse->shape == R::TextureShape::Cube && diffuse->format == R::TextureFormat::Rgba16Float &&
                   specular != nullptr && specular->shape == R::TextureShape::Cube && specular->levels == 3 && environment.specularLevels == 3 &&
                   environment.intensity == 250.0F),
                  "[env-world-cubes] two cubes of half floats, the specular's levels, the intensity as it is");
    const auto* images = p->World("Render").GetWorld().Resource<R::RenderImages>();
    CHECK_MESSAGE(images->Refused() == 0, "[env-world-none-refused] none refused");

    // The sky a picture of 2 x 2: not a cube, not drawn, counted.
    sky.image = Picture();
    game.Insert(2, sky);
    Frames(*p);
    CHECK_MESSAGE((ScenePass() != nullptr && !ScenePass()->skybox && images->Refused() == 1), "[env-world-plane-refused] a plane as a sky: none, counted");
}

// ---- Depth of field (render-pipeline G declaration section 1, G1-2).

namespace {

// The index of the first full-screen pass of these shaders in passes, or passes.size().
std::size_t FirstNamed(const std::vector<R::RenderPass>& passes, const R::RenderShaders& shaders, const std::vector<std::string>& names) {
    for (std::size_t i = 0; i < passes.size(); ++i) {
        const auto* f = std::get_if<R::PassFullscreen>(&passes[i]);
        const std::string* name = f != nullptr ? shaders.NameOf(f->shader) : nullptr;
        if (name != nullptr && std::find(names.begin(), names.end(), *name) != names.end()) return i;
    }
    return passes.size();
}

// The full-screen passes of these shaders in passes, in order.
std::vector<const R::PassFullscreen*> AllNamed(const std::vector<R::RenderPass>& passes, const R::RenderShaders& shaders, const std::vector<std::string>& names) {
    std::vector<const R::PassFullscreen*> out;
    for (const R::RenderPass& pass : passes) {
        const auto* f = std::get_if<R::PassFullscreen>(&pass);
        const std::string* name = f != nullptr ? shaders.NameOf(f->shader) : nullptr;
        if (name != nullptr && std::find(names.begin(), names.end(), *name) != names.end()) out.push_back(f);
    }
    return out;
}

const std::vector<std::string> kDofShaders{"dof_gaussian.frag", "dof_bokeh_first.frag", "dof_bokeh_second.frag"};

} // namespace

TEST_CASE("render_extract: DepthOfField: after TAA and bloom, before tonemapping and FXAA, reading the camera's depth; Bokeh's auxiliary target written before it is read") {
    auto p = Make(Render({"entity_ids", "render_world", "camera_render", "mesh_render"}));
    K::World& game = GameOf(*p);
    game.ResourceMut<C::CameraTargetSizes>()->Set(C::CameraTarget{0}, C::TargetSize{{40, 24}, 1.0F});
    Camera3dAt(game, 2, 0);
    game.Insert(2, R::Hdr{});
    game.Insert(2, R::Bloom{});
    game.Insert(2, R::Fxaa{});
    game.Insert(2, R::TemporalAntiAliasing{});
    game.Insert(2, R::DepthOfField{});
    R::Mesh3d mesh;
    mesh.model = HeldTriangle(1.0F);
    game.Insert(3, mesh);
    Place(game, 3, 0.0F, 0.0F, 0.0F);
    Frames(*p);
    const R::RenderTextures& textures = *p->World("Render").GetWorld().Resource<R::RenderTextures>();
    const R::RenderShaders& shaders = *p->World("Render").GetWorld().Resource<R::RenderShaders>();
    const R::ExtractedCamera* camera = ExtractedOf(*p, 2);
    REQUIRE((camera != nullptr && camera->depthOfField.has_value() && camera->depth.has_value()));
    const std::vector<R::RenderPass>& all = seen.back().all;
    std::size_t taaAt = all.size();
    REQUIRE(TaaPassOf(all, &taaAt) != nullptr);
    const std::size_t bloomAt = FirstNamed(all, shaders, {"bloom_upsample.frag"});
    const std::size_t dofAt = FirstNamed(all, shaders, kDofShaders);
    const std::size_t tonemapAt = FirstNamed(all, shaders, {"tonemapping.frag"});
    const std::size_t fxaaAt = FirstNamed(all, shaders, {"fxaa.frag"});
    CHECK_MESSAGE((taaAt < bloomAt && bloomAt < dofAt && dofAt < tonemapAt && tonemapAt < fxaaAt && fxaaAt < all.size()),
                  "[dof-world-order] TAA, bloom, depth of field, tonemapping, FXAA (Bevy's after(bloom).before(tonemapping))");
    const std::vector<const R::PassFullscreen*> dof = AllNamed(all, shaders, kDofShaders);
    REQUIRE_MESSAGE(dof.size() == 2, "[dof-world-passes] the default, Gaussian: two passes");
    const auto* tonemapPass = std::get_if<R::PassFullscreen>(&all[tonemapAt]);
    CHECK_MESSAGE((dof[0]->inputs.back() == *camera->depth && dof[1]->inputs.back() == *camera->depth && dof[1]->inputs[0] == dof[0]->target &&
                   tonemapPass != nullptr && tonemapPass->inputs[0] == dof[1]->target),
                  "[dof-world-reads] each reads the camera's depth and what the pass before it wrote; the tonemapping reads the last");
    CHECK_MESSAGE(!Unwritten(all, seen.back().retained, textures), "[dof-world-rp3] every picture written before it is read");

    R::DepthOfField bokeh;
    bokeh.mode = R::DepthOfField::Mode::Bokeh;
    game.Insert(2, bokeh);
    Frames(*p);
    const std::vector<const R::PassFullscreen*> twoTargets = AllNamed(seen.back().all, shaders, kDofShaders);
    REQUIRE(twoTargets.size() == 2);
    CHECK_MESSAGE((twoTargets[0]->moreTargets.size() == 1 && twoTargets[1]->inputs.size() == 3 && twoTargets[1]->inputs[1] == twoTargets[0]->moreTargets[0]),
                  "[dof-world-bokeh] the first pass writes the auxiliary target the second reads");
    CHECK_MESSAGE(!Unwritten(seen.back().all, seen.back().retained, textures), "[dof-world-bokeh-rp3] the auxiliary target drawn before it is read");
}

TEST_CASE("render_extract: DepthOfField alone gives a 3D camera a picture; on a multisampled camera it is not drawn, counted; a 2D camera's is not looked at") {
    auto p = Make(Render({"entity_ids", "render_world", "camera_render", "mesh_render"}));
    K::World& game = GameOf(*p);
    game.ResourceMut<C::CameraTargetSizes>()->Set(C::CameraTarget{0}, C::TargetSize{{40, 24}, 1.0F});
    Camera3dAt(game, 2, 0);
    R::Mesh3d mesh;
    mesh.model = HeldTriangle(1.0F);
    game.Insert(3, mesh);
    Place(game, 3, 0.0F, 0.0F, 0.0F);
    Frames(*p);
    const R::RenderShaders& shaders = *p->World("Render").GetWorld().Resource<R::RenderShaders>();
    const std::vector<R::RenderPass> before = seen.back().all;
    const R::ExtractedCamera* camera = ExtractedOf(*p, 2);
    REQUIRE(camera != nullptr);
    CHECK_MESSAGE((!camera->picture && !camera->depthOfField && AllNamed(before, shaders, kDofShaders).empty()),
                  "[dof-world-none] without DepthOfField: no picture of its own, no pass");

    game.Insert(2, R::DepthOfField{});
    Frames(*p);
    camera = ExtractedOf(*p, 2);
    REQUIRE(camera != nullptr);
    CHECK_MESSAGE((camera->picture.has_value() && camera->depthOfField.has_value() && AllNamed(seen.back().all, shaders, kDofShaders).size() == 2),
                  "[dof-world-picture] DepthOfField alone (no Hdr, Msaa, Fxaa, TAA): a picture of its own, its two passes");
    const auto* status = std::as_const(p->Buffer()).Find<GYO::Engine::MeshRender::MeshRenderStatus>();
    REQUIRE(status != nullptr);
    CHECK_MESSAGE(status->DepthOfFieldSkipped() == 0, "[dof-world-none-skipped] drawn, none skipped");

    game.Insert(2, R::Msaa{});
    Frames(*p);
    camera = ExtractedOf(*p, 2);
    REQUIRE(camera != nullptr);
    CHECK_MESSAGE((!camera->depthOfField && camera->depthOfFieldSkipped && status->DepthOfFieldSkipped() == 1 &&
                   AllNamed(seen.back().all, shaders, kDofShaders).empty()),
                  "[dof-world-msaa-skipped] Msaa: no depth of field (SDL samples no multisampled depth), counted");

    game.Remove<R::Msaa>(2);
    for (const bool slanted : {true, false}) {
        C::PerspectiveProjection projection;
        projection.nearClipPlane = M::Plane{slanted ? M::Vec3{0.28F, 0.0F, 0.96F} : M::Vec3{0.0F, 0.0F, 1.0F}, 1.0F};
        game.Insert(2, C::Projection{projection});
        Frames(*p);
        camera = ExtractedOf(*p, 2);
        REQUIRE(camera != nullptr);
        CHECK_MESSAGE((camera->depthOfField.has_value() != slanted && camera->depthOfFieldSkipped == slanted && status->DepthOfFieldSkipped() == (slanted ? 1U : 0U)),
                      "[dof-world-near-plane] a slanted nearClipPlane: not drawn, counted; one across the view: drawn");
    }

    game.Remove<C::Camera3d>(2);
    game.Insert(2, C::Camera2d{});
    Frames(*p);
    camera = ExtractedOf(*p, 2);
    REQUIRE(camera != nullptr);
    CHECK_MESSAGE((!camera->depthOfField && !camera->depthOfFieldSkipped && AllNamed(seen.back().all, shaders, kDofShaders).empty()),
                  "[dof-world-2d] a Camera2d's DepthOfField is not looked at");
}

TEST_CASE("render_extract: MotionBlur: none the frame its history starts; then after TAA and before bloom, DOF, tonemapping and FXAA, reading the motion and depth") {
    auto p = Make(Render({"entity_ids", "render_world", "camera_render", "mesh_render"}));
    K::World& game = GameOf(*p);
    game.ResourceMut<C::CameraTargetSizes>()->Set(C::CameraTarget{0}, C::TargetSize{{40, 24}, 1.0F});
    Camera3dAt(game, 2, 0);
    game.Insert(2, R::Hdr{});
    game.Insert(2, R::Bloom{});
    game.Insert(2, R::Fxaa{});
    game.Insert(2, R::TemporalAntiAliasing{});
    game.Insert(2, R::MotionBlur{});
    game.Insert(2, R::DepthOfField{});
    R::Mesh3d mesh;
    mesh.model = HeldTriangle(1.0F);
    game.Insert(3, mesh);
    Place(game, 3, 0.0F, 0.0F, 0.0F);
    Frames(*p);
    const R::RenderTextures& textures = *p->World("Render").GetWorld().Resource<R::RenderTextures>();
    const R::RenderShaders& shaders = *p->World("Render").GetWorld().Resource<R::RenderShaders>();
    const R::ExtractedCamera* camera = ExtractedOf(*p, 2);
    REQUIRE((camera != nullptr && camera->history.has_value() && camera->motionBlur.has_value()));
    CHECK_MESSAGE((camera->history->reset && AllNamed(seen.back().all, shaders, {"motion_blur.frag"}).empty()),
                  "[mb-world-first-none] the first frame starts its history: no motion blur");

    Frames(*p);
    camera = ExtractedOf(*p, 2);
    REQUIRE((camera != nullptr && camera->history.has_value() && camera->motion.has_value() && camera->depth.has_value()));
    const std::vector<R::RenderPass>& all = seen.back().all;
    std::size_t taaAt = all.size();
    REQUIRE(TaaPassOf(all, &taaAt) != nullptr);
    const std::size_t blurAt = FirstNamed(all, shaders, {"motion_blur.frag"});
    const std::size_t bloomAt = FirstNamed(all, shaders, {"bloom_downsample.frag"});
    const std::size_t dofAt = FirstNamed(all, shaders, kDofShaders);
    const std::size_t tonemapAt = FirstNamed(all, shaders, {"tonemapping.frag"});
    const std::size_t fxaaAt = FirstNamed(all, shaders, {"fxaa.frag"});
    CHECK_MESSAGE((taaAt < blurAt && blurAt < bloomAt && bloomAt < dofAt && dofAt < tonemapAt && tonemapAt < fxaaAt && fxaaAt < all.size()),
                  "[mb-world-order] TAA, motion blur, bloom, depth of field, tonemapping, FXAA (Bevy's motion_blur.before(bloom))");
    const auto* blur = std::get_if<R::PassFullscreen>(&all[blurAt]);
    const auto* taa = std::get_if<R::PassFullscreen>(&all[taaAt]);
    const auto* bloom = std::get_if<R::PassFullscreen>(&all[bloomAt]);
    CHECK_MESSAGE((blur->inputs.size() == 3 && blur->inputs[0] == taa->target && blur->inputs[1] == *camera->motion && blur->inputs[2] == *camera->depth &&
                   bloom->inputs[0] == blur->target),
                  "[mb-world-reads] it reads what TAA wrote, the motion and the depth; bloom reads what it wrote");
    CHECK_MESSAGE(!Unwritten(all, seen.back().retained, textures), "[mb-world-rp3] every picture written before it is read");
}

TEST_CASE("render_extract: MotionBlur alone has a picture, a prepass with motion and the frame before's view; MotionVectorPrepass alone its motion only") {
    auto p = Make(Render({"entity_ids", "render_world", "camera_render", "mesh_render"}));
    K::World& game = GameOf(*p);
    game.ResourceMut<C::CameraTargetSizes>()->Set(C::CameraTarget{0}, C::TargetSize{{40, 24}, 1.0F});
    Camera3dAt(game, 2, 0);
    game.Insert(2, R::MotionBlur{});
    R::Mesh3d mesh;
    mesh.model = HeldTriangle(1.0F);
    game.Insert(3, mesh);
    Place(game, 3, 0.0F, 0.0F, 0.0F);
    Frames(*p);
    const R::RenderShaders& shaders = *p->World("Render").GetWorld().Resource<R::RenderShaders>();
    const R::ExtractedCamera* camera = ExtractedOf(*p, 2);
    REQUIRE(camera != nullptr);
    const M::Matrix4 firstView = camera->view.clipFromWorld;
    T::Transform moved;
    moved.translation = {0.5F, 0.0F, -3.0F};
    game.Insert(2, moved);
    Frames(*p);
    camera = ExtractedOf(*p, 2);
    REQUIRE((camera != nullptr && camera->history.has_value()));
    const auto* prepass = FirstOf<R::PassDepth>(seen.back().all);
    CHECK_MESSAGE((camera->picture.has_value() && !camera->taa && camera->motion.has_value() && prepass != nullptr && prepass->motion == camera->motion),
                  "[mb-world-alone] no TAA: a picture of its own, a prepass writing its motion");
    CHECK_MESSAGE((!camera->history->reset && SameMatrix(camera->history->previousClipFromWorld, firstView) && SameMatrix(prepass->previousClipFromWorld, firstView) &&
                   SameMatrix(prepass->clipFromWorld, camera->view.clipFromWorld)),
                  "[mb-world-previous-view] the motion measured from the frame before's view; drawn unjittered");
    CHECK_MESSAGE(AllNamed(seen.back().all, shaders, {"motion_blur.frag"}).size() == 1, "[mb-world-alone-pass] its pass");

    game.Remove<R::MotionBlur>(2);
    game.Insert(2, R::MotionVectorPrepass{});
    Frames(*p, 2);
    camera = ExtractedOf(*p, 2);
    REQUIRE(camera != nullptr);
    const auto* motionOnly = FirstOf<R::PassDepth>(seen.back().all);
    CHECK_MESSAGE((camera->history.has_value() && camera->motion.has_value() && motionOnly != nullptr && motionOnly->motion == camera->motion &&
                   !camera->picture && !camera->taa && !camera->motionBlur && AllNamed(seen.back().all, shaders, {"motion_blur.frag", "taa.frag"}).empty()),
                  "[mb-world-motion-prepass] MotionVectorPrepass alone: its prepass writes motion; no picture, no TAA, no motion blur");
}

TEST_CASE("render_extract: a CameraCut on a MotionBlur camera: no motion blur that frame, again the next; written back; Msaa: not drawn, counted") {
    auto p = Make(Render({"entity_ids", "render_world", "camera_render", "mesh_render"}));
    K::World& game = GameOf(*p);
    game.ResourceMut<C::CameraTargetSizes>()->Set(C::CameraTarget{0}, C::TargetSize{{40, 24}, 1.0F});
    Camera3dAt(game, 2, 0);
    game.Insert(2, R::MotionBlur{});
    R::Mesh3d mesh;
    mesh.model = HeldTriangle(1.0F);
    game.Insert(3, mesh);
    Place(game, 3, 0.0F, 0.0F, 0.0F);
    Frames(*p, 2);
    const R::RenderShaders& shaders = *p->World("Render").GetWorld().Resource<R::RenderShaders>();
    REQUIRE(AllNamed(seen.back().all, shaders, {"motion_blur.frag"}).size() == 1);

    game.Insert(2, R::CameraCut{true});
    Frames(*p);
    const R::ExtractedCamera* camera = ExtractedOf(*p, 2);
    REQUIRE((camera != nullptr && camera->history.has_value()));
    CHECK_MESSAGE((camera->history->reset && SameMatrix(camera->history->previousClipFromWorld, camera->view.clipFromWorld) &&
                   AllNamed(seen.back().all, shaders, {"motion_blur.frag"}).empty()),
                  "[mb-world-cut] the cut's frame: its history starts again (no motion of the camera), no motion blur");
    CHECK_MESSAGE(game.Get<R::CameraCut>(2)->reset, "[mb-world-cut-kept] still reset at the end of that frame");
    Frames(*p);
    camera = ExtractedOf(*p, 2);
    REQUIRE((camera != nullptr && camera->history.has_value()));
    CHECK_MESSAGE((!game.Get<R::CameraCut>(2)->reset && !camera->history->reset && AllNamed(seen.back().all, shaders, {"motion_blur.frag"}).size() == 1),
                  "[mb-world-cut-settled] written back in the next First: motion blur again");

    const auto* status = std::as_const(p->Buffer()).Find<GYO::Engine::MeshRender::MeshRenderStatus>();
    REQUIRE(status != nullptr);
    CHECK_MESSAGE(status->MotionBlurSkipped() == 0, "[mb-world-none-skipped] drawn, none skipped");
    game.Insert(2, R::Msaa{});
    Frames(*p);
    camera = ExtractedOf(*p, 2);
    REQUIRE(camera != nullptr);
    CHECK_MESSAGE((!camera->motionBlur && !camera->history && camera->motionBlurSkipped && status->MotionBlurSkipped() == 1 &&
                   FirstOf<R::PassDepth>(seen.back().all) == nullptr && AllNamed(seen.back().all, shaders, {"motion_blur.frag"}).empty()),
                  "[mb-world-msaa-skipped] Msaa: no motion, no prepass, no motion blur (its motion target is single-sampled), counted");
}

TEST_CASE("render_extract: world_render keeps the meshes' frame before for a camera with MotionBlur alone, or MotionVectorPrepass alone") {
    for (const bool blur : {true, false}) {
        CAPTURE(blur);
        auto p = Make(Render({"entity_ids", "render_world", "camera_render", "mesh_render"}));
        K::World& game = GameOf(*p);
        game.ResourceMut<C::CameraTargetSizes>()->Set(C::CameraTarget{0}, C::TargetSize{{40, 24}, 1.0F});
        Camera3dAt(game, 2, 0);
        R::Mesh3d mesh;
        mesh.model = HeldTriangle(1.0F);
        game.Insert(3, mesh);
        Place(game, 3, 0.0F, 0.5F, 0.0F);
        Frames(*p);
        REQUIRE(game.Get<R::PreviousGlobalTransform>(3) == nullptr);
        if (blur) {
            game.Insert(2, R::MotionBlur{});
        } else {
            game.Insert(2, R::MotionVectorPrepass{});
        }
        Frames(*p);
        const R::PreviousGlobalTransform* kept = game.Get<R::PreviousGlobalTransform>(3);
        CHECK_MESSAGE((kept != nullptr && SameMatrix(kept->matrix, game.Get<T::GlobalTransform>(3)->matrix)),
                      "[mb-world-previous-kept] its frame before kept (not only for TAA)");
        // The mesh moves: the prepass has this frame's place and, beside it, the frame before's (extracted for this
        // camera; without it Queue3d puts the current place there too).
        game.GetMut<T::Transform>(3)->translation.x = 1.0F;  // propagated this frame, after the First that keeps the old one
        Frames(*p);
        const auto* prepass = FirstOf<R::PassDepth>(seen.back().all);
        REQUIRE((prepass != nullptr && prepass->instances.size() == 1 && prepass->previousInstances.size() == 1));
        CHECK_MESSAGE((prepass->instances[0].world.values[12] == 1.0F && prepass->previousInstances[0].world.values[12] == 0.0F),
                      "[mb-world-previous-extracted] its prepass takes the frame before's place (not only for TAA)");
    }
}

// ---- A drawable shows what a camera draws (ImageRef's CameraTarget; ExtractedCamera::undrawnTargets)

namespace {

// A World with a camera 1 (order 0) on the main target and a camera 2 of this order on a target of 64 x 32, both seeing
// the mesh 3, which shows that target with the screen texture material.
struct Monitor final {
    std::unique_ptr<O::Product> product = Make(Render({"entity_ids", "render_world", "camera_render", "sprite_render", "mesh_render"}));
    C::CameraTarget target{};

    explicit Monitor(const std::int32_t order) {
        K::World& game = World();
        game.ResourceMut<C::CameraTargetSizes>()->Set(C::kMainTarget, C::TargetSize{{64, 32}, 1.0F});
        target = game.ResourceMut<R::RenderTargets>()->Create(R::SourceTargetDesc{R::TargetSize{64, 32}});
        Camera3dAt(game, 1);
        Camera3dAt(game, 2);
        C::Camera second;
        second.order = order;
        game.Insert(2, second);
        game.Insert(2, target);
        R::Mesh3d mesh;
        mesh.model = HeldTriangle(1.0F);
        game.Insert(3, mesh);
        Show(R::ScreenTextureMaterial(target));
        Place(game, 3, 0.0F, 0.0F, 0.0F);
    }
    [[nodiscard]] K::World& World() const { return GameOf(*product); }
    [[nodiscard]] K::World& Drawn() const { return product->World("Render").GetWorld(); }
    void Show(R::Material3d material) const { World().Insert(3, R::MeshMaterial3d{std::make_shared<const R::Material3d>(std::move(material)), {}}); }
    // The render target made for the source's; none: TextureId{}.
    [[nodiscard]] R::TextureId Texture() const {
        const R::TextureId* made = Drawn().Resource<R::TargetTextures>()->Find(target);
        return made != nullptr ? *made : R::TextureId{};
    }
    // How many draws of the last frame on on sample the target; a frame that would break RP-3 fails the case.
    [[nodiscard]] std::size_t Shown(const std::optional<R::TextureId> on = std::nullopt) const {
        const Seen& frame = seen.back();
        CHECK_MESSAGE(!Unwritten(frame.all, frame.retained, *Drawn().Resource<R::RenderTextures>()), "[ct-rp3] nothing samples a target without a picture");
        std::size_t draws = 0;
        for (const R::RenderPass& pass : frame.all) {
            if (const auto* p3 = std::get_if<R::Pass3D>(&pass); p3 != nullptr && p3->target == on) {
                for (const R::Draw3D& draw : p3->draws) draws += p3->materials[draw.material].textures == std::vector<R::TextureId>{Texture()} ? 1 : 0;
            } else if (const auto* p2 = std::get_if<R::Pass2D>(&pass); p2 != nullptr && p2->target == on) {
                for (const R::Draw2D& draw : p2->draws) draws += draw.texture == Texture() ? 1 : 0;
            }
        }
        return draws;
    }
};

} // namespace

TEST_CASE("render_extract: a mesh shows a camera's picture once an earlier camera drew it this frame, not on the picture itself") {
    const Monitor before(-1);
    Frames(*before.product);
    REQUIRE(before.Texture() != R::TextureId{});
    CHECK_MESSAGE(before.Shown() == 1, "[ct-shown] the main camera draws the mesh with the target's texture, in the first frame");
    CHECK_MESSAGE(before.Shown(before.Texture()) == 0, "[ct-not-on-itself] the camera of the picture does not draw it on itself");

    const Monitor after(1);
    Frames(*after.product, 2);
    CHECK_MESSAGE(after.Shown() == 0, "[ct-order] drawn after the main camera: no picture for it, not drawn");
}

TEST_CASE("render_extract: the picture of a camera that does not clear is shown from the frame after it first drew") {
    const Monitor c(-1);
    K::World& game = c.World();
    game.Insert(2, R::ClearColorConfig{R::ClearColorConfig::Mode::None, {}});
    // Something of its own to draw: the mesh that shows its picture is not drawn on it.
    R::Mesh3d mesh;
    mesh.model = HeldTriangle(1.0F);
    game.Insert(4, mesh);
    Place(game, 4, 0.0F, 0.0F, 0.0F);
    Frames(*c.product);
    CHECK_MESSAGE(c.Shown() == 0, "[ct-no-clear] an earlier camera that does not clear may leave its target without a picture");
    Frames(*c.product);
    CHECK_MESSAGE((c.Shown() == 1 && PassesOn(seen.back().all, c.Texture()) > 0), "[ct-no-clear-next] what is there is a frame's picture, drawn over again");
}

TEST_CASE("render_extract: a camera's picture stays when the camera is gone and its target is not") {
    const Monitor c(-1);
    Frames(*c.product);
    REQUIRE(c.Shown() == 1);
    c.World().Despawn(2);
    Frames(*c.product);
    CHECK_MESSAGE((c.Shown() == 1 && Retains(seen.back(), c.Texture())), "[ct-camera-gone] no camera names the target: its last picture stands");
}

TEST_CASE("render_extract: a second camera on a target does not draw the target's own picture on it") {
    const Monitor c(-2);
    K::World& game = c.World();
    Camera3dAt(game, 5, -1);
    game.Insert(5, R::ClearColorConfig{R::ClearColorConfig::Mode::None, {}});
    game.Insert(5, c.target);
    Frames(*c.product);
    REQUIRE(ExtractedOf(*c.product, 5) != nullptr);
    CHECK_MESSAGE(c.Shown(c.Texture()) == 0, "[ct-own-target] an earlier camera drew it, but this one draws on it");
    CHECK_MESSAGE(c.Shown() == 1, "[ct-shown] the main camera after both shows it");
}

TEST_CASE("render_extract: a camera's picture is shown while its target is retained; not before the first one, nor once the target is let go") {
    const Monitor c(-1);
    C::Camera off;
    off.order = -1;
    off.active = false;
    c.World().Insert(2, off);
    Frames(*c.product, 2);
    CHECK_MESSAGE(c.Shown() == 0, "[ct-never-drawn] a camera that never drew: the mesh is not drawn");
    off.active = true;
    c.World().Insert(2, off);
    Frames(*c.product);
    CHECK_MESSAGE(c.Shown() == 1, "[ct-shown] once it draws");
    off.active = false;
    c.World().Insert(2, off);
    Frames(*c.product);
    CHECK_MESSAGE((c.Shown() == 1 && Retains(seen.back(), c.Texture())), "[ct-retained] its last picture stays while the target is retained");
    c.World().Insert(2, C::kMainTarget);
    c.World().ResourceMut<R::RenderTargets>()->Release(c.target);
    Frames(*c.product);
    CHECK_MESSAGE((c.Texture() == R::TextureId{} && Draws3d() == 0), "[ct-let-go] no live target: not drawn");
}

TEST_CASE("render_extract: a sprite shows a camera's picture at its target's size, under the same rule") {
    const Monitor c(-1);
    K::World& game = c.World();
    Camera2dAt(game, 1);
    game.Remove<C::Camera3d>(1);
    R::Sprite sprite;
    sprite.image = c.target;
    game.Insert(4, sprite);
    Place(game, 4, 0.0F, 0.0F, 0.0F);
    Frames(*c.product);
    REQUIRE_MESSAGE(c.Shown() == 1, "[ct-sprite] drawn with the target's texture");
    const auto* items = c.Drawn().Resource<R::Extracted2dItems>();
    REQUIRE(items->items.size() == 1);
    float width = 0.0F;
    float height = 0.0F;
    for (const auto& a : items->items[0].vertices) {
        for (const auto& b : items->items[0].vertices) {
            width = std::fmax(width, a.position.x - b.position.x);
            height = std::fmax(height, a.position.y - b.position.y);
        }
    }
    CHECK_MESSAGE((width == 64.0F && height == 32.0F), "[ct-sprite-size] 64 x 32");
    C::Camera off;
    off.order = 1;
    game.Insert(2, off);
    Frames(*c.product);
    CHECK_MESSAGE(c.Shown() == 0, "[ct-sprite-order] its camera after the sprite's: not drawn");
}

TEST_CASE("render_extract: a camera's picture asked decoded by a material, or as a sky, is refused and told") {
    const Monitor c(-1);
    R::Material3d decoded = R::UnlitMaterial(c.target);
    decoded.textures[0].format = R::TextureFormat::Rgba8UnormSrgb;
    c.Show(decoded);
    R::Skybox sky;
    sky.image = c.target;
    c.World().Insert(1, sky);
    Frames(*c.product, 2);
    const auto* status = std::as_const(c.product->Buffer()).Find<GYO::Engine::MeshRender::MeshRenderStatus>();
    REQUIRE(status != nullptr);
    CHECK_MESSAGE((c.Shown() == 0 && status->Materials().materialsRefused == 1), "[ct-decoded-refused] not drawn, told through MeshRenderStatus");
    const auto* images = c.Drawn().Resource<R::RenderImages>();
    CHECK_MESSAGE((!ExtractedOf(*c.product, 1)->skybox && images->Refused() == 1 && !images->LastRefusal().empty()),
                  "[ct-sky-refused] no sky; counted once, not every frame");
}
