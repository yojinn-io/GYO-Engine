#pragma once

#include <cstdint>

#include "engine/base/Error.hpp"
#include "engine/base/Result.hpp"

namespace GYO::Engine::Navigation {

enum class NavigationErrorCode : std::uint8_t {
    // The text is not a gyo.nav_mesh this version reads (an index of another version included).
    InvalidNavMesh = 1,
    // A tile breaks its contract, or is not the one the index names.
    InvalidNavTile,
    // A coordinate or an option is not finite, or outside what the query takes.
    InvalidQuery,
    // No walkable point within reach of the start.
    StartNotWalkable,
    // No walkable point within reach of the goal.
    GoalNotWalkable,
};

[[nodiscard]] constexpr const char* ToString(const NavigationErrorCode code) noexcept {
    switch (code) {
    case NavigationErrorCode::InvalidNavMesh: return "InvalidNavMesh";
    case NavigationErrorCode::InvalidNavTile: return "InvalidNavTile";
    case NavigationErrorCode::InvalidQuery: return "InvalidQuery";
    case NavigationErrorCode::StartNotWalkable: return "StartNotWalkable";
    case NavigationErrorCode::GoalNotWalkable: return "GoalNotWalkable";
    }
    return "Unknown";
}

// For a text, message names the rule (N1 to N7, T1 to T7) and what broke it, and detail is the path of the offending
// value (for example "polygons[3][1]"), empty for the whole text.
using NavigationError = Base::Error<NavigationErrorCode>;
static_assert(Base::CodedError<NavigationError>);

template <class T>
using NavigationResult = Base::Result<T, NavigationError>;

} // namespace GYO::Engine::Navigation
