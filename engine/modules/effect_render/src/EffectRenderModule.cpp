#include "engine/effect_render/EffectRenderModule.hpp"

#include <algorithm>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "engine/base/Result.hpp"
#include "engine/kernel/Params.hpp"
#include "engine/kernel/Registry.hpp"
#include "engine/kernel/World.hpp"
#include "engine/math/geometry/Frustum.hpp"
#include "engine/mesh_render/MeshRenderModule.hpp"
#include "engine/orchestration/ExtractSourceSwaps.hpp"
#include "engine/render/Drawables.hpp"
#include "engine/render/Pipeline2d.hpp"
#include "engine/render/Pipeline3d.hpp"
#include "engine/render/RenderShaders.hpp"
#include "engine/render/RenderTextures.hpp"
#include "engine/render/ShaderAbi.hpp"
#include "engine/render_world/RenderWorldModule.hpp"
#include "engine/transform/Transform.hpp"
#include "engine/world_asset/AssetView.hpp"
#include "engine/world_time/TimeTypes.hpp"

namespace GYO::Engine::EffectRender {

namespace {

// The module's Systems, as order targets (only its own Systems order against them).
struct SimulateParticlesSystem final {
    static constexpr std::string_view kName = "SimulateParticles";
};
struct QueueEffectsSystem final {
    static constexpr std::string_view kName = "QueueEffects";
};

using SystemResult = Base::Result<void, Kernel::KernelError>;

const EffectRenderOptions& OptionsOf(const EffectRenderOptions* given) {
    static const EffectRenderOptions defaults{};
    return given != nullptr ? *given : defaults;
}

// Where QueueEffects tells the program how many particles live (the Product's EffectRenderStatus; null: none).
struct EffectRenderStatusLink final {
    // Not in the World summary: a pointer to the program's buffer.
    static constexpr bool kInSummary = false;

    EffectRenderStatus* status = nullptr;
};

// An emitter's material: its entity's MeshMaterial3d (a material file's asset not loaded yet: nullopt, not drawn this
// frame), else the built-in unlit one, white, straight alpha (as a Sprite's).
std::optional<Render::Material3d> EmitterMaterial(const Render::MeshMaterial3d* given, const WorldAsset::AssetView* view, bool& fromContent) {
    fromContent = false;
    if (given != nullptr && !given->file.Id().Empty()) {
        const Render::Material3d* loaded = view != nullptr ? view->Get(given->file) : nullptr;
        if (loaded == nullptr) return std::nullopt;
        fromContent = true;
        return *loaded;
    }
    if (given != nullptr && given->material != nullptr) return *given->material;
    return Render::UnlitMaterial({}, Render::TextureFilter::Linear, Render::BlendMode::Alpha);
}

// The Engine's particle vertex stage for a facing (ShaderAbi.hpp), by its name.
std::string_view FacingVertexShader(const Render::ParticleFacing facing) {
    namespace Abi = Render::ShaderAbi;
    return Abi::ShaderName(facing == Render::ParticleFacing::Velocity ? Abi::kParticleVelocityVertexSource : Abi::kParticleBillboardVertexSource);
}

SystemResult ExtractEffects(Kernel::Extract<Kernel::Read<Render::ParticleEmitter>> emitters,
                            Kernel::Extract<Kernel::Read<Render::MeshMaterial3d>> meshMaterials,
                            Kernel::Extract<Kernel::Read<Transform::GlobalTransform>> globals,
                            Kernel::Extract<Kernel::Read<Render::RenderLayers>> layers, Kernel::ExtractRes<WorldAsset::AssetView> assets,
                            Kernel::ExtractRes<WorldTime::VirtualTime> time, Kernel::ResMut<ExtractedEmitters> out,
                            Kernel::ResMut<Render::RenderImages> images, Kernel::ResMut<Render::RenderTextures> textures,
                            Kernel::ResMut<Render::RenderShaders> shaders, Kernel::Res<EffectRenderStatusLink> link) {
    const WorldAsset::AssetView* view = assets.Present() ? &*assets : nullptr;
    ExtractedEmitters extracted;
    extracted.delta = time.Present() ? static_cast<float>(static_cast<double>(time->delta) * 1e-9) : 0.0F;
    Render::MaterialReport report;
    emitters.ForEach([&](const Kernel::EntityId id, const Render::ParticleEmitter& emitter) {
        const Transform::GlobalTransform* g = globals.Get(id);
        if (g == nullptr) return;
        ExtractedEmitter e;
        // Whether it can be drawn this frame does not decide whether it lives: a material not loaded yet or refused
        // leaves its particles going, undrawn.
        bool fromContent = false;
        const std::optional<Render::Material3d> material = EmitterMaterial(meshMaterials.Get(id), view, fromContent);
        if (material) {
            e.material = Render::ExtractMaterial(*material, view, images.Get(), textures.Get(), shaders.Get(), report);
            e.blend = material->blend;
            e.depthTest = material->depthTest;
            e.depthWrite = material->depthWrite.value_or(material->blend == Render::BlendMode::Opaque);
            e.cull = material->cull;
        }
        if (e.material) {
            e.material->fromContent = e.material->fromContent || fromContent;
            // The author's vertex stage stays (their own billboard, or particles that face no camera); none: the Engine's.
            const bool hasVertex = std::any_of(e.material->shaders.begin(), e.material->shaders.end(),
                                               [](const Render::ExtractedShaderVariant& v) { return v.key.stage == Render::ShaderStage::Vertex; });
            if (!hasVertex) Render::SetShader(*e.material, Render::VertexKey(), shaders.Get().Named(FacingVertexShader(emitter.facing)));
        }
        e.entity = id;
        e.emitter = emitter;
        e.world = g->matrix;
        const Render::RenderLayers* l = layers.Get(id);
        e.layers = l != nullptr ? l->mask : Render::RenderLayers{}.mask;
        extracted.emitters.push_back(std::move(e));
    });
    out.Get() = std::move(extracted);
    if (link->status != nullptr) link->status->SetMaterials(std::move(report));
    return {};
}

SystemResult SimulateParticles(Kernel::Res<ExtractedEmitters> emitters, Kernel::Res<Orchestration::ExtractSourceSwaps> swaps,
                               Kernel::ResMut<ParticleStore> store) {
    ParticleStore& particles = store.Get();
    // A new source may reuse the old one's entity ids: what was kept for those is not theirs.
    const std::uint64_t count = swaps.Present() ? swaps->count : 0;
    if (particles.swaps != count) {
        particles.byEntity.clear();
        particles.swaps = count;
    }
    // Entities not extracted this frame (despawned, the emitter taken off, no GlobalTransform) lose their particles.
    std::erase_if(particles.byEntity,
                  [&](const auto& kept) { return !std::ranges::binary_search(emitters->emitters, kept.first, {}, &ExtractedEmitter::entity); });
    for (const ExtractedEmitter& e : emitters->emitters) {
        Render::AdvanceParticles(particles.byEntity[e.entity], e.emitter, e.world, Render::ParticleSeed(e.emitter, e.entity), emitters->delta);
    }
    return {};
}

bool SphereInFrustum(const Math::Frustum& frustum, const Math::Vec3 centre, const float radius) {
    return std::all_of(frustum.planes.begin(), frustum.planes.end(),
                       [&](const Math::Plane& plane) { return Math::SignedDistance(plane, centre) >= -radius; });
}

SystemResult QueueEffects(Kernel::Res<Render::ExtractedCameras> cameras, Kernel::Res<ExtractedEmitters> emitters,
                          Kernel::Res<ParticleStore> store, Kernel::ResMut<Render::Queued3dDraws> queued,
                          Kernel::Res<EffectRenderStatusLink> link) {
    Render::Queued3dDraws& slots = queued.Get();
    if (slots.byCamera.size() < cameras->cameras.size()) slots.byCamera.resize(cameras->cameras.size());
    const std::vector<Render::Vertex3D> quad = Render::ParticleQuadVertices();
    const std::vector<std::uint32_t> quadIndices = Render::ParticleQuadIndices();
    // The cameras that draw a 3D pass (as Queue3d's), each one's frustum once.
    std::vector<std::optional<Math::Frustum>> frustums(cameras->cameras.size());
    for (std::size_t i = 0; i < cameras->cameras.size(); ++i) {
        const Render::ExtractedCamera& camera = cameras->cameras[i];
        if (camera.is3d && camera.computed.valid && camera.view.valid) frustums[i] = Math::MakeFrustum(camera.view.clipFromWorld);
    }
    std::uint64_t alive = 0;
    for (const ExtractedEmitter& e : emitters->emitters) {
        const auto found = store->byEntity.find(e.entity);
        if (found == store->byEntity.end()) continue;
        // The instances are the same for every camera (each pass's vertex stage turns them to its camera).
        const Render::EmitterInstances instances = Render::ParticleInstances(found->second, e.emitter);
        alive += instances.instances.size();
        if (instances.instances.empty() || !e.material) continue;
        for (std::size_t i = 0; i < cameras->cameras.size(); ++i) {
            const Render::ExtractedCamera& camera = cameras->cameras[i];
            if (!frustums[i] || (e.layers & camera.layers) == 0) continue;
            if (!SphereInFrustum(*frustums[i], instances.centre, instances.radius)) continue;
            Render::Queued3dDraw draw;
            draw.entity = e.entity;
            draw.origin = instances.centre;
            draw.material = *e.material;
            draw.blend = e.blend;
            draw.depthTest = e.depthTest;
            draw.depthWrite = e.depthWrite;
            draw.cull = e.cull;
            draw.vertices = quad;
            draw.indices = quadIndices;
            draw.instances = instances.instances;
            // Straight alpha is drawn far to near, from each camera; adding light is the same in any order.
            if (e.blend == Render::BlendMode::Alpha) Render::SortFarToNear(draw.instances, camera.view.viewFromWorld);
            slots.byCamera[i].push_back(std::move(draw));
        }
    }
    if (link->status != nullptr) link->status->SetParticlesAlive(alive);
    return {};
}

template <class T>
void PutIfAbsent(Kernel::World& world) {
    if (world.Resource<T>() == nullptr) world.SetResource(T{});
}

} // namespace

void EffectRenderModule::Configure(Orchestration::ProductSetup& setup) { setup.Buffer().Create<EffectRenderStatus>(); }

void EffectRenderModule::Build(Orchestration::WorldSetup& setup) {
    const EffectRenderOptions& options = OptionsOf(setup.Options<EffectRenderOptions>());
    Kernel::Registrar& r = setup.Registrar();
    r.Resource<ExtractedEmitters>({.name = "ExtractedEmitters"});
    r.Resource<ParticleStore>({.name = "ParticleStore"});
    r.Resource<EffectRenderStatusLink>({.name = "EffectRenderStatusLink"});
    EffectRenderStatus* status = setup.ProductBuffer().Find<EffectRenderStatus>();

    Kernel::SystemOptions extract;
    extract.name = "ExtractEffects";
    Kernel::Mount extractMount;
    extractMount.schedule = std::string(RenderWorld::kExtractSchedule);
    extractMount.stage = std::string(RenderWorld::kExtractSchedule);
    extract.mounts.push_back(std::move(extractMount));
    r.AddSystem<&ExtractEffects>(std::move(extract));

    Kernel::SystemOptions simulate;
    simulate.name = std::string(SimulateParticlesSystem::kName);
    Kernel::Mount simulateMount;
    simulateMount.schedule = options.schedule;
    simulateMount.stage = options.stage;
    simulateMount.before.push_back(QueueEffectsSystem{});
    simulate.mounts.push_back(std::move(simulateMount));
    r.AddSystem<&SimulateParticles>(std::move(simulate));

    Kernel::SystemOptions queue;
    queue.name = std::string(QueueEffectsSystem::kName);
    Kernel::Mount queueMount;
    queueMount.schedule = options.schedule;
    queueMount.stage = options.stage;
    queueMount.before.push_back(MeshRender::Queue3dPassesSystem{});
    queue.mounts.push_back(std::move(queueMount));
    r.AddSystem<&QueueEffects>(std::move(queue));

    setup.Prepare([status](Kernel::World& world) -> Base::Result<void, Orchestration::OrchestrationError> {
        PutIfAbsent<ExtractedEmitters>(world);
        PutIfAbsent<ParticleStore>(world);
        world.SetResource(EffectRenderStatusLink{status});
        return {};
    });
}

} // namespace GYO::Engine::EffectRender
