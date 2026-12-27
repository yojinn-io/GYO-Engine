#pragma once

// What the interaction key does at a thing now, as the player is told it (action-face declaration 2.1): the line said at
// it, the page the key opens, whether it is a way out, whether it can be picked up. The thing says it (FaceOf), and what
// shows the prompt and what takes the key read this alone (src/client/FocusCardView.hpp), never what kind of thing it is.
//
// Asked of the Sim (or Solo) World, where the thing's components are, and of the one looked at only: nothing keeps a
// second copy of it that could be old.

#include "object_fps_pvp/present/UiLines.hpp"
#include "object_fps_pvp/sim/DepartureRules.hpp"

#include "engine/kernel/Kernel.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace object_fps_pvp::world {
struct DeployState;  // world/Fixtures.hpp
}

namespace object_fps_pvp::client {

// The page the key opens: a kind of page, not of thing.
struct OpensNothing final {};
struct OpensContainer final {};  // the inventory at the thing, once the Match searches it
struct OpensTalk final {
    std::string merchant;  // its id in the merchants' data
};
struct OpensStash final {};
using Opens = std::variant<OpensNothing, OpensContainer, OpensTalk, OpensStash>;

// An item's name and its count (none: not a stack).
struct NamedCount final {
    std::string name;
    std::optional<std::uint32_t> count;
};

struct ActionFace final {
    // None: nothing is said. Its text is the Frame World's (ui/lines.json), its {key} the interaction key's name.
    std::optional<present::UiLine> line{};
    std::vector<present::Filled> values{};  // the line's other placeholders
    std::optional<NamedCount> about{};      // the info line
    Opens opens{};
    bool leaves = false;         // a way out: Tab opens nothing until the authority has answered
    std::optional<bool> pickup{};  // a tap and a hold are told apart (present::InteractHold); whether it could be picked up now
};

// What the thing says of itself; nullopt: the key does nothing there. Another kind of thing adds its function to the list.
[[nodiscard]] std::optional<ActionFace> FaceOf(GYO::Kernel::World& world, GYO::Kernel::EntityId id);

// A deploy gate's, under the team rule's departure rules: the key sets off, and, when the players set off together, how
// many of those there have (cutscene product-deploy-shot U7 A: each sets off alone, and the count would say to wait).
// sent: the gate's count, nullptr while the Match does not send it: nothing is said, and it is a way out all the same.
// alone: a single player come from a multiplayer game, told it goes without the others (pvp-extraction-loop declaration 2.4).
[[nodiscard]] ActionFace DeployAction(const world::DeployState* sent, const sim::DepartureRules& departure, bool alone);

} // namespace object_fps_pvp::client
