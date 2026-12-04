#pragma once

#include "object_fps_pvp/present/HitFeedback.hpp"
#include "engine/math/linear/Vec3.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <map>
#include <optional>
#include <string>
#include <string_view>

namespace object_fps_pvp::present {

// When this game makes a sound, and how loud on each side. Presentation only:
// it reads the game state, never changes it, and knows nothing of how sound is
// mixed or played.

enum class SoundCue : std::uint8_t {
    LocalShot, RemoteShot, HitTaken, HitConfirmed, Footstep, Landing, DoorOpen, DoorClose,
    WeaponHolster, WeaponDraw, DryFire, PlayerDeath, ItemPickup
};
inline constexpr std::size_t SoundCueCount = 13;

// audio/sfx.json (version 6: the volume groups, and a group on every cue): the
// clip each cue plays, its volume and group, how far a spatial cue carries, and
// the spatial and footstep tuning. Content, so it is edited without code. The
// sounds of animation events are the weapon's own data, not here; they name a
// group of these settings too.
struct SoundSettings final {
    struct Cue final {
        std::string clip; // an asset id of type sound
        float volume{};   // 0 to 4
        // A spatial cue farther than this from the listener is not played
        // (maximum_distance; absent: heard at any distance).
        float maximumDistance = std::numeric_limits<float>::infinity();
        std::string group; // one of groups
    };
    Cue cues[SoundCueCount]{};
    // The volume groups: each sound names one, and is sent at its gains times
    // the group's coefficient (0 to 1).
    std::map<std::string, float, std::less<>> groups;
    // Spatial cues are full volume within the reference distance, then fall
    // off as reference / distance, never below the minimum gain.
    float referenceDistance{};
    float minimumGain{};
    // A spatial cue the map stands between it and the listener sounds at this
    // fraction of its gain (occluded_gain, 0 to 1): gain only, no filter.
    float occludedGain{};
    // Planar distance between two footsteps while grounded, and the planar jump
    // beyond which a position change is a teleport (respawn, correction), not a step.
    float strideDistance{};
    float teleportDistance{};
};

[[nodiscard]] std::optional<SoundSettings> ParseSoundSettings(const std::string& text, std::string& error);

// The sound one animation event plays, from a weapon's event sounds
// (viewmodel.event_sounds.json, version 2): its clip (an asset id of type
// sound), how much earlier than the event it starts, its gain and its group.
struct EventSound final {
    std::string clip;
    float syncSeconds{};
    float gain{};
    std::string group;
    friend bool operator==(const EventSound&, const EventSound&) = default;
};
// The sound of the event named in the event sounds' text; nullopt with error
// when the text is not version 2, has no such event, or names a group the
// settings do not have.
[[nodiscard]] std::optional<EventSound> ParseEventSound(const std::string& text, std::string_view event,
                                                       const SoundSettings& settings, std::string& error);
[[nodiscard]] const char* SoundCueName(SoundCue cue) noexcept;

struct StereoGains final {
    float left{}, right{};
};

// A non-spatial cue: the volume on both sides.
[[nodiscard]] StereoGains CentredGains(float volume) noexcept;
// What a sound of a group is sent at: its gains times the group's coefficient.
// A group the settings do not have is silent (the settings refuse a cue naming
// one, and whatever else names a group checks it as it is read: HasGroup).
[[nodiscard]] StereoGains Grouped(StereoGains gains, std::string_view group, const SoundSettings& settings) noexcept;
[[nodiscard]] bool HasGroup(const SoundSettings& settings, std::string_view group) noexcept;
// A cue at a world position heard from the listener: constant-power panning by
// the bearing relative to the listener's yaw (yaw turns +Z toward +X, as in
// HitFeedback), and the settings' distance falloff.
[[nodiscard]] StereoGains SpatialGains(GYO::Engine::Math::Vec3 listener, float listenerYaw,
                                       GYO::Engine::Math::Vec3 source, float volume,
                                       const SoundSettings& settings) noexcept;
// One spatial cue as the listener hears it: nullopt beyond the cue's maximum
// distance (not played); else SpatialGains at the cue's volume, times the
// occluded gain when the map stands between them (occluded: the caller's
// query of the map).
[[nodiscard]] std::optional<StereoGains> HeardGains(SoundCue cue, GYO::Engine::Math::Vec3 listener, float listenerYaw,
                                                    GYO::Engine::Math::Vec3 source, bool occluded,
                                                    const SoundSettings& settings) noexcept;

// Whether a hit the local player took sounds: a new hit does, also the one
// that kills (unlike the flash, which death suppresses); the first state of a
// life (a join or a respawn carrying old hits) never does.
[[nodiscard]] constexpr bool HitTakenSounds(const HitFeedbackOutcome outcome) noexcept {
    return outcome == HitFeedbackOutcome::Played || outcome == HitFeedbackOutcome::SuppressedDead;
}

// Footsteps of one presented body: a step for every stride of planar distance
// covered while grounded and standing (a crouched walk is silent, and the
// distance it covers does not count toward the next step), and a landing when
// it touches the ground again. A teleport, a new life or losing the body
// restarts it without a sound.
class FootstepTracker final {
public:
    enum class Step : std::uint8_t { None, Footstep, Landing };
    void Reset() noexcept { *this = {}; }
    [[nodiscard]] Step Observe(GYO::Engine::Math::Vec3 position, bool grounded, bool crouched, std::uint64_t lifeGeneration,
                               const SoundSettings& settings) noexcept;

private:
    bool started_{};
    GYO::Engine::Math::Vec3 last_{};
    bool grounded_{};
    std::uint64_t life_{};
    float travelled_{};
};

// A record a player's state keeps of something it does again and again (the
// empty click's lastDryTick, the pickup's PickupRecord): a tick, larger each
// time. The first observation is only where it stands (what happened before
// was not heard here); a larger tick after it sounds once.
class RecordWatch final {
public:
    [[nodiscard]] bool Observe(std::uint64_t tick) noexcept;

private:
    std::optional<std::uint64_t> last_;
};

// A player's change of weapons as its picture shows it, while it holds a
// weapon: the tick the change began and whether one is under way (putting the
// weapon in hand away), and the tick the weapon in hand is ready (set when one
// is taken out).
struct WeaponChangeTicks final {
    std::uint64_t since = 0;
    bool changing = false;
    std::uint64_t readyTick = 0;
};

// The sounds of changing weapons: the weapon in hand is put away when a change
// begins while one is held; one is taken out when its ready tick moves on (a
// new life sets it back to 0, and a weapon picked up into an empty hand leaves
// it). none: the player holds no weapon (nothing to put away; what was seen
// stands). The first observation is only where it stands.
class WeaponChangeWatch final {
public:
    struct Sounds final {
        bool holster = false;
        bool draw = false;
    };
    [[nodiscard]] Sounds Observe(const std::optional<WeaponChangeTicks>& held) noexcept;

private:
    bool started_ = false;
    std::uint64_t since_ = 0;
    std::uint64_t ready_ = 0;
};

// A player's deaths as its combat state shows them: a death (dead, its
// lifeTick the tick it died) sounds once. The first observation (a join, a
// player seen again, already dead or not) and a new life do not.
class DeathWatch final {
public:
    [[nodiscard]] bool Observe(bool dead, std::uint64_t lifeTick) noexcept;

private:
    bool started_ = false;
    std::uint64_t heard_ = 0;
};

} // namespace object_fps_pvp::present
