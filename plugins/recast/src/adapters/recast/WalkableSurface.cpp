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

// Gives every region an area id none of its neighbours has. Recast keeps the whole outline only where the area
// changes (simplifyContour); between regions of one area it draws a straight line from corner to corner, which can cut
// across cells that are not walkable. False when a region has more neighbours than there are ids.
bool DistinguishNeighbours(rcCompactHeightfield& compact) {
    std::vector<std::set<unsigned short>> neighbours(std::size_t{compact.maxRegions} + 1);
    const auto forEachSpan = [&compact](const auto& visit) {
        for (int z = 0; z < compact.height; ++z) {
            for (int x = 0; x < compact.width; ++x) {
                const rcCompactCell& cell = compact.cells[x + z * compact.width];
                for (std::uint32_t i = cell.index; i < cell.index + cell.count; ++i) visit(x, z, i);
            }
        }
    };
    forEachSpan([&](const int x, const int z, const std::uint32_t i) {
        for (int direction = 0; direction < 4; ++direction) {
            const int connection = rcGetCon(compact.spans[i], direction);
            if (connection == RC_NOT_CONNECTED) continue;
            const rcCompactCell& beside =
                compact.cells[x + rcGetDirOffsetX(direction) + (z + rcGetDirOffsetY(direction)) * compact.width];
            const unsigned short other = compact.spans[beside.index + static_cast<unsigned>(connection)].reg;
            if (other != compact.spans[i].reg) neighbours[compact.spans[i].reg].insert(other);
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
    forEachSpan([&](int, int, const std::uint32_t i) { compact.areas[i] = areas[compact.spans[i].reg]; });
    return true;
}

// The cells of the first region whose polygons are not as large as its cells together: some were filled, lost or covered
// twice. A region of one cell has no polygon, since Recast traces no outline round it.
std::optional<CellBox> FirstNotCovered(const rcCompactHeightfield& compact, const rcPolyMesh& mesh) {
    struct Region final {
        std::int64_t cells = 0;
        std::int64_t doubleArea = 0;
        CellBox bounds;
    };
    std::vector<Region> regions(std::size_t{compact.maxRegions} + 1);
    for (int z = 0; z < compact.height; ++z) {
        for (int x = 0; x < compact.width; ++x) {
            const rcCompactCell& cell = compact.cells[x + z * compact.width];
            for (std::uint32_t i = cell.index; i < cell.index + cell.count; ++i) {
                Region& region = regions[compact.spans[i].reg];
                const Math::Vec3i low{x, compact.spans[i].y, z};
                const Math::Vec3i high = low + Math::Vec3i{1, 1, 1};
                if (region.cells++ == 0) region.bounds = {low, high};
                CellBox& bounds = region.bounds;
                bounds.minimum = {std::min(bounds.minimum.x, low.x), std::min(bounds.minimum.y, low.y), std::min(bounds.minimum.z, low.z)};
                bounds.maximum = {std::max(bounds.maximum.x, high.x), std::max(bounds.maximum.y, high.y), std::max(bounds.maximum.z, high.z)};
            }
        }
    }
    for (int p = 0; p < mesh.npolys; ++p) {
        const unsigned short* indices = &mesh.polys[p * mesh.nvp * 2];
        const auto vertex = [&](const int i) {
            const unsigned short* at = &mesh.verts[indices[i] * 3];
            return Math::Vec3i{at[0], at[1], at[2]};
        };
        for (int i = 1; i + 1 < mesh.nvp && indices[i + 1] != RC_MESH_NULL_IDX; ++i) {
            regions[mesh.regs[p]].doubleArea += std::abs(Turn(vertex(0), vertex(i), vertex(i + 1)));
        }
    }
    for (std::size_t region = 1; region < regions.size(); ++region) {
        const Region& is = regions[region];
        if (is.doubleArea != 2 * is.cells && !(is.cells == 1 && is.doubleArea == 0)) return is.bounds;
    }
    return std::nullopt;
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
    if (body.radius < 0 || body.radius > 127 || body.height < 1 || body.height > kMaxSurfaceHeight || body.maxStep < 0 ||
        body.maxStep >= body.height) {
        return Base::Err(Invalid("a radius of 0 to 127, a height of 1 to 8190 and a step below the height are expected"));
    }
    const Math::Vec3i size = end - origin;

    LastError context;
    const auto failed = [&context](const char* step) {
        return Base::Err(RecastError(RecastErrorCode::BuildFailed, context.Text().empty() ? std::string("out of memory") : context.Text(), step));
    };
    // One unit is one cell, so every height and coordinate stays a whole number.
    const float low[3] = {0.0F, 0.0F, 0.0F};
    const float high[3] = {static_cast<float>(size.x), static_cast<float>(size.y), static_cast<float>(size.z)};
    std::unique_ptr<rcHeightfield, FreedBy<rcFreeHeightField>> field(rcAllocHeightfield());
    if (!field || !rcCreateHeightfield(&context, *field, size.x, size.z, low, high, 1.0F, 1.0F)) return failed("heightfield");
    for (const CellBox& solid : request.solids) {
        if (!Within(solid, request.volume)) return Base::Err(Invalid("a solid is empty or outside the volume"));
        const CellBox box{solid.minimum - origin, solid.maximum - origin};
        for (std::int32_t z = box.minimum.z; z < box.maximum.z; ++z) {
            for (std::int32_t x = box.minimum.x; x < box.maximum.x; ++x) {
                if (!rcAddSpan(&context, *field, x, z, static_cast<unsigned short>(box.minimum.y),
                               static_cast<unsigned short>(box.maximum.y), RC_WALKABLE_AREA, 1)) {
                    return failed("spans");
                }
            }
        }
    }
    rcFilterWalkableLowHeightSpans(&context, body.height, *field);
    std::unique_ptr<rcCompactHeightfield, FreedBy<rcFreeCompactHeightfield>> compact(rcAllocCompactHeightfield());
    if (!compact || !rcBuildCompactHeightfield(&context, body.height, body.maxStep, *field, *compact)) return failed("floors");
    field.reset();
    if (compact->spanCount == 0) return WalkableSurface{};
    if (!rcErodeWalkableArea(&context, body.radius, *compact)) return failed("radius");
    if (request.keeps) {
        for (std::int32_t z = 0; z < size.z; ++z) {
            for (std::int32_t x = 0; x < size.x; ++x) {
                const rcCompactCell& cell = compact->cells[x + z * size.x];
                for (std::uint32_t i = cell.index; i < cell.index + cell.count; ++i) {
                    if (compact->areas[i] == RC_NULL_AREA) continue;
                    if (!request.keeps(Math::Vec3i{x, compact->spans[i].y, z} + origin)) compact->areas[i] = RC_NULL_AREA;
                }
            }
        }
    }
    // Small regions stay (a small floor is a floor) and join a neighbour up to this many cells, Recast's own default.
    constexpr int kMergeRegionCells = 20 * 20;
    // Monotone regions, not Recast's usual watershed ones, because none goes round a hole: a hole parts them, and two that
    // touch in two places are not joined (canMergeWithRegion). A hole inside a region is where Recast fails. It fills one
    // of a single cell, whose area it rounds to 0 (calcAreaOfPolygon2D), and gives up on many small ones.
    if (!rcBuildRegionsMonotone(&context, *compact, 0, 0, kMergeRegionCells)) return failed("regions");
    if (!DistinguishNeighbours(*compact)) return failed("regions");
    // No simplification: a straighter outline would lean over cells that were taken away.
    std::unique_ptr<rcContourSet, FreedBy<rcFreeContourSet>> contours(rcAllocContourSet());
    if (!contours || !rcBuildContours(&context, *compact, 0.0F, 0, *contours)) return failed("outlines");
    if (contours->nconts == 0) return WalkableSurface{};
    constexpr int kPolygonVertices = 6;
    std::unique_ptr<rcPolyMesh, FreedBy<rcFreePolyMesh>> mesh(rcAllocPolyMesh());
    context.WarningsAreFailures();
    if (!mesh || !rcBuildPolyMesh(&context, *contours, kPolygonVertices, *mesh)) return failed("polygons");
    if (const auto cells = FirstNotCovered(*compact, *mesh); cells || !context.Text().empty()) {
        RecastError error(RecastErrorCode::BuildFailed, context.Text().empty() ? "the polygons are not the cells" : context.Text(), "polygons");
        if (cells) error.where = CellBox{cells->minimum + origin, cells->maximum + origin};
        return Base::Err(std::move(error));
    }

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
    }
    return surface;
}

} // namespace GYO::Plugins::Recast
