#pragma once

// The clips a set of animation gives its roles, as the files name them (pure data: no model types): the character's own
// set (sim/PlayerAnimation.hpp ParseAnimationSet) and the first person's. Which roles there are is the reader's.

#include <optional>
#include <string>
#include <vector>

namespace object_fps_pvp::sim {

// One clip of an animation library: the library's catalog id and the clip's name in it.
struct ClipRef final {
    std::string model;
    std::string clip;
    friend bool operator==(const ClipRef&, const ClipRef&) = default;
};
// The clips a set gives one role (one or more; a shot plays the one AnimationInput::shotClip picks), by the role's name.
struct RoleClips final {
    std::string role;
    std::vector<ClipRef> clips;
    friend bool operator==(const RoleClips&, const RoleClips&) = default;
};
} // namespace object_fps_pvp::sim
