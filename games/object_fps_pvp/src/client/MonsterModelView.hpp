#pragma once

// The monsters on models as the Client draws them (pvp-monster-model declaration 3.2 to 3.5): their model as large as its
// file has it, in the pose the Match judges a shot by (world::PoseMomentOf, character::PoseMonster), standing or lying as a
// corpse. What each is shown as is ShowMonsters' to say (MonsterView.hpp); a kind without a model is drawn there, as blocks.

#include "object_fps_pvp/character/CharacterDefinition.hpp"
#include "object_fps_pvp/present/BlockBodies.hpp"
#include "object_fps_pvp/world/MonsterPose.hpp"

#include "engine/asset/Handle.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/model/ModelData.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/transform/Transform.hpp"
#include "engine/world_asset/AssetRequests.hpp"

#include <cstdint>
#include <map>
#include <string_view>

namespace object_fps_pvp::client {

namespace PW = object_fps_pvp::world;

// One of them, or the corpse of one.
struct MonsterFigure final {
    std::uint32_t kind = 0;
    // What it is posed by.
    PW::SeenMonster seen{};
    GYO::Engine::Transform::Transform at{};
    present::BlockLook look = present::BlockLook::Whole;
};
// This frame's, by the entity each is of (ShowMonsters writes them).
struct MonsterFigures final {
    static constexpr bool kInSummary = false;
    std::map<GYO::Kernel::EntityId, MonsterFigure> figures;
};

// The store's copy of each kind's model, by the kind.
using MonsterModelHandles = std::map<std::uint32_t, GYO::Engine::Asset::Handle<GYO::Engine::Model::ModelData>>;
[[nodiscard]] MonsterModelHandles RequestMonsterModels(const character::CharacterTable& characters, const GYO::Engine::WorldAsset::AssetRequests& requests);
struct MonsterModels final {
    static constexpr bool kInSummary = false;
    MonsterModelHandles handles;
};

struct ShowMonstersSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.ShowMonsters";
};

void RegisterMonsterModelTypes(GYO::Engine::Orchestration::WorldSetup& setup);
//   Main/Update  ShowMonsterModels  after ShowMonsters: a mesh of its model an entity, posed, in its look's colours; one whose
//                                   model is not there is not drawn. A mesh goes with what it is of
void BuildMonsterModelView(GYO::Engine::Orchestration::WorldSetup& setup);

} // namespace object_fps_pvp::client
