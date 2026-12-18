// timeline_model (docs/architecture/target/v2/timeline.zh-Hant.md section 4.1): a Product with world_asset content
// (the model Module's contract skinned_bar.fbx, made by Blender, and a gyo.timeline asset), world_timeline and
// timeline_model. A "model.node" segment track bound to the bone "Upper" writes that node's pose in model space,
// sampled from the clip "Rig|Bend", into the bound entity's Transform; the expected pose is ComputeModelSpace's.
// Also the asset path of world_timeline: a TimelinePlayer holding the timeline's Handle plays once it is loaded.
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>

#include <cmath>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "StoreSupport.hpp"
#include "WorldAssetSupport.hpp"
#include "engine/camera/CameraModule.hpp"
#include "engine/entity_ids/EntityIdsModule.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/model/Animation.hpp"
#include "engine/model/FbxLoader.hpp"
#include "engine/model/ModelData.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/timeline/TimelineLoader.hpp"
#include "engine/timeline_model/TimelineModelModule.hpp"
#include "engine/transform/Transform.hpp"
#include "engine/transform/TransformModule.hpp"
#include "engine/world_asset/AssetRequests.hpp"
#include "engine/world_asset/AssetView.hpp"
#include "engine/world_asset/WorldAssetModule.hpp"
#include "engine/world_time/TimeTypes.hpp"
#include "engine/world_time/WorldTimeModule.hpp"
#include "engine/world_timeline/WorldTimelineModule.hpp"

namespace K = GYO::Kernel;
namespace M = GYO::Engine::Math;
namespace Md = GYO::Engine::Model;
namespace O = GYO::Engine::Orchestration;
namespace T = GYO::Engine::Transform;
namespace TL = GYO::Engine::Timeline;
namespace WA = GYO::Engine::WorldAsset;
namespace WT = GYO::Engine::WorldTime;
namespace WTL = GYO::Engine::WorldTimeline;

namespace {

constexpr WT::Nanoseconds kFrame = 62'500'000; // 1/16 s

std::string ReadFile(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    REQUIRE(in.good());
    std::ostringstream text;
    text << in.rdbuf();
    return text.str();
}

O::RegisterRow Row(std::string name, const bool libraryOnly, std::vector<std::string> depends = {}) {
    O::RegisterRow row;
    row.name = std::move(name);
    row.kind = O::UnitKind::Module;
    row.libraryOnly = libraryOnly;
    row.defaultOn = !libraryOnly;
    row.depends = std::move(depends);
    return row;
}

O::RegisteredUnits Units() {
    O::RegisteredUnits units;
    units.rows.push_back(Row("entity_ids", false));
    units.modules.push_back({"entity_ids", std::make_unique<GYO::Engine::EntityIds::EntityIdsModule>()});
    units.rows.push_back(Row("world_time", false));
    units.modules.push_back({"world_time", std::make_unique<WT::WorldTimeModule>()});
    units.rows.push_back(Row("asset", true));
    units.rows.push_back(Row("world_asset", false, {"asset"}));
    units.modules.push_back({"world_asset", std::make_unique<WA::WorldAssetModule>()});
    units.rows.push_back(Row("transform", false));
    units.modules.push_back({"transform", std::make_unique<T::TransformModule>()});
    units.rows.push_back(Row("camera", false, {"transform"}));
    units.modules.push_back({"camera", std::make_unique<GYO::Engine::Camera::CameraModule>()});
    units.rows.push_back(Row("world_timeline", false, {"world_time", "world_asset", "transform", "camera"}));
    units.modules.push_back({"world_timeline", std::make_unique<WTL::WorldTimelineModule>()});
    units.rows.push_back(Row("timeline_model", false, {"world_timeline", "world_asset", "transform"}));
    units.modules.push_back({"timeline_model", std::make_unique<GYO::Engine::TimelineModel::TimelineModelModule>()});
    return units;
}

// A one-second timeline. Track 0: the entity bound as "cam" follows the bone "Upper" through the clip "Rig|Bend"
// (Blender names a clip after its armature) from 0.25 s to the end, from 0.1 s into the clip. Track 1: a clip the
// model does not have. Track 2: a model that fails to load.
constexpr const char* kTimeline = R"({
  "schema": "gyo.timeline", "version": 1, "duration": 1.0,
  "tracks": [
    { "kind": "model.node", "binding": "cam",
      "segments": [ { "start": 0.25, "end": 1.0, "asset": "test.rig", "clip": "Rig|Bend", "payload": "Upper", "offset": 0.1 } ] },
    { "kind": "model.node", "binding": "cam2",
      "segments": [ { "start": 0.0, "end": 1.0, "asset": "test.rig", "clip": "NoSuchClip", "payload": "Upper" } ] },
    { "kind": "model.node", "binding": "cam3",
      "segments": [ { "start": 0.0, "end": 1.0, "asset": "test.broken", "clip": "Rig|Bend", "payload": "Upper" } ] }
  ]
})";

// Only track 0 of kTimeline, so its issue is the only one.
constexpr const char* kSoloTimeline = R"({
  "schema": "gyo.timeline", "version": 1, "duration": 1.0,
  "tracks": [
    { "kind": "model.node", "binding": "cam",
      "segments": [ { "start": 0.25, "end": 1.0, "asset": "test.rig", "clip": "Rig|Bend", "payload": "Upper", "offset": 0.1 } ] }
  ]
})";

// The node's pose ComputeModelSpace gives at the clip time.
M::Matrix4 Expected(const Md::ModelData& model, const float clipTime) {
    const auto upper = model.FindNode("Upper");
    const auto bend = model.FindClip("Rig|Bend");
    REQUIRE(upper.has_value());
    REQUIRE(bend.has_value());
    std::vector<Md::LocalTransform> pose(model.nodes.size());
    Md::SampleClip(model.nodes, model.clips[*bend], clipTime, Md::Wrap::Clamp, pose);
    std::vector<M::Matrix4> space(model.nodes.size());
    Md::ComputeModelSpace(model.nodes, pose, space);
    return space[*upper];
}

// The written Transform is the matrix's pose: its translation, and rotation and scale take each axis where the
// matrix does (the FBX's ancestors carry a uniform scale, the centimetres Blender writes).
void CheckPose(const T::Transform& written, const M::Matrix4& expected) {
    CHECK_MESSAGE(written.translation.x == doctest::Approx(expected.values[12]).epsilon(1e-4), "[tm-node-translation]");
    CHECK(written.translation.y == doctest::Approx(expected.values[13]).epsilon(1e-4));
    CHECK(written.translation.z == doctest::Approx(expected.values[14]).epsilon(1e-4));
    CHECK(written.scale.x == doctest::Approx(written.scale.y).epsilon(1e-5));
    CHECK(written.scale.x == doctest::Approx(written.scale.z).epsilon(1e-5));
    for (const M::Vec3 axis : {M::Vec3{1, 0, 0}, M::Vec3{0, 1, 0}, M::Vec3{0, 0, 1}}) {
        const M::Vec3 ours = M::Rotate(written.rotation, axis) * written.scale.x;
        const M::Vec3 theirs = M::TransformVector(expected, axis);
        CHECK_MESSAGE(ours.x == doctest::Approx(theirs.x).epsilon(1e-4), "[tm-node-rotation]");
        CHECK(ours.y == doctest::Approx(theirs.y).epsilon(1e-4));
        CHECK(ours.z == doctest::Approx(theirs.z).epsilon(1e-4));
    }
}

struct Rig final {
    WorldAssetTest::Content content{"timeline-model"};
    AssetTest::ControlledExecutor executor;
    std::unique_ptr<O::Product> product;

    Rig() {
        content.Add("test.rig", "model", "models/skinned_bar.fbx",
                    ReadFile(std::string(GYO_MODEL_CONTRACT_DIR) + "/skinned_bar.fbx"))
            .Add("test.broken", "model", "models/broken.fbx", std::string("not a model"))
            .Add("test.shot", "timeline", "timelines/shot.json", std::string(kTimeline))
            .Add("test.solo", "timeline", "timelines/solo.json", std::string(kSoloTimeline))
            .Write();
        WA::AssetOptions options;
        options.contentRoot = content.Root();
        options.executor = &executor;
        O::ProductDescription d;
        d.name = "game";
        d.options.Set(options);
        O::WorldDescription w;
        w.name = "Main";
        w.prepare.push_back([](K::World& world) -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
            world.SetResource(WT::TimeSampling{kFrame, WT::SamplingMode::ManualDelta});
            return {};
        });
        d.worlds.push_back(std::move(w));
        auto built = O::Product::Build(std::move(d), Units());
        REQUIRE_MESSAGE(static_cast<bool>(built), (built ? std::string() : built.error().detail));
        product = std::move(*built);
        const auto* registry = std::as_const(product->Buffer()).Find<GYO::Engine::Asset::AssetLoaderRegistry>();
        REQUIRE(registry != nullptr);
        REQUIRE(static_cast<bool>(registry->Register<Md::FbxLoader>()));
        REQUIRE(static_cast<bool>(registry->Register<TL::TimelineLoader>()));
    }
    K::World& World() { return product->World("Main").GetWorld(); }
    // run false: the loads asked for stay queued this frame.
    void Frame(const bool run = true) {
        if (run) executor.RunAll();
        auto ran = product->RunFrame();
        REQUIRE_MESSAGE(static_cast<bool>(ran), (ran ? std::string() : ran.error().message + "\n" + ran.error().detail));
    }
};

} // namespace

TEST_CASE("timeline_model: a model.node track writes the node's model-space pose from the clip into the bound Transform") {
    Rig rig;
    K::World& w = rig.World();
    for (const K::EntityId id : {2u, 3u, 4u}) {
        w.Insert(id, T::Transform{});
        w.Insert(id, T::GlobalTransform{});
    }
    WTL::TimelinePlayer player;
    player.timeline = w.ResourceMut<WA::AssetRequests>()->Load<TL::Timeline>(GYO::Engine::Asset::AssetId("test.shot"));
    w.Insert(1, std::move(player));
    w.Insert(1, WTL::TimelineStatus{});
    WTL::TimelineBindings bindings;
    bindings.Set("cam", 2);
    bindings.Set("cam2", 3);
    bindings.Set("cam3", 4);
    w.Insert(1, std::move(bindings));

    // Until the timeline is loaded the playhead stays at 0 (world_timeline's asset path).
    rig.Frame(false);
    const float before = w.Get<WTL::TimelinePlayer>(1)->playhead.time;
    for (int i = 0; i < 8 && !w.Get<WTL::TimelineStatus>(1)->Ready(); ++i) rig.Frame();
    REQUIRE_MESSAGE(w.Get<WTL::TimelineStatus>(1)->Ready(), "[tm-timeline-asset] the timeline asset never became ready");
    CHECK(before == 0.0F);
    // Play into the segment, with the model loaded.
    for (int i = 0; i < 8; ++i) rig.Frame();
    const float time = w.Get<WTL::TimelinePlayer>(1)->playhead.time;
    REQUIRE(time > 0.25F);
    REQUIRE(time < 1.0F);

    const auto* view = std::as_const(w).Resource<WA::AssetView>();
    const Md::ModelData* model = view->Get(w.ResourceMut<WA::AssetRequests>()->Load<Md::ModelData>(
        GYO::Engine::Asset::AssetId("test.rig")));
    REQUIRE(model != nullptr);
    // The segment's payload names the node followed, not the binding's name ("cam").
    CheckPose(*w.Get<T::Transform>(2), Expected(*model, 0.1F + (time - 0.25F)));

    // A clip the model does not have and a model that failed to load: NoSource, on those tracks only.
    const auto& issues = w.Get<WTL::TimelineStatus>(1)->issues;
    REQUIRE_MESSAGE(issues.size() == 2, "[tm-kind-registered] the tracks the System reads have another issue");
    CHECK_MESSAGE(issues[0].track == 1, "[tm-no-clip-issue]");
    CHECK(issues[0].code == WTL::TimelineIssueCode::NoSource);
    CHECK_MESSAGE(issues[1].track == 2, "[tm-failed-model-issue]");
    CHECK(issues[1].code == WTL::TimelineIssueCode::NoSource);

    // Played to its end (the segment ends with the timeline): held at the segment's end, as a curve holds its last key.
    for (int i = 0; i < 16; ++i) rig.Frame();
    REQUIRE(w.Get<WTL::TimelinePlayer>(1)->playhead.time == 1.0F);
    INFO("[tm-end-held] the pose at the segment's end");
    CheckPose(*w.Get<T::Transform>(2), Expected(*model, 0.1F + 0.75F));
}

TEST_CASE("timeline_model: a model that loads after the timeline was skipped is written by a player that holds, not by one that let go") {
    // A short cutscene skipped early: the playhead is at its end before the model arrives.
    for (const auto holding : {WTL::TimelineHolding::Release, WTL::TimelineHolding::Hold}) {
        CAPTURE(static_cast<int>(holding));
        Rig rig;
        K::World& w = rig.World();
        w.Insert(2, T::Transform{});
        w.Insert(2, T::GlobalTransform{});
        WTL::TimelinePlayer player;
        player.timeline = w.ResourceMut<WA::AssetRequests>()->Load<TL::Timeline>(GYO::Engine::Asset::AssetId("test.solo"));
        player.afterEnd = holding;
        w.Insert(1, std::move(player));
        w.Insert(1, WTL::TimelineStatus{});
        WTL::TimelineBindings bindings;
        bindings.Set("cam", 2);
        w.Insert(1, std::move(bindings));
        // Only the timeline's load runs: the model its segment names, its dependency, is queued as it loads and stays
        // queued.
        REQUIRE(rig.executor.Pending() == 1);
        REQUIRE(rig.executor.RunNext());
        for (int i = 0; i < 8 && !w.Get<WTL::TimelineStatus>(1)->Ready(); ++i) rig.Frame(false);
        REQUIRE(w.Get<WTL::TimelineStatus>(1)->Ready());
        // The model's load is asked for but not run yet; the player is skipped to its end meanwhile.
        w.GetMut<WTL::TimelinePlayer>(1)->Skip();
        for (int i = 0; i < 3; ++i) rig.Frame(false);
        REQUIRE(w.Get<WTL::TimelinePlayer>(1)->playhead.time == 1.0F);
        const auto issues = [&w]() -> const std::vector<WTL::TimelineIssue>& {
            return w.Get<WTL::TimelineStatus>(1)->issues;
        };
        REQUIRE_MESSAGE(issues().size() == 1, "[tm-waiting-issue] a model still loading left no issue");
        CHECK_MESSAGE(issues()[0].code == WTL::TimelineIssueCode::Waiting, "[tm-waiting-issue]");
        for (int i = 0; i < 4; ++i) rig.Frame(); // the model loads; the playhead stays at the end
        const auto* view = std::as_const(w).Resource<WA::AssetView>();
        const Md::ModelData* model = view->Get(w.ResourceMut<WA::AssetRequests>()->Load<Md::ModelData>(
            GYO::Engine::Asset::AssetId("test.rig")));
        REQUIRE(model != nullptr);
        const T::Transform& written = *w.Get<T::Transform>(2);
        if (holding == WTL::TimelineHolding::Release) {
            CHECK_MESSAGE(written.translation.x == 0.0F, "[tm-release-no-retry] a player that let go wrote the late model");
            CHECK(written.translation.y == 0.0F);
            CHECK(written.translation.z == 0.0F);
            CHECK(written.scale.x == 1.0F);
            REQUIRE(issues().size() == 1);
            CHECK(issues()[0].code == WTL::TimelineIssueCode::Waiting);
        } else {
            INFO("[tm-late-model] the pose at the segment's end, written after the model arrived");
            CheckPose(written, Expected(*model, 0.1F + 0.75F));
            CHECK(issues().empty());
        }
    }
}
