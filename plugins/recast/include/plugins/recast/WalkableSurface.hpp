#pragma once

#include <cstdint>
#include <functional>
#include <span>
#include <vector>

#include "engine/base/Error.hpp"
#include "engine/base/Result.hpp"
#include "engine/math/linear/VecInt.hpp"

// Where a body can stand among solid boxes, as convex polygons (docs/architecture/target/v2/navigation.zh-Hant.md, "The
// Recast Plugin"). For tools: it runs once while baking, never in a game.
//
// Everything is in whole cells: x and z count one length, y (up) another, and the caller chooses both.

namespace GYO::Plugins::Recast {

namespace Base = GYO::Engine::Base;
namespace Math = GYO::Engine::Math;

enum class RecastErrorCode : std::uint8_t {
    // A size or a box outside what BuildWalkableSurface takes.
    InvalidRequest = 1,
    // Recast gave up (message is its own), or gave a polygon that is not convex.
    BuildFailed,
};

[[nodiscard]] constexpr const char* ToString(const RecastErrorCode code) noexcept {
    switch (code) {
    case RecastErrorCode::InvalidRequest: return "InvalidRequest";
    case RecastErrorCode::BuildFailed: return "BuildFailed";
    }
    return "Unknown";
}

using RecastError = Base::Error<RecastErrorCode>;
static_assert(Base::CodedError<RecastError>);

template <class T>
using RecastResult = Base::Result<T, RecastError>;

inline constexpr std::int32_t kMaxSurfaceSide = 4096;
inline constexpr std::int32_t kMaxSurfaceHeight = 8190;

// The cells from minimum up to, not including, maximum.
struct CellBox final {
    Math::Vec3i minimum{};
    Math::Vec3i maximum{};
};

struct WalkableBody final {
    // Kept free sideways of walls and drops, in cells.
    std::int32_t radius = 0;
    // Kept free above the floor.
    std::int32_t height = 0;
    // The largest difference between the floors of two cells side by side that still counts as connected.
    std::int32_t maxStep = 0;
};

struct WalkableRequest final {
    // At most kMaxSurfaceSide cells in x and z and kMaxSurfaceHeight in y. Outside it there is nothing to stand on.
    CellBox volume;
    // Not empty, each within volume. Every top face is a floor.
    std::span<const CellBox> solids;
    WalkableBody body;
    // Asked for every cell the body's radius left, with the floor as y; a cell it refuses is not walkable. Empty:
    // every one is kept.
    std::function<bool(Math::Vec3i cell)> keeps;
};

struct WalkableSurface final {
    // Cell corners; y is a floor's height near by.
    std::vector<Math::Vec3i> vertices;
    // Together exactly the cells that were kept, no more and no less, but for a cell with none connected beside it, which
    // is left out. Each is convex, of 3 to 6 vertices, its signed area in (x, z) positive. Two that touch share a whole
    // side: one's (a, b) is the other's (b, a). Empty when the body can stand nowhere.
    std::vector<std::vector<std::uint32_t>> polygons;
};

[[nodiscard]] RecastResult<WalkableSurface> BuildWalkableSurface(const WalkableRequest& request);

} // namespace GYO::Plugins::Recast
