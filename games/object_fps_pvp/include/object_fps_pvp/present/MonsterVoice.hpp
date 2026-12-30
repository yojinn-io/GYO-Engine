#pragma once

#include "object_fps_pvp/present/SoundCues.hpp"

#include "engine/math/linear/Vec3.hpp"

#include <cstdint>
#include <map>
#include <optional>
#include <random>
#include <string>
#include <string_view>
#include <vector>

namespace object_fps_pvp::present {

// When a monster is heard of itself (pvp-monster-notice declaration 3.5): what tells the one near it that it is calm, wary,
// after somebody or looking for them, and where it walks. (Its attacks' and its fall's moments: client/MonsterSounds.hpp.)
// Presentation only, as SoundCues.hpp.

// A monster as it is shown now.
struct MonsterLook final {
    std::string_view mood;  // empty: in none
    bool alive = true;
    GYO::Engine::Math::Vec3 feet{};
};

// Follows one monster from look to look. Coming to a mood sounds its enter once, unless it did within its quiet seconds;
// its again sounds first after one interval in it. The first look is only what it is in: it sounds no enter. The dead make
// no sound.
class MonsterVoiceWatch final {
public:
    // seed: of the intervals' lengths, any that differs from its neighbours' (the monster's id does), so that monsters
    // side by side do not breathe as one.
    explicit MonsterVoiceWatch(std::uint64_t seed) noexcept;

    // The cues to play now, of cues. now: seconds that only grow. farthestStep: over the ground, beyond it a change of
    // place is no walk (SoundSettings::Footsteps::teleportDistance; nullopt: no steps are heard).
    [[nodiscard]] std::vector<const SoundSettings::Cue*> Observe(const MonsterCues& cues, const MonsterLook& look, double now,
                                                                 std::optional<float> farthestStep);

private:
    [[nodiscard]] double IntervalOf(const MonsterCues::Again& again);

    std::minstd_rand random_;
    // nullopt: not looked at yet.
    std::optional<std::string> mood_;
    // When its mood's again sounds next.
    double againAt_ = 0.0;
    // When each mood's enter last sounded.
    std::map<std::string, double, std::less<>> entered_;
    FootstepTracker steps_;
};

} // namespace object_fps_pvp::present
