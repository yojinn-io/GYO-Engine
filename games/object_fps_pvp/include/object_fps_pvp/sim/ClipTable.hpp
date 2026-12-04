#pragma once

// The clips a set of the character's animation gives its roles, as the files name them (pure data: no model types):
// the character's own set (sim/PlayerAnimation.hpp ParseAnimationSet) and a weapon's third-person table
// (sim/WeaponRules.hpp). Which roles there are, and which a weapon may give, is the character's
// (character/CharacterRig.hpp).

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
// A weapon's third-person table (weapon.json's third_person): the roles it plays with clips of its own, and the span of
// its shot's upper-body action (none: the presentation's shot_seconds).
struct ThirdPersonTable final {
    std::vector<RoleClips> roles;
    std::optional<double> shotSeconds;
    friend bool operator==(const ThirdPersonTable&, const ThirdPersonTable&) = default;
};

} // namespace object_fps_pvp::sim
