#include "engine/world_timeline/WorldTimelineModule.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "engine/camera/Camera.hpp"
#include "engine/camera/CameraModule.hpp"
#include "engine/kernel/Registry.hpp"
#include "engine/kernel/World.hpp"
#include "engine/transform/Transform.hpp"
#include "engine/transform/TransformModule.hpp"
#include "engine/world_time/TimeTypes.hpp"

namespace GYO::Engine::WorldTimeline {

namespace {

using SystemResult = Base::Result<void, Kernel::KernelError>;

const TimelineOptions& OptionsOf(const TimelineOptions* given) {
    static const TimelineOptions defaults{};
    return given != nullptr ? *given : defaults;
}

TimelineStatus StatusFromPlayer(const TimelinePlayer&) { return TimelineStatus{}; }

float Seconds(const WorldTime::Nanoseconds nanoseconds) { return static_cast<float>(nanoseconds) * 1e-9F; }

using Playing = TimelineStatus::Playing;

// Calls fn(track, segment index, the segment) for every segment, segment tracks in order.
template <class F>
void ForEachSegment(const Timeline::Timeline& timeline, F&& fn) {
    const auto& tracks = timeline.Data().tracks;
    for (std::size_t t = 0; t < tracks.size(); ++t) {
        const auto* segments = std::get_if<Timeline::Segments>(&tracks[t].body);
        if (segments == nullptr) continue;
        for (std::size_t s = 0; s < segments->size(); ++s) {
            fn(Playing{static_cast<std::uint32_t>(t), static_cast<std::uint32_t>(s)}, (*segments)[s]);
        }
    }
}

bool IsPlaying(const TimelineStatus& status, const Playing& segment) {
    for (const Playing& p : status.playing) {
        if (p == segment) return true;
    }
    return false;
}

struct Writers final {
    Kernel::MessageWriter<TimelineMarker>& markers;
    Kernel::MessageWriter<TimelineFinished>& finished;
    Kernel::MessageWriter<TimelineSegment>& segments;
};

void SendMarkers(const Kernel::EntityId id, const Timeline::Timeline& timeline, const std::vector<std::uint32_t>& crossed,
                 const std::size_t count, Writers& out) {
    for (std::size_t i = 0; i < count; ++i) {
        const Timeline::Marker& marker = timeline.Data().markers[crossed[i]];
        out.markers.Send(TimelineMarker{id, crossed[i], marker.name, marker.payload});
    }
}

// Every segment playing leaves (by its indices: no timeline is read).
void LeaveAll(const Kernel::EntityId id, TimelineStatus& status, const TimelineSegmentCause cause, Writers& out) {
    for (const Playing& p : status.playing) {
        out.segments.Send(TimelineSegment{id, p.track, p.segment, false, cause, 0.0F});
    }
    status.playing.clear();
}

// Brings the segments playing to the time: every one that stops playing leaves
// first, then every one that starts enters, each in segment order. running
// false: none plays.
void UpdateSegments(const Kernel::EntityId id, const Timeline::Timeline& timeline, const float time, const bool running,
                    const TimelineSegmentCause leaveCause, const TimelineSegmentCause enterCause,
                    TimelineStatus& status, Writers& out) {
    ForEachSegment(timeline, [&](const Playing& p, const Timeline::Segment& segment) {
        if (IsPlaying(status, p) && !(running && Timeline::Plays(segment, time))) {
            out.segments.Send(TimelineSegment{id, p.track, p.segment, false, leaveCause, 0.0F});
            std::erase(status.playing, p);
        }
    });
    ForEachSegment(timeline, [&](const Playing& p, const Timeline::Segment& segment) {
        if (!IsPlaying(status, p) && running && Timeline::Plays(segment, time)) {
            out.segments.Send(TimelineSegment{id, p.track, p.segment, true, enterCause, Timeline::ClipTime(segment, time)});
            status.playing.push_back(p);
        }
    });
}

// What the kinds' Systems cannot write, as issues: a curve whose kind is not
// registered, whose value type is not its kind's, or whose binding is missing.
// A kind's System skips those tracks and reports only NoTarget.
void CheckCurves(const Timeline::Timeline& timeline, const TimelineKinds& kinds, const TimelineBindings* bindings,
                 TimelineStatus& status) {
    const auto& tracks = timeline.Data().tracks;
    for (std::size_t i = 0; i < tracks.size(); ++i) {
        const auto* curve = std::get_if<Timeline::CurveValues>(&tracks[i].body);
        if (curve == nullptr) continue;
        const auto issue = [&](const TimelineIssueCode code) {
            status.issues.push_back(TimelineIssue{static_cast<std::uint32_t>(i), code});
        };
        const Timeline::ValueType* type = kinds.Find(tracks[i].kind);
        if (type == nullptr) {
            issue(TimelineIssueCode::UnknownKind);
        } else if (*type != Timeline::ValueTypeOf(*curve)) {
            issue(TimelineIssueCode::WrongType);
        } else if (bindings == nullptr || !bindings->Find(tracks[i].binding)) {
            issue(TimelineIssueCode::NoBinding);
        }
    }
}

template <class... F>
struct Overloaded : F... {
    using F::operator()...;
};
template <class... F>
Overloaded(F...) -> Overloaded<F...>;

// The markers a move crossed and, if it reached its end, finished.
void Report(const Kernel::EntityId id, const Timeline::Timeline& timeline, const std::vector<std::uint32_t>& crossed,
            const Timeline::Step& step, Writers& out) {
    SendMarkers(id, timeline, crossed, step.crossed, out);
    if (step.finished) out.finished.Send(TimelineFinished{id});
}

// Applies the player's requested jump, reporting what it crosses. True when there was one.
bool ApplyJump(const Kernel::EntityId id, TimelinePlayer& player, const Timeline::Timeline& timeline,
               std::vector<std::uint32_t>& crossed, Writers& out) {
    if (!player.jump) return false;
    const TimelinePlayer::Jump jump = *player.jump;
    player.jump.reset();
    std::visit(Overloaded{
                   [&](const TimelinePlayer::SkipToEnd&) {
                       Report(id, timeline, crossed, Timeline::Skip(player.playhead, timeline, crossed), out);
                   },
                   [&](const TimelinePlayer::SeekTo& seek) {
                       const std::size_t count =
                           Timeline::Seek(player.playhead, timeline, seek.time, seek.crossing, crossed);
                       SendMarkers(id, timeline, crossed, count, out);
                   },
               },
               jump);
    return true;
}

// Scratch for the crossed markers, kept between runs (a Local).
struct Scratch final {
    std::vector<std::uint32_t> crossed;
};

SystemResult AdvanceTimelines(Kernel::Query<Kernel::Write<TimelinePlayer>, Kernel::Write<TimelineStatus>> players,
                              Kernel::Query<Kernel::Read<TimelineBindings>> bindings,
                              Kernel::Res<WorldAsset::AssetView> assets, Kernel::Res<WorldTime::ActiveTime> active,
                              Kernel::Res<WorldTime::RealTime> real, Kernel::Res<WorldTime::VirtualTime> virtualTime,
                              Kernel::Res<TimelineKinds> kinds, Kernel::MessageWriter<TimelineMarker> markers,
                              Kernel::MessageWriter<TimelineFinished> finished,
                              Kernel::MessageWriter<TimelineSegment> segments, Kernel::Local<Scratch> scratch) {
    Writers out{markers, finished, segments};
    std::vector<std::uint32_t>& crossed = scratch->crossed;
    players.ForEach([&](const Kernel::EntityId id, Kernel::Mut<TimelinePlayer> playerMut, Kernel::Mut<TimelineStatus> statusMut) {
        TimelinePlayer& player = playerMut.Get();
        TimelineStatus& status = statusMut.Get();
        status.issues.clear();
        const Timeline::Timeline* timeline = TimelineOf(player, *assets);
        std::uint64_t revision = 0;
        if (const auto* handle = std::get_if<Asset::Handle<Timeline::Timeline>>(&player.timeline)) {
            revision = assets->Revision(*handle);
        }
        // What makes the segments start over this frame, by priority: another timeline or another value of it (a
        // reload), a jump, a loop's turn. Every segment playing leaves once, with that cause.
        std::optional<TimelineSegmentCause> restart;
        if (player.timeline != status.seen || revision != status.seenRevision ||
            (timeline != nullptr) != status.hadTimeline) {
            status.seen = player.timeline;
            status.seenRevision = revision;
            status.hadTimeline = timeline != nullptr;
            if (timeline != nullptr) {
                // The time stays, held within the new duration.
                player.playhead.time = Timeline::Place(*timeline, player.playhead.time);
                status.lastTime = player.playhead.time;
            }
            restart = TimelineSegmentCause::Replace;
        }
        status.ready = timeline != nullptr;
        if (timeline != nullptr) {
            crossed.resize(timeline->Data().markers.size());
            // A time the author wrote is a silent seek there (placed into the timeline, finished cleared), as
            // TimelinePlayer::Seek(time, Silent) is.
            if (player.playhead.time != status.lastTime) {
                static_cast<void>(Timeline::Seek(player.playhead, *timeline, player.playhead.time,
                                                 Timeline::Crossing::Silent, crossed));
                if (!restart) restart = TimelineSegmentCause::Jump;
            }
            if (ApplyJump(id, player, *timeline, crossed, out) && !restart) restart = TimelineSegmentCause::Jump;

            const bool clockRunning = player.clock == TimelineClock::Real || virtualTime->paused == 0;
            const float delta = Seconds(player.clock == TimelineClock::Real ? real->delta : active->delta);
            const Timeline::Step step = Timeline::Advance(player.playhead, *timeline, delta, crossed);
            Report(id, *timeline, crossed, step, out);
            if (!restart && step.wrapped) restart = TimelineSegmentCause::Loop;

            if (restart) LeaveAll(id, status, *restart, out);
            const bool running = clockRunning && !player.playhead.paused;
            const TimelineSegmentCause leave = running ? TimelineSegmentCause::Time : TimelineSegmentCause::Run;
            const TimelineSegmentCause enter =
                restart ? *restart : (status.wasRunning ? TimelineSegmentCause::Time : TimelineSegmentCause::Run);
            UpdateSegments(id, *timeline, player.playhead.time, running, leave, enter, status, out);
            status.lastTime = player.playhead.time;
            status.wasRunning = running;
            CheckCurves(*timeline, *kinds, bindings.Get<TimelineBindings>(id), status);
        } else if (restart) {
            LeaveAll(id, status, *restart, out);
        }
        if (restart) ++status.generation;
    });
    return {};
}

// ---- The built-in kinds

struct TranslationKind final {
    static constexpr std::string_view kName = "transform.translation";
    using Value = Math::Vec3;
    using Target = Transform::Transform;
    static bool Write(Transform::Transform& target, const Math::Vec3& value) {
        target.translation = value;
        return true;
    }
};

struct RotationKind final {
    static constexpr std::string_view kName = "transform.rotation";
    using Value = Math::Quaternion;
    using Target = Transform::Transform;
    static bool Write(Transform::Transform& target, const Math::Quaternion& value) {
        target.rotation = value;
        return true;
    }
};

struct ScaleKind final {
    static constexpr std::string_view kName = "transform.scale";
    using Value = Math::Vec3;
    using Target = Transform::Transform;
    static bool Write(Transform::Transform& target, const Math::Vec3& value) {
        target.scale = value;
        return true;
    }
};

struct ActiveKind final {
    static constexpr std::string_view kName = "camera.active";
    using Value = bool;
    using Target = Camera::Camera;
    static bool Write(Camera::Camera& target, const bool& value) {
        target.active = value;
        return true;
    }
};

struct FovKind final {
    static constexpr std::string_view kName = "camera.fov";
    using Value = float;
    using Target = Camera::Projection;
    static bool Write(Camera::Projection& target, const float& radians) {
        auto* perspective = std::get_if<Camera::PerspectiveProjection>(&target);
        if (perspective == nullptr) return false;
        perspective->verticalFov = radians;
        return true;
    }
};

struct LetterboxKind final {
    static constexpr std::string_view kName = "camera.letterbox";
    using Value = float;
    using Target = Camera::Letterbox;
    static bool Write(Camera::Letterbox& target, const float& aspect) {
        target.width = aspect;
        target.height = 1.0F;
        return true;
    }
};

template <class T>
void PutIfAbsent(Kernel::World& world, T value) {
    if (world.Resource<T>() == nullptr) world.SetResource(std::move(value));
}

} // namespace

const Timeline::Timeline* TimelineOf(const TimelinePlayer& player, const WorldAsset::AssetView& assets) {
    if (const auto* held = std::get_if<std::shared_ptr<const Timeline::Timeline>>(&player.timeline)) return held->get();
    if (const auto* handle = std::get_if<Asset::Handle<Timeline::Timeline>>(&player.timeline)) return assets.Get(*handle);
    return nullptr;
}

Kernel::SystemOptions TimelineSystemOptions(const Orchestration::WorldSetup& setup, const std::string_view name) {
    const TimelineOptions& options = OptionsOf(setup.Options<TimelineOptions>());
    Kernel::SystemOptions system;
    system.name = "Timeline:" + std::string(name);
    Kernel::Mount mount;
    mount.schedule = options.schedule;
    mount.stage = options.stage;
    mount.sets.push_back(std::string(kTimelineSet));
    mount.after.push_back(std::string(kAdvanceSystem));
    system.mounts.push_back(std::move(mount));
    return system;
}

bool Holds(const TimelinePlayer& player, const TimelineStatus& status) noexcept {
    if (player.playhead.finished) return player.afterEnd == TimelineHolding::Hold;
    if (!status.wasRunning) return player.whilePaused == TimelineHolding::Hold;
    return false;
}

bool TimelineWrites::Needs(const Kernel::EntityId id, const TimelinePlayer& player, const TimelineStatus& status,
                           const std::uint32_t track, const Kernel::EntityId target) const {
    if (Holds(player, status)) return true;
    for (const Entry& entry : entries_) {
        if (entry.player == id && entry.track == track) {
            return entry.generation != status.generation || entry.time != player.playhead.time ||
                   entry.target != target;
        }
    }
    return true;
}

void TimelineWrites::Written(const Kernel::EntityId id, const TimelinePlayer& player, const TimelineStatus& status,
                             const std::uint32_t track, const Kernel::EntityId target) {
    const Entry written{id, track, status.generation, player.playhead.time, target};
    for (Entry& entry : entries_) {
        if (entry.player == id && entry.track == track) {
            entry = written;
            return;
        }
    }
    entries_.push_back(written);
}

namespace Detail {

void AddKindName(Orchestration::WorldSetup& setup, std::string name, const Timeline::ValueType type) {
    setup.Prepare([name = std::move(name), type](Kernel::World& world) -> Base::Result<void, Orchestration::OrchestrationError> {
        PutIfAbsent(world, TimelineKinds{});
        TimelineKinds& kinds = *world.ResourceMut<TimelineKinds>();
        if (kinds.Find(name) == nullptr) kinds.kinds.emplace_back(name, type);
        return {};
    });
}

} // namespace Detail

void WorldTimelineModule::Build(Orchestration::WorldSetup& setup) {
    const TimelineOptions& options = OptionsOf(setup.Options<TimelineOptions>());
    Kernel::Registrar& r = setup.Registrar();
    r.Component<TimelinePlayer>({.name = "TimelinePlayer"});
    r.Component<TimelineBindings>({.name = "TimelineBindings"});
    r.Component<TimelineStatus>({.name = "TimelineStatus"});
    r.InitialValue<TimelineStatus, &StatusFromPlayer>();
    r.Message<TimelineMarker>({.name = "TimelineMarker"});
    r.Message<TimelineFinished>({.name = "TimelineFinished"});
    r.Message<TimelineSegment>({.name = "TimelineSegment"});
    r.Resource<TimelineKinds>({.name = "TimelineKinds"});
    r.Set({.name = std::string(kTimelineSet),
           .schedule = options.schedule,
           .before = {std::string(Transform::kPropagateSet), std::string(Camera::kUpdateSet)}});
    Kernel::SystemOptions advance;
    advance.name = std::string(kAdvanceSystem);
    Kernel::Mount mount;
    mount.schedule = options.schedule;
    mount.stage = options.stage;
    mount.sets.push_back(std::string(kTimelineSet));
    advance.mounts.push_back(std::move(mount));
    r.AddSystem<&AdvanceTimelines>(std::move(advance));
    setup.Prepare([](Kernel::World& world) -> Base::Result<void, Orchestration::OrchestrationError> {
        PutIfAbsent(world, TimelineKinds{});
        return {};
    });
    RegisterTimelineKind<TranslationKind>(setup);
    RegisterTimelineKind<RotationKind>(setup);
    RegisterTimelineKind<ScaleKind>(setup);
    RegisterTimelineKind<ActiveKind>(setup);
    RegisterTimelineKind<FovKind>(setup);
    RegisterTimelineKind<LetterboxKind>(setup);
}

} // namespace GYO::Engine::WorldTimeline
