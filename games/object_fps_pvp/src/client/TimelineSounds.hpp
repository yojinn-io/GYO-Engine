#pragma once

// The sounds of one timeline player (show-mechanism declaration S-7 to S-10): the segments of its sound tracks as they are
// entered and left, each with the fades it asks for and those an edge needs so as not to click. A departure's cutscene has
// one (DepartureView), the sky's show another (ShowView).
//
// Every fade is one request of the mixer's (Submitter::SetGain ramps by itself), sent as it begins: a later request replaces
// one that has not finished, so a gain sent every frame would never move.

#include "object_fps_pvp/present/SegmentSound.hpp"
#include "object_fps_pvp/present/SoundCues.hpp"

#include "engine/audio/Clip.hpp"
#include "engine/audio/Mixer.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/time/MonotonicClock.hpp"
#include "engine/timeline/Timeline.hpp"
#include "engine/world_timeline/TimelinePlayer.hpp"

#include <cstdint>
#include <functional>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace object_fps_pvp::client {

// The kind of a timeline's segment tracks that play sounds: each segment's asset is the clip, its payload how it is heard
// (present::ParseSegmentSound). The sound is centred: heard where the camera is.
inline constexpr std::string_view kTimelineSoundTrack = "sound";

// Seconds of the fades no payload asks for.
struct SoundFades final {
    // An edge inside its file, a sound joined part way through, and a seam's change of volume: enough not to click.
    float edge = 0.02F;
    // Jumped away from.
    float cut = 0.02F;
    // Paused, another timeline in its place, or let go.
    float letGo = 0.3F;
};
// A cutscene's: whatever ends its sounds before their end ends them at once.
inline constexpr SoundFades kCutsceneFades{.cut = 0.0F, .letGo = 0.0F};

// Seconds: a jump that leaves a sound no further than this from where it should be does not stop it. One that is a little
// off is not heard to be, one that starts again is.
inline constexpr double kSoundStaysWithin = 0.25;

// A player's timeline as of this frame.
struct SoundMoment final {
    GYO::Kernel::EntityId player = 0;
    // The timeline's name, for what is told of it; and the timeline (nullptr: not there, and nothing starts).
    std::string_view name;
    const GYO::Engine::Timeline::Timeline* timeline = nullptr;
    // Its playhead.
    float time = 0.0F;
    // Real seconds, from any start: the sounds go on by it.
    double real = 0.0;
    // The same moment on the mixer's time base.
    GYO::Engine::Time::TimePoint now{};
};

class TimelineSounds final {
public:
    // An asset's clip (nullptr: not there).
    using ClipOf = std::function<const GYO::Engine::Audio::Clip*(const std::string& asset)>;

    TimelineSounds() = default;
    // out: nullptr plays nothing. It outlives this.
    explicit TimelineSounds(GYO::Engine::Audio::Submitter* out, const SoundFades& fades = {}) noexcept : out_(out), fades_(fades) {}

    // Every frame, after the timelines advance, with the segments' messages of the frame (other players' are passed over).
    void Follow(std::span<const GYO::Engine::WorldTimeline::TimelineSegment* const> moves, const SoundMoment& at,
                const present::SoundSettings& settings, const ClipOf& clipOf);
    // Lets go of every sound: for when the player is taken away, which sends no message.
    void LetGo(GYO::Engine::Time::TimePoint now);

private:
    struct Voice final {
        GYO::Engine::Audio::SoundHandle handle;
        std::uint32_t track = 0;
        std::uint32_t index = 0;
        GYO::Engine::Timeline::Segment segment;
        present::SegmentSound heard;
        present::StereoGains gains;
        float fadeOut = 0.0F;
        // The segment after it is the same sound, and goes on with it: it does not end.
        bool handsOver = false;
        // Where in its file it began (seconds), and when: it goes on by the clock, whatever the timeline does.
        double clipFrom = 0.0;
        double since = 0.0;
        // When its fade in is over for the mixer: a fade out sent earlier would hold it where it is.
        double settled = 0.0;
        GYO::Engine::Time::TimePoint endsAt{};
        // Its stop is sent.
        bool ending = false;
        // Left this frame, why; none taking it over, it ends.
        std::optional<GYO::Engine::WorldTimeline::TimelineSegmentCause> left;
    };

    void Enter(const GYO::Engine::WorldTimeline::TimelineSegment& move, const SoundMoment& at, const present::SoundSettings& settings,
               const ClipOf& clipOf);
    // The sound left this frame that a segment goes on with instead of starting its own (nullptr: none).
    [[nodiscard]] Voice* Continued(const GYO::Engine::WorldTimeline::TimelineSegment& move, const Voice& next, const SoundMoment& at);
    void EndInTime(Voice& voice, const SoundMoment& at);
    void Leave(Voice& voice, const SoundMoment& at);
    void SendEnd(Voice& voice, const SoundMoment& at);
    void FadeAway(Voice& voice, float seconds, GYO::Engine::Time::TimePoint now);
    void TellOnce(std::string line);

    GYO::Engine::Audio::Submitter* out_ = nullptr;
    SoundFades fades_;
    std::vector<Voice> voices_;
    std::set<std::string> told_;
};

} // namespace object_fps_pvp::client
