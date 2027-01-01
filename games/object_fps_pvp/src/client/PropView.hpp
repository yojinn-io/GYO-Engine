#pragma once

// What the Client shows of a scene's props (world/Props.hpp): each one's model where the scene stands it. They neither
// move nor change, and both ends have them from the same scene, so the Sim World's picture says nothing of them: they are
// asked for in the game screen's prepare, and put once each model is there.
//
//   prepare      PrepareProps   the models asked for, with the game's other assets
//   Main/Update  ShowProps      an entity for each mesh of a prop whose model is loaded; one that failed is not drawn

#include "object_fps_pvp/world/Props.hpp"

#include "engine/asset/Handle.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/model/ModelData.hpp"
#include "engine/orchestration/Orchestration.hpp"

#include <map>
#include <string>
#include <vector>

namespace object_fps_pvp::client {

// Frame World: the scene's props by the model each is drawn as (a Resource). What waits for the game's assets waits for
// the models.
struct PropsToShow final {
    static constexpr bool kInSummary = false;
    struct Of final {
        GYO::Engine::Asset::Handle<GYO::Engine::Model::ModelData> model;
        std::vector<world::PlacedProp> props; // empty once they are put
    };
    std::map<std::string, Of> byModel;
};

// Frame World: one mesh of a prop's model as drawn.
struct ShownProp final {
    static constexpr bool kInSummary = false;
    GYO::Kernel::EntityId prop = 0;
};

// The types (in every screen, with the other Frame types); and the game screen's System.
void RegisterPropViewTypes(GYO::Engine::Orchestration::WorldSetup& setup);
void BuildPropView(GYO::Engine::Orchestration::WorldSetup& setup);

// In the game screen's prepare, after PrepareSceneLight.
void PrepareProps(GYO::Kernel::World& world, const std::vector<world::PlacedProp>& props);

} // namespace object_fps_pvp::client
