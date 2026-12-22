#pragma once

// What the Client shows of a safehouse's fixtures (safehouse-phase1 declaration S1-J4): the Sim World's picture
// carries them (FixtureSnapshot); the Frame World puts each on the entity of the same id as a box of its colour where
// the scene stands it, and the focus card says what the interaction key would do: PromptDeploy at a deploy gate (how
// many of the players there have set off), PromptMerchants at a merchant (its talk: the merchant's pages, S3),
// PromptStash at a stash chest (the stash page, S4) and PromptExtract at an extraction point.

#include "client/ClientExchange.hpp"
#include "object_fps_pvp/present/UiLines.hpp"
#include "object_fps_pvp/sim/DepartureRules.hpp"

#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace object_fps_pvp::client {

// Frame World: a fixture as shown (what its picture says of it).
struct ShownFixture final {
    // Not in the World summary: the Frame World's copy of the picture, not simulation state.
    static constexpr bool kInSummary = false;

    FixtureSnapshot fixture;
};

// Of the Sim (or Solo) World, for its picture: every merchant, stash chest, deploy gate and extraction point, by ascending id; a gate's
// count only while the Match sends it (a World with net is told what it is not sending: net's NotReceiving).
[[nodiscard]] std::vector<FixtureSnapshot> FixturesOf(K::World& world);

// Frame World, the exchange in: each fixture of the picture on the entity of its id; one no longer in it goes.
void ApplyFixtures(K::World& world, const WorldSnapshot& snapshot);

// Frame World: the types (in every screen, with the other Frame types) and the prompt's System (the game screen).
void RegisterFixtureViewTypes(O::WorldSetup& setup);
void BuildFixtureView(O::WorldSetup& setup);

// PromptDeploy as an order target (ShowHud runs after it).
struct PromptDeploySystem final {
    static constexpr std::string_view kName = "object_fps_pvp.PromptDeploy";
};

// PromptMerchants as an order target (ShowHud runs after it): at a merchant, E opens its talk (the game screen's
// GamePage::Talk, ClientWorld.cpp OpenTalk).
struct PromptMerchantsSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.PromptMerchants";
};

// PromptStash as an order target (ShowHud runs after it): at a stash chest, E opens the stash page (the game screen's
// GamePage::Stash, ClientWorld.cpp OpenStash).
struct PromptStashSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.PromptStash";
};

// PromptExtract as an order target (ShowHud runs after it): at an extraction point, E ends the round (the World's own).
struct PromptExtractSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.PromptExtract";
};

// What the focus card's action says at a deploy gate under the team rule's departure rules: the interaction key sets
// off (prompt.deploy), and, when the players set off together, how many of the players there have
// (prompt.deploy.together; cutscene product-deploy-shot U7 A: each sets off alone, and the count would say to wait).
// alone: a single player come from a multiplayer game, told it goes without the others (prompt.deploy.alone;
// pvp-extraction-loop declaration 2.4). nullopt: the file does not write that line.
[[nodiscard]] std::optional<std::string> DeployPrompt(const present::UiLines& lines, const world::DeployState& state,
                                                      const sim::DepartureRules& departure, bool alone);

} // namespace object_fps_pvp::client
