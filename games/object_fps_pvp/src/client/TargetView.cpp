#include "client/TargetView.hpp"

#include "client/BoxModel.hpp"
#include "client/SceneLight.hpp"

#include "engine/math/linear/Quaternion.hpp"
#include "engine/net/NetModule.hpp"
#include "engine/net/Replication.hpp"
#include "engine/render/Drawables.hpp"
#include "engine/transform/Transform.hpp"

#include <algorithm>
#include <cmath>
#include <set>

namespace object_fps_pvp::client {

namespace Math = GYO::Engine::Math;
namespace N = GYO::Engine::Net;
namespace R = GYO::Engine::Render;
namespace T = GYO::Engine::Transform;

namespace {

// A broken target is drawn this much darker.
constexpr float kBrokenShade = 0.35F;

R::Color8 TargetColor(const PW::TargetShape& shape, const bool broken) {
    const float shade = broken ? kBrokenShade : 1.0F;
    const auto byte = [shade](const float v) { return static_cast<std::uint8_t>(std::lround(std::clamp(v * shade, 0.0F, 1.0F) * 255.0F)); };
    return R::Color8{byte(shape.color.x), byte(shape.color.y), byte(shape.color.z), 255};
}

} // namespace

std::vector<TargetSnapshot> TargetsOf(K::World& world) {
    std::vector<TargetSnapshot> targets;
    if (!world.Types().ComponentIdOf<PW::TargetShape>()) return targets;
    const bool net = world.Types().ResourceIdOf<N::NetWorldLink>() && world.Resource<N::NetWorldLink>() != nullptr;
    for (const K::EntityId id : world.Keys<PW::TargetShape>()) {
        TargetSnapshot target;
        target.id = id;
        target.shape = *world.Get<PW::TargetShape>(id);
        const PW::TargetState* state = world.Get<PW::TargetState>(id);
        if (state != nullptr && (!net || world.Get<N::NotReceiving>(id) == nullptr)) target.state = *state;
        targets.push_back(std::move(target));
    }
    std::sort(targets.begin(), targets.end(), [](const TargetSnapshot& a, const TargetSnapshot& b) { return a.id < b.id; });
    return targets;
}

void ApplyTargets(K::World& world, const WorldSnapshot& snapshot) {
    std::set<K::EntityId> pictured;
    for (const TargetSnapshot& target : snapshot.targets) {
        pictured.insert(target.id);
        if (world.Get<PW::TargetShape>(target.id) == nullptr) {
            // Its box from its bottom's centre, where the scene stands it (a target does not move). A World's own insert
            // takes no hook: the GlobalTransform mesh_render draws by is put with the Transform.
            world.Insert(target.id, target.shape);
            const T::Transform at{target.shape.at, Math::MakeQuaternionFromAxisAngle(Math::Vec3{0.0F, 1.0F, 0.0F}, target.shape.yaw)};
            world.Insert(target.id, at);
            world.Insert(target.id, T::GlobalTransform{T::ToMatrix(at)});
            R::Mesh3d mesh;
            mesh.model = BoxModel(target.shape.size, Math::Vec3{0.5F, 0.0F, 0.5F});
            mesh.color = TargetColor(target.shape, false);
            world.Insert(target.id, MaterialOf(*world.Resource<SceneLight>(), mesh));
            world.Insert(target.id, std::move(mesh));
        }
        // No state in this picture (the Match does not send it now): it stands as it was, without one.
        const PW::TargetState* had = world.Get<PW::TargetState>(target.id);
        if (target.state) {
            if (had == nullptr || !(*had == *target.state)) world.Insert(target.id, *target.state);
            const R::Color8 color = TargetColor(target.shape, target.state->brokenTick != 0);
            if (const R::Mesh3d* mesh = world.Get<R::Mesh3d>(target.id); mesh != nullptr && !(mesh->color == color)) {
                world.GetMut<R::Mesh3d>(target.id)->color = color;
            }
        } else if (had != nullptr) {
            world.Remove<PW::TargetState>(target.id);
        }
    }
    std::vector<K::EntityId> gone;
    for (const K::EntityId id : world.Keys<PW::TargetShape>()) {
        if (!pictured.contains(id)) gone.push_back(id);
    }
    for (const K::EntityId id : gone) world.Despawn(id);
}

} // namespace object_fps_pvp::client
