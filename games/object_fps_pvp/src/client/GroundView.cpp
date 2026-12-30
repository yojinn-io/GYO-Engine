#include "client/GroundView.hpp"

#include "client/BoxModel.hpp"
#include "client/SceneLight.hpp"
#include "client/WorldReads.hpp"
#include "object_fps_pvp/world/Components.hpp"
#include "object_fps_pvp/world/Containers.hpp"
#include "object_fps_pvp/world/ItemPlans.hpp"
#include "object_fps_pvp/world/Pickups.hpp"
#include "object_fps_pvp/world/PlayerActions.hpp"
#include "object_fps_pvp/world/PvpWorld.hpp"
#include "object_fps_pvp/world/Search.hpp"

#include "engine/math/linear/Quaternion.hpp"
#include "engine/render/Drawables.hpp"
#include "engine/transform/Transform.hpp"

#include <algorithm>
#include <cmath>
#include <set>

namespace object_fps_pvp::client {

namespace Math = GYO::Engine::Math;
namespace R = GYO::Engine::Render;
namespace T = GYO::Engine::Transform;

std::vector<GroundItemSnapshot> GroundItemsOf(K::World& world) {
    std::vector<GroundItemSnapshot> ground;
    if (!world.Types().ComponentIdOf<PW::OnGround>()) return ground;
    const auto* rules = world.Resource<PW::GameRules>();
    if (rules == nullptr) return ground;
    for (const K::EntityId id : world.Keys<PW::OnGround>()) {
        const PW::Item* item = world.Get<PW::Item>(id);
        if (item == nullptr || item->definition >= rules->items.size()) continue;
        const object_fps_pvp::sim::ItemDefinition& definition = rules->items[item->definition];
        GroundItemSnapshot shown;
        shown.id = id;
        shown.lying = *world.Get<PW::OnGround>(id);
        shown.size = definition.ground.size;
        shown.item = definition.id;
        ground.push_back(std::move(shown));
    }
    std::sort(ground.begin(), ground.end(), [](const GroundItemSnapshot& a, const GroundItemSnapshot& b) { return a.id < b.id; });
    return ground;
}

std::optional<ActionFace> GroundFace(K::World& world, const K::EntityId id, std::uint32_t) {
    if (FindComponent<PW::OnGround>(world, id) == nullptr) return std::nullopt;
    const PW::Item* item = FindComponent<PW::Item>(world, id);
    const auto* rules = FindResource<PW::GameRules>(world);
    const K::EntityId own = PW::OwnPlayer(world);
    if (item == nullptr || rules == nullptr || item->definition >= rules->items.size() || own == 0) return ActionFace{};
    // As the Match asks it (world::Searchable): what stands and holds items is searched, lying on the ground too.
    const bool searched = PW::SearchableItem(*rules, item->definition) || FindComponent<PW::Container>(world, id) != nullptr;
    // Where the key does nothing there is nothing to hold it for either: no ring, nothing said of a pickup.
    if (!MayDo(world, searched ? PW::PlayerAction::Search : PW::PlayerAction::PickUp, item)) return ActionFace{};
    std::optional<std::uint32_t> count;
    if (const PW::Stack* stack = world.Get<PW::Stack>(id)) count = stack->count;
    // The item's own tree as far as the Client sees it (what a search revealed to the own player; nothing else of a
    // container's contents is sent).
    const auto tree = PW::ItemTree::OfPlayer(*rules, world, world, world, own);
    const auto lying = PW::ItemTree::OfGround(*rules, world, world, world, id, item->definition);
    const bool fits = !PW::PlanPickup(tree, id, *item, count, lying.HeightOf(id)).refused;
    ActionFace face;
    face.about = NamedCount{rules->items[item->definition].name.text, count, !lying.Entries().empty()};
    if (searched) {
        face.line = present::UiLine::Search;
        face.opens = OpensContainer{id};
        face.hold = HoldToPickUp{fits};
    } else {
        face.line = fits ? present::UiLine::Pickup : present::UiLine::PickupFull;
        face.keyWorks = fits;
    }
    return face;
}

void ApplyGroundItems(K::World& world, const WorldSnapshot& snapshot, const std::vector<sim::ItemLook>& looks) {
    std::set<K::EntityId> pictured;
    const auto byte = [](const float v) { return static_cast<std::uint8_t>(std::lround(std::clamp(v, 0.0F, 1.0F) * 255.0F)); };
    const auto colorOf = [&](const std::string& item) {
        const auto found = std::find_if(looks.begin(), looks.end(), [&](const sim::ItemLook& look) { return look.id == item; });
        return found != looks.end() ? found->color : sim::ItemLook{}.color;
    };
    for (const GroundItemSnapshot& item : snapshot.ground) {
        pictured.insert(item.id);
        if (world.Get<ShownGroundItem>(item.id) == nullptr) {
            // Its box from its bottom's centre, where it lies (an item on the ground does not move). A World's own insert
            // takes no hook: the GlobalTransform mesh_render draws by is put with the Transform.
            const T::Transform at{item.lying.position, Math::MakeQuaternionFromAxisAngle(Math::Vec3{0.0F, 1.0F, 0.0F}, item.lying.yaw)};
            world.Insert(item.id, at);
            world.Insert(item.id, T::GlobalTransform{T::ToMatrix(at)});
            R::Mesh3d mesh;
            mesh.model = BoxModel(item.size, Math::Vec3{0.5F, 0.0F, 0.5F});
            const Math::Vec3 color = colorOf(item.item);
            mesh.color = R::Color8{byte(color.x), byte(color.y), byte(color.z), 255};
            world.Insert(item.id, MaterialOf(*world.Resource<SceneLight>(), mesh));
            world.Insert(item.id, std::move(mesh));
            world.Insert(item.id, ShownGroundItem{});
        }
    }
    std::vector<K::EntityId> gone;
    for (const K::EntityId id : world.Keys<ShownGroundItem>()) {
        if (!pictured.contains(id)) gone.push_back(id);
    }
    for (const K::EntityId id : gone) world.Despawn(id);
}

void RegisterGroundViewTypes(O::WorldSetup& setup) { setup.Registrar().Component<ShownGroundItem>({.name = "object_fps_pvp.ShownGroundItem"}); }

} // namespace object_fps_pvp::client
