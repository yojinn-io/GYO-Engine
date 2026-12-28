#include "object_fps_pvp/world/UseItems.hpp"

#include "object_fps_pvp/world/Effects.hpp"
#include "object_fps_pvp/world/FinalStats.hpp"
#include "object_fps_pvp/world/GameSystems.hpp"
#include "object_fps_pvp/world/ItemTree.hpp"
#include "object_fps_pvp/world/PlayerActions.hpp"
#include "world/Wielding.hpp"

#include "engine/authority/Registrations.hpp"
#include "engine/net/NetModule.hpp"
#include "engine/net/Replication.hpp"
#include "engine/world_time/TimeTypes.hpp"

#include <algorithm>
#include <string>

namespace object_fps_pvp::world {

namespace A = GYO::Engine::Authority;
namespace N = GYO::Engine::Net;
namespace WT = GYO::Engine::WorldTime;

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
    for (const sim::GivenEffect& given : take.gives) {
        GiveEffect(body.Get(), combat.Read(), given.effect.effect, now, given.seconds ? now + sim::TicksFor(*given.seconds, step) : 0);
    }
}

// Both ends (the Client predicts its own player): a use that is over does what its item does, one of the stack used up;
// one whose item its player carries no more, or none of it is left, ends for nothing. Either way the weapon in hand
// is taken out from now. The dead use nothing.
K::SystemResult UseItems(K::Query<K::Read<PlayerInput>, K::Read<CharacterKindId>, K::Write<PlayerCombat>, K::Write<BodyEffects>, K::Write<ItemUse>, K::Write<ActiveItem>> players,
                         HeldQuery held, ItemQuery items, K::Query<K::Write<Stack>> stacks, K::Res<GameRules> rules, K::Res<WT::Tick> tick,
                         K::Res<WT::ActiveTime> time) {
    const std::uint64_t now = tick->value;
    const auto step = static_cast<std::uint64_t>(time->delta);
    players.ForEach([&](const K::EntityId id, const PlayerInput&, const CharacterKindId& kind, K::Mut<PlayerCombat> combat, K::Mut<BodyEffects> body,
                        K::Mut<ItemUse> cell, K::Mut<ActiveItem> hand) {
        const ItemUse use = cell.Read();
        if (!use.Using()) return;
        if (combat.Read().life != sim::LifeState::Alive) {
            cell.Get() = ItemUse{};
            return;
        }
        const sim::ItemTake* take = TakeOf(*rules, use.definition);
        const Stack* stack = ItemTree::RootOf(items, use.item) == id ? stacks.Get<Stack>(use.item) : nullptr;
        const bool there = take != nullptr && stack != nullptr && stack->count > 0;
        if (there && now < use.endTick) return;
        if (there) {
            --stacks.GetMut<Stack>(use.item)->count;
            Take(*take, combat, body, FinalCharacterStats(ViewOf(*rules, items), id, kind).maximumHp, now, step);
        }
        cell.Get() = ItemUse{};
        const std::uint32_t slot = hand.Read().slot;
        if (const std::optional<Wielded> weapon = WeaponInSlot(*rules, held, items, id, slot)) TakeOut(hand.Get(), slot, *weapon, now, step);
    });
    return {};
}

} // namespace

const sim::ItemTake* TakeOf(const GameRules& rules, const std::uint32_t definition) {
    if (definition >= rules.items.size() || !rules.items[definition].take) return nullptr;
    return &*rules.items[definition].take;
}

std::optional<ItemRefusal> JudgeUse(const UseAsked& asked) {
    const bool alive = asked.combat.life == sim::LifeState::Alive;
    if (const auto refused = JudgeAction({.action = PlayerAction::Use, .rules = asked.rules, .playing = asked.playing, .alive = alive, .item = asked.item})) return refused;
    if (asked.item == nullptr) return ItemRefusal::OutOfReach;
    if (asked.count == 0) return ItemRefusal::Gone;
    const sim::ItemTake* take = TakeOf(asked.rules, asked.item->definition);
    if (take == nullptr) return ItemRefusal::UseDoesNothing;
    if (asked.use.Using() || !asked.hand.Ready(asked.now)) return ItemRefusal::HandsBusy;
    const bool heals = take->hp && asked.combat.hp < asked.maximumHp;
    const bool cures = std::any_of(asked.effects.list.begin(), asked.effects.list.end(), [&](const BodyEffect& on) { return Cures(*take, on); });
    if (!heals && !cures && take->gives.empty()) return ItemRefusal::UseDoesNothing;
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
