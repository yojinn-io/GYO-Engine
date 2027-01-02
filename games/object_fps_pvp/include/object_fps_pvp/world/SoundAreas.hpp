#pragma once

// The boxes a scene places in which another ambience is heard than the map's: a house where the wind is low, a cave. They
// are not its Areas, which are the monsters': one drawn for what a house sounds like would keep a monster in it from
// knowing of anybody outside. As a placed sound, one puts nothing into a World, and its digest is the same whatever it writes.

#include "object_fps_pvp/data/Ambience.hpp"
#include "object_fps_pvp/world/Areas.hpp"
#include "object_fps_pvp/world/Scene.hpp"
#include "object_fps_pvp/world/SceneKinds.hpp"

#include "engine/math/linear/Vec3.hpp"

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace object_fps_pvp::world {

struct SoundArea final {
    std::uint32_t id = 0;  // the object's
    Area box;
    data::Ambience ambience;
};

inline constexpr const char* kSoundAreasKind = "sound_areas";
[[nodiscard]] SceneKind SoundAreasKind();
[[nodiscard]] std::vector<SoundArea> SoundAreasOf(const SceneContent& scene);

// The one an ear hears (nullptr: none, the map's own). They may lie in one another: of those it is in, the smallest (of
// two as large, the lower id's). The last one it heard still holds it a little way out, so that standing in a door does
// not go from one to the other and back.
[[nodiscard]] const SoundArea* SoundAreaAt(std::span<const SoundArea> areas, const Math::Vec3& ear, std::optional<std::uint32_t> last) noexcept;

} // namespace object_fps_pvp::world
