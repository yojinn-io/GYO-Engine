#pragma once

// What the Client shows of the corpses for a search (inventory-i4-corpse-search declaration 4.5): the Sim World's
// picture carries each corpse with whether the own player searches it (CorpseSnapshot); the Frame World puts each on the
// entity of the same id (the character drawn lying there: PoseCharacters), and PromptCorpses writes the focus card when
// the focus is one: what the interaction key would do (search it, or nothing while it is searched).

#include "client/ClientExchange.hpp"

#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"

#include <string_view>
#include <vector>

namespace object_fps_pvp::client {

// Frame World: a corpse as shown (whether the own player searches it, for the prompt).
struct ShownCorpse final {
    static constexpr bool kInSummary = false;
    bool searching = false;
    friend bool operator==(const ShownCorpse&, const ShownCorpse&) = default;
};

// Of the Sim (or Solo) World, for its picture: every entity with a Corpse, by ascending id.
[[nodiscard]] std::vector<CorpseSnapshot> CorpsesOf(K::World& world);

// Frame World, the exchange in: each corpse of the picture on the entity of its id (its Corpse and ShownCorpse, each
// written only when it changed); one no longer in it goes.
void ApplyCorpses(K::World& world, const WorldSnapshot& snapshot);

// Frame World: the types (in every screen, with the other Frame types) and the prompt's System (the game screen).
void RegisterCorpseViewTypes(O::WorldSetup& setup);
void BuildCorpseView(O::WorldSetup& setup);

// PromptCorpses as an order target (ShowFocusCard runs after it).
struct PromptCorpsesSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.PromptCorpses";
};

} // namespace object_fps_pvp::client
