#pragma once

#include "object_fps_pvp/present/SoundCues.hpp"
#include "object_fps_pvp/sim/Voice.hpp"

#include "engine/math/linear/Vec3.hpp"

#include <cstdint>
#include <map>
#include <optional>
#include <random>
#include <vector>

namespace object_fps_pvp::present {

// When a monster is heard (pvp-monster-notice declaration 3.5): what tells the one near it that it is calm, wary, after
// somebody or looking for them, and where it walks. Presentation only, as SoundCues.hpp.

// A monster as it is shown now.
struct MonsterLook final {
    std::uint8_t mood = 0;  // sim::MoodNumber
    bool alive = true;
    GYO::Engine::Math::Vec3 feet{};
};

// Follows one monster from look to look. Coming to a mood sounds its enter once, unless it did within its quiet_seconds;
// its again sounds first after one interval in it. What was before the first look was not heard here, and the first mood
// of all is what it was brought out in: neither sounds an enter. The dead make no sound.
class MonsterVoiceWatch final {
public:
    // seed: of the intervals' lengths, so that monsters side by side do not breathe as one (the monster's id does).
    explicit MonsterVoiceWatch(std::uint64_t seed) noexcept;

    // The sounds to play now, of voice. now: seconds that only grow. farthestStep: over the ground, beyond it a change of
    // place is no walk (SoundSettings::Footsteps::teleportDistance; nullopt: no steps are heard).
    [[nodiscard]] std::vector<const sim::VoiceSound*> Observe(const sim::Voice& voice, const MonsterLook& look, double now,
                                                              std::optional<float> farthestStep);

private:
    [[nodiscard]] double IntervalOf(const sim::Mood::Again& again);

    std::minstd_rand random_;
    std::uint8_t mood_ = 0;
    // Whether it has been in a mood at all.
    bool spoken_ = false;
    // When its mood's again sounds next.
    double againAt_ = 0.0;
    // When each mood's enter last sounded.
    std::map<std::uint8_t, double> entered_;
    FootstepTracker steps_;
};

} // namespace object_fps_pvp::present
