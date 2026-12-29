#include "engine/effect_render/EffectRenderModule.hpp"

#include <algorithm>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "engine/base/Result.hpp"
#include "engine/camera_render/CameraRenderModule.hpp"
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
#include "engine/render/RenderTargets.hpp"
#include "engine/render/RenderTextures.hpp"
#include "engine/render/ShaderAbi.hpp"
#include "engine/render_world/RenderWorldModule.hpp"
#include "engine/transform/Transform.hpp"
#include "engine/world_asset/AssetView.hpp"
#include "engine/world_time/TimeTypes.hpp"

namespace GYO::Engine::EffectRender {

namespace {

// The module's Systems, as order targets (only its own Systems order against them).
struct ExtractEffectsSystem final {
    static constexpr std::string_view kName = "ExtractEffects";
};
struct SimulateParticlesSystem final {
    static constexpr std::string_view kName = "SimulateParticles";
};
struct SimulateTrailsSystem final {
    static constexpr std::string_view kName = "SimulateTrails";
};
struct QueueEffectsSystem final {
    static constexpr std::string_view kName = "QueueEffects";
};

using SystemResult = Base::Result<void, Kernel::KernelError>;

const EffectRenderOptions& OptionsOf(const EffectRenderOptions* given) {
    static const EffectRenderOptions defaults{};
    return given != nullptr ? *given : defaults;
}

// Where effect_render tells the program what its effects are doing (the Product's EffectRenderStatus; null: none).
struct EffectRenderStatusLink final {
    // Not in the World summary: a pointer to the program's buffer.
    static constexpr bool kInSummary = false;

    EffectRenderStatus* status = nullptr;
};

// An effect's material: its entity's EffectMaterial3d (a material file's asset not loaded yet: nullopt, not drawn this
// frame), else the built-in unlit one, white, straight alpha (as a Sprite's).
std::optional<Render::Material3d> SourceMaterial(const Render::EffectMaterial3d* given, const WorldAsset::AssetView* view, bool& fromContent) {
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

// The textures and shaders an extracted material names, and what the materials got wrong.
struct MaterialTables final {
    Render::RenderImages& images;
    Render::RenderTextures& textures;
    const Render::TargetTextures& targets;
    Render::RenderShaders& shaders;
    Render::MaterialReport& report;
};

// An effect's material as this frame draws it; one without a vertex stage of its own takes vertexShader (the Engine's
// for the effect).
ExtractedEffectMaterial ExtractEffectMaterial(const Render::EffectMaterial3d* given, const WorldAsset::AssetView* view,
                                              const std::string_view vertexShader, const MaterialTables& tables) {
    ExtractedEffectMaterial out;
    bool fromContent = false;
    const std::optional<Render::Material3d> material = SourceMaterial(given, view, fromContent);
    if (!material) return out;
    out.extracted = Render::ExtractMaterial(*material, view, tables.images, tables.textures, tables.targets, tables.shaders, tables.report);
    out.blend = material->blend;
    out.depthTest = material->depthTest;
    out.depthWrite = material->depthWrite.value_or(material->blend == Render::BlendMode::Opaque);
    out.cull = material->cull;
    if (!out.extracted) return out;
    out.extracted->fromContent = out.extracted->fromContent || fromContent;
    // The author's vertex stage stays (their own billboard, particles that face no camera, their own band); none: the
    // Engine's.
    const bool hasVertex = std::any_of(out.extracted->shaders.begin(), out.extracted->shaders.end(),
                                       [](const Render::ExtractedShaderVariant& v) { return v.key.stage == Render::ShaderStage::Vertex; });
    if (!hasVertex) Render::SetShader(*out.extracted, Render::VertexKey(), tables.shaders.Named(vertexShader));
    return out;
}

std::uint32_t LayersOf(const Render::RenderLayers* given) { return given != nullptr ? given->mask : Render::RenderLayers{}.mask; }

SystemResult ExtractEffects(Kernel::Extract<Kernel::Read<Render::ParticleEmitter>> emitters, Kernel::Extract<Kernel::Read<Render::Trail>> trails,
                            Kernel::Extract<Kernel::Read<Render::EffectMaterial3d>> materials,
                            Kernel::Extract<Kernel::Read<Transform::GlobalTransform>> globals,
                            Kernel::Extract<Kernel::Read<Render::RenderLayers>> layers, Kernel::ExtractRes<WorldAsset::AssetView> assets,
                            Kernel::ExtractRes<WorldTime::VirtualTime> time, Kernel::ResMut<ExtractedEffects> out,
                            Kernel::ResMut<Render::RenderImages> images, Kernel::ResMut<Render::RenderTextures> textures,
                            Kernel::ResMut<Render::RenderShaders> shaders, Kernel::Res<Render::TargetTextures> targets,
                            Kernel::Res<EffectRenderStatusLink> link) {
    const WorldAsset::AssetView* view = assets.Present() ? &*assets : nullptr;
    ExtractedEffects extracted;
    extracted.delta = time.Present() ? static_cast<float>(static_cast<double>(time->delta) * 1e-9) : 0.0F;
    Render::MaterialReport report;
    const MaterialTables tables{images.Get(), textures.Get(), *targets, shaders.Get(), report};
    // Whether an effect can be drawn this frame does not decide whether it lives: a material not loaded yet or refused
    // leaves it going, undrawn.
    emitters.ForEach([&](const Kernel::EntityId id, const Render::ParticleEmitter& emitter) {
        const Transform::GlobalTransform* g = globals.Get(id);
        if (g == nullptr) return;
        ExtractedEmitter e;
        e.entity = id;
        e.emitter = emitter;
        e.world = g->matrix;
        e.layers = LayersOf(layers.Get(id));
        e.material = ExtractEffectMaterial(materials.Get(id), view, FacingVertexShader(emitter.facing), tables);
        extracted.emitters.push_back(std::move(e));
    });
    trails.ForEach([&](const Kernel::EntityId id, const Render::Trail& trail) {
        const Transform::GlobalTransform* g = globals.Get(id);
        if (g == nullptr) return;
        ExtractedTrail t;
        t.entity = id;
        t.trail = trail;
        t.position = Math::TransformPoint(g->matrix, Math::Vec3{});
        t.layers = LayersOf(layers.Get(id));
        t.material = ExtractEffectMaterial(materials.Get(id), view, Render::ShaderAbi::ShaderName(Render::ShaderAbi::kTrailVertexSource), tables);
        extracted.trails.push_back(std::move(t));
    });
    out.Get() = std::move(extracted);
    if (link->status != nullptr) link->status->SetMaterials(std::move(report));
    return {};
}

// A store keeps the entities extracted this frame alone (despawned, the effect taken off, no GlobalTransform: dropped),
// and none of a replaced source (a new source may reuse the old one's entity ids: what was kept for those is not theirs).
template <class Store, class Extracted>
void KeepExtracted(Store& store, const std::vector<Extracted>& extracted, const Kernel::Res<Orchestration::ExtractSourceSwaps>& swaps) {
    const std::uint64_t count = swaps.Present() ? swaps->count : 0;
    if (store.swaps != count) {
        store.byEntity.clear();
        store.swaps = count;
    }
    std::erase_if(store.byEntity, [&](const auto& kept) { return !std::ranges::binary_search(extracted, kept.first, {}, &Extracted::entity); });
}

SystemResult SimulateParticles(Kernel::Res<ExtractedEffects> effects, Kernel::Res<Orchestration::ExtractSourceSwaps> swaps,
                               Kernel::ResMut<ParticleStore> store) {
    ParticleStore& particles = store.Get();
    KeepExtracted(particles, effects->emitters, swaps);
    for (const ExtractedEmitter& e : effects->emitters) {
        Render::AdvanceParticles(particles.byEntity[e.entity], e.emitter, e.world, Render::ParticleSeed(e.emitter, e.entity), effects->delta);
    }
    return {};
}

SystemResult SimulateTrails(Kernel::Res<ExtractedEffects> effects, Kernel::Res<Orchestration::ExtractSourceSwaps> swaps,
                            Kernel::ResMut<TrailStore> store) {
    TrailStore& trails = store.Get();
    KeepExtracted(trails, effects->trails, swaps);
    for (const ExtractedTrail& t : effects->trails) Render::AdvanceTrail(trails.byEntity[t.entity], t.trail, t.position, effects->delta);
    return {};
}

bool SphereInFrustum(const Math::Frustum& frustum, const Math::Vec3 centre, const float radius) {
    return std::all_of(frustum.planes.begin(), frustum.planes.end(),
                       [&](const Math::Plane& plane) { return Math::SignedDistance(plane, centre) >= -radius; });
}

// A draw of an effect standing at origin, in its material.
Render::Queued3dDraw EffectDraw(const std::uint64_t entity, const Math::Vec3 origin, const ExtractedEffectMaterial& material) {
    Render::Queued3dDraw draw;
    draw.entity = entity;
    draw.origin = origin;
    draw.material = *material.extracted;
    draw.blend = material.blend;
    draw.depthTest = material.depthTest;
    draw.depthWrite = material.depthWrite;
    draw.cull = material.cull;
    return draw;
}

SystemResult QueueEffects(Kernel::Res<Render::ExtractedCameras> cameras, Kernel::Res<ExtractedEffects> effects, Kernel::Res<ParticleStore> particles,
                          Kernel::Res<TrailStore> trails, Kernel::ResMut<Render::Queued3dDraws> queued, Kernel::Res<EffectRenderStatusLink> link) {
    Render::Queued3dDraws& slots = queued.Get();
    if (slots.byCamera.size() < cameras->cameras.size()) slots.byCamera.resize(cameras->cameras.size());
    // The cameras that draw a 3D pass (as Queue3d's), each one's frustum once.
    std::vector<std::optional<Math::Frustum>> frustums(cameras->cameras.size());
    for (std::size_t i = 0; i < cameras->cameras.size(); ++i) {
        const Render::ExtractedCamera& camera = cameras->cameras[i];
        if (camera.is3d && camera.computed.valid && camera.view.valid) frustums[i] = Math::MakeFrustum(camera.view.clipFromWorld);
    }
    // Whether camera i draws an effect of these layers in this sphere.
    const auto sees = [&](const std::size_t i, const std::uint32_t layers, const Math::Vec3 centre, const float radius) {
        return frustums[i] && (layers & cameras->cameras[i].layers) != 0 && SphereInFrustum(*frustums[i], centre, radius);
    };

    const std::vector<Render::Vertex3D> quad = Render::ParticleQuadVertices();
    const std::vector<std::uint32_t> quadIndices = Render::ParticleQuadIndices();
    std::uint64_t alive = 0;
    for (const ExtractedEmitter& e : effects->emitters) {
        const auto found = particles->byEntity.find(e.entity);
        if (found == particles->byEntity.end()) continue;
        // The instances are the same for every camera (each pass's vertex stage turns them to its camera).
        const Render::EmitterInstances instances = Render::ParticleInstances(found->second, e.emitter);
        alive += instances.instances.size();
        if (instances.instances.empty() || !e.material.extracted) continue;
        for (std::size_t i = 0; i < cameras->cameras.size(); ++i) {
            if (!sees(i, e.layers, instances.centre, instances.radius)) continue;
            Render::Queued3dDraw draw = EffectDraw(e.entity, instances.centre, e.material);
            draw.vertices = quad;
            draw.indices = quadIndices;
            draw.instances = instances.instances;
            // Straight alpha is drawn far to near, from each camera; adding light is the same in any order.
            if (e.material.blend == Render::BlendMode::Alpha) Render::SortFarToNear(draw.instances, cameras->cameras[i].view.viewFromWorld);
            slots.byCamera[i].push_back(std::move(draw));
        }
    }

    std::uint64_t points = 0;
    for (const ExtractedTrail& t : effects->trails) {
        const auto found = trails->byEntity.find(t.entity);
        if (found == trails->byEntity.end()) continue;
        points += found->second.size();
        if (!t.material.extracted) continue;
        // The centre line's vertices are the same for every camera (each pass's vertex stage turns the band to its camera).
        const Render::TrailMesh mesh = Render::TrailVertices(Render::TrailLine(found->second, t.trail, t.position), t.trail);
        if (mesh.indices.empty()) continue;
        for (std::size_t i = 0; i < cameras->cameras.size(); ++i) {
            if (!sees(i, t.layers, mesh.centre, mesh.radius)) continue;
            Render::Queued3dDraw draw = EffectDraw(t.entity, mesh.centre, t.material);
            draw.vertices = mesh.vertices;
            draw.indices = mesh.indices;
            draw.instances = {Render::Instance3D{Math::Matrix4{}, t.trail.color, 0}};
            slots.byCamera[i].push_back(std::move(draw));
        }
    }
    if (link->status != nullptr) {
        link->status->SetParticlesAlive(alive);
        link->status->SetTrailPoints(points);
    }
    return {};
}

// A System of Label's name in schedule / stage, before the order target before and after the order target after if
// there is one.
template <auto System, class Label>
void AddSystemAt(Kernel::Registrar& r, const std::string_view schedule, const std::string_view stage, const std::optional<Kernel::OrderTarget> before,
                 const std::optional<Kernel::OrderTarget> after = std::nullopt) {
    Kernel::SystemOptions options;
    options.name = std::string(Label::kName);
    Kernel::Mount mount;
    mount.schedule = std::string(schedule);
    mount.stage = std::string(stage);
    if (before) mount.before.push_back(*before);
    if (after) mount.after.push_back(*after);
    options.mounts.push_back(std::move(mount));
    r.AddSystem<System>(std::move(options));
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
    r.Resource<ExtractedEffects>({.name = "ExtractedEffects"});
    r.Resource<ParticleStore>({.name = "ParticleStore"});
    r.Resource<TrailStore>({.name = "TrailStore"});
    r.Resource<EffectRenderStatusLink>({.name = "EffectRenderStatusLink"});
    EffectRenderStatus* status = setup.ProductBuffer().Find<EffectRenderStatus>();

    // Once the source's render targets have their textures (TargetTextures).
    AddSystemAt<&ExtractEffects, ExtractEffectsSystem>(r, RenderWorld::kExtractSchedule, RenderWorld::kExtractSchedule, std::nullopt,
                                                       CameraRender::ExtractCameraSettingsSystem{});
    AddSystemAt<&SimulateParticles, SimulateParticlesSystem>(r, options.schedule, options.stage, QueueEffectsSystem{});
    AddSystemAt<&SimulateTrails, SimulateTrailsSystem>(r, options.schedule, options.stage, QueueEffectsSystem{});
    AddSystemAt<&QueueEffects, QueueEffectsSystem>(r, options.schedule, options.stage, MeshRender::Queue3dPassesSystem{});

    setup.Prepare([status](Kernel::World& world) -> Base::Result<void, Orchestration::OrchestrationError> {
        PutIfAbsent<ExtractedEffects>(world);
        PutIfAbsent<ParticleStore>(world);
        PutIfAbsent<TrailStore>(world);
        world.SetResource(EffectRenderStatusLink{status});
        return {};
    });
}

} // namespace GYO::Engine::EffectRender
