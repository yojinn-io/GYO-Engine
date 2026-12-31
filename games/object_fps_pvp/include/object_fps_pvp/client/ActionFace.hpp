#pragma once

// What the interaction key does at a thing now, as the player is told it (action-face declaration 2.1): the line said at
// it, what the key opens (a page, a way out), whether holding it picks the thing up. The thing says it (FaceOf), and what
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

// What the key opens: a kind of page, or the way out; not a kind of thing.
struct OpensNothing final {};
// The inventory at what is searched, once the Match does; not always the thing looked at (world/Bindings.hpp).
struct OpensContainer final {
    GYO::Kernel::EntityId container = 0;
};
struct OpensTalk final {
    std::string merchant;  // its id in the merchants' data
};
struct OpensStash final {};
struct OpensQuests final {};
struct OpensWayOut final {};  // no page of its own: Tab opens none until the authority has answered
using Opens = std::variant<OpensNothing, OpensContainer, OpensTalk, OpensStash, OpensQuests, OpensWayOut>;

// The key held picks the thing up, tapped it does what Opens says (present::InteractHold tells the two apart).
struct HoldToPickUp final {
    bool fits = false;  // whether it could be picked up now
};

// An item's name, its count (none: not a stack), and whether it is known to hold others.
struct NamedCount final {
    std::string name;
    std::optional<std::uint32_t> count;
    bool holds = false;
};

struct ActionFace final {
    // None: nothing is said. What the key does, or with keyWorks false why it does nothing (said without the key). Its
    // text is the Frame World's (ui/lines.json).
    std::optional<present::UiLine> line{};
    bool keyWorks = true;
    std::vector<present::Filled> values{};  // the line's placeholders
    std::optional<NamedCount> about{};      // the thing's own name, over the line
    Opens opens{};
    std::optional<HoldToPickUp> hold{};  // said under the line; none: a hold is as a tap
};

// What using the thing does, said by the things that do it: each it is bound to (world::ActsOf; the thing itself when
// nothing is written) is asked for its action. Of several, the one that opens something, or else the first with a line:
// the prompt has room for one. nullopt: no kind knows it, or it is bound to nothing. Another kind of thing adds its
// function to the list. A kind's nullopt says "not one of mine" and lets the next be asked; one of its own it cannot
// answer for now is a face without a line, so that no other kind answers in its place.
[[nodiscard]] std::optional<ActionFace> FaceOf(GYO::Kernel::World& world, GYO::Kernel::EntityId id);

// A deploy gate's, under the team rule's departure rules: the key sets off, and, when the players set off together, how
// many of those there have (cutscene product-deploy-shot U7 A: each sets off alone, and the count would say to wait).
// sent: the gate's count, nullptr while the Match does not send it: nothing is said, and it is a way out all the same.
// alone: a single player come from a multiplayer game, told it goes without the others (pvp-extraction-loop declaration 2.4).
[[nodiscard]] ActionFace DeployAction(const world::DeployState* sent, const sim::DepartureRules& departure, bool alone);

} // namespace object_fps_pvp::client
