// Playback: the clock, the pose drawn, the events a step passes (the model Module's CrossedEvents), and a clip moved
// onto a mesh model by node names.
#include "TestSupport.hpp"

#include "model_viewer/Files.hpp"
#include "model_viewer/Playback.hpp"

#include "engine/model/Animation.hpp"

#include <vector>

using namespace model_viewer;
using namespace model_viewer_tests;
namespace Model = GYO::Engine::Model;
namespace Math = GYO::Engine::Math;

namespace {

// Two nodes; the clip moves the second from y 1 to y 3 over 2.5 s.
Model::ModelData Rig() {
    Model::ModelData model;
    model.nodes.push_back({.name = "root"});
    model.nodes.push_back({.name = "joint", .parent = 0, .rest = {.translation = {0.0F, 1.0F, 0.0F}}});
    Model::AnimationClip reload;
    reload.name = "Armature|Reload";
    reload.duration = 2.5F;
    reload.nodeCount = 2;
    Model::Track track;
    track.node = 1;
    track.translation.times = {0.0F, 2.5F};
    track.translation.values = {{0.0F, 1.0F, 0.0F}, {0.0F, 3.0F, 0.0F}};
    reload.tracks.push_back(track);
    model.clips.push_back(reload);
    REQUIRE(Model::Validate(model));
    return model;
}

// The same joint under another root, in another order, with a node of its own.
Model::ModelData Mesh() {
    Model::ModelData model;
    model.nodes.push_back({.name = "mesh_root"});
    model.nodes.push_back({.name = "root", .parent = 0});
    model.nodes.push_back({.name = "joint", .parent = 1, .rest = {.translation = {0.0F, 1.0F, 0.0F}}});
    REQUIRE(Model::Validate(model));
    return model;
}

ClipEvents Events(std::vector<double> seconds) {
    ClipEvents clip{.model = "/a.fbx", .clip = "Take", .events = {}};
    for (const double each : seconds) clip.events.push_back({.seconds = each, .name = "e"});
    return clip;
}

} // namespace

TEST_CASE("The clock moves by wall time times speed; it loops or holds the end") {
    PlaybackClock clock{.durationSeconds = 2.0, .speed = 0.5, .loop = true, .playing = true, .seconds = 0.0};
    auto step = clock.Advance(1.0);
    REQUIRE(step);
    CHECK(step->from == 0.0);
    CHECK(step->to == 0.5);
    CHECK(clock.seconds == 0.5);
    clock.speed = 2.0;
    step = clock.Advance(1.0); // 0.5 + 2 = 2.5: once round
    REQUIRE(step);
    CHECK(step->to == 2.5);
    CHECK(clock.seconds == 0.5);

    clock.loop = false;
    step = clock.Advance(1.0);
    REQUIRE(step);
    CHECK(step->to == 2.0);
    CHECK(clock.seconds == 2.0);
    CHECK_FALSE(clock.playing);
    CHECK_FALSE(clock.Advance(1.0)); // paused

    clock.playing = true;
    CHECK_FALSE(clock.Advance(-1.0));
    clock.Seek(5.0);
    CHECK(clock.seconds == 2.0);
    clock.Seek(-1.0);
    CHECK(clock.seconds == 0.0);
}

TEST_CASE("The pose is the clip at the clock's seconds, or the rest pose without a clip") {
    const Model::ModelData model = Rig();
    std::vector<Model::LocalTransform> pose(model.nodes.size());
    PlaybackClock clock{.durationSeconds = 2.5, .seconds = 1.25};
    PreviewPose(model, &model.clips[0], clock, pose);
    CHECK(pose[1].translation.y == doctest::Approx(2.0));
    PreviewPose(model, nullptr, clock, pose);
    CHECK(pose[1].translation.y == 1.0F);
}

TEST_CASE("A step crosses the events in [from, to), and across a loop's end each once") {
    const ClipEvents clip = Events({0.0, 0.5, 1.0});
    const PlaybackClock clock{.durationSeconds = 2.0, .loop = true};
    CHECK(CrossedEvents(clip, {.from = 0.0, .to = 0.5}, clock) == std::vector<std::size_t>{0});
    CHECK(CrossedEvents(clip, {.from = 0.5, .to = 1.5}, clock) == std::vector<std::size_t>{1, 2});
    CHECK(CrossedEvents(clip, {.from = 1.5, .to = 2.25}, clock) == std::vector<std::size_t>{0});
    const PlaybackClock clamped{.durationSeconds = 2.0, .loop = false};
    // A clamped clip's last step reaches the end and crosses what is there.
    CHECK(CrossedEvents(Events({2.0}), {.from = 1.5, .to = 2.0}, clamped) == std::vector<std::size_t>{0});
}

TEST_CASE("An event after the clip's end is never crossed") {
    const PlaybackClock clock{.durationSeconds = 1.0, .loop = true};
    CHECK(CrossedEvents(Events({0.5, 3.0}), {.from = 0.0, .to = 4.0}, clock) == std::vector<std::size_t>{0});
}

TEST_CASE("A clip moved onto a mesh model by node names gives the bound nodes the same pose") {
    const Model::ModelData rig = Rig();
    const Model::ModelData mesh = Mesh();
    auto moved = MoveClip(rig, rig.clips[0], mesh);
    REQUIRE(moved);
    CHECK(moved->unboundTargetNodes == 1); // mesh_root
    std::vector<Model::LocalTransform> source(rig.nodes.size());
    std::vector<Model::LocalTransform> target(mesh.nodes.size());
    for (const float seconds : {0.0F, 1.0F, 2.5F}) {
        Model::SampleClip(rig.nodes, rig.clips[0], seconds, Model::Wrap::Clamp, source);
        Model::SampleClip(mesh.nodes, moved->clip, seconds, Model::Wrap::Clamp, target);
        CHECK(target[2].translation.y == doctest::Approx(source[1].translation.y));
    }
}

TEST_CASE("A model is read by the model Module's loader and described") {
    auto model = LoadModel(Utf8(kTriangle));
    REQUIRE(model);
    REQUIRE(model->clips.size() == 1);
    CHECK(model->clips[0].name == "Take");
    const std::string text = DescribeModel(*model);
    CHECK(text.find("clips: 1\n  Take: 0.067 s, ") != std::string::npos);
    auto refused = LoadModel(Utf8(kFixtures / "README.md"));
    REQUIRE_FALSE(refused);
    CHECK(refused.error().code == ErrorCode::InvalidModel);
}
