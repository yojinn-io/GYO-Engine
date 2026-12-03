#pragma once

// world_timeline (docs/architecture/target/v2/timeline.zh-Hant.md section 4):
// the World end of timeline, in a World that shows (source side; default=no).
// It registers TimelinePlayer, TimelineBindings, TimelineStatus (TimelinePlayer
// brings it), the Messages TimelineMarker, TimelineFinished and
// TimelineSegment and the Resource TimelineKinds, declares the public set
// kTimelineSet (TimelineOptions::schedule / stage, Main / PostUpdate, before
// transform's kPropagateSet and camera's kUpdateSet, as Bevy's
// advance_animations and animate_targets run before TransformSystems::Propagate,
// bevy_animation lib.rs:1316-1335) and mounts in it:
//
// - AdvanceTimelines: each player's jump, then its playhead by the frame's
//   time of its clock; the markers crossed, finished and the segments entered
//   and left (with their cause) as Messages; this frame's issues of the curves
//   no kind's System can write (an unknown kind, a wrong value type, a missing
//   binding).
// - One System per kind (RegisterTimelineKind), after AdvanceTimelines: each
//   curve of the kind sampled at the playhead's time and written into the
//   bound entity's component; NoTarget when the entity cannot take it.
//
// The built-in kinds write transform's Transform and camera's Camera,
// Projection and Letterbox: transform.translation, transform.rotation,
// transform.scale, camera.active, camera.fov (radians, perspective only) and
// camera.letterbox (the aspect width / height). A kind of the author's writes
// the author's component the same way. Segment tracks have no kind System:
// whoever plays what a segment names reads TimelineSegment.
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
#include <variant>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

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
inline constexpr std::string_view kTimelineSet = "TimelineSystems";
// The System every kind's System runs after.
inline constexpr std::string_view kAdvanceSystem = "AdvanceTimelines";

// The kinds registered in this World: name and the curve's value type.
struct TimelineKinds final {
    std::vector<std::pair<std::string, Timeline::ValueType>> kinds;

    [[nodiscard]] const Timeline::ValueType* Find(const std::string_view name) const {
        for (const auto& entry : kinds) {
            if (entry.first == name) return &entry.second;
        }
        return nullptr;
    }
};
inline void HashValue(Kernel::Hasher&, const TimelineKinds&) {}

namespace Detail {
template <class T, class Variant>
struct AlternativeIndex;
template <class T, class... Alternatives>
struct AlternativeIndex<T, std::variant<Alternatives...>> {
    static constexpr std::size_t kCount = (std::size_t{std::is_same_v<T, Alternatives>} + ...);
    static constexpr std::size_t value = [] {
        std::size_t index = 0;
        std::size_t found = sizeof...(Alternatives);
        ((std::is_same_v<T, Alternatives> ? (found = index, ++index) : ++index), ...);
        return found;
    }();
};
} // namespace Detail

// A curve's value type: one whose CurveKeys is an alternative of CurveValues.
template <class T>
concept TimelineValue = Detail::AlternativeIndex<Timeline::CurveKeys<T>, Timeline::CurveValues>::kCount == 1;

// The ValueType of a curve value type, from its place in CurveValues.
template <TimelineValue T>
inline constexpr Timeline::ValueType kValueTypeOf = static_cast<Timeline::ValueType>(
    Detail::AlternativeIndex<Timeline::CurveKeys<T>, Timeline::CurveValues>::value + 1);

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
concept TimelineKind = TimelineValue<typename K::Value> && requires(typename K::Target& target,
                                                                     const typename K::Value& value) {
    { K::kName } -> std::convertible_to<std::string_view>;
    { K::Write(target, value) } -> std::same_as<bool>;
};

// The timeline the player holds as this World's view has it, or nullptr.
[[nodiscard]] const Timeline::Timeline* TimelineOf(const TimelinePlayer& player, const WorldAsset::AssetView& assets);

// The mount of a System that writes what a timeline's tracks drive: named
// "Timeline:" + name, in kTimelineSet after kAdvanceSystem, in
// TimelineOptions' schedule and stage. A kind's System (RegisterTimelineKind)
// takes it; so does a System of the author's that samples segment tracks
// itself (timeline_model's "model.node"): read the players with TimelineOf,
// sample at playhead.time, write the bound entities and add issues to
// TimelineStatus.
[[nodiscard]] Kernel::SystemOptions TimelineSystemOptions(const Orchestration::WorldSetup& setup, std::string_view name);

// What a System that writes tracks remembers of its last successful writes,
// kept in a Local. A track is written again when its value may differ
// (another time, TimelineStatus::generation, another bound entity), when the
// player holds its entities (TimelinePlayer::whilePaused, afterEnd), and when
// it could not be written (not loaded, no binding, no target: tried again
// every frame). So a player that releases writes nothing once everything is
// written, and an input that arrives late (a model loaded, a binding given, a
// component added) is still written.
class TimelineWrites final {
public:
    [[nodiscard]] bool Needs(Kernel::EntityId id, const TimelinePlayer& player, const TimelineStatus& status,
                             std::uint32_t track, Kernel::EntityId target) const;
    void Written(Kernel::EntityId id, const TimelinePlayer& player, const TimelineStatus& status, std::uint32_t track,
                 Kernel::EntityId target);

private:
    struct Entry final {
        Kernel::EntityId player{};
        std::uint32_t track = 0;
        std::uint64_t generation = 0;
        float time = 0.0F;
        Kernel::EntityId target{};
    };
    std::vector<Entry> entries_;
};

// Whether the player keeps writing this frame although it does not move:
// finished, by afterEnd; else not running (paused, or its clock paused), by
// whilePaused; running, no (it moves).
[[nodiscard]] bool Holds(const TimelinePlayer& player, const TimelineStatus& status) noexcept;

namespace Detail {

// Adds the kind's name to TimelineKinds when the World is prepared.
void AddKindName(Orchestration::WorldSetup& setup, std::string name, Timeline::ValueType type);

template <TimelineKind K>
Base::Result<void, Kernel::KernelError> ApplyKind(
    Kernel::Query<Kernel::Read<TimelinePlayer>, Kernel::Write<TimelineStatus>> players,
    Kernel::Query<Kernel::Read<TimelineBindings>> bindings, Kernel::Query<Kernel::Write<typename K::Target>> targets,
    Kernel::Res<WorldAsset::AssetView> assets, Kernel::Local<TimelineWrites> writes) {
    using Value = typename K::Value;
    players.ForEach([&](const Kernel::EntityId id, const TimelinePlayer& player, Kernel::Mut<TimelineStatus> status) {
        const Timeline::Timeline* timeline = WorldTimeline::TimelineOf(player, *assets);
        if (timeline == nullptr) return;
        const TimelineBindings* table = bindings.Get<TimelineBindings>(id);
        const float time = player.playhead.time;
        const auto& tracks = timeline->Data().tracks;
        for (std::size_t i = 0; i < tracks.size(); ++i) {
            const Timeline::Track& track = tracks[i];
            const auto* curve = std::get_if<Timeline::CurveValues>(&track.body);
            if (curve == nullptr || track.kind != K::kName) continue;
            // A wrong type or a missing binding: AdvanceTimelines reports it.
            const auto* keys = std::get_if<Timeline::CurveKeys<Value>>(curve);
            const std::optional<Kernel::EntityId> bound = table != nullptr ? table->Find(track.binding) : std::nullopt;
            if (keys == nullptr || !bound) continue;
            const auto index = static_cast<std::uint32_t>(i);
            if (!writes->Needs(id, player, status.Read(), index, *bound)) continue;
            Kernel::Mut<typename K::Target> target = targets.template GetMut<typename K::Target>(*bound);
            if (target && K::Write(target.Get(), Timeline::Sample(*keys, time))) {
                writes->Written(id, player, status.Read(), index, *bound);
            } else {
                status.Get().issues.push_back(TimelineIssue{index, TimelineIssueCode::NoTarget});
            }
        }
    });
    return {};
}

} // namespace Detail

// Registers kind K in the World being built: its System in kTimelineSet and its
// name in TimelineKinds. Call it from a Module's Build in a World that has
// world_timeline; two kinds of one name are the author's error (both write).
template <TimelineKind K>
void RegisterTimelineKind(Orchestration::WorldSetup& setup) {
    setup.Registrar().AddSystem<&Detail::ApplyKind<K>>(TimelineSystemOptions(setup, K::kName));
    Detail::AddKindName(setup, std::string(K::kName), kValueTypeOf<typename K::Value>);
}

class WorldTimelineModule final : public Orchestration::Module {
public:
    WorldTimelineModule() = default;

    void Build(Orchestration::WorldSetup& setup) override;
};

} // namespace GYO::Engine::WorldTimeline
