#include "client/Ambience.hpp"

#include "client/SystemMounts.hpp"

#include "object_fps_pvp/client/ClientWorld.hpp"

#include "engine/asset/AssetLoadFailure.hpp"
#include "engine/base/Log.hpp"
#include "engine/kernel/Kernel.hpp"

#include <algorithm>
#include <chrono>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace object_fps_pvp::client {

namespace A = GYO::Engine::Asset;
namespace AU = GYO::Engine::Audio;
namespace Base = GYO::Engine::Base;
namespace K = GYO::Kernel;
namespace TM = GYO::Engine::Time;
namespace WA = GYO::Engine::WorldAsset;

namespace {

TM::Duration DurationOf(const double seconds) { return std::chrono::duration_cast<TM::Duration>(std::chrono::duration<double>(seconds)); }

} // namespace

void Ambience::GoTo(const std::optional<data::Ambience>& place, const double seconds) {
    if (place && place_ && place->clip == place_->clip) return ChangeVolume(place->volume, seconds);
    place_ = place;
    fade_ = DurationOf(seconds);
    loading_ = {};
    unheard_ = false;
}

void Ambience::ChangeVolume(const float volume, const double seconds) {
    if (!place_) return;
    place_->volume = volume;
    fade_ = DurationOf(seconds);
}

void Ambience::Update(const WA::AssetRequests& requests, const WA::AssetView& view, const TM::TimePoint now) {
    if (playing_ && (!place_ || place_->clip != playing_->clip) && !LetGo(now)) return;
    if (place_ && !playing_ && !unheard_) Start(requests, view, now);
    if (playing_ && playing_->volume != place_->volume && SendVolume(place_->volume, now)) playing_->volume = place_->volume;
    if (ended_ && now >= *ended_) {
        // No sound's handle: it stops nothing, and lets go of the clips that ended.
        (void)submitter_.Stop({}, now);
        ended_.reset();
    }
}

void Ambience::Start(const WA::AssetRequests& requests, const WA::AssetView& view, const TM::TimePoint now) {
    if (view.State(loading_) == A::AssetState::NotRequested) loading_ = requests.Load<AU::Clip>(A::AssetId(place_->clip));
    if (const A::AssetLoadFailure* failure = view.Failure(loading_)) {
        Base::Log(Base::LogLevel::Warning, GYO_GAME_ID, "the ambience " + place_->clip + " did not load (" + Base::Describe(*failure) + "): it is silent here");
        unheard_ = true;
        loading_ = {};
        return;
    }
    const AU::Clip* clip = view.Get(loading_);
    if (clip == nullptr) return;
    const AU::SoundHandle sound = submitter_.Play({.clip = *clip, .at = now, .gainLeft = 0.0F, .gainRight = 0.0F, .loop = true});
    if (!sound) return;
    playing_ = Playing{place_->clip, sound, 0.0F};
    loading_ = {};
}

bool Ambience::SendVolume(const float volume, const TM::TimePoint now) { return submitter_.SetGain(playing_->sound, volume, volume, now, fade_); }

bool Ambience::LetGo(const TM::TimePoint now) {
    if (!SendVolume(0.0F, now) || !submitter_.Stop(playing_->sound, now + fade_)) return false;
    // The mixer's schedule delay and a block of its output come on top: a second is well past both.
    const TM::TimePoint end = now + fade_ + std::chrono::seconds(1);
    ended_ = std::max(ended_.value_or(end), end);
    playing_.reset();
    return true;
}

namespace {

// This screen's: the Product's ambience, and the place of a game whose arena is known only once it has joined.
struct AmbienceHere final {
    static constexpr bool kInSummary = false;
    Ambience* ambience = nullptr;
    double fadeSeconds = 0.0;
    std::optional<data::Ambience> joined;
    bool isThere = false;
};

struct GoToMatchArenaSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.GoToMatchArena";
};

// Once: what changes the volume in the game after that is not undone.
K::SystemResult GoToMatchArena(K::Res<ClientView> sim, K::ResMut<AmbienceHere> here) {
    if (here.Read().isThere || !sim->generation) return {};
    here->ambience->GoTo(here->joined, here->fadeSeconds);
    here->isThere = true;
    return {};
}

K::SystemResult PlayAmbience(K::Res<WA::AssetRequests> requests, K::Res<WA::AssetView> view, K::ResMut<AmbienceHere> here) {
    here->ambience->Update(*requests, *view, TM::MonotonicClock::now());
    return {};
}

} // namespace

void BuildAmbience(O::WorldSetup& setup, const ScreenChange& change, const present::SoundSettings& sound, const sim::ArenaContent* const arena) {
    auto* const ambience = setup.ProductBuffer().Find<Ambience>();
    if (ambience == nullptr || !sound.ambience || change.screen == Screen::Splash) return;
    const present::SoundSettings::Ambience& settings = *sound.ambience;
    std::optional<data::Ambience> place = arena != nullptr ? arena->ambience : settings.menu;
    if (place) place->volume *= settings.volume;
    // Which arena a multiplayer game plays is the Match's to say, unless the change does: until then what plays goes on (the
    // Match may be one the player was in). So it does while a game is joined again, but from the start, where nothing plays.
    const bool isToJoin = change.screen == Screen::MultiGame && arena->id != change.arena;
    const bool isResumed = change.screen == Screen::ResumeMatch && !(change.resume && change.resume->atStart && !ambience->HasPlace());

    K::Registrar& r = setup.Registrar();
    r.Resource<AmbienceHere>({.name = "object_fps_pvp.AmbienceHere"});
    std::vector<K::OrderTarget> after;
    if (isToJoin) {
        r.AddSystem<&GoToMatchArena>(InUpdate(std::string(GoToMatchArenaSystem::kName)));
        after.push_back(GoToMatchArenaSystem{});
    }
    r.AddSystem<&PlayAmbience>(InUpdate("object_fps_pvp.PlayAmbience", std::move(after)));
    setup.Prepare([here = AmbienceHere{ambience, settings.fadeSeconds, std::move(place)}, goes = !isToJoin && !isResumed](K::World& world)
                      -> Base::Result<void, O::OrchestrationError> {
        if (goes) here.ambience->GoTo(here.joined, here.fadeSeconds);
        world.SetResource(here);
        return {};
    });
}

} // namespace object_fps_pvp::client
