#include "client/InventoryScreen.hpp"

#include "client/ControlsState.hpp"
#include "client/DepartureView.hpp"
#include "client/ItemRequestsSent.hpp"
#include "client/Overlay.hpp"
#include "client/Pages.hpp"
#include "client/SystemMounts.hpp"
#include "object_fps_pvp/sim/CombatRules.hpp"
#include "object_fps_pvp/world/ItemTree.hpp"
#include "object_fps_pvp/world/PvpWorld.hpp"
#include "object_fps_pvp/world/Search.hpp"

#include "engine/state_machine/Names.hpp"

#include <algorithm>
#include <cmath>
#include <set>
#include <string_view>
#include <utility>

namespace object_fps_pvp::client {

namespace SM = GYO::Engine::StateMachine;
namespace Ui = GYO::Engine::Ui;

namespace {

// T's value in the World, or null (also when the World does not register T).
template <class T>
const T* FindResource(const K::World& world) {
    return world.Types().ResourceIdOf<T>() ? world.Resource<T>() : nullptr;
}
template <class T>
const T* FindComponent(const K::World& world, const K::EntityId id) {
    return world.Types().ComponentIdOf<T>() ? world.Get<T>(id) : nullptr;
}

// The regions a holder's tree shows: the holder's own slots (item: the holder as an item; none for a player), then each
// container in it, in the tree's order, whose item shows (shows: whether an item of the tree is shown to the own player;
// an item not shown leaves its slot free and its container out).
template <class Shows, class ItemOf>
std::vector<InventoryRegionSnapshot> RegionsOf(const PW::ItemTree& tree, std::optional<InventoryItemSnapshot> holder, const Shows& shows,
                                               const ItemOf& itemOf) {
    std::vector<InventoryRegionSnapshot> regions;
    const auto region = [&](const K::EntityId id, std::optional<InventoryItemSnapshot> item) {
        InventoryRegionSnapshot made{id, std::move(item), {}};
        const std::span<const sim::EquipmentSlot> slots = tree.SlotsOf(id);
        for (std::uint32_t slot = 1; slot <= slots.size(); ++slot) {
            InventorySlotSnapshot shown{id, slot, slots[slot - 1].name, std::nullopt};
            if (const PW::HeldEntry* entry = tree.In(id, slot); entry != nullptr && shows(*entry)) shown.item = itemOf(*entry);
            made.slots.push_back(std::move(shown));
        }
        regions.push_back(std::move(made));
    };
    region(tree.Root(), std::move(holder));
    std::set<K::EntityId> hidden;
    for (const PW::HeldEntry& entry : tree.Entries()) {
        // Pre-order: a container comes before what is inside it.
        if (hidden.contains(entry.in) || !shows(entry)) {
            hidden.insert(entry.id);
            continue;
        }
        if (!tree.SlotsOf(entry.id).empty()) region(entry.id, itemOf(entry));
    }
    return regions;
}

} // namespace

InventorySnapshot InventoryOf(K::World& world) {
    InventorySnapshot inventory;
    const auto* rules = FindResource<PW::GameRules>(world);
    if (rules == nullptr || !world.Types().ComponentIdOf<PW::Item>()) return inventory;
    const K::EntityId own = PW::OwnPlayer(world);
    if (own == 0) return inventory;
    std::set<K::EntityId> waiting;
    if (const auto* requests = FindResource<ClientItemRequests>(world)) {
        for (const PW::ItemRequest& request : requests->pending) waiting.insert(request.op.item);
        if (!requests->recent.empty()) inventory.last = requests->recent.back();
    }
    const auto itemOf = [&](const PW::HeldEntry& entry) {
        InventoryItemSnapshot item;
        item.id = entry.id;
        if (entry.item.definition < rules->items.size()) {
            item.item = rules->items[entry.item.definition].id;
            item.name = rules->items[entry.item.definition].name.text;
        }
        item.count = entry.count;
        if (const auto* magazine = FindComponent<PW::Magazine>(world, entry.id)) item.rounds = magazine->rounds;
        item.waiting = waiting.contains(entry.id);
        return item;
    };
    const auto all = [](const PW::HeldEntry&) { return true; };
    const PW::ItemTree tree = PW::ItemTree::OfPlayer(*rules, world, world, world, own);
    std::vector<InventoryRegionSnapshot> regions = RegionsOf(tree, std::nullopt, all, itemOf);
    inventory.own = std::move(regions.front());
    inventory.worn.assign(std::make_move_iterator(regions.begin() + 1), std::make_move_iterator(regions.end()));
    const auto* searching = FindComponent<PW::Searching>(world, own);
    if (searching == nullptr) return inventory;
    inventory.searching = *searching;
    const PW::Item* holder = searching->holder != 0 ? FindComponent<PW::Item>(world, searching->holder) : nullptr;
    if (holder == nullptr || holder->definition >= rules->items.size()) return inventory;
    const PW::ItemTree searched = PW::ItemTree::OfGround(*rules, world, world, world, searching->holder, holder->definition);
    const PW::HeldEntry self{searching->holder, 0, *holder, std::nullopt, 0};
    const auto* revealed = FindComponent<PW::Revealed>(world, own);
    const auto shown = [&](const PW::HeldEntry& entry) { return revealed == nullptr || revealed->Has(searching->holder, entry.id); };
    inventory.searched = RegionsOf(searched, itemOf(self), shown, itemOf);
    return inventory;
}

namespace {

// Whether the own player is there and alive (the Frame World's copy of it).
bool OwnAlive(const ClientView& view, const K::Query<K::Read<PW::PlayerCombat>>& combats) {
    const PW::PlayerCombat* combat = view.ownPlayer != 0 ? combats.Get<PW::PlayerCombat>(view.ownPlayer) : nullptr;
    return combat != nullptr && combat->life == sim::LifeState::Alive;
}

// The page's bindings now.
Ui::UiBindings BindingsNow(const ShownInventory& shown, const InterfaceLines& lines, const ClientView& view, const PW::GameRules& rules) {
    return InventoryBindings(shown.inventory, lines.lines, view.stepNanoseconds, rules.tables.search.seconds, SearchClock(view));
}

// Playing: Tab opens the inventory, while the own player is alive (not once set off: DepartureStaying).
K::SystemResult OpenInventory(K::Res<ClientControls> controls, K::Res<ClientView> view, K::Query<K::Read<PW::PlayerCombat>> combats,
                              K::ResMut<GamePageRequest> page) {
    if (controls->tabPressed && OwnAlive(*view, combats)) page->Request(GamePage::Inventory);
    return {};
}

// GamePage.Enter.Inventory: the page as the last picture has it.
K::SystemResult EnterInventory(K::Res<OverlayDocument> overlay, K::Res<ShownInventory> shown, K::Res<InterfaceLines> lines, K::Res<ClientView> view,
                               K::Res<PW::GameRules> rules, OverlayRoots roots) {
    PutOverlay(roots, *overlay, "inventory", BindingsNow(*shown, *lines, *view, *rules));
    return {};
}

// Inventory: Tab or Esc closes it (the game takes the pointer as the box goes: EnterPlaying), and so does the own
// player's death; each frame the page follows the picture (a binding written only when it changed).
K::SystemResult ShowInventory(K::Res<ClientControls> controls, K::Res<ShownInventory> shown, K::Res<InterfaceLines> lines, K::Res<ClientView> view,
                              K::Res<PW::GameRules> rules, K::Query<K::Read<PW::PlayerCombat>> combats, K::ResMut<GamePageRequest> page,
                              K::Query<K::Write<Ui::UiBindings>> roots) {
    if (controls->tabPressed || controls->escapePressed || !OwnAlive(*view, combats)) {
        page->Request(GamePage::Playing);
        return {};
    }
    auto bindings = roots.GetMut<Ui::UiBindings>(kOverlay);
    if (!bindings) return {};
    for (auto& [id, value] : BindingsNow(*shown, *lines, *view, *rules).values) {
        const Ui::UiBindingValue* now = bindings.Read().Find(id);
        if (now == nullptr || *now != value) bindings.Get().Set(id, std::move(value));
    }
    return {};
}

} // namespace

void RegisterInventoryTypes(O::WorldSetup& setup) { setup.Registrar().Resource<ShownInventory>({.name = "object_fps_pvp.ShownInventory"}); }

void BuildInventoryScreen(O::WorldSetup& setup) {
    K::Registrar& r = setup.Registrar();
    r.AddSystem<&OpenInventory>(InUpdate("object_fps_pvp.OpenInventory", {}, {SM::InState<GamePage, GamePage::Playing>(), DepartureStaying()}));
    r.AddSystem<&EnterInventory>(OnState("object_fps_pvp.EnterInventory", SM::EnterScheduleName(GamePage::Inventory)));
    r.AddSystem<&TakeOverlay>(OnState("object_fps_pvp.ExitInventory", SM::ExitScheduleName(GamePage::Inventory)));
    r.AddSystem<&ShowInventory>(InUpdate("object_fps_pvp.ShowInventory", {}, {SM::InState<GamePage, GamePage::Inventory>()}));
}

} // namespace object_fps_pvp::client
