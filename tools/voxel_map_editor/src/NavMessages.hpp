#pragma once

#include "voxel_map_editor/NavBake.hpp"

#include "engine/base/Error.hpp"
#include "plugins/recast/WalkableSurface.hpp"

#include <array>
#include <cstdio>
#include <string>
#include <string_view>
#include <utility>

// Private to the core: the parts of the navigation bake (Nav*.cpp) share how they name a place and a refusal, so the
// author reads one wording whichever part refuses.
namespace voxel_map_editor::NavParts {

namespace Base = GYO::Engine::Base;
namespace Math = GYO::Engine::Math;
namespace Nav = GYO::Engine::Navigation;
namespace Recast = GYO::Plugins::Recast;

inline std::string PointText(const Math::Vec3d& point) {
    std::array<char, 96> text{};
    std::snprintf(text.data(), text.size(), "(%.7g, %.7g, %.7g)", point.x, point.y, point.z);
    return text.data();
}

inline std::string TileName(const Nav::NavTileKey at) { return "tile (" + std::to_string(at.x) + ", " + std::to_string(at.z) + ")"; }

// " from (x, y, z) to (x, y, z)" in metres.
inline std::string RangeText(const Recast::CellBox& cells, const NavVoxel& voxel) {
    const auto metres = [&voxel](const Math::Vec3i at) { return PointText({at.x * voxel.size, at.y * voxel.height, at.z * voxel.size}); };
    return " from " + metres(cells.minimum) + " to " + metres(cells.maximum);
}

inline Error BakeRefused(std::string message, std::string detail = {}) {
    return Error::Make(ErrorCode::BuildRefused, std::move(message), std::move(detail));
}

template <class E>
Error Refused(const std::string_view what, const E& cause) {
    return Error::Make(ErrorCode::BuildRefused, std::string(what) + ": " + cause.message, Base::CauseDetail(cause));
}

} // namespace voxel_map_editor::NavParts
