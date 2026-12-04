#pragma once

// world_timeline (docs/architecture/target/v2/timeline.zh-Hant.md section 4):
// the World end of timeline, in a World that shows (source side; default=no).
// It registers TimelinePlayer, TimelineBindings, TimelineStatus (TimelinePlayer
// brings it), the Messages TimelineMarker, TimelineFinished and
// TimelineSegment and the Resource TimelineKinds, declares the public set
// TimelineSet (TimelineOptions::schedule / stage, Main / PostUpdate, before
// transform's PropagateSet and camera's UpdateSet, as Bevy's
// advance_animations and animate_targets run before TransformSystems::Propagate,
// bevy_animation lib.rs:1316-1335) and mounts in it:
//
// - AdvanceTimelines: each player's jump, then its playhead by the frame's
//   time of its clock; the markers crossed, finished and the segments entered
//   and left (with their cause) as Messages; TimelineStatus: what the playhead
//   is doing, whether the tracks are written this frame (WritesTracks: every
//   frame while it plays or holds, as Bevy; once on the frame it arrives when
//   it lets go, as Godot), and the issues of the tracks nobody reads as they
//   are (a kind not registered, another shape than registered).
// - One System per kind (RegisterTimelineKind), after AdvanceTimelines: each
//   curve of the kind sampled at the playhead's time and written into the
//   bound entity's component; NoBinding when no entity is bound, NoTarget when
//   the entity cannot take it.
//
// The built-in kinds write transform's Transform and camera's Camera,
// Projection and Letterbox: transform.translation, transform.rotation,
// transform.scale, camera.active, camera.fov (radians, perspective only) and
// camera.letterbox (the aspect width / height). A kind of the author's writes
// the author's component the same way. Segment tracks have no kind System:
// whoever plays what a segment names reads TimelineSegment and registers the
// kind's name (RegisterTrackReader).
//
// What it does not do: lock input, hide a HUD, change scenes, restore values
// after the end, despawn a finished player (the author's, timeline.zh-Hant.md
// section 4; Design Invariant TL-4).
//
// The World needs world_time, world_asset, transform and camera (all carried
// by default).

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#include "engine/kernel/Declarations.hpp"
#include "engine/kernel/Params.hpp"
#include "engine/orchestration/Module.hpp"
#include "engine/orchestration/ScheduleSkeleton.hpp"
#include "engine/orchestration/Setup.hpp"
#include "engine/timeline/Sample.hpp"
#include "engine/world_asset/AssetView.hpp"
#include "engine/world_timeline/TimelinePlayer.hpp"

namespace GYO::Engine::WorldTimeline {

// WorldDescription::options; none given: the default skeleton.
struct TimelineOptions final {
    std::string schedule = std::string(Orchestration::DefaultSchedules::frame);
    std::string stage = std::string(Orchestration::DefaultSchedules::postUpdate);
};

// The public set (Bevy's Animation system set), in TimelineOptions::schedule.
struct TimelineSet final : Kernel::SetLabel {
    static constexpr std::string_view kName = "TimelineSystems";
};
// The System every kind's System runs after.
struct AdvanceTimelinesSystem final {
    static constexpr std::string_view kName = "AdvanceTimelines";
};

// The kinds whose tracks someone reads in this World: name and the shape of
// those tracks. A kind's System (RegisterTimelineKind), a System that samples
// segments itself and whoever plays what segments name from TimelineSegment
// all register theirs (RegisterTrackReader); a track of a kind nobody
// registered, or of another shape than registered, is an issue.
struct TimelineKinds final {
    std::vector<std::pair<std::string, Timeline::TrackShape>> kinds;

    [[nodiscard]] const Timeline::TrackShape* Find(const std::string_view name) const {
        for (const auto& entry : kinds) {
            if (entry.first == name) return &entry.second;
        }
        return nullptr;
    }
};
inline void HashValue(Kernel::Hasher&, const TimelineKinds&) {}

// A kind: what curves of one kind name write (Bevy's BlendableProperty,
// bevy_animation animation_curves.rs:190-203, whose fields are written by the
// closures of AnimatedField, :215; a GYO System cannot carry a closure,
// SystemTraits.hpp:16-19, so the name and the write are on the type). The Kernel declares each System's
// writes, so each kind is a type and gets its own System:
//
//     struct RotorSpeed {
//         static constexpr std::string_view kName = "rotor.speed";
//         using Value = float;   // the curve's value type
//         using Target = Rotor;  // the component written on the bound entity
//         // False: this target cannot take the value (an issue, NoTarget).
//         static bool Write(Rotor& rotor, const float& speed) { rotor.speed = speed; return true; }
//     };
//     RegisterTimelineKind<RotorSpeed>(setup);  // in a Module's Build, after world_timeline's
template <class K>
concept TimelineKind = Timeline::CurveValue<typename K::Value> && requires(typename K::Target& target,
                                                                     const typename K::Value& value) {
    { K::kName } -> std::convertible_to<std::string_view>;
    { K::Write(target, value) } -> std::same_as<bool>;
};

// The timeline the player holds as this World's view has it, or nullptr.
[[nodiscard]] const Timeline::Timeline* TimelineOf(const TimelinePlayer& player, const WorldAsset::AssetView& assets);

// Writes one track into the entity bound to it: nothing when it wrote, or why
// it did not.
template <class F, class Body>
concept TrackWriter = std::is_invocable_r_v<std::optional<TimelineIssueCode>, F&, const TimelinePlayer&,
                                            const Timeline::Track&, const Body&, Kernel::EntityId>;

// The loop of a System that writes tracks (each kind's, timeline_model's, an
// author's): for every player whose status is writing this frame, every track
// of the kind name whose body is a Body, write(player, track, body, bound
// entity) is called. A track whose binding is missing is the issue NoBinding
// without a call; a track of another body is not this System's (the advance
// System reports it). What it finds for a track replaces what the player's
// status had for it, and the status is written only when that differs. The
// System is added with AddTrackWriter.
template <Timeline::TrackBody Body, TrackWriter<Body> F>
void WriteTracks(Kernel::Query<Kernel::Read<TimelinePlayer>, Kernel::Write<TimelineStatus>>& players,
                 const Kernel::Query<Kernel::Read<TimelineBindings>>& bindings, const WorldAsset::AssetView& assets,
                 const std::string_view kind, F&& write) {
    players.ForEach([&](const Kernel::EntityId id, const TimelinePlayer& player, Kernel::Mut<TimelineStatus> status) {
        if (!status.Read().writing) return;
        const Timeline::Timeline* timeline = TimelineOf(player, assets);
        if (timeline == nullptr) return;
        const TimelineBindings* table = bindings.Get<TimelineBindings>(id);
        const auto& tracks = timeline->Data().tracks;
        for (std::size_t i = 0; i < tracks.size(); ++i) {
            const Timeline::Track& track = tracks[i];
            if (track.kind != kind) continue;
            const Body* body = Timeline::BodyOf<Body>(track);
            if (body == nullptr) continue;
            const std::optional<Kernel::EntityId> bound = table != nullptr ? table->Find(track.binding) : std::nullopt;
            const std::optional<TimelineIssueCode> issue =
                bound ? write(player, track, *body, *bound) : std::optional<TimelineIssueCode>(TimelineIssueCode::NoBinding);
            const auto index = static_cast<std::uint32_t>(i);
            if (status.Read().IssueOf(index) != issue) status.Get().SetIssue(index, issue);
        }
    });
}

namespace Detail {

// The mount of a System that writes tracks: named "Timeline:" + name, in
// TimelineSet after AdvanceTimelinesSystem, in TimelineOptions' schedule and stage.
[[nodiscard]] Kernel::SystemOptions WriterOptions(const Orchestration::WorldSetup& setup, std::string_view name);

// Adds the kind to TimelineKinds when the World is prepared.
void AddKind(Orchestration::WorldSetup& setup, std::string name, Timeline::TrackShape shape);

template <TimelineKind K>
Base::Result<void, Kernel::KernelError> ApplyKind(
    Kernel::Query<Kernel::Read<TimelinePlayer>, Kernel::Write<TimelineStatus>> players,
    Kernel::Query<Kernel::Read<TimelineBindings>> bindings, Kernel::Query<Kernel::Write<typename K::Target>> targets,
    Kernel::Res<WorldAsset::AssetView> assets) {
    using Keys = Timeline::CurveKeys<typename K::Value>;
    WriteTracks<Keys>(players, bindings, *assets, K::kName,
                      [&](const TimelinePlayer& player, const Timeline::Track&, const Keys& keys,
                          const Kernel::EntityId bound) -> std::optional<TimelineIssueCode> {
                          Kernel::Mut<typename K::Target> target = targets.template GetMut<typename K::Target>(bound);
                          if (target && K::Write(target.Get(), Timeline::Sample(keys, player.playhead.time))) {
                              return std::nullopt;
                          }
                          return TimelineIssueCode::NoTarget;
                      });
    return {};
}

} // namespace Detail

// Registers that tracks of the kind name, whose body is a Body, are read in the
// World being built (TimelineKinds): for what plays segments from
// TimelineSegment (a sound). Call it from a Module's Build in a World that has
// world_timeline. Of two registrations of one name the first stays.
template <Timeline::TrackBody Body>
void RegisterTrackReader(Orchestration::WorldSetup& setup, const std::string_view name) {
    Detail::AddKind(setup, std::string(name), Timeline::ShapeFor<Body>());
}

// Adds a System that writes the tracks of the kind name whose body is a Body
// (it calls WriteTracks<Body> with that name) to the World being built:
// mounted in TimelineSet after AdvanceTimelines, in TimelineOptions' schedule
// and stage, named "Timeline:" + name, and registered as the kind's reader.
// What a kind's System takes (RegisterTimelineKind), and a System of the
// author's that samples segments itself (timeline_model's "model.node").
template <Timeline::TrackBody Body, auto System>
void AddTrackWriter(Orchestration::WorldSetup& setup, const std::string_view name) {
    setup.Registrar().template AddSystem<System>(Detail::WriterOptions(setup, name));
    RegisterTrackReader<Body>(setup, name);
}

// Registers kind K in the World being built: its System and its name as a
// reader of curves of its value type (AddTrackWriter). Call it from a Module's
// Build in a World that has world_timeline; two kinds of one name are the
// author's error (both write).
template <TimelineKind K>
void RegisterTimelineKind(Orchestration::WorldSetup& setup) {
    AddTrackWriter<Timeline::CurveKeys<typename K::Value>, &Detail::ApplyKind<K>>(setup, K::kName);
}

class WorldTimelineModule final : public Orchestration::Module {
public:
    WorldTimelineModule() = default;

    void Build(Orchestration::WorldSetup& setup) override;
};

} // namespace GYO::Engine::WorldTimeline
