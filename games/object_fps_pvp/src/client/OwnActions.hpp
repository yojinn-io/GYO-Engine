#pragma once

#include "object_fps_pvp/world/PlayerActions.hpp"

#include <optional>

namespace object_fps_pvp::client {

// Why the own player may not do the action now, by the rules the authority asks (world::JudgeAction): for what the screen
// offers and says before anything is asked. What is done the authority still judges. Asked only of a living player: the dead
// look at nothing, and no page shows them their items.
[[nodiscard]] inline std::optional<world::ItemRefusal> OwnRefusal(const world::PlayerAction action, const world::GameRules& rules, const bool playing,
                                                                  const world::Item* item) {
    return world::JudgeAction({.action = action, .rules = rules, .playing = playing, .alive = true, .item = item});
}

} // namespace object_fps_pvp::client
