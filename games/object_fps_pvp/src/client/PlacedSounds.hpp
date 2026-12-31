#pragma once

// The sounds a map's scene places, as the mixer plays them. What is heard of one follows the ear every frame, which the
// ambience's one way to change its volume is not for: so they have a Submitter and a rule of their own.

#include "object_fps_pvp/data/PlacedSound.hpp"

#include "engine/audio/Clip.hpp"
#include "engine/audio/Mixer.hpp"
#include "engine/math/linear/Vec3.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/time/MonotonicClock.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace object_fps_pvp::client {

// The Product's one (its buffer): a World is built again for every screen and map, and a sound that is let go of still
// has to be faded out and stopped.
class PlacedSounds final {
public:
    explicit PlacedSounds(GYO::Engine::Audio::Submitter submitter) : submitter_(std::move(submitter)) {}

    struct Placed final {
        std::uint32_t id = 0;  // its own among the map's
        const data::PlacedSound* sound = nullptr;
        const GYO::Engine::Audio::Clip* clip = nullptr;  // null: not loaded; it waits
    };
    struct Ear final {
        GYO::Engine::Math::Vec3 at{};
        float yaw = 0.0F;
    };
    struct Settings final {
        float volume = 0.0F;        // 0 to 1, on every one's own
        float occludedGain = 0.0F;  // 0 to 1, behind a wall
        std::size_t most = 0;       // that play at once, but for those that go
    };
    // Every frame of a map, all of its sounds: begins those that come to be heard, has each as loud as it is from there
    // (occluded: whether something stands between the ear and a place), and lets go of the others.
    void Play(std::span<const Placed> placed, const Ear& ear, const Settings& settings,
              const std::function<bool(const GYO::Engine::Math::Vec3&)>& occluded, GYO::Engine::Time::TimePoint now);
    // The map is left: all of them go.
    void Leave();
    // Every frame of every screen: fades out and stops those that go. One the mixer had no room for is sent again.
    void Settle(GYO::Engine::Time::TimePoint now);

private:
    struct Playing final {
        std::uint32_t id = 0;
        GYO::Engine::Audio::SoundHandle sound;
        GYO::Engine::Time::TimePoint begins{};  // when its first frame is heard
        float wall = 1.0F;                      // what the walls leave of it, on its way to what they would
    };
    [[nodiscard]] Playing Begin(const Placed& placed, GYO::Engine::Time::TimePoint now);

    GYO::Engine::Audio::Submitter submitter_;
    std::vector<Playing> playing_;
    std::vector<GYO::Engine::Audio::SoundHandle> leaving_;
    std::optional<GYO::Engine::Time::TimePoint> playedAt_;
};

struct SettlePlacedSoundsSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.SettlePlacedSounds";
};
// In every screen: what the one before it played goes. Without the mixer it does nothing.
//   Main/Update     SettlePlacedSounds
void BuildPlacedSounds(GYO::Engine::Orchestration::WorldSetup& setup);

} // namespace object_fps_pvp::client
