#include "client/GroundView.hpp"

#include "client/BoxModel.hpp"
#include "client/InteractionView.hpp"
#include "object_fps_pvp/client/ClientWorld.hpp"
#include "object_fps_pvp/world/Components.hpp"
#include "object_fps_pvp/world/ItemPlans.hpp"
#include "object_fps_pvp/world/Pickups.hpp"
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

namespace {

// Frame World, Main/Update, before ShowHud: when the focus is an item on the ground, what the interaction key would do
// (start a search of a holder searched, inventory-i4-search declaration 4.8; else pick it up, or why not: it does not
// fit, or the one worn is put down first; a holder the own player is searching is picked up whole) and what it is (its
// name and count).
K::SystemResult PromptPickups(K::Query<K::Read<ShownGroundItem>> shown, K::Res<InterfaceLines> lines, K::ResMut<FocusCard> card) {
    if (!card.Read().target) return {};
    const ShownGroundItem* item = shown.Get<ShownGroundItem>(*card.Read().target);
    if (item == nullptr) return {};
    const std::string key(kInteractKey.name);
    const std::optional<std::string> action = item->search ? present::Say(lines->lines, present::UiLine::Search, {{"key", key}})
                                              : item->fits ? present::Say(lines->lines, present::UiLine::Pickup, {{"key", key}})
                                              : item->wornFirst.empty()
                                                  ? present::Say(lines->lines, present::UiLine::PickupFull, {})
                                                  : present::Say(lines->lines, present::UiLine::ItemWornFirst, {{"item", item->wornFirst}});
    // Without its action's line the card says nothing (focus-card declaration 3.3: a line not written does not show).
    if (!action) {
        WriteCard(card, {}, {});
        return {};
    }
    WriteCard(card, *action, {present::ItemLabel(lines->lines, item->name, 0, item->count.value_or(0))});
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
    const K::EntityId own = PW::OwnPlayer(world);
    for (const K::EntityId id : world.Keys<PW::OnGround>()) {
        const PW::Item* item = world.Get<PW::Item>(id);
        if (item == nullptr || item->definition >= rules->items.size()) continue;
        const object_fps_pvp::sim::ItemDefinition& definition = rules->items[item->definition];
        GroundItemSnapshot shown;
        shown.id = id;
        shown.lying = *world.Get<PW::OnGround>(id);
        shown.size = definition.ground.size;
        shown.item = definition.id;
        shown.name = definition.name.text;
        if (const PW::Stack* stack = world.Get<PW::Stack>(id)) shown.count = stack->count;
        if (focus == id && own != 0) {
            const PW::Searching* searching = world.Get<PW::Searching>(own);
            shown.search = PW::InteractKindOf(PW::SearchableItem(*rules, item->definition), true, searching, id) == PW::InteractKind::Search;
            // The item's own tree as far as the Client sees it (what a search revealed to the own player; nothing else of a
            // container's contents is sent).
            const auto tree = PW::ItemTree::OfPlayer(*rules, world, world, world, own);
            const auto lying = PW::ItemTree::OfGround(*rules, world, world, world, id, item->definition);
            const bool unknown = searching != nullptr && searching->holder == id && searching->next != 0;
            const std::uint32_t height = std::max<std::uint32_t>(lying.HeightOf(id), unknown ? 2 : 1);
            shown.fits = !PW::PlanPickup(tree, id, *item, shown.count, height).refused;
            for (std::uint32_t slot = 1; !shown.fits && height > 1 && slot <= rules->slots.size(); ++slot) {
                const PW::HeldEntry* worn = tree.In(own, slot);
                if (worn == nullptr || !rules->slots[slot - 1].wear || !sim::GoesIn(definition, rules->slots[slot - 1])) continue;
                shown.wornFirst = tree.DefinitionOf(worn->item)->name.text;
            }
        }
        ground.push_back(std::move(shown));
    }
    std::sort(ground.begin(), ground.end(), [](const GroundItemSnapshot& a, const GroundItemSnapshot& b) { return a.id < b.id; });
    return ground;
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
        const ShownGroundItem now{item.name, item.count, item.fits, item.wornFirst, item.search};
        const ShownGroundItem* had = world.Get<ShownGroundItem>(item.id);
        if (had == nullptr) {
            // Its box from its bottom's centre, where it lies (an item on the ground does not move). A World's own insert
            // takes no hook: the GlobalTransform mesh_render draws by is put with the Transform.
            const T::Transform at{item.lying.position, Math::MakeQuaternionFromAxisAngle(Math::Vec3{0.0F, 1.0F, 0.0F}, item.lying.yaw)};
            world.Insert(item.id, at);
            world.Insert(item.id, T::GlobalTransform{T::ToMatrix(at)});
            R::Mesh3d mesh;
            mesh.model = BoxModel(item.size, Math::Vec3{0.5F, 0.0F, 0.5F});
            const Math::Vec3 color = colorOf(item.item);
            mesh.color = R::Color8{byte(color.x), byte(color.y), byte(color.z), 255};
            world.Insert(item.id, std::move(mesh));
            world.Insert(item.id, now);
        } else if (had->name != now.name || had->count != now.count || had->fits != now.fits || had->wornFirst != now.wornFirst || had->search != now.search) {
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
