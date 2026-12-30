#pragma once

// What the Client shows of the monsters (monster-body declaration 4.6): the Sim World's picture carries them
// (MonsterSnapshot); the Frame World keeps each on the entity of the same id and shows it on the other players'
// timeline (RemoteView), so a monster and the players around it are of one moment.

#include "client/ClientExchange.hpp"
#include "client/RemoteView.hpp"
#include "object_fps_pvp/character/CharacterRig.hpp"

#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"

#include <vector>

namespace object_fps_pvp::client {

namespace O = GYO::Engine::Orchestration;

// Of the Sim (or Solo) World, for its picture: every monster, by ascending id.
[[nodiscard]] std::vector<MonsterSnapshot> MonstersOf(K::World& world);

// Frame World, the exchange in: each monster of the picture into its history; one no longer in it leaves when the
// timeline gets there.
void ApplyMonsters(K::World& world, const WorldSnapshot& snapshot);

// The shapes a monster stands as: the ones a shot is judged by.
[[nodiscard]] std::vector<character::HitShape> MonsterShapes(const character::CharacterDefinition& kind, const PW::MonsterBody& body);

// The same shapes lying as its corpse: fallen backwards, its feet at the corpse's place and its back on the floor, where
// the box the interaction meets lies (world::CorpseShapeOf).
[[nodiscard]] std::vector<character::HitShape> FallenShapes(const character::CharacterDefinition& kind, const PW::Corpse& corpse);

void RegisterMonsterViewTypes(O::WorldSetup& setup);
//   Main/PreUpdate  InterpolateMonsters   each monster's copy as of the timeline's tick (after InterpolateRemotes)
//   Main/Update     ShowMonsters          each monster drawn as its boxes (ui/block_bodies.json's looks); one that left a
//                                         corpse lies as it from its death on, and stands no more
//                   TagMonsterOverheads   a living one's health bar
void BuildMonsterView(O::WorldSetup& setup);

} // namespace object_fps_pvp::client
