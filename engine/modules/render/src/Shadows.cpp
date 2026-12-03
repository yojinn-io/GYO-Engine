// The directional lights' shadows (C declaration section 2; Design Invariant RD-21): Shadows.hpp.
#include "engine/render/Shadows.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <numbers>
#include <optional>
#include <utility>

#include "engine/base/Assert.hpp"
#include "engine/math/geometry/Aabb.hpp"
#include "engine/math/linear/Vec4.hpp"
#include "engine/render/ShaderAbi.hpp"

namespace GYO::Engine::Render {

namespace {

// The four corners of the camera's view at view-space depth z, in Bevy's order (bottom right, top right, top left,
// bottom left; get_frustum_corners): clip space taken back through the projection's inverse. nullopt: z does not
// project (behind a perspective camera).
std::optional<std::array<Math::Vec3, 4>> CornersAt(const Math::Matrix4& clipFromView, const Math::Matrix4& viewFromClip, const float z) {
    const Math::Vec4 clip = Math::Multiply(clipFromView, Math::Vec4{0.0F, 0.0F, z, 1.0F});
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


std::vector<ShadowCascade> CascadesFor(const ExtractedCamera& camera, const ExtractedLight& light, const std::uint32_t mapSize) {
    std::vector<ShadowCascade> out;
    if (!camera.computed.valid || !camera.view.valid || mapSize == 0) return out;
    const std::optional<Math::Matrix4> viewFromClip = Math::Inverse(camera.computed.clipFromView);
    const std::optional<Math::Matrix4> worldFromView = Math::Inverse(camera.view.viewFromWorld);
    if (!viewFromClip || !worldFromView) return out;
    const Math::Matrix4 lightFromWorld = LightFromWorld(light);
    const Math::Matrix4 lightFromView = Math::Multiply(lightFromWorld, *worldFromView);
    const CascadeShadowConfig& config = light.cascades;
    const std::size_t count = std::min<std::size_t>(config.bounds.size(), ShaderAbi::kMaxCascadesPerLight);
    const float overlapFactor = 1.0F - config.overlapProportion;
    for (std::size_t i = 0; i < count; ++i) {
        const float nearBound = i == 0 ? config.minimumDistance : overlapFactor * config.bounds[i - 1];
        const float farBound = config.bounds[i];
        const std::optional<std::array<Math::Vec3, 4>> nearCorners = CornersAt(camera.computed.clipFromView, *viewFromClip, nearBound);
        const std::optional<std::array<Math::Vec3, 4>> farCorners = CornersAt(camera.computed.clipFromView, *viewFromClip, farBound);
        if (!nearCorners || !farCorners) return {};
        std::array<Math::Vec3, 8> corners{};
        std::copy(nearCorners->begin(), nearCorners->end(), corners.begin());
        std::copy(farCorners->begin(), farCorners->end(), corners.begin() + 4);

        // calculate_cascade (cascade.rs:264-336).
        const Math::Vec3 firstCorner = Math::TransformPoint(lightFromView, corners[0]);
        Math::Aabb slice{firstCorner, firstCorner};
        for (const Math::Vec3 corner : corners) slice = Math::Expand(slice, Math::TransformPoint(lightFromView, corner));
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
        const float half = 0.5F * diameter;
        cascade.box = Math::Aabb{Math::Vec3{centre.x - half, centre.y - half, lo.z}, Math::Vec3{centre.x + half, centre.y + half, hi.z}};
        out.push_back(cascade);
    }
    return out;
}

std::vector<std::optional<Math::Aabb>> LightSpaceBounds(const std::span<const Extracted3dItem> items, const Math::Matrix4& lightFromWorld) {
    std::vector<std::optional<Math::Aabb>> out;
    out.reserve(items.size());
    for (const Extracted3dItem& item : items) {
        out.push_back(item.worldBounds ? std::optional<Math::Aabb>{Math::Transformed(*item.worldBounds, lightFromWorld)} : std::nullopt);
    }
    return out;
}

bool CastsInto(const Extracted3dItem& item, const std::uint32_t renderLayers, const std::optional<Math::Aabb>& lightBounds,
               const ShadowCascade& cascade) noexcept {
    if (!item.castsShadows || item.blend != BlendMode::Opaque || (item.layers & renderLayers) == 0) return false;
    if (item.mesh == MeshId{} && item.indices.empty()) return false;
    if (!lightBounds) return true;
    const Math::Aabb& b = *lightBounds;
    const Math::Aabb& c = cascade.box;
    return b.maximum.x >= c.minimum.x && b.minimum.x <= c.maximum.x && b.maximum.y >= c.minimum.y && b.minimum.y <= c.maximum.y &&
           b.minimum.z <= c.maximum.z;
}

PassDepth ShadowPassFor(const std::span<const Extracted3dItem> items, const std::span<const std::optional<Math::Aabb>> lightBounds,
                        const std::uint32_t renderLayers, const ShadowCascade& cascade, const TextureId target, const std::uint32_t layer) {
    GYO_ASSERT(lightBounds.size() == items.size() && "an item's light-space bounds for each item");
    PassDepth pass;
    pass.target = target;
    pass.layer = layer;
    pass.clearDepth = true;
    pass.clipFromWorld = cascade.view.clipFromWorld;
    // Each draw's items: a bin per retained mesh and cull (the depth-only pass has no material), in the order its first
    // item comes; an item with geometry of its own alone.
    std::map<std::pair<std::uint32_t, CullMode>, std::size_t> bins;
    std::vector<std::vector<std::size_t>> batches;
    for (std::size_t i = 0; i < items.size(); ++i) {
        const Extracted3dItem& item = items[i];
        if (!CastsInto(item, renderLayers, lightBounds[i], cascade)) continue;
        if (item.mesh == MeshId{}) {
            batches.push_back({i});
            continue;
        }
        const auto [bin, made] = bins.try_emplace(std::pair{item.mesh.value, item.cull}, batches.size());
        if (made) batches.emplace_back();
        batches[bin->second].push_back(i);
    }
    for (const std::vector<std::size_t>& batch : batches) {
        const Extracted3dItem& first = items[batch.front()];
        MeshDraw draw;
        draw.instanceOffset = static_cast<std::uint32_t>(pass.instances.size());
        draw.instanceCount = static_cast<std::uint32_t>(batch.size());
        draw.cull = first.cull;
        for (const std::size_t i : batch) pass.instances.push_back(Instance3D{items[i].world, items[i].color, 0});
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
        if (!light.shadowMapsEnabled) continue;
        std::vector<ShadowCascade> cascades = CascadesFor(camera, light, lights.shadowMapSize);
        if (cascades.empty()) continue;
        const auto layers = static_cast<std::uint32_t>(cascades.size());
        CameraShadows::Light planned;
        planned.directional = i;
        planned.renderLayers = light.layers;
        planned.lightFromWorld = LightFromWorld(light);
        planned.cascades = std::move(cascades);
        planned.firstLayer = out.arrayLayers;
        planned.depthBias = light.shadowDepthBias;
        planned.normalBias = light.shadowNormalBias * std::numbers::sqrt2_v<float>;
        planned.overlapProportion = light.cascades.overlapProportion;
        out.arrayLayers += layers;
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

void EnsureShadowArray(ShadowMaps& maps, RenderTextures& textures, const std::uint32_t size) {
    std::uint32_t layers = 0;
    for (const CameraShadows& camera : maps.cameras) layers = std::max(layers, camera.arrayLayers);
    if (maps.directional && (layers == 0 || layers > maps.layers || size != maps.size)) {
        textures.Release(*maps.directional);
        maps.directional.reset();
        maps.layers = 0;
        maps.size = 0;
    }
    if (layers > 0 && !maps.directional) {
        RenderTargetDesc desc;
        desc.size = TargetSize{size, size};
        desc.format = RenderTargetFormat::Depth;
        desc.filter = TextureFilter::Nearest;
        desc.shape = TargetShape::Array;
        desc.layers = layers;
        maps.directional = textures.CreateTarget(desc);
        maps.layers = layers;
        maps.size = size;
    }
}

} // namespace GYO::Engine::Render
