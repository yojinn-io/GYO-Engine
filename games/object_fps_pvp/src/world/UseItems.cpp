#include "object_fps_pvp/world/UseItems.hpp"

#include "object_fps_pvp/world/Effects.hpp"
#include "object_fps_pvp/world/FinalStats.hpp"
#include "object_fps_pvp/world/GameSystems.hpp"
#include "object_fps_pvp/world/ItemTree.hpp"
#include "object_fps_pvp/world/PlayerActions.hpp"
#include "object_fps_pvp/world/Sight.hpp"
#include "world/Wielding.hpp"

#include "engine/authority/Registrations.hpp"
#include "engine/net/NetModule.hpp"
#include "engine/net/Replication.hpp"
#include "engine/world_time/TimeTypes.hpp"

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

namespace object_fps_pvp::world {

namespace A = GYO::Engine::Authority;
namespace N = GYO::Engine::Net;
namespace WT = GYO::Engine::WorldTime;

// The kind of slot whose item Q uses.
constexpr std::string_view kQuickKind = "quick";

void HashValue(K::Hasher& h, const ItemUse& v) {
    HashValue(h, v.item);
    HashValue(h, v.definition);
    HashValue(h, v.startTick);
    HashValue(h, v.endTick);
}

namespace {

N::Codec<ItemUse> ItemUseCodec() {
    return {[](N::NetWriter& w, const ItemUse& v) {
                w.Value(v.item);
                w.Value(v.definition);
                w.Value(v.startTick);
                w.Value(v.endTick);
            },
            [](N::NetReader& r, ItemUse& v) { return r.Value(v.item) && r.Value(v.definition) && r.Value(v.startTick) && r.Value(v.endTick); },
            1};
}

bool Cures(const sim::ItemTake& take, const BodyEffect& on) {
    return std::any_of(take.cures.begin(), take.cures.end(), [&](const sim::NamedEffect& cured) { return cured.effect == on.effect; });
}

// What a taken item does to the living who took it. Cured before anything is given: one that cures what it gives leaves
// the new one.
void Take(const sim::ItemTake& take, K::Mut<PlayerCombat>& combat, K::Mut<BodyEffects>& body, const std::uint32_t maximumHp, const std::uint64_t now,
          const std::uint64_t step) {
    const auto cured = [&](const BodyEffect& on) { return Cures(take, on); };
    if (std::any_of(body.Read().list.begin(), body.Read().list.end(), cured)) std::erase_if(body->list, cured);
    if (take.hp && combat.Read().hp < maximumHp) {
        constexpr std::uint64_t kMilli = 1000;
        combat->hp = static_cast<std::uint32_t>(std::min<std::uint64_t>(maximumHp, combat.Read().hp + *take.hp * kMilli));
    }
    GiveEffects(body, combat.Read(), take.gives, now, step);
}

// Both ends (the Client predicts its own player, the one with a PlayerInput there): a use that is over does what its item
// does, one of the stack used up; one whose item its player carries no more, or none of it is left, and one in whose
// middle Q is pressed, ends for nothing. Either way the weapon in hand is taken out from now. Q pressed with none in use
// begins to use the item in the quick slot, if it may (JudgeUse; else nothing). The dead use nothing.
K::SystemResult UseItems(K::Query<K::Read<PlayerInput>, K::Read<CharacterKindId>, K::Write<PlayerCombat>, K::Write<BodyEffects>, K::Write<ItemUse>, K::Write<ActiveItem>> players,
                         HeldQuery held, ItemQuery items, K::Query<K::Write<Stack>> stacks, K::Query<K::Write<WeaponTiming>> timings, K::Res<GameRules> rules,
                         K::Res<MatchInfo> info, K::Res<WT::Tick> tick, K::Res<WT::ActiveTime> time) {
    const std::uint64_t now = tick->value;
    const std::uint32_t quick = QuickSlot(*rules);
    const auto step = static_cast<std::uint64_t>(time->delta);
    players.ForEach([&](const K::EntityId id, const PlayerInput& input, const CharacterKindId& kind, K::Mut<PlayerCombat> combat, K::Mut<BodyEffects> body,
                        K::Mut<ItemUse> cell, K::Mut<ActiveItem> hand) {
        const ItemUse use = cell.Read();
        const bool pressed = Playable(input, *info, now).Pressed(kPressQuickUse);
        const std::uint32_t slot = hand.Read().slot;
        const auto maximumHp = [&] { return FinalCharacterStats(ViewOf(*rules, items), id, kind).maximumHp; };
        if (!use.Using()) {
            const K::EntityId asked = pressed ? ItemTree::InSlot(held, items, id, quick) : 0;
            if (asked == 0) return;
            const Item& item = *items.Get<Item>(asked);
            const Stack* stack = stacks.Get<Stack>(asked);
            if (JudgeUse({.rules = *rules, .playing = IsPlaying(*info, now), .combat = combat.Read(), .maximumHp = maximumHp(), .effects = body.Read(),
                          .hand = hand.Read(), .use = use, .item = &item, .count = stack != nullptr ? stack->count : 0, .now = now})) {
                return;
            }
            const std::optional<Wielded> weapon = WeaponInSlot(*rules, held, items, id, slot);
            BeginUse(cell.Get(), asked, item.definition, TakeOf(*rules, item.definition)->seconds, weapon ? weapon->state : 0, timings, now, step);
            return;
        }
        if (combat.Read().life != sim::LifeState::Alive) {
            EndUse(cell);
            return;
        }
        const sim::ItemTake* take = TakeOf(*rules, use.definition);
        const Stack* stack = ItemTree::RootOf(items, use.item) == id ? stacks.Get<Stack>(use.item) : nullptr;
        const bool there = take != nullptr && stack != nullptr && stack->count > 0;
        const bool over = there && now >= use.endTick;
        if (there && !over && !pressed) return;
        if (over) {
            --stacks.GetMut<Stack>(use.item)->count;
            Take(*take, combat, body, maximumHp(), now, step);
        }
        EndUse(cell);
        if (const std::optional<Wielded> weapon = WeaponInSlot(*rules, held, items, id, slot)) TakeOut(hand.Get(), slot, *weapon, now, step);
    });
    return {};
}

} // namespace

std::uint32_t QuickSlot(const GameRules& rules) {
    const std::vector<sim::EquipmentSlot>& slots = rules.characters.Player().equipmentSlots;
    const auto found = std::find_if(slots.begin(), slots.end(), [](const sim::EquipmentSlot& slot) { return slot.kind == kQuickKind; });
    return found == slots.end() ? 0 : static_cast<std::uint32_t>(found - slots.begin()) + 1;
}

const sim::ItemTake* TakeOf(const GameRules& rules, const std::uint32_t definition) {
    if (definition >= rules.items.size() || !rules.items[definition].take) return nullptr;
    return &*rules.items[definition].take;
}

TakeDoes WhatTakeDoes(const sim::ItemTake& take, const std::uint32_t hp, const std::uint32_t maximumHp, const BodyEffects& effects) {
    return {.heals = take.hp && hp < maximumHp,
            .cures = std::any_of(effects.list.begin(), effects.list.end(), [&](const BodyEffect& on) { return Cures(take, on); }),
            .gives = !take.gives.empty()};
}

std::optional<ItemRefusal> JudgeUse(const UseAsked& asked) {
    const bool alive = asked.combat.life == sim::LifeState::Alive;
    if (const auto refused = JudgeAction({.action = PlayerAction::Use, .rules = asked.rules, .playing = asked.playing, .alive = alive, .item = asked.item})) return refused;
    if (asked.item == nullptr) return ItemRefusal::OutOfReach;
    if (asked.count == 0) return ItemRefusal::Gone;
    const sim::ItemTake* take = TakeOf(asked.rules, asked.item->definition);
    if (take == nullptr) return ItemRefusal::UseDoesNothing;
    if (!HandsFree(asked.hand, asked.use, asked.now)) return ItemRefusal::HandsBusy;
    if (!WhatTakeDoes(*take, asked.combat.hp, asked.maximumHp, asked.effects).Any()) return ItemRefusal::UseDoesNothing;
    return std::nullopt;
}

void RegisterUseItems(GYO::Engine::Orchestration::WorldSetup& setup) {
    A::AuthorityEntry(setup).Component<ItemUse>("ItemUse");
    // Everyone's is seen: a body's pose, and so its hit shapes, are the same at both ends.
    if (Networked(setup)) N::NetEntry(setup).Replicate<ItemUse>("ItemUse", ItemUseCodec());
    setup.Registrar().AddSystem<&UseItems>(
        FixedSystem(std::string(UseItemsSystem::kName), std::string(O::DefaultSchedules::update), {UseWeaponsSystem{}}, false));
}

} // namespace object_fps_pvp::world
