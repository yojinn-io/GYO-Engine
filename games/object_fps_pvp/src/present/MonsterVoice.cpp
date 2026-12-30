#include "object_fps_pvp/present/MonsterVoice.hpp"

namespace object_fps_pvp::present {

namespace {

// splitmix64's finaliser (Steele, Lea and Flood 2014). The generator's first number follows its seed closely, and ids side
// by side would begin alike.
std::uint32_t Mixed(std::uint64_t value) noexcept {
    value += 0x9E3779B97F4A7C15ULL;
    value = (value ^ (value >> 30)) * 0xBF58476D1CE4E5B9ULL;
    value = (value ^ (value >> 27)) * 0x94D049BB133111EBULL;
    return static_cast<std::uint32_t>((value ^ (value >> 31)) >> 32);
}

} // namespace

MonsterVoiceWatch::MonsterVoiceWatch(const std::uint64_t seed) noexcept : random_(Mixed(seed)) {}

double MonsterVoiceWatch::IntervalOf(const MonsterCues::Again& again) {
    constexpr double kSpan = static_cast<double>(std::minstd_rand::max() - std::minstd_rand::min());
    const double share = static_cast<double>(random_() - std::minstd_rand::min()) / kSpan;
    return again.seconds + (again.toSeconds - again.seconds) * share;
}

std::vector<const SoundSettings::Cue*> MonsterVoiceWatch::Observe(const MonsterCues& cues, const MonsterLook& look, const double now,
                                                                  const std::optional<float> farthestStep) {
    std::vector<const SoundSettings::Cue*> heard;
    if (!look.alive) return heard;
    const auto written = cues.moods.find(look.mood);
    const MonsterCues::Mood* mood = written == cues.moods.end() ? nullptr : &written->second;
    if (!mood_ || look.mood != *mood_) {
        const bool first = !mood_;
        mood_ = look.mood;
        if (mood != nullptr && mood->enter && !first) {
            const auto last = entered_.find(*mood_);
            if (last == entered_.end() || now - last->second >= mood->enter->quietSeconds) {
                entered_[*mood_] = now;
                heard.push_back(&mood->enter->cue);
            }
        }
        if (mood != nullptr && mood->again) againAt_ = now + IntervalOf(*mood->again);
    } else if (mood != nullptr && mood->again && now >= againAt_) {
        againAt_ = now + IntervalOf(*mood->again);
        heard.push_back(&mood->again->cue);
    }
    if (cues.footsteps && farthestStep) {
        // (It is told of no ground under it: falling it hardly moves over the ground, and is silent.)
        const SoundSettings::Footsteps stride{.strideDistance = cues.footsteps->strideMetres, .teleportDistance = *farthestStep};
        if (steps_.Observe(look.feet, true, false, 0, stride) == FootstepTracker::Step::Footstep) heard.push_back(&cues.footsteps->cue);
    }
    return heard;
}

} // namespace object_fps_pvp::present
