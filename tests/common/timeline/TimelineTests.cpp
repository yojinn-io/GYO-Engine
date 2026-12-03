#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest/doctest.h"

#include <cmath>
#include <cstdint>
#include <limits>
#include <string>
#include <vector>

#include "engine/math/scalar/Constants.hpp"
#include "engine/timeline/Playhead.hpp"
#include "engine/timeline/Sample.hpp"
#include "engine/timeline/Timeline.hpp"

// The timeline Module's library (timeline.zh-Hant.md section 2): Validate,
// sampling curves and segments, and the playhead (Advance, Seek, Skip), on
// timelines written here, so each case shows the values it expects.

using namespace GYO::Engine;
using Math::Quaternion;
using Math::Vec3;
using Timeline::Color;
using Timeline::CurveKeys;
using Timeline::Interp;
using Timeline::Marker;
using Timeline::Playhead;
using Timeline::Segment;
using Timeline::Segments;
using Timeline::TimelineCode;
using Timeline::TimelineData;
using Timeline::Track;
using Timeline::Wrap;

namespace {

constexpr float kNaN = std::numeric_limits<float>::quiet_NaN();

template <class T>
CurveKeys<T> Keys(std::vector<float> times, std::vector<T> values, const Interp interp) {
    CurveKeys<T> keys;
    keys.interps.assign(times.size(), interp);
    keys.times = std::move(times);
    keys.values = std::move(values);
    return keys;
}

template <class T>
Track CurveTrack(CurveKeys<T> keys, std::string kind = "k", std::string binding = "b") {
    return Track{std::move(kind), std::move(binding), Timeline::CurveValues{std::move(keys)}};
}

Track SegmentTrack(Segments segments) { return Track{"k", "b", std::move(segments)}; }

TimelineData Data(const float duration, std::vector<Track> tracks = {}, std::vector<Marker> markers = {},
                  const Wrap wrap = Wrap::Clamp) {
    TimelineData data;
    data.duration = duration;
    data.wrap = wrap;
    data.tracks = std::move(tracks);
    data.markers = std::move(markers);
    return data;
}

TimelineCode CodeOf(const TimelineData& data) {
    const auto checked = Timeline::Validate(data);
    REQUIRE_FALSE(checked);
    return checked.error().code;
}

Timeline::Timeline Make(TimelineData data) {
    auto made = Timeline::Timeline::Make(std::move(data));
    REQUIRE(made);
    return std::move(made).value();
}

// Markers named by their index, at the given times.
std::vector<Marker> MarkersAt(const std::vector<float>& times, const std::vector<bool>& onSkip = {}) {
    std::vector<Marker> markers;
    for (std::size_t i = 0; i < times.size(); ++i) {
        markers.push_back(Marker{times[i], "m" + std::to_string(i), {}, i < onSkip.size() && onSkip[i]});
    }
    return markers;
}

std::vector<std::uint32_t> First(const std::vector<std::uint32_t>& all, const std::size_t count) {
    return {all.begin(), all.begin() + static_cast<std::ptrdiff_t>(count)};
}

bool Near(const float a, const float b, const float tolerance = 1e-5F) { return std::fabs(a - b) <= tolerance; }

} // namespace

// --- Validate ---------------------------------------------------------------------------------------------------

TEST_CASE("Timeline Validate accepts a timeline of every track shape") {
    TimelineData data = Data(4.0F,
                             {CurveTrack(Keys<float>({0.0F, 4.0F}, {0.0F, 1.0F}, Interp::Smooth)),
                              CurveTrack(Keys<Quaternion>({1.0F}, {Quaternion{}}, Interp::Linear)),
                              CurveTrack(Keys<std::string>({0.0F, 2.0F}, {"a", "b"}, Interp::Step)),
                              SegmentTrack({Segment{0.5F, 4.0F, "sounds/wind.wav", {}, 0.0F, 1.0F, {}}})},
                             MarkersAt({0.0F, 2.0F, 2.0F, 4.0F}));
    CHECK(Timeline::Validate(data));
}

TEST_CASE("Timeline Validate refuses a duration that is not finite or is negative") {
    CHECK(CodeOf(Data(-1.0F)) == TimelineCode::BadDuration);
    CHECK(CodeOf(Data(kNaN)) == TimelineCode::BadDuration);
    CHECK(CodeOf(Data(std::numeric_limits<float>::infinity())) == TimelineCode::BadDuration);
    CHECK(Timeline::Validate(Data(0.0F)));
}

TEST_CASE("Timeline Validate refuses a track with an empty kind or binding") {
    CHECK(CodeOf(Data(1.0F, {CurveTrack(Keys<float>({0.0F}, {0.0F}, Interp::Step), "", "b")})) ==
          TimelineCode::BadTrack);
    CHECK(CodeOf(Data(1.0F, {CurveTrack(Keys<float>({0.0F}, {0.0F}, Interp::Step), "k", "")})) ==
          TimelineCode::BadTrack);
}

TEST_CASE("Timeline Validate refuses keys that are empty, uneven, out of order, outside the duration or not finite") {
    CHECK(CodeOf(Data(1.0F, {CurveTrack(Keys<float>({}, {}, Interp::Step))})) == TimelineCode::BadKeys);
    CurveKeys<float> uneven = Keys<float>({0.0F, 1.0F}, {0.0F, 1.0F}, Interp::Step);
    uneven.values.pop_back();
    CHECK(CodeOf(Data(1.0F, {CurveTrack(uneven)})) == TimelineCode::BadKeys);
    CurveKeys<float> noInterp = Keys<float>({0.0F, 1.0F}, {0.0F, 1.0F}, Interp::Step);
    noInterp.interps.pop_back();
    CHECK(CodeOf(Data(1.0F, {CurveTrack(noInterp)})) == TimelineCode::BadKeys);
    CHECK(CodeOf(Data(1.0F, {CurveTrack(Keys<float>({0.5F, 0.5F}, {0.0F, 1.0F}, Interp::Step))})) ==
          TimelineCode::BadKeys);
    CHECK(CodeOf(Data(1.0F, {CurveTrack(Keys<float>({0.6F, 0.5F}, {0.0F, 1.0F}, Interp::Step))})) ==
          TimelineCode::BadKeys);
    CHECK(CodeOf(Data(1.0F, {CurveTrack(Keys<float>({-0.1F}, {0.0F}, Interp::Step))})) == TimelineCode::BadKeys);
    CHECK(CodeOf(Data(1.0F, {CurveTrack(Keys<float>({1.1F}, {0.0F}, Interp::Step))})) == TimelineCode::BadKeys);
    CHECK(CodeOf(Data(1.0F, {CurveTrack(Keys<float>({kNaN}, {0.0F}, Interp::Step))})) == TimelineCode::BadKeys);
    CHECK(CodeOf(Data(1.0F, {CurveTrack(Keys<float>({0.0F}, {kNaN}, Interp::Step))})) == TimelineCode::BadKeys);
    CHECK(CodeOf(Data(1.0F, {CurveTrack(Keys<Vec3>({0.0F}, {Vec3{0.0F, kNaN, 0.0F}}, Interp::Step))})) ==
          TimelineCode::BadKeys);
    CHECK(CodeOf(Data(1.0F, {CurveTrack(Keys<Color>({0.0F}, {Color{0.0F, 0.0F, 0.0F, kNaN}}, Interp::Step))})) ==
          TimelineCode::BadKeys);
}

TEST_CASE("Timeline Validate refuses an interpolation the value type does not take") {
    CHECK(CodeOf(Data(1.0F, {CurveTrack(Keys<bool>({0.0F}, {true}, Interp::Linear))})) == TimelineCode::BadInterp);
    CHECK(CodeOf(Data(1.0F, {CurveTrack(Keys<std::string>({0.0F}, {"a"}, Interp::Smooth))})) ==
          TimelineCode::BadInterp);
    CHECK(CodeOf(Data(1.0F, {CurveTrack(Keys<Quaternion>({0.0F}, {Quaternion{}}, Interp::Smooth))})) ==
          TimelineCode::BadInterp);
    CHECK(CodeOf(Data(1.0F, {CurveTrack(Keys<float>({0.0F}, {0.0F}, static_cast<Interp>(9)))})) ==
          TimelineCode::BadInterp);
    // Even the last key's interpolation, which is never used, is one the type takes.
    CurveKeys<bool> last = Keys<bool>({0.0F, 1.0F}, {true, false}, Interp::Step);
    last.interps.back() = Interp::Smooth;
    CHECK(CodeOf(Data(1.0F, {CurveTrack(last)})) == TimelineCode::BadInterp);
}

TEST_CASE("Timeline Validate refuses a segment that is not finite, outside the duration, reversed or without an asset") {
    const auto code = [](const Segment& segment) { return CodeOf(Data(2.0F, {SegmentTrack({segment})})); };
    CHECK(code(Segment{1.0F, 0.5F, "a", {}, 0.0F, 1.0F, {}}) == TimelineCode::BadSegment);
    CHECK(code(Segment{-0.5F, 0.5F, "a", {}, 0.0F, 1.0F, {}}) == TimelineCode::BadSegment);
    CHECK(code(Segment{0.0F, 2.5F, "a", {}, 0.0F, 1.0F, {}}) == TimelineCode::BadSegment);
    CHECK(code(Segment{0.0F, 1.0F, "", {}, 0.0F, 1.0F, {}}) == TimelineCode::BadSegment);
    CHECK(code(Segment{0.0F, 1.0F, "a", {}, kNaN, 1.0F, {}}) == TimelineCode::BadSegment);
    CHECK(code(Segment{0.0F, 1.0F, "a", {}, 0.0F, kNaN, {}}) == TimelineCode::BadSegment);
    CHECK(Timeline::Validate(Data(2.0F, {SegmentTrack({Segment{1.0F, 1.0F, "a", {}, 0.0F, -2.0F, {}}})})));
}

TEST_CASE("Timeline Validate refuses markers outside the duration, not finite or out of order") {
    CHECK(CodeOf(Data(1.0F, {}, MarkersAt({0.5F, 0.4F}))) == TimelineCode::BadMarker);
    CHECK(CodeOf(Data(1.0F, {}, MarkersAt({1.5F}))) == TimelineCode::BadMarker);
    CHECK(CodeOf(Data(1.0F, {}, MarkersAt({-0.5F}))) == TimelineCode::BadMarker);
    CHECK(CodeOf(Data(1.0F, {}, MarkersAt({kNaN}))) == TimelineCode::BadMarker);
    // No time passes in a timeline of duration 0: a marker would never be crossed.
    CHECK(CodeOf(Data(0.0F, {}, MarkersAt({0.0F}))) == TimelineCode::BadMarker);
}

TEST_CASE("Timeline Validate reports the first broken rule, with the track and key in the detail") {
    const auto checked = Timeline::Validate(Data(
        1.0F, {CurveTrack(Keys<float>({0.0F}, {0.0F}, Interp::Step)),
               CurveTrack(Keys<float>({0.0F, 0.5F, 0.5F}, {0.0F, 1.0F, 2.0F}, Interp::Step))},
        MarkersAt({2.0F})));
    REQUIRE_FALSE(checked);
    CHECK(checked.error().code == TimelineCode::BadKeys);
    CHECK(checked.error().detail == "track 1 key 2");
    CHECK(CodeOf(Data(-1.0F, {CurveTrack(Keys<float>({}, {}, Interp::Step), "", "")})) == TimelineCode::BadDuration);
    CHECK(Timeline::Timeline::Make(Data(1.0F, {}, MarkersAt({2.0F}))).error().code == TimelineCode::BadMarker);
}

// --- Sampling ---------------------------------------------------------------------------------------------------

TEST_CASE("Timeline Sample holds the first and last values outside the keys and a key's value on it") {
    const auto keys = Keys<float>({1.0F, 2.0F, 3.0F}, {10.0F, 20.0F, 40.0F}, Interp::Linear);
    CHECK(Timeline::Sample(keys, 0.0F) == 10.0F);
    CHECK(Timeline::Sample(keys, 1.0F) == 10.0F);
    CHECK(Timeline::Sample(keys, 2.0F) == 20.0F);
    CHECK(Timeline::Sample(keys, 3.0F) == 40.0F);
    CHECK(Timeline::Sample(keys, 9.0F) == 40.0F);
}

TEST_CASE("Timeline Sample steps, and moves linearly, by the earlier key's interpolation") {
    auto keys = Keys<float>({0.0F, 1.0F, 2.0F}, {0.0F, 10.0F, 30.0F}, Interp::Linear);
    keys.interps[1] = Interp::Step;
    CHECK(Timeline::Sample(keys, 0.25F) == 2.5F);
    CHECK(Timeline::Sample(keys, 1.5F) == 10.0F);
    CHECK(Timeline::Sample(keys, 1.999F) == 10.0F);
    const auto vec = Keys<Vec3>({0.0F, 2.0F}, {Vec3{0, 0, 0}, Vec3{2, 4, -8}}, Interp::Linear);
    const Vec3 v = Timeline::Sample(vec, 0.5F);
    CHECK(v.x == 0.5F);
    CHECK(v.y == 1.0F);
    CHECK(v.z == -2.0F);
    const auto color = Keys<Color>({0.0F, 1.0F}, {Color{0, 0, 0, 1}, Color{1, 0.5F, 0, 0}}, Interp::Linear);
    const Color c = Timeline::Sample(color, 0.5F);
    CHECK(c.x == 0.5F);
    CHECK(c.y == 0.25F);
    CHECK(c.w == 0.5F);
    const auto flag = Keys<bool>({0.0F, 1.0F}, {false, true}, Interp::Step);
    CHECK_FALSE(Timeline::Sample(flag, 0.99F));
    CHECK(Timeline::Sample(flag, 1.0F));
    const auto text = Keys<std::string>({0.0F, 1.0F}, {"one", "two"}, Interp::Step);
    CHECK(Timeline::Sample(text, 0.5F) == "one");
    CHECK(Timeline::Sample(text, 1.5F) == "two");
}

TEST_CASE("Timeline Sample turns a Quat by the shortest path") {
    const Quaternion quarter = Math::MakeQuaternionFromAxisAngle(Vec3{0, 1, 0}, Math::HalfPi);
    const Quaternion eighth = Math::MakeQuaternionFromAxisAngle(Vec3{0, 1, 0}, Math::Pi / 4.0F);
    // The same end turn written as its negative: the path is still the short one.
    const Quaternion negated{-quarter.x, -quarter.y, -quarter.z, -quarter.w};
    for (const Quaternion end : {quarter, negated}) {
        const auto keys = Keys<Quaternion>({0.0F, 1.0F}, {Quaternion{}, end}, Interp::Linear);
        const Quaternion q = Timeline::Sample(keys, 0.5F);
        CHECK(std::fabs(Math::Dot(q, eighth)) == doctest::Approx(1.0F).epsilon(1e-6));
    }
}

TEST_CASE("Timeline Sample's Smooth is Catmull-Rom on even keys and passes through every key") {
    // Even keys 0, 1, 3, 4 at 0, 1, 2, 3: between keys 1 and 2 at a quarter of the
    // way, 0.5 * (2 p1 + (p2 - p0) s + (2 p0 - 5 p1 + 4 p2 - p3) s^2 + (3 p1 - p0 - 3 p2 + p3) s^3)
    // = 0.5 * (2 + 0.75 + 0.1875 - 0.03125) = 1.453125 (linear would give 1.5).
    const auto keys = Keys<float>({0.0F, 1.0F, 2.0F, 3.0F}, {0.0F, 1.0F, 3.0F, 4.0F}, Interp::Smooth);
    CHECK(Near(Timeline::Sample(keys, 1.25F), 1.453125F));
    for (std::size_t i = 0; i < keys.times.size(); ++i) {
        CAPTURE(i);
        CHECK(Timeline::Sample(keys, keys.times[i]) == keys.values[i]);
    }
    // Uneven keys: through every key as well, and off the straight line between them.
    const auto uneven = Keys<float>({0.0F, 0.2F, 1.5F, 2.0F}, {0.0F, 2.0F, -1.0F, 5.0F}, Interp::Smooth);
    for (std::size_t i = 0; i < uneven.times.size(); ++i) CHECK(Near(Timeline::Sample(uneven, uneven.times[i]), uneven.values[i]));
    CHECK_FALSE(Near(Timeline::Sample(uneven, 0.85F), 0.5F, 1e-3F));
}

TEST_CASE("Timeline Sample's Smooth uses the keys themselves as the neighbours at the ends") {
    // Two keys only: each end's missing neighbour is the key itself, so the
    // curve is Barry-Goldman's with pre = from and post = to (not linear).
    const auto keys = Keys<float>({0.0F, 1.0F}, {0.0F, 1.0F}, Interp::Smooth);
    const float quarter = Timeline::Sample(keys, 0.25F);
    // pre = from at 0, post = to at 1: a1 = 0, a2 = 0.25, a3 = 1, b1 = 0.0625,
    // b2 = 0.4375, result 0.0625 * 0.75 + 0.4375 * 0.25 = 0.15625.
    CHECK(Near(quarter, 0.15625F));
    const auto vec = Keys<Vec3>({0.0F, 1.0F}, {Vec3{0, 0, 0}, Vec3{0, 4, 0}}, Interp::Smooth);
    CHECK(Near(Timeline::Sample(vec, 0.25F).y, 0.625F));
    const auto color = Keys<Color>({0.0F, 1.0F}, {Color{0, 0, 0, 0}, Color{1, 1, 1, 1}}, Interp::Smooth);
    CHECK(Near(Timeline::Sample(color, 0.25F).z, 0.15625F));
}

TEST_CASE("Timeline segments play from their start, before their end, at offset plus time in times speed") {
    const Segment segment{1.0F, 3.0F, "a", "walk", 0.5F, 2.0F, {}};
    CHECK_FALSE(Timeline::Plays(segment, 0.999F));
    CHECK(Timeline::Plays(segment, 1.0F));
    CHECK(Timeline::Plays(segment, 2.999F));
    CHECK_FALSE(Timeline::Plays(segment, 3.0F));
    CHECK(Timeline::ClipTime(segment, 1.0F) == 0.5F);
    CHECK(Timeline::ClipTime(segment, 2.0F) == 2.5F);
}

// --- Playhead ---------------------------------------------------------------------------------------------------

TEST_CASE("Timeline Advance crosses markers forward on [from, to) and reports the end once") {
    const auto timeline = Make(Data(2.0F, {}, MarkersAt({0.0F, 1.0F, 1.0F, 2.0F})));
    std::vector<std::uint32_t> out(4);
    Playhead playhead;
    auto step = Timeline::Advance(playhead, timeline, 1.0F, out);
    CHECK(First(out, step.crossed) == std::vector<std::uint32_t>{0});
    CHECK_FALSE(step.finished);
    CHECK(playhead.time == 1.0F);
    step = Timeline::Advance(playhead, timeline, 5.0F, out);
    // Reaching the end crosses the instant on it as well.
    CHECK(First(out, step.crossed) == std::vector<std::uint32_t>{1, 2, 3});
    CHECK(step.finished);
    CHECK(playhead.time == 2.0F);
    step = Timeline::Advance(playhead, timeline, 1.0F, out);
    CHECK(step.crossed == 0);
    CHECK_FALSE(step.finished);
}

TEST_CASE("Timeline Advance backward reports reaching 0, and again the end after turning back") {
    const auto timeline = Make(Data(2.0F, {}, MarkersAt({0.0F, 1.5F})));
    std::vector<std::uint32_t> out(2);
    Playhead playhead;
    playhead.time = 2.0F;
    playhead.speed = -2.0F;
    auto step = Timeline::Advance(playhead, timeline, 0.5F, out); // to 1.0: crosses (1.0, 2.0]
    CHECK(First(out, step.crossed) == std::vector<std::uint32_t>{1});
    step = Timeline::Advance(playhead, timeline, 1.0F, out);
    CHECK(First(out, step.crossed) == std::vector<std::uint32_t>{0});
    CHECK(step.finished);
    CHECK(playhead.time == 0.0F);
    playhead.speed = 1.0F;
    step = Timeline::Advance(playhead, timeline, 3.0F, out);
    CHECK(step.finished);
}

TEST_CASE("Timeline Advance does not move a paused playhead, nor one at speed 0") {
    const auto timeline = Make(Data(1.0F, {}, MarkersAt({0.0F})));
    std::vector<std::uint32_t> out(1);
    Playhead playhead;
    playhead.paused = true;
    auto step = Timeline::Advance(playhead, timeline, 0.5F, out);
    CHECK(step.crossed == 0);
    CHECK(playhead.time == 0.0F);
    playhead.paused = false;
    playhead.speed = 0.0F;
    step = Timeline::Advance(playhead, timeline, 0.5F, out);
    CHECK(step.crossed == 0);
    CHECK_FALSE(step.finished);
    CHECK(playhead.time == 0.0F);
}

TEST_CASE("Timeline Advance on a loop goes round, crosses the end into the start and never finishes") {
    const auto timeline = Make(Data(1.0F, {}, MarkersAt({0.0F, 0.5F, 1.0F}), Wrap::Loop));
    std::vector<std::uint32_t> out(3);
    Playhead playhead;
    playhead.time = 0.75F;
    const auto step = Timeline::Advance(playhead, timeline, 0.5F, out); // 0.75 to 1.25
    CHECK(First(out, step.crossed) == std::vector<std::uint32_t>{2, 0});
    CHECK_FALSE(step.finished);
    CHECK(step.wrapped);
    CHECK(playhead.time == 0.25F);
    const auto inside = Timeline::Advance(playhead, timeline, 0.25F, out);
    CHECK_FALSE(inside.wrapped);
}

TEST_CASE("Timeline Advance crosses equal instants together and a whole loop once each, from where it starts") {
    // Written out by hand (the rule is Math::CrossedInstants's, shared with the model Module's clip events).
    const std::vector<float> times{0.0F, 0.25F, 0.5F, 0.5F, 1.0F};
    std::vector<std::uint32_t> out(times.size());
    {
        const auto timeline = Make(Data(1.0F, {}, MarkersAt(times)));
        Playhead playhead;
        playhead.time = 0.25F;
        auto step = Timeline::Advance(playhead, timeline, 0.25F, out); // [0.25, 0.5): the two on 0.5 wait
        CHECK(First(out, step.crossed) == std::vector<std::uint32_t>{1});
        step = Timeline::Advance(playhead, timeline, 0.1F, out);
        CHECK(First(out, step.crossed) == std::vector<std::uint32_t>{2, 3});
        playhead.speed = -1.0F;
        step = Timeline::Advance(playhead, timeline, 0.6F, out); // (0, 0.6] reaching 0: back down to 0
        CHECK(First(out, step.crossed) == std::vector<std::uint32_t>{3, 2, 1, 0});
    }
    {
        const auto timeline = Make(Data(1.0F, {}, MarkersAt(times), Wrap::Loop));
        Playhead playhead;
        playhead.time = 0.4F;
        const auto step = Timeline::Advance(playhead, timeline, 2.5F, out); // more than a whole loop
        CHECK(First(out, step.crossed) == std::vector<std::uint32_t>{2, 3, 4, 0, 1});
        CHECK(step.wrapped);
        CHECK(playhead.time == doctest::Approx(0.9F));
    }
}

TEST_CASE("Timeline Seek reports the markers on the way, or none, and clears finished") {
    const auto timeline = Make(Data(2.0F, {}, MarkersAt({0.5F, 1.0F, 1.5F})));
    std::vector<std::uint32_t> out(3);
    Playhead playhead;
    std::size_t count = Timeline::Seek(playhead, timeline, 1.2F, Timeline::Crossing::Report, out);
    CHECK(First(out, count) == std::vector<std::uint32_t>{0, 1});
    CHECK(playhead.time == 1.2F);
    count = Timeline::Seek(playhead, timeline, 0.2F, Timeline::Crossing::Report, out); // backward: (0.2, 1.2]
    CHECK(First(out, count) == std::vector<std::uint32_t>{1, 0});
    count = Timeline::Seek(playhead, timeline, 1.9F, Timeline::Crossing::Silent, out);
    CHECK(count == 0);
    CHECK(playhead.time == 1.9F);
    // Past the end is held at it; finished is cleared, so arriving reports it.
    auto step = Timeline::Advance(playhead, timeline, 1.0F, out);
    CHECK(step.finished);
    count = Timeline::Seek(playhead, timeline, 5.0F, Timeline::Crossing::Silent, out);
    CHECK(playhead.time == 2.0F);
    CHECK_FALSE(playhead.finished);
    step = Timeline::Advance(playhead, timeline, 0.0F, out);
    CHECK(step.finished);
}

TEST_CASE("Timeline Seek on a loop wraps the time") {
    const auto timeline = Make(Data(2.0F, {}, {}, Wrap::Loop));
    std::vector<std::uint32_t> out;
    Playhead playhead;
    static_cast<void>(Timeline::Seek(playhead, timeline, 5.0F, Timeline::Crossing::Silent, out));
    CHECK(playhead.time == 1.0F);
    static_cast<void>(Timeline::Seek(playhead, timeline, -0.5F, Timeline::Crossing::Silent, out));
    CHECK(playhead.time == 1.5F);
}

TEST_CASE("Timeline Skip goes to the end, pauses, reports only the onSkip markers it passes and finished once") {
    const auto timeline =
        Make(Data(3.0F, {}, MarkersAt({0.5F, 1.0F, 2.0F, 2.5F, 3.0F}, {true, false, true, false, true})));
    std::vector<std::uint32_t> out(5);
    Playhead playhead;
    playhead.time = 0.75F; // past marker 0
    auto step = Timeline::Skip(playhead, timeline, out);
    CHECK(First(out, step.crossed) == std::vector<std::uint32_t>{2, 4});
    CHECK(step.finished);
    CHECK(playhead.time == 3.0F);
    CHECK(playhead.paused);
    step = Timeline::Skip(playhead, timeline, out);
    CHECK(step.crossed == 0);
    CHECK_FALSE(step.finished);
}

TEST_CASE("Timeline Skip backward goes to 0, and a skipped loop ends at its duration") {
    const auto timeline = Make(Data(2.0F, {}, MarkersAt({0.0F, 1.0F}, {true, true})));
    std::vector<std::uint32_t> out(2);
    Playhead playhead;
    playhead.time = 1.5F;
    playhead.speed = -1.0F;
    auto step = Timeline::Skip(playhead, timeline, out);
    CHECK(First(out, step.crossed) == std::vector<std::uint32_t>{1, 0});
    CHECK(playhead.time == 0.0F);
    CHECK(step.finished);

    const auto loop = Make(Data(2.0F, {}, MarkersAt({1.5F}, {true}), Wrap::Loop));
    Playhead looping;
    looping.time = 0.5F;
    step = Timeline::Skip(looping, loop, out);
    CHECK(First(out, step.crossed) == std::vector<std::uint32_t>{0});
    CHECK(step.finished);
    CHECK(looping.time == 2.0F);
    CHECK(looping.paused);
}
