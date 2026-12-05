// effect_render in a Product of two Worlds (render-effects declaration E.4.3 P4, E.5.3 T2): "Game" with world_time, transform,
// camera, world_asset and world_render, each frame 1/16 s (four fixed steps: no time discarded by the step limit); "Render" with extractFrom "Game" and render_world,
// camera_render, mesh_render, effect_render. A recorder System in the Submit stage stands where sdl_gpu's GPUSubmit
// stands. Tags "[er-...]" are the mutants' expectations.
#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "engine/camera/Camera.hpp"
#include "engine/camera/CameraModule.hpp"
#include "engine/camera_render/CameraRenderModule.hpp"
#include "engine/effect_render/EffectRenderModule.hpp"
#include "engine/entity_ids/EntityIdsModule.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/math/linear/Quaternion.hpp"
#include "engine/mesh_render/MeshRenderModule.hpp"
#include "engine/model/ModelData.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/render/Drawables.hpp"
#include "engine/render/Effects.hpp"
#include "engine/render/Pipeline3d.hpp"
#include "engine/render/RenderCommands.hpp"
#include "engine/render/RenderShaders.hpp"
#include "engine/render/ShaderAbi.hpp"
#include "engine/render_world/RenderWorldModule.hpp"
#include "engine/transform/Transform.hpp"
#include "engine/transform/TransformModule.hpp"
#include "engine/world_asset/WorldAssetModule.hpp"
#include "engine/world_render/WorldRenderModule.hpp"
#include "engine/world_time/TimeTypes.hpp"
#include "engine/world_time/WorldTimeModule.hpp"

#include "Receipts.hpp"

namespace C = GYO::Engine::Camera;
namespace ER = GYO::Engine::EffectRender;
namespace K = GYO::Kernel;
namespace M = GYO::Engine::Math;
namespace O = GYO::Engine::Orchestration;
namespace R = GYO::Engine::Render;
namespace RW = GYO::Engine::RenderWorld;
namespace T = GYO::Engine::Transform;
namespace WT = GYO::Engine::WorldTime;

namespace {

constexpr WT::Nanoseconds kFrame = 62'500'000;

// Each frame's 3D passes, as the backend would see them at Submit.
std::vector<std::vector<R::Pass3D>> seen;

K::SystemResult Record(K::Res<R::RenderCommands> commands) {
    std::vector<R::Pass3D> passes;
    for (const R::RenderPass& pass : commands->passes) {
        if (const auto* p3 = std::get_if<R::Pass3D>(&pass)) passes.push_back(*p3);
    }
    seen.push_back(std::move(passes));
    return {};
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

template <class Unit>
void Add(O::RegisteredUnits& units, std::string name, std::vector<std::string> depends = {}) {
    units.rows.push_back(Row(name, false, std::move(depends)));
    units.modules.push_back({std::move(name), std::make_unique<Unit>()});
}

O::RegisteredUnits Units() {
    O::RegisteredUnits units;
    units.rows.push_back(Row("render", true));
    Add<GYO::Engine::EntityIds::EntityIdsModule>(units, "entity_ids");
    Add<WT::WorldTimeModule>(units, "world_time");
    Add<GYO::Engine::WorldAsset::WorldAssetModule>(units, "world_asset");
    Add<T::TransformModule>(units, "transform");
    Add<C::CameraModule>(units, "camera", {"transform"});
    Add<GYO::Engine::WorldRender::WorldRenderModule>(units, "world_render", {"render"});
    Add<RW::RenderWorldModule>(units, "render_world", {"render"});
    Add<GYO::Engine::CameraRender::CameraRenderModule>(units, "camera_render", {"render", "render_world"});
    Add<GYO::Engine::MeshRender::MeshRenderModule>(units, "mesh_render", {"render", "render_world", "camera_render"});
    Add<ER::EffectRenderModule>(units, "effect_render", {"render", "render_world", "camera_render", "mesh_render"});
    return units;
}

// The Game World's time (1/16 s a frame) and its main target (1280 x 720).
GYO::Engine::Base::Result<void, O::OrchestrationError> TimeAndTarget(K::World& w) {
    w.SetResource(WT::TimeSampling{kFrame, WT::SamplingMode::ManualDelta});
    C::CameraTargetSizes sizes;
    sizes.Set(C::CameraTarget{}, C::TargetSize{{1280, 720}, 1.0F});
    w.SetResource(std::move(sizes));
    return {};
}

O::WorldDescription Game() {
    O::WorldDescription w;
    w.name = "Game";
    w.units = {"entity_ids", "world_time", "world_asset", "transform", "camera", "world_render"};
    w.prepare.push_back(&TimeAndTarget);
    return w;
}

O::WorldDescription Render() {
    O::WorldDescription w;
    w.name = "Render";
    w.units = {"entity_ids", "render_world", "camera_render", "mesh_render", "effect_render"};
    w.extractFrom = "Game";
    w.build = [](O::WorldSetup& s) {
        K::SystemOptions o;
        o.name = "TestRecord";
        K::Mount m;
        m.schedule = "Main";
        m.stage = std::string(RW::kSubmitStage);
        o.mounts.push_back(std::move(m));
        s.Registrar().AddSystem<&Record>(std::move(o));
        GYO::Test::AddAllDoneBackend(s.Registrar(), "Main");
    };
    return w;
}

std::unique_ptr<O::Product> Make() {
    seen.clear();
    O::ProductDescription d;
    d.name = "effects";
    d.worlds.push_back(Game());
    d.worlds.push_back(Render());
    auto built = O::Product::Build(std::move(d), Units());
    REQUIRE_MESSAGE(static_cast<bool>(built), (built ? std::string() : built.error().detail));
    return std::move(*built);
}

K::World& GameOf(O::Product& p) { return p.World("Game").GetWorld(); }
K::World& RenderOf(O::Product& p) { return p.World("Render").GetWorld(); }

void Frames(O::Product& p, const int count = 1) {
    for (int i = 0; i < count; ++i) {
        auto ran = p.RunFrame();
        REQUIRE_MESSAGE(static_cast<bool>(ran), (ran ? std::string() : ran.error().message + "\n" + ran.error().detail));
    }
}

void Place(K::World& world, const K::EntityId id, const M::Vec3 at, const M::Quaternion turn = {}) {
    T::Transform t;
    t.translation = at;
    t.rotation = turn;
    world.Insert(id, t);
    world.Insert(id, T::GlobalTransform{T::ToMatrix(t)});
}

// A 3D camera at at, looking along its +Z turned by turn.
void Camera3dAt(K::World& world, const K::EntityId id, const std::int32_t order, const M::Vec3 at, const M::Quaternion turn = {}) {
    C::Camera camera;
    camera.order = order;
    world.Insert(id, camera);
    world.Insert(id, C::Camera3d{});
    world.Insert(id, C::CameraTarget{});
    world.Insert(id, C::Projection{C::PerspectiveProjection{}});
    world.Insert(id, C::ComputedCamera{});
    world.Insert(id, C::CameraView{});
    Place(world, id, at, turn);
}

// An emitter of amount particles that all live at once (explosiveness 1), one second each, standing still.
R::ParticleEmitter Burst(const std::uint32_t amount) {
    R::ParticleEmitter e;
    e.amount = amount;
    e.explosiveness = 1.0F;
    e.gravity = {};
    e.shape = R::ParticleBox{{1.0F, 1.0F, 1.0F}};
    return e;
}

std::uint64_t AliveOf(O::Product& p) {
    const auto* status = std::as_const(p.Buffer()).Find<ER::EffectRenderStatus>();
    REQUIRE(status != nullptr);
    return status->ParticlesAlive();
}

const ER::ParticleStore& Store(O::Product& p) {
    const auto* store = RenderOf(p).Resource<ER::ParticleStore>();
    REQUIRE(store != nullptr);
    return *store;
}

// The draws of the last frame's pass at index (the cameras' order) whose instances are particles (Queued3dDraws: own
// vertices, the particle quad's 4).
std::vector<R::Draw3D> ParticleDraws(const std::size_t pass) {
    std::vector<R::Draw3D> out;
    REQUIRE(!seen.empty());
    REQUIRE(pass < seen.back().size());
    for (const R::Draw3D& draw : seen.back()[pass].draws) {
        if (draw.mesh == R::MeshId{} && draw.indexCount == 6) out.push_back(draw);
    }
    return out;
}

std::vector<R::Instance3D> InstancesOf(const R::Pass3D& pass, const R::Draw3D& draw) {
    return {pass.instances.begin() + draw.instanceOffset, pass.instances.begin() + draw.instanceOffset + draw.instanceCount};
}

R::ShaderId VertexOf(const R::Pass3D& pass, const R::Draw3D& draw) {
    REQUIRE(draw.material < pass.materials.size());
    return R::ShaderIdFor(pass.materials[draw.material], R::VertexKey());
}

std::shared_ptr<const R::Material3d> Held(R::Material3d material) { return std::make_shared<const R::Material3d>(std::move(material)); }

bool Same(const M::Vec3 a, const M::Vec3 b) { return a.x == b.x && a.y == b.y && a.z == b.z; }

// The values the simulation reads (Math's vectors have no ==, so no emitter has one).
bool SameValues(const R::ParticleEmitter& a, const R::ParticleEmitter& b) {
    return a.emitting == b.emitting && a.amount == b.amount && a.lifetime == b.lifetime && a.oneShot == b.oneShot &&
           a.explosiveness == b.explosiveness && a.seed == b.seed && Same(a.direction, b.direction) && a.speed == b.speed &&
           Same(a.gravity, b.gravity) && a.size == b.size && a.color == b.color && a.facing == b.facing;
}

} // namespace

TEST_CASE("effect_render: particles live as the emitter says: born over a lifetime, as many as its amount; a one-shot runs out") {
    auto p = Make();
    K::World& game = GameOf(*p);
    Camera3dAt(game, 1, 0, {0.0F, 0.0F, -10.0F});
    R::ParticleEmitter e;
    e.amount = 4;
    e.gravity = {};
    game.Insert(2, e);
    Place(game, 2, {});
    R::ParticleEmitter once = Burst(3);
    once.oneShot = true;
    game.Insert(3, once);
    Place(game, 3, {});
    // 1/16 s a frame: the first emitter's slots are born at 0, 0.25, 0.5 and 0.75 s (frames 1, 5, 9 and 13); the
    // one-shot's three at once.
    Frames(*p);
    CHECK(AliveOf(*p) == 1 + 3);
    Frames(*p, 4);
    CHECK(AliveOf(*p) == 2 + 3);
    Frames(*p, 8);
    CHECK(AliveOf(*p) == 4 + 3);
    // The one-shot's particles are gone after its OneShotDuration (1 s, past it in frame 17); the first emitter goes on.
    Frames(*p, 4);
    CHECK_MESSAGE(AliveOf(*p) == 4, "[er-one-shot] " << AliveOf(*p));
    Frames(*p, 10);
    CHECK(AliveOf(*p) == 4);
}

TEST_CASE("effect_render: the source's pause holds the particles; not emitting, the living run out") {
    auto p = Make();
    K::World& game = GameOf(*p);
    Camera3dAt(game, 1, 0, {0.0F, 0.0F, -10.0F});
    R::ParticleEmitter e = Burst(5);
    e.speed = {1.0F, 1.0F};
    game.Insert(2, e);
    Place(game, 2, {});
    Frames(*p, 3);
    REQUIRE(AliveOf(*p) == 5);
    const R::EmitterParticles before = Store(*p).byEntity.at(2);
    game.ResourceMut<WT::TimeControl>()->paused = 1;
    Frames(*p, 4);
    const R::EmitterParticles& held = Store(*p).byEntity.at(2);
    REQUIRE(held.slots.size() == before.slots.size());
    bool same = held.time == before.time;
    for (std::size_t i = 0; i < held.slots.size(); ++i) same = same && Same(held.slots[i].position, before.slots[i].position);
    CHECK_MESSAGE(same, "[er-virtual-time] a paused source's particles do not move (the render World's own time is not theirs)");
    game.ResourceMut<WT::TimeControl>()->paused = 0;
    e.emitting = false;
    game.Insert(2, e);
    Frames(*p, 2);
    CHECK(AliveOf(*p) == 5);
    Frames(*p, 14);
    CHECK(AliveOf(*p) == 0);
}

TEST_CASE("effect_render: the particles live in the render World alone; the source's emitter is not changed; a gone emitter's are dropped") {
    auto p = Make();
    K::World& game = GameOf(*p);
    Camera3dAt(game, 1, 0, {0.0F, 0.0F, -10.0F});
    const R::ParticleEmitter e = Burst(4);
    game.Insert(2, e);
    Place(game, 2, {});
    game.Insert(3, e);
    Place(game, 3, {});
    Frames(*p, 2);
    CHECK_MESSAGE(!game.Types().ResourceIdOf<ER::ParticleStore>().has_value(), "[er-no-source-state] the source World has no particle store");
    const R::ParticleEmitter* after = game.Get<R::ParticleEmitter>(2);
    REQUIRE(after != nullptr);
    CHECK_MESSAGE(SameValues(*after, e), "[er-no-source-state] the source's emitter keeps its values");
    CHECK(Store(*p).byEntity.count(2) == 1);
    CHECK(Store(*p).byEntity.count(3) == 1);
    game.Remove<R::ParticleEmitter>(2);
    game.Despawn(3);
    Frames(*p);
    CHECK_MESSAGE(Store(*p).byEntity.empty(), "[er-gone-dropped] an emitter not extracted this frame loses its particles");
    CHECK(AliveOf(*p) == 0);
}

TEST_CASE("effect_render: a replaced source drops every emitter's particles, even one of the same entity id") {
    auto p = Make();
    K::World& game = GameOf(*p);
    Camera3dAt(game, 1, 0, {0.0F, 0.0F, -10.0F});
    R::ParticleEmitter e;
    e.amount = 4;
    game.Insert(2, e);
    Place(game, 2, {});
    // Slots born at frames 1 and 5.
    Frames(*p, 6);
    REQUIRE(AliveOf(*p) == 2);
    REQUIRE(static_cast<bool>(p->ReplaceWorld("Game", O::ReplaceRequest{{}, {}, O::ReplaceOrder::BuildNewFirst})));
    K::World& fresh = GameOf(*p);
    Camera3dAt(fresh, 1, 0, {0.0F, 0.0F, -10.0F});
    fresh.Insert(2, e);
    Place(fresh, 2, {});
    Frames(*p);
    CHECK_MESSAGE(AliveOf(*p) == 1, "[er-swap-dropped] the new source's emitter starts again: " << AliveOf(*p));
    CHECK(Store(*p).byEntity.at(2).round == 0);
}

TEST_CASE("effect_render: an emitter is one draw a camera, its living particles the instances; Camera and Velocity instances") {
    auto p = Make();
    K::World& game = GameOf(*p);
    Camera3dAt(game, 1, 0, {0.0F, 0.0F, -10.0F});
    R::ParticleEmitter e = Burst(6);
    e.size = {0.5F, 0.5F};
    e.angle = {0.25F, 0.25F};
    game.Insert(2, e);
    Place(game, 2, {});
    R::ParticleEmitter fast = Burst(2);
    fast.facing = R::ParticleFacing::Velocity;
    fast.speed = {2.0F, 2.0F};
    fast.spread = 0.0F;
    fast.velocityStretch = 0.5F;
    game.Insert(3, fast);
    Place(game, 3, {3.0F, 0.0F, 0.0F});
    Frames(*p);
    REQUIRE(seen.back().size() == 1);
    const R::Pass3D& pass = seen.back()[0];
    const std::vector<R::Draw3D> draws = ParticleDraws(0);
    REQUIRE_MESSAGE(draws.size() == 2, "[er-one-draw] one draw an emitter");
    CHECK(((draws[0].instanceCount == 6 && draws[1].instanceCount == 2) || (draws[0].instanceCount == 2 && draws[1].instanceCount == 6)));
    const R::ShaderId billboard = RenderOf(*p).ResourceMut<R::RenderShaders>()->Named(R::ShaderAbi::ShaderName(R::ShaderAbi::kParticleBillboardVertexSource));
    const R::ShaderId velocity = RenderOf(*p).ResourceMut<R::RenderShaders>()->Named(R::ShaderAbi::ShaderName(R::ShaderAbi::kParticleVelocityVertexSource));
    // Which draw is which: by their instances (6 of the Camera facing's emitter, 2 of the other).
    const bool firstIsCamera = draws[0].instanceCount == 6;
    const R::Draw3D& cameraDraw = firstIsCamera ? draws[0] : draws[1];
    const R::Draw3D& velocityDraw = firstIsCamera ? draws[1] : draws[0];
    CHECK_MESSAGE(VertexOf(pass, cameraDraw) == billboard, "[er-billboard-vertex] a material without a vertex stage takes the Camera facing's");
    CHECK_MESSAGE(VertexOf(pass, velocityDraw) == velocity, "[er-velocity-vertex] and the Velocity facing's");
    for (const R::Instance3D& instance : InstancesOf(pass, cameraDraw)) {
        CHECK(instance.world.values[0] == doctest::Approx(0.5F * std::cos(0.25F)).epsilon(1e-4));
        CHECK(instance.world.values[1] == doctest::Approx(0.5F * std::sin(0.25F)).epsilon(1e-4));
        CHECK(std::fabs(instance.world.values[12]) <= 1.0F);
        CHECK(instance.world.values[15] == 1.0F);
    }
    for (const R::Instance3D& instance : InstancesOf(pass, velocityDraw)) {
        // Up (the default direction) at 2 m/s: y is 1 x (1 + 2 x 0.5) long.
        CHECK(instance.world.values[5] == doctest::Approx(2.0F).epsilon(1e-4));
        CHECK(instance.world.values[0] == doctest::Approx(1.0F).epsilon(1e-4));
    }
    CHECK(cameraDraw.blend == R::BlendMode::Alpha);
    CHECK_FALSE(cameraDraw.depthWrite);
}

TEST_CASE("effect_render: two cameras: the same instances for Add, each far to near for Alpha; an author's vertex stage is kept") {
    auto p = Make();
    K::World& game = GameOf(*p);
    // One camera looking along +Z, one from the side looking along -X.
    Camera3dAt(game, 1, 0, {0.0F, 0.0F, -10.0F});
    Camera3dAt(game, 2, 1, {10.0F, 0.0F, 0.0F}, M::MakeQuaternionFromAxisAngle({0.0F, 1.0F, 0.0F}, -1.5707964F));
    game.Insert(2, R::ClearColorConfig{R::ClearColorConfig::Mode::None, {}});
    R::ParticleEmitter e = Burst(8);
    e.shape = R::ParticleBox{{3.0F, 3.0F, 3.0F}};
    game.Insert(3, e);
    game.Insert(3, R::EffectMaterial3d{Held(R::UnlitMaterial({}, R::TextureFilter::Linear, R::BlendMode::Add)), {}});
    Place(game, 3, {});
    game.Insert(4, e);
    Place(game, 4, {});
    // An author's own vertex stage (a built-in name here): kept as it is.
    R::Material3d own = R::UnlitMaterial({}, R::TextureFilter::Linear, R::BlendMode::Add);
    own.vertexShader = R::MaterialShader{{R::NamedShaderVariant{R::VertexKey(), "my_particles.vert"}}};
    game.Insert(5, Burst(2));
    game.Insert(5, R::EffectMaterial3d{Held(own), {}});
    Place(game, 5, {});
    Frames(*p);
    REQUIRE(seen.back().size() == 2);
    const R::Pass3D& front = seen.back()[0];
    const R::Pass3D& side = seen.back()[1];
    const std::vector<R::Draw3D> frontDraws = ParticleDraws(0);
    const std::vector<R::Draw3D> sideDraws = ParticleDraws(1);
    REQUIRE(frontDraws.size() == 3);
    REQUIRE(sideDraws.size() == 3);
    const auto byBlendAndCount = [](const std::vector<R::Draw3D>& draws, const R::BlendMode blend, const std::uint32_t count) {
        const auto found = std::find_if(draws.begin(), draws.end(), [&](const R::Draw3D& d) { return d.blend == blend && d.instanceCount == count; });
        REQUIRE(found != draws.end());
        return *found;
    };
    const std::vector<R::Instance3D> addFront = InstancesOf(front, byBlendAndCount(frontDraws, R::BlendMode::Add, 8));
    const std::vector<R::Instance3D> addSide = InstancesOf(side, byBlendAndCount(sideDraws, R::BlendMode::Add, 8));
    REQUIRE(addFront.size() == addSide.size());
    CHECK_MESSAGE(std::memcmp(addFront.data(), addSide.data(), addFront.size() * sizeof(R::Instance3D)) == 0,
                  "[er-add-same-instances] Add's instances are the same for every camera (slot order)");
    const auto farToNear = [](const std::vector<R::Instance3D>& instances, const M::Matrix4& viewFromWorld) {
        for (std::size_t i = 1; i < instances.size(); ++i) {
            const auto z = [&](const R::Instance3D& x) {
                return M::TransformPoint(viewFromWorld, M::Vec3{x.world.values[12], x.world.values[13], x.world.values[14]}).z;
            };
            if (z(instances[i - 1]) < z(instances[i])) return false;
        }
        return true;
    };
    const std::vector<R::Instance3D> alphaFront = InstancesOf(front, byBlendAndCount(frontDraws, R::BlendMode::Alpha, 8));
    const std::vector<R::Instance3D> alphaSide = InstancesOf(side, byBlendAndCount(sideDraws, R::BlendMode::Alpha, 8));
    const M::Matrix4 frontView = *M::Inverse(front.worldFromView);
    const M::Matrix4 sideView = *M::Inverse(side.worldFromView);
    CHECK_MESSAGE(farToNear(alphaFront, frontView), "[er-alpha-sorted] Alpha's instances far to near from each camera");
    CHECK(farToNear(alphaSide, sideView));
    CHECK_FALSE((farToNear(alphaFront, sideView) && farToNear(alphaSide, frontView)));
    const R::Draw3D owned = byBlendAndCount(frontDraws, R::BlendMode::Add, 2);
    CHECK_MESSAGE(VertexOf(front, owned) == RenderOf(*p).ResourceMut<R::RenderShaders>()->Named("my_particles.vert"),
                  "[er-author-vertex-kept] the author's vertex stage stays");
}

TEST_CASE("effect_render: a camera of other layers, or one whose frustum the particles are out of, has no draw of them") {
    auto p = Make();
    K::World& game = GameOf(*p);
    Camera3dAt(game, 1, 0, {0.0F, 0.0F, -10.0F});
    R::ParticleEmitter e = Burst(3);
    e.shape = R::ParticlePoint{};
    game.Insert(2, e);
    game.Insert(2, R::RenderLayers{2});
    Place(game, 2, {});
    // Behind the camera.
    game.Insert(3, e);
    Place(game, 3, {0.0F, 0.0F, -30.0F});
    game.Insert(4, e);
    Place(game, 4, {});
    Frames(*p);
    REQUIRE(seen.back().size() == 1);
    const std::vector<R::Draw3D> draws = ParticleDraws(0);
    CHECK_MESSAGE(draws.size() == 1, "[er-layers-frustum] only the emitter in the camera's layers and frustum: " << draws.size());
    CHECK(AliveOf(*p) == 9);
}

TEST_CASE("effect_render: a material that cannot be drawn leaves the particles going, undrawn, and is told; the render World sums") {
    auto p = Make();
    K::World& game = GameOf(*p);
    Camera3dAt(game, 1, 0, {0.0F, 0.0F, -10.0F});
    // The built-in unlit shader with parameters by name: refused (render's ExtractMaterial), counted.
    R::Material3d refused = R::UnlitMaterial({}, R::TextureFilter::Linear, R::BlendMode::Alpha);
    refused.parameters = std::vector<R::NamedParameter>{{"glow", {1.0}}};
    R::EffectMaterial3d given;
    given.material = Held(refused);
    game.Insert(2, Burst(3));
    game.Insert(2, given);
    Place(game, 2, {});
    game.Insert(3, Burst(2));
    Place(game, 3, {});
    Frames(*p, 2);
    CHECK_MESSAGE((Store(*p).byEntity.count(2) == 1 && AliveOf(*p) == 5),
                  "[er-undrawn-simulated] an emitter whose material is refused still lives: " << AliveOf(*p));
    CHECK_MESSAGE(ParticleDraws(0).size() == 1, "[er-undrawn-simulated] only the drawable emitter is drawn");
    const auto* status = std::as_const(p->Buffer()).Find<ER::EffectRenderStatus>();
    REQUIRE(status != nullptr);
    CHECK_MESSAGE((status->Materials().materialsRefused == 1 && !status->Materials().lastRefusal.empty()),
                  "[er-material-told] the refused material is told in EffectRenderStatus::Materials");
    const auto summed = RenderOf(*p).Summary();
    CHECK_MESSAGE(static_cast<bool>(summed), "[er-render-world-sums] every Resource of the render World hashes (as nothing): "
                                                 << (summed ? std::string() : summed.error().detail));
}

// ---- Trails (render-effects declaration E.5.2, E.5.3 T2): frames of 1/16 s.

namespace {

// A trail that lives half a second and records a point each quarter metre, in a colour of its own.
R::Trail QuarterTrail(const R::Color8 color = {200, 100, 50, 255}) {
    R::Trail t;
    t.lifetime = 0.5F;
    t.minVertexDistance = 0.25F;
    t.color = color;
    return t;
}

const ER::TrailStore& Trails(O::Product& p) {
    const auto* store = RenderOf(p).Resource<ER::TrailStore>();
    REQUIRE(store != nullptr);
    return *store;
}

std::size_t PointsOf(O::Product& p, const std::uint64_t entity) {
    const auto found = Trails(p).byEntity.find(entity);
    return found != Trails(p).byEntity.end() ? found->second.size() : 0;
}

// The last frame's draws at pass index whose one instance has colour (a trail's band).
std::vector<R::Draw3D> TrailDraws(const std::size_t pass, const R::Color8 color) {
    std::vector<R::Draw3D> out;
    REQUIRE(!seen.empty());
    REQUIRE(pass < seen.back().size());
    const R::Pass3D& p = seen.back()[pass];
    for (const R::Draw3D& draw : p.draws) {
        if (draw.mesh == R::MeshId{} && draw.instanceCount == 1 && p.instances[draw.instanceOffset].color == color) out.push_back(draw);
    }
    return out;
}

// A draw's own vertices (its indices name 0 to the largest).
std::vector<R::Vertex3D> VerticesOf(const R::Pass3D& pass, const R::Draw3D& draw) {
    std::uint32_t largest = 0;
    for (std::uint32_t i = 0; i < draw.indexCount; ++i) largest = std::max(largest, pass.indices[draw.indexOffset + i]);
    return {pass.vertices.begin() + draw.vertexOffset, pass.vertices.begin() + draw.vertexOffset + largest + 1};
}

bool HasVertexAt(const std::vector<R::Vertex3D>& vertices, const M::Vec3 at) {
    return std::any_of(vertices.begin(), vertices.end(), [&](const R::Vertex3D& v) { return Same(v.position, at); });
}

} // namespace

TEST_CASE("effect_render: a trail records its entity's way: a point each minVertexDistance, the band's head on the entity; old points dropped; paused, held") {
    auto p = Make();
    K::World& game = GameOf(*p);
    Camera3dAt(game, 1, 0, {0.0F, 0.0F, -10.0F});
    const R::Trail t = QuarterTrail();
    game.Insert(2, t);
    Place(game, 2, {});
    Frames(*p);
    CHECK(PointsOf(*p, 2) == 1);
    CHECK(TrailDraws(0, t.color).empty());
    Place(game, 2, {0.125F, 0.0F, 0.0F});
    Frames(*p);
    CHECK_MESSAGE(PointsOf(*p, 2) == 1, "[er-trail-min-distance] an eighth of a metre records no point: " << PointsOf(*p, 2));
    std::vector<R::Draw3D> draws = TrailDraws(0, t.color);
    REQUIRE(draws.size() == 1);
    CHECK_MESSAGE(HasVertexAt(VerticesOf(seen.back()[0], draws[0]), {0.125F, 0.0F, 0.0F}), "[er-trail-head] the band reaches the entity this frame");
    Place(game, 2, {0.25F, 0.0F, 0.0F});
    Frames(*p);
    CHECK(PointsOf(*p, 2) == 2);
    // Standing still: the first point (frame 1) is past the lifetime 9 frames after it was recorded (0.5625 s, frame 10).
    Frames(*p, 6);
    CHECK(PointsOf(*p, 2) == 2);
    Frames(*p);
    CHECK_MESSAGE(PointsOf(*p, 2) == 1, "[er-trail-aged-out] a point past the lifetime is dropped: " << PointsOf(*p, 2));
    const auto* status = std::as_const(p->Buffer()).Find<ER::EffectRenderStatus>();
    REQUIRE(status != nullptr);
    CHECK(status->TrailPoints() == 1);
    const std::vector<R::TrailPoint> before = Trails(*p).byEntity.at(2);
    game.ResourceMut<WT::TimeControl>()->paused = 1;
    Place(game, 2, {3.0F, 0.0F, 0.0F});
    Frames(*p, 4);
    const std::vector<R::TrailPoint>& held = Trails(*p).byEntity.at(2);
    REQUIRE(held.size() == before.size());
    CHECK_MESSAGE((Same(held[0].position, before[0].position) && held[0].age == before[0].age), "[er-trail-paused] a paused source's trail holds");
    // Its band still reaches the entity (moved while paused).
    const std::vector<R::Draw3D> pausedDraws = TrailDraws(0, t.color);
    REQUIRE(pausedDraws.size() == 1);
    CHECK_MESSAGE(HasVertexAt(VerticesOf(seen.back()[0], pausedDraws[0]), {3.0F, 0.0F, 0.0F}), "[er-trail-head] paused, the band reaches the entity");
}

TEST_CASE("effect_render: a trail turned off for a frame across a teleport draws no line from the old place to the new") {
    auto p = Make();
    K::World& game = GameOf(*p);
    Camera3dAt(game, 1, 0, {0.0F, 0.0F, -10.0F});
    R::Trail t = QuarterTrail();
    game.Insert(2, t);
    Place(game, 2, {});
    Frames(*p);
    Place(game, 2, {0.5F, 0.0F, 0.0F});
    Frames(*p);
    // Off for one frame, moved 4 m on, on again; then on half a metre more.
    t.emitting = false;
    game.Insert(2, t);
    Place(game, 2, {4.5F, 0.0F, 0.0F});
    Frames(*p);
    t.emitting = true;
    game.Insert(2, t);
    Frames(*p);
    Place(game, 2, {5.0F, 0.0F, 0.0F});
    Frames(*p);
    const std::vector<R::Draw3D> draws = TrailDraws(0, t.color);
    REQUIRE(draws.size() == 1);
    const R::Pass3D& pass = seen.back()[0];
    const std::vector<R::Vertex3D> vertices = VerticesOf(pass, draws[0]);
    // A triangle with a vertex at the old place (x 0.5 or less) and one at the new (x 4.5 or more) would cross the gap.
    bool crosses = false;
    for (std::uint32_t i = 0; i + 2 < draws[0].indexCount; i += 3) {
        bool old = false;
        bool fresh = false;
        for (std::uint32_t j = 0; j < 3; ++j) {
            const float x = vertices[pass.indices[draws[0].indexOffset + i + j]].position.x;
            old = old || x <= 0.5F;
            fresh = fresh || x >= 4.5F;
        }
        crosses = crosses || (old && fresh);
    }
    CHECK_MESSAGE(!crosses, "[er-trail-restart] no triangle joins the old line to the new one");
    CHECK(HasVertexAt(vertices, {5.0F, 0.0F, 0.0F}));
    CHECK(HasVertexAt(vertices, {0.5F, 0.0F, 0.0F}));
}

TEST_CASE("effect_render: a trail not emitting records nothing and does not reach its entity; its points run out; a gone trail's are dropped") {
    auto p = Make();
    K::World& game = GameOf(*p);
    Camera3dAt(game, 1, 0, {0.0F, 0.0F, -10.0F});
    R::Trail t = QuarterTrail();
    game.Insert(2, t);
    Place(game, 2, {});
    Frames(*p);
    Place(game, 2, {0.25F, 0.0F, 0.0F});
    Frames(*p);
    Place(game, 2, {0.5F, 0.0F, 0.0F});
    Frames(*p);
    REQUIRE(PointsOf(*p, 2) == 3);
    t.emitting = false;
    game.Insert(2, t);
    Place(game, 2, {5.0F, 0.0F, 0.0F});
    Frames(*p);
    CHECK(PointsOf(*p, 2) == 3);
    const std::vector<R::Draw3D> draws = TrailDraws(0, t.color);
    REQUIRE(draws.size() == 1);
    CHECK_MESSAGE(!HasVertexAt(VerticesOf(seen.back()[0], draws[0]), {5.0F, 0.0F, 0.0F}),
                  "[er-trail-not-emitting] a trail not emitting draws no line to where its entity went");
    Frames(*p, 8);
    CHECK(PointsOf(*p, 2) == 0);
    CHECK(TrailDraws(0, t.color).empty());
    CHECK_MESSAGE(!game.Types().ResourceIdOf<ER::TrailStore>().has_value(), "[er-no-source-state] the source World has no trail store");
    game.Insert(3, QuarterTrail());
    Place(game, 3, {});
    Frames(*p);
    REQUIRE(Trails(*p).byEntity.count(3) == 1);
    game.Despawn(3);
    game.Remove<R::Trail>(2);
    Frames(*p);
    CHECK_MESSAGE(Trails(*p).byEntity.empty(), "[er-trail-gone-dropped] a trail not extracted this frame loses its points");
}

TEST_CASE("effect_render: a trail is one draw a camera, the same vertices for each; the Engine's trail vertex stage, an author's kept") {
    auto p = Make();
    K::World& game = GameOf(*p);
    Camera3dAt(game, 1, 0, {0.0F, 0.0F, -10.0F});
    Camera3dAt(game, 2, 1, {10.0F, 0.0F, 0.0F}, M::MakeQuaternionFromAxisAngle({0.0F, 1.0F, 0.0F}, -1.5707964F));
    game.Insert(2, R::ClearColorConfig{R::ClearColorConfig::Mode::None, {}});
    const R::Trail engine = QuarterTrail({200, 100, 50, 255});
    game.Insert(3, engine);
    Place(game, 3, {});
    R::Material3d own = R::UnlitMaterial({}, R::TextureFilter::Linear, R::BlendMode::Add);
    own.vertexShader = R::MaterialShader{{R::NamedShaderVariant{R::VertexKey(), "my_trail.vert"}}};
    const R::Trail authored = QuarterTrail({10, 20, 30, 255});
    game.Insert(4, authored);
    game.Insert(4, R::EffectMaterial3d{Held(own), {}});
    Place(game, 4, {0.0F, 1.0F, 0.0F});
    // Of another layer: no camera draws it.
    const R::Trail hidden = QuarterTrail({1, 2, 3, 255});
    game.Insert(5, hidden);
    game.Insert(5, R::RenderLayers{2});
    Place(game, 5, {});
    Frames(*p);
    // Half a metre on: a second point each, the band from the first to the entity.
    Place(game, 3, {0.5F, 0.0F, 0.0F});
    Place(game, 4, {0.5F, 1.0F, 0.0F});
    Place(game, 5, {0.5F, 0.0F, 0.0F});
    Frames(*p);
    REQUIRE(seen.back().size() == 2);
    const R::Pass3D& front = seen.back()[0];
    const R::Pass3D& side = seen.back()[1];
    const std::vector<R::Draw3D> frontDraws = TrailDraws(0, engine.color);
    const std::vector<R::Draw3D> sideDraws = TrailDraws(1, engine.color);
    REQUIRE_MESSAGE((frontDraws.size() == 1 && sideDraws.size() == 1), "[er-trail-one-draw] one draw a camera");
    const std::vector<R::Vertex3D> a = VerticesOf(front, frontDraws[0]);
    const std::vector<R::Vertex3D> b = VerticesOf(side, sideDraws[0]);
    REQUIRE(a.size() == 4);
    REQUIRE(a.size() == b.size());
    CHECK_MESSAGE(std::memcmp(a.data(), b.data(), a.size() * sizeof(R::Vertex3D)) == 0, "[er-trail-same-vertices] the same vertices for every camera");
    const R::ShaderId trailVertex = RenderOf(*p).ResourceMut<R::RenderShaders>()->Named(R::ShaderAbi::ShaderName(R::ShaderAbi::kTrailVertexSource));
    CHECK_MESSAGE(VertexOf(front, frontDraws[0]) == trailVertex, "[er-trail-vertex] a material without a vertex stage takes the trail's");
    const std::vector<R::Draw3D> owned = TrailDraws(0, authored.color);
    REQUIRE(owned.size() == 1);
    CHECK_MESSAGE(VertexOf(front, owned[0]) == RenderOf(*p).ResourceMut<R::RenderShaders>()->Named("my_trail.vert"),
                  "[er-trail-author-vertex-kept] the author's vertex stage stays");
    CHECK(owned[0].blend == R::BlendMode::Add);
    const R::Instance3D& instance = front.instances[frontDraws[0].instanceOffset];
    const M::Matrix4 identity{};
    CHECK(std::memcmp(&instance.world, &identity, sizeof(M::Matrix4)) == 0);
    CHECK(frontDraws[0].blend == R::BlendMode::Alpha);
    CHECK_FALSE(frontDraws[0].depthWrite);
    CHECK_MESSAGE(TrailDraws(0, hidden.color).empty(), "[er-trail-layers] a camera of other layers has no draw of it");
    const auto* status = std::as_const(p->Buffer()).Find<ER::EffectRenderStatus>();
    REQUIRE(status != nullptr);
    CHECK(status->TrailPoints() == 6);
}

TEST_CASE("effect_render: an effect is drawn in its EffectMaterial3d, a mesh on the same entity in its MeshMaterial3d") {
    auto p = Make();
    K::World& game = GameOf(*p);
    Camera3dAt(game, 1, 0, {0.0F, 0.0F, -10.0F});
    // One triangle at the model's one node.
    GYO::Engine::Model::ModelData model;
    model.nodes.resize(1);
    GYO::Engine::Model::Mesh triangle;
    triangle.positions = {{0.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F}, {1.0F, 1.0F, 0.0F}};
    triangle.normals = {{0.0F, 0.0F, -1.0F}, {0.0F, 0.0F, -1.0F}, {0.0F, 0.0F, -1.0F}};
    triangle.indices = {0, 1, 2};
    model.meshes.push_back(triangle);
    R::Mesh3d mesh;
    mesh.model = std::make_shared<const GYO::Engine::Model::ModelData>(std::move(model));
    // Entity 3 carries a mesh in an opaque material and a trail and an emitter in an added one.
    const R::Trail both = QuarterTrail({10, 20, 30, 255});
    game.Insert(3, mesh);
    game.Insert(3, R::MeshMaterial3d{Held(R::UnlitMaterial({}, R::TextureFilter::Linear, R::BlendMode::Opaque)), {}});
    game.Insert(3, both);
    R::ParticleEmitter added = Burst(3);
    added.color = added.colorEnd = {70, 80, 90, 255};
    game.Insert(3, added);
    game.Insert(3, R::EffectMaterial3d{Held(R::UnlitMaterial({}, R::TextureFilter::Linear, R::BlendMode::Add)), {}});
    Place(game, 3, {});
    // Entity 4 has a MeshMaterial3d and no EffectMaterial3d: its effects take the built-in unlit one.
    const R::Trail meshOnly = QuarterTrail({40, 50, 60, 255});
    game.Insert(4, meshOnly);
    R::ParticleEmitter plain = Burst(2);
    plain.color = plain.colorEnd = {100, 110, 120, 255};
    game.Insert(4, plain);
    game.Insert(4, R::MeshMaterial3d{Held(R::UnlitMaterial({}, R::TextureFilter::Linear, R::BlendMode::Add)), {}});
    Place(game, 4, {0.0F, 2.0F, 0.0F});
    Frames(*p);
    Place(game, 3, {0.5F, 0.0F, 0.0F});
    Place(game, 4, {0.5F, 2.0F, 0.0F});
    Frames(*p);
    REQUIRE(seen.back().size() == 1);
    const R::Pass3D& pass = seen.back()[0];
    std::vector<R::Draw3D> meshDraws;
    for (const R::Draw3D& draw : pass.draws) {
        if (draw.mesh != R::MeshId{}) meshDraws.push_back(draw);
    }
    REQUIRE(meshDraws.size() == 1);
    CHECK_MESSAGE(meshDraws[0].blend == R::BlendMode::Opaque, "[er-mesh-keeps-mesh-material] the mesh is drawn in its MeshMaterial3d");
    const std::vector<R::Draw3D> ownTrail = TrailDraws(0, both.color);
    REQUIRE(ownTrail.size() == 1);
    CHECK_MESSAGE(ownTrail[0].blend == R::BlendMode::Add, "[er-effect-material-own] the trail is drawn in its entity's EffectMaterial3d");
    const std::vector<R::Draw3D> plainTrail = TrailDraws(0, meshOnly.color);
    REQUIRE(plainTrail.size() == 1);
    CHECK_MESSAGE(plainTrail[0].blend == R::BlendMode::Alpha, "[er-mesh-material-not-effects] a MeshMaterial3d is not an effect's material");
    // Each emitter's draw by its particles' colour (a trail's band has six indices too).
    const auto emitterDraw = [&](const R::Color8 color) {
        std::vector<R::Draw3D> out = ParticleDraws(0);
        std::erase_if(out, [&](const R::Draw3D& d) { return pass.instances[d.instanceOffset].color != color; });
        REQUIRE(out.size() == 1);
        return out[0];
    };
    CHECK_MESSAGE(emitterDraw(added.color).blend == R::BlendMode::Add, "[er-effect-material-own] the emitter is drawn in its entity's EffectMaterial3d");
    CHECK_MESSAGE(emitterDraw(plain.color).blend == R::BlendMode::Alpha, "[er-mesh-material-not-effects] a MeshMaterial3d is not an emitter's material");
}
