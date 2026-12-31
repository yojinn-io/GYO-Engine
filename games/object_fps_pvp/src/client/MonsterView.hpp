#pragma once

// What the Client shows of the monsters (monster-body declaration 4.6): the Sim World's picture carries them
// (MonsterSnapshot); the Frame World keeps each on the entity of the same id and shows it on the other players'
// timeline (RemoteView), so a monster and the players around it are of one moment.

#include "client/ClientExchange.hpp"
#include "client/RemoteView.hpp"
#include "object_fps_pvp/client/Overhead.hpp"
#include "object_fps_pvp/character/CharacterRig.hpp"
#include "object_fps_pvp/world/MonsterParts.hpp"
#include "object_fps_pvp/world/MonsterPose.hpp"

#include "engine/kernel/Kernel.hpp"
#include "engine/math/geometry/Ray.hpp"
#include "engine/orchestration/Orchestration.hpp"

#include <vector>

namespace object_fps_pvp::client {

namespace O = GYO::Engine::Orchestration;

// Of the Sim (or Solo) World, for its picture: every monster, by ascending id.
[[nodiscard]] std::vector<MonsterSnapshot> MonstersOf(K::World& world);

// Frame World, the exchange in: each monster of the picture into its history; one no longer in it leaves when the
// timeline gets there.
void ApplyMonsters(K::World& world, const WorldSnapshot& snapshot);

// What a monster does at the own player's step, by the newest the Match confirmed of it (pvp-boss declaration 6.1). The Match
// judges a step by where the own player stood and shot in it: on the timeline the others are shown at, a blow would strike
// before it is seen to. An attack is told whole as it begins, so this is known ahead of what is confirmed.
[[nodiscard]] PW::ActMoment MomentNow(const RemoteView& remote, const ClientView& sim, K::EntityId monster);
// Where it stood then, from where the ground its attack covers is told. (Where it is shown, given, may still be behind: one
// that walked up to strike.) None known: as it is shown.
[[nodiscard]] const PW::MonsterBody& BodyNow(const RemoteView& remote, K::EntityId monster, const PW::MonsterBody& shown);
// When its look and its sounds tell what it does. One whose attack has landings, which are marked on the ground: MomentNow.
// Any other tells its attack by its body alone, on the timeline it is shown on (ShownTick), as where it stands is: act and
// health are those shown.
[[nodiscard]] PW::ActMoment MomentTold(const RemoteView& remote, const ClientView& sim, K::EntityId monster, const character::CharacterDefinition& kind,
                                       const PW::MonsterAct& act, const PW::MonsterHealth& health);
// The monster as this Client shows it, of its body, act and health as shown: what the Match judges a shot at it by.
[[nodiscard]] PW::SeenMonster SeenAs(const RemoteView& remote, const ClientView& sim, K::EntityId monster, const PW::MonsterBody& body,
                                     const PW::MonsterAct& act, const PW::MonsterHealth& health);
// The boxes a monster drawn as blocks stands as MomentNow: the ones a shot is judged by. Of a kind the content has no blocks
// for: none.
[[nodiscard]] std::vector<PW::PlacedPart> MonsterPartsNow(const character::CharacterDefinition& kind, const PW::MonsterBody& body,
                                                          const PW::ActMoment& moment);

// What a shot meets of the living monsters shown (world::StruckShapes); it passes the dead (JudgeShots). A System's parameters.
struct LivingMonsters final {
    using ParamFields = K::TypeList<K::Res<PW::GameRules>, K::Res<RemoteView>, K::Res<ClientView>,
                                    K::Query<K::Read<PW::CharacterKindId>, K::Read<PW::MonsterBody>, K::Read<PW::MonsterAct>, K::Read<PW::MonsterHealth>>>;
    K::Res<PW::GameRules> rules;
    K::Res<RemoteView> remote;
    K::Res<ClientView> sim;
    K::Query<K::Read<PW::CharacterKindId>, K::Read<PW::MonsterBody>, K::Read<PW::MonsterAct>, K::Read<PW::MonsterHealth>> monsters;

    // ray: only of those it may meet within range (none: of all).
    [[nodiscard]] std::vector<AimShape> Shapes(const GYO::Engine::Math::Ray* ray = nullptr, float range = 0.0F);
};

// The boxes lying as its corpse, of a kind drawn as blocks: fallen backwards, its feet at the corpse's place and its back on the floor, where
// the box the interaction meets lies (world::CorpseShapeOf).
[[nodiscard]] std::vector<character::HitShape> FallenShapes(const character::CharacterDefinition& kind, const PW::Corpse& corpse);

void RegisterMonsterViewTypes(O::WorldSetup& setup);
//   Main/PreUpdate  InterpolateMonsters   each monster's copy as of the timeline's tick (after InterpolateRemotes)
//   Main/Update     ShowMonsters          each monster drawn as its boxes (ui/block_bodies.json's looks), or on its model
//                                         (MonsterModelView.hpp); one that left a corpse lies as it from its death on, and
//                                         stands no more
//                   TagMonsterOverheads   a living one's health bar
void BuildMonsterView(O::WorldSetup& setup);

} // namespace object_fps_pvp::client
