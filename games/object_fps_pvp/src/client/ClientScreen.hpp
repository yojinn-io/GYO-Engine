#pragma once

// Frame World: what the game screen shows with (the presentation's content), read by the Systems that draw and sound.

#include "object_fps_pvp/client/ClientWorld.hpp"

#include <memory>

namespace object_fps_pvp::client {

struct ClientScreen final {
    static constexpr bool kInSummary = false;
    std::shared_ptr<const PresentationContent> presentation;
};

} // namespace object_fps_pvp::client
