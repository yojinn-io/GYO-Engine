// timeline_render (render-pipeline G declaration section 3, 判定 G3-1): a Product with world_time (a manual step),
// world_asset (no content), transform, camera, world_render, world_timeline and timeline_render; players with timelines
// made in the test (no asset content), bound to a camera with a DepthOfField. Tags "[tr-...]" are the mutants'
// expectations.
#include <doctest/doctest.h>

#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "engine/camera/CameraModule.hpp"
#include "engine/entity_ids/EntityIdsModule.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/render/Drawables.hpp"
#include "engine/timeline/Timeline.hpp"
#include "engine/timeline_render/TimelineRenderModule.hpp"
#include "engine/transform/TransformModule.hpp"
#include "engine/world_asset/WorldAssetModule.hpp"
#include "engine/world_render/WorldRenderModule.hpp"
#include "engine/world_time/TimeTypes.hpp"
#include "engine/world_time/WorldTimeModule.hpp"
#include "engine/world_timeline/WorldTimelineModule.hpp"

namespace K = GYO::Kernel;
namespace O = GYO::Engine::Orchestration;
namespace R = GYO::Engine::Render;
namespace TL = GYO::Engine::Timeline;
namespace TR = GYO::Engine::TimelineRender;
namespace WT = GYO::Engine::WorldTime;
namespace WTL = GYO::Engine::WorldTimeline;

namespace {

// One frame: 1/16 s.
constexpr WT::Nanoseconds kFrame = 62'500'000;

O::RegisterRow Row(std::string name, const bool libraryOnly, std::vector<std::string> depends = {}) {
    O::RegisterRow row;
    row.name = std::move(name);
    row.kind = O::UnitKind::Module;
    row.libraryOnly = libraryOnly;
    row.defaultOn = !libraryOnly;
    row.depends = std::move(depends);
    return row;
}

std::unique_ptr<O::Product> Make() {
    O::RegisteredUnits units;
    units.rows.push_back(Row("entity_ids", false));
    units.modules.push_back({"entity_ids", std::make_unique<GYO::Engine::EntityIds::EntityIdsModule>()});
    units.rows.push_back(Row("world_time", false));
    units.modules.push_back({"world_time", std::make_unique<WT::WorldTimeModule>()});
    units.rows.push_back(Row("asset", true));
    units.rows.push_back(Row("world_asset", false, {"asset"}));
    units.modules.push_back({"world_asset", std::make_unique<GYO::Engine::WorldAsset::WorldAssetModule>()});
    units.rows.push_back(Row("transform", false));
    units.modules.push_back({"transform", std::make_unique<GYO::Engine::Transform::TransformModule>()});
    units.rows.push_back(Row("camera", false, {"transform"}));
    units.modules.push_back({"camera", std::make_unique<GYO::Engine::Camera::CameraModule>()});
    units.rows.push_back(Row("render", true));
    units.rows.push_back(Row("world_render", false, {"render", "transform", "camera"}));
    units.modules.push_back({"world_render", std::make_unique<GYO::Engine::WorldRender::WorldRenderModule>()});
    units.rows.push_back(Row("world_timeline", false, {"world_time", "world_asset", "transform", "camera"}));
    units.modules.push_back({"world_timeline", std::make_unique<WTL::WorldTimelineModule>()});
    units.rows.push_back(Row("timeline_render", false, {"world_timeline", "render", "world_render"}));
    units.modules.push_back({"timeline_render", std::make_unique<TR::TimelineRenderModule>()});
    O::ProductDescription d;
    d.name = "game";
    O::WorldDescription w;
    w.name = "Main";
    w.prepare.push_back([](K::World& world) -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
        world.SetResource(WT::TimeSampling{kFrame, WT::SamplingMode::ManualDelta});
        return {};
    });
    d.worlds.push_back(std::move(w));
    auto built = O::Product::Build(std::move(d), std::move(units));
    REQUIRE_MESSAGE(static_cast<bool>(built), (built ? std::string() : built.error().detail));
    return std::move(*built);
}

K::World& WorldOf(O::Product& p) { return p.World("Main").GetWorld(); }

void Frames(O::Product& p, const int count = 1) {
    for (int i = 0; i < count; ++i) {
        auto ran = p.RunFrame();
        REQUIRE_MESSAGE(static_cast<bool>(ran), (ran ? std::string() : ran.error().message + "\n" + ran.error().detail));
    }
}

TL::Track Curve(std::string kind, std::vector<float> times, std::vector<float> values) {
    TL::CurveKeys<float> keys;
    keys.interps.assign(times.size(), TL::Interp::Linear);
    keys.times = std::move(times);
    keys.values = std::move(values);
    return TL::Track{std::move(kind), "shot", TL::CurveValues{std::move(keys)}};
}

// A quarter second (four frames): the focus pulled from 10 to 2, the aperture opened from f/8 to f/2.
std::shared_ptr<const TL::Timeline> Pull() {
    TL::TimelineData data;
    data.duration = 0.25F;
    data.tracks.push_back(Curve(std::string(TR::kFocalDistanceKind), {0.0F, 0.25F}, {10.0F, 2.0F}));
    data.tracks.push_back(Curve(std::string(TR::kApertureFStopsKind), {0.0F, 0.25F}, {8.0F, 2.0F}));
    auto made = TL::Timeline::Make(std::move(data));
    REQUIRE(made);
    return std::make_shared<const TL::Timeline>(std::move(made).value());
}

// Entity 1 plays the pull with "shot" bound to entity 3.
void Play(K::World& w) {
    WTL::TimelinePlayer player;
    player.timeline = Pull();
    w.Insert(1, std::move(player));
    w.Insert(1, WTL::TimelineStatus{});
    WTL::TimelineBindings bindings;
    bindings.Set("shot", 3);
    w.Insert(1, std::move(bindings));
}

} // namespace

TEST_CASE("timeline_render: its two kinds are registered as float curves") {
    auto p = Make();
    const auto* kinds = WorldOf(*p).Resource<WTL::TimelineKinds>();
    REQUIRE(kinds != nullptr);
    CHECK_MESSAGE((kinds->Find(TR::kFocalDistanceKind) != nullptr && kinds->Find(TR::kApertureFStopsKind) != nullptr),
                  "[tr-kinds] depthOfField.focalDistance and depthOfField.apertureFStops");
    CHECK_MESSAGE((TR::kFocalDistanceKind == "depthOfField.focalDistance" && TR::kApertureFStopsKind == "depthOfField.apertureFStops"),
                  "[tr-kind-names] the names a gyo.timeline file writes (component and field, as camera.fov)");
}

TEST_CASE("timeline_render: the curves write the bound camera's focal distance and aperture at the playhead; nothing else") {
    auto p = Make();
    K::World& w = WorldOf(*p);
    R::DepthOfField dof;
    dof.sensorHeight = 0.05F;
    dof.maxDepth = 300.0F;
    w.Insert(3, dof);
    Play(w);
    Frames(*p, 2);
    const R::DepthOfField* written = w.Get<R::DepthOfField>(3);
    REQUIRE(written != nullptr);
    CHECK_MESSAGE(written->focalDistance == doctest::Approx(6.0F), "[tr-focal-distance] the focus halfway through its pull");
    CHECK_MESSAGE(written->apertureFStops == doctest::Approx(5.0F), "[tr-aperture] the aperture halfway");
    CHECK_MESSAGE((written->sensorHeight == 0.05F && written->maxDepth == 300.0F && written->mode == R::DepthOfField::Mode::Gaussian),
                  "[tr-other-fields] the other fields as they were");
    CHECK_MESSAGE(w.Get<WTL::TimelineStatus>(1)->issues.empty(), "[tr-no-issue] both tracks written");
}

TEST_CASE("timeline_render: a bound entity without a DepthOfField is the tracks' NoTarget; after the end the camera is let go") {
    auto p = Make();
    K::World& w = WorldOf(*p);
    Play(w);
    Frames(*p);
    const auto& issues = w.Get<WTL::TimelineStatus>(1)->issues;
    CHECK_MESSAGE((issues.size() == 2 && issues[0].code == WTL::TimelineIssueCode::NoTarget && issues[1].code == WTL::TimelineIssueCode::NoTarget),
                  "[tr-no-target] no DepthOfField: each track's NoTarget, nothing inserted");
    CHECK(w.Get<R::DepthOfField>(3) == nullptr);

    w.Insert(3, R::DepthOfField{});
    Frames(*p, 6);  // past the end (0.25 s)
    REQUIRE(w.Get<R::DepthOfField>(3)->focalDistance == doctest::Approx(2.0F));
    w.GetMut<R::DepthOfField>(3)->focalDistance = 7.0F;  // the game focuses after the cutscene
    Frames(*p, 2);
    CHECK_MESSAGE(w.Get<R::DepthOfField>(3)->focalDistance == 7.0F, "[tr-released] a finished timeline does not write the camera again");
}
