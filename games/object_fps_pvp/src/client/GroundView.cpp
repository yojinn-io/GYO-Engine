#include "client/GroundView.hpp"

#include "client/BoxModel.hpp"
#include "client/InteractionView.hpp"
#include "object_fps_pvp/client/ClientWorld.hpp"
#include "object_fps_pvp/world/Components.hpp"
#include "object_fps_pvp/world/Pickups.hpp"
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

namespace {

// The own player (0: none).
K::EntityId OwnHolder(K::World& world) {
    const auto* user = world.Resource<PW::LocalUser>();
    if (user == nullptr) return 0;
    for (const K::EntityId id : world.Keys<PW::Owner>()) {
        if (world.Get<PW::Owner>(id)->userId == user->userId) return id;
    }
    return 0;
}

// Frame World, Main/Update, before ShowHud: when the focus is an item on the ground, what E would do: start a search
// of a holder searched (inventory-i4-search declaration 4.8), else pick it up (a holder the own player is searching:
// picked up whole).
K::SystemResult PromptPickups(K::Query<K::Read<ShownGroundItem>> shown, K::ResMut<InteractionPrompt> prompt) {
    if (!prompt.Read().target) return {};
    const ShownGroundItem* item = shown.Get<ShownGroundItem>(*prompt.Read().target);
    if (item == nullptr) return {};
    std::string text = item->search ? "[E] 調べる " + item->name : item->fits ? "[E] 拾う " + item->name : "持ちきれない " + item->name;
    if (item->count) text += " ×" + std::to_string(*item->count);
    if (prompt.Read().text != text) prompt->text = std::move(text);
    return {};
}

} // namespace

std::vector<GroundItemSnapshot> GroundItemsOf(K::World& world) {
    std::vector<GroundItemSnapshot> ground;
    if (!world.Types().ComponentIdOf<PW::OnGround>()) return ground;
    const auto* rules = world.Resource<PW::GameRules>();
    if (rules == nullptr) return ground;
    // Whether it would fit: for the item the own player looks at only (the prompt's).
    const std::optional<K::EntityId> focus = FocusOf(world);
    const K::EntityId own = OwnHolder(world);
    for (const K::EntityId id : world.Keys<PW::OnGround>()) {
        const PW::Item* item = world.Get<PW::Item>(id);
        if (item == nullptr || item->definition >= rules->items.size()) continue;
        const object_fps_pvp::sim::ItemDefinition& definition = rules->items[item->definition];
        GroundItemSnapshot shown;
        shown.id = id;
        shown.lying = *world.Get<PW::OnGround>(id);
        shown.size = definition.ground.size;
        shown.color = definition.ground.color;
        shown.name = definition.id;
        if (const PW::Stack* stack = world.Get<PW::Stack>(id)) shown.count = stack->count;
        if (focus == id && own != 0) {
            const PW::Searching* searching = world.Get<PW::Searching>(own);
            shown.search = !definition.container.empty() && (searching == nullptr || searching->holder != id);
            shown.fits = !PW::PlanPickup(*rules, PW::HeldEntries(world, world, world, own), *item, shown.count).refused;
        }
        ground.push_back(std::move(shown));
    }
    std::sort(ground.begin(), ground.end(), [](const GroundItemSnapshot& a, const GroundItemSnapshot& b) { return a.id < b.id; });
    return ground;
}

void ApplyGroundItems(K::World& world, const WorldSnapshot& snapshot) {
    std::set<K::EntityId> pictured;
    const auto byte = [](const float v) { return static_cast<std::uint8_t>(std::lround(std::clamp(v, 0.0F, 1.0F) * 255.0F)); };
    for (const GroundItemSnapshot& item : snapshot.ground) {
        pictured.insert(item.id);
        const ShownGroundItem now{item.name, item.count, item.fits, item.search};
        const ShownGroundItem* had = world.Get<ShownGroundItem>(item.id);
        if (had == nullptr) {
            // Its box from its bottom's centre, where it lies (an item on the ground does not move). A World's own insert
            // takes no hook: the GlobalTransform mesh_render draws by is put with the Transform.
            const T::Transform at{item.lying.position, Math::MakeQuaternionFromAxisAngle(Math::Vec3{0.0F, 1.0F, 0.0F}, item.lying.yaw)};
            world.Insert(item.id, at);
            world.Insert(item.id, T::GlobalTransform{T::ToMatrix(at)});
            R::Mesh3d mesh;
            mesh.model = BoxModel(item.size, Math::Vec3{0.5F, 0.0F, 0.5F});
            mesh.color = R::Color8{byte(item.color.x), byte(item.color.y), byte(item.color.z), 255};
            world.Insert(item.id, std::move(mesh));
            world.Insert(item.id, now);
        } else if (had->name != now.name || had->count != now.count || had->fits != now.fits || had->search != now.search) {
            world.Insert(item.id, now);
        }
    }
    std::vector<K::EntityId> gone;
    for (const K::EntityId id : world.Keys<ShownGroundItem>()) {
        if (!pictured.contains(id)) gone.push_back(id);
    }
    for (const K::EntityId id : gone) world.Despawn(id);
}

void RegisterGroundViewTypes(O::WorldSetup& setup) { setup.Registrar().Component<ShownGroundItem>({.name = "object_fps_pvp.ShownGroundItem"}); }

void BuildGroundView(O::WorldSetup& setup) {
    K::SystemOptions options;
    options.name = std::string(PromptPickupsSystem::kName);
    K::Mount mount;
    mount.schedule = std::string(O::DefaultSchedules::frame);
    mount.stage = std::string(O::DefaultSchedules::update);
    // After the doors' prompt: the focus is one target, so at most one of them writes.
    mount.after = {PromptDoorsSystem{}};
    options.mounts.push_back(std::move(mount));
    setup.Registrar().AddSystem<&PromptPickups>(std::move(options));
}

} // namespace object_fps_pvp::client
