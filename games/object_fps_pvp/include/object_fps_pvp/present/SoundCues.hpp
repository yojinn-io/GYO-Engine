#pragma once

#include "object_fps_pvp/data/Ambience.hpp"
#include "object_fps_pvp/data/Refusal.hpp"
#include "object_fps_pvp/present/HitFeedback.hpp"
#include "engine/math/linear/Vec3.hpp"

#include <array>
#include <bitset>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace object_fps_pvp::present {

// When this game makes a sound, and how loud on each side. Presentation only:
// it reads the game state, never changes it, and knows nothing of how sound is
// mixed or played.

enum class SoundCue : std::uint8_t {
    LocalShot, RemoteShot, HitTaken, HitConfirmed, Footstep, Landing, DoorOpen, DoorClose,
    WeaponHolster, WeaponDraw, DryFire, PlayerDeath, ItemPickup
};
inline constexpr std::size_t SoundCueCount = 13;

// audio/sfx.json (version 7: the shot cues without a clip or a group): the clip
// each cue plays, its volume and group, how far a spatial cue carries, and the
// spatial and footstep tuning. Content, so it is edited without code. The sounds
// of animation events and of shots are the weapon's own data, not here (its
// event sounds); they name a group of these settings too. The shot cues
// (IsShotCue) are how loud and how far a shot is heard: their clip is empty and
// their group unused (a clip or a group written there is refused). What the file
// does not write is not played (a cue, the groups, the spatial, the footstep or
// the ambience section); what it writes is complete and in range.
struct SoundSettings final {
    struct Cue final {
        std::string clip; // an asset id of type sound (empty: a shot cue)
        float volume{};   // 0 to 4
        // A spatial cue farther than this from the listener is not played
        // (maximum_distance; absent: heard at any distance).
        float maximumDistance = std::numeric_limits<float>::infinity();
        std::size_t group{}; // its group: an index into groups
    };
    // By SoundCue; none: the content does not write it, and it is not played.
    std::array<std::optional<Cue>, SoundCueCount> cues{};
    // The volume groups: each sound names one, and is sent at its gains times
    // the group's coefficient. A name read from the content is turned into
    // the group's index as it is read (FindGroup), and a name that is not
    // there is refused then.
    struct Group final {
        std::string name;
        float coefficient{}; // 0 to 1
    };
    // None: the content does not write its groups, and no sound with a group
    // is played (every cue but the shot cues, and every event sound, has one).
    std::optional<std::vector<Group>> groups;
    struct Spatial final {
        // Spatial cues are full volume within the reference distance, then fall
        // off as reference / distance, never below the minimum gain.
        float referenceDistance{};
        float minimumGain{};
        // A spatial cue the map stands between it and the listener sounds at this
        // fraction of its gain (occluded_gain, 0 to 1): gain only, no filter.
        float occludedGain{};
    };
    // None: no cue is heard from a position (only those at the centre play).
    std::optional<Spatial> spatial;
    struct Footsteps final {
        // Planar distance between two footsteps while grounded, and the planar jump
        // beyond which a position change is a teleport (respawn, correction), not a step.
        float strideDistance{};
        float teleportDistance{};
    };
    // None: no footstep or landing.
    std::optional<Footsteps> footsteps;
    struct Ambience final {
        float volume{};       // 0 to 1, on every place's own
        double fadeSeconds{}; // how long one takes to go, and the next to be as loud as it is
        // The title screen's and that of the pages up to the departure (menu; none: silent). A map's is in its file.
        std::optional<data::Ambience> menu;
        // How many of a map's placed sounds play at once (placed_voices; none: kPlacedVoices). The mixer's voices are the
        // shots' and the steps' too, and each of these keeps its own for as long as it is heard.
        std::optional<std::uint32_t> placedVoices{};
    };
    static constexpr std::uint32_t kPlacedVoices = 8;
    // None: no place has any.
    std::optional<Ambience> ambience;
};

inline constexpr const char* kSoundSettingsFile = "audio/sfx.json"; // from the content's root
// Refuses an unknown member of the file, wherever in it (a misspelt name is not
// taken for one left out).
[[nodiscard]] std::optional<SoundSettings> ParseSoundSettings(const std::string& text, std::string& error);
// The same, saying which member is wrong.
[[nodiscard]] std::optional<SoundSettings> ParseSoundSettings(const std::string& text, data::Refusal& refusal);
// What the settings leave out, one phrase each (the cue or the section, and what
// is then not played), for the caller to tell: none when every cue and section is there.
[[nodiscard]] std::vector<std::string> LeftOut(const SoundSettings& settings);

// What the monsters of a character sound like where they are (its character.json's sounds; pvp-boss declaration 6.1).
// One not written is silent.
struct MonsterCues final {
    // Of an attack (by its name): as it begins, as it strikes, and as the part it exposes is covered again.
    struct Attack final {
        std::optional<SoundSettings::Cue> begins, strikes, covers;
    };
    std::map<std::string, Attack, std::less<>> attacks;
    // As one is dead.
    std::optional<SoundSettings::Cue> falls;
    // Of a mood (by its name, one of the character's moods: sim/Moods.hpp).
    struct Enter final {
        SoundSettings::Cue cue;
        // How long after it sounded it does not sound again.
        double quietSeconds = 0.0;
    };
    struct Again final {
        SoundSettings::Cue cue;
        // Between two of them, as long as from the one to the other.
        double seconds = 0.0;
        double toSeconds = 0.0;
    };
    struct Mood final {
        std::optional<Enter> enter;  // once, as it comes to the mood
        std::optional<Again> again;  // while it is in it
    };
    std::map<std::string, Mood, std::less<>> moods;
    // Where it walks.
    struct Footsteps final {
        SoundSettings::Cue cue;
        // The way over the ground between two of them.
        float strideMetres = 0.0F;
    };
    std::optional<Footsteps> footsteps;
};
// Reads the sounds of a character.json's text (none written: nothing sounds); its other members are character::ParseCharacter's.
// { "attacks": { "<name>": { "begins", "strikes", "covers" } }, "falls", "moods": { "<name>": { "enter", "again" } },
// "footsteps" }, each left out or a cue as sfx.json's; beside it an enter may have quiet_seconds, an again has seconds and may
// have to_seconds (left out: always as long), the footsteps have stride_metres. nullopt with error: a member unknown, a cue
// sfx.json could not have, seconds or a stride not positive, to_seconds under seconds, sounds of an attack or a mood the
// character has not, or a covers of an attack that exposes nothing (each would never sound). Settings without groups: the cues
// are read, and none is kept.
[[nodiscard]] std::optional<MonsterCues> ParseMonsterCues(const std::string& text, const SoundSettings& settings, std::string& error);
// The clips they name, for whoever loads them.
[[nodiscard]] std::vector<std::string> ClipsOf(const MonsterCues& cues);

// LocalShot and RemoteShot: their sound is the shooter's weapon's.
[[nodiscard]] bool IsShotCue(SoundCue cue) noexcept;

// The sound one animation event plays, from a weapon's event sounds
// (viewmodel.event_sounds.json, version 2): its clip (an asset id of type
// sound), its sync point (where in the clip the event is heard; 0 when none is
// written: the clip's start), its gain and its group. Its sync point is heard
// at its event: it starts that much before the event (StartOf), and a play
// that starts later (a shot's, at its shot; a reload's seen after that time)
// starts that far into its clip (ClipFrameAt).
struct EventSound final {
    std::string clip;
    float syncSeconds{};
    float gain{};
    std::size_t group{}; // an index into the settings' groups
    friend bool operator==(const EventSound&, const EventSound&) = default;
};
// The sound of the event named in the event sounds' text; nullopt with error
// when the text is not version 2, has no such event, its clip is empty, its
// gain is not in [0, 4], its sync (optional) is negative, or it names a group
// the settings do not have.
[[nodiscard]] std::optional<EventSound> ParseEventSound(const std::string& text, std::string_view event,
                                                       const SoundSettings& settings, std::string& error);
// The frame of a sound's clip heard secondsSinceEvent after its event (its
// sync point at the event), at framesPerSecond (the nearest frame): where a
// play that starts then begins. Before the clip's start (or not a number): 0;
// past the largest frame: the largest.
[[nodiscard]] std::uint32_t ClipFrameAt(const EventSound& sound, double secondsSinceEvent, std::uint32_t framesPerSecond) noexcept;
// A play of an event's sound, as it is sent: delaySeconds from now, from
// clipFrame of its clip.
struct SoundStart final {
    double delaySeconds{};
    std::uint32_t clipFrame{};
    friend bool operator==(const SoundStart&, const SoundStart&) = default;
};
// The play of an event's sound seen secondsSinceEvent after its event
// (negative: before it), whose start (its sync before the event) is ahead by at
// most lookaheadSeconds (the time until it is seen again): sent that much later
// from its clip's start; one whose start has passed is sent now, that far into
// its clip (ClipFrameAt). Further ahead: nullopt (not yet).
[[nodiscard]] std::optional<SoundStart> StartOf(const EventSound& sound, double secondsSinceEvent, double lookaheadSeconds,
                                                std::uint32_t framesPerSecond) noexcept;
[[nodiscard]] const char* SoundCueName(SoundCue cue) noexcept;

struct StereoGains final {
    float left{}, right{};
};

// A non-spatial cue: the volume on both sides.
[[nodiscard]] StereoGains CentredGains(float volume) noexcept;
// Gains times a sound's own gain (a weapon's shot sound on its cue's gains): each side at most 4, as a heard cue's.
[[nodiscard]] StereoGains Scaled(StereoGains gains, float gain) noexcept;
// The index of the group of this name, if the settings have one.
[[nodiscard]] std::optional<std::size_t> FindGroup(const SoundSettings& settings, std::string_view name) noexcept;
// What a sound of a group is sent at: its gains times the group's coefficient.
// group is an index into the settings' groups (one FindGroup gave).
[[nodiscard]] StereoGains Grouped(StereoGains gains, std::size_t group, const SoundSettings& settings) noexcept;
// Which side of the listener a place is on, from -1 (straight to the left) to 1:
// by the bearing relative to the listener's yaw (yaw turns +Z toward +X, as in
// HitFeedback). At the listener, or straight above or below, 0.
[[nodiscard]] float PanOf(GYO::Engine::Math::Vec3 listener, float listenerYaw, GYO::Engine::Math::Vec3 source) noexcept;
// A volume panned with constant power (at 0 it is the volume on both sides).
[[nodiscard]] StereoGains PannedGains(float pan, float volume) noexcept;
// A cue at a world position heard from the listener: panned, with the spatial
// settings' distance falloff.
[[nodiscard]] StereoGains SpatialGains(GYO::Engine::Math::Vec3 listener, float listenerYaw,
                                       GYO::Engine::Math::Vec3 source, float volume,
                                       const SoundSettings::Spatial& spatial) noexcept;
// One spatial cue as the listener hears it: nullopt when the settings have no
// such cue or no spatial section, or beyond the cue's maximum distance (not
// played); else SpatialGains at the cue's volume, times the occluded gain when
// the map stands between them (occluded: the caller's query of the map).
[[nodiscard]] std::optional<StereoGains> HeardGains(SoundCue cue, GYO::Engine::Math::Vec3 listener, float listenerYaw,
                                                    GYO::Engine::Math::Vec3 source, bool occluded,
                                                    const SoundSettings& settings) noexcept;
// ... of a cue that is not one of SoundCue's.
[[nodiscard]] std::optional<StereoGains> HeardGains(const SoundSettings::Cue& cue, GYO::Engine::Math::Vec3 listener, float listenerYaw,
                                                    GYO::Engine::Math::Vec3 source, bool occluded,
                                                    const SoundSettings& settings) noexcept;

// Whether a hit the local player took sounds: a new hit does, also the one
// that kills (unlike the flash, which death suppresses); the first state of a
// life (a join or a respawn carrying old hits) never does.
[[nodiscard]] constexpr bool HitTakenSounds(const HitFeedbackOutcome outcome) noexcept {
    return outcome == HitFeedbackOutcome::Played || outcome == HitFeedbackOutcome::SuppressedDead;
}

// How far a body walks: a step for every stride it covers over the ground. A
// teleport (and its first place) begins the count again.
class StrideTracker final {
public:
    // Whether being at position now begins the count again.
    [[nodiscard]] bool Jumps(GYO::Engine::Math::Vec3 position, float teleportDistance) const noexcept;
    // Counts from there.
    void Restart(GYO::Engine::Math::Vec3 position) noexcept;
    // It is there without having walked: what it had covered stays.
    void Carry(GYO::Engine::Math::Vec3 position) noexcept { last_ = position; }
    // It walked there: whether it takes a step now.
    [[nodiscard]] bool Walk(GYO::Engine::Math::Vec3 position, float strideDistance, float teleportDistance) noexcept;

private:
    // nullopt: nowhere yet.
    std::optional<GYO::Engine::Math::Vec3> last_;
    float travelled_{};
};

// Footsteps of one presented body: a step for every stride of planar distance
// covered while grounded and standing (a crouched walk is silent, and the
// distance it covers does not count toward the next step), and a landing when
// it touches the ground again. A teleport, a new life or losing the body
// restarts it without a sound. Without a tuning (settings without footsteps) it never steps.
class FootstepTracker final {
public:
    enum class Step : std::uint8_t { None, Footstep, Landing };
    void Reset() noexcept { *this = {}; }
    [[nodiscard]] Step Observe(GYO::Engine::Math::Vec3 position, bool grounded, bool crouched, std::uint64_t lifeGeneration,
                               const std::optional<SoundSettings::Footsteps>& tuning) noexcept;

private:
    StrideTracker strides_;
    bool grounded_{};
    std::uint64_t life_{};
};

// A record a player's state keeps of something it does again and again (a tick,
// larger each time). The first observation is only where it stands (what
// happened before was not heard here); a larger tick after it sounds once.
class RecordWatch final {
public:
    [[nodiscard]] bool Observe(std::uint64_t tick) noexcept;

private:
    std::optional<std::uint64_t> last_;
};

// A player's change of weapons as its picture shows it, while it holds a
// weapon: the tick the change began and whether one is under way (putting the
// weapon in hand away), and the tick the weapon in hand is ready (set when one
// is taken out; a new life sets it back to 0).
struct WeaponChangeTicks final {
    std::uint64_t since = 0;
    bool changing = false;
    std::uint64_t readyTick = 0;
};

// What of a player's state the sound fill's cues follow.
struct PlayerSoundState final {
    std::optional<WeaponChangeTicks> held; // none: it holds no weapon
    std::uint64_t dryTick = 0;             // its last empty click
    bool dead = false;
    std::uint64_t lifeTick = 0;            // dead: the tick it died
    std::optional<std::uint64_t> pickupTick; // its last pickup (none: not known yet)
};

// The sound fill's cues of one player: putting a weapon away when a change
// begins, taking one out when its ready tick moves on, an empty click, a
// death, a pickup. Each follows a tick of the state with a RecordWatch; the
// weapon's only while it holds one (with nothing in hand there is nothing to
// put away, and the first observation that holds one is where it stands).
class PlayerSoundWatch final {
public:
    using Cues = std::bitset<SoundCueCount>; // indexed by SoundCue
    [[nodiscard]] Cues Observe(const PlayerSoundState& state) noexcept;

private:
    RecordWatch holster_, draw_, dry_, death_, pickup_;
};

} // namespace object_fps_pvp::present
