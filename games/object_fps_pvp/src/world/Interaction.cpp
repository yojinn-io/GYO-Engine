#include "object_fps_pvp/world/Interaction.hpp"

#include "object_fps_pvp/world/Sight.hpp"

#include "data/JsonFields.hpp"
#include "object_fps_pvp/world/ContentHash.hpp"

#include "engine/authority/Registrations.hpp"
#include "engine/net/NetModule.hpp"
#include "engine/net/Replication.hpp"
#include "engine/physics_3d/SpatialQuery.hpp"
#include "engine/world_time/TimeTypes.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>

namespace object_fps_pvp::world {

namespace A = GYO::Engine::Authority;
namespace Base = GYO::Engine::Base;
namespace N = GYO::Engine::Net;
namespace P = GYO::Engine::Physics3d;
namespace WT = GYO::Engine::WorldTime;

void HashValue(K::Hasher&, const Interactable&) {}
void HashValue(K::Hasher& h, const InteractionRules& v) { HashValue(h, v.reach); }
void HashValue(K::Hasher& h, const InteractionReach& v) { HashValue(h, v.metres); }

Base::Result<std::optional<K::EntityId>, P::Physics3dError> FindInteraction(const Colliders& colliders, const K::Query<K::Read<Interactable>>& targets,
                                                                          const Reaches& reaches, const GameRules& rules, const PlayerBody& body,
                                                                          const float defaultReach) {
    // As far as the farthest reach (only the mode's when no target carries its own).
    float farthest = defaultReach;
    for (const K::EntityId id : reaches.Entities()) farthest = std::max(farthest, reaches.Get<InteractionReach>(id)->metres);
    const Math::Ray ray = ViewRay(rules, body);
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

// Match and Local World, FixedUpdate/PostUpdate after RespawnPlayers: each living player that pressed E at this
// playable step, in ascending EntityId order, uses what its view finds (FindInteraction).
K::SystemResult JudgeInteractions(K::Query<K::Read<PlayerBody>, K::Read<PlayerCombat>, K::Read<PlayerInput>> players,
                                  K::Query<K::Read<Interactable>> targets, Reaches reaches, Colliders colliders, K::Res<GameRules> rules,
                                  K::Res<MatchInfo> info,
                                  K::Res<InteractionRules> reach, K::Res<WT::Tick> tick, K::MessageWriter<Interacted> interacted) {
    const std::uint64_t now = tick->value;
    for (const K::EntityId actor : players.Entities()) {
        if (!Playable(*players.Get<PlayerInput>(actor), *info, now).Pressed(kPressInteract)) continue;
        if (players.Get<PlayerCombat>(actor)->life != sim::LifeState::Alive) continue;
        auto found = FindInteraction(colliders, targets, reaches, *rules, *players.Get<PlayerBody>(actor), reach->reach);
        if (!found) {
            return Base::Err(K::KernelError(K::KernelErrorCode::SystemFailed, "object_fps_pvp: an interaction's ray failed: " + found.error().message));
        }
        if (*found) interacted.Send(Interacted{actor, **found, now});
    }
    return {};
}

// The mode's block: {} or {"reach": metres}. Put at every end of a World that plays it (a set that is off has no
// InteractionRules anywhere).
std::optional<SetData> ReadInteraction(const GYO::Engine::Json::ObjectView& block, std::string& error) {
    InteractionRules rules;
    try {
        data::OnlyMembers(block, {"reach"}, "the interaction set");
        if (data::HasMember(block, "reach")) rules.reach = static_cast<float>(data::Number(data::Member(block, "reach"), "reach"));
    } catch (const std::runtime_error& failure) {
        error = failure.what();
        return std::nullopt;
    }
    if (!std::isfinite(rules.reach) || rules.reach <= 0.0F) {
        error = "reach is not a positive number of metres";
        return std::nullopt;
    }
    K::Hasher h;
    HashValue(h, std::string("gyo.object_fps_pvp.interaction/1"));
    HashValue(h, rules);
    return SetData{Digest64(h), [rules](K::World& world) { world.SetResource(rules); }};
}

} // namespace

GameplaySet InteractionSet() {
    GameplaySet set;
    set.name = kInteractionSet;
    set.build = [](O::WorldSetup& setup) {
        K::Registrar& r = setup.Registrar();
        r.Component<Interactable>({.name = "Interactable"});
        r.Component<InteractionReach>({.name = "InteractionReach"});
        r.Resource<InteractionRules>({.name = "InteractionRules"});
        A::AuthorityEntry(setup).Message<Interacted>("Interacted");
        r.AddSystem<&JudgeInteractions>(GameplaySetSystem(
            setup, kInteractionSet, kJudgeInteractions,
            {.schedule = O::DefaultSchedules::fixed, .stage = O::DefaultSchedules::postUpdate, .after = {kRespawnPlayers}, .authority = true}));
    };
    set.readMode = &ReadInteraction;
    return set;
}

} // namespace object_fps_pvp::world
