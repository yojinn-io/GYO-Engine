#pragma once

#include "model_viewer/Error.hpp"
#include "model_viewer/ModelEvents.hpp"

#include "engine/model/Animation.hpp"
#include "engine/model/ModelData.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

// Playback of one clip in the preview: wall time becomes clip seconds through the speed, and nothing else. The pose
// and the events crossed are the model Module's (SampleClip, CrossedEvents).
namespace model_viewer {

struct PlaybackClock final {
    double durationSeconds = 0.0;
    double speed = 1.0; // clip seconds per wall second; below 0 or not finite counts as 0
    bool loop = true;
    bool playing = false;
    double seconds = 0.0; // clip seconds, in [0, durationSeconds]

    // The clip seconds a step went through, unwrapped (to may pass the duration when looping).
    struct Interval final {
        double from = 0.0;
        double to = 0.0;
    };

    // Moves seconds on by wallSeconds * speed while playing. A looping clock wraps into [0, durationSeconds); a
    // clamped one stops at the end. A negative or non-finite wall time, or a clip of no length, moves nothing. Returns
    // the interval it went through, or none when it did not move.
    std::optional<Interval> Advance(double wallSeconds) noexcept;
    // Clamped into [0, durationSeconds].
    void Seek(double clipSeconds) noexcept;
    [[nodiscard]] GYO::Engine::Model::Wrap Wrap() const noexcept;
};

// The events of clip that interval passes, by index, in the order passed: the model Module's CrossedEvents on the
// events' seconds (as the float the clip's time is), each once, also across a loop's end.
[[nodiscard]] std::vector<std::size_t> CrossedEvents(const ClipEvents& clip, const PlaybackClock::Interval& interval,
                                                     const PlaybackClock& clock);

// The pose the preview draws: the clip at the clock's seconds, or the rest pose without a clip. out has one
// transform per node of model.
void PreviewPose(const GYO::Engine::Model::ModelData& model, const GYO::Engine::Model::AnimationClip* clip,
                 const PlaybackClock& clock, std::span<GYO::Engine::Model::LocalTransform> out);

// A clip of source moved onto target's nodes by name (Model::BindByName, Model::Retarget), to show an animation model's
// clip on the mesh model it was made for. unboundTargetNodes: the target nodes no source node has the name of (they
// keep their rest pose). InvalidModel with the cause when the names or rest poses do not allow it.
struct MovedClip final {
    GYO::Engine::Model::AnimationClip clip;
    std::size_t unboundTargetNodes = 0;
};
[[nodiscard]] Result<MovedClip> MoveClip(const GYO::Engine::Model::ModelData& source,
                                         const GYO::Engine::Model::AnimationClip& clip,
                                         const GYO::Engine::Model::ModelData& target);

} // namespace model_viewer
