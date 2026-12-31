// Ported from Bevy (bevy_light/src/cascade.rs, spot_light.rs; 6a911653f), modified. MIT License:
// licenses/Bevy-LICENSE-MIT.txt.
// The lights' shadows (C declaration sections 2 and 3; Design Invariant RD-21): Shadows.hpp.
#include "engine/render/Shadows.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <numbers>
#include <optional>
#include <set>
#include <tuple>
#include <utility>
#include <variant>

#include "engine/base/Assert.hpp"
#include "engine/math/geometry/Aabb.hpp"
#include "engine/math/linear/Vec4.hpp"
#include "engine/render/ShaderAbi.hpp"

namespace GYO::Engine::Render {

namespace {

// The four corners of the camera's view at view-space depth z, in Bevy's order (bottom right, top right, top left,
// bottom left; get_frustum_corners): clip space taken back through the projection's inverse; at z 0 of a perspective
// camera (w 0) its own point, all four there (Bevy's corners at 0). nullopt: z does not project (behind a perspective
// camera).
std::optional<std::array<Math::Vec3, 4>> CornersAt(const Math::Matrix4& clipFromView, const Math::Matrix4& viewFromClip, const float z) {
    const Math::Vec4 clip = Math::Multiply(clipFromView, Math::Vec4{0.0F, 0.0F, z, 1.0F});
    if (clip.w == 0.0F && z == 0.0F) return std::array<Math::Vec3, 4>{};
    if (clip.w <= 0.0F) return std::nullopt;
    const float depth = clip.z / clip.w;
    constexpr std::array<std::array<float, 2>, 4> kCorners{{{1.0F, -1.0F}, {1.0F, 1.0F}, {-1.0F, 1.0F}, {-1.0F, -1.0F}}};
    std::array<Math::Vec3, 4> out{};
    for (std::size_t i = 0; i < 4; ++i) {
        const Math::Vec4 p = Math::Multiply(viewFromClip, Math::Vec4{kCorners[i][0], kCorners[i][1], depth, 1.0F});
        if (p.w == 0.0F) return std::nullopt;
        out[i] = Math::Vec3{p.x / p.w, p.y / p.w, p.z / p.w};
    }
    return out;
}

// A view at position with these axes (unit, orthogonal, right x up = forward as a left-handed basis): world to view
// (the axes as rows, then the position taken away) and back.
struct Basis final {
    Math::Matrix4 viewFromWorld{};
    Math::Matrix4 worldFromView{};
};
Basis BasisAt(const Math::Vec3 position, const Math::Vec3 right, const Math::Vec3 up, const Math::Vec3 forward) noexcept {
    Basis out;
    const std::array<Math::Vec3, 3> axes{right, up, forward};
    for (std::size_t row = 0; row < 3; ++row) {
        out.viewFromWorld.values[0 * 4 + row] = axes[row].x;
        out.viewFromWorld.values[1 * 4 + row] = axes[row].y;
        out.viewFromWorld.values[2 * 4 + row] = axes[row].z;
        out.viewFromWorld.values[3 * 4 + row] = -Math::Dot(axes[row], position);
        out.worldFromView.values[row * 4 + 0] = axes[row].x;
        out.worldFromView.values[row * 4 + 1] = axes[row].y;
        out.worldFromView.values[row * 4 + 2] = axes[row].z;
    }
    out.worldFromView.values[12] = position.x;
    out.worldFromView.values[13] = position.y;
    out.worldFromView.values[14] = position.z;
    return out;
}

// The half angle of a spot light's shadow view: its outer angle, below pi / 2 (Bevy's clamp, light.rs:680-686).
float SpotViewAngle(const float outerAngle) noexcept { return std::min(outerAngle, std::numbers::pi_v<float> / 2.0F - 1.0e-4F); }

ShadowView ViewOf(const Basis& basis, const Math::Matrix4& clipFromView) noexcept {
    ShadowView out;
    out.clipFromWorld = Math::Multiply(clipFromView, basis.viewFromWorld);
    out.worldFromView = basis.worldFromView;
    out.frustum = Math::MakeFrustum(out.clipFromWorld);
    return out;
}

// The depth-only pass drawing the casters that reach a view (reaches) on one layer of target, as ShadowPassFor says.
template <class Reaches>
PassDepth DepthPassOf(const std::span<const ShadowCaster> casters, const std::span<const ExtractedMaterial> materials, const Math::Matrix4& clipFromWorld,
                      const Math::Matrix4& worldFromView, const TextureId target, const std::uint32_t layer, const Math::Vec3 lodPosition,
                      const std::span<const Math::Vec4> visibilityRanges, Reaches reaches) {
    PassDepth pass;
    pass.target = target;
    pass.layer = layer;
    pass.clearDepth = true;
    pass.clipFromWorld = clipFromWorld;
    pass.worldFromView = worldFromView;
    pass.lodPosition = lodPosition;
    pass.visibilityRanges.assign(visibilityRanges.begin(), visibilityRanges.end());
    // Each draw's items: a bin per retained mesh, cull, crossfade and, for a material with a vertex stage of its own,
    // material (the Engine's vertex stage draws every other alike), in the order its first item comes; an item with
    // geometry of its own alone. ownVertex: the items' material index, or none.
    constexpr std::uint32_t kEngineVertex = 0xFFFFFFFFu;
    const auto vertexOf = [&](const Extracted3dItem& item) {
        GYO_ASSERT(item.material < materials.size() && "an item names a material of the items");
        GYO_ASSERT((!item.crossfade || item.visibilityRange < visibilityRanges.size()) && "an item that crossfades names a range of its extract");
        return ShaderIdFor(materials[item.material], VertexKey(ShaderPass::Prepass)) != ShaderId{} ? item.material : kEngineVertex;
    };
    std::map<std::tuple<std::uint32_t, CullMode, bool, std::uint32_t>, std::size_t> bins;
    std::vector<std::vector<const Extracted3dItem*>> batches;
    for (const ShadowCaster& caster : casters) {
        GYO_ASSERT(caster.item != nullptr && "a caster names its item");
        if (!reaches(caster)) continue;
        const Extracted3dItem& item = *caster.item;
        if (item.mesh == MeshId{}) {
            batches.push_back({&item});
            continue;
        }
        const auto [bin, made] = bins.try_emplace(std::tuple{item.mesh.value, item.cull, item.crossfade, vertexOf(item)}, batches.size());
        if (made) batches.emplace_back();
        batches[bin->second].push_back(&item);
    }
    // The pass's materials: each items' material with a vertex stage of its own once, in the order its first draw comes.
    std::map<std::uint32_t, std::uint32_t> passMaterials;
    for (const std::vector<const Extracted3dItem*>& batch : batches) {
        const Extracted3dItem& first = *batch.front();
        DepthDraw draw;
        draw.instanceOffset = static_cast<std::uint32_t>(pass.instances.size());
        draw.instanceCount = static_cast<std::uint32_t>(batch.size());
        draw.cull = first.cull;
        draw.crossfade = first.crossfade;
        if (const std::uint32_t material = vertexOf(first); material != kEngineVertex) {
            const auto [at, added] = passMaterials.try_emplace(material, static_cast<std::uint32_t>(pass.materials.size()));
            if (added) pass.materials.push_back(materials[material]);
            draw.material = at->second;
        }
        for (const Extracted3dItem* item : batch) pass.instances.push_back(Instance3D{item->world, item->color, 0, item->visibilityRange});
        if (first.mesh != MeshId{}) {
            draw.mesh = first.mesh;
            draw.indexCount = first.indexCount;
        } else {
            draw.vertexOffset = static_cast<std::uint32_t>(pass.vertices.size());
            draw.indexOffset = static_cast<std::uint32_t>(pass.indices.size());
            draw.indexCount = static_cast<std::uint32_t>(first.indices.size());
            pass.vertices.insert(pass.vertices.end(), first.vertices.begin(), first.vertices.end());
            pass.indices.insert(pass.indices.end(), first.indices.begin(), first.indices.end());
        }
        pass.draws.push_back(draw);
    }
    return pass;
}

} // namespace

Math::Matrix4 LightFromWorld(const ExtractedLight& light) noexcept {
    Math::Matrix4 m{};
    const std::array<Math::Vec3, 3> rows{light.right, light.up, light.direction};
    for (std::size_t row = 0; row < 3; ++row) {
        m.values[0 * 4 + row] = rows[row].x;
        m.values[1 * 4 + row] = rows[row].y;
        m.values[2 * 4 + row] = rows[row].z;
    }
    return m;
}


std::vector<ShadowCascade> CascadesFor(const ExtractedCamera& camera, const Math::Matrix4& lightFromWorld, const CascadeShadowConfig& config,
                                       const std::uint32_t mapSize) {
    std::vector<ShadowCascade> out;
    if (!camera.computed.valid || !camera.view.valid || mapSize == 0) return out;
    // The view's shape without its nearClipPlane: with one, a slice's four corners are not at one depth (CornersAt).
    const Math::Matrix4& clipFromView = camera.computed.ordinaryClipFromView;
    const std::optional<Math::Matrix4> viewFromClip = Math::Inverse(clipFromView);
    const std::optional<Math::Matrix4> worldFromView = Math::Inverse(camera.view.viewFromWorld);
    if (!viewFromClip || !worldFromView) return out;
    const Math::Matrix4 lightFromView = Math::Multiply(lightFromWorld, *worldFromView);
    const std::vector<float>& bounds = config.Bounds();
    const std::size_t count = std::min<std::size_t>(bounds.size(), ShaderAbi::kMaxCascadesPerLight);
    const float overlapFactor = 1.0F - config.OverlapProportion();
    for (std::size_t i = 0; i < count; ++i) {
        const float nearBound = i == 0 ? config.MinimumDistance() : overlapFactor * bounds[i - 1];
        const float farBound = bounds[i];
        const std::optional<std::array<Math::Vec3, 4>> nearCorners = CornersAt(clipFromView, *viewFromClip, nearBound);
        const std::optional<std::array<Math::Vec3, 4>> farCorners = CornersAt(clipFromView, *viewFromClip, farBound);
        if (!nearCorners || !farCorners) continue;
        std::array<Math::Vec3, 8> corners{};
        std::copy(nearCorners->begin(), nearCorners->end(), corners.begin());
        std::copy(farCorners->begin(), farCorners->end(), corners.begin() + 4);

        // calculate_cascade (cascade.rs:264-336).
        std::array<Math::Vec3, 8> lightCorners{};
        for (std::size_t k = 0; k < corners.size(); ++k) lightCorners[k] = Math::TransformPoint(lightFromView, corners[k]);
        const Math::Aabb slice = Math::BoundsOf(lightCorners);
        const Math::Vec3 lo = slice.minimum;
        const Math::Vec3 hi = slice.maximum;
        // The greater of the body and far-face diagonals, from the view-space corners, rounded up to a whole number:
        // the same for every view of the slice, so the texel does not change as the camera turns.
        const float diameter = std::ceil(std::max(Math::Length(corners[0] - corners[6]), Math::Length(corners[4] - corners[6])));
        const float texel = diameter / static_cast<float>(mapSize);
        // The box's centre on whole texels across the light (the shadow does not swim as the camera moves); its near
        // face the corner nearest the light.
        const Math::Vec3 centre{std::floor(0.5F * (lo.x + hi.x) / texel) * texel, std::floor(0.5F * (lo.y + hi.y) / texel) * texel, lo.z};
        const float depthRange = hi.z - lo.z;
        const Math::Matrix4 cascadeFromWorld = Math::Multiply(Math::MakeTranslation(centre * -1.0F), lightFromWorld);
        const Math::Matrix4 clipFromCascade =
            Math::MakeScale(Math::Vec3{2.0F / diameter, 2.0F / diameter, depthRange > 0.0F ? 1.0F / depthRange : 1.0F});

        ShadowCascade cascade;
        cascade.view.clipFromWorld = Math::Multiply(clipFromCascade, cascadeFromWorld);
        cascade.view.texelSize = texel;
        cascade.view.farBound = farBound;
        // A translation times the light's orthonormal rows: always invertible.
        const std::optional<Math::Matrix4> worldFromCascade = Math::Inverse(cascadeFromWorld);
        GYO_ASSERT(worldFromCascade && "a cascade's view is a rigid transform");
        cascade.worldFromCascade = *worldFromCascade;
        const float half = 0.5F * diameter;
        cascade.box = Math::Aabb{Math::Vec3{centre.x - half, centre.y - half, lo.z}, Math::Vec3{centre.x + half, centre.y + half, hi.z}};
        out.push_back(cascade);
    }
    return out;
}

std::vector<ShadowCaster> CastersFor(const std::span<const Extracted3dItem> items, const std::uint32_t renderLayers, const Math::Matrix4& lightFromWorld) {
    std::vector<ShadowCaster> out;
    for (const Extracted3dItem& item : items) {
        if (!item.castsShadows || item.blend != BlendMode::Opaque || (item.layers & renderLayers) == 0) continue;
        if (item.mesh == MeshId{} && item.indices.empty()) continue;
        out.push_back(ShadowCaster{&item, item.worldBounds ? std::optional<Math::Aabb>{Math::TransformBox(lightFromWorld, *item.worldBounds)} : std::nullopt});
    }
    return out;
}

bool Reaches(const ShadowCaster& caster, const ShadowCascade& cascade) noexcept {
    if (!caster.lightBounds) return true;
    const Math::Aabb& b = *caster.lightBounds;
    const Math::Aabb& c = cascade.box;
    // Every face of the box but the near one (z minimum): what is nearer the light still casts.
    return b.maximum.x >= c.minimum.x && b.minimum.x <= c.maximum.x && b.maximum.y >= c.minimum.y && b.minimum.y <= c.maximum.y &&
           b.minimum.z <= c.maximum.z;
}

PassDepth ShadowPassFor(const std::span<const ShadowCaster> casters, const std::span<const ExtractedMaterial> materials, const ShadowCascade& cascade,
                        const TextureId target, const std::uint32_t layer, const Math::Vec3 lodPosition,
                        const std::span<const Math::Vec4> visibilityRanges) {
    return DepthPassOf(casters, materials, cascade.view.clipFromWorld, cascade.worldFromCascade, target, layer, lodPosition, visibilityRanges,
                       [&](const ShadowCaster& caster) { return Reaches(caster, cascade); });
}

std::array<ShadowView, 6> CubeFaceViews(const Math::Vec3 position, const float nearZ, const float farZ) {
    GYO_ASSERT(nearZ > 0.0F && nearZ < farZ && "a cube's near plane past 0 and below its far plane");
    // Each face's forward, right and up (Shadows.hpp's table).
    struct Face {
        Math::Vec3 forward;
        Math::Vec3 right;
        Math::Vec3 up;
    };
    constexpr std::array<Face, 6> kFaces{{
        {{1.0F, 0.0F, 0.0F}, {0.0F, 0.0F, -1.0F}, {0.0F, 1.0F, 0.0F}},
        {{-1.0F, 0.0F, 0.0F}, {0.0F, 0.0F, 1.0F}, {0.0F, 1.0F, 0.0F}},
        {{0.0F, 1.0F, 0.0F}, {1.0F, 0.0F, 0.0F}, {0.0F, 0.0F, -1.0F}},
        {{0.0F, -1.0F, 0.0F}, {1.0F, 0.0F, 0.0F}, {0.0F, 0.0F, 1.0F}},
        {{0.0F, 0.0F, 1.0F}, {1.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F}},
        {{0.0F, 0.0F, -1.0F}, {-1.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F}},
    }};
    const Math::Matrix4 clipFromView = Math::MakePerspective(std::numbers::pi_v<float> / 2.0F, 1.0F, nearZ, farZ);
    std::array<ShadowView, 6> out{};
    for (std::size_t f = 0; f < kFaces.size(); ++f) out[f] = ViewOf(BasisAt(position, kFaces[f].right, kFaces[f].up, kFaces[f].forward), clipFromView);
    return out;
}

ShadowView SpotShadowView(const Math::Vec3 position, const Math::Vec3 direction, const float outerAngle, const float nearZ, const float farZ) {
    GYO_ASSERT(nearZ > 0.0F && nearZ < farZ && "a spot light's near plane past 0 and below its far plane");
    // The basis around the direction (right x up = forward) continuous everywhere but straight along -Z: Duff et al.'s
    // (2017), as Bevy's orthonormalize (spot_light.rs:193-199) and Shadows.hlsli's PointShadowBasis.
    const float sign = direction.z >= 0.0F ? 1.0F : -1.0F;
    const float a = -1.0F / (sign + direction.z);
    const float b = direction.x * direction.y * a;
    const Math::Vec3 right{1.0F + sign * direction.x * direction.x * a, sign * b, -sign * direction.x};
    const Math::Vec3 up{b, sign + direction.y * direction.y * a, -direction.y};
    return ViewOf(BasisAt(position, right, up, direction), Math::MakePerspective(2.0F * SpotViewAngle(outerAngle), 1.0F, nearZ, farZ));
}

Math::Vec2 DepthOfDistance(const float nearZ, const float farZ) noexcept {
    // MakePerspective's clip z = values[10] m + values[14], clip w = m.
    const Math::Matrix4 projection = Math::MakePerspective(std::numbers::pi_v<float> / 2.0F, 1.0F, nearZ, farZ);
    return Math::Vec2{projection.values[10], projection.values[14]};
}

bool Reaches(const ShadowCaster& caster, const Math::Sphere& reach, const ShadowView& view) noexcept {
    if (!caster.lightBounds) return true;
    return Math::Overlaps(reach, *caster.lightBounds) && Math::Intersects(view.frustum, *caster.lightBounds);
}

PassDepth ShadowPassFor(const std::span<const ShadowCaster> casters, const std::span<const ExtractedMaterial> materials, const ShadowView& view,
                        const Math::Sphere& reach, const TextureId target, const std::uint32_t layer, const Math::Vec3 lodPosition,
                        const std::span<const Math::Vec4> visibilityRanges) {
    return DepthPassOf(casters, materials, view.clipFromWorld, view.worldFromView, target, layer, lodPosition, visibilityRanges,
                       [&](const ShadowCaster& caster) { return Reaches(caster, reach, view); });
}

CameraShadows PlanShadows(const ExtractedCamera& camera, const ExtractedLights& lights) {
    CameraShadows out;
    if (!camera.is3d || !camera.computed.valid || !camera.view.valid) return out;
    const std::vector<const ExtractedLight*> directional = DirectionalLightsFor(camera, lights);
    for (std::size_t i = 0; i < directional.size(); ++i) {
        const ExtractedLight& light = *directional[i];
        const auto* shadow = std::get_if<ExtractedDirectionalShadow>(&light.shadow);
        if (shadow == nullptr) continue;
        const Math::Matrix4 lightFromWorld = LightFromWorld(light);
        std::vector<ShadowCascade> cascades = CascadesFor(camera, lightFromWorld, shadow->cascades, lights.shadowMapSize);
        const std::size_t asked = std::min<std::size_t>(shadow->cascades.Bounds().size(), ShaderAbi::kMaxCascadesPerLight);
        out.cascadesDropped += static_cast<std::uint32_t>(asked - cascades.size());
        if (cascades.empty()) continue;
        const auto cascadeLayers = static_cast<std::uint32_t>(cascades.size());
        CameraShadows::Light planned;
        planned.directional = i;
        planned.renderLayers = light.layers;
        planned.lightFromWorld = lightFromWorld;
        planned.cascades = std::move(cascades);
        planned.firstLayer = out.layersNeeded;
        planned.biases = ViewShadowBiases{shadow->biases.depth, shadow->biases.normal * std::numbers::sqrt2_v<float>};
        planned.overlapProportion = shadow->cascades.OverlapProportion();
        out.layersNeeded += cascadeLayers;
        out.lights.push_back(std::move(planned));
    }
    return out;
}

void ApplyShadows(ViewLighting& lighting, const CameraShadows& shadows, const TextureId shadowArray) {
    if (shadows.lights.empty()) return;
    for (const CameraShadows::Light& light : shadows.lights) {
        GYO_ASSERT(light.directional < lighting.directional.size() && "a planned light is one of the view's directional lights");
        ViewDirectionalShadow shadow;
        for (const ShadowCascade& cascade : light.cascades) shadow.cascades.push_back(cascade.view);
        shadow.firstLayer = light.firstLayer;
        shadow.biases = light.biases;
        shadow.overlapProportion = light.overlapProportion;
        lighting.directional[light.directional].shadow = std::move(shadow);
    }
    lighting.shadows = shadowArray;
}

PunctualShadowPlan PlanPunctualShadows(const std::span<const ExtractedCamera> cameras, const ExtractedLights& lights, const std::uint32_t firstSpotLayer) {
    PunctualShadowPlan out;
    std::set<const ExtractedLight*> seen;
    const ExtractedCamera* lodOrigin = nullptr;
    for (const ExtractedCamera& camera : cameras) {
        if (!camera.is3d || !camera.computed.valid || !camera.view.valid) continue;
        std::uint64_t ignored = 0;
        for (const ExtractedLight* light : PointLightsFor(camera, lights, ignored)) seen.insert(light);
        const auto rank = [](const ExtractedCamera& c) { return std::pair{c.target.has_value(), c.entity}; };
        if (lodOrigin == nullptr || rank(camera) < rank(*lodOrigin)) lodOrigin = &camera;
    }
    if (lodOrigin != nullptr) {
        if (const std::optional<Math::Matrix4> worldFromView = Math::Inverse(lodOrigin->view.viewFromWorld)) {
            out.lodPosition = Math::TransformPoint(*worldFromView, Math::Vec3{});
        }
    }
    std::vector<const ExtractedLight*> points;
    std::vector<const ExtractedLight*> spots;
    for (const ExtractedLight* light : seen) {
        const auto* shadow = std::get_if<ExtractedPunctualShadow>(&light->shadow);
        if (shadow == nullptr || !(shadow->nearZ > 0.0F && shadow->nearZ < light->range)) continue;
        (light->kind == LightKind::Point ? points : spots).push_back(light);
    }
    const auto byEntity = [](const ExtractedLight* a, const ExtractedLight* b) { return a->entity < b->entity; };
    std::stable_sort(points.begin(), points.end(), byEntity);
    std::stable_sort(spots.begin(), spots.end(), byEntity);
    const std::size_t spotRoom = firstSpotLayer < kMaxTargetLayers ? kMaxTargetLayers - firstSpotLayer : 0;
    const std::size_t pointsKept = std::min<std::size_t>(points.size(), kMaxPointLightShadows);
    const std::size_t spotsKept = std::min(spots.size(), spotRoom);
    out.dropped = (points.size() - pointsKept) + (spots.size() - spotsKept);
    const auto planned = [](const ExtractedLight& light) {
        PlannedPunctualShadow p;
        p.entity = light.entity;
        p.kind = light.kind;
        p.renderLayers = light.layers;
        p.position = light.position;
        p.range = light.range;
        return p;
    };
    constexpr float kDiagonal = std::numbers::sqrt2_v<float>;
    constexpr std::uint32_t kFaces = TextureFaces(TextureShape::Cube);
    for (std::size_t i = 0; i < pointsKept; ++i) {
        const ExtractedLight& light = *points[i];
        const ExtractedPunctualShadow& shadow = std::get<ExtractedPunctualShadow>(light.shadow);
        const auto cube = static_cast<std::uint32_t>(i);
        PlannedPunctualShadow p = planned(light);
        const std::array<ShadowView, 6> faces = CubeFaceViews(light.position, shadow.nearZ, light.range);
        p.views.assign(faces.begin(), faces.end());
        for (std::uint32_t f = 0; f < kFaces; ++f) p.layers.push_back(cube * kFaces + f);
        out.lights.push_back(std::move(p));
        ViewCubeShadow view;
        view.cube = cube;
        view.biases = ViewShadowBiases{shadow.biases.depth, shadow.biases.normal * 2.0F / static_cast<float>(lights.pointShadowMapSize) * kDiagonal};
        view.depthOfDistance = DepthOfDistance(shadow.nearZ, light.range);
        out.shadows.push_back(PunctualShadow{light.entity, view});
    }
    for (std::size_t i = 0; i < spotsKept; ++i) {
        const ExtractedLight& light = *spots[i];
        const ExtractedPunctualShadow& shadow = std::get<ExtractedPunctualShadow>(light.shadow);
        const std::uint32_t layer = firstSpotLayer + static_cast<std::uint32_t>(i);
        PlannedPunctualShadow p = planned(light);
        p.views.push_back(SpotShadowView(light.position, light.direction, light.spotOuterAngle, shadow.nearZ, light.range));
        p.layers.push_back(layer);
        ViewSpotShadow view;
        view.layer = layer;
        view.biases = ViewShadowBiases{shadow.biases.depth, shadow.biases.normal * 2.0F * std::tan(SpotViewAngle(light.spotOuterAngle)) /
                                                                static_cast<float>(lights.shadowMapSize) * kDiagonal};
        view.clipFromWorld = p.views.front().clipFromWorld;
        out.lights.push_back(std::move(p));
        out.shadows.push_back(PunctualShadow{light.entity, view});
    }
    out.cubes = static_cast<std::uint32_t>(pointsKept);
    out.spotLayers = static_cast<std::uint32_t>(spotsKept);
    std::stable_sort(out.shadows.begin(), out.shadows.end(), [](const PunctualShadow& a, const PunctualShadow& b) { return a.entity < b.entity; });
    return out;
}

void ApplyPunctualShadowMaps(ViewLighting& lighting, const std::optional<TextureId> shadowArray, const std::optional<TextureId> pointShadows) {
    for (const ViewPointLight& light : lighting.points) {
        if (std::holds_alternative<ViewSpotShadow>(light.shadow)) {
            GYO_ASSERT(shadowArray && "a spot light's shadow is a layer of the frame's shadow array");
            lighting.shadows = shadowArray;
        } else if (std::holds_alternative<ViewCubeShadow>(light.shadow)) {
            GYO_ASSERT(pointShadows && "a point light's shadow is a cube of the frame's point shadows");
            lighting.pointShadows = pointShadows;
        }
    }
}

std::uint32_t ShadowLayersNeeded(const std::span<const CameraShadows> cameras) noexcept {
    std::uint32_t needed = 0;
    for (const CameraShadows& camera : cameras) needed = std::max(needed, camera.layersNeeded);
    return needed;
}

RenderTargetDesc ShadowArrayDesc(const std::uint32_t size, const std::uint32_t layers) noexcept {
    RenderTargetDesc desc;
    desc.size = TargetSize{size, size};
    desc.format = RenderTargetFormat::Depth;
    desc.filter = TextureFilter::Nearest;
    desc.shape = TargetShape::Array;
    desc.layers = layers;
    return desc;
}

RenderTargetDesc PointShadowsDesc(const std::uint32_t size, const std::uint32_t cubes) noexcept {
    RenderTargetDesc desc;
    desc.size = TargetSize{size, size};
    desc.format = RenderTargetFormat::Depth;
    desc.filter = TextureFilter::Nearest;
    desc.shape = TargetShape::CubeArray;
    desc.layers = cubes * TextureFaces(TextureShape::Cube);
    return desc;
}

} // namespace GYO::Engine::Render
