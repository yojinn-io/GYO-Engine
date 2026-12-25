#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <utility>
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
    // Recast gave up (message is its own), or did not turn the cells into polygons that are them.
    BuildFailed,
};

[[nodiscard]] constexpr const char* ToString(const RecastErrorCode code) noexcept {
    switch (code) {
    case RecastErrorCode::InvalidRequest: return "InvalidRequest";
    case RecastErrorCode::BuildFailed: return "BuildFailed";
    }
    return "Unknown";
}

inline constexpr std::int32_t kMaxSurfaceSide = 4096;
inline constexpr std::int32_t kMaxSurfaceHeight = 8190;
// A body's height and step together: Recast keeps the room above a floor in 8 bits.
inline constexpr std::int32_t kMaxBodyHeight = 255;

// Whether Recast has numbers for this many floors, in all and in one column of cells: it keeps them in 24 and 8 bits and
// does not look, so past them it would read another cell's floors.
[[nodiscard]] constexpr bool FloorsFit(const std::int64_t all, const std::int64_t inOneColumn) noexcept {
    return all <= (std::int64_t{1} << 24) && inOneColumn <= 255;
}

// The cells from minimum up to, not including, maximum.
struct CellBox final {
    Math::Vec3i minimum{};
    Math::Vec3i maximum{};
};

struct RecastError final {
    RecastErrorCode code;
    std::string message;
    std::string detail;
    // The cells it is about, for whoever has to change what stands there; none when it is not about a place.
    std::optional<CellBox> where;

    RecastError(const RecastErrorCode errorCode, std::string errorMessage, std::string errorDetail = {},
                std::optional<CellBox> errorWhere = std::nullopt)
        : code(errorCode), message(std::move(errorMessage)), detail(std::move(errorDetail)), where(std::move(errorWhere)) {}
};
static_assert(Base::CodedError<RecastError>);

template <class T>
using RecastResult = Base::Result<T, RecastError>;

struct WalkableBody final {
    // Kept free sideways of walls and drops, in cells.
    std::int32_t radius = 0;
    // Kept free above the floor. With maxStep at most kMaxBodyHeight.
    std::int32_t height = 0;
    // The largest difference between the floors of two cells side by side that still counts as connected.
    std::int32_t maxStep = 0;
};

struct WalkableRequest final {
    // At most kMaxSurfaceSide cells in x and z and kMaxSurfaceHeight in y. Outside it there is nothing to stand on.
    CellBox volume;
    // Not empty, each within volume. Every top face is a floor; the floors have to fit (FloorsFit).
    std::span<const CellBox> solids;
    WalkableBody body;
    // Asked for every cell the body's radius left, with the floor as y; a cell it refuses is not walkable. Empty:
    // every one is kept.
    std::function<bool(Math::Vec3i cell)> keeps;
    // Whether a column of cells (x, z) is part of this surface. The cells kept in the others are only where it goes on
    // (WalkableSurface::exits): a floor too large for one surface is cut into several, each asked for with enough of the
    // solids round it that both sides of a line keep the same cells. Empty: every one is.
    std::function<bool(Math::Vec2i column)> owns = {};
};

// A cell that was kept, with its floor as y.
struct WalkableCell final {
    Math::Vec3i at{};
    std::uint32_t region = 0;
};

// From a cell of a surface to a connected one beside it in a column that is not part of it.
struct WalkableExit final {
    Math::Vec3i from{};
    std::uint32_t region = 0;
    Math::Vec3i to{};
};

struct WalkableSurface final {
    // Cell corners; y is a floor's height near by.
    std::vector<Math::Vec3i> vertices;
    // Together the cells that were kept, and never one that was not. Left out are a cell with none connected beside it, of
    // this surface or another's, and, seldom, a single cell between others that Recast joined to none of them. Each is convex, of 3 to 6 vertices, its
    // signed area in (x, z) positive. Two are neighbours by a whole side: one's (a, b) is the other's (b, a). Wherever two
    // cells are connected, the polygons over them are the same one or neighbours by the side between the cells. Empty when the
    // body can stand nowhere.
    std::vector<std::vector<std::uint32_t>> polygons;
    // The region each polygon is a part of. Together a region's polygons are its cells.
    std::vector<std::uint32_t> regions;
    // Every cell that was kept, also the single ones the polygons leave out, which are a region without a polygon. A region
    // has one cell at most in a column, so a polygon's floors are the cells of its region under it.
    std::vector<WalkableCell> cells;
    // Every one there is. Their cells have a polygon each, a single one too.
    std::vector<WalkableExit> exits;
    // Why Recast's usual (watershed) regions did not give the cells, when they did not: the surface is then of monotone
    // regions, whose polygons are long and thin, so paths over them can be longer and heights between corners further off.
    std::optional<RecastError> watershedRefused;
};

[[nodiscard]] RecastResult<WalkableSurface> BuildWalkableSurface(const WalkableRequest& request);

} // namespace GYO::Plugins::Recast
