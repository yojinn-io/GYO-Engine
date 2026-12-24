// The players' hit shapes are fitted to the model, not written by hand (pvp-hitbox-fit declaration, section 9).
//
// characters/player/hitbox.json is written by the skipped case "world: write the players' hit shapes", run on its own
// with -tc="world: write the players' hit shapes" --no-skip (a few minutes): what each shape is for, and where it
// starts, is player_fit.json beside this file. After another model, or poses the shapes do not hold in (the coverage
// test says so), run it, then the coverage test, then record the shapes of the pose baseline anew
// (AnimationBaselineTests.cpp; its bones must not change). The shipped content must load for it to run: where bones or
// parts have other names now, put them into hitbox.json by hand first, with any sizes.
#include <doctest/doctest.h>

#include "HitboxFit.hpp"
#include "JsonTestSupport.hpp"
#include "PoseCases.hpp"
#include "WorldTestSupport.hpp"

#include "engine/json/Document.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <fstream>
#include <numeric>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

using namespace object_fps_pvp::test;
namespace C = object_fps_pvp::character;
namespace J = GYO::Engine::Json;

namespace {

constexpr const char* kFitPath = PVP_TEST_DATA_DIR "/../hitbox/player_fit.json";
constexpr const char* kShapesPath = PVP_CONTENT_ROOT "/characters/player/hitbox.json";

// The body in a case at the origin, its triangles by the node they hang on.
FitPose PoseFor(const C::CharacterRig& rig, const std::string& name) {
    const std::vector<Math::Matrix4> modelSpace = PoseOf(rig, CasesNamed(std::array{name.c_str()}).front());
    const Math::Matrix4 toWorld = C::BodyToWorld(rig, {0, 0, 0}, 0.0F);
    std::vector<std::size_t> itself(rig.body->nodes.size());
    std::iota(itself.begin(), itself.end(), std::size_t{0});
    FitPose pose{SkinSurface(*rig.body, modelSpace, toWorld, itself), {}};
    for (const Math::Matrix4& node : modelSpace) pose.nodes.push_back(Math::Multiply(toWorld, node));
    return pose;
}

std::uint32_t NodeNamed(const C::CharacterRig& rig, const std::string& name) {
    const std::optional<std::uint32_t> node = rig.body->FindNode(name);
    REQUIRE_MESSAGE(node.has_value(), "the body has no node " << name);
    return *node;
}

// A node and everything under it.
std::vector<std::uint32_t> Under(const C::CharacterRig& rig, const std::uint32_t top) {
    std::vector<std::uint32_t> under{top};
    for (std::uint32_t n = top + 1; n < rig.body->nodes.size(); ++n) {
        if (std::find(under.begin(), under.end(), rig.body->nodes[n].parent) != under.end()) under.push_back(n);
    }
    return under;
}

// An end as the file starts it: so many metres beside a node, along the world's axes in the start pose.
std::array<double, 3> EndOf(const C::CharacterRig& rig, const J::Value& value, const std::uint32_t node, const FitPose& start) {
    const J::ObjectView end = AsObject(value);
    OnlyMembers(end, {"node", "beside"}, "an end");
    const std::vector<double> beside = AsNumbers(Field(end, "beside"));
    REQUIRE(beside.size() == 3);
    const Math::Matrix4& of = start.nodes[NodeNamed(rig, AsText(Field(end, "node")))];
    const auto inverse = Math::Inverse(start.nodes[node]);
    REQUIRE(inverse.has_value());
    const Math::Vec3 at = Math::TransformPoint(*inverse, Math::Vec3{of.values[12] + static_cast<float>(beside[0]), of.values[13] + static_cast<float>(beside[1]),
                                                                    of.values[14] + static_cast<float>(beside[2])});
    return {at.x, at.y, at.z};
}

FitTask TaskOf(const C::CharacterRig& rig, const J::ObjectView& shape, const FitPose& start) {
    OnlyMembers(shape, {"part", "node", "from", "to", "radius", "surface", "surface_under", "least_along"}, "a shape to fit");
    FitTask task;
    task.capsule.node = NodeNamed(rig, AsText(Field(shape, "node")));
    task.capsule.from = EndOf(rig, Field(shape, "from"), task.capsule.node, start);
    task.capsule.to = EndOf(rig, Field(shape, "to"), task.capsule.node, start);
    task.capsule.radius = AsNumber(Field(shape, "radius"));
    if (const auto under = shape.Find("surface_under")) {
        task.surface = Under(rig, NodeNamed(rig, AsText(*under)));
    } else {
        for (const J::Value name : AsArray(Field(shape, "surface"))) task.surface.push_back(NodeNamed(rig, AsText(name)));
    }
    if (const auto least = shape.Find("least_along")) task.leastAlong = AsNumber(*least);
    return task;
}

FitRules RulesOf(const J::ObjectView& file) {
    OnlyMembers(file, {"version", "outside_cost", "square", "rounds", "least_step", "least_radius", "poses", "views", "start_pose", "label_part", "groups"},
                      "player_fit.json");
    FitRules rules;
    for (const J::Value view : AsArray(Field(file, "views"))) {
        const std::vector<double> angles = AsNumbers(view);
        REQUIRE(angles.size() == 2);
        rules.views.push_back({static_cast<float>(angles[0]), static_cast<float>(angles[1])});
    }
    rules.square = static_cast<float>(AsNumber(Field(file, "square")));
    rules.outsideCost = AsNumber(Field(file, "outside_cost"));
    rules.rounds = AsNumbers(Field(file, "rounds"));
    rules.leastStep = AsNumber(Field(file, "least_step"));
    rules.leastRadius = AsNumber(Field(file, "least_radius"));
    return rules;
}

// To a tenth of a millimetre of a radius, and a third of one of an end (the body's unit is about three metres).
std::string Four(const double value) {
    char text[32];
    std::snprintf(text, sizeof text, "%.4f", value);
    return std::string(text) == "-0.0000" ? "0.0000" : text;
}
std::string Vector(const std::array<double, 3>& v) { return "[" + Four(v[0]) + ", " + Four(v[1]) + ", " + Four(v[2]) + "]"; }

} // namespace

TEST_CASE("world: write the players' hit shapes" * doctest::skip()) {
    const C::CharacterRig& rig = *ShippedContent()->characters.Player().rig;
    const std::optional<std::string> text = ReadText(kFitPath);
    REQUIRE(text.has_value());
    const auto document = J::Parse(*text);
    REQUIRE(document.has_value());
    const J::ObjectView file = AsObject(document->Root());
    REQUIRE(AsNumber(Field(file, "version")) == 1);

    std::vector<FitPose> poses;
    for (const J::Value name : AsArray(Field(file, "poses"))) poses.push_back(PoseFor(rig, AsText(name)));
    const FitPose start = PoseFor(rig, AsText(Field(file, "start_pose")));
    const FitRules rules = RulesOf(file);

    std::ostringstream shapes;
    for (const J::Value value : AsArray(Field(file, "groups"))) {
        std::vector<FitTask> tasks;
        std::vector<std::string> parts;
        for (const J::Value shape : AsArray(value)) {
            tasks.push_back(TaskOf(rig, AsObject(shape), start));
            parts.push_back(AsText(Field(AsObject(shape), "part")));
        }
        const std::vector<FitCapsule> fitted = FitCapsules(poses, tasks, rules, static_cast<double>(rig.scale));
        for (std::size_t i = 0; i < fitted.size(); ++i) {
            const std::string bone = "\"" + rig.body->nodes[fitted[i].node].name + "\"";
            shapes << (shapes.tellp() > 0 ? ",\n" : "") << "    {\"part\": \"" << parts[i] << "\", \"kind\": \"capsule\", \"from\": " << bone << ", \"to\": " << bone
                   << ", \"offset\": " << Vector(fitted[i].from) << ", \"offset_to\": " << Vector(fitted[i].to) << ", \"radius\": " << Four(fitted[i].radius) << "}";
        }
    }
    std::ofstream written(kShapesPath, std::ios::binary);
    written << "{\n  \"version\": 2,\n  \"character_asset_id\": \"object_fps_pvp.player.character\",\n  \"label_part\": \""
                                                 << AsText(Field(file, "label_part")) << "\",\n  \"shapes\": [\n"
                                                 << shapes.str() << "\n  ]\n}\n";
    written.close();
    REQUIRE_MESSAGE(written.good(), "not written: " << std::string(kShapesPath));
    MESSAGE("wrote " << std::string(kShapesPath));
}

TEST_CASE("world: a capsule fitted to a known surface fills it and stays inside (pvp-hitbox-fit)") {
    // A post 20 cm square and 80 cm high; the capsule starts thin and short along its middle.
    FitPose pose{BoxSurface({0.1F, 0.4F, 0.1F}), {Math::Matrix4{}}};
    FitTask task;
    task.capsule = {0, {0.0, -0.1, 0.0}, {0.0, 0.15, 0.0}, 0.04};
    task.surface = {0};
    const FitRules rules{{{0.0F, 0.0F}, {45.0F, 0.0F}, {90.0F, 0.0F}, {0.0F, 20.0F}}, 0.01F, 10.0, {0.04, 0.02, 0.01}, 0.0012, 0.015};
    const FitCapsule fitted = FitCapsules(std::array{pose}, std::array{task}, rules, 1.0).front();

    C::HitShape shape;
    shape.a = {static_cast<float>(fitted.from[0]), static_cast<float>(fitted.from[1]), static_cast<float>(fitted.from[2])};
    shape.b = {static_cast<float>(fitted.to[0]), static_cast<float>(fitted.to[1]), static_cast<float>(fitted.to[2])};
    shape.radius = static_cast<float>(fitted.radius);
    // Seen from the front, the post less the corners round a 10 cm end takes from it: 1 - (4 - pi) r^2 / area.
    const Coverage front = MeasureCoverage(pose.surface, std::array{shape}, {}, 0.01F);
    CHECK_MESSAGE(front.shapes.Share() <= 0.02, "[pvp-hitbox-fit-inside] " << front.shapes.Share());
    CHECK_MESSAGE(front.model.Share() <= 0.12, "[pvp-hitbox-fit-fills] " << front.model.Share());

    // An end that may not go lower than where it starts, and starts a rounding below: it stays there, and the rest grows.
    task.leastAlong = -0.1;
    task.capsule.from[1] = -0.1 - 1e-7;
    const FitCapsule held = FitCapsules(std::array{pose}, std::array{task}, rules, 1.0).front();
    CHECK_MESSAGE(std::min(held.from[1], held.to[1]) >= -0.1, "[pvp-hitbox-fit-least] " << held.from[1]);
    CHECK_MESSAGE(held.radius > 0.08, "[pvp-hitbox-fit-least] radius " << held.radius);
}
