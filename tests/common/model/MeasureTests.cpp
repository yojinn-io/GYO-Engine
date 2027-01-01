#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest/doctest.h"

#include <cmath>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "engine/model/Measure.hpp"

// Measuring a model (model.zh-Hant.md section 2.3), on node lists written here.

using namespace GYO::Engine;
using Math::Vec3;
using Model::ModelData;

namespace {

Model::Node At(std::string name, const std::uint32_t parent, const Vec3 translation, const Vec3 scale = {1.0F, 1.0F, 1.0F}) {
    return {.name = std::move(name), .parent = parent, .rest = {.translation = translation, .rotation = {}, .scale = scale}};
}

// root > hip > spare > hand > ring, and root > hat. The skin moves hip and hand.
ModelData Small(const float handHeight = 0.5F) {
    ModelData model;
    model.nodes = {At("root", Model::kNoParent, {}),    At("hip", 0, {0.0F, 1.0F, 0.0F}), At("spare", 1, {}),
                   At("hand", 2, {0.2F, handHeight, 0.0F}), At("ring", 3, {}),            At("hat", 0, {0.0F, 2.0F, 0.0F})};
    Model::Skin skin;
    skin.joints = {3, 1};
    skin.inverseBindMatrices.resize(2);
    model.skins = {skin};
    return model;
}

Model::AnimationClip Clip(const std::string& name, const std::uint32_t node, const std::vector<Vec3>& scales) {
    Model::Track track;
    track.node = node;
    for (std::size_t i = 0; i < scales.size(); ++i) track.scale.times.push_back(static_cast<float>(i));
    track.scale.values = scales;
    Model::AnimationClip clip;
    clip.name = name;
    clip.nodeCount = 6;
    clip.duration = 1.0F;
    clip.tracks = {track};
    return clip;
}

bool Same(const Vec3 a, const Vec3 b) { return Math::Distance(a, b) < 1.0e-5F; }

} // namespace

TEST_CASE("BonesOf: what a skin moves and what is between two of them") {
    CHECK_MESSAGE((Model::BonesOf(Small()) == std::vector<bool>{false, true, true, true, false, false}),
                  "[mm-bones] not the root above them, nor what hangs from the last");
    ModelData none = Small();
    none.skins.clear();
    CHECK(Model::BonesOf(none) == std::vector<bool>(6, false));
}

TEST_CASE("RestNodes places every node by those above it") {
    const auto nodes = Model::RestNodes(Small());
    REQUIRE(nodes.size() == 6);
    CHECK_MESSAGE((Same(Math::TransformPoint(nodes[4], {}), {0.2F, 1.5F, 0.0F})), "[mm-rest]");
}

TEST_CASE("FindScaled: the nodes at rest and then each clip's, in order, by the axis farthest from 1") {
    ModelData model = Small();
    CHECK(Model::FindScaled(model, 1.0e-4F).empty());
    model.nodes[1].rest.scale = {1.0F, 1.0F, 1.00005F};
    CHECK_MESSAGE(Model::FindScaled(model, 1.0e-4F).empty(), "[mm-scaled-tolerance] within the caller's tolerance");
    CHECK_MESSAGE(Model::FindScaled(model, 1.0e-5F).size() == 1, "[mm-scaled-tolerance] not within a smaller one");

    model.nodes[3].rest.scale = {1.1F, 0.5F, 1.0F};
    model.nodes[5].rest.scale = {1.0F, 1.0F, 3.0F};
    model.clips = {Clip("still", 1, {{1.0F, 1.0F, 1.0F}}), Clip("swell", 2, {{1.0F, 1.0F, 1.0F}, {1.0F, 1.2F, 1.0F}, {9.0F, 1.0F, 1.0F}})};
    const auto found = Model::FindScaled(model, 1.0e-4F);
    REQUIRE(found.size() == 3);
    CHECK(found[0].node == 3);
    CHECK_FALSE(found[0].clip.has_value());
    CHECK_MESSAGE(found[0].factor == 0.5F, "[mm-scaled-farthest]");
    CHECK(found[1].node == 5);
    CHECK(found[1].factor == 3.0F);
    CHECK(found[2].node == 2);
    REQUIRE(found[2].clip.has_value());
    CHECK_MESSAGE(*found[2].clip == 1, "[mm-scaled-clip] the clip, by its place");
    CHECK_MESSAGE(found[2].factor == 1.2F, "[mm-scaled-clip] at the first key that scales");
}

TEST_CASE("RestDifference: the bones both have, where each has them") {
    const ModelData model = Small(0.5F);
    ModelData other = Small(0.7F);
    // Another order, and no "spare".
    other.nodes = {At("hand", Model::kNoParent, {0.2F, 1.7F, 0.0F}), At("hip", Model::kNoParent, {0.0F, 1.0F, 0.0F}),
                   At("hat", Model::kNoParent, {})};
    other.skins.clear();
    const auto shared = Model::RestDifference(model, other);
    REQUIRE_MESSAGE(shared.size() == 2, "[mm-shared] neither a bone only one has nor a node that is no bone");
    CHECK(shared[0].node == 1);
    CHECK(Same(shared[0].at, shared[0].otherAt));
    CHECK(shared[1].node == 3);
    CHECK_MESSAGE((Same(shared[1].at, {0.2F, 1.5F, 0.0F})), "[mm-shared-at]");
    CHECK_MESSAGE((Same(shared[1].otherAt, {0.2F, 1.7F, 0.0F})), "[mm-shared-at] of the other");
}
