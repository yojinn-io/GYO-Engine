#include "client/Ambience.hpp"

#include "client/SystemMounts.hpp"

#include "object_fps_pvp/client/ClientWorld.hpp"

#include "engine/asset/AssetLoadFailure.hpp"
#include "engine/base/Assert.hpp"
#include "engine/base/Log.hpp"
#include "engine/kernel/Kernel.hpp"

#include "gyo/GameConfig.hpp"

#include <chrono>
#include <cstdint>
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
    // No sound's handle: it stops nothing, and lets go of the clip of a sound that has ended since.
    (void)submitter_.Stop({}, now);
    if (playing_ && (!place_ || place_->clip != playing_->clip) && !LetGo(now)) return;
    if (place_ && !playing_ && !unheard_) Start(requests, view, now);
    if (playing_ && playing_->volume != place_->volume) (void)SendVolume(place_->volume, now);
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

bool Ambience::SendVolume(const float volume, const TM::TimePoint now) {
    if (!submitter_.SetGain(playing_->sound, volume, volume, now, fade_)) return false;
    playing_->volume = volume;
    return true;
}

bool Ambience::LetGo(const TM::TimePoint now) {
    if (!SendVolume(0.0F, now) || !submitter_.Stop(playing_->sound, now + fade_)) return false;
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

// When the ambience goes to a screen's place.
enum class Goes : std::uint8_t {
    Now,
    OnceJoined,
    Never, // what plays goes on
};

Goes WhenItGoes(const ScreenChange& change, const sim::ArenaContent* const arena, const bool hasPlace) {
    if (change.screen == Screen::ResumeMatch) {
        // The game may be joined again. From the start of the program nothing plays yet: it is a page as the title screen's.
        const bool isFromStart = change.resume && change.resume->atStart;
        return isFromStart && !hasPlace ? Goes::Now : Goes::Never;
    }
    if (change.screen == Screen::MultiGame) {
        // Its arena is the Match's to say, unless the change does; until then it is the Client's own, which may be another.
        GYO_ASSERT(arena != nullptr);
        return arena->id == change.arena ? Goes::Now : Goes::OnceJoined;
    }
    return Goes::Now;
}

} // namespace

void BuildAmbience(O::WorldSetup& setup, const ScreenChange& change, const present::SoundSettings& sound, const sim::ArenaContent* const arena) {
    auto* const ambience = setup.ProductBuffer().Find<Ambience>();
    if (ambience == nullptr || !sound.ambience || change.screen == Screen::Splash) return;
    const present::SoundSettings::Ambience& settings = *sound.ambience;
    std::optional<data::Ambience> place = arena != nullptr ? arena->ambience : settings.menu;
    if (place) place->volume *= settings.volume;
    const Goes goes = WhenItGoes(change, arena, ambience->HasPlace());

    K::Registrar& r = setup.Registrar();
    r.Resource<AmbienceHere>({.name = "object_fps_pvp.AmbienceHere"});
    std::vector<K::OrderTarget> after;
    if (goes == Goes::OnceJoined) {
        r.AddSystem<&GoToMatchArena>(InUpdate(std::string(GoToMatchArenaSystem::kName)));
        after.push_back(GoToMatchArenaSystem{});
    }
    r.AddSystem<&PlayAmbience>(InUpdate("object_fps_pvp.PlayAmbience", std::move(after)));
    setup.Prepare([here = AmbienceHere{ambience, settings.fadeSeconds, std::move(place)}, goesNow = goes == Goes::Now](K::World& world)
                      -> Base::Result<void, O::OrchestrationError> {
        if (goesNow) here.ambience->GoTo(here.joined, here.fadeSeconds);
        world.SetResource(here);
        return {};
    });
}

} // namespace object_fps_pvp::client
