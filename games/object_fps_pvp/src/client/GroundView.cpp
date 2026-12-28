#include "client/GroundView.hpp"

#include "client/BoxModel.hpp"
#include "client/InteractionView.hpp"
#include "client/SceneLight.hpp"
#include "object_fps_pvp/client/ClientWorld.hpp"
#include "object_fps_pvp/world/Components.hpp"
#include "object_fps_pvp/world/ItemPlans.hpp"
#include "object_fps_pvp/world/Pickups.hpp"
#include "object_fps_pvp/world/PlayerActions.hpp"
#include "object_fps_pvp/world/PvpWorld.hpp"
#include "object_fps_pvp/world/Search.hpp"
#include "object_fps_pvp/world/Sight.hpp"

#include "engine/math/linear/Quaternion.hpp"
#include "engine/render/Drawables.hpp"
#include "engine/transform/Transform.hpp"
#include "engine/world_time/TimeTypes.hpp"

#include <algorithm>
#include <cmath>
#include <set>

namespace object_fps_pvp::client {

namespace Math = GYO::Engine::Math;
namespace R = GYO::Engine::Render;
namespace T = GYO::Engine::Transform;

namespace {

// Frame World, Main/Update, in FocusPromptSet: when the focus is an item on the ground, what the interaction key would do
// (pick it up, or it does not fit; at a container: tapped it searches and opens it, held it picks it up when it fits,
// whether it is being searched or not) and what it is (its name and count); nothing where the key does nothing.
K::SystemResult PromptPickups(K::Query<K::Read<ShownGroundItem>> shown, K::Res<InterfaceLines> lines, K::ResMut<FocusCard> card) {
    if (!card.Read().target) return {};
    const ShownGroundItem* item = shown.Get<ShownGroundItem>(*card.Read().target);
    if (item == nullptr) return {};
    const std::string key(kInteractKey.name);
    const std::optional<std::string> action =
        item->searchable ? present::Say(lines->lines, item->fits ? present::UiLine::SearchPickup : present::UiLine::SearchFull, {{"key", key}})
        : item->fits ? present::Say(lines->lines, present::UiLine::Pickup, {{"key", key}})
                     : present::Say(lines->lines, present::UiLine::PickupFull, {});
    // Without its action's line the card says nothing (focus-card declaration 3.3: a line not written does not show).
    if (!action || !item->allowed) {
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
    const auto* info = world.Resource<PW::MatchInfo>();
    const auto* tick = world.Resource<GYO::Engine::WorldTime::Tick>();
    const bool playing = info != nullptr && tick != nullptr && PW::IsPlaying(*info, tick->value);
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
            shown.searchable = PW::SearchableItem(*rules, item->definition);
            // The item's own tree as far as the Client sees it (what a search revealed to the own player; nothing else of a
            // container's contents is sent).
            const auto tree = PW::ItemTree::OfPlayer(*rules, world, world, world, own);
            const auto lying = PW::ItemTree::OfGround(*rules, world, world, world, id, item->definition);
            shown.fits = !PW::PlanPickup(tree, id, *item, shown.count, lying.HeightOf(id)).refused;
            const PW::PlayerAction action = shown.searchable ? PW::PlayerAction::Search : PW::PlayerAction::PickUp;
            shown.allowed = !PW::JudgeAction({.action = action, .rules = *rules, .playing = playing, .alive = true, .item = item});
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
        const ShownGroundItem now{item.name, item.count, item.fits, item.allowed, item.searchable};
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
            world.Insert(item.id, MaterialOf(*world.Resource<SceneLight>(), mesh));
            world.Insert(item.id, std::move(mesh));
            world.Insert(item.id, now);
        } else if (*had != now) {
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

void BuildGroundView(O::WorldSetup& setup) { setup.Registrar().AddSystem<&PromptPickups>(FocusPrompt("object_fps_pvp.PromptPickups")); }

} // namespace object_fps_pvp::client
