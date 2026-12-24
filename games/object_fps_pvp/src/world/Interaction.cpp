#include "object_fps_pvp/world/Interaction.hpp"

#include "object_fps_pvp/world/ContentHash.hpp"
#include "object_fps_pvp/world/Sight.hpp"

#include "engine/authority/Registrations.hpp"
#include "engine/net/NetModule.hpp"
#include "engine/net/Replication.hpp"
#include "engine/physics_3d/SpatialQuery.hpp"
#include "engine/world_time/TimeTypes.hpp"

#include <algorithm>
#include <string>

namespace object_fps_pvp::world {

namespace A = GYO::Engine::Authority;
namespace Base = GYO::Engine::Base;
namespace N = GYO::Engine::Net;
namespace P = GYO::Engine::Physics3d;
namespace WT = GYO::Engine::WorldTime;

void HashValue(K::Hasher& h, const InteractionReach& v) { HashValue(h, v.metres); }

Base::Result<std::optional<K::EntityId>, P::Physics3dError> FindInteraction(const Colliders& colliders, const K::Query<K::Read<Interactable>>& targets,
                                                                          const Reaches& reaches, const GameRules& rules, const CharacterKindId kind,
                                                                          const PlayerBody& body) {
    const float defaultReach = rules.tables.interaction.reach;
    // As far as the farthest reach (only the rules' when no target carries its own).
    float farthest = defaultReach;
    for (const K::EntityId id : reaches.Entities()) farthest = std::max(farthest, reaches.Get<InteractionReach>(id)->metres);
    const Math::Ray ray = ViewRay(KindOf(rules, kind).bodySize, body);
    auto hit = P::CastRay(colliders, ray, farthest);
    if (!hit) return Base::Err(std::move(hit).error());
    if (!*hit) return std::optional<K::EntityId>{};
    const std::optional<float> floor = FloorAlong(rules, ray);
    if (floor && *floor < (*hit)->hit.t) return std::optional<K::EntityId>{};
    const K::EntityId met = (*hit)->entity;
    if (!targets.Contains(met)) return std::optional<K::EntityId>{};
    const InteractionReach* own = reaches.Get<InteractionReach>(met);
    if ((*hit)->hit.t > (own != nullptr ? own->metres : defaultReach)) return std::optional<K::EntityId>{};
    return std::optional<K::EntityId>{met};
}

namespace {

// Match and Local World, FixedUpdate/PostUpdate after RespawnPlayers: each living player that pressed E, or asked to pick
// up, at this playable step, in ascending EntityId order, does so to what its view finds (FindInteraction).
K::SystemResult JudgeInteractions(K::Query<K::Read<PlayerBody>, K::Read<PlayerCombat>, K::Read<PlayerInput>, K::Read<CharacterKindId>> players,
                                  K::Query<K::Read<Interactable>> targets, Reaches reaches, Colliders colliders, K::Res<GameRules> rules,
                                  K::Res<MatchInfo> info,
                                  K::Res<WT::Tick> tick, K::MessageWriter<Interacted> interacted, K::MessageWriter<PickUpAsked> pickUps) {
    const std::uint64_t now = tick->value;
    for (const K::EntityId actor : players.Entities()) {
        const PlayerInput input = Playable(*players.Get<PlayerInput>(actor), *info, now);
        const bool uses = input.Pressed(kPressInteract);
        const bool picksUp = input.Pressed(kPressPickUp);
        if (!uses && !picksUp) continue;
        if (players.Get<PlayerCombat>(actor)->life != sim::LifeState::Alive) continue;
        auto found = FindInteraction(colliders, targets, reaches, *rules, *players.Get<CharacterKindId>(actor), *players.Get<PlayerBody>(actor));
        if (!found) {
            return Base::Err(K::KernelError(K::KernelErrorCode::SystemFailed, "object_fps_pvp: an interaction's ray failed: " + found.error().message));
        }
        if (!*found) continue;
        if (uses) interacted.Send(Interacted{actor, **found, now});
        if (picksUp) pickUps.Send(PickUpAsked{actor, **found, now});
    }
    return {};
}

} // namespace

void RegisterInteraction(O::WorldSetup& setup) {
    K::Registrar& r = setup.Registrar();
    r.Component<Interactable>({.name = "Interactable"});
    r.Component<InteractionReach>({.name = "InteractionReach"});
    A::AuthorityEntry(setup).Message<Interacted>("Interacted");
    r.AddSystem<&JudgeInteractions>(FixedSystem(std::string(JudgeInteractionsSystem::kName), std::string(O::DefaultSchedules::postUpdate), {RespawnPlayersSystem{}}, Networked(setup)));
}

} // namespace object_fps_pvp::world
