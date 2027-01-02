#include "client/Ambience.hpp"

#include "client/OwnEar.hpp"
#include "client/SystemMounts.hpp"

#include "object_fps_pvp/client/ClientWorld.hpp"
#include "object_fps_pvp/present/PlacedSounds.hpp"

#include "engine/asset/AssetLoadFailure.hpp"
#include "engine/audio/AudioFormat.hpp"
#include "engine/base/Assert.hpp"
#include "engine/base/Log.hpp"
#include "engine/kernel/Kernel.hpp"

#include "gyo/GameConfig.hpp"

#include <algorithm>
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

constexpr TM::Duration kLeastLeg = std::chrono::milliseconds(50);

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

void Ambience::ComeTo(const std::optional<std::string>& map, const std::optional<data::Ambience>& place, const double seconds, const bool isAgain,
                      const TM::TimePoint now) {
    ScaleTo(1.0F, seconds, now);
    // (a page without a map is not the map of a program that has been in none)
    const bool isSameMap = map && map_ == map;
    if (isSameMap && isAgain) return;
    // Elsewhere a sound starts from its beginning, but for the one that plays: it may be this place's too, and goes on.
    if (!isSameMap) std::erase_if(begun_, [&](const auto& one) { return !playing_ || one.first != playing_->clip; });
    map_ = map;
    MoveTo(std::nullopt, place, seconds);
}

void Ambience::MoveTo(const std::optional<std::uint32_t> area, const std::optional<data::Ambience>& place, const double seconds) {
    area_ = area;
    GoTo(place, seconds);
}

void Ambience::ScaleTo(const float scale, const double seconds, const TM::TimePoint begins) {
    GYO_ASSERT(scale >= 0.0F && scale <= 1.0F && "a part of the volume");
    const float from = scale_.At(begins);
    if (scale_.to == scale && from == scale) return;
    scale_ = {.from = from, .to = scale, .begins = begins, .lasts = DurationOf(seconds)};
    if (playing_) playing_->isScaleSent = false;
}

void Ambience::Update(const WA::AssetRequests& requests, const WA::AssetView& view, const TM::TimePoint now) {
    // No sound's handle: it stops nothing, and lets go of the clip of a sound that has ended since.
    (void)submitter_.Stop({}, now);
    if (playing_ && (!place_ || place_->clip != playing_->clip) && !LetGo(now)) return;
    if (place_ && !playing_ && !unheard_) Start(requests, view, now);
    if (playing_) SendVolume(now);
}

void Ambience::Start(const WA::AssetRequests& requests, const WA::AssetView& view, const TM::TimePoint now) {
    if (view.State(loading_) == A::AssetState::NotRequested) loading_ = requests.Load<AU::Clip>(A::AssetId(place_->clip));
    if (const A::AssetLoadFailure* failure = view.Failure(loading_)) {
        // (once: an area's may be come back to again and again)
        if (told_.insert(place_->clip).second) {
            Base::Log(Base::LogLevel::Warning, GYO_GAME_ID, "the ambience " + place_->clip + " did not load (" + Base::Describe(*failure) + "): it is silent here");
        }
        unheard_ = true;
        loading_ = {};
        return;
    }
    const AU::Clip* clip = view.Get(loading_);
    if (clip == nullptr) return;
    const auto before = begun_.find(place_->clip);
    const std::uint32_t from = before != begun_.end() ? present::LoopFrameAt(now - before->second, clip->View().frames, AU::kSampleRate) : 0;
    const AU::SoundHandle sound = submitter_.Play({.clip = *clip, .at = now, .gainLeft = 0.0F, .gainRight = 0.0F, .loop = true, .clipOffset = from});
    if (!sound) return;
    if (before == begun_.end()) begun_.emplace(place_->clip, now);
    playing_ = Playing{.clip = place_->clip, .sound = sound};
    loading_ = {};
}

void Ambience::SendVolume(const TM::TimePoint now) {
    SoundFade volume = playing_->volume;
    const bool isMoved = volume.to != place_->volume;
    if (!isMoved && playing_->isScaleSent && !(playing_->nextLeg && now >= *playing_->nextLeg)) return;
    if (isMoved) volume = {.from = volume.At(now), .to = place_->volume, .begins = now, .lasts = fade_};
    const SoundLeg leg = NextLeg(volume, scale_, now);
    // A leg sent late has little or nothing left of its time: over none at all it would be heard as a click.
    if (!submitter_.SetGain(playing_->sound, leg.to, leg.to, now, std::max(leg.lasts, std::min(fade_, kLeastLeg)))) return;
    playing_->volume = volume;
    playing_->nextLeg = leg.next;
    playing_->isScaleSent = true;
}

bool Ambience::LetGo(const TM::TimePoint now) {
    if (!submitter_.SetGain(playing_->sound, 0.0F, 0.0F, now, fade_)) return false;
    // Not stopped yet, it may be come back to.
    playing_->volume = {.from = playing_->volume.At(now), .to = 0.0F, .begins = now, .lasts = fade_};
    playing_->nextLeg.reset();
    if (!submitter_.Stop(playing_->sound, now + fade_)) return false;
    playing_.reset();
    return true;
}

namespace {

// This screen's: the Product's ambience, and its place. isThere: it has gone there; a game whose arena is known only once it
// has joined has not until then.
struct AmbienceHere final {
    static constexpr bool kInSummary = false;
    Ambience* ambience = nullptr;
    double fadeSeconds = 0.0;
    std::optional<std::string> map;
    std::optional<data::Ambience> place;
    std::vector<world::SoundArea> areas;
    bool isAgain = false;
    bool isThere = false;
    // The areas' sounds and the map's own, kept as long as the map: going in or out is heard at once.
    std::vector<A::Handle<AU::Clip>> kept{};

    void Go() {
        ambience->ComeTo(map, place, fadeSeconds, isAgain, TM::MonotonicClock::now());
        isThere = true;
    }
};

struct GoToMatchArenaSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.GoToMatchArena";
};

// Once: what changes the volume in the game after that is not undone.
K::SystemResult GoToMatchArena(K::Res<ClientView> sim, K::ResMut<AmbienceHere> here) {
    if (here.Read().isThere || !sim->generation) return {};
    here->Go();
    return {};
}

struct MoveAmongSoundAreasSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.MoveAmongSoundAreas";
};

K::SystemResult MoveAmongSoundAreas(K::Res<WA::AssetRequests> requests, K::Res<OwnEar> ear, K::ResMut<AmbienceHere> here) {
    const AmbienceHere& mine = here.Read();
    if (!mine.isThere) return {};
    if (mine.kept.empty()) {
        const auto keep = [&](const data::Ambience& one) { here->kept.push_back(requests->Load<AU::Clip>(A::AssetId(one.clip))); };
        if (mine.place) keep(*mine.place);
        for (const world::SoundArea& area : mine.areas) keep(area.ambience);
    }
    // An ear not known yet is not one outside: joined again, the player may be in the area it left.
    if (!ear->at) return {};
    const std::optional<std::uint32_t> last = mine.ambience->Area();
    const world::SoundArea* const area = world::SoundAreaAt(mine.areas, *ear->at, last);
    const std::optional<std::uint32_t> heard = area != nullptr ? std::optional(area->id) : std::nullopt;
    if (heard != last) mine.ambience->MoveTo(heard, area != nullptr ? std::optional(area->ambience) : mine.place, mine.fadeSeconds);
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

void BuildAmbience(O::WorldSetup& setup, const ScreenChange& change, const present::SoundSettings& sound, const sim::ArenaContent* const arena,
                   std::vector<world::SoundArea> areas) {
    auto* const ambience = setup.ProductBuffer().Find<Ambience>();
    if (ambience == nullptr || !sound.ambience || change.screen == Screen::Splash) return;
    const present::SoundSettings::Ambience& settings = *sound.ambience;
    std::optional<data::Ambience> place = arena != nullptr ? arena->ambience : settings.menu;
    if (place) place->volume *= settings.volume;
    for (world::SoundArea& area : areas) area.ambience.volume *= settings.volume;
    const Goes goes = WhenItGoes(change, arena, ambience->HasPlace());

    K::Registrar& r = setup.Registrar();
    r.Resource<AmbienceHere>({.name = "object_fps_pvp.AmbienceHere"});
    std::vector<K::OrderTarget> after;
    if (goes == Goes::OnceJoined) {
        r.AddSystem<&GoToMatchArena>(InUpdate(std::string(GoToMatchArenaSystem::kName)));
        after.push_back(GoToMatchArenaSystem{});
    }
    if (!areas.empty()) {
        std::vector<K::OrderTarget> known = after;
        known.push_back(FollowOwnEarSystem{});
        r.AddSystem<&MoveAmongSoundAreas>(InUpdate(std::string(MoveAmongSoundAreasSystem::kName), std::move(known)));
        after.push_back(MoveAmongSoundAreasSystem{});
    }
    r.AddSystem<&PlayAmbience>(InUpdate("object_fps_pvp.PlayAmbience", std::move(after)));
    AmbienceHere at{.ambience = ambience, .fadeSeconds = settings.fadeSeconds, .map = arena != nullptr ? std::optional(arena->id) : std::nullopt,
                    .place = std::move(place), .areas = std::move(areas), .isAgain = change.resume.has_value()};
    setup.Prepare([at = std::move(at), goesNow = goes == Goes::Now](K::World& world) -> Base::Result<void, O::OrchestrationError> {
        AmbienceHere here = at;
        if (goesNow) here.Go();
        world.SetResource(std::move(here));
        return {};
    });
}

} // namespace object_fps_pvp::client
