#include "engine/sprite_picking/SpritePickingModule.hpp"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "engine/base/Result.hpp"
#include "engine/camera/Camera.hpp"
#include "engine/image/ImageData.hpp"
#include "engine/kernel/Params.hpp"
#include "engine/kernel/Registry.hpp"
#include "engine/math/geometry/Rect.hpp"
#include "engine/math/linear/Matrix4.hpp"
#include "engine/math/linear/Vec3.hpp"
#include "engine/picking/Hits.hpp"
#include "engine/render/Drawables.hpp"
#include "engine/render/Pipeline2d.hpp"
#include "engine/transform/Transform.hpp"
#include "engine/world_asset/AssetView.hpp"
#include "engine/world_picking/WorldPickingModule.hpp"

namespace GYO::Engine::SpritePicking {

namespace {

using SystemResult = Base::Result<void, Kernel::KernelError>;

struct PickSpritesSystem final {
    static constexpr std::string_view kName = "PickSprites";
};

using CamerasQuery = Kernel::Query<Kernel::Read<Camera::Camera>, Kernel::With<Camera::Camera2d>>;
using SpritesQuery = Kernel::Query<Kernel::Read<Render::Sprite>, Kernel::Read<Transform::GlobalTransform>>;
using LayersQuery = Kernel::Query<Kernel::Read<Render::RenderLayers>>;

// A sprite as it was last drawn: where (the inverse of its GlobalTransform), on what rectangle and layers.
struct Candidate final {
    Kernel::EntityId entity = 0;
    Math::Matrix4 world{};
    Math::Matrix4 local{}; // world to the sprite's own units
    Math::Rect bounds{};
    std::uint32_t layers = 0;
    float z = 0.0F; // the draw order's (render's Queue2d)
};

std::uint32_t LayersOf(LayersQuery& layers, const Kernel::EntityId id) {
    const Render::RenderLayers* l = layers.Get<Render::RenderLayers>(id);
    return l != nullptr ? l->mask : Render::RenderLayers{}.mask;
}

// The size of the picture a sprite shows, as sprite_render draws it: 1 x 1 for no picture; a camera's picture its
// target's; none while an image is not loaded or a target has no size (it is not drawn).
std::optional<Math::Vec2> PictureSize(const Render::Sprite& sprite, const WorldAsset::AssetView& assets, const Camera::CameraTargetSizes& targets) {
    if (const auto* target = std::get_if<Camera::CameraTarget>(&sprite.image)) {
        const Camera::TargetSize* size = *target != Camera::kMainTarget ? targets.Find(*target) : nullptr;
        if (size == nullptr || size->physicalSize.x <= 0 || size->physicalSize.y <= 0) return std::nullopt;
        return Math::Vec2{static_cast<float>(size->physicalSize.x), static_cast<float>(size->physicalSize.y)};
    }
    const Render::ResolvedImage image = Render::ResolveImage(sprite.image, sprite.filter, &assets);
    if (image.key.asset.empty() && image.key.held == nullptr) return Math::Vec2{1.0F, 1.0F};
    if (image.data == nullptr || image.data->Width() == 0 || image.data->Height() == 0) return std::nullopt;
    return Math::Vec2{static_cast<float>(image.data->Width()), static_cast<float>(image.data->Height())};
}

// The sprites that are drawn, in draw order from the top: the larger z first, then the larger entity id.
std::vector<Candidate> Candidates(SpritesQuery& sprites, LayersQuery& layers, const WorldAsset::AssetView& assets,
                                  const Camera::CameraTargetSizes& targets) {
    std::vector<Candidate> out;
    sprites.ForEach([&](const Kernel::EntityId id, const Render::Sprite& sprite, const Transform::GlobalTransform& at) {
        const std::optional<Math::Vec2> picture = PictureSize(sprite, assets, targets);
        if (!picture) return;
        const std::optional<Math::Matrix4> local = Math::Inverse(at.matrix);
        if (!local) return;
        out.push_back({id, at.matrix, *local, Render::SpriteBounds(sprite, *picture), LayersOf(layers, id),
                       at.matrix.values[14]});
    });
    std::sort(out.begin(), out.end(), [](const Candidate& a, const Candidate& b) {
        if (a.z != b.z) return a.z > b.z;
        return a.entity > b.entity;
    });
    return out;
}

bool InBounds(const Math::Rect& bounds, const float x, const float y) {
    return x >= bounds.x && x < bounds.x + bounds.width && y >= bounds.y && y < bounds.y + bounds.height;
}

// Where the ray between the near plane (ray.origin) and the far plane (length along it) crosses the sprite's plane
// (its own z = 0), as Bevy's (picking_backend.rs:214-238): the hit, or none when the ray is parallel to it, does not
// reach it within length, or crosses it outside the rectangle. The ray in the sprite's units keeps its parameter, so
// the distance found there is the one along the world's ray.
std::optional<Picking::HitData> Hit(const Candidate& sprite, const Math::Ray& ray, const float length,
                                    const Kernel::EntityId camera) {
    const Math::Vec3 origin = Math::TransformPoint(sprite.local, ray.origin);
    const Math::Vec3 direction = Math::TransformVector(sprite.local, ray.direction);
    if (direction.z == 0.0F) return std::nullopt;
    const float distance = -origin.z / direction.z;
    if (!(distance >= 0.0F && distance <= length)) return std::nullopt;
    const Math::Vec3 point = origin + direction * distance;
    if (!InBounds(sprite.bounds, point.x, point.y)) return std::nullopt;
    Picking::HitData hit;
    hit.camera = camera;
    hit.depth = distance;
    hit.position = ray.origin + ray.direction * distance;
    hit.normal = Math::NormalizeOrZero(Math::TransformVector(sprite.world, Math::Vec3{0.0F, 0.0F, 1.0F}));
    return hit;
}

SystemResult PickSprites(Kernel::Res<WorldPicking::PointerRays> rays, CamerasQuery cameras, SpritesQuery sprites,
                         LayersQuery layers, Kernel::Res<WorldAsset::AssetView> assets,
                         Kernel::Res<Camera::CameraTargetSizes> targets, Kernel::MessageWriter<Picking::PointerHits> out) {
    std::optional<std::vector<Candidate>> candidates;
    for (const WorldPicking::PointerRays::Entry& entry : rays->All()) {
        const Camera::Camera* camera = cameras.Get<Camera::Camera>(entry.camera);
        if (camera == nullptr) continue;
        if (!candidates) candidates = Candidates(sprites, layers, *assets, *targets);
        const std::uint32_t cameraLayers = LayersOf(layers, entry.camera);
        Picking::PointerHits hits{.pointer = entry.pointer, .order = {camera->order, 0, 0}, .picks = {}};
        for (const Candidate& sprite : *candidates) {
            if ((sprite.layers & cameraLayers) == 0) continue;
            if (const std::optional<Picking::HitData> hit = Hit(sprite, entry.ray, entry.length, entry.camera)) {
                hits.picks.emplace_back(sprite.entity, *hit);
            }
        }
        if (!hits.picks.empty()) out.Send(std::move(hits));
    }
    return {};
}

} // namespace

void SpritePickingModule::Build(Orchestration::WorldSetup& setup) {
    Kernel::SystemOptions pick;
    pick.name = std::string(PickSpritesSystem::kName);
    pick.mounts.push_back(WorldPicking::BackendMount(setup));
    setup.Registrar().AddSystem<&PickSprites>(std::move(pick));
}

} // namespace GYO::Engine::SpritePicking
