#include "HitboxCoverage.hpp"

#include "engine/base/Assert.hpp"

#include <algorithm>
#include <limits>

namespace object_fps_pvp::test {

namespace Math = GYO::Engine::Math;
namespace Model = GYO::Engine::Model;

namespace {

struct Square final {
    std::uint32_t regions = 0;
    std::uint64_t parts = 0;
    // The nearest surface's region and the nearest shape's part.
    std::size_t region = 0;
    std::size_t part = 0;
    float surfaceDepth = std::numeric_limits<float>::max();
    float shapeDepth = std::numeric_limits<float>::max();
};

template <class Bits>
void CountEach(std::map<std::size_t, AreaCount>& counts, const Bits bits, const bool missed) {
    for (std::size_t i = 0; i < static_cast<std::size_t>(std::numeric_limits<Bits>::digits); ++i) {
        if (((bits >> i) & Bits{1}) != 0) counts[i] += AreaCount{1, missed ? std::uint64_t{1} : std::uint64_t{0}};
    }
}

} // namespace

std::vector<std::size_t> RegionsOfNodes(const Model::ModelData& model, const std::span<const RegionRoot> roots, const std::size_t other) {
    std::vector<std::size_t> regions(model.nodes.size(), other);
    for (std::size_t n = 0; n < model.nodes.size(); ++n) {
        const auto root = std::find_if(roots.begin(), roots.end(), [&](const RegionRoot& r) { return r.node == model.nodes[n].name; });
        const std::uint32_t parent = model.nodes[n].parent;
        // Parents come before their children (ModelData), so the parent's region is known.
        regions[n] = root != roots.end() ? root->region : parent != Model::kNoParent ? regions[parent] : other;
    }
    return regions;
}

PosedSurface SkinSurface(const Model::ModelData& model, const std::span<const Math::Matrix4> modelSpace, const Math::Matrix4& toWorld,
                         const std::span<const std::size_t> regionsOfNodes) {
    PosedSurface surface;
    for (const Model::Mesh& mesh : model.meshes) {
        const Model::Skin* const skin = mesh.skin != Model::kNoSkin ? &model.skins[mesh.skin] : nullptr;
        const auto base = static_cast<std::uint32_t>(surface.positions.size());
        std::vector<Math::Matrix4> palette;
        if (skin != nullptr) {
            for (std::size_t j = 0; j < skin->joints.size(); ++j) {
                palette.push_back(Math::Multiply(modelSpace[skin->joints[j]], skin->inverseBindMatrices[j]));
            }
        }
        for (std::size_t v = 0; v < mesh.positions.size(); ++v) {
            Math::Vec3 at{};
            if (skin != nullptr) {
                for (std::size_t w = 0; w < mesh.vertexWeights[v].size(); ++w) {
                    const float weight = mesh.vertexWeights[v][w];
                    if (weight > 0.0F) at = at + Math::TransformPoint(palette[mesh.vertexJoints[v][w]], mesh.positions[v]) * weight;
                }
            } else {
                at = Math::TransformPoint(modelSpace[mesh.node], mesh.positions[v]);
            }
            surface.positions.push_back(Math::TransformPoint(toWorld, at));
        }
        for (std::size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
            std::map<std::uint32_t, float> weights;
            for (std::size_t corner = 0; skin != nullptr && corner < 3; ++corner) {
                const std::uint32_t v = mesh.indices[i + corner];
                for (std::size_t w = 0; w < mesh.vertexWeights[v].size(); ++w) weights[skin->joints[mesh.vertexJoints[v][w]]] += mesh.vertexWeights[v][w];
            }
            const auto most = std::max_element(weights.begin(), weights.end(), [](const auto& a, const auto& b) { return a.second < b.second; });
            surface.regions.push_back(regionsOfNodes[most != weights.end() ? most->first : mesh.node]);
            surface.triangles.push_back({base + mesh.indices[i], base + mesh.indices[i + 1], base + mesh.indices[i + 2]});
        }
    }
    return surface;
}

PosedSurface BoxSurface(const Math::Vec3& half) {
    PosedSurface surface;
    for (int i = 0; i < 8; ++i) {
        surface.positions.push_back({(i & 1) != 0 ? half.x : -half.x, (i & 2) != 0 ? half.y : -half.y, (i & 4) != 0 ? half.z : -half.z});
    }
    for (const std::array<std::uint32_t, 4>& face : {std::array<std::uint32_t, 4>{0, 1, 3, 2},
                                                     {4, 5, 7, 6},
                                                     {0, 1, 5, 4},
                                                     {2, 3, 7, 6},
                                                     {0, 2, 6, 4},
                                                     {1, 3, 7, 5}}) {
        surface.triangles.push_back({face[0], face[1], face[2]});
        surface.triangles.push_back({face[0], face[2], face[3]});
    }
    surface.regions.assign(surface.triangles.size(), 0);
    return surface;
}

AreaCount& AreaCount::operator+=(const AreaCount& other) noexcept {
    all += other.all;
    missed += other.missed;
    return *this;
}

Coverage& Coverage::operator+=(const Coverage& other) {
    shapes += other.shapes;
    model += other.model;
    for (const auto& [part, count] : other.parts) parts[part] += count;
    for (const auto& [region, count] : other.regions) regions[region] += count;
    for (const auto& [seen, count] : other.struck) struck[seen] += count;
    return *this;
}

AreaCount Coverage::StruckOtherThan(const std::size_t part, const std::size_t region) const {
    AreaCount of;
    for (const auto& [seen, count] : struck) {
        if (seen.first == region) of += AreaCount{count, seen.second == part ? std::uint64_t{0} : count};
    }
    return of;
}

Coverage MeasureCoverage(const PosedSurface& surface, const std::span<const character::HitShape> shapes, const ViewAngles view, const float square) {
    const ViewGrid grid(view, square, surface.positions, shapes, 0.0F);
    std::vector<Square> squares(grid.Size());
    for (std::size_t t = 0; t < surface.triangles.size(); ++t) {
        GYO_ASSERT(surface.regions[t] < kMostRegions && "a region's number fits a square's bits");
        const std::uint32_t region = std::uint32_t{1} << surface.regions[t];
        grid.Triangle(surface.Corners(t), [&](const std::size_t at, const float depth) {
            squares[at].regions |= region;
            if (depth >= squares[at].surfaceDepth) return;
            squares[at].surfaceDepth = depth;
            squares[at].region = surface.regions[t];
        });
    }
    for (const character::HitShape& shape : shapes) {
        GYO_ASSERT(static_cast<std::size_t>(shape.part) < kMostParts && "a part's number fits a square's bits");
        const std::uint64_t part = std::uint64_t{1} << static_cast<std::size_t>(shape.part);
        grid.Shape(shape, [&](const std::size_t at, const float depth) {
            squares[at].parts |= part;
            if (depth >= squares[at].shapeDepth) return;
            squares[at].shapeDepth = depth;
            squares[at].part = static_cast<std::size_t>(shape.part);
        });
    }

    Coverage coverage;
    for (const Square& at : squares) {
        const bool model = at.regions != 0;
        const bool shape = at.parts != 0;
        if (shape) coverage.shapes += AreaCount{1, model ? std::uint64_t{0} : std::uint64_t{1}};
        if (model && shape) ++coverage.struck[{at.region, at.part}];
        if (model) coverage.model += AreaCount{1, shape ? std::uint64_t{0} : std::uint64_t{1}};
        CountEach(coverage.parts, at.parts, !model);
        CountEach(coverage.regions, at.regions, !shape);
    }
    return coverage;
}

} // namespace object_fps_pvp::test
