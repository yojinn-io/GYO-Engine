// world_timeline (docs/architecture/target/v2/timeline.zh-Hant.md section 4; Design Invariants TL-4, TL-5): a Product
// with world_time, world_asset, transform, camera and world_timeline, a manual time step, players with timelines made
// in the test (no asset content). Each case shows what the advance System and the kinds' Systems write and send.
#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "engine/camera/Camera.hpp"
#include "engine/camera/CameraModule.hpp"
#include "engine/entity_ids/EntityIdsModule.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/timeline/Timeline.hpp"
#include "engine/transform/Transform.hpp"
#include "engine/transform/TransformModule.hpp"
#include "engine/world_asset/WorldAssetModule.hpp"
#include "engine/world_time/TimeTypes.hpp"
#include "engine/world_time/WorldTimeModule.hpp"
#include "engine/world_timeline/WorldTimelineModule.hpp"

namespace C = GYO::Engine::Camera;
namespace K = GYO::Kernel;
namespace M = GYO::Engine::Math;
namespace O = GYO::Engine::Orchestration;
namespace T = GYO::Engine::Transform;
namespace TL = GYO::Engine::Timeline;
namespace WT = GYO::Engine::WorldTime;
namespace WTL = GYO::Engine::WorldTimeline;

namespace {

// One frame: 1/16 s, four fixed steps (the default step is 1/64 s and a frame takes at most five).
constexpr WT::Nanoseconds kFrame = 62'500'000;

// ---- What the Messages said, frame by frame (read in Last, after the timeline's Systems).
struct Seen final {
    std::vector<WTL::TimelineMarker> markers;
    std::vector<WTL::TimelineFinished> finished;
    std::vector<WTL::TimelineSegment> segments;
    std::vector<M::Vec3> globalAfterTimeline; // the bound entity's GlobalTransform translation, read in PostUpdate
    // Per frame: how many players, statuses and Transforms were marked changed.
    struct Changed final {
        std::size_t players = 0;
        std::size_t statuses = 0;
        std::size_t transforms = 0;
    };
    std::vector<Changed> changed;
};
Seen& Log() {
    static Seen seen;
    return seen;
}

K::SystemResult Record(K::MessageReader<WTL::TimelineMarker> markers, K::MessageReader<WTL::TimelineFinished> finished,
                       K::MessageReader<WTL::TimelineSegment> segments) {
    for (const auto* m : markers.Read()) Log().markers.push_back(*m);
    for (const auto* f : finished.Read()) Log().finished.push_back(*f);
    for (const auto* s : segments.Read()) Log().segments.push_back(*s);
    return {};
}

K::SystemResult CountChanged(K::Query<K::Read<WTL::TimelinePlayer>, K::Changed<WTL::TimelinePlayer>> players,
                             K::Query<K::Read<WTL::TimelineStatus>, K::Changed<WTL::TimelineStatus>> statuses,
                             K::Query<K::Read<T::Transform>, K::Changed<T::Transform>> transforms) {
    Log().changed.push_back(Seen::Changed{players.Count(), statuses.Count(), transforms.Count()});
    return {};
}

K::SystemResult ReadGlobal(K::Query<K::Read<T::GlobalTransform>> globals) {
    if (const T::GlobalTransform* global = globals.Get<T::GlobalTransform>(2)) {
        Log().globalAfterTimeline.push_back(M::Vec3{global->matrix.values[12], global->matrix.values[13],
                                                    global->matrix.values[14]});
    }
    return {};
}

// An author's kind: writes a float into the author's component.
struct Rotor final {
    float speed = 0.0F;
};
inline void HashValue(K::Hasher&, const Rotor&) {}
struct RotorSpeed final {
    static constexpr std::string_view kName = "rotor.speed";
    using Value = float;
    using Target = Rotor;
    static bool Write(Rotor& rotor, const float& speed) {
        rotor.speed = speed;
        return true;
    }
};

K::SystemOptions In(std::string name, std::string schedule, std::string stage) {
    K::SystemOptions o;
    o.name = std::move(name);
    K::Mount m;
    m.schedule = std::move(schedule);
    m.stage = std::move(stage);
    o.mounts.push_back(std::move(m));
    return o;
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

class AuthorModule final : public O::Module {
public:
    void Build(O::WorldSetup& setup) override {
        K::Registrar& r = setup.Registrar();
        r.Component<Rotor>({.name = "Rotor"});
        WTL::RegisterTimelineKind<RotorSpeed>(setup);
        // What would play the "sound" segments from TimelineSegment registers their kind.
        WTL::RegisterTrackReader<TL::Segments>(setup, "sound");
        r.AddSystem<&Record>(In("Record", "Main", "Last"));
        r.AddSystem<&CountChanged>(In("CountChanged", "Main", "Last"));
        K::SystemOptions read = In("ReadGlobal", "Main", "PostUpdate");
        read.mounts[0].after = {std::string(T::kPropagateSet)};
        r.AddSystem<&ReadGlobal>(read);
    }
};

O::RegisteredUnits Units() {
    O::RegisteredUnits units;
    units.rows.push_back(Row("entity_ids", false));
    units.modules.push_back({"entity_ids", std::make_unique<GYO::Engine::EntityIds::EntityIdsModule>()});
    units.rows.push_back(Row("world_time", false));
    units.modules.push_back({"world_time", std::make_unique<WT::WorldTimeModule>()});
    units.rows.push_back(Row("asset", true));
    units.rows.push_back(Row("world_asset", false, {"asset"}));
    units.modules.push_back({"world_asset", std::make_unique<GYO::Engine::WorldAsset::WorldAssetModule>()});
    units.rows.push_back(Row("transform", false));
    units.modules.push_back({"transform", std::make_unique<T::TransformModule>()});
    units.rows.push_back(Row("camera", false, {"transform"}));
    units.modules.push_back({"camera", std::make_unique<C::CameraModule>()});
    units.rows.push_back(Row("world_timeline", false, {"world_time", "world_asset", "transform", "camera"}));
    units.modules.push_back({"world_timeline", std::make_unique<WTL::WorldTimelineModule>()});
    units.rows.push_back(Row("author", false, {"world_timeline"}));
    units.modules.push_back({"author", std::make_unique<AuthorModule>()});
    return units;
}

std::unique_ptr<O::Product> Make() {
    Log() = Seen{};
    O::ProductDescription d;
    d.name = "game";
    O::WorldDescription w;
    w.name = "Main";
    w.prepare.push_back([](K::World& world) -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
        world.SetResource(WT::TimeSampling{kFrame, WT::SamplingMode::ManualDelta});
        return {};
    });
    d.worlds.push_back(std::move(w));
    auto built = O::Product::Build(std::move(d), Units());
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

template <class V>
TL::Track Curve(std::string kind, std::string binding, std::vector<float> times, std::vector<V> values,
                const TL::Interp interp) {
    TL::CurveKeys<V> keys;
    keys.interps.assign(times.size(), interp);
    keys.times = std::move(times);
    keys.values = std::move(values);
    return TL::Track{std::move(kind), std::move(binding), TL::CurveValues{std::move(keys)}};
}

std::shared_ptr<const TL::Timeline> Make(TL::TimelineData data) {
    auto made = TL::Timeline::Make(std::move(data));
    REQUIRE(made);
    return std::make_shared<const TL::Timeline>(std::move(made).value());
}

// From x = 0 to x = 2 over half a second (eight frames); markers at 0.125 and 0.5 (the latter onSkip).
std::shared_ptr<const TL::Timeline> Slide(const TL::Wrap wrap = TL::Wrap::Clamp) {
    TL::TimelineData data;
    data.duration = 0.5F;
    data.wrap = wrap;
    data.tracks.push_back(Curve<M::Vec3>("transform.translation", "target", {0.0F, 0.5F},
                                         {M::Vec3{0, 0, 0}, M::Vec3{2, 0, 0}}, TL::Interp::Linear));
    data.markers.push_back(TL::Marker{0.125F, "half", "p", false});
    data.markers.push_back(TL::Marker{0.5F, "end", {}, true});
    return Make(std::move(data));
}

// World::Insert does not give initial values (a System's Spawn does): the test puts what they would give.
void PutPlayer(K::World& w, const K::EntityId id, WTL::TimelinePlayer player) {
    w.Insert(id, std::move(player));
    w.Insert(id, WTL::TimelineStatus{});
}
void PutTransform(K::World& w, const K::EntityId id) {
    w.Insert(id, T::Transform{});
    w.Insert(id, T::GlobalTransform{});
}

// Entity 1 plays timeline with "target" bound to entity 2 (a Transform).
void Play(K::World& w, std::shared_ptr<const TL::Timeline> timeline, const WTL::TimelineClock clock = WTL::TimelineClock::Active) {
    if (w.Get<T::Transform>(2) == nullptr) PutTransform(w, 2);
    WTL::TimelinePlayer player;
    player.timeline = std::move(timeline);
    player.clock = clock;
    PutPlayer(w, 1, std::move(player));
    WTL::TimelineBindings bindings;
    bindings.Set("target", 2);
    w.Insert(1, std::move(bindings));
}

float X(K::World& w) { return w.Get<T::Transform>(2)->translation.x; }

} // namespace

TEST_CASE("world_timeline: a curve writes the bound entity's Transform before this frame's propagation") {
    auto p = Make();
    Play(WorldOf(*p), Slide());
    Frames(*p, 2); // the first frame's delta is kFrame too (ManualDelta)
    K::World& w = WorldOf(*p);
    CHECK_MESSAGE(X(w) == doctest::Approx(0.5F), "[wtl-write] translation after two frames");
    REQUIRE(Log().globalAfterTimeline.size() == 2);
    CHECK_MESSAGE(Log().globalAfterTimeline.back().x == doctest::Approx(0.5F), "[wtl-before-propagate] GlobalTransform lags");
    CHECK(w.Get<WTL::TimelineStatus>(1) != nullptr);
    CHECK(w.Get<WTL::TimelineStatus>(1)->Ready());
    CHECK(w.Get<WTL::TimelineStatus>(1)->issues.empty());
}

TEST_CASE("world_timeline: markers and finished are sent once each, as the playhead crosses them") {
    auto p = Make();
    Play(WorldOf(*p), Slide());
    Frames(*p, 2); // to 0.125: the interval [0.0625, 0.125) does not hold the marker on 0.125 yet
    CHECK(Log().markers.empty());
    Frames(*p);
    REQUIRE(Log().markers.size() == 1);
    CHECK(Log().markers[0].player == 1);
    CHECK(Log().markers[0].name == "half");
    CHECK(Log().markers[0].payload == "p");
    CHECK(Log().finished.empty());
    Frames(*p, 10);
    REQUIRE(Log().markers.size() == 2);
    CHECK(Log().markers[1].name == "end");
    CHECK_MESSAGE(Log().finished.size() == 1, "[wtl-finished-once] finished sent more than once");
    CHECK(X(WorldOf(*p)) == 2.0F);
}

TEST_CASE("world_timeline: the active clock stops while the game is paused; the real clock does not") {
    for (const auto clock : {WTL::TimelineClock::Active, WTL::TimelineClock::Real}) {
        CAPTURE(static_cast<int>(clock));
        auto p = Make();
        Play(WorldOf(*p), Slide(), clock);
        Frames(*p);
        WorldOf(*p).ResourceMut<WT::TimeControl>()->paused = 1;
        Frames(*p, 2);
        const float x = X(WorldOf(*p));
        if (clock == WTL::TimelineClock::Active) {
            CHECK_MESSAGE(x == doctest::Approx(0.25F), "[wtl-active-pauses] moved while paused");
        } else {
            CHECK_MESSAGE(x == doctest::Approx(0.75F), "[wtl-real-runs] stopped while paused");
        }
    }
}

TEST_CASE("world_timeline: a missing binding, an unknown kind and a wrong type skip that track only, as issues") {
    TL::TimelineData data;
    data.duration = 1.0F;
    data.tracks.push_back(Curve<M::Vec3>("transform.translation", "nobody", {0.0F}, {M::Vec3{9, 9, 9}}, TL::Interp::Step));
    data.tracks.push_back(Curve<float>("no.such.kind", "target", {0.0F}, {1.0F}, TL::Interp::Step));
    data.tracks.push_back(Curve<float>("transform.scale", "target", {0.0F}, {3.0F}, TL::Interp::Step));
    data.tracks.push_back(Curve<M::Vec3>("transform.scale", "target", {0.0F}, {M::Vec3{4, 4, 4}}, TL::Interp::Step));
    data.tracks.push_back(Curve<float>("camera.fov", "target", {0.0F}, {1.0F}, TL::Interp::Step));
    // A wrong type on a track nobody is bound to, and segments under a curve's kind: the data's issue only.
    data.tracks.push_back(Curve<float>("transform.scale", "nobody", {0.0F}, {3.0F}, TL::Interp::Step));
    data.tracks.push_back(TL::Track{"transform.translation", "target",
                                    TL::Segments{TL::Segment{0.0F, 1.0F, "some.asset", {}, 0.0F, 1.0F, {}}}});
    // Segments of a kind nobody registered, a curve under a kind registered for segments, and segments read as
    // registered.
    data.tracks.push_back(TL::Track{"no.such.reader", "target",
                                    TL::Segments{TL::Segment{0.0F, 1.0F, "some.asset", {}, 0.0F, 1.0F, {}}}});
    data.tracks.push_back(Curve<float>("sound", "target", {0.0F}, {1.0F}, TL::Interp::Step));
    data.tracks.push_back(TL::Track{"sound", "nobody", TL::Segments{TL::Segment{0.0F, 1.0F, "some.asset", {}, 0.0F, 1.0F, {}}}});
    auto p = Make();
    Play(WorldOf(*p), Make(std::move(data)));
    Frames(*p);
    K::World& w = WorldOf(*p);
    CHECK_MESSAGE(w.Get<T::Transform>(2)->scale.x == 4.0F, "[wtl-other-tracks] the good track was not written");
    CHECK(w.Get<T::Transform>(2)->translation.x == 0.0F);
    const auto& issues = w.Get<WTL::TimelineStatus>(1)->issues;
    const auto has = [&](const std::uint32_t track, const WTL::TimelineIssueCode code) {
        for (const auto& issue : issues) {
            if (issue.track == track && issue.code == code) return true;
        }
        return false;
    };
    CHECK_MESSAGE(has(0, WTL::TimelineIssueCode::NoBinding), "[wtl-no-binding]");
    CHECK_MESSAGE(has(1, WTL::TimelineIssueCode::UnknownKind), "[wtl-unknown-kind]");
    CHECK_MESSAGE(has(2, WTL::TimelineIssueCode::WrongType), "[wtl-wrong-type]");
    CHECK_MESSAGE(has(4, WTL::TimelineIssueCode::NoTarget), "[wtl-no-target] the entity has no Projection");
    CHECK(has(5, WTL::TimelineIssueCode::WrongType));
    CHECK_MESSAGE(has(6, WTL::TimelineIssueCode::WrongType), "[wtl-segments-under-curve-kind]");
    CHECK_MESSAGE(has(7, WTL::TimelineIssueCode::UnknownKind), "[wtl-unknown-segment-kind]");
    CHECK_MESSAGE(has(8, WTL::TimelineIssueCode::WrongType), "[wtl-curve-under-segment-kind]");
    CHECK_MESSAGE(issues.size() == 8, "[wtl-one-issue-a-track] a track has more than one issue, or a read one has one");
    for (std::size_t i = 1; i < issues.size(); ++i) {
        CHECK_MESSAGE(issues[i - 1].track < issues[i].track, "[wtl-issues-by-track]");
    }
}

TEST_CASE("world_timeline: the camera kinds switch a camera, set its fov and its letterbox") {
    TL::TimelineData data;
    data.duration = 0.25F;
    data.tracks.push_back(Curve<bool>("camera.active", "shot", {0.0F, 0.125F}, {false, true}, TL::Interp::Step));
    data.tracks.push_back(Curve<float>("camera.fov", "shot", {0.0F, 0.25F}, {1.0F, 0.5F}, TL::Interp::Linear));
    data.tracks.push_back(Curve<float>("camera.letterbox", "shot", {0.0F}, {2.39F}, TL::Interp::Step));
    auto p = Make();
    K::World& w = WorldOf(*p);
    w.Insert(3, C::Camera{});
    w.Insert(3, C::Projection{C::PerspectiveProjection{}});
    w.Insert(3, C::Letterbox{});
    WTL::TimelinePlayer player;
    player.timeline = Make(std::move(data));
    PutPlayer(w, 1, std::move(player));
    WTL::TimelineBindings bindings;
    bindings.Set("shot", 3);
    w.Insert(1, std::move(bindings));
    Frames(*p);
    CHECK_FALSE(w.Get<C::Camera>(3)->active);
    Frames(*p);
    CHECK_MESSAGE(w.Get<C::Camera>(3)->active, "[wtl-camera-active]");
    const auto* perspective = std::get_if<C::PerspectiveProjection>(w.Get<C::Projection>(3));
    REQUIRE(perspective != nullptr);
    CHECK(perspective->verticalFov == doctest::Approx(0.75F));
    CHECK(w.Get<C::Letterbox>(3)->width == doctest::Approx(2.39F));
    CHECK(w.Get<C::Letterbox>(3)->height == 1.0F);
}

TEST_CASE("world_timeline: an author's kind writes the author's component") {
    TL::TimelineData data;
    data.duration = 0.25F;
    data.tracks.push_back(Curve<float>("rotor.speed", "target", {0.0F, 0.25F}, {0.0F, 100.0F}, TL::Interp::Linear));
    auto p = Make();
    K::World& w = WorldOf(*p);
    w.Insert(2, Rotor{});
    Play(w, Make(std::move(data)));
    Frames(*p, 2);
    CHECK_MESSAGE(w.Get<Rotor>(2)->speed == doctest::Approx(50.0F), "[wtl-author-kind]");
    CHECK(w.Get<WTL::TimelineStatus>(1)->issues.empty());
}

TEST_CASE("world_timeline: a seek and a skip jump on the next frame and report as asked") {
    auto p = Make();
    K::World& w = WorldOf(*p);
    Play(w, Slide());
    Frames(*p);
    w.GetMut<WTL::TimelinePlayer>(1)->Seek(0.25F, TL::Crossing::Report);
    Frames(*p);
    REQUIRE(Log().markers.size() == 1); // "half", on the way from 0.0625 to 0.25
    CHECK(X(w) == doctest::Approx(1.25F)); // the jump, then this frame's 0.0625
    w.GetMut<WTL::TimelinePlayer>(1)->Skip();
    Frames(*p);
    REQUIRE(Log().markers.size() == 2);
    CHECK_MESSAGE(Log().markers[1].name == "end", "[wtl-skip-on-skip-marker]");
    CHECK_MESSAGE(Log().finished.size() == 1, "[wtl-skip-finished]");
    CHECK(X(w) == 2.0F);
    CHECK(w.Get<WTL::TimelinePlayer>(1)->playhead.paused);
    Frames(*p, 2);
    CHECK(Log().finished.size() == 1);
}

TEST_CASE("world_timeline: a segment enters with its clip time and leaves on pause, jump and end") {
    TL::TimelineData data;
    data.duration = 0.5F;
    data.tracks.push_back(TL::Track{"sound", "sfx", TL::Segments{TL::Segment{0.125F, 0.375F, "sounds.wind", {}, 0.025F, 1.0F, {}}}});
    auto p = Make();
    K::World& w = WorldOf(*p);
    WTL::TimelinePlayer player;
    player.timeline = Make(std::move(data));
    PutPlayer(w, 1, std::move(player));
    Frames(*p, 3); // 0.0625, 0.125, 0.1875: enters at 0.125
    REQUIRE(Log().segments.size() == 1);
    CHECK(Log().segments[0].entered);
    CHECK(Log().segments[0].track == 0);
    CHECK_MESSAGE(Log().segments[0].clipTime == doctest::Approx(0.025F), "[wtl-segment-clip-time]");
    CHECK(Log().segments[0].cause == WTL::TimelineSegmentCause::Time);
    w.GetMut<WTL::TimelinePlayer>(1)->playhead.paused = true;
    Frames(*p);
    REQUIRE(Log().segments.size() == 2);
    CHECK_MESSAGE(!Log().segments[1].entered, "[wtl-segment-leaves-on-pause]");
    CHECK_MESSAGE(Log().segments[1].cause == WTL::TimelineSegmentCause::Run, "[wtl-segment-cause-run]");
    w.GetMut<WTL::TimelinePlayer>(1)->playhead.paused = false;
    Frames(*p); // 0.25: enters again, from where it is
    REQUIRE(Log().segments.size() == 3);
    CHECK(Log().segments[2].entered);
    CHECK(Log().segments[2].clipTime == doctest::Approx(0.15F));
    CHECK(Log().segments[2].cause == WTL::TimelineSegmentCause::Run);
    w.GetMut<WTL::TimelinePlayer>(1)->Seek(0.3F, TL::Crossing::Silent);
    Frames(*p); // jump inside the segment: leaves and enters at 0.3625
    REQUIRE(Log().segments.size() == 5);
    CHECK_FALSE(Log().segments[3].entered);
    CHECK(Log().segments[4].entered);
    CHECK_MESSAGE(Log().segments[3].cause == WTL::TimelineSegmentCause::Jump, "[wtl-segment-cause-jump]");
    CHECK(Log().segments[4].cause == WTL::TimelineSegmentCause::Jump);
    CHECK_MESSAGE(Log().segments[4].clipTime == doctest::Approx(0.2625F), "[wtl-segment-jump]");
    Frames(*p); // 0.425: past the end
    REQUIRE(Log().segments.size() == 6);
    CHECK_FALSE(Log().segments[5].entered);
    CHECK(Log().segments[5].cause == WTL::TimelineSegmentCause::Time);
}

TEST_CASE("world_timeline: a loop that goes round leaves and enters a segment again from its new clip time") {
    // A segment over the whole loop plays on both sides of the turn, but its clip time jumps back.
    TL::TimelineData data;
    data.duration = 0.25F;
    data.wrap = TL::Wrap::Loop;
    data.tracks.push_back(TL::Track{"sound", "sfx", TL::Segments{TL::Segment{0.0F, 0.25F, "sounds.wind", {}, 0.0F, 1.0F, {}}}});
    auto p = Make();
    K::World& w = WorldOf(*p);
    WTL::TimelinePlayer player;
    player.timeline = Make(std::move(data));
    PutPlayer(w, 1, std::move(player));
    Frames(*p, 3); // 0.0625, 0.125, 0.1875
    REQUIRE(Log().segments.size() == 1);
    Frames(*p);    // 0.25 wraps to 0
    REQUIRE_MESSAGE(Log().segments.size() == 3, "[wtl-loop-restart] the turn was not reported");
    CHECK_FALSE(Log().segments[1].entered);
    CHECK(Log().segments[1].cause == WTL::TimelineSegmentCause::Loop);
    CHECK(Log().segments[2].entered);
    CHECK(Log().segments[2].cause == WTL::TimelineSegmentCause::Loop);
    CHECK(Log().segments[2].clipTime == doctest::Approx(0.0F));
}

TEST_CASE("world_timeline: another value of the timeline keeps the time; its segments start over") {
    auto p = Make();
    K::World& w = WorldOf(*p);
    Play(w, Slide());
    Frames(*p, 3); // 0.1875
    // A longer version, as a reload gives: the time stays and the new curve is read from there.
    TL::TimelineData data;
    data.duration = 1.0F;
    data.tracks.push_back(Curve<M::Vec3>("transform.translation", "target", {0.0F, 1.0F},
                                         {M::Vec3{0, 0, 0}, M::Vec3{40, 0, 0}}, TL::Interp::Linear));
    // The old timeline is held by the player only: replacing it frees it, and the advance System must not read it.
    w.GetMut<WTL::TimelinePlayer>(1)->timeline = Make(std::move(data));
    Frames(*p);
    CHECK_MESSAGE(w.Get<WTL::TimelinePlayer>(1)->playhead.time == doctest::Approx(0.25F), "[wtl-reload-keeps-time]");
    CHECK(X(w) == doctest::Approx(10.0F));
}

TEST_CASE("world_timeline: a player without a timeline writes nothing and does not move") {
    auto p = Make();
    K::World& w = WorldOf(*p);
    PutTransform(w, 2);
    PutPlayer(w, 1, WTL::TimelinePlayer{});
    Frames(*p, 2);
    CHECK_FALSE(w.Get<WTL::TimelineStatus>(1)->Ready());
    CHECK(w.Get<WTL::TimelinePlayer>(1)->playhead.time == 0.0F);
}

TEST_CASE("world_timeline: after the end the player lets the entity go by default, or keeps it with afterEnd Hold") {
    for (const auto holding : {WTL::TimelineHolding::Release, WTL::TimelineHolding::Hold}) {
        CAPTURE(static_cast<int>(holding));
        auto p = Make();
        K::World& w = WorldOf(*p);
        Play(w, Slide());
        w.GetMut<WTL::TimelinePlayer>(1)->afterEnd = holding;
        Frames(*p, 12); // past the end (0.5 s): finished at x = 2
        REQUIRE(X(w) == 2.0F);
        w.GetMut<T::Transform>(2)->translation.x = 99.0F; // the author moves it after the end
        Frames(*p, 2);
        if (holding == WTL::TimelineHolding::Release) {
            CHECK_MESSAGE(X(w) == 99.0F, "[wtl-end-release] the finished timeline wrote the entity again");
        } else {
            CHECK_MESSAGE(X(w) == 2.0F, "[wtl-end-hold] the finished timeline let the entity go");
        }
    }
    // A skip ends it too: the same rule.
    auto p = Make();
    K::World& w = WorldOf(*p);
    Play(w, Slide());
    Frames(*p);
    w.GetMut<WTL::TimelinePlayer>(1)->Skip();
    Frames(*p);
    w.GetMut<T::Transform>(2)->translation.x = 7.0F;
    Frames(*p, 2);
    CHECK_MESSAGE(X(w) == 7.0F, "[wtl-skip-release] a skipped timeline kept the entity");
}

TEST_CASE("world_timeline: while paused the player keeps the entity by default, or lets it go with whilePaused Release") {
    for (const auto holding : {WTL::TimelineHolding::Hold, WTL::TimelineHolding::Release}) {
        for (const bool byClock : {false, true}) {
            CAPTURE(static_cast<int>(holding));
            CAPTURE(byClock);
            auto p = Make();
            K::World& w = WorldOf(*p);
            Play(w, Slide());
            w.GetMut<WTL::TimelinePlayer>(1)->whilePaused = holding;
            Frames(*p, 2); // x = 0.5
            if (byClock) {
                w.ResourceMut<WT::TimeControl>()->paused = 1;
            } else {
                w.GetMut<WTL::TimelinePlayer>(1)->playhead.paused = true;
            }
            Frames(*p);
            const float held = X(w);
            w.GetMut<T::Transform>(2)->translation.x = -5.0F; // something else moves it during the pause
            Frames(*p, 2);
            if (holding == WTL::TimelineHolding::Hold) {
                CHECK_MESSAGE(X(w) == held, "[wtl-pause-hold] the paused timeline let the entity go");
            } else {
                CHECK_MESSAGE(X(w) == -5.0F, "[wtl-pause-release] the paused timeline wrote the entity again");
            }
        }
    }
}

TEST_CASE("world_timeline: writing playhead.time directly is a silent jump: segments start over, no markers") {
    TL::TimelineData data;
    data.duration = 0.5F;
    data.tracks.push_back(TL::Track{"sound", "sfx", TL::Segments{TL::Segment{0.0F, 0.5F, "sounds.wind", {}, 0.0F, 1.0F, {}}}});
    data.markers.push_back(TL::Marker{0.25F, "mid", {}, false});
    auto p = Make();
    K::World& w = WorldOf(*p);
    WTL::TimelinePlayer player;
    player.timeline = Make(std::move(data));
    PutPlayer(w, 1, std::move(player));
    Frames(*p); // 0.0625: entered
    REQUIRE(Log().segments.size() == 1);
    w.GetMut<WTL::TimelinePlayer>(1)->playhead.time = 0.375F; // over the marker, by hand
    Frames(*p); // jump, then 0.0625 more
    CHECK_MESSAGE(Log().markers.empty(), "[wtl-direct-write-silent] a hand-written time reported markers");
    REQUIRE(Log().segments.size() == 3);
    CHECK(Log().segments[1].cause == WTL::TimelineSegmentCause::Jump);
    CHECK(Log().segments[2].entered);
    CHECK(Log().segments[2].clipTime == doctest::Approx(0.4375F));
}

TEST_CASE("world_timeline: a binding given after the end is written once, and its missing-binding issue shows until then") {
    // TimelineBindings changing is a change the tracks are written for, whatever the player holds.
    auto p = Make();
    K::World& w = WorldOf(*p);
    PutTransform(w, 2);
    WTL::TimelinePlayer player;
    player.timeline = Slide();
    PutPlayer(w, 1, std::move(player));
    w.Insert(1, WTL::TimelineBindings{}); // "target" not bound yet
    Frames(*p, 12);                       // played to its end
    REQUIRE(w.Get<WTL::TimelinePlayer>(1)->playhead.time == 0.5F);
    CHECK_MESSAGE(w.Get<WTL::TimelineStatus>(1)->issues.size() == 1, "[wtl-issue-kept] the issue went when the player let go");
    CHECK(X(w) == 0.0F);
    w.GetMut<WTL::TimelineBindings>(1)->Set("target", 2);
    Frames(*p);
    CHECK_MESSAGE(X(w) == 2.0F, "[wtl-late-binding] a binding given after the end was never written");
    CHECK(w.Get<WTL::TimelineStatus>(1)->issues.empty());
    w.GetMut<T::Transform>(2)->translation.x = 9.0F;
    Frames(*p, 2);
    CHECK_MESSAGE(X(w) == 9.0F, "[wtl-rebound-once] the bindings' change kept the player writing");
}

TEST_CASE("world_timeline: what arrives after the end is written by a player that holds, not by one that let go") {
    // The bound entity gets the component the track writes after the playhead reached its end.
    for (const auto holding : {WTL::TimelineHolding::Release, WTL::TimelineHolding::Hold}) {
        CAPTURE(static_cast<int>(holding));
        TL::TimelineData data;
        data.duration = 0.125F;
        data.tracks.push_back(Curve<float>("rotor.speed", "target", {0.0F, 0.125F}, {0.0F, 100.0F}, TL::Interp::Linear));
        auto p = Make();
        K::World& w = WorldOf(*p);
        Play(w, Make(std::move(data))); // entity 2 has a Transform but no Rotor yet
        w.GetMut<WTL::TimelinePlayer>(1)->afterEnd = holding;
        Frames(*p, 4);
        REQUIRE(w.Get<WTL::TimelinePlayer>(1)->playhead.time == 0.125F);
        const auto issues = [&w]() -> const std::vector<WTL::TimelineIssue>& {
            return w.Get<WTL::TimelineStatus>(1)->issues;
        };
        REQUIRE_MESSAGE(issues().size() == 1, "[wtl-no-target-shown]");
        CHECK(issues()[0].code == WTL::TimelineIssueCode::NoTarget);
        w.Insert(2, Rotor{});
        Frames(*p, 2);
        if (holding == WTL::TimelineHolding::Release) {
            CHECK_MESSAGE(w.Get<Rotor>(2)->speed == 0.0F, "[wtl-release-no-retry] a player that let go wrote again");
            CHECK_MESSAGE(issues().size() == 1, "[wtl-issue-kept] what was missing when it let go is not shown");
        } else {
            CHECK_MESSAGE(w.Get<Rotor>(2)->speed == 100.0F, "[wtl-hold-late-target] a holding player did not write what arrived");
            CHECK(issues().empty());
        }
    }
}

TEST_CASE("world_timeline: a track that cannot be written does not keep a releasing player writing") {
    // One good track and one nobody is bound to; played to the end, then left alone.
    TL::TimelineData data;
    data.duration = 0.125F;
    data.tracks.push_back(Curve<M::Vec3>("transform.translation", "target", {0.0F, 0.125F},
                                         {M::Vec3{0, 0, 0}, M::Vec3{2, 0, 0}}, TL::Interp::Linear));
    data.tracks.push_back(Curve<M::Vec3>("transform.scale", "nobody", {0.0F}, {M::Vec3{4, 4, 4}}, TL::Interp::Step));
    auto p = Make();
    K::World& w = WorldOf(*p);
    Play(w, Make(std::move(data)));
    Frames(*p, 4);
    REQUIRE(X(w) == 2.0F);
    REQUIRE(w.Get<WTL::TimelineStatus>(1)->issues.size() == 1);
    w.GetMut<T::Transform>(2)->translation.x = 99.0F;
    Frames(*p); // the author's write is this frame's change
    Log().changed.clear();
    Frames(*p, 2);
    CHECK_MESSAGE(X(w) == 99.0F, "[wtl-release-with-issue] an issue on another track kept the player writing");
    REQUIRE(Log().changed.size() == 2);
    CHECK_MESSAGE(Log().changed.back().statuses == 0, "[wtl-release-with-issue] the status was marked changed");
    CHECK(Log().changed.back().transforms == 0);
    CHECK_FALSE(w.Get<WTL::TimelineStatus>(1)->writing);
}

TEST_CASE("world_timeline: a binding moved to another entity after the end writes the new entity") {
    auto p = Make();
    K::World& w = WorldOf(*p);
    Play(w, Slide());
    Frames(*p, 12); // finished: entity 2 at x = 2
    REQUIRE(X(w) == 2.0F);
    PutTransform(w, 3);
    w.GetMut<WTL::TimelineBindings>(1)->Set("target", 3);
    Frames(*p);
    CHECK_MESSAGE(w.Get<T::Transform>(3)->translation.x == 2.0F, "[wtl-rebound] the newly bound entity was not written");
}

TEST_CASE("world_timeline: a player put again on the same entity and skipped writes the end") {
    // A replay: the same entity gets a fresh player and status, and is skipped at once.
    auto p = Make();
    K::World& w = WorldOf(*p);
    Play(w, Slide());
    Frames(*p, 12); // played to its end: x = 2
    REQUIRE(X(w) == 2.0F);
    w.GetMut<T::Transform>(2)->translation.x = 0.0F; // the author moves it back
    WTL::TimelinePlayer again;
    again.timeline = Slide();
    PutPlayer(w, 1, std::move(again));
    w.GetMut<WTL::TimelinePlayer>(1)->Skip();
    Frames(*p, 2);
    CHECK_MESSAGE(X(w) == 2.0F, "[wtl-replayed-skip] the replayed and skipped timeline did not write its end");
}

TEST_CASE("world_timeline: a player at speed 0 follows whilePaused") {
    for (const auto holding : {WTL::TimelineHolding::Hold, WTL::TimelineHolding::Release}) {
        CAPTURE(static_cast<int>(holding));
        auto p = Make();
        K::World& w = WorldOf(*p);
        Play(w, Slide());
        w.GetMut<WTL::TimelinePlayer>(1)->whilePaused = holding;
        Frames(*p, 2);
        w.GetMut<WTL::TimelinePlayer>(1)->playhead.speed = 0.0F;
        Frames(*p, 2);
        const float held = X(w);
        w.GetMut<T::Transform>(2)->translation.x = -5.0F;
        Frames(*p, 2);
        CHECK_MESSAGE(X(w) == (holding == WTL::TimelineHolding::Hold ? held : -5.0F), "[wtl-speed-zero]");
    }
}

TEST_CASE("world_timeline: a still player that let go marks nothing changed; seeking again writes again") {
    auto p = Make();
    K::World& w = WorldOf(*p);
    Play(w, Slide());
    Frames(*p, 12); // finished and let go
    Log().changed.clear();
    Frames(*p, 3);
    REQUIRE(Log().changed.size() == 3);
    CHECK_MESSAGE(Log().changed.back().players == 0, "[wtl-still-unchanged] a still player was marked changed");
    CHECK_MESSAGE(Log().changed.back().statuses == 0, "[wtl-still-unchanged] a still player's status was marked changed");
    CHECK_MESSAGE(Log().changed.back().transforms == 0, "[wtl-still-unchanged] the entity it let go was marked changed");
    w.GetMut<WTL::TimelinePlayer>(1)->Seek(0.25F, TL::Crossing::Silent);
    Frames(*p);
    CHECK(X(w) == doctest::Approx(1.25F));
}

TEST_CASE("world_timeline: an issue that stays does not mark the status of a holding player changed") {
    // One good track and one nobody is bound to; played to the end and held there.
    TL::TimelineData data;
    data.duration = 0.125F;
    data.tracks.push_back(Curve<M::Vec3>("transform.translation", "target", {0.0F, 0.125F},
                                         {M::Vec3{0, 0, 0}, M::Vec3{2, 0, 0}}, TL::Interp::Linear));
    data.tracks.push_back(Curve<M::Vec3>("transform.scale", "nobody", {0.0F}, {M::Vec3{4, 4, 4}}, TL::Interp::Step));
    auto p = Make();
    K::World& w = WorldOf(*p);
    Play(w, Make(std::move(data)));
    w.GetMut<WTL::TimelinePlayer>(1)->afterEnd = WTL::TimelineHolding::Hold;
    Frames(*p, 5);
    REQUIRE(X(w) == 2.0F);
    Log().changed.clear();
    w.GetMut<T::Transform>(2)->translation.x = 99.0F;
    Frames(*p, 2);
    CHECK_MESSAGE(X(w) == 2.0F, "[wtl-hold-with-issue] the holding player let the entity go");
    REQUIRE(w.Get<WTL::TimelineStatus>(1)->issues.size() == 1);
    CHECK(w.Get<WTL::TimelineStatus>(1)->issues[0].code == WTL::TimelineIssueCode::NoBinding);
    REQUIRE(Log().changed.size() == 2);
    CHECK_MESSAGE(Log().changed.back().statuses == 0, "[wtl-hold-with-issue] the same issue marked the status changed");
    CHECK(Log().changed.back().players == 0);
}

TEST_CASE("world_timeline: while it plays the tracks are written every frame, with no time passing too") {
    auto p = Make();
    K::World& w = WorldOf(*p);
    Play(w, Slide());
    Frames(*p, 2); // x = 0.5
    *w.ResourceMut<WT::TimeSampling>() = WT::TimeSampling{0, WT::SamplingMode::ManualDelta};
    Frames(*p); // this frame still has the time sampled before
    const float held = X(w);
    w.GetMut<T::Transform>(2)->translation.x = -5.0F;
    Frames(*p);
    CHECK(w.Get<WTL::TimelineStatus>(1)->activity == WTL::TimelineActivity::Playing);
    CHECK_MESSAGE(X(w) == held, "[wtl-playing-writes] a playing timeline did not write on a frame with no time");
}

TEST_CASE("world_timeline: what the playhead is doing, and when the tracks are written") {
    using A = WTL::TimelineActivity;
    using H = WTL::TimelineHolding;
    // The activity: no timeline, then finished, then whether it runs.
    CHECK(WTL::ActivityOf(false, true, true) == A::Idle);
    CHECK_MESSAGE(WTL::ActivityOf(true, true, true) == A::Ended, "[wtl-activity-ended] finished comes before running");
    CHECK(WTL::ActivityOf(true, false, true) == A::Ended);
    CHECK(WTL::ActivityOf(true, true, false) == A::Playing);
    CHECK(WTL::ActivityOf(true, false, false) == A::Paused);
    // Idle never, Playing always, whatever the rest.
    for (const bool changed : {false, true}) {
        for (const H whilePaused : {H::Hold, H::Release}) {
            for (const H afterEnd : {H::Hold, H::Release}) {
                CHECK_MESSAGE(!WTL::WritesTracks(A::Idle, changed, whilePaused, afterEnd), "[wtl-writes-idle]");
                CHECK_MESSAGE(WTL::WritesTracks(A::Playing, changed, whilePaused, afterEnd), "[wtl-writes-playing]");
            }
        }
    }
    // Paused follows whilePaused, Ended follows afterEnd; a change is written either way.
    struct Row final {
        A activity;
        bool changed;
        H whilePaused;
        H afterEnd;
        bool writes;
    };
    const Row rows[] = {
        {A::Paused, false, H::Hold, H::Hold, true},        {A::Paused, false, H::Hold, H::Release, true},
        {A::Paused, false, H::Release, H::Hold, false},    {A::Paused, false, H::Release, H::Release, false},
        {A::Paused, true, H::Hold, H::Hold, true},         {A::Paused, true, H::Hold, H::Release, true},
        {A::Paused, true, H::Release, H::Hold, true},      {A::Paused, true, H::Release, H::Release, true},
        {A::Ended, false, H::Hold, H::Hold, true},         {A::Ended, false, H::Hold, H::Release, false},
        {A::Ended, false, H::Release, H::Hold, true},      {A::Ended, false, H::Release, H::Release, false},
        {A::Ended, true, H::Hold, H::Hold, true},          {A::Ended, true, H::Hold, H::Release, true},
        {A::Ended, true, H::Release, H::Hold, true},       {A::Ended, true, H::Release, H::Release, true},
    };
    for (const Row& row : rows) {
        CAPTURE(static_cast<int>(row.activity));
        CAPTURE(row.changed);
        CAPTURE(static_cast<int>(row.whilePaused));
        CAPTURE(static_cast<int>(row.afterEnd));
        CHECK_MESSAGE(WTL::WritesTracks(row.activity, row.changed, row.whilePaused, row.afterEnd) == row.writes,
                      "[wtl-writes-table]");
    }
}
