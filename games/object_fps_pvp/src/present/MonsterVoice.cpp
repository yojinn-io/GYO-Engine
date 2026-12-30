#include "object_fps_pvp/present/MonsterVoice.hpp"

namespace object_fps_pvp::present {

MonsterVoiceWatch::MonsterVoiceWatch(const std::uint64_t seed) noexcept : random_(static_cast<std::minstd_rand::result_type>(seed)) {
    // Its first number follows the seed closely: neighbours would begin alike.
    random_.discard(1);
}

double MonsterVoiceWatch::IntervalOf(const sim::Mood::Again& again) {
    constexpr double kSpan = static_cast<double>(std::minstd_rand::max() - std::minstd_rand::min());
    const double share = static_cast<double>(random_() - std::minstd_rand::min()) / kSpan;
    return again.seconds + (again.toSeconds - again.seconds) * share;
}

std::vector<const sim::VoiceSound*> MonsterVoiceWatch::Observe(const sim::Voice& voice, const MonsterLook& look, const double now,
                                                               const std::optional<float> farthestStep) {
    std::vector<const sim::VoiceSound*> sounds;
    if (!look.alive) return sounds;
    const sim::Mood* mood = sim::MoodOf(voice, look.mood);
    if (look.mood != mood_) {
        mood_ = look.mood;
        if (mood != nullptr) {
            if (mood->enter && spoken_) {
                const auto last = entered_.find(mood_);
                if (last == entered_.end() || now - last->second >= mood->enter->quietSeconds) {
                    entered_[mood_] = now;
                    sounds.push_back(&mood->enter->sound);
                }
            }
            if (mood->again) againAt_ = now + IntervalOf(*mood->again);
            spoken_ = true;
        }
    } else if (mood != nullptr && mood->again && now >= againAt_) {
        againAt_ = now + IntervalOf(*mood->again);
        sounds.push_back(&mood->again->sound);
    }
    if (voice.steps && farthestStep) {
        // (It is told of no ground under it: falling it hardly moves over the ground, and is silent.)
        const SoundSettings::Footsteps stride{.strideDistance = voice.steps->strideMetres, .teleportDistance = *farthestStep};
        if (steps_.Observe(look.feet, true, false, 0, stride) == FootstepTracker::Step::Footstep) sounds.push_back(&voice.steps->sound);
    }
    return sounds;
}

} // namespace object_fps_pvp::present
