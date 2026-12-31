// BoxesOfMesh (docs/architecture/target/v2/pvp-props-declaration.zh-Hant.md, sections 4.1 and 10, B1 to B5): a mesh with
// square parts is its boxes exactly, holes and gaps stay open, slopes are covered by at most a cell more, an open mesh
// gets a shell, and the boxes are the same on every platform.
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "AssertTestSupport.hpp"
#include "engine/math/scalar/Constants.hpp"
#include "engine/physics_3d/MeshBoxes.hpp"
#include "engine/physics_3d/Queries.hpp"
#include "engine/physics_3d/Shapes.hpp"

namespace M = GYO::Engine::Math;
namespace P3 = GYO::Engine::Physics3d;

namespace {

struct Mesh final {
    std::vector<M::Vec3> vertices;
    std::vector<std::uint32_t> triangles;

    void Quad(const M::Vec3 a, const M::Vec3 b, const M::Vec3 c, const M::Vec3 d) {
        const auto first = static_cast<std::uint32_t>(vertices.size());
        vertices.insert(vertices.end(), {a, b, c, d});
        triangles.insert(triangles.end(), {first, first + 1, first + 2, first, first + 2, first + 3});
    }
    // The six sides of a box, or five: without its bottom.
    void Box(const M::Vec3 low, const M::Vec3 high, const bool hasBottom = true) {
        const auto at = [&](const int x, const int y, const int z) {
            return M::Vec3{x != 0 ? high.x : low.x, y != 0 ? high.y : low.y, z != 0 ? high.z : low.z};
        };
        Quad(at(0, 0, 0), at(0, 0, 1), at(0, 1, 1), at(0, 1, 0));
        Quad(at(1, 0, 0), at(1, 1, 0), at(1, 1, 1), at(1, 0, 1));
        Quad(at(0, 1, 0), at(0, 1, 1), at(1, 1, 1), at(1, 1, 0));
        Quad(at(0, 0, 0), at(0, 1, 0), at(1, 1, 0), at(1, 0, 0));
        Quad(at(0, 0, 1), at(1, 0, 1), at(1, 1, 1), at(0, 1, 1));
        if (hasBottom) Quad(at(0, 0, 0), at(1, 0, 0), at(1, 0, 1), at(0, 0, 1));
    }
};

std::vector<M::Aabb> BoxesOf(const Mesh& mesh, const P3::MeshBoxesConfig& config = {}) {
    auto boxes = P3::BoxesOfMesh(mesh.vertices, mesh.triangles, config);
    REQUIRE_MESSAGE(boxes.has_value(), (boxes ? std::string() : boxes.error().message));
    return std::move(*boxes);
}

bool IsSame(const M::Vec3 a, const M::Vec3 b) { return a.x == b.x && a.y == b.y && a.z == b.z; }
bool IsSame(const M::Aabb& a, const M::Aabb& b) { return IsSame(a.minimum, b.minimum) && IsSame(a.maximum, b.maximum); }
bool Has(const std::vector<M::Aabb>& boxes, const M::Aabb& box) {
    return std::ranges::any_of(boxes, [&](const M::Aabb& one) { return IsSame(one, box); });
}
bool Covers(const std::vector<M::Aabb>& boxes, const M::Vec3 point) {
    return std::ranges::any_of(boxes, [&](const M::Aabb& box) { return M::Contains(box, point); });
}
M::Aabb Around(const std::vector<M::Aabb>& boxes) {
    REQUIRE(!boxes.empty());
    M::Aabb all = boxes.front();
    for (const M::Aabb& box : boxes) all = M::Merge(all, box);
    return all;
}
bool IsOverlapping(const std::vector<M::Aabb>& boxes) {
    for (std::size_t i = 0; i < boxes.size(); ++i) {
        for (std::size_t j = i + 1; j < boxes.size(); ++j) {
            const M::Vec3 low = M::Max(boxes[i].minimum, boxes[j].minimum);
            const M::Vec3 high = M::Min(boxes[i].maximum, boxes[j].maximum);
            if (low.x < high.x && low.y < high.y && low.z < high.z) return true;
        }
    }
    return false;
}
// How far a ray goes before it meets one of the boxes; negative: it meets none.
float FreeAlong(const std::vector<M::Aabb>& boxes, const M::Vec3 origin, const M::Vec3 direction) {
    const auto set = P3::BoxSet::Build(boxes);
    REQUIRE(set.has_value());
    const auto hit = P3::CastRay(P3::Shape{*set}, P3::Pose{}, M::Ray{origin, direction}, 100.0F);
    return hit ? hit->t : -1.0F;
}
// Points all over the triangles.
std::vector<M::Vec3> OnSurface(const Mesh& mesh) {
    std::vector<M::Vec3> points;
    constexpr int kSteps = 12;
    for (std::size_t i = 0; i < mesh.triangles.size(); i += 3) {
        const M::Vec3 a = mesh.vertices[mesh.triangles[i]];
        const M::Vec3 b = mesh.vertices[mesh.triangles[i + 1]];
        const M::Vec3 c = mesh.vertices[mesh.triangles[i + 2]];
        for (int u = 0; u <= kSteps; ++u) {
            for (int v = 0; u + v <= kSteps; ++v) {
                points.push_back(a + (b - a) * (static_cast<float>(u) / kSteps) + (c - a) * (static_cast<float>(v) / kSteps));
            }
        }
    }
    return points;
}
// The least distance from a point to one of the boxes.
float Outside(const std::vector<M::Aabb>& boxes, const M::Vec3 point) {
    float least = std::numeric_limits<float>::infinity();
    for (const M::Aabb& box : boxes) least = std::min(least, M::Length(M::ClosestPoint(point, box) - point));
    return least;
}

// All sizes are multiples of 1/64, so that they are the numbers they look like.
Mesh Table() {
    Mesh mesh;
    mesh.Box({-0.75F, 0.6875F, -0.375F}, {0.75F, 0.75F, 0.375F});
    for (const float x : {-0.75F, 0.6875F}) {
        for (const float z : {-0.375F, 0.3125F}) mesh.Box({x, 0.0F, z}, {x + 0.0625F, 0.6875F, z + 0.0625F});
    }
    return mesh;
}
Mesh DoorFrame() {
    Mesh mesh;
    mesh.Box({-1.0F, 0.0F, 0.0F}, {-0.625F, 2.5F, 0.1875F});
    mesh.Box({0.625F, 0.0F, 0.0F}, {1.0F, 2.5F, 0.1875F});
    mesh.Box({-0.625F, 2.25F, 0.0F}, {0.625F, 2.5F, 0.1875F});
    return mesh;
}
// Upright and round, with its two lids.
void AddRound(Mesh& mesh, const M::Vec3 foot, const float radius, const float height, const int sides) {
    const auto at = [&](const int side, const float y) {
        const float angle = M::TwoPi * static_cast<float>(side % sides) / static_cast<float>(sides);
        return foot + M::Vec3{radius * std::cos(angle), y * height, radius * std::sin(angle)};
    };
    for (int side = 0; side < sides; ++side) {
        mesh.Quad(at(side, 0.0F), at(side + 1, 0.0F), at(side + 1, 1.0F), at(side, 1.0F));
        const auto first = static_cast<std::uint32_t>(mesh.vertices.size());
        mesh.vertices.insert(mesh.vertices.end(), {foot, at(side, 0.0F), at(side + 1, 0.0F)});
        mesh.vertices.insert(mesh.vertices.end(), {foot + M::Vec3{0.0F, height, 0.0F}, at(side, 1.0F), at(side + 1, 1.0F)});
        mesh.triangles.insert(mesh.triangles.end(), {first, first + 1, first + 2, first + 3, first + 4, first + 5});
    }
}
// Radius 0.5, 1 m high.
Mesh Barrel() {
    Mesh mesh;
    AddRound(mesh, {}, 0.5F, 1.0F, 24);
    return mesh;
}
// A wedge: 2 m long, rising from 0 to 1.
Mesh Ramp() {
    Mesh mesh;
    const M::Vec3 a{0.0F, 0.0F, 0.0F}, b{2.0F, 0.0F, 0.0F}, c{2.0F, 1.0F, 0.0F};
    const M::Vec3 across{0.0F, 0.0F, 1.0F};
    mesh.vertices = {a, b, c, a + across, b + across, c + across};
    mesh.triangles = {0, 1, 2, 3, 5, 4, 0, 4, 1, 0, 3, 4, 1, 4, 5, 1, 5, 2, 0, 2, 5, 0, 5, 3};
    return mesh;
}

} // namespace

TEST_CASE("mesh_boxes: a crate is one box, with its own faces") {
    Mesh crate;
    crate.Box({-0.5F, 0.0F, -0.5F}, {0.5F, 1.0F, 0.5F});
    const auto boxes = BoxesOf(crate);
    REQUIRE(boxes.size() == 1);
    CHECK(IsSame(boxes[0], {{-0.5F, 0.0F, -0.5F}, {0.5F, 1.0F, 0.5F}}));

    // Off the 0.125 m steps, and thinner than one.
    Mesh wall;
    wall.Box({3.0F, 0.0F, -7.0F}, {7.0F, 2.5F, -6.8F});
    const auto one = BoxesOf(wall);
    REQUIRE(one.size() == 1);
    CHECK(IsSame(one[0].minimum, M::Vec3{3.0F, 0.0F, -7.0F}));
    CHECK(one[0].maximum.x == 7.0F);
    CHECK(std::abs(one[0].maximum.z - -6.8F) <= 1.0F / 8192.0F);
}

TEST_CASE("mesh_boxes: a table is its top and four legs") {
    const auto boxes = BoxesOf(Table());
    CHECK(boxes.size() == 5);
    CHECK(Has(boxes, {{-0.75F, 0.6875F, -0.375F}, {0.75F, 0.75F, 0.375F}}));
    CHECK(Has(boxes, {{-0.75F, 0.0F, -0.375F}, {-0.6875F, 0.6875F, -0.3125F}}));
    CHECK(Has(boxes, {{0.6875F, 0.0F, 0.3125F}, {0.75F, 0.6875F, 0.375F}}));
    CHECK_FALSE(Covers(boxes, {0.0F, 0.4F, 0.0F}));
}

TEST_CASE("mesh_boxes: the hole of a door frame and the gaps of a fence stay open") {
    const auto frame = BoxesOf(DoorFrame());
    CHECK(frame.size() == 3);
    CHECK(FreeAlong(frame, {-0.6F, 0.1F, -1.0F}, {0.0F, 0.0F, 1.0F}) < 0.0F);
    CHECK(FreeAlong(frame, {0.6F, 2.2F, -1.0F}, {0.0F, 0.0F, 1.0F}) < 0.0F);
    CHECK(FreeAlong(frame, {0.65F, 1.0F, -1.0F}, {0.0F, 0.0F, 1.0F}) == 1.0F);
    CHECK(FreeAlong(frame, {0.0F, 2.3F, -1.0F}, {0.0F, 0.0F, 1.0F}) == 1.0F);

    Mesh fence;
    for (int i = 0; i < 10; ++i) {
        const float x = 0.1F * static_cast<float>(i);
        fence.Box({x, 0.0F, 0.0F}, {x + 0.05F, 1.0F, 0.05F});
    }
    const auto pickets = BoxesOf(fence);
    CHECK(pickets.size() == 10);
    for (int i = 0; i < 9; ++i) {
        const float gap = 0.1F * static_cast<float>(i) + 0.075F;
        CHECK(FreeAlong(pickets, {gap, 0.5F, -1.0F}, {0.0F, 0.0F, 1.0F}) < 0.0F);
        CHECK(FreeAlong(pickets, {gap - 0.05F, 0.5F, -1.0F}, {0.0F, 0.0F, 1.0F}) == 1.0F);
    }

    // Upright sheets, which have no surface at their sides either.
    Mesh sheets;
    sheets.Box({0.0F, -0.1F, 0.0F}, {1.0F, 0.0F, 2.05F});
    sheets.Quad({0.5F, 0.0F, 0.0F}, {0.5F, 1.0F, 0.0F}, {0.5F, 1.0F, 1.0F}, {0.5F, 0.0F, 1.0F});
    sheets.Quad({0.5F, 0.0F, 1.05F}, {0.5F, 1.0F, 1.05F}, {0.5F, 1.0F, 2.05F}, {0.5F, 0.0F, 2.05F});
    const auto panes = BoxesOf(sheets);
    CHECK(FreeAlong(panes, {-1.0F, 0.5F, 1.025F}, {1.0F, 0.0F, 0.0F}) < 0.0F);
    CHECK(FreeAlong(panes, {-1.0F, 0.5F, 0.98F}, {1.0F, 0.0F, 0.0F}) > 0.0F);

    // Round bars have no surface to cut at, and the gaps are narrower than a cell.
    Mesh railing;
    railing.Box({0.0F, 0.9F, -0.03F}, {2.0F, 1.0F, 0.03F});
    for (int i = 0; i < 15; ++i) AddRound(railing, {0.05F + 0.13F * static_cast<float>(i), 0.0F, 0.0F}, 0.015F, 0.9F, 32);
    const auto bars = BoxesOf(railing);
    CHECK(bars.size() == 16);
    for (int i = 0; i < 14; ++i) {
        const float bar = 0.05F + 0.13F * static_cast<float>(i);
        CHECK(FreeAlong(bars, {bar, 0.5F, -1.0F}, {0.0F, 0.0F, 1.0F}) > 0.0F);
        CHECK(FreeAlong(bars, {bar + 0.02F, 0.5F, -1.0F}, {0.0F, 0.0F, 1.0F}) < 0.0F);
        CHECK(FreeAlong(bars, {bar + 0.11F, 0.5F, -1.0F}, {0.0F, 0.0F, 1.0F}) < 0.0F);
    }
}

TEST_CASE("mesh_boxes: slopes and curves are covered, and by less than a cell more") {
    for (const Mesh& mesh : {Ramp(), Barrel()}) {
        const auto boxes = BoxesOf(mesh);
        // Rounded to 1/4096 m, a corner can be half of that outside.
        for (const M::Vec3 point : OnSurface(mesh)) CHECK(Outside(boxes, point) < 0.0003F);
        CHECK_FALSE(IsOverlapping(boxes));
    }
    const auto ramp = BoxesOf(Ramp());
    CHECK(Covers(ramp, {1.5F, 0.3F, 0.5F}));
    // A cell is 0.125 long and as high: no step is more than that over the slope at its lower end.
    for (float x = 0.01F; x < 1.8F; x += 0.05F) CHECK_FALSE(Covers(ramp, {x, x * 0.5F + 0.2F, 0.5F}));
    const auto barrel = BoxesOf(Barrel());
    CHECK(Covers(barrel, {0.0F, 0.5F, 0.0F}));
    for (int i = 0; i < 32; ++i) {
        const float angle = M::Pi / 16.0F * static_cast<float>(i);
        CHECK_FALSE(Covers(barrel, {0.69F * std::cos(angle), 0.5F, 0.69F * std::sin(angle)}));
    }
    // Smaller cells are nearer to it.
    const auto finer = BoxesOf(Barrel(), {.cell = 0.03125F});
    for (int i = 0; i < 32; ++i) {
        const float angle = M::Pi / 16.0F * static_cast<float>(i);
        CHECK_FALSE(Covers(finer, {0.55F * std::cos(angle), 0.5F, 0.55F * std::sin(angle)}));
    }
}

TEST_CASE("mesh_boxes: a mesh that is open somewhere gets a shell that does not grow it") {
    Mesh crate;
    crate.Box({-0.5F, 0.0F, -0.5F}, {0.5F, 1.0F, 0.5F}, false);
    const auto boxes = BoxesOf(crate);
    CHECK(IsSame(Around(boxes), {{-0.5F, 0.0F, -0.5F}, {0.5F, 1.0F, 0.5F}}));
    CHECK_FALSE(IsOverlapping(boxes));
    CHECK_FALSE(Covers(boxes, {0.0F, 0.5F, 0.0F}));
    const M::Vec3 middle{0.0F, 0.5F, 0.0F};
    const std::array<M::Vec3, 5> ways{
        {{1.0F, 0.0F, 0.0F}, {-1.0F, 0.0F, 0.0F}, {0.0F, -1.0F, 0.0F}, {0.0F, 0.0F, 1.0F}, {0.0F, 0.0F, -1.0F}}};
    for (const M::Vec3 way : ways) {
        CHECK(FreeAlong(boxes, middle - way * 2.0F, way) == 1.5F);          // from outside, its face
        CHECK(std::abs(FreeAlong(boxes, middle, way * -1.0F) - 0.48F) < 0.0003F); // from inside, 2 cm before it
    }

    // Open upwards, and so thin that a shell on one side would be out of the other.
    Mesh upturned = crate;
    for (M::Vec3& at : upturned.vertices) at.y = 1.0F - at.y;
    CHECK_FALSE(Covers(BoxesOf(upturned), middle));
    Mesh panel;
    panel.Box({-0.5F, 0.0F, 0.0F}, {0.5F, 1.0F, 0.0078125F}, false);
    CHECK(IsSame(Around(BoxesOf(panel)), {{-0.5F, 0.0F, 0.0F}, {0.5F, 1.0F, 0.0078125F}}));

    // A leg without its bottom stops what comes from any side, and is over its faces by less than a shell more.
    Mesh table;
    table.Box({-0.75F, 0.6875F, -0.375F}, {0.75F, 0.75F, 0.375F});
    for (const float x : {-0.75F, 0.6875F}) {
        for (const float z : {-0.375F, 0.3125F}) table.Box({x, 0.0F, z}, {x + 0.0625F, 0.6875F, z + 0.0625F}, false);
    }
    const auto legs = BoxesOf(table);
    CHECK_FALSE(IsOverlapping(legs));
    CHECK(IsSame(Around(legs), {{-0.75F, 0.0F, -0.375F}, {0.75F, 0.75F, 0.375F}}));
    const M::Vec3 leg{-0.71875F, 0.3F, -0.34375F};
    for (const M::Vec3 way : {ways[0], ways[1], ways[3], ways[4]}) {
        const float before = FreeAlong(legs, leg - way * 0.1F, way);
        CHECK(before > 0.0F);
        CHECK(before <= 0.1F - 0.03125F + 0.0001F);
        CHECK(before > 0.1F - 0.03125F - 0.0203F);
    }

    // A sheet across no axis: as thick as a shell, half to each side.
    Mesh sheet;
    sheet.Quad({0.0F, 1.0F, 0.0F}, {0.0F, 1.0F, 2.0F}, {3.0F, 1.0F, 2.0F}, {3.0F, 1.0F, 0.0F});
    const auto thin = BoxesOf(sheet, {.shell = 0.0625F});
    REQUIRE(thin.size() == 1);
    CHECK(IsSame(thin[0], {{0.0F, 0.96875F, 0.0F}, {3.0F, 1.03125F, 2.0F}}));
}

TEST_CASE("mesh_boxes: the winding, triangles without an area and parts that go through one another change nothing") {
    const auto same = [](const std::vector<M::Aabb>& a, const std::vector<M::Aabb>& b) {
        return std::ranges::equal(a, b, [](const M::Aabb& x, const M::Aabb& y) { return IsSame(x, y); });
    };
    const auto table = BoxesOf(Table());
    Mesh turned = Table();
    for (std::size_t i = 0; i < turned.triangles.size(); i += 3) std::swap(turned.triangles[i], turned.triangles[i + 1]);
    CHECK(same(BoxesOf(turned), table));
    Mesh more = Table();
    more.vertices.push_back({9.0F, 9.0F, 9.0F});
    const auto lonely = static_cast<std::uint32_t>(more.vertices.size() - 1);
    more.triangles.insert(more.triangles.end(), {0, 0, 1, lonely, lonely, lonely});
    CHECK(same(BoxesOf(more), table));

    // The legs go up through the top.
    Mesh through;
    through.Box({-0.75F, 0.6875F, -0.375F}, {0.75F, 0.75F, 0.375F});
    for (const float x : {-0.75F, 0.6875F}) {
        for (const float z : {-0.375F, 0.3125F}) through.Box({x, 0.0F, z}, {x + 0.0625F, 0.71875F, z + 0.0625F});
    }
    CHECK(same(BoxesOf(through), table));

    CHECK(BoxesOf({}).empty());
    CHECK(BoxesOf({{{0.0F, 0.0F, 0.0F}, {1.0F, 0.0F, 0.0F}, {2.0F, 0.0F, 0.0F}}, {0, 1, 2}}).empty());
}

TEST_CASE("mesh_boxes: more flat heights than it cuts at are still covered") {
    const auto stairsOf = [](const int steps) {
        Mesh mesh;
        for (int i = 0; i < steps; ++i) {
            const float at = static_cast<float>(i) / 64.0F;
            mesh.Box({at, 0.0F, 0.0F}, {at + 1.0F / 64.0F, at + 1.0F / 64.0F, 1.0F});
        }
        return mesh;
    };
    // 128 heights are as many as it cuts at, however close most of them are together.
    Mesh most = stairsOf(126);
    most.Box({126.0F / 64.0F, 0.0F, 0.0F}, {4.0F, 4.0F, 1.0F});
    CHECK(BoxesOf(most).size() == 127);
    constexpr int kSteps = 300;
    const Mesh stairs = stairsOf(kSteps);
    const auto boxes = BoxesOf(stairs);
    CHECK(IsSame(Around(boxes), {{0.0F, 0.0F, 0.0F}, {kSteps / 64.0F, kSteps / 64.0F, 1.0F}}));
    CHECK(boxes.size() < 200); // not one for each step
    // The stairs are on whole units; only the points between their corners are rounded.
    for (const M::Vec3 point : OnSurface(stairs)) {
        if (Outside(boxes, point) > 1.0e-6F) FAIL_CHECK("a point of the stairs is in no box");
    }
    // And by no more than two of the coarser cells, which are under 0.06.
    for (float x = 0.1F; x < 4.0F; x += 0.1F) CHECK_FALSE(Covers(boxes, {x, x + 0.14F, 0.5F}));

    // Three faces close together at the end of many, with a long way to the next: the last is the side of the hole.
    Mesh door = DoorFrame();
    door.Box({-1.0F, 0.0F, -0.015625F}, {-0.63671875F, 2.5F, 0.0F});
    door.Box({-1.0F, 1.0F, -0.046875F}, {-0.6328125F, 1.25F, -0.03125F});
    for (int i = 1; i <= 70; ++i) {
        const float x = -1.0F + static_cast<float>(i) / 256.0F;
        door.Box({x, 1.0F, -0.03125F}, {x + 1.0F / 512.0F, 1.25F, -0.015625F});
    }
    const auto carved = BoxesOf(door);
    CHECK(FreeAlong(carved, {-0.6F, 1.1F, -1.0F}, {0.0F, 0.0F, 1.0F}) < 0.0F);
    CHECK(FreeAlong(carved, {-0.63F, 1.1F, -1.0F}, {0.0F, 0.0F, 1.0F}) > 0.0F);
}

TEST_CASE("mesh_boxes: what is not a mesh is refused") {
    const std::vector<M::Vec3> corners{{0.0F, 0.0F, 0.0F}, {1.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F}};
    const auto refusal = [](const std::vector<M::Vec3>& vertices, const std::vector<std::uint32_t>& triangles) {
        const auto boxes = P3::BoxesOfMesh(vertices, triangles);
        REQUIRE_FALSE(boxes.has_value());
        CHECK(boxes.error().code == P3::Physics3dErrorCode::InvalidMesh);
        return boxes.error().detail;
    };
    refusal(corners, {0, 1});
    CHECK(refusal(corners, {0, 1, 3}) == "index 2");
    auto broken = corners;
    broken[1].y = std::numeric_limits<float>::quiet_NaN();
    CHECK(refusal(broken, {0, 1, 2}) == "vertex 1");
    broken[1].y = 2049.0F;
    CHECK(refusal(broken, {0, 1, 2}) == "vertex 1");
    CHECK(P3::BoxesOfMesh(std::vector<M::Vec3>{{2047.0F, 0.0F, 0.0F}, {2048.0F, 0.0F, 0.0F}, {2047.0F, 1.0F, 0.0F}},
                          std::vector<std::uint32_t>{0, 1, 2})
              .has_value());
    refusal({{0.0F, 0.0F, 0.0F}, {257.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F}}, {0, 1, 2});

    const std::vector<std::uint32_t> one{0, 1, 2};
    GYO_CHECK_ASSERTS(P3::BoxesOfMesh(corners, one, {.cell = 0.0F}));
    GYO_CHECK_ASSERTS(P3::BoxesOfMesh(corners, one, {.shell = std::numeric_limits<float>::infinity()}));
}

TEST_CASE("mesh_boxes: the largest mesh it takes is cut without a number running over") {
    Mesh hill;
    hill.vertices = {{-128.0F, -128.0F, -128.0F}, {128.0F, -128.0F, 128.0F}, {-128.0F, 128.0F, 128.0F}, {128.0F, 128.0F, -128.0F}};
    hill.triangles = {0, 1, 2, 0, 3, 1, 0, 2, 3, 1, 3, 2};
    const auto boxes = BoxesOf(hill);
    CHECK(Covers(boxes, {0.0F, 0.0F, 0.0F}));
    CHECK_FALSE(Covers(boxes, {-100.0F, 100.0F, -100.0F}));
    CHECK_FALSE(Covers(boxes, {100.0F, 100.0F, 100.0F}));
    for (const M::Vec3 point : OnSurface(hill)) CHECK(Outside(boxes, point) < 0.0003F);
}

// The numbers are from linux-x64, and windows-x64 has to give the same ones. The last bit of a position changes none here;
// it does only where the position is half way between two units.
TEST_CASE("mesh_boxes: the boxes are the same bits everywhere") {
    const auto digest = [](const std::vector<M::Aabb>& boxes) {
        const auto set = P3::BoxSet::Build(boxes);
        REQUIRE(set.has_value());
        return set->Digest();
    };
    // Its corners are written out: the sines of a platform are not what is tested.
    Mesh rock;
    rock.vertices = {{0.1F, 0.0F, 0.2F}, {0.9F, 0.05F, 0.1F}, {1.1F, 0.0F, 0.8F}, {0.3F, 0.02F, 1.05F}, {0.55F, 0.7F, 0.6F}};
    rock.triangles = {0, 1, 4, 1, 2, 4, 2, 3, 4, 3, 0, 4, 0, 2, 1, 0, 3, 2};
    CHECK(digest(BoxesOf(Table())) == 0xE8CBD36A1321745CULL);
    CHECK(digest(BoxesOf(DoorFrame())) == 0x39BAF86A9EBC962EULL);
    CHECK(digest(BoxesOf(Ramp())) == 0x1719AC9F66708ED9ULL);
    CHECK(digest(BoxesOf(rock)) == 0xC02B47E128B62B41ULL);
    for (const float towards : {-10.0F, 10.0F}) {
        Mesh moved = rock;
        for (M::Vec3& at : moved.vertices) {
            at = {std::nextafter(at.x, towards), std::nextafter(at.y, towards), std::nextafter(at.z, towards)};
        }
        CHECK(digest(BoxesOf(moved)) == digest(BoxesOf(rock)));
    }
}
