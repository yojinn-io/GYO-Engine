#include "client/PlacedSounds.hpp"

#include "client/SystemMounts.hpp"

#include "object_fps_pvp/present/PlacedSounds.hpp"

#include "engine/audio/AudioFormat.hpp"
#include "engine/base/Result.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/math/scalar/Scalar.hpp"

#include <algorithm>
#include <chrono>
#include <string>

namespace object_fps_pvp::client {

namespace AU = GYO::Engine::Audio;
namespace Base = GYO::Engine::Base;
namespace K = GYO::Kernel;
namespace Math = GYO::Engine::Math;
namespace O = GYO::Engine::Orchestration;
namespace TM = GYO::Engine::Time;

namespace {

using namespace std::chrono_literals;

// One comes, goes, and has a wall come between, over so long.
constexpr TM::Duration kFade = 300ms;
// A frame's change is spread over this: long enough for no step to be heard, short enough to follow a turned head.
constexpr TM::Duration kSmooth = 50ms;
// The mixer has a change begin only after its schedule delay, and one sent before that takes its place: sent every frame
// for now, none would ever begin. One for a time gone by begins at once, and this is the longest the delay may be.
constexpr TM::Duration kGoneBy = 1s;
// How far past where it is not heard one still plays, so that walking along there does not begin it again and again.
constexpr float kStaysMetres = 1.0F;

// How far a time is over the fade: 0 to 1.
float FadedOver(const TM::Duration passed) {
    return Math::Clamp(std::chrono::duration<float>(passed) / std::chrono::duration<float>(kFade), 0.0F, 1.0F);
}

float Toward(const float from, const float to, const float step) { return from < to ? Math::Min(to, from + step) : Math::Max(to, from - step); }

} // namespace

void PlacedSounds::Play(const std::span<const Placed> placed, const Ear& ear, const Settings& settings,
                        const std::function<bool(const Math::Vec3&)>& occluded, const TM::TimePoint now) {
    struct Heard final {
        const Placed* placed;
        const Playing* playing;      // null: it does not
        present::StereoGains gains;  // all but the walls and the fade
        float wall;
    };
    std::vector<Heard> heard;
    std::vector<present::PlacedCandidate> candidates;
    const float wallStep = (1.0F - settings.occludedGain) * (playedAt_ ? FadedOver(now - *playedAt_) : 0.0F);
    playedAt_ = now;
    for (const Placed& one : placed) {
        const auto found = std::ranges::find(playing_, one.id, &Playing::id);
        const Playing* const playing = found != playing_.end() ? &*found : nullptr;
        const float distance = Math::Distance(ear.at, one.sound->at);
        if (one.clip == nullptr || distance > one.sound->heardWithin + (playing != nullptr ? kStaysMetres : 0.0F)) continue;
        const float behind = occluded(one.sound->at) ? settings.occludedGain : 1.0F;
        const float wall = playing != nullptr ? Toward(playing->wall, behind, wallStep) : behind;
        present::StereoGains gains = present::PlacedGains(*one.sound, ear.at, ear.yaw);
        gains.left *= settings.volume;
        gains.right *= settings.volume;
        heard.push_back({&one, playing, gains, wall});
        candidates.push_back({present::LoudnessOf(gains) * wall, playing != nullptr});
    }
    std::vector<Playing> plays;
    for (const std::size_t i : present::LoudestPlaced(candidates, settings.most)) {
        const auto& [one, playing, gains, wall] = heard[i];
        Playing next = playing != nullptr ? *playing : Begin(*one, now);
        if (!next.sound) continue;  // no room: the next frame again
        next.wall = wall;
        const float share = wall * FadedOver(now - next.begins);
        (void)submitter_.SetGain(next.sound, gains.left * share, gains.right * share, now - kGoneBy, kSmooth);
        plays.push_back(next);
    }
    for (const Playing& one : playing_) {
        if (std::ranges::find(plays, one.id, &Playing::id) == plays.end()) leaving_.push_back(one.sound);
    }
    playing_ = std::move(plays);
}

PlacedSounds::Playing PlacedSounds::Begin(const Placed& placed, const TM::TimePoint now) {
    const std::uint32_t from = present::LoopFrameAt(now.time_since_epoch(), placed.clip->View().frames, AU::kSampleRate);
    return {.id = placed.id,
            .sound = submitter_.Play({.clip = *placed.clip, .at = now, .gainLeft = 0.0F, .gainRight = 0.0F, .loop = true, .clipOffset = from}),
            .begins = now + AU::MixerConfig{}.scheduleDelay};
}

void PlacedSounds::Leave() {
    for (const Playing& one : playing_) leaving_.push_back(one.sound);
    playing_.clear();
    playedAt_.reset();
}

void PlacedSounds::Settle(const TM::TimePoint now) {
    // No sound's handle: it stops nothing, and lets go of the clips of those that have ended since.
    (void)submitter_.Stop({}, now);
    // For now, not for a time gone by: the stop is where the fade ends.
    std::erase_if(leaving_, [&](const AU::SoundHandle sound) {
        return submitter_.SetGain(sound, 0.0F, 0.0F, now, kFade) && submitter_.Stop(sound, now + kFade);
    });
}

namespace {

struct PlacedSoundsHere final {
    static constexpr bool kInSummary = false;
    PlacedSounds* sounds = nullptr;
};

K::SystemResult SettlePlacedSounds(K::ResMut<PlacedSoundsHere> here) {
    if (here.Read().sounds != nullptr) here->sounds->Settle(TM::MonotonicClock::now());
    return {};
}

} // namespace

void BuildPlacedSounds(O::WorldSetup& setup) {
    K::Registrar& r = setup.Registrar();
    r.Resource<PlacedSoundsHere>({.name = "object_fps_pvp.PlacedSoundsHere"});
    r.AddSystem<&SettlePlacedSounds>(InUpdate(std::string(SettlePlacedSoundsSystem::kName)));
    setup.Prepare([sounds = setup.ProductBuffer().Find<PlacedSounds>()](K::World& world) -> Base::Result<void, O::OrchestrationError> {
        if (sounds != nullptr) sounds->Leave();
        world.SetResource(PlacedSoundsHere{sounds});
        return {};
    });
}

} // namespace object_fps_pvp::client
