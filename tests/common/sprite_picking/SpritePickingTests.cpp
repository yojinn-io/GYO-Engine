// sprite_picking (docs/architecture/target/v2/picking.zh-Hant.md, section backends; picking P5/P6 declaration section
// 4.3): which sprites a 2D camera's ray hits, their order and hit data, and the events through StepPicking. A Game
// World of the backend support with world_render and sprite_picking; the camera is a 2D camera at the origin over a
// 200 x 100 target (one world unit a logical pixel: the pointer at (100 + x, 50 - y) is over the world's (x, y)). An
// exact ray is the author's (PointerRays::Set). Tags "[spk-...]" are the mutants' expectations (mutations.json).
#include <doctest/doctest.h>

#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "engine/asset/AssetStore.hpp"
#include "engine/image/ImageData.hpp"
#include "engine/image/PngLoader.hpp"
#include "engine/math/scalar/Constants.hpp"
#include "engine/render/Drawables.hpp"
#include "engine/render/RenderTargets.hpp"
#include "engine/sprite_picking/SpritePickingModule.hpp"
#include "engine/world_asset/AssetRequests.hpp"
#include "engine/world_render/WorldRenderModule.hpp"

#include "PickingBackendSupport.hpp"
#include "StoreSupport.hpp"
#include "WorldAssetSupport.hpp"

namespace {

using namespace GYO::Test::PickingBackend;
namespace R = GYO::Engine::Render;
using Action = P::PointerInput::Action;

constexpr K::EntityId kCamera = 1;
constexpr float kNear = 1000.0F;   // Default2d's near plane: the rays start at z 1000 going down
constexpr float kLength = 2000.0F; // to its far plane, at z -1000

std::vector<Unit> SpriteUnits() {
    return {UnitOf<GYO::Engine::WorldRender::WorldRenderModule>("world_render", {"transform", "camera"}),
            UnitOf<GYO::Engine::SpritePicking::SpritePickingModule>(
                "sprite_picking", {"world_picking", "world_render", "camera", "transform", "world_asset"})};
}

// The 2D camera, drawn once so that its derived values are there.
void Camera2d(BackendWorld& world) {
    world.Target(200, 100);
    world.AddCamera(kCamera, C::Projection{C::OrthographicProjection::Default2d()}, true, At({0.0F, 0.0F, 0.0F}));
    world.Frame();
}

// A sprite without a picture (1 x 1) drawn size large.
void AddSprite(BackendWorld& world, const K::EntityId id, const M::Vec3 at, const M::Vec2 size,
               const M::Quaternion rotation = {}, const M::Vec3 scale = {1.0F, 1.0F, 1.0F}) {
    R::Sprite sprite;
    sprite.customSize = size;
    world.World().Insert(id, sprite);
    world.Place(id, At(at, rotation, scale));
}

// The author's ray straight down through the world's (x, y).
M::Ray Down(const float x, const float y) { return M::Ray{{x, y, kNear}, {0.0F, 0.0F, -1.0F}}; }

// The entities the ray hits this frame, in the order reported.
std::vector<K::EntityId> HitBy(BackendWorld& world, const M::Ray& ray, const K::EntityId camera = kCamera) {
    BackendWorld::Ray(camera, ray, kLength);
    world.Frame();
    std::vector<K::EntityId> out;
    if (const std::optional<P::PointerHits> hits = world.HitsOf(camera)) {
        for (const auto& [entity, hit] : hits->picks) out.push_back(entity);
    }
    return out;
}

// The pointer over the world's (x, y).
M::Vec2 Over(const float x, const float y) { return M::Vec2{100.0F + x, 50.0F - y}; }

using Ids = std::vector<K::EntityId>;

} // namespace

TEST_CASE("sprite_picking: a ray hits a sprite inside its rectangle; left and bottom edges in, right and top out") {
    BackendWorld world(SpriteUnits());
    Camera2d(world);
    AddSprite(world, 10, {0.0F, 0.0F, 0.0F}, {20.0F, 10.0F});
    CHECK(HitBy(world, Down(0.0F, 0.0F)) == Ids{10});
    CHECK_MESSAGE(HitBy(world, Down(-10.0F, -5.0F)) == Ids{10}, "[spk-half-open] left and bottom edges in");
    CHECK_MESSAGE(HitBy(world, Down(10.0F, 0.0F)).empty(), "[spk-half-open] right edge out");
    CHECK_MESSAGE(HitBy(world, Down(0.0F, 5.0F)).empty(), "[spk-half-open] top edge out");
    CHECK(HitBy(world, Down(30.0F, 0.0F)).empty());
    // No picture and no customSize: 1 x 1 around the anchor.
    R::Sprite dot;
    world.World().Insert(11, dot);
    world.Place(11, At({100.0F, 0.0F, 0.0F}));
    CHECK(HitBy(world, Down(100.25F, 0.25F)) == Ids{11});
    CHECK(HitBy(world, Down(100.75F, 0.0F)).empty());
}

TEST_CASE("sprite_picking: of two overlapping sprites the upper is hovered; blocksLower false lets the lower in") {
    BackendWorld world(SpriteUnits());
    Camera2d(world);
    AddSprite(world, 20, {0.0F, 0.0F, 1.0F}, {40.0F, 40.0F});
    AddSprite(world, 21, {0.0F, 0.0F, 0.0F}, {40.0F, 40.0F});
    world.Move(Over(5.0F, 5.0F));
    world.Frame();
    CHECK_MESSAGE(world.Hovered() == Ids{20}, "[spk-z-order] the larger z is on top");
    const std::optional<P::PointerHits> hits = world.HitsOf(kCamera);
    REQUIRE(hits.has_value());
    REQUIRE(hits->picks.size() == 2);
    CHECK_MESSAGE(hits->picks[0].first == 20, "[spk-report-order] the upper one first");
    CHECK(hits->picks[0].second.depth < hits->picks[1].second.depth);
    CHECK_MESSAGE((hits->order == P::PickOrder{0, 0, 0}), "[spk-order] the camera's order, layer 0");
    world.World().Insert(20, P::Pickable{.blocksLower = false, .hoverable = true});
    world.Frame();
    CHECK(world.Hovered() == Ids{20, 21});
}

TEST_CASE("sprite_picking: at the same z the sprite with the larger id is on top, as it is drawn") {
    BackendWorld world(SpriteUnits());
    Camera2d(world);
    AddSprite(world, 31, {0.0F, 0.0F, 0.0F}, {40.0F, 40.0F});
    AddSprite(world, 30, {0.0F, 0.0F, 0.0F}, {40.0F, 40.0F});
    CHECK_MESSAGE(HitBy(world, Down(0.0F, 0.0F)) == (Ids{31, 30}), "[spk-tie-order] reported from the top");
    world.Move(Over(0.0F, 0.0F));
    world.Frame();
    CHECK_MESSAGE(world.Hovered() == Ids{31}, "[spk-tie-order] the one drawn last is hovered");
}

TEST_CASE("sprite_picking: a sprite is hit only by a camera whose RenderLayers share a bit with its own") {
    BackendWorld world(SpriteUnits());
    Camera2d(world);
    AddSprite(world, 40, {0.0F, 0.0F, 0.0F}, {20.0F, 20.0F});
    world.World().Insert(40, R::RenderLayers{2});
    CHECK_MESSAGE(HitBy(world, Down(0.0F, 0.0F)).empty(), "[spk-layers] layer 1 against the camera's layer 0");
    world.World().Insert(kCamera, R::RenderLayers{3});
    CHECK(HitBy(world, Down(0.0F, 0.0F)) == Ids{40});
}

TEST_CASE("sprite_picking: a sprite of an image asset is not hit until loaded, then on its picture's size") {
    WorldAssetTest::Content content("sprite-picking-asset");
    std::ifstream file(GYO_SPRITE_PICKING_TEST_PNG, std::ios::binary);
    REQUIRE(file.good());
    content.Add("pic.gradient", "image", "pic/gradient.png",
                std::string{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()})
        .Write();
    AssetTest::ControlledExecutor executor;
    GYO::Engine::WorldAsset::AssetOptions options;
    options.contentRoot = content.Root();
    options.executor = &executor;
    BackendWorld world(SpriteUnits(), &options);
    const auto* registry = std::as_const(world.Product().Buffer()).Find<GYO::Engine::Asset::AssetLoaderRegistry>();
    REQUIRE(registry != nullptr);
    REQUIRE(static_cast<bool>(registry->Register<GYO::Engine::Image::PngLoader>()));
    Camera2d(world);
    R::Sprite sprite;
    sprite.image = world.World().ResourceMut<GYO::Engine::WorldAsset::AssetRequests>()->Load<GYO::Engine::Image::ImageData>(
        GYO::Engine::Asset::AssetId("pic.gradient"));
    world.World().Insert(50, sprite);
    world.Place(50, At({0.0F, 0.0F, 0.0F}));
    CHECK_MESSAGE(HitBy(world, Down(0.0F, 0.0F)).empty(), "[spk-unloaded] not drawn yet, not hit");
    executor.RunAll();
    world.Frame();
    // The picture is 16 x 8.
    CHECK(HitBy(world, Down(7.5F, 3.5F)) == Ids{50});
    CHECK(HitBy(world, Down(8.5F, 0.0F)).empty());
}

TEST_CASE("sprite_picking: a rotated or scaled sprite is hit where it is drawn") {
    BackendWorld world(SpriteUnits());
    Camera2d(world);
    // A quarter turn about z at twice the size: the local 20 x 10 is 20 wide and 40 tall in the world.
    AddSprite(world, 60, {0.0F, 0.0F, 0.0F}, {20.0F, 10.0F}, Turn({0.0F, 0.0F, 1.0F}, M::Pi / 2.0F), {2.0F, 2.0F, 2.0F});
    CHECK(HitBy(world, Down(0.0F, 15.0F)) == Ids{60});
    CHECK(HitBy(world, Down(15.0F, 0.0F)).empty());
    // Turned 60 degrees about y (a card turning over): half as wide on the screen.
    AddSprite(world, 61, {100.0F, 0.0F, 0.0F}, {20.0F, 10.0F}, Turn({0.0F, 1.0F, 0.0F}, M::Pi / 3.0F));
    CHECK(HitBy(world, Down(104.0F, 0.0F)) == Ids{61});
    CHECK(HitBy(world, Down(106.0F, 0.0F)).empty());
}

TEST_CASE("sprite_picking: a 2D camera's rays hit sprites, whatever its projection; a 3D camera's do not") {
    BackendWorld world(SpriteUnits());
    Camera2d(world);
    // A 3D camera with an orthographic projection, and a 2D camera with a perspective one (render draws sprites with
    // it too).
    world.AddCamera(2, C::Projection{C::OrthographicProjection::Default2d()}, false, At({0.0F, 0.0F, 0.0F}));
    world.AddCamera(3, C::Projection{C::PerspectiveProjection{}}, true, At({0.0F, 0.0F, 0.0F}));
    world.Frame();
    AddSprite(world, 70, {0.0F, 0.0F, 0.0F}, {20.0F, 20.0F});
    CHECK_MESSAGE(HitBy(world, Down(0.0F, 0.0F), 2).empty(), "[spk-2d-camera] a 3D camera's ray");
    CHECK(HitBy(world, Down(0.0F, 0.0F), 3) == Ids{70});
    CHECK(HitBy(world, Down(0.0F, 0.0F)) == Ids{70});
}

TEST_CASE("sprite_picking: a hit's depth is along the ray from the near plane; its position and normal in the world") {
    BackendWorld world(SpriteUnits());
    Camera2d(world);
    AddSprite(world, 80, {0.0F, 0.0F, 2.0F}, {20.0F, 20.0F});
    BackendWorld::Ray(kCamera, Down(5.0F, 3.0F), kLength);
    world.Frame();
    std::optional<P::PointerHits> hits = world.HitsOf(kCamera);
    REQUIRE(hits.has_value());
    const P::HitData& hit = hits->picks.front().second;
    CHECK(hit.camera == kCamera);
    CHECK(hit.depth == doctest::Approx(kNear - 2.0F));
    REQUIRE(hit.position.has_value());
    CHECK(hit.position->x == doctest::Approx(5.0F));
    CHECK(hit.position->y == doctest::Approx(3.0F));
    CHECK(hit.position->z == doctest::Approx(2.0F));
    REQUIRE(hit.normal.has_value());
    CHECK(hit.normal->z == doctest::Approx(1.0F));
    // A slanted ray (an author's): the depth is its length to the sprite, not the drop in z.
    AddSprite(world, 81, {0.0F, 0.0F, 0.0F}, {2000.0F, 10.0F});
    (void)world.World().Remove<R::Sprite>(80);
    BackendWorld::Ray(kCamera, M::Ray{{0.0F, 0.0F, kNear}, {0.6F, 0.0F, -0.8F}}, kLength);
    world.Frame();
    hits = world.HitsOf(kCamera);
    REQUIRE(hits.has_value());
    CHECK_MESSAGE(hits->picks.front().second.depth == doctest::Approx(1250.0F), "[spk-depth]");
    CHECK(hits->picks.front().second.position->x == doctest::Approx(750.0F));
}

TEST_CASE("sprite_picking: a sprite past the far plane or before the near plane is not hit") {
    BackendWorld world(SpriteUnits());
    Camera2d(world);
    AddSprite(world, 90, {0.0F, 0.0F, -1500.0F}, {20.0F, 20.0F});
    AddSprite(world, 91, {0.0F, 0.0F, 1200.0F}, {20.0F, 20.0F});
    CHECK_MESSAGE(HitBy(world, Down(0.0F, 0.0F)).empty(), "[spk-near-far]");
    AddSprite(world, 92, {0.0F, 0.0F, -999.0F}, {20.0F, 20.0F});
    CHECK(HitBy(world, Down(0.0F, 0.0F)) == Ids{92});
    // The mouse's ray (world_picking's) ends at the far plane too: the middle of the 200 x 100 target is (0, 0).
    (void)world.World().Remove<R::Sprite>(92);
    world.Move({100.0F, 50.0F});
    world.Frame();
    CHECK_FALSE_MESSAGE(world.HitsOf(kCamera).has_value(), "[spk-ray-length] the far plane of the mouse's ray");
    AddSprite(world, 93, {0.0F, 0.0F, -999.0F}, {20.0F, 20.0F});
    world.Move({100.0F, 50.0F});
    world.Frame();
    REQUIRE(world.HitsOf(kCamera).has_value());
    CHECK(world.HitsOf(kCamera)->picks.front().first == 93);
}

TEST_CASE("sprite_picking: a sprite dragged onto another is dropped there, through StepPicking") {
    BackendWorld world(SpriteUnits());
    Camera2d(world);
    AddSprite(world, 100, {-50.0F, 0.0F, 0.0F}, {20.0F, 20.0F});
    AddSprite(world, 101, {50.0F, 0.0F, 0.0F}, {20.0F, 20.0F});
    world.Move(Over(-50.0F, 0.0F));
    world.Frame();
    world.Send(Action::Press, Over(-50.0F, 0.0F));
    world.Frame();
    world.Move(Over(50.0F, 0.0F));
    world.Frame();
    world.Move(Over(51.0F, 0.0F));
    world.Frame();
    world.Send(Action::Release, Over(51.0F, 0.0F));
    world.Frame();
    const std::vector<P::Dropped> dropped = world.Events<P::Dropped>();
    REQUIRE_MESSAGE(dropped.size() == 1, "[spk-drop]");
    CHECK(dropped[0].target == 101);
    CHECK(dropped[0].dropped == 100);
}

TEST_CASE("sprite_picking: a child sprite's events go up ChildOf to its parent") {
    BackendWorld world(SpriteUnits());
    Camera2d(world);
    world.Place(110, At({10.0F, 0.0F, 0.0F}));
    AddSprite(world, 111, {0.0F, 0.0F, 0.0F}, {20.0F, 20.0F});
    world.World().Insert(111, K::ChildOf{110});
    world.Frame();
    world.Move(Over(15.0F, 0.0F));
    world.Frame();
    const std::vector<P::PointerWentOver> over = world.Events<P::PointerWentOver>();
    REQUIRE(over.size() == 1);
    CHECK(over[0].target == 111);
    CHECK_MESSAGE((over[0].path == Ids{110}), "[spk-childof] the sprite where its parent put it");
}

TEST_CASE("sprite_picking: a sprite of a camera's picture is hit on its target's size; not while the target has none, nor the main target") {
    BackendWorld world(SpriteUnits());
    Camera2d(world);
    const C::CameraTarget monitor = world.World().ResourceMut<R::RenderTargets>()->Create(R::SourceTargetDesc{R::TargetSize{40, 20}});
    R::Sprite sprite;
    sprite.image = monitor;
    world.World().Insert(60, sprite);
    world.Place(60, At({0.0F, 0.0F, 0.0F}));
    world.Frame();
    CHECK_MESSAGE((HitBy(world, Down(19.5F, 9.5F)) == Ids{60} && HitBy(world, Down(20.5F, 0.0F)).empty()), "[spk-target-size] 40 x 20, as it is drawn");
    sprite.image = C::CameraTarget{monitor.id + 1};
    world.World().Insert(60, sprite);
    CHECK_MESSAGE(HitBy(world, Down(0.0F, 0.0F)).empty(), "[spk-target-unknown] no such target: not drawn, not hit");
    sprite.image = C::kMainTarget;
    world.World().Insert(60, sprite);
    CHECK_MESSAGE(HitBy(world, Down(0.0F, 0.0F)).empty(), "[spk-target-main] the main target is no picture");
    // With a size of its own the sprite would still have a rectangle: it is the picture that is missing.
    sprite.image = monitor;
    sprite.customSize = M::Vec2{40.0F, 20.0F};
    world.World().Insert(60, sprite);
    CHECK_MESSAGE((HitBy(world, Down(0.0F, 0.0F)) == Ids{60}), "[spk-target-empty] a target with a size: hit");
    for (const M::Vec2i none : {M::Vec2i{0, 20}, M::Vec2i{40, 0}}) {
        world.World().ResourceMut<C::CameraTargetSizes>()->Set(monitor, C::TargetSize{none, 1.0F});
        CHECK_MESSAGE(HitBy(world, Down(0.0F, 0.0F)).empty(), "[spk-target-empty] one side is 0: not drawn, not hit");
    }
}
