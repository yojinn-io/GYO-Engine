#include "model_viewer/Playback.hpp"

#include "engine/model/Retarget.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace model_viewer {
namespace {

namespace Base = GYO::Engine::Base;
namespace Model = GYO::Engine::Model;

} // namespace

std::optional<PlaybackClock::Interval> PlaybackClock::Advance(const double wallSeconds) noexcept {
    if (!playing || !(wallSeconds > 0.0) || !std::isfinite(wallSeconds) || !(durationSeconds > 0.0)) {
        return std::nullopt;
    }
    const double previous = seconds;
    double next = seconds + wallSeconds * (std::isfinite(speed) ? std::max(speed, 0.0) : 0.0);
    if (loop) {
        seconds = std::fmod(next, durationSeconds);
    } else if (next >= durationSeconds) {
        next = durationSeconds;
        seconds = durationSeconds;
        playing = false;
    } else {
        seconds = next;
    }
    if (!(next > previous)) return std::nullopt;
    return Interval{previous, next};
}

void PlaybackClock::Seek(const double clipSeconds) noexcept {
    if (!std::isfinite(clipSeconds)) return;
    seconds = std::clamp(clipSeconds, 0.0, std::max(durationSeconds, 0.0));
}

Model::Wrap PlaybackClock::Wrap() const noexcept { return loop ? Model::Wrap::Loop : Model::Wrap::Clamp; }

std::vector<std::size_t> CrossedEvents(const ClipEvents& clip, const PlaybackClock::Interval& interval,
                                       const PlaybackClock& clock) {
    // The model Module wants the instants ascending and within the duration: a document's events are ascending, and
    // one past the clip's end (a clip shortened in the file) is never crossed.
    std::vector<float> times;
    std::vector<std::size_t> indices;
    const auto duration = static_cast<float>(clock.durationSeconds);
    for (std::size_t index = 0; index < clip.events.size(); ++index) {
        const auto seconds = static_cast<float>(clip.events[index].seconds);
        if (seconds > duration) break;
        times.push_back(seconds);
        indices.push_back(index);
    }
    std::vector<std::uint32_t> crossed(times.size());
    const std::size_t count = Model::CrossedEvents(times, static_cast<float>(interval.from), static_cast<float>(interval.to),
                                                   duration, clock.Wrap(), crossed);
    std::vector<std::size_t> events;
    events.reserve(count);
    for (std::size_t i = 0; i < count; ++i) events.push_back(indices[crossed[i]]);
    return events;
}

void PreviewPose(const Model::ModelData& model, const Model::AnimationClip* clip, const PlaybackClock& clock,
                 const std::span<Model::LocalTransform> out) {
    if (clip == nullptr) {
        Model::RestPose(model.nodes, out);
        return;
    }
    Model::SampleClip(model.nodes, *clip, static_cast<float>(clock.seconds), clock.Wrap(), out);
}

Result<MovedClip> MoveClip(const Model::ModelData& source, const Model::AnimationClip& clip, const Model::ModelData& target) {
    auto binding = Model::BindByName(source.nodes, target.nodes);
    if (!binding) {
        return Base::Err(Error::Make(ErrorCode::InvalidModel, "the nodes cannot be matched by name",
                                     Base::CauseDetail(binding.error())));
    }
    auto moved = Model::Retarget(source.nodes, target.nodes, clip, binding->bindings);
    if (!moved) {
        return Base::Err(Error::Make(ErrorCode::InvalidModel, "the clip cannot be moved onto the mesh model",
                                     Base::CauseDetail(moved.error())));
    }
    return MovedClip{.clip = std::move(moved).value(), .unboundTargetNodes = binding->unmatchedTarget.size()};
}

} // namespace model_viewer
