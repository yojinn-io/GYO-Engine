#include "engine/mesh_render/MeshRenderModule.hpp"

#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "engine/base/Result.hpp"
#include "engine/kernel/Params.hpp"
#include "engine/kernel/Registry.hpp"
#include "engine/kernel/World.hpp"
#include "engine/camera_render/CameraRenderModule.hpp"
#include "engine/model/Animation.hpp"
#include "engine/render/Compose.hpp"
#include "engine/render/Drawables.hpp"
#include "engine/render/Environment.hpp"
#include "engine/render/Lights.hpp"
#include "engine/render/Pipeline2d.hpp"
#include "engine/render/Pipeline3d.hpp"
#include "engine/render/Prepass.hpp"
#include "engine/render/RenderMeshes.hpp"
#include "engine/render/RenderShaders.hpp"
#include "engine/render/RenderTargetCache.hpp"
#include "engine/render/RenderTargets.hpp"
#include "engine/render/RenderTextures.hpp"
#include "engine/render/Shadows.hpp"
#include "engine/render_world/RenderWorldModule.hpp"
#include "engine/transform/Transform.hpp"
#include "engine/world_asset/AssetView.hpp"

namespace GYO::Engine::MeshRender {

namespace {

using SystemResult = Base::Result<void, Kernel::KernelError>;

const MeshRenderOptions& OptionsOf(const MeshRenderOptions* given) {
    static const MeshRenderOptions defaults{};
    return given != nullptr ? *given : defaults;
}

// The model-space matrix of every node: posed (a SkinPose's or a PreviousSkinPose's nodes) when it fits the model, else
// the rest pose.
std::vector<Math::Matrix4> NodesOf(const Model::ModelData& model, const std::vector<Math::Matrix4>* posed) {
    if (posed != nullptr && posed->size() == model.nodes.size()) return *posed;
    std::vector<Model::LocalTransform> local(model.nodes.size());
    Model::RestPose(model.nodes, local);
    std::vector<Math::Matrix4> nodes(model.nodes.size());
    Model::ComputeModelSpace(model.nodes, local, nodes);
    return nodes;
}

// A handed model (Render::HandedModel): its other meshes without a skin are made too (this frame's bytes allowing), and
// once every one of them with geometry has its retained mesh, its vertices are taken (they are then only on the GPU).
void TakeWhenMade(const Render::ResolvedModel& resolved, const Model::ModelData& model, Render::RenderModelMeshes& modelMeshes,
                  Render::RenderMeshes& renderMeshes) {
    bool all = true;
    for (std::uint32_t i = 0; i < model.meshes.size(); ++i) {
        const Model::Mesh& mesh = model.meshes[i];
        if (mesh.skin != Model::kNoSkin || !Render::HasGeometry(mesh)) continue;
        Render::ModelMeshKey key = resolved.key;
        key.mesh = i;
        std::uint32_t indexCount = 0;
        all = modelMeshes.Use(key, mesh, resolved.holder, renderMeshes, indexCount, true).has_value() && all;
    }
    if (all) resolved.handed->TakeVertices();
}

// Where the extract tells the program how many meshes wait (the Product's MeshRenderStatus; null: none).
struct MeshRenderStatusLink final {
    static constexpr bool kInSummary = false;
    MeshRenderStatus* status = nullptr;
};

// ExtractMeshes3d's name, for the Systems ordered after it.
struct ExtractMeshes3dSystem final {
    static constexpr std::string_view kName = "ExtractMeshes3d";
};

// After camera_render's ExtractCameraSettings: each drawing 3D camera's Skybox and EnvironmentMapLight with their cubes
// made textures (C declaration 4.3 points 1 to 4; Environment.hpp); Queue3dPasses puts them in its Pass3D. A cube not
// loaded yet or refused: none this frame. Here, not in camera_render: the sky and the environment are the 3D pass's, and
// their pictures are assets (the source's AssetView, as ExtractMeshes3d's).
SystemResult ExtractCameraEnvironment(Kernel::Extract<Kernel::Read<Render::Skybox>> skyboxes,
                                      Kernel::Extract<Kernel::Read<Render::EnvironmentMapLight>> environments,
                                      Kernel::ExtractRes<WorldAsset::AssetView> assets, Kernel::ResMut<Render::ExtractedCameras> cameras,
                                      Kernel::ResMut<Render::RenderImages> images, Kernel::ResMut<Render::RenderTextures> textures) {
    const WorldAsset::AssetView* view = assets.Present() ? &*assets : nullptr;
    for (Render::ExtractedCamera& camera : cameras.Get().cameras) {
        if (!camera.is3d) continue;
        if (const Render::Skybox* sky = skyboxes.Get(camera.entity)) camera.skybox = Render::SkyboxOf(*sky, view, images.Get(), textures.Get());
        if (const Render::EnvironmentMapLight* light = environments.Get(camera.entity)) {
            camera.environment = Render::EnvironmentOf(*light, view, images.Get(), textures.Get());
        }
    }
    return {};
}

// What a mesh's material is extracted with (Render::ExtractMaterial), as one parameter (a named struct; target/kernel
// DI-KS 1).
struct MaterialTables final {
    using ParamFields = Kernel::TypeList<Kernel::ResMut<Render::RenderImages>, Kernel::ResMut<Render::RenderTextures>,
                                         Kernel::Res<Render::TargetTextures>, Kernel::ResMut<Render::RenderShaders>>;
    Kernel::ResMut<Render::RenderImages> images;
    Kernel::ResMut<Render::RenderTextures> textures;
    Kernel::Res<Render::TargetTextures> targets;
    Kernel::ResMut<Render::RenderShaders> shaders;
};

SystemResult ExtractMeshes3d(Kernel::Extract<Kernel::Read<Render::Mesh3d>> meshes,
                             Kernel::Extract<Kernel::Read<Render::MeshMaterial3d>> meshMaterials,
                             Kernel::Extract<Kernel::Read<Transform::GlobalTransform>> globals,
                             Kernel::Extract<Kernel::Read<Render::SkinPose>> poses,
                             Kernel::Extract<Kernel::Read<Render::RenderLayers>> layers,
                             Kernel::Extract<Kernel::Read<Render::NotShadowCaster>> notCasters,
                             Kernel::Extract<Kernel::Read<Render::NotShadowReceiver>> notReceivers,
                             Kernel::Extract<Kernel::Read<Render::Aabb>> bounds,
                             Kernel::ExtractRes<WorldAsset::AssetView> assets, Kernel::ResMut<Render::Extracted3dItems> out,
                             Kernel::ResMut<Render::RenderModelMeshes> modelMeshes, Kernel::ResMut<Render::RenderMeshes> renderMeshes,
                             MaterialTables tables, Kernel::Res<MeshRenderStatusLink> link) {
    const WorldAsset::AssetView* view = assets.Present() ? &*assets : nullptr;
    std::vector<Render::Extracted3dItem> items;
    std::vector<Render::ExtractedMaterial> materials;
    Render::MaterialReport report;
    meshes.ForEach([&](const Kernel::EntityId id, const Render::Mesh3d& m) {
        const Transform::GlobalTransform* g = globals.Get(id);
        if (g == nullptr) return;
        // The model: an asset loaded in the source's view, or one the author holds (ModelRef).
        Render::ResolvedModel resolved = Render::ResolveModel(m.model, view);
        const Model::ModelData* model = resolved.data;
        if (model == nullptr || m.mesh >= model->meshes.size()) return;
        Render::ModelMeshKey key = resolved.key;
        key.mesh = m.mesh;
        const Model::Mesh& mesh = model->meshes[m.mesh];
        // The entity's material, or the Mesh3d's own unlit one; it, its shader or a texture not ready yet: not drawn
        // this frame.
        bool fromContent = false;
        const std::optional<Render::Material3d> found = Render::MaterialOf(m, meshMaterials.Get(id), view, fromContent);
        if (!found) return;
        const Render::Material3d& material = *found;
        std::optional<Render::ExtractedMaterial> extracted =
            Render::ExtractMaterial(material, view, tables.images.Get(), tables.textures.Get(), *tables.targets, tables.shaders.Get(), report);
        if (!extracted) return;
        extracted->fromContent = extracted->fromContent || fromContent;
        Render::Extracted3dItem item;
        item.entity = id;
        const Render::RenderLayers* l = layers.Get(id);
        item.layers = l != nullptr ? l->mask : Render::RenderLayers{}.mask;
        item.material = Render::AddMaterial(materials, std::move(*extracted));
        item.color = m.color;
        item.blend = material.blend;
        item.depthTest = material.depthTest;
        item.depthWrite = material.depthWrite.value_or(material.blend == Render::BlendMode::Opaque);
        item.cull = material.cull;
        item.castsShadows = notCasters.Get(id) == nullptr;
        item.receivesShadows = notReceivers.Get(id) == nullptr;
        if (const Render::Aabb* box = bounds.Get(id)) item.worldBounds = Math::TransformBox(g->matrix, box->local);
        const Render::SkinPose* pose = poses.Get(id);
        const std::vector<Math::Matrix4> nodes = NodesOf(*model, pose != nullptr ? &pose->nodes : nullptr);
        item.world = Render::PlaceMesh(g->matrix, mesh, nodes);
        if (mesh.skin != Model::kNoSkin && mesh.skin < model->skins.size()) {
            item.vertices = Render::SkinVertices(*model, mesh, nodes);
            item.indices = mesh.indices;
            item.indices.resize(item.indices.size() - item.indices.size() % 3);
            if (item.vertices.empty() || item.indices.empty()) return;
        } else {
            const std::optional<Render::MeshId> retained =
                modelMeshes.Get().Use(key, mesh, resolved.holder, renderMeshes.Get(), item.indexCount, resolved.handed != nullptr);
            if (!retained) return;
            item.mesh = *retained;
            if (resolved.handed != nullptr && !resolved.handed->Taken()) TakeWhenMade(resolved, *model, modelMeshes.Get(), renderMeshes.Get());
        }
        items.push_back(std::move(item));
    });
    out.Get().items = std::move(items);
    out.Get().materials = std::move(materials);
    // Every Mesh3d of the frame has been met: held models none of them drew let their meshes go.
    modelMeshes.Get().EndFrame(renderMeshes.Get());
    if (link->status != nullptr) {
        link->status->SetMeshesWaiting(modelMeshes.Read().Waiting());
        link->status->SetMaterials(std::move(report));
    }
    return {};
}

// Where this frame's mesh items were the frame before, for a camera's motion prepass (render-pipeline D declaration
// 3.3 point 5, G declaration 2.3 point 2; Extracted3dItem::previousWorld, previousVertices), only while the source has a
// camera with TemporalAntiAliasing, MotionBlur or MotionVectorPrepass (world_render keeps the Previous* components in
// step then alone): an item's world by its
// entity's PreviousGlobalTransform, its nodes by its PreviousSkinPose (else its SkinPose's), and a skinned item's
// vertices by that pose. A System of its own after the meshes, as Bevy reads PreviousGlobalTransform beside them
// (bevy_pbr/src/render/mesh.rs:1816-1827, extract_meshes_for_cpu_building).
SystemResult ExtractPreviousMeshes3d(Kernel::Extract<Kernel::Read<Render::TemporalAntiAliasing>> taas,
                                     Kernel::Extract<Kernel::Read<Render::MotionBlur>> blurs,
                                     Kernel::Extract<Kernel::Read<Render::MotionVectorPrepass>> motionPrepasses,
                                     Kernel::Extract<Kernel::Read<Render::Mesh3d>> meshes,
                                     Kernel::Extract<Kernel::Read<Render::SkinPose>> poses,
                                     Kernel::Extract<Kernel::Read<Render::PreviousGlobalTransform>> previousGlobals,
                                     Kernel::Extract<Kernel::Read<Render::PreviousSkinPose>> previousPoses,
                                     Kernel::ExtractRes<WorldAsset::AssetView> assets, Kernel::ResMut<Render::Extracted3dItems> out) {
    if (taas.Count() == 0 && blurs.Count() == 0 && motionPrepasses.Count() == 0) return {};
    const WorldAsset::AssetView* view = assets.Present() ? &*assets : nullptr;
    for (Render::Extracted3dItem& item : out.Get().items) {
        const Kernel::EntityId id{item.entity};
        const Render::PreviousGlobalTransform* previous = previousGlobals.Get(id);
        const Render::PreviousSkinPose* previousPose = previousPoses.Get(id);
        const Render::Mesh3d* m = meshes.Get(id);
        if ((previous == nullptr && previousPose == nullptr) || m == nullptr) continue;
        const Model::ModelData* model = Render::ResolveModel(m->model, view).data;
        if (model == nullptr || m->mesh >= model->meshes.size()) continue;
        const Model::Mesh& mesh = model->meshes[m->mesh];
        const Render::SkinPose* pose = poses.Get(id);
        const std::vector<Math::Matrix4> previousNodes =
            NodesOf(*model, previousPose != nullptr ? &previousPose->nodes : (pose != nullptr ? &pose->nodes : nullptr));
        if (previous != nullptr) item.previousWorld = Render::PlaceMesh(previous->matrix, mesh, previousNodes);
        if (previousPose != nullptr && item.mesh == Render::MeshId{}) item.previousVertices = Render::SkinVertices(*model, mesh, previousNodes);
    }
    return {};
}

// The source World's lights (render-pipeline declaration 19.3 point 3; Lights.hpp): every directional, point and spot
// light with a GlobalTransform, the GlobalAmbientLight and the cameras' own AmbientLight, as this frame's
// ExtractedLights.

// This frame's visibility ranges that crossfade, put on the mesh items (F declaration 2.3 point 2): each item of an
// entity whose VisibilityRange is not abrupt crossfades and names the range's value in the table, each value once
// (AddVisibilityRange). Whether the entity is seen at all is CheckVisibility's (VS-1): no distance here. Bevy's
// extract_visibility_ranges, a System of its own (bevy_render/src/view/visibility/range.rs:203-218), after the meshes.
SystemResult ExtractVisibilityRanges3d(Kernel::Extract<Kernel::Read<Render::VisibilityRange>> visibilityRanges,
                                       Kernel::ResMut<Render::Extracted3dItems> out) {
    Render::Extracted3dItems& extracted = out.Get();
    extracted.visibilityRanges.clear();
    for (Render::Extracted3dItem& item : extracted.items) {
        const Render::VisibilityRange* range = visibilityRanges.Get(Kernel::EntityId{item.entity});
        if (range == nullptr || Render::IsAbrupt(*range)) continue;
        item.crossfade = true;
        item.visibilityRange = Render::AddVisibilityRange(extracted.visibilityRanges, *range);
    }
    return {};
}

SystemResult ExtractLights(Kernel::Extract<Kernel::Read<Render::DirectionalLight>> directional,
                           Kernel::Extract<Kernel::Read<Render::PointLight>> points, Kernel::Extract<Kernel::Read<Render::SpotLight>> spots,
                           Kernel::Extract<Kernel::Read<Render::AmbientLight>> ambients,
                           Kernel::Extract<Kernel::Read<Transform::GlobalTransform>> globals,
                           Kernel::Extract<Kernel::Read<Render::RenderLayers>> layers, Kernel::ExtractRes<Render::GlobalAmbientLight> global,
                           Kernel::Extract<Kernel::Read<Render::CascadeShadowConfig>> cascadeConfigs,
                           Kernel::Extract<Kernel::Read<Render::ShadowFilteringMethod>> filtering,
                           Kernel::ExtractRes<Render::DirectionalLightShadowMap> shadowMap,
                           Kernel::ExtractRes<Render::PointLightShadowMap> pointShadowMap, Kernel::ResMut<Render::ExtractedLights> out) {
    Render::ExtractedLights lights;
    const auto layersOf = [&](const Kernel::EntityId id) {
        const Render::RenderLayers* l = layers.Get(id);
        return l != nullptr ? l->mask : Render::RenderLayers{}.mask;
    };
    const auto add = [&](const Kernel::EntityId id, const auto& light) {
        if (const Transform::GlobalTransform* g = globals.Get(id)) lights.lights.push_back(Render::ExtractLight(id, g->matrix, light, layersOf(id)));
    };
    directional.ForEach([&](const Kernel::EntityId id, const Render::DirectionalLight& light) {
        if (const Transform::GlobalTransform* g = globals.Get(id)) {
            lights.lights.push_back(Render::ExtractLight(id, g->matrix, light, layersOf(id), cascadeConfigs.Get(id)));
        }
    });
    points.ForEach([&](const Kernel::EntityId id, const Render::PointLight& light) { add(id, light); });
    spots.ForEach([&](const Kernel::EntityId id, const Render::SpotLight& light) { add(id, light); });
    const Render::GlobalAmbientLight ambient = global.Present() ? *global : Render::GlobalAmbientLight{};
    lights.globalAmbient = Render::AmbientOf(ambient.color, ambient.brightness);
    ambients.ForEach([&](const Kernel::EntityId id, const Render::AmbientLight& light) {
        lights.cameras.push_back(Render::CameraAmbient{id, Render::AmbientOf(light.color, light.brightness)});
    });
    lights.shadowMapSize = Render::ShadowMapSizeOf(shadowMap.Present() ? shadowMap->size : Render::DirectionalLightShadowMap{}.size);
    lights.pointShadowMapSize = Render::ShadowMapSizeOf(pointShadowMap.Present() ? pointShadowMap->size : Render::PointLightShadowMap{}.size);
    filtering.ForEach([&](const Kernel::EntityId id, const Render::ShadowFilteringMethod& method) {
        lights.filtering.push_back(Render::CameraShadowFiltering{id, method.method});
    });
    out.Get() = std::move(lights);
    return {};
}

// The lights' shadows (C declaration 2.3 points 4 and 5, 3.3 points 2 to 5; Shadows.hpp): each 3D camera's plan of its
// directional lights and the frame's plan of its point and spot lights, the shadow array and the point shadows the
// frame needs (taken from render_world's RenderTargetCache), one depth-only pass per cascade in the camera's Prepass,
// and one per point light's face and spot light before the cameras (the cameras share them).
SystemResult QueueShadowPasses(Kernel::Res<Render::ExtractedCameras> cameras, Kernel::Res<Render::Extracted3dItems> items,
                               Kernel::Res<Render::ExtractedLights> lights, Kernel::ResMut<Render::ShadowMaps> maps,
                               Kernel::ResMut<Render::RenderTargetCache> cache, Kernel::ResMut<Render::RenderTextures> textures,
                               Kernel::ResMut<Render::CameraPasses> passes) {
    Render::ShadowMaps& shadow = maps.Get();
    Render::CameraPasses& slots = passes.Get();
    shadow.cameras.clear();
    for (const Render::ExtractedCamera& camera : cameras->cameras) shadow.cameras.push_back(Render::PlanShadows(camera, *lights));
    const std::uint32_t cascadeLayers = Render::ShadowLayersNeeded(shadow.cameras);
    shadow.punctual = Render::PlanPunctualShadows(cameras->cameras, *lights, cascadeLayers);
    const std::uint32_t layers = cascadeLayers + shadow.punctual.spotLayers;
    shadow.array.reset();
    shadow.cubes.reset();
    if (layers != 0) shadow.array = cache.Get().Take(textures.Get(), Render::ShadowArrayDesc(lights->shadowMapSize, layers));
    if (shadow.punctual.cubes != 0) {
        shadow.cubes = cache.Get().Take(textures.Get(), Render::PointShadowsDesc(lights->pointShadowMapSize, shadow.punctual.cubes));
    }
    for (std::size_t i = 0; i < shadow.cameras.size() && i < slots.byCamera.size(); ++i) {
        // The camera's position: the level of detail its meshes' shadows pick (ShadowPassFor).
        const std::optional<Math::Matrix4> worldFromView = Math::Inverse(cameras->cameras[i].view.viewFromWorld);
        const Math::Vec3 lodPosition = worldFromView ? Math::TransformPoint(*worldFromView, Math::Vec3{}) : Math::Vec3{};
        for (const Render::CameraShadows::Light& light : shadow.cameras[i].lights) {
            const std::vector<Render::ShadowCaster> casters = Render::CastersFor(items->items, light.renderLayers, light.lightFromWorld);
            for (std::uint32_t c = 0; c < light.cascades.size(); ++c) {
                slots.byCamera[i][Render::CameraPhase::Prepass].push_back(
                    Render::ShadowPassFor(casters, items->materials, light.cascades[c], *shadow.array, light.firstLayer + c, lodPosition,
                                          items->visibilityRanges));
            }
        }
    }
    for (const Render::PlannedPunctualShadow& light : shadow.punctual.lights) {
        // In the world's space: a point or spot light's views are culled by its range's sphere and their frusta.
        const std::vector<Render::ShadowCaster> casters = Render::CastersFor(items->items, light.renderLayers, Math::Matrix4{});
        const Render::TextureId target = light.kind == Render::LightKind::Point ? *shadow.cubes : *shadow.array;
        for (std::size_t v = 0; v < light.views.size(); ++v) {
            slots.beforeCameras.push_back(Render::ShadowPassFor(casters, items->materials, light.views[v], Math::Sphere{light.position, light.range},
                                                                target, light.layers[v], shadow.punctual.lodPosition, items->visibilityRanges));
        }
    }
    return {};
}

SystemResult Queue3dPasses(Kernel::Res<Render::ExtractedCameras> cameras, Kernel::Res<Render::Extracted3dItems> items,
                           Kernel::Res<Render::ExtractedLights> lights, Kernel::Res<Render::ShadowMaps> maps,
                           Kernel::ResMut<Render::Queued3dDraws> queued, Kernel::ResMut<Render::CameraPasses> passes,
                           Kernel::ResMut<Render::RenderShaders> shaders, Kernel::Res<MeshRenderStatusLink> link) {
    Render::CameraPasses& slots = passes.Get();
    Render::Queued3dDraws& handed = queued.Get();
    std::uint64_t dropped = 0;
    std::uint64_t ssaoSkipped = 0;
    std::uint64_t taaSkipped = 0;
    std::uint64_t depthOfFieldSkipped = 0;
    std::uint64_t motionBlurSkipped = 0;
    for (std::size_t i = 0; i < cameras->cameras.size() && i < slots.byCamera.size(); ++i) {
        const Render::ExtractedCamera& camera = cameras->cameras[i];
        if (camera.taaSkipped) ++taaSkipped;
        if (camera.depthOfFieldSkipped) ++depthOfFieldSkipped;
        if (camera.motionBlurSkipped) ++motionBlurSkipped;
        const std::span<const Render::Queued3dDraw> forCamera =
            i < handed.byCamera.size() ? std::span<const Render::Queued3dDraw>(handed.byCamera[i]) : std::span<const Render::Queued3dDraw>{};
        Render::PreviousGeometry previous;
        std::optional<Render::Pass3D> pass = Render::Queue3d(camera, items->items, items->materials, forCamera, items->visibilityRanges, &previous);
        if (!pass) continue;
        pass->lighting = Render::LightsFor(camera, *lights, dropped, maps->punctual.shadows);
        if (maps->array && i < maps->cameras.size()) Render::ApplyShadows(pass->lighting, maps->cameras[i], *maps->array);
        Render::ApplyPunctualShadowMaps(pass->lighting, maps->array, maps->cubes);
        // The prepass and SSAO (C declaration 5.3 points 3 and 4; Prepass.hpp): in the Prepass phase after the shadows,
        // the 3D pass keeping the prepass's depth and reading the occlusion.
        if (std::optional<Render::PassDepth> prepass = Render::PrepassOf(camera, *pass, std::move(previous))) {
            std::vector<Render::PassCompute> ssao = Render::SsaoPasses(shaders.Get(), camera);
            slots.byCamera[i][Render::CameraPhase::Prepass].push_back(std::move(*prepass));
            if (!ssao.empty()) pass->lighting.ambientOcclusion = camera.ssaoPictures->occlusion;
            for (Render::PassCompute& compute : ssao) slots.byCamera[i][Render::CameraPhase::Prepass].push_back(std::move(compute));
            // The copy of its depth the prepass makes, for a forward decal to sample (E declaration E.6.2 point 4).
            pass->lighting.prepassDepth = camera.depthCopy;
            pass->clearDepth = false;
        }
        if (camera.ssao && !camera.ssaoPictures) ++ssaoSkipped;
        slots.byCamera[i][Render::CameraPhase::Opaque].push_back(std::move(*pass));
    }
    // Handed over: the next frame's producers start from empty slots.
    for (std::vector<Render::Queued3dDraw>& slot : handed.byCamera) slot.clear();
    std::uint64_t cascadesDropped = 0;
    for (const Render::CameraShadows& camera : maps->cameras) cascadesDropped += camera.cascadesDropped;
    if (link->status != nullptr) {
        link->status->SetLightsDropped(dropped);
        link->status->SetShadowCascadesDropped(cascadesDropped);
        link->status->SetShadowMapsDropped(maps->punctual.dropped);
        link->status->SetSsaoSkipped(ssaoSkipped);
        link->status->SetTaaSkipped(taaSkipped);
        link->status->SetDepthOfFieldSkipped(depthOfFieldSkipped);
        link->status->SetMotionBlurSkipped(motionBlurSkipped);
    }
    return {};
}

template <class T>
void PutIfAbsent(Kernel::World& world) {
    if (world.Resource<T>() == nullptr) world.SetResource(T{});
}

} // namespace

void MeshRenderModule::Configure(Orchestration::ProductSetup& setup) { setup.Buffer().Create<MeshRenderStatus>(); }

void MeshRenderModule::Build(Orchestration::WorldSetup& setup) {
    const MeshRenderOptions& options = OptionsOf(setup.Options<MeshRenderOptions>());
    Kernel::Registrar& r = setup.Registrar();
    r.Resource<Render::Extracted3dItems>({.name = "Extracted3dItems"});
    r.Resource<Render::ExtractedLights>({.name = "ExtractedLights"});
    r.Resource<Render::ShadowMaps>({.name = "ShadowMaps"});
    r.Resource<Render::Queued3dDraws>({.name = "Queued3dDraws"});
    r.Resource<Render::RenderModelMeshes>({.name = "RenderModelMeshes"});
    r.Resource<MeshRenderStatusLink>({.name = "MeshRenderStatusLink"});
    MeshRenderStatus* status = setup.ProductBuffer().Find<MeshRenderStatus>();

    Kernel::SystemOptions extract;
    extract.name = std::string(ExtractMeshes3dSystem::kName);
    Kernel::Mount extractMount;
    extractMount.schedule = std::string(RenderWorld::kExtractSchedule);
    extractMount.stage = std::string(RenderWorld::kExtractSchedule);
    // The source's render targets have their textures (TargetTextures).
    extractMount.after.push_back(CameraRender::ExtractCameraSettingsSystem{});
    extract.mounts.push_back(std::move(extractMount));
    r.AddSystem<&ExtractMeshes3d>(std::move(extract));

    Kernel::SystemOptions environmentExtract;
    environmentExtract.name = "ExtractCameraEnvironment";
    Kernel::Mount environmentMount;
    environmentMount.schedule = std::string(RenderWorld::kExtractSchedule);
    environmentMount.stage = std::string(RenderWorld::kExtractSchedule);
    environmentMount.after.push_back(CameraRender::ExtractCameraSettingsSystem{});
    environmentExtract.mounts.push_back(std::move(environmentMount));
    r.AddSystem<&ExtractCameraEnvironment>(std::move(environmentExtract));
    Kernel::SystemOptions rangesExtract;
    rangesExtract.name = "ExtractVisibilityRanges3d";
    Kernel::Mount rangesMount;
    rangesMount.schedule = std::string(RenderWorld::kExtractSchedule);
    rangesMount.stage = std::string(RenderWorld::kExtractSchedule);
    rangesMount.after.push_back(ExtractMeshes3dSystem{});
    rangesExtract.mounts.push_back(std::move(rangesMount));
    r.AddSystem<&ExtractVisibilityRanges3d>(std::move(rangesExtract));
    Kernel::SystemOptions previousExtract;
    previousExtract.name = "ExtractPreviousMeshes3d";
    Kernel::Mount previousMount;
    previousMount.schedule = std::string(RenderWorld::kExtractSchedule);
    previousMount.stage = std::string(RenderWorld::kExtractSchedule);
    previousMount.after.push_back(ExtractMeshes3dSystem{});
    previousExtract.mounts.push_back(std::move(previousMount));
    r.AddSystem<&ExtractPreviousMeshes3d>(std::move(previousExtract));

    Kernel::SystemOptions lightsExtract;
    lightsExtract.name = "ExtractLights";
    Kernel::Mount lightsMount;
    lightsMount.schedule = std::string(RenderWorld::kExtractSchedule);
    lightsMount.stage = std::string(RenderWorld::kExtractSchedule);
    lightsExtract.mounts.push_back(std::move(lightsMount));
    r.AddSystem<&ExtractLights>(std::move(lightsExtract));

    Kernel::SystemOptions shadows;
    shadows.name = "QueueShadowPasses";
    Kernel::Mount shadowsMount;
    shadowsMount.schedule = options.schedule;
    shadowsMount.stage = options.stage;
    shadowsMount.before.push_back(Queue3dPassesSystem{});
    shadows.mounts.push_back(std::move(shadowsMount));
    r.AddSystem<&QueueShadowPasses>(std::move(shadows));

    Kernel::SystemOptions queue;
    queue.name = std::string(Queue3dPassesSystem::kName);
    Kernel::Mount queueMount;
    queueMount.schedule = options.schedule;
    queueMount.stage = options.stage;
    queue.mounts.push_back(std::move(queueMount));
    r.AddSystem<&Queue3dPasses>(std::move(queue));

    setup.Prepare([bytes = options.meshBytesPerFrame, status](Kernel::World& world) -> Base::Result<void, Orchestration::OrchestrationError> {
        PutIfAbsent<Render::Extracted3dItems>(world);
        PutIfAbsent<Render::ExtractedLights>(world);
        PutIfAbsent<Render::ShadowMaps>(world);
        PutIfAbsent<Render::Queued3dDraws>(world);
        world.SetResource(MeshRenderStatusLink{status});
        if (world.Resource<Render::RenderModelMeshes>() == nullptr) world.SetResource(Render::RenderModelMeshes{bytes});
        return {};
    });
}

} // namespace GYO::Engine::MeshRender
