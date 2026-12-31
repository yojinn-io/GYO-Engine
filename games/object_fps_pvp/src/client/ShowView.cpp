#include "client/ShowView.hpp"

#include "client/FrameEntities.hpp"
#include "client/GameReadiness.hpp"
#include "client/Pages.hpp"
#include "client/SkyView.hpp"
#include "client/SystemMounts.hpp"
#include "client/TimeUpPage.hpp"
#include "object_fps_pvp/client/Departure.hpp"
#include "gyo/GameConfig.hpp"

#include "engine/asset/AssetId.hpp"
#include "engine/base/Log.hpp"
#include "engine/base/Result.hpp"
#include "engine/time/MonotonicClock.hpp"
#include "engine/timeline/Sample.hpp"
#include "engine/world_asset/AssetView.hpp"
#include "engine/world_time/TimeTypes.hpp"
#include "engine/world_timeline/WorldTimelineModule.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <utility>

namespace object_fps_pvp::client {

namespace A = GYO::Engine::Asset;
namespace AU = GYO::Engine::Audio;
namespace Base = GYO::Engine::Base;
namespace K = GYO::Kernel;
namespace Math = GYO::Engine::Math;
namespace O = GYO::Engine::Orchestration;
namespace TL = GYO::Engine::Timeline;
namespace TM = GYO::Engine::Time;
namespace WA = GYO::Engine::WorldAsset;
namespace WT = GYO::Engine::WorldTime;
namespace WTL = GYO::Engine::WorldTimeline;

namespace {

// Before the limit the show goes by itself; further than this from the limit it is moved: no nearer than its sounds would
// stay as they are, so that they are where it is.
constexpr double kFarOff = kSoundStaysWithin;
// The sky's after_limit and the show say the same length twice.
constexpr double kSameLength = 0.001;

struct SkyShow final {
    static constexpr bool kInSummary = false;
    enum class Stage : std::uint8_t {
        Unread,
        Waiting,
        Playing,
        Off,  // none, or one that cannot be played, or put away
    };
    Stage stage = Stage::Unread;
    // Seconds into it that the limit is.
    double mark = 0.0;
    // The limit was reached, and it was set right then.
    bool setRight = false;
    bool holds = false;
    TimelineSounds* sounds = nullptr;
    std::shared_ptr<const PresentationContent> presentation;
};

// Where the show's marker is, of a show that can be played under this sky; else nullopt with why it cannot.
std::optional<double> MarkOf(const TL::TimelineData& show, const std::optional<present::SkyAfterLimit>& after, std::string& why) {
    const auto refuse = [&why](std::string says) {
        why = std::move(says);
        return std::nullopt;
    };
    if (!after) return refuse("the sky has no after_limit");
    if (show.wrap != TL::Wrap::Clamp) return refuse("it begins again at its end (wrap)");
    std::vector<float> marks;
    for (const TL::Marker& marker : show.markers) {
        if (marker.name == kTimeUpMarker) marks.push_back(marker.time);
    }
    if (marks.size() > 1) return refuse("it has more than one marker " + std::string(kTimeUpMarker));
    const double mark = marks.empty() ? 0.0 : static_cast<double>(marks.front());
    const double afterMark = static_cast<double>(show.duration) - mark;
    if (!(afterMark > 0.0)) return refuse("nothing of it comes after its marker " + std::string(kTimeUpMarker));
    if (std::abs(afterMark - static_cast<double>(after->seconds)) > kSameLength) {
        return refuse("it goes on for " + std::to_string(afterMark) + " s after the time limit, the sky's after_limit for " +
                      std::to_string(after->seconds));
    }
    return mark;
}

// Seconds until the time limit (none: no limit, or it is reached).
std::optional<double> SecondsLeft(const ClientView& sim) {
    if (!sim.limitTick || sim.tick >= *sim.limitTick || sim.stepNanoseconds == 0) return std::nullopt;
    return static_cast<double>(*sim.limitTick - sim.tick) * static_cast<double>(sim.stepNanoseconds) / 1e9;
}

void Clear(ShowValues& values) {
    ShowValues none;
    none.numbers = std::move(values.numbers);
    for (ShowValues::Number& number : none.numbers) number.values.clear();
    values = std::move(none);
}

void ReadShow(SkyShow& show, const ClientSky& sky, const WA::AssetView& view) {
    if (sky.timeUpShow.Id().Empty()) {
        show.stage = SkyShow::Stage::Off;
        return;
    }
    std::string why;
    if (const TL::Timeline* timeline = view.Get(sky.timeUpShow)) {
        if (const std::optional<double> mark = MarkOf(timeline->Data(), sky.afterLimit, why)) {
            show.mark = *mark;
            show.stage = SkyShow::Stage::Waiting;
            return;
        }
    } else if (const A::AssetLoadFailure* failure = view.Failure(sky.timeUpShow)) {
        why = "it did not load (" + Base::Describe(*failure) + ")";
    } else {
        return;
    }
    show.stage = SkyShow::Stage::Off;
    Base::Log(Base::LogLevel::Warning, GYO_GAME_ID, "the show " + std::string(sky.timeUpShow.Id().Text()) + " is not played: " + why);
}

using ShowCommands = K::CommandsFor<K::Inserts<WTL::TimelinePlayer>, K::Removes<WTL::TimelinePlayer, WTL::TimelineStatus>>;

K::SystemResult FollowShow(K::Res<ClientSky> sky, K::Res<ClientView> sim, K::Res<TimeUp> timeUp, K::Res<GamePageState> page,
                           K::Res<GameReadiness> readiness, K::Res<DeparturePhase> departure, K::Res<WA::AssetView> view, K::Res<WT::RealTime> real,
                           K::ResMut<SkyShow> state, K::Query<K::Write<WTL::TimelinePlayer>> players, K::Query<K::Write<ShowValues>> values,
                           ShowCommands commands) {
    using Stage = SkyShow::Stage;
    if (state.Read().stage == Stage::Off) return {};
    if (state.Read().stage == Stage::Unread) ReadShow(state.Get(), *sky, *view);
    const bool playing = state.Read().stage == Stage::Playing;
    if (!playing && state.Read().stage != Stage::Waiting) return {};
    const auto putAway = [&](const Stage next) {
        if (playing) {
            if (state.Read().sounds != nullptr) state.Read().sounds->LetGo(TM::MonotonicClock::now());
            commands.Remove<WTL::TimelinePlayer>(kShow);
            commands.Remove<WTL::TimelineStatus>(kShow);
            if (auto given = values.GetMut<ShowValues>(kShow)) Clear(given.Get());
        }
        state->stage = next;
    };
    if (departure->setOff) {
        putAway(Stage::Off);
        return {};
    }

    // Where in the show it is now, by the limit (none: it cannot be told: no limit, or one reached that nobody here saw).
    const bool reached = timeUp->since.has_value();
    std::optional<double> due;
    if (reached) {
        due = state.Read().mark + static_cast<double>(timeUp->gone) * static_cast<double>(sky->afterLimit->seconds);
    } else if (const std::optional<double> left = SecondsLeft(*sim)) {
        due = state.Read().mark - *left;
    }
    // The playhead goes on by this frame's time after this System: it is put as far before.
    const double step = static_cast<double>(real->delta) / 1e9;
    const auto before = [&](const double at) { return static_cast<float>(std::max(0.0, at - step)); };

    if (!playing) {
        const bool seen = readiness->ready && page->Current() != GamePage::Loading;
        if (!seen || !due || *due < 0.0 || timeUp->gone >= 1.0F) return {};
        WTL::TimelinePlayer player;
        player.timeline = sky->timeUpShow;
        player.playhead.time = before(*due);
        player.clock = WTL::TimelineClock::Real;
        // (At its end it lets go of its values, and nobody else writes them: they stay as they were then.)
        commands.Insert(kShow, std::move(player));
        state->stage = Stage::Playing;
        state->setRight = reached;
        return {};
    }

    auto player = players.GetMut<WTL::TimelinePlayer>(kShow);
    if (!player) return {};
    // Not the page of the time being up, which holds the game too: the show goes on under it.
    const bool held = state.Read().holds && HoldsSoloGame(page->Current()) && !OnlyLooks(page->Current());
    if (player.Read().playhead.paused != held) player->playhead.paused = held;
    // Its end is over, and the game shows again where nothing came after it: dark as it ended, but level.
    if (timeUp->gone >= 1.0F) {
        if (auto given = values.GetMut<ShowValues>(kShow)) given->shake = {};
        return {};
    }
    if (held || !due || state.Read().setRight) return {};
    if (reached) {
        player->Seek(before(*due), TL::Crossing::Silent);
        state->setRight = true;
        return {};
    }
    // The limit was moved away, to before the show's start.
    if (*due < -kFarOff) {
        putAway(Stage::Waiting);
        return {};
    }
    // With this frame's time: a frame that hung is made up for by the playhead itself.
    if (std::abs(static_cast<double>(player.Read().playhead.time) + step - *due) > kFarOff) player->Seek(before(*due), TL::Crossing::Silent);
    return {};
}

// ---- Its tracks. Each kind: its name, the type of its keys, and where in ShowValues a key's value goes (false: there is no
// such place). Before a track's first key: none.

template <class Keys> bool Counts(const Keys& keys, const float time) { return time >= keys.times.front(); }

// A plain number of ShowValues.
template <std::optional<float> ShowValues::* Place> bool PutFloat(ShowValues& values, const TL::CurveKeys<float>& keys, const float time) {
    values.*Place = Counts(keys, time) ? std::optional(TL::Sample(keys, time)) : std::nullopt;
    return true;
}

bool PutNumber(ShowValues& values, const std::string& name, std::vector<double> given, const std::size_t count) {
    const auto found = std::ranges::find(values.numbers, name, &ShowValues::Number::name);
    if (found == values.numbers.end() || found->count != count) return false;
    found->values = std::move(given);
    return true;
}

struct ShowWeight final {
    static constexpr std::string_view kName = "show.weight";
    using Keys = TL::CurveKeys<float>;
    static bool Put(ShowValues& values, const std::string&, const Keys& keys, const float time) { return PutFloat<&ShowValues::weight>(values, keys, time); }
};
struct LightScale final {
    static constexpr std::string_view kName = "light.scale";
    using Keys = TL::CurveKeys<float>;
    static bool Put(ShowValues& values, const std::string&, const Keys& keys, const float time) { return PutFloat<&ShowValues::light>(values, keys, time); }
};
struct FogDensity final {
    static constexpr std::string_view kName = "fog.density";
    using Keys = TL::CurveKeys<float>;
    static bool Put(ShowValues& values, const std::string&, const Keys& keys, const float time) {
        values.fog.density = Counts(keys, time) ? std::optional(TL::Sample(keys, time)) : std::nullopt;
        return true;
    }
};
struct FogColor final {
    static constexpr std::string_view kName = "fog.color";
    using Keys = TL::CurveKeys<TL::Color>;
    static bool Put(ShowValues& values, const std::string&, const Keys& keys, const float time) {
        values.fog.color.reset();
        if (!Counts(keys, time)) return true;
        const TL::Color color = TL::Sample(keys, time);
        values.fog.color = std::array<float, 3>{color.x, color.y, color.z};
        return true;
    }
};
struct CameraShake final {
    static constexpr std::string_view kName = "camera.shake";
    using Keys = TL::CurveKeys<float>;
    // It swings from the first key on, and stands still from the last, as it was then.
    static bool Put(ShowValues& values, const std::string&, const Keys& keys, const float time) {
        const float until = std::min(time, keys.times.back());
        values.shake = Counts(keys, time) ? present::SwingOf(TL::Sample(keys, until), until - keys.times.front()) : present::CameraTilt{};
        return true;
    }
};
struct SkyNumber final {
    static constexpr std::string_view kName = "sky.number";
    using Keys = TL::CurveKeys<float>;
    static bool Put(ShowValues& values, const std::string& name, const Keys& keys, const float time) {
        std::vector<double> given;
        if (Counts(keys, time)) given = {static_cast<double>(TL::Sample(keys, time))};
        return PutNumber(values, name, std::move(given), 1);
    }
};
struct SkyColor final {
    static constexpr std::string_view kName = "sky.color";
    using Keys = TL::CurveKeys<TL::Color>;
    static bool Put(ShowValues& values, const std::string& name, const Keys& keys, const float time) {
        std::vector<double> given;
        if (Counts(keys, time)) {
            const TL::Color color = TL::Sample(keys, time);
            given = {static_cast<double>(color.x), static_cast<double>(color.y), static_cast<double>(color.z)};
        }
        return PutNumber(values, name, std::move(given), 3);
    }
};

// The timeline Module's own kinds (RegisterTimelineKind) write before a track's first key, too, and are not told the binding.
template <class Kind>
K::SystemResult WriteShow(K::Query<K::Read<WTL::TimelinePlayer>, K::Write<WTL::TimelineStatus>> players,
                          K::Query<K::Read<WTL::TimelineBindings>> bindings, K::Query<K::Write<ShowValues>> shows, K::Res<WA::AssetView> view) {
    using Keys = typename Kind::Keys;
    WTL::WriteTracks<Keys>(players, bindings, *view, Kind::kName,
                           [&](const WTL::TimelinePlayer& player, const TL::Track& track, const Keys& keys,
                               const K::EntityId bound) -> std::optional<WTL::TimelineIssueCode> {
                               auto values = shows.template GetMut<ShowValues>(bound);
                               if (values && Kind::Put(values.Get(), track.binding, keys, player.playhead.time)) return std::nullopt;
                               return WTL::TimelineIssueCode::NoTarget;
                           });
    return {};
}

template <class... Kinds> void AddWriters(O::WorldSetup& setup) {
    (WTL::AddTrackWriter<typename Kinds::Keys, &WriteShow<Kinds>>(setup, Kinds::kName), ...);
}

K::SystemResult SoundShow(K::MessageReader<WTL::TimelineSegment> entered, K::Query<K::Read<WTL::TimelinePlayer>> players, K::Res<ClientSky> sky,
                          K::Res<WA::AssetView> view, K::Res<SkyShow> show, K::Res<WT::RealTime> real) {
    const std::vector<const WTL::TimelineSegment*> moves = entered.Read();
    const WTL::TimelinePlayer* player = players.Get<WTL::TimelinePlayer>(kShow);
    if (player == nullptr || show->sounds == nullptr) return {};
    const SoundMoment at{.player = kShow, .name = sky->timeUpShow.Id().Text(), .timeline = WTL::TimelineOf(*player, *view),
                         .time = player->playhead.time, .real = static_cast<double>(real->elapsed) / 1e9, .now = TM::MonotonicClock::now()};
    show->sounds->Follow(moves, at, show->presentation->sound,
                         [&view](const std::string& asset) { return view->Get(A::AssetRef<AU::Clip>(A::AssetId(asset))); });
    return {};
}

} // namespace

float ShowValues::LightOver(const float own) const noexcept { return light ? std::lerp(own, *light, Weight()) : own; }

std::optional<present::SkyFog> ShowValues::FogOver(const std::optional<present::SkyFog>& own) const noexcept {
    if (!fog.color && !fog.density) return own;
    present::SkyFog mixed = own.value_or(present::SkyFog{});
    if (fog.color) {
        const Math::Vec3 color{(*fog.color)[0], (*fog.color)[1], (*fog.color)[2]};
        // Where the sky has no fog there is no colour to come from.
        mixed.color = own ? mixed.color + (color - mixed.color) * Weight() : color;
    }
    if (fog.density) mixed.density = std::lerp(mixed.density, *fog.density, Weight());
    if (mixed.density <= 0.0F) return std::nullopt;
    return mixed;
}

void ShowValues::NumbersOver(std::vector<present::SkyNumbers>& own) const {
    for (present::SkyNumbers& number : own) {
        const auto given = std::ranges::find(numbers, number.name, &Number::name);
        if (given == numbers.end() || given->values.size() != number.values.size()) continue;
        for (std::size_t i = 0; i < number.values.size(); ++i) {
            number.values[i] = std::lerp(number.values[i], given->values[i], static_cast<double>(Weight()));
        }
    }
}

present::CameraTilt ShowValues::Shake() const noexcept { return {shake.pitch * Weight(), shake.roll * Weight()}; }

void RegisterShowTypes(O::WorldSetup& setup) {
    setup.Registrar().Resource<SkyShow>({.name = "object_fps_pvp.SkyShow"});
    setup.Registrar().Component<ShowValues>({.name = "object_fps_pvp.ShowValues"});
}

void BuildShowView(O::WorldSetup& setup) {
    setup.Registrar().AddSystem<&FollowShow>(InUpdate(std::string(FollowShowSystem::kName)));
    AddWriters<ShowWeight, LightScale, FogDensity, FogColor, CameraShake, SkyNumber, SkyColor>(setup);
    WTL::RegisterTrackReader<TL::Segments>(setup, kTimelineSoundTrack);
    // After the timelines advance (their segments' messages).
    setup.Registrar().AddSystem<&SoundShow>(InFrame("object_fps_pvp.SoundShow", O::DefaultSchedules::postUpdate, {WTL::TimelineSet{}}));
}

void PrepareShow(K::World& world, std::shared_ptr<const PresentationContent> presentation, TimelineSounds* const sounds, const bool holds) {
    ShowValues values;
    WTL::TimelineBindings bindings;
    for (const char* const name : {"sky", "eye", "show"}) bindings.Set(name, kShow);
    if (const auto& course = world.Resource<ClientSky>()->course; !course.empty()) {
        for (const present::SkyNumbers& number : course.front().numbers) {
            values.numbers.push_back({number.name, number.values.size(), {}});
            bindings.Set(number.name, kShow);
        }
    }
    world.Insert(kShow, std::move(values));
    world.Insert(kShow, std::move(bindings));
    SkyShow show;
    show.holds = holds;
    show.sounds = sounds;
    show.presentation = std::move(presentation);
    world.SetResource(std::move(show));
}

void LetGoOfShow(O::WorldSetup& setup) {
    ShowSounds* const shows = setup.ProductBuffer().Find<ShowSounds>();
    if (shows == nullptr) return;
    setup.Prepare([shows](K::World&) -> Base::Result<void, O::OrchestrationError> {
        shows->sounds.LetGo(TM::MonotonicClock::now());
        return {};
    });
}

} // namespace object_fps_pvp::client
