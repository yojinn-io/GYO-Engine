#include "plugins/recast/WalkableSurface.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <Recast.h>

// The one place that knows Recast: its types and calls appear only in this directory (Design Invariant NV-5 of
// docs/architecture/target/v2/navigation.zh-Hant.md). The order of the calls is Recast's own, as in Godot's
// modules/navigation_3d/3d/nav_mesh_generator_3d.cpp:410-526, with the boxes put in as spans instead of triangles.

namespace GYO::Plugins::Recast {

namespace {

// Recast says why it failed in its log only. A warning is a failure too where the caller says so: cutting the polygons,
// Recast warns that an outline was not cut and goes on without it, but while tracing it also warns of what is no fault
// (an array growing).
class LastError final : public rcContext {
public:
    LastError() : rcContext(true) { enableTimer(false); }
    [[nodiscard]] const std::string& Text() const noexcept { return text_; }
    void WarningsAreFailures() noexcept { warnings_ = true; }
    // Whether a step was done: Recast also logs an error and still returns true (rcBuildCompactHeightfield, too many layers).
    [[nodiscard]] bool Did(const bool returned) const noexcept { return returned && text_.empty(); }

private:
    void doLog(const rcLogCategory category, const char* message, const int length) override {
        if (category == RC_LOG_ERROR || (warnings_ && category == RC_LOG_WARNING)) text_.assign(message, static_cast<std::size_t>(length));
    }
    std::string text_;
    bool warnings_ = false;
};

template <auto Free>
struct FreedBy final {
    template <class T>
    void operator()(T* value) const noexcept {
        Free(value);
    }
};

RecastError Invalid(std::string message) { return RecastError(RecastErrorCode::InvalidRequest, std::move(message)); }

RecastError Failed(const LastError& context, const char* step) {
    return RecastError(RecastErrorCode::BuildFailed, context.Text().empty() ? std::string("out of memory, or more than Recast has numbers for") : context.Text(), step);
}

bool Within(const CellBox& box, const CellBox& volume) {
    const auto axis = [](const std::int32_t low, const std::int32_t high, const std::int32_t from, const std::int32_t to) {
        return from <= low && low < high && high <= to;
    };
    return axis(box.minimum.x, box.maximum.x, volume.minimum.x, volume.maximum.x) &&
           axis(box.minimum.y, box.maximum.y, volume.minimum.y, volume.maximum.y) &&
           axis(box.minimum.z, box.maximum.z, volume.minimum.z, volume.maximum.z);
}

std::int64_t Turn(const Math::Vec3i a, const Math::Vec3i b, const Math::Vec3i c) {
    return std::int64_t{b.x - a.x} * (c.z - a.z) - std::int64_t{b.z - a.z} * (c.x - a.x);
}

// Calls visit(x, z, span) for every span.
template <class Visit>
void ForEachSpan(const rcCompactHeightfield& compact, const Visit& visit) {
    for (int z = 0; z < compact.height; ++z) {
        for (int x = 0; x < compact.width; ++x) {
            const rcCompactCell& cell = compact.cells[x + z * compact.width];
            for (std::uint32_t i = cell.index, stop = i + cell.count; i < stop; ++i) visit(x, z, i);
        }
    }
}

// The span connected to this one in one of Recast's four directions.
std::optional<std::uint32_t> Beside(const rcCompactHeightfield& compact, const int x, const int z, const std::uint32_t span,
                                    const int direction) {
    const int connection = rcGetCon(compact.spans[span], direction);
    if (connection == RC_NOT_CONNECTED) return std::nullopt;
    const int beside = x + rcGetDirOffsetX(direction) + (z + rcGetDirOffsetY(direction)) * compact.width;
    return compact.cells[beside].index + static_cast<std::uint32_t>(connection);
}

bool FloorsFit(const rcHeightfield& field) {
    std::int64_t all = 0;
    std::int64_t most = 0;
    for (std::int64_t column = 0; column < std::int64_t{field.width} * field.height; ++column) {
        std::int64_t floors = 0;
        for (const rcSpan* span = field.spans[column]; span != nullptr; span = span->next) floors += span->area == RC_NULL_AREA ? 0 : 1;
        all += floors;
        most = std::max(most, floors);
    }
    return Recast::FloorsFit(all, most);
}

// A walkable cell in no region. The watershed starts from the cells furthest from a border; where every cell is at one it
// makes no region at all and does not call that a failure.
std::optional<CellBox> WhereNoRegion(const rcCompactHeightfield& compact) {
    std::optional<CellBox> where;
    ForEachSpan(compact, [&](const int x, const int z, const std::uint32_t i) {
        if (where || compact.areas[i] == RC_NULL_AREA || compact.spans[i].reg != 0) return;
        const std::int32_t floor = compact.spans[i].y;
        where = CellBox{{x, floor, z}, {x + 1, floor + 1, z + 1}};
    });
    return where;
}

// The corners of the region that has the most, round its outside and its holes.
int MostCorners(const rcCompactHeightfield& compact) {
    std::vector<int> corners(std::size_t{compact.maxRegions} + 1);
    const auto same = [&compact](const int x, const int z, const std::uint32_t span, const int direction) {
        const auto beside = Beside(compact, x, z, span, direction);
        return beside && compact.spans[*beside].reg == compact.spans[span].reg ? beside : std::nullopt;
    };
    ForEachSpan(compact, [&](const int x, const int z, const std::uint32_t i) {
        for (int side = 0; side < 4 && compact.spans[i].reg != 0; ++side) {
            if (same(x, z, i, side)) continue;
            // A piece of outline ends here, in a corner, unless the next cell along has the same side.
            const int along = (side + 1) % 4;
            const auto next = same(x, z, i, along);
            if (!next || same(x + rcGetDirOffsetX(along), z + rcGetDirOffsetY(along), *next, side)) ++corners[compact.spans[i].reg];
        }
    });
    return *std::max_element(corners.begin(), corners.end());
}

// Whether rcBuildRegionsMonotone can take this many regions. It looks at neither of its limits and goes outside its
// arrays past them: a row's runs of connected cells, on every storey, against the longer side in cells, and the regions
// against 16 bits. It numbers them row by row: a run goes on with the number of the run before it
// when the two touch each other only, and gets a new one otherwise, which is what is counted here.
bool MonotoneFits(const rcCompactHeightfield& compact) {
    constexpr std::uint32_t kNone = 0;
    constexpr std::uint32_t kMany = ~std::uint32_t{0};
    std::vector<std::uint32_t> runOf(static_cast<std::size_t>(compact.spanCount), kNone);
    // By run, from 1: the only one it touches in the row before, and in the row after.
    std::vector<std::uint32_t> before{kNone};
    std::vector<std::uint32_t> after{kNone};
    const auto touch = [](std::uint32_t& only, const std::uint32_t run) { only = only == kNone || only == run ? run : kMany; };
    const auto rowLimit = static_cast<std::size_t>(std::max(compact.width, compact.height));
    int row = -1;
    std::size_t rowStart = 0;
    bool rowsFit = true;
    ForEachSpan(compact, [&](const int x, const int z, const std::uint32_t i) {
        if (compact.areas[i] == RC_NULL_AREA) return;
        if (z != row) rowStart = before.size();
        row = z;
        const auto left = Beside(compact, x, z, i, 0);
        std::uint32_t run = left ? runOf[*left] : kNone;
        if (run == kNone) {
            run = static_cast<std::uint32_t>(before.size());
            before.push_back(kNone);
            after.push_back(kNone);
            rowsFit = rowsFit && before.size() - rowStart < rowLimit;
        }
        runOf[i] = run;
        const auto behind = Beside(compact, x, z, i, 3);
        if (!behind || runOf[*behind] == kNone) return;
        touch(before[run], runOf[*behind]);
        touch(after[runOf[*behind]], run);
    });
    std::size_t numbers = 1;
    for (std::size_t run = 1; run < before.size(); ++run) {
        const std::uint32_t only = before[run];
        if (only == kNone || only == kMany || after[only] != run) ++numbers;
    }
    return rowsFit && numbers < RC_BORDER_REG;
}

// Gives every region an area id none of its neighbours has. Recast keeps the whole outline only where the area
// changes (simplifyContour); between regions of one area it draws a straight line from corner to corner, which can cut
// across cells that are not walkable. False when a region has more neighbours than there are ids, or when there were so
// many regions that Recast took some for its border's and left them out of its count.
bool DistinguishNeighbours(rcCompactHeightfield& compact) {
    if (std::any_of(compact.spans, compact.spans + compact.spanCount,
                    [&compact](const rcCompactSpan& span) { return span.reg > compact.maxRegions; })) {
        return false;
    }
    std::vector<std::set<unsigned short>> neighbours(std::size_t{compact.maxRegions} + 1);
    ForEachSpan(compact, [&](const int x, const int z, const std::uint32_t i) {
        for (int direction = 0; direction < 4; ++direction) {
            const auto beside = Beside(compact, x, z, i, direction);
            if (beside && compact.spans[*beside].reg != compact.spans[i].reg) {
                neighbours[compact.spans[i].reg].insert(compact.spans[*beside].reg);
            }
        }
    });
    // Region 0 is what no region has, area 0 what is not walkable.
    std::vector<unsigned char> areas(neighbours.size(), RC_NULL_AREA);
    for (std::size_t region = 1; region < neighbours.size(); ++region) {
        std::set<unsigned char> taken;
        for (const unsigned short other : neighbours[region]) taken.insert(areas[other]);
        unsigned char area = 1;
        while (taken.contains(area)) ++area;
        if (area > RC_WALKABLE_AREA) return false;
        areas[region] = area;
    }
    ForEachSpan(compact, [&](int, int, const std::uint32_t i) { compact.areas[i] = areas[compact.spans[i].reg]; });
    return true;
}

bool InRegion(const rcCompactHeightfield& compact, const int x, const int z, const unsigned short region) {
    const rcCompactCell& cell = compact.cells[x + z * compact.width];
    const rcCompactSpan* first = compact.spans + cell.index;
    return std::any_of(first, first + cell.count, [region](const rcCompactSpan& span) { return span.reg == region; });
}

std::vector<Math::Vec3i> CornersOf(const rcPolyMesh& mesh, const int polygon) {
    const unsigned short* indices = &mesh.polys[polygon * mesh.nvp * 2];
    std::vector<Math::Vec3i> corners;
    for (int i = 0; i < mesh.nvp && indices[i] != RC_MESH_NULL_IDX; ++i) {
        const unsigned short* at = &mesh.verts[indices[i] * 3];
        corners.push_back(Math::Vec3i{at[0], at[1], at[2]});
    }
    return corners;
}

// The floor at a cell nearest to a height, or the height itself where there is none.
std::int32_t FloorNear(const rcCompactHeightfield& compact, const int x, const int z, const std::int32_t height) {
    const rcCompactCell& cell = compact.cells[x + z * compact.width];
    std::int32_t nearest = height;
    std::int32_t apart = kMaxSurfaceHeight + 1;
    for (std::uint32_t i = cell.index, stop = i + cell.count; i < stop; ++i) {
        const std::int32_t floor = compact.spans[i].y;
        if (std::abs(floor - height) >= apart) continue;
        nearest = floor;
        apart = std::abs(floor - height);
    }
    return nearest;
}

// A cell a polygon of the region is over although the region does not have it.
std::optional<CellBox> FilledCell(const rcCompactHeightfield& compact, const rcPolyMesh& mesh, const unsigned short region,
                                  const CellBox& bounds) {
    for (int p = 0; p < mesh.npolys; ++p) {
        if (mesh.regs[p] != region) continue;
        const std::vector<Math::Vec3i> corners = CornersOf(mesh, p);
        for (int z = bounds.minimum.z; z < bounds.maximum.z; ++z) {
            for (int x = bounds.minimum.x; x < bounds.maximum.x; ++x) {
                if (InRegion(compact, x, z, region)) continue;
                // Whether the cell's middle is inside, whichever way round the polygon goes; all doubled to stay whole.
                const Math::Vec3i middle{2 * x + 1, 0, 2 * z + 1};
                bool left = false;
                bool right = false;
                for (std::size_t i = 0; i < corners.size(); ++i) {
                    const Math::Vec3i next = corners[(i + 1) % corners.size()];
                    const std::int64_t turn = Turn(corners[i] + corners[i], next + next, middle);
                    left = left || turn > 0;
                    right = right || turn < 0;
                }
                if (left && right) continue;
                const std::int32_t floor = FloorNear(compact, x, z, corners[0].y);
                return CellBox{{x, floor, z}, {x + 1, floor + 1, z + 1}};
            }
        }
    }
    return std::nullopt;
}

// Where the polygons are not the cells: of the first region whose polygons are not as large as its cells together, a cell
// that was filled, or else (cells lost or covered twice) the whole region. A region of one cell has no polygon, since
// Recast traces no outline round it.
std::optional<CellBox> WhereNotTheCells(const rcCompactHeightfield& compact, const rcPolyMesh& mesh) {
    struct Region final {
        std::int64_t cells = 0;
        std::int64_t doubleArea = 0;
        CellBox bounds;
    };
    std::vector<Region> regions(std::size_t{compact.maxRegions} + 1);
    ForEachSpan(compact, [&](const int x, const int z, const std::uint32_t i) {
        Region& region = regions[compact.spans[i].reg];
        const Math::Vec3i low{x, compact.spans[i].y, z};
        const Math::Vec3i high = low + Math::Vec3i{1, 1, 1};
        if (region.cells++ == 0) region.bounds = {low, high};
        CellBox& bounds = region.bounds;
        bounds.minimum = {std::min(bounds.minimum.x, low.x), std::min(bounds.minimum.y, low.y), std::min(bounds.minimum.z, low.z)};
        bounds.maximum = {std::max(bounds.maximum.x, high.x), std::max(bounds.maximum.y, high.y), std::max(bounds.maximum.z, high.z)};
    });
    for (int p = 0; p < mesh.npolys; ++p) {
        const std::vector<Math::Vec3i> corners = CornersOf(mesh, p);
        for (std::size_t i = 1; i + 1 < corners.size(); ++i) {
            regions[mesh.regs[p]].doubleArea += std::abs(Turn(corners[0], corners[i], corners[i + 1]));
        }
    }
    for (std::size_t region = 1; region < regions.size(); ++region) {
        const Region& is = regions[region];
        if (is.doubleArea == 2 * is.cells || (is.cells == 1 && is.doubleArea == 0)) continue;
        const auto filled = FilledCell(compact, mesh, static_cast<unsigned short>(region), is.bounds);
        return filled ? filled : is.bounds;
    }
    return std::nullopt;
}

// Two connected cells whose polygons have no side in common there, so that a path cannot go straight from one to the other.
// Recast gives two regions one corner only when they put it at nearly the same height (addVertex); where they do not, each
// has a side of its own. A cell without a polygon, a region by itself, is no way on: it may not lie between two regions.
std::optional<CellBox> WhereParted(const rcCompactHeightfield& compact, const WalkableSurface& surface, const Math::Vec3i origin) {
    std::set<std::pair<std::uint32_t, std::uint32_t>> sides;
    std::vector<bool> hasPolygon(std::size_t{compact.maxRegions} + 1);
    for (std::size_t p = 0; p < surface.polygons.size(); ++p) {
        const std::vector<std::uint32_t>& polygon = surface.polygons[p];
        for (std::size_t i = 0; i < polygon.size(); ++i) sides.emplace(polygon[i], polygon[(i + 1) % polygon.size()]);
        hasPolygon[surface.regions[p]] = true;
    }
    const auto cellAt = [](const int x, const int z, const std::int32_t floor) { return CellBox{{x, floor, z}, {x + 1, floor + 1, z + 1}}; };

    for (std::size_t p = 0; p < surface.polygons.size(); ++p) {
        const std::vector<std::uint32_t>& polygon = surface.polygons[p];
        for (std::size_t i = 0; i < polygon.size(); ++i) {
            const std::uint32_t next = polygon[(i + 1) % polygon.size()];
            if (sides.contains({next, polygon[i]})) continue;
            const Math::Vec3i from = surface.vertices[polygon[i]] - origin;
            const Math::Vec3i along = surface.vertices[next] - origin - from;
            const std::int32_t length = std::max(std::abs(along.x), std::abs(along.z));
            // The outline runs along cells; a slanting side is a cut inside a region, with a polygon on its other side.
            if (along.x != 0 && along.z != 0) {
                return CellBox{{std::min(from.x, from.x + along.x), from.y, std::min(from.z, from.z + along.z)},
                               {std::max(from.x, from.x + along.x), from.y + 1, std::max(from.z, from.z + along.z)}};
            }
            const std::int32_t stepX = along.x / length;
            const std::int32_t stepZ = along.z / length;
            // Counter-clockwise, so the polygon is on the left of its side: the way across it is to the right.
            const int direction = stepX != 0 ? (stepX > 0 ? 3 : 1) : (stepZ > 0 ? 2 : 0);
            for (std::int32_t k = 0; k < length; ++k) {
                // The middle of the cell on the left, doubled.
                const int x = (2 * from.x + (2 * k + 1) * stepX - stepZ - 1) / 2;
                const int z = (2 * from.z + (2 * k + 1) * stepZ + stepX - 1) / 2;
                const rcCompactCell& cell = compact.cells[x + z * compact.width];
                for (std::uint32_t span = cell.index, stop = span + cell.count; span < stop; ++span) {
                    if (compact.spans[span].reg != surface.regions[p]) continue;
                    const auto beside = Beside(compact, x, z, span, direction);
                    if (beside && hasPolygon[compact.spans[*beside].reg]) return cellAt(x, z, compact.spans[span].y);
                }
            }
        }
    }

    std::optional<CellBox> between;
    ForEachSpan(compact, [&](const int x, const int z, const std::uint32_t i) {
        if (between || compact.spans[i].reg == 0 || hasPolygon[compact.spans[i].reg]) return;
        std::set<unsigned short> regions;
        for (int direction = 0; direction < 4; ++direction) {
            const auto beside = Beside(compact, x, z, i, direction);
            if (beside && compact.spans[*beside].reg != 0) regions.insert(compact.spans[*beside].reg);
        }
        if (regions.size() > 1) between = cellAt(x, z, compact.spans[i].y);
    });
    return between;
}

// The walkable cells beside the surface's that are not part of it, by span; empty when there are none.
using Elsewhere = std::vector<bool>;

// Where the surface goes on. A single cell has no polygon, since Recast traces no outline round it; one that goes on is not
// by itself, only cut off from the cells beside it, and gets a polygon of its own. Were it also connected with a cell of
// this surface, WhereParted would refuse the two, which have no side in common; no world was found where that happens.
void AddExits(const rcCompactHeightfield& compact, const Elsewhere& elsewhere, const Math::Vec3i origin, WalkableSurface& surface) {
    if (elsewhere.empty()) return;
    std::set<std::uint32_t> withPolygon(surface.regions.begin(), surface.regions.end());
    ForEachSpan(compact, [&](const int x, const int z, const std::uint32_t i) {
        const std::uint32_t region = compact.spans[i].reg;
        if (region == 0) return;
        const Math::Vec3i at = Math::Vec3i{x, compact.spans[i].y, z} + origin;
        for (int direction = 0; direction < 4; ++direction) {
            const auto beside = Beside(compact, x, z, i, direction);
            if (!beside || !elsewhere[*beside]) continue;
            const Math::Vec3i to{x + rcGetDirOffsetX(direction), compact.spans[*beside].y, z + rcGetDirOffsetY(direction)};
            surface.exits.push_back({at, region, to + origin});
            if (!withPolygon.insert(region).second) continue;
            std::vector<std::uint32_t>& square = surface.polygons.emplace_back();
            surface.regions.push_back(region);
            for (const Math::Vec3i corner : {Math::Vec3i{0, 0, 0}, Math::Vec3i{1, 0, 0}, Math::Vec3i{1, 0, 1}, Math::Vec3i{0, 0, 1}}) {
                square.push_back(static_cast<std::uint32_t>(surface.vertices.size()));
                surface.vertices.push_back(at + corner);
            }
        }
    });
}

// The corners a watershed region may have. Recast joins an outline's triangles by comparing all of them for every pair it
// joins (rcBuildPolyMesh), about the cube of their number: 500 corners took 0.5 to 2.5 s, 1000 took 3.5 to 18 s (without
// holes to round many small ones), 2356 took 92 s. The largest of the maps has 292. Counted, not timed, so that every
// machine bakes the same.
constexpr int kMostOutlineCorners = 1000;

enum class Regions : std::uint8_t { Watershed, Monotone };

// The walkable cells into polygons, or why not. Changes the regions and areas of compact.
RecastResult<WalkableSurface> Cut(rcCompactHeightfield& compact, const Elsewhere& elsewhere, const Regions way, const Math::Vec3i origin) {
    LastError context;
    const auto failed = [&context](const char* step) { return Base::Err(Failed(context, step)); };
    // Small regions stay (a small floor is a floor) and join a neighbour up to this many cells, Recast's own default.
    constexpr int kMergeRegionCells = 20 * 20;
    if (way == Regions::Monotone && !MonotoneFits(compact)) {
        return Base::Err(RecastError(RecastErrorCode::BuildFailed, "too many regions", "regions"));
    }
    const bool cut = way == Regions::Watershed
                         ? rcBuildDistanceField(&context, compact) && rcBuildRegions(&context, compact, 0, 0, kMergeRegionCells)
                         : rcBuildRegionsMonotone(&context, compact, 0, 0, kMergeRegionCells);
    if (const auto where = cut ? WhereNoRegion(compact) : std::nullopt) {
        return Base::Err(RecastError(RecastErrorCode::BuildFailed, "cells in no region", "regions",
                                     CellBox{where->minimum + origin, where->maximum + origin}));
    }
    if (cut && way == Regions::Watershed && MostCorners(compact) > kMostOutlineCorners) {
        return Base::Err(RecastError(RecastErrorCode::BuildFailed, "a region has too many corners", "regions"));
    }
    if (!cut || !DistinguishNeighbours(compact)) return failed("regions");
    // No simplification: a straighter outline would lean over cells that were taken away.
    std::unique_ptr<rcContourSet, FreedBy<rcFreeContourSet>> contours(rcAllocContourSet());
    if (!contours || !rcBuildContours(&context, compact, 0.0F, 0, *contours)) return failed("outlines");
    constexpr int kPolygonVertices = 6;
    std::unique_ptr<rcPolyMesh, FreedBy<rcFreePolyMesh>> mesh(rcAllocPolyMesh());
    context.WarningsAreFailures();
    // Single cells have no outline; without any the mesh stays empty and is checked like another.
    if (!mesh || (contours->nconts > 0 && !rcBuildPolyMesh(&context, *contours, kPolygonVertices, *mesh))) return failed("polygons");
    // The cells themselves are the check; what Recast says is only more of the reason.
    if (const auto where = WhereNotTheCells(compact, *mesh)) {
        return Base::Err(RecastError(RecastErrorCode::BuildFailed, "the polygons are not the cells", context.Text(),
                                     CellBox{where->minimum + origin, where->maximum + origin}));
    }
    if (!context.Text().empty()) return failed("polygons");

    WalkableSurface surface;
    surface.vertices.reserve(static_cast<std::size_t>(mesh->nverts));
    for (int v = 0; v < mesh->nverts; ++v) {
        const unsigned short* at = &mesh->verts[v * 3];
        surface.vertices.push_back(Math::Vec3i{at[0], at[1], at[2]} + origin);
    }
    for (int p = 0; p < mesh->npolys; ++p) {
        const unsigned short* indices = &mesh->polys[p * kPolygonVertices * 2];
        std::vector<std::uint32_t> polygon;
        for (int i = 0; i < kPolygonVertices && indices[i] != RC_MESH_NULL_IDX; ++i) polygon.push_back(indices[i]);
        std::int64_t area = 0;
        for (std::size_t i = 1; i + 1 < polygon.size(); ++i) {
            area += Turn(surface.vertices[polygon[0]], surface.vertices[polygon[i]], surface.vertices[polygon[i + 1]]);
        }
        if (area == 0) {
            const Math::Vec3i at = surface.vertices[polygon[0]];
            return Base::Err(RecastError(RecastErrorCode::BuildFailed, "a polygon without an area", "polygons",
                                         CellBox{at - Math::Vec3i{1, 1, 1}, at + Math::Vec3i{1, 1, 1}}));
        }
        if (area < 0) std::reverse(polygon.begin(), polygon.end());
        surface.polygons.push_back(std::move(polygon));
        surface.regions.push_back(mesh->regs[p]);
    }
    ForEachSpan(compact, [&](const int x, const int z, const std::uint32_t i) {
        if (compact.spans[i].reg != 0) surface.cells.push_back({Math::Vec3i{x, compact.spans[i].y, z} + origin, compact.spans[i].reg});
    });
    AddExits(compact, elsewhere, origin, surface);
    if (const auto where = WhereParted(compact, surface, origin)) {
        return Base::Err(RecastError(RecastErrorCode::BuildFailed, "connected cells have no side in common", "polygons",
                                     CellBox{where->minimum + origin, where->maximum + origin}));
    }
    return surface;
}

} // namespace

RecastResult<WalkableSurface> BuildWalkableSurface(const WalkableRequest& request) {
    const Math::Vec3i origin = request.volume.minimum;
    const Math::Vec3i end = request.volume.maximum;
    const auto side = [](const std::int32_t low, const std::int32_t high, const std::int32_t limit) {
        const std::int64_t length = std::int64_t{high} - low;
        return length > 0 && length <= limit;
    };
    if (!side(origin.x, end.x, kMaxSurfaceSide) || !side(origin.z, end.z, kMaxSurfaceSide) ||
        !side(origin.y, end.y, kMaxSurfaceHeight)) {
        return Base::Err(Invalid("a volume of 1 to 4096 cells sideways and 1 to 8190 up is expected"));
    }
    const WalkableBody& body = request.body;
    // Recast keeps the radius in a byte of half cells (rcErodeWalkableArea).
    if (body.radius < 0 || body.radius > 127 || body.height < 1 || body.maxStep < 0 || body.maxStep >= body.height) {
        return Base::Err(Invalid("a radius of 0 to 127, a height of at least 1 and a step below the height are expected"));
    }
    if (std::int64_t{body.height} + body.maxStep > kMaxBodyHeight) {
        return Base::Err(Invalid("a body's height and step are at most " + std::to_string(kMaxBodyHeight) + " cells together, not " +
                                 std::to_string(body.height) + " and " + std::to_string(body.maxStep)));
    }
    const Math::Vec3i size = end - origin;

    LastError context;
    const auto failed = [&context](const char* step) { return Base::Err(Failed(context, step)); };
    // One unit is one cell, so every height and coordinate stays a whole number.
    const float low[3] = {0.0F, 0.0F, 0.0F};
    const float high[3] = {static_cast<float>(size.x), static_cast<float>(size.y), static_cast<float>(size.z)};
    std::unique_ptr<rcHeightfield, FreedBy<rcFreeHeightField>> field(rcAllocHeightfield());
    if (!field || !context.Did(rcCreateHeightfield(&context, *field, size.x, size.z, low, high, 1.0F, 1.0F))) return failed("heightfield");
    for (const CellBox& solid : request.solids) {
        if (!Within(solid, request.volume)) return Base::Err(Invalid("a solid is empty or outside the volume"));
        const CellBox box{solid.minimum - origin, solid.maximum - origin};
        for (std::int32_t z = box.minimum.z; z < box.maximum.z; ++z) {
            for (std::int32_t x = box.minimum.x; x < box.maximum.x; ++x) {
                if (!context.Did(rcAddSpan(&context, *field, x, z, static_cast<unsigned short>(box.minimum.y),
                                           static_cast<unsigned short>(box.maximum.y), RC_WALKABLE_AREA, 1))) {
                    return failed("spans");
                }
            }
        }
    }
    rcFilterWalkableLowHeightSpans(&context, body.height, *field);
    if (!FloorsFit(*field)) return Base::Err(Invalid("at most 16777216 floors are taken, 255 of them over one another"));
    std::unique_ptr<rcCompactHeightfield, FreedBy<rcFreeCompactHeightfield>> compact(rcAllocCompactHeightfield());
    if (!compact || !context.Did(rcBuildCompactHeightfield(&context, body.height, body.maxStep, *field, *compact))) return failed("floors");
    field.reset();
    if (compact->spanCount == 0) return WalkableSurface{};
    if (!context.Did(rcErodeWalkableArea(&context, body.radius, *compact))) return failed("radius");
    Elsewhere elsewhere;
    if (request.owns) elsewhere.resize(static_cast<std::size_t>(compact->spanCount));
    if (request.keeps || request.owns) {
        for (std::int32_t z = 0; z < size.z; ++z) {
            for (std::int32_t x = 0; x < size.x; ++x) {
                const rcCompactCell& cell = compact->cells[x + z * size.x];
                const bool owned = !request.owns || request.owns({x + origin.x, z + origin.z});
                for (std::uint32_t i = cell.index, stop = i + cell.count; i < stop; ++i) {
                    if (compact->areas[i] == RC_NULL_AREA) continue;
                    const bool kept = !request.keeps || request.keeps(Math::Vec3i{x, compact->spans[i].y, z} + origin);
                    if (kept && owned) continue;
                    compact->areas[i] = RC_NULL_AREA;
                    if (kept) elsewhere[i] = true;
                }
            }
        }
    }
    // Watershed regions first: compact polygons, so short paths and heights near the floor's. But they go round holes,
    // which is where Recast fails: it fills a hole of a single cell, whose area it rounds to 0 (calcAreaOfPolygon2D), and
    // gives up on many small ones. No monotone region goes round a hole: a hole parts them, and two that touch in two
    // places are not joined (canMergeWithRegion).
    const std::vector<unsigned char> areas(compact->areas, compact->areas + compact->spanCount);
    auto watershed = Cut(*compact, elsewhere, Regions::Watershed, origin);
    if (watershed) return watershed;
    std::copy(areas.begin(), areas.end(), compact->areas);
    auto monotone = Cut(*compact, elsewhere, Regions::Monotone, origin);
    if (monotone) monotone->watershedRefused = std::move(watershed).error();
    return monotone;
}

} // namespace GYO::Plugins::Recast
