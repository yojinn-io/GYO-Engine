#pragma once

// The sounds of one timeline player (show-mechanism declaration S-7 to S-10). A departure's cutscene has one
// (DepartureView), the sky's show another (ShowView).
//
// Segments that go on where another ends, in the timeline and in the file, are one chain, and a chain is one sound: a sound
// that was cut and not moved is heard as it was. Each frame a chain is brought to where the timeline is, from what is kept
// here of its sound; the mixer is asked nothing.
//
// Every fade is one request of the mixer's (Submitter::SetGain ramps by itself), sent as it begins: a later request replaces
// one that has not finished, so a gain sent every frame would never move.

#include "object_fps_pvp/present/SegmentSound.hpp"
#include "object_fps_pvp/present/SoundCues.hpp"

#include "engine/audio/Clip.hpp"
#include "engine/audio/Mixer.hpp"
#include "engine/time/MonotonicClock.hpp"
#include "engine/timeline/Timeline.hpp"
#include "engine/world_asset/AssetView.hpp"
#include "engine/world_time/TimeTypes.hpp"
#include "engine/world_timeline/TimelinePlayer.hpp"

#include <cstdint>
#include <functional>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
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

// The segments of a track that are one sound each, by their indices and in the order they are heard. The second of two goes
// on with the first where it has the same file, begins where that one ends, in the timeline and in the file, and neither
// asks for a fade between them; of two that could, the one written first does. A segment without a sound (nullopt: its
// payload is wrong) is in none.
[[nodiscard]] std::vector<std::vector<std::uint32_t>> ChainsOf(const GYO::Engine::Timeline::Segments& segments,
                                                               std::span<const std::optional<present::SegmentSound>> sounds);

// A player's timeline as of this frame.
struct SoundMoment final {
    // The timeline's name, for what is told of it; and the timeline (nullptr: not there, and nothing is heard).
    std::string_view name;
    const GYO::Engine::Timeline::Timeline* timeline = nullptr;
    // Its playhead, which goes on by one second a second, and whether it does now (false: paused).
    float time = 0.0F;
    bool goesOn = true;
    // Seconds of the clock the playhead goes by, from any start: how far a sound has come since it began.
    double clock = 0.0;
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

    // Every frame, after the timelines advance.
    void Follow(const SoundMoment& at, const present::SoundSettings& settings, const ClipOf& clipOf);
    // Lets go of every sound, and reads the timeline anew after that: for when the player is taken away, too.
    void LetGo(GYO::Engine::Time::TimePoint now);

private:
    struct Voice final {
        GYO::Engine::Audio::SoundHandle handle;
        present::StereoGains gains;
        float fadeOut = 0.0F;
        // Where in its file it began (seconds), and when by the timeline's clock.
        double clipFrom = 0.0;
        double since = 0.0;
        // When the last change of its gain is over for the mixer, by the same clock: one sent earlier would hold it where it is.
        double settled = 0.0;
        GYO::Engine::Time::TimePoint endsAt{};
        // Its stop is sent.
        bool ending = false;
    };
    // From a time of the timeline on, how loud.
    struct Piece final {
        float start = 0.0F;
        present::StereoGains gains;
    };
    struct Chain final {
        std::string name;  // for what is told of it
        std::string asset;
        float start = 0.0F;
        float end = 0.0F;
        float offset = 0.0F;
        // As asked for, no longer than the first and the last segment.
        std::optional<float> fadeIn;
        std::optional<float> fadeOut;
        float lastLength = 0.0F;
        std::vector<Piece> pieces;
        std::optional<Voice> voice;
        [[nodiscard]] const Piece& PieceAt(float time) const;
    };

    [[nodiscard]] bool IsRead(const GYO::Engine::Timeline::Timeline& timeline) const;
    // Only after LetGo: it adds to nothing.
    void Read(const SoundMoment& at, const present::SoundSettings& settings);
    void Begin(Chain& chain, const SoundMoment& at, const ClipOf& clipOf);
    void Keep(Chain& chain, const SoundMoment& at);
    void SendEnd(Voice& voice, GYO::Engine::Time::TimePoint now);
    void FadeAway(const Voice& voice, float seconds, GYO::Engine::Time::TimePoint now);
    void TellOnce(std::string line);

    GYO::Engine::Audio::Submitter* out_ = nullptr;
    SoundFades fades_;
    // The sound tracks that the chains are of, by their place in the timeline.
    std::vector<std::pair<std::size_t, GYO::Engine::Timeline::Segments>> read_;
    std::vector<Chain> chains_;
    std::set<std::string> told_;
};

// Follows a player of the World (in Main/PostUpdate, after WTL::TimelineSet), its clips from the asset store.
void FollowPlayer(TimelineSounds& sounds, std::string_view name, const GYO::Engine::WorldTimeline::TimelinePlayer& player,
                  const GYO::Engine::WorldTimeline::TimelineStatus& status, const GYO::Engine::WorldAsset::AssetView& view,
                  const GYO::Engine::WorldTime::ActiveTime& active, const GYO::Engine::WorldTime::RealTime& real,
                  const present::SoundSettings& settings);

} // namespace object_fps_pvp::client
