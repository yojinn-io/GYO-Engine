#include "object_fps_pvp/world/BodyHistory.hpp"
#include "object_fps_pvp/present/Interpolation.hpp"

#include "engine/math/scalar/Angle.hpp"

#include <doctest/doctest.h>

#include <cmath>
#include <cstdint>
#include <numbers>
#include <optional>

namespace {
namespace PW = object_fps_pvp::world;
namespace C = object_fps_pvp::character;
namespace K = GYO::Kernel;
namespace Math = GYO::Engine::Math;
using GYO::Engine::Net::ViewTime;

constexpr K::EntityId kWalker = 7;
constexpr K::EntityId kOther = 9;

// A body at x with two capsules: from its feet to 1.8 above them, and one lying a metre further along x.
PW::BodySample BodyAt(const K::EntityId id, const float x, const std::uint64_t lifeTick = 1) {
    PW::BodySample body;
    body.id = id;
    body.lifeTick = lifeTick;
    body.feet = {x, 0.0F, 0.0F};
    C::HitShape shape;
    shape.a = {x, 0.0F, 0.0F};
    shape.b = {x, 1.8F, 0.0F};
    shape.radius = 0.2F;
    body.shapes.push_back(shape);
    shape.a = {x + 1.0F, 1.0F, 0.0F};
    shape.b = {x + 1.5F, 1.0F, 0.0F};
    body.shapes.push_back(shape);
    return body;
}

// The walker goes a metre a step, at x == tick, over the ticks from first to last.
PW::BodyHistory Walked(const double limit, const std::uint64_t first, const std::uint64_t last) {
    PW::BodyHistory history(limit);
    for (std::uint64_t tick = first; tick <= last; ++tick) {
        history.Begin(tick);
        history.Add(BodyAt(kOther, -5.0F));
        history.Add(BodyAt(kWalker, static_cast<float>(tick)));
    }
    return history;
}
} // namespace

TEST_CASE("world: body history: a shot is judged at the time its shooter saw, at most the limit back and never ahead") {
    CHECK_MESSAGE(PW::RewoundTo(ViewTime{90, 128}, 100, 20.0) == std::optional<double>(90.5), "[pvp-lag-seen]");
    CHECK_MESSAGE(PW::RewoundTo(ViewTime{80, 0}, 100, 20.0) == std::optional<double>(80.0), "[pvp-lag-seen] the limit itself");
    CHECK_MESSAGE(PW::RewoundTo(ViewTime{79, 255}, 100, 20.0) == std::optional<double>(80.0), "[pvp-lag-limit]");
    const auto between = PW::RewoundTo(ViewTime{0, 0}, 100, 19.2);
    REQUIRE(between.has_value());
    CHECK_MESSAGE(*between == doctest::Approx(80.8), "[pvp-lag-limit] a limit between two steps");
    CHECK_FALSE_MESSAGE(PW::RewoundTo(ViewTime{100, 0}, 100, 20.0).has_value(), "[pvp-lag-now]");
    CHECK_FALSE_MESSAGE(PW::RewoundTo(ViewTime{100, 1}, 100, 20.0).has_value(), "[pvp-lag-ahead]");
    CHECK_FALSE_MESSAGE(PW::RewoundTo(ViewTime{4'000'000'000U, 0}, 100, 20.0).has_value(), "[pvp-lag-ahead] far ahead");
}

TEST_CASE("world: body history: a body is where it was, between two steps too") {
    const PW::BodyHistory history = Walked(20.0, 1, 100);
    const auto at = history.At(kWalker, 90.0);
    REQUIRE(at.has_value());
    CHECK_MESSAGE(at->feet.x == doctest::Approx(90.0F), "[pvp-lag-kept]");
    const auto between = history.At(kWalker, 90.25);
    REQUIRE(between.has_value());
    CHECK_MESSAGE(between->feet.x == doctest::Approx(90.25F), "[pvp-lag-between]");
    REQUIRE(between->shapes.size() == 2);
    CHECK_MESSAGE(between->shapes[0].a.x == doctest::Approx(90.25F), "[pvp-lag-between] its shape's one end");
    CHECK_MESSAGE(between->shapes[0].b.x == doctest::Approx(90.25F), "[pvp-lag-between] and the other");
    CHECK(between->shapes[0].b.y == doctest::Approx(1.8F));
    CHECK(between->shapes[0].radius == 0.2F);
    CHECK_MESSAGE(between->shapes[1].a.x == doctest::Approx(91.25F), "[pvp-lag-between] every shape, not the first alone");
    CHECK_MESSAGE(between->shapes[1].b.x == doctest::Approx(91.75F), "[pvp-lag-between] every shape, not the first alone");
    const auto other = history.At(kOther, 90.25);
    REQUIRE(other.has_value());
    CHECK_MESSAGE(other->feet.x == doctest::Approx(-5.0F), "[pvp-lag-kept] each character its own");
}

TEST_CASE("world: body history: it keeps the steps the limit reaches into, and no older one") {
    // 19.2 steps back from 100 is between 80 and 81.
    const PW::BodyHistory history = Walked(19.2, 1, 100);
    const auto time = PW::RewoundTo(ViewTime{0, 0}, 100, history.Limit());
    REQUIRE(time.has_value());
    const auto oldest = history.At(kWalker, *time);
    REQUIRE_MESSAGE(oldest.has_value(), "[pvp-lag-oldest] the limit's own time is kept");
    CHECK_MESSAGE(oldest->feet.x == doctest::Approx(80.8F), "[pvp-lag-oldest]");
    CHECK_MESSAGE(history.At(kWalker, 100.0).has_value(), "[pvp-lag-kept] the newest");
    CHECK_FALSE_MESSAGE(history.At(kWalker, 79.0).has_value(), "[pvp-lag-forgotten] not the body of a later step in its place");
    CHECK_FALSE_MESSAGE(history.At(kWalker, 101.0).has_value(), "[pvp-lag-forgotten] nor a step to come");
    CHECK_MESSAGE(Walked(19.2, 0, 5).At(kWalker, 0.0).has_value(), "[pvp-lag-kept] step 0 is a step as any other");
}

TEST_CASE("world: body history: one not there yet, gone or in another life") {
    PW::BodyHistory history(20.0);
    history.Begin(10);
    history.Begin(11);
    history.Add(BodyAt(kWalker, 0.0F, 11));
    history.Begin(12);
    history.Add(BodyAt(kWalker, 1.0F, 11));
    // Dead in 13 (a dead one is not added), alive again, somewhere else, from 14 on.
    history.Begin(13);
    history.Begin(14);
    history.Add(BodyAt(kWalker, 50.0F, 14));
    CHECK_FALSE_MESSAGE(history.At(kWalker, 10.5).has_value(), "[pvp-lag-not-yet]");
    const auto last = history.At(kWalker, 12.5);
    REQUIRE_MESSAGE(last.has_value(), "[pvp-lag-last] as the last step had it");
    CHECK(last->feet.x == 1.0F);
    CHECK_FALSE_MESSAGE(history.At(kWalker, 13.5).has_value(), "[pvp-lag-dead]");
    const auto again = history.At(kWalker, 14.0);
    REQUIRE(again.has_value());
    CHECK_MESSAGE(again->lifeTick == 14, "[pvp-lag-life] the life it is of comes with it");
    // Back alive within one step: never a place on the way between the two lives.
    const PW::BodySample old = BodyAt(kWalker, 1.0F, 11);
    const PW::BodySample fresh = BodyAt(kWalker, 50.0F, 13);
    CHECK_MESSAGE(PW::BlendBodies(old, fresh, 0.5F).feet.x == 1.0F, "[pvp-lag-life]");
    // Nor between the two sides of a portal it went through.
    PW::BodySample beyond = BodyAt(kWalker, 400.0F, 11);
    beyond.crossings = 1;
    CHECK_MESSAGE(PW::BlendBodies(old, beyond, 0.5F).feet.x == 1.0F, "[pvp-lag-portal]");
}

TEST_CASE("world: body history: what each player saw is of one step alone") {
    PW::BodyHistory history(20.0);
    history.Begin(10);
    history.Saw(kWalker, 4.5);
    CHECK_MESSAGE(history.SeenBy(kWalker) == std::optional<double>(4.5), "[pvp-lag-saw]");
    CHECK_FALSE_MESSAGE(history.SeenBy(kOther).has_value(), "[pvp-lag-saw] the other saw the step's own");
    history.Begin(11);
    CHECK_FALSE_MESSAGE(history.SeenBy(kWalker).has_value(), "[pvp-lag-saw] gone with the step");
}

TEST_CASE("world: body history: a body turns the short way, and a kind without a skeleton has its feet and yaw alone") {
    PW::BodySample a;
    a.id = kWalker;
    a.yaw = std::numbers::pi_v<float> - 0.1F;
    PW::BodySample b = a;
    b.yaw = -std::numbers::pi_v<float> + 0.3F;
    b.feet = {2.0F, 0.0F, 4.0F};
    const PW::BodySample half = PW::BlendBodies(a, b, 0.5F);
    CHECK_MESSAGE(Math::WrapRadians(half.yaw - (std::numbers::pi_v<float> + 0.1F)) == doctest::Approx(0.0F).epsilon(1e-5), "[pvp-lag-turn]");
    CHECK(half.feet.x == doctest::Approx(1.0F));
    CHECK(half.feet.z == doctest::Approx(2.0F));
    CHECK(half.shapes.empty());
}

TEST_CASE("world: body history: a body between two steps is where the Client draws it, a new life and a portal too") {
    struct Way final {
        const char* what;
        std::uint64_t life;
        std::uint32_t crossings;
        float yaw;
    };
    for (const Way& way : {Way{"a walk, turning past half a turn", 1, 0, -3.0F}, Way{"a new life", 2, 0, 1.0F}, Way{"a portal", 1, 1, 1.0F}}) {
        CAPTURE(way.what);
        PW::BodySample a = BodyAt(kWalker, 1.0F), b = BodyAt(kWalker, 3.0F, way.life);
        a.yaw = 3.0F;
        b.yaw = way.yaw;
        b.crossings = way.crossings;
        const auto drawn = [](const PW::BodySample& body) {
            return object_fps_pvp::present::RemotePose{.feet = body.feet, .yaw = body.yaw, .life = body.lifeTick, .crossings = body.crossings};
        };
        for (const float fraction : {0.25F, 0.75F}) {
            const PW::BodySample judged = PW::BlendBodies(a, b, fraction);
            const object_fps_pvp::present::RemotePose shown = object_fps_pvp::present::BlendPose(drawn(a), drawn(b), fraction);
            CHECK_MESSAGE(Math::Length(judged.feet - shown.feet) < 1e-5F, "[pvp-lag-as-drawn]");
            CHECK_MESSAGE(std::abs(Math::WrapRadians(judged.yaw - shown.yaw)) < 1e-5F, "[pvp-lag-as-drawn]");
        }
    }
}
