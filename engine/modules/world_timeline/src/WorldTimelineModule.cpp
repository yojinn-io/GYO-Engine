#include "engine/world_timeline/WorldTimelineModule.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "engine/camera/Camera.hpp"
#include "engine/camera/CameraModule.hpp"
#include "engine/kernel/Registry.hpp"
#include "engine/kernel/World.hpp"
#include "engine/math/scalar/Keyframes.hpp"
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

// The playhead's time held or wrapped into the timeline (after a reload that
// shortened it), finished kept.
float Placed(const Timeline::Timeline& timeline, const float time) {
    if (timeline.WrapMode() == Timeline::Wrap::Clamp) return Math::Clamp(time, 0.0F, timeline.Duration());
    return Math::WrapTime(time, timeline.Duration(), Timeline::Wrap::Loop);
}

std::size_t SegmentCount(const Timeline::Timeline& timeline) {
    std::size_t count = 0;
    for (const Timeline::Track& track : timeline.Data().tracks) {
        if (const auto* segments = std::get_if<Timeline::Segments>(&track.body)) count += segments->size();
    }
    return count;
}

// Calls fn(track, segment, flat index, the segment) for every segment, segment
// tracks in order.
template <class F>
void ForEachSegment(const Timeline::Timeline& timeline, F&& fn) {
    std::size_t flat = 0;
    const auto& tracks = timeline.Data().tracks;
    for (std::size_t t = 0; t < tracks.size(); ++t) {
        const auto* segments = std::get_if<Timeline::Segments>(&tracks[t].body);
        if (segments == nullptr) continue;
        for (std::size_t s = 0; s < segments->size(); ++s) fn(t, s, flat++, (*segments)[s]);
    }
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

// Leaves every segment still marked playing (of the timeline the flags belong to).
void LeaveAll(const Kernel::EntityId id, const Timeline::Timeline& timeline, TimelineStatus& status, Writers& out) {
    ForEachSegment(timeline, [&](const std::size_t t, const std::size_t s, const std::size_t flat, const Timeline::Segment&) {
        if (flat < status.playing.size() && status.playing[flat] != 0) {
            out.segments.Send(TimelineSegment{id, static_cast<std::uint32_t>(t), static_cast<std::uint32_t>(s), false, 0.0F});
            status.playing[flat] = 0;
        }
    });
}

// Brings the playing flags to the time: every segment that stops playing
// leaves first, then every one that starts enters, each in segment order.
// running false: none plays.
void UpdateSegments(const Kernel::EntityId id, const Timeline::Timeline& timeline, const float time, const bool running,
                    TimelineStatus& status, Writers& out) {
    status.playing.resize(SegmentCount(timeline), 0);
    ForEachSegment(timeline, [&](const std::size_t t, const std::size_t s, const std::size_t flat,
                                 const Timeline::Segment& segment) {
        if (status.playing[flat] != 0 && !(running && Timeline::Plays(segment, time))) {
            out.segments.Send(TimelineSegment{id, static_cast<std::uint32_t>(t), static_cast<std::uint32_t>(s), false, 0.0F});
            status.playing[flat] = 0;
        }
    });
    ForEachSegment(timeline, [&](const std::size_t t, const std::size_t s, const std::size_t flat,
                                 const Timeline::Segment& segment) {
        if (status.playing[flat] == 0 && running && Timeline::Plays(segment, time)) {
            out.segments.Send(TimelineSegment{id, static_cast<std::uint32_t>(t), static_cast<std::uint32_t>(s), true,
                                              Timeline::ClipTime(segment, time)});
            status.playing[flat] = 1;
        }
    });
}

SystemResult AdvanceTimelines(Kernel::Query<Kernel::Write<TimelinePlayer>, Kernel::Write<TimelineStatus>> players,
                              Kernel::Res<WorldAsset::AssetView> assets, Kernel::Res<WorldTime::ActiveTime> active,
                              Kernel::Res<WorldTime::RealTime> real, Kernel::Res<WorldTime::VirtualTime> virtualTime,
                              Kernel::Res<TimelineKinds> kinds, Kernel::MessageWriter<TimelineMarker> markers,
                              Kernel::MessageWriter<TimelineFinished> finished,
                              Kernel::MessageWriter<TimelineSegment> segments) {
    Writers out{markers, finished, segments};
    std::vector<std::uint32_t> crossed;
    players.ForEach([&](const Kernel::EntityId id, Kernel::Mut<TimelinePlayer> playerMut, Kernel::Mut<TimelineStatus> statusMut) {
        TimelinePlayer& player = playerMut.Get();
        TimelineStatus& status = statusMut.Get();
        status.issues.clear();
        const Timeline::Timeline* timeline = Detail::TimelineOf(player, *assets);
        std::uint64_t revision = 0;
        if (const auto* handle = std::get_if<Asset::Handle<Timeline::Timeline>>(&player.timeline)) {
            revision = assets->Revision(*handle);
        }
        // Another timeline, or another value of it (a reload): the old one's
        // segments leave; the time stays, held within the new duration.
        const bool replaced = timeline != status.seen || revision != status.seenRevision;
        if (replaced) {
            if (status.seen != nullptr && status.ready) LeaveAll(id, *status.seen, status, out);
            status.playing.clear();
            status.seen = timeline;
            status.seenRevision = revision;
            if (timeline != nullptr) {
                player.playhead.time = Placed(*timeline, player.playhead.time);
                status.lastTime = player.playhead.time;
            }
        }
        status.ready = timeline != nullptr;
        if (timeline == nullptr) return;
        crossed.resize(timeline->Data().markers.size());

        // A change of the time the System did not make (the author wrote the
        // playhead) is a jump, as a requested one is.
        bool jumped = player.playhead.time != status.lastTime;
        if (player.jump) {
            const TimelinePlayer::Jump jump = *player.jump;
            player.jump.reset();
            jumped = true;
            if (jump.skip) {
                const Timeline::Step step = Timeline::Skip(player.playhead, *timeline, crossed);
                SendMarkers(id, *timeline, crossed, step.crossed, out);
                if (step.finished) out.finished.Send(TimelineFinished{id});
            } else {
                const std::size_t count = Timeline::Seek(player.playhead, *timeline, jump.time, jump.crossing, crossed);
                SendMarkers(id, *timeline, crossed, count, out);
            }
        }
        if (jumped) LeaveAll(id, *timeline, status, out);

        const bool clockRunning = player.clock == TimelineClock::Real || virtualTime->paused == 0;
        const float delta = Seconds(player.clock == TimelineClock::Real ? real->delta : active->delta);
        const Timeline::Step step = Timeline::Advance(player.playhead, *timeline, delta, crossed);
        SendMarkers(id, *timeline, crossed, step.crossed, out);
        if (step.finished) out.finished.Send(TimelineFinished{id});

        const bool running = clockRunning && !player.playhead.paused;
        UpdateSegments(id, *timeline, player.playhead.time, running, status, out);
        status.lastTime = player.playhead.time;

        // Curves whose kind no System writes.
        const auto& tracks = timeline->Data().tracks;
        for (std::size_t i = 0; i < tracks.size(); ++i) {
            if (std::holds_alternative<Timeline::CurveValues>(tracks[i].body) && kinds->Find(tracks[i].kind) == nullptr) {
                status.issues.push_back(TimelineIssue{static_cast<std::uint32_t>(i), TimelineIssueCode::UnknownKind});
            }
        }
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

namespace Detail {

const Timeline::Timeline* TimelineOf(const TimelinePlayer& player, const WorldAsset::AssetView& assets) {
    if (const auto* held = std::get_if<std::shared_ptr<const Timeline::Timeline>>(&player.timeline)) return held->get();
    if (const auto* handle = std::get_if<Asset::Handle<Timeline::Timeline>>(&player.timeline)) return assets.Get(*handle);
    return nullptr;
}

Kernel::SystemOptions KindSystemOptions(const Orchestration::WorldSetup& setup, const std::string_view name) {
    const TimelineOptions& options = OptionsOf(setup.Options<TimelineOptions>());
    Kernel::SystemOptions system;
    system.name = "TimelineKind:" + std::string(name);
    Kernel::Mount mount;
    mount.schedule = options.schedule;
    mount.stage = options.stage;
    mount.sets.push_back(std::string(kTimelineSet));
    mount.after.push_back(std::string(kAdvanceSystem));
    system.mounts.push_back(std::move(mount));
    return system;
}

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
