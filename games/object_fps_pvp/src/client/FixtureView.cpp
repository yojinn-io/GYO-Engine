#include "client/FixtureView.hpp"

#include "client/BoxModel.hpp"
#include "client/SceneLight.hpp"
#include "client/WorldReads.hpp"
#include "object_fps_pvp/world/Fixtures.hpp"
#include "object_fps_pvp/world/PvpWorld.hpp"
#include "object_fps_pvp/world/OnOff.hpp"

#include "engine/math/linear/Quaternion.hpp"
#include "engine/net/Replication.hpp"
#include "engine/render/Drawables.hpp"
#include "engine/transform/Transform.hpp"

#include <algorithm>
#include <cmath>
#include <set>
#include <utility>

namespace object_fps_pvp::client {

namespace Math = GYO::Engine::Math;
namespace N = GYO::Engine::Net;
namespace R = GYO::Engine::Render;
namespace T = GYO::Engine::Transform;

namespace {

R::Color8 FixtureColor(const PW::FixtureShape& shape) {
    const auto byte = [](const float v) { return static_cast<std::uint8_t>(std::lround(std::clamp(v, 0.0F, 1.0F) * 255.0F)); };
    return R::Color8{byte(shape.color.x), byte(shape.color.y), byte(shape.color.z), 255};
}

} // namespace

std::vector<FixtureSnapshot> FixturesOf(K::World& world) {
    std::vector<FixtureSnapshot> fixtures;
    for (const K::EntityId id : world.Keys<PW::FixtureShape>()) {
        FixtureSnapshot& fixture = fixtures.emplace_back(FixtureSnapshot{id, *world.Get<PW::FixtureShape>(id)});
        const auto* state = FindComponent<PW::OnOffState>(world, id);
        const auto* light = FindComponent<PW::SwitchLight>(world, id);
        if (state != nullptr && light != nullptr && state->on != 0) fixture.shape.color = light->on;
    }
    std::sort(fixtures.begin(), fixtures.end(), [](const FixtureSnapshot& a, const FixtureSnapshot& b) { return a.id < b.id; });
    return fixtures;
}

std::optional<ActionFace> MerchantFace(K::World& world, const K::EntityId id, std::uint32_t) {
    const auto* stand = FindComponent<PW::MerchantStand>(world, id);
    if (stand == nullptr) return std::nullopt;
    return ActionFace{.line = present::UiLine::Merchant, .opens = OpensTalk{stand->merchant}};
}

std::optional<ActionFace> StashFace(K::World& world, const K::EntityId id, std::uint32_t) {
    if (FindComponent<PW::StashChest>(world, id) == nullptr) return std::nullopt;
    return ActionFace{.line = present::UiLine::Stash, .opens = OpensStash{}};
}

std::optional<ActionFace> QuestBoardFace(K::World& world, const K::EntityId id, std::uint32_t) {
    if (FindComponent<PW::QuestBoard>(world, id) == nullptr) return std::nullopt;
    return ActionFace{.line = present::UiLine::QuestBoard, .opens = OpensQuests{}};
}

std::optional<ActionFace> DeployFace(K::World& world, const K::EntityId id, std::uint32_t) {
    if (FindComponent<PW::DeployGate>(world, id) == nullptr) return std::nullopt;
    const auto* rules = FindResource<PW::GameRules>(world);
    if (rules == nullptr) return ActionFace{.opens = OpensWayOut{}};
    // Its count as the Match sends it: none while it does not (net's NotReceiving), as a door's state.
    const auto* sent = FindComponent<N::NotReceiving>(world, id) == nullptr ? FindComponent<PW::DeployState>(world, id) : nullptr;
    const auto* left = FindResource<LeftTheOthers>(world);
    return DeployAction(sent, rules->tables.departure, left != nullptr && left->value);
}

std::optional<ActionFace> ExtractFace(K::World& world, const K::EntityId id, std::uint32_t) {
    if (FindComponent<PW::ExtractPoint>(world, id) == nullptr) return std::nullopt;
    return ActionFace{.line = present::UiLine::Extract, .opens = OpensWayOut{}};
}

std::optional<ActionFace> SwitchFace(K::World& world, const K::EntityId id, const std::uint32_t action) {
    if (FindComponent<PW::SwitchLight>(world, id) == nullptr) return std::nullopt;
    ActionFace face;
    // Its state as the Match sends it, as a door's.
    const auto* state = FindComponent<PW::OnOffState>(world, id);
    if (state != nullptr && FindComponent<N::NotReceiving>(world, id) == nullptr) {
        const bool on = state->on != 0;
        if (PW::OnAfter(action, on).value_or(on) != on) face.line = on ? present::UiLine::SwitchOff : present::UiLine::SwitchOn;
    }
    return face;
}

void ApplyFixtures(K::World& world, const WorldSnapshot& snapshot) {
    std::set<K::EntityId> pictured;
    for (const FixtureSnapshot& fixture : snapshot.fixtures) {
        pictured.insert(fixture.id);
        if (world.Get<ShownFixture>(fixture.id) != nullptr) {
            // Its color alone may change (a switch's).
            const R::Color8 color = FixtureColor(fixture.shape);
            if (const R::Mesh3d* mesh = world.Get<R::Mesh3d>(fixture.id); mesh != nullptr && !(mesh->color == color)) {
                world.GetMut<R::Mesh3d>(fixture.id)->color = color;
                world.Insert(fixture.id, ShownFixture{fixture.shape});
            }
            continue;
        }
        // Its box from its bottom's centre, where the scene stands it (a fixture does not move). A World's own insert takes no
        // hook: the GlobalTransform mesh_render draws by is put with the Transform.
        const T::Transform at{fixture.shape.at, Math::MakeQuaternionFromAxisAngle(Math::Vec3{0.0F, 1.0F, 0.0F}, fixture.shape.yaw)};
        world.Insert(fixture.id, at);
        world.Insert(fixture.id, T::GlobalTransform{T::ToMatrix(at)});
        R::Mesh3d mesh;
        mesh.model = BoxModel(fixture.shape.size, Math::Vec3{0.5F, 0.0F, 0.5F});
        mesh.color = FixtureColor(fixture.shape);
        world.Insert(fixture.id, MaterialOf(*world.Resource<SceneLight>(), mesh));
        world.Insert(fixture.id, std::move(mesh));
        world.Insert(fixture.id, ShownFixture{fixture.shape});
    }
    std::vector<K::EntityId> gone;
    for (const K::EntityId id : world.Keys<ShownFixture>()) {
        if (!pictured.contains(id)) gone.push_back(id);
    }
    for (const K::EntityId id : gone) world.Despawn(id);
}

void RegisterFixtureViewTypes(O::WorldSetup& setup) { setup.Registrar().Component<ShownFixture>({.name = "object_fps_pvp.ShownFixture"}); }

} // namespace object_fps_pvp::client
