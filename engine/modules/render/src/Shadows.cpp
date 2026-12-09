// The directional lights' shadows (C declaration section 2; Design Invariant RD-21): Shadows.hpp.
#include "engine/render/Shadows.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <numbers>
#include <optional>
#include <tuple>
#include <utility>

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
    const std::optional<Math::Matrix4> viewFromClip = Math::Inverse(camera.computed.clipFromView);
    const std::optional<Math::Matrix4> worldFromView = Math::Inverse(camera.view.viewFromWorld);
    if (!viewFromClip || !worldFromView) return out;
    const Math::Matrix4 lightFromView = Math::Multiply(lightFromWorld, *worldFromView);
    const std::vector<float>& bounds = config.Bounds();
    const std::size_t count = std::min<std::size_t>(bounds.size(), ShaderAbi::kMaxCascadesPerLight);
    const float overlapFactor = 1.0F - config.OverlapProportion();
    for (std::size_t i = 0; i < count; ++i) {
        const float nearBound = i == 0 ? config.MinimumDistance() : overlapFactor * bounds[i - 1];
        const float farBound = bounds[i];
        const std::optional<std::array<Math::Vec3, 4>> nearCorners = CornersAt(camera.computed.clipFromView, *viewFromClip, nearBound);
        const std::optional<std::array<Math::Vec3, 4>> farCorners = CornersAt(camera.computed.clipFromView, *viewFromClip, farBound);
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
    PassDepth pass;
    pass.target = target;
    pass.layer = layer;
    pass.clearDepth = true;
    pass.clipFromWorld = cascade.view.clipFromWorld;
    pass.worldFromView = cascade.worldFromCascade;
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
        if (!Reaches(caster, cascade)) continue;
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

CameraShadows PlanShadows(const ExtractedCamera& camera, const ExtractedLights& lights) {
    CameraShadows out;
    if (!camera.is3d || !camera.computed.valid || !camera.view.valid) return out;
    const std::vector<const ExtractedLight*> directional = DirectionalLightsFor(camera, lights);
    for (std::size_t i = 0; i < directional.size(); ++i) {
        const ExtractedLight& light = *directional[i];
        if (!light.shadow) continue;
        const Math::Matrix4 lightFromWorld = LightFromWorld(light);
        std::vector<ShadowCascade> cascades = CascadesFor(camera, lightFromWorld, light.shadow->cascades, lights.shadowMapSize);
        const std::size_t asked = std::min<std::size_t>(light.shadow->cascades.Bounds().size(), ShaderAbi::kMaxCascadesPerLight);
        out.cascadesDropped += static_cast<std::uint32_t>(asked - cascades.size());
        if (cascades.empty()) continue;
        const auto cascadeLayers = static_cast<std::uint32_t>(cascades.size());
        CameraShadows::Light planned;
        planned.directional = i;
        planned.renderLayers = light.layers;
        planned.lightFromWorld = lightFromWorld;
        planned.cascades = std::move(cascades);
        planned.firstLayer = out.layersNeeded;
        planned.depthBias = light.shadow->depthBias;
        planned.normalBias = light.shadow->normalBias * std::numbers::sqrt2_v<float>;
        planned.overlapProportion = light.shadow->cascades.OverlapProportion();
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
        shadow.depthBias = light.depthBias;
        shadow.normalBias = light.normalBias;
        shadow.overlapProportion = light.overlapProportion;
        lighting.directional[light.directional].shadow = std::move(shadow);
    }
    lighting.shadows = shadowArray;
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

} // namespace GYO::Engine::Render
