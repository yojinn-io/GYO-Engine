#include "engine/timeline/Playhead.hpp"

#include <cmath>

#include "engine/base/Assert.hpp"
#include "engine/math/scalar/Keyframes.hpp"
#include "engine/math/scalar/Scalar.hpp"

namespace GYO::Engine::Timeline {
namespace {

// The end a playhead moving at speed goes toward.
float EndToward(const Timeline& timeline, const float speed) noexcept {
    return speed < 0.0F ? 0.0F : timeline.Duration();
}

void CheckOut(const Timeline& timeline, const std::span<std::uint32_t> crossed) {
    GYO_ASSERT(crossed.size() >= timeline.MarkerTimes().size());
}

} // namespace

float Place(const Timeline& timeline, const float t) noexcept {
    if (timeline.WrapMode() == Wrap::Clamp) return Math::Clamp(t, 0.0F, timeline.Duration());
    return Math::WrapTime(t, timeline.Duration(), Wrap::Loop);
}

Step Advance(Playhead& playhead, const Timeline& timeline, const float delta, const std::span<std::uint32_t> crossed) {
    CheckOut(timeline, crossed);
    GYO_ASSERT(std::isfinite(delta) && delta >= 0.0F && std::isfinite(playhead.speed));
    Step step;
    if (playhead.paused) return step;
    const float from = playhead.time;
    const float to = from + delta * playhead.speed;
    step.crossed =
        Math::CrossedInstants(timeline.MarkerTimes(), from, to, timeline.Duration(), timeline.WrapMode(), crossed);
    playhead.time = Place(timeline, to);
    // By the result: the time was put back into [0, duration) from outside it.
    step.wrapped = timeline.WrapMode() == Wrap::Loop && timeline.Duration() > 0.0F && playhead.time != to;
    if (playhead.time != from) playhead.finished = false;
    if (timeline.WrapMode() == Wrap::Clamp && playhead.speed != 0.0F && !playhead.finished &&
        playhead.time == EndToward(timeline, playhead.speed)) {
        playhead.finished = true;
        step.finished = true;
    }
    return step;
}

std::size_t Seek(Playhead& playhead, const Timeline& timeline, const float t, const Crossing crossing,
                 const std::span<std::uint32_t> crossed) {
    CheckOut(timeline, crossed);
    GYO_ASSERT(std::isfinite(t));
    std::size_t count = 0;
    if (crossing == Crossing::Report) {
        count = Math::CrossedInstants(timeline.MarkerTimes(), playhead.time, t, timeline.Duration(),
                                      timeline.WrapMode(), crossed);
    }
    playhead.time = Place(timeline, t);
    playhead.finished = false;
    return count;
}

Step Skip(Playhead& playhead, const Timeline& timeline, const std::span<std::uint32_t> crossed) {
    CheckOut(timeline, crossed);
    GYO_ASSERT(std::isfinite(playhead.speed));
    const float end = EndToward(timeline, playhead.speed);
    const std::size_t passed =
        Math::CrossedInstants(timeline.MarkerTimes(), playhead.time, end, timeline.Duration(), Wrap::Clamp, crossed);
    // Keep only the markers reported on a skip, in the order passed.
    const auto& markers = timeline.Data().markers;
    std::size_t kept = 0;
    for (std::size_t i = 0; i < passed; ++i) {
        if (markers[crossed[i]].onSkip) crossed[kept++] = crossed[i];
    }
    Step step;
    step.crossed = kept;
    step.finished = !playhead.finished;
    playhead.time = end;
    playhead.paused = true;
    playhead.finished = true;
    return step;
}

} // namespace GYO::Engine::Timeline
