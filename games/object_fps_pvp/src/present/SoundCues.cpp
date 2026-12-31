#include "object_fps_pvp/present/SoundCues.hpp"

#include "data/JsonFields.hpp"
#include "engine/base/Assert.hpp"
#include "engine/math/scalar/Angle.hpp"
#include "engine/math/scalar/Scalar.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <initializer_list>
#include <numbers>
#include <span>
#include <stdexcept>
#include <vector>

namespace object_fps_pvp::present {

namespace Json = GYO::Engine::Json;
namespace Math = GYO::Engine::Math;

namespace {

constexpr auto CueNames = std::to_array<const char*>({"local_shot", "remote_shot", "hit_taken", "hit_confirmed", "footstep",
                                                       "landing", "door_open", "door_close", "weapon_holster", "weapon_draw",
                                                       "dry_fire", "player_death", "item_pickup", "use_begin", "use_end",
                                                       "effect_bad"});
static_assert(CueNames.size() == SoundCueCount, "a name for every cue");

constexpr std::int64_t kSettingsVersion = 8;
// Longer after what it tells, a sound tells nothing.
constexpr float kLongestDelay = 10.0F;
constexpr std::int64_t kEventSoundsVersion = 2;

float Bounded(const Json::Value& value, const float low, const float high, const char* what) {
    const auto number = static_cast<float>(data::Number(value, what));
    if (!std::isfinite(number) || number < low || number > high) throw std::runtime_error(what);
    return number;
}

// The index of a group named in the content; refused when the settings have none of that name.
std::size_t GroupNamed(const Json::ObjectView& entry, const SoundSettings& settings) {
    const auto group = FindGroup(settings, data::String(data::Member(entry, "group"), "group"));
    if (!group) throw std::runtime_error("a group is one of the sound settings' groups");
    return *group;
}

// How loud a cue is, and how far it is heard.
SoundSettings::Cue ReadLoudness(const Json::ObjectView& entry) {
    SoundSettings::Cue cue;
    cue.volume = Bounded(data::Member(entry, "volume"), 0, 4, "volumes are in [0, 4]");
    if (data::HasMember(entry, "maximum_distance")) {
        cue.maximumDistance = Bounded(data::Member(entry, "maximum_distance"), 0.01F, 100000, "the maximum distance is positive");
    }
    return cue;
}

// A cue with its clip (none: read whole, then left out, for without the groups no grouped sound is played).
// more: the members beside a cue's, which the caller reads.
std::optional<SoundSettings::Cue> ReadClipCue(const Json::ObjectView& entry, const std::string_view what, const SoundSettings& settings,
                                              const std::initializer_list<std::string_view> more = {}) {
    std::vector<std::string_view> members{"clip", "volume", "maximum_distance", "group"};
    members.insert(members.end(), more);
    data::OnlyMembers(entry, std::span<const std::string_view>(members), what);
    SoundSettings::Cue cue = ReadLoudness(entry);
    if (data::HasMember(entry, "delay_seconds")) {
        cue.delaySeconds = Bounded(data::Member(entry, "delay_seconds"), 0, kLongestDelay, "a delay is in [0, 10] seconds");
    }
    cue.clip = data::String(data::Member(entry, "clip"), "clip");
    if (cue.clip.empty()) throw std::runtime_error("a cue names its clip");
    if (!settings.groups) {
        static_cast<void>(data::String(data::Member(entry, "group"), "group"));
        return std::nullopt;
    }
    cue.group = GroupNamed(entry, settings);
    return cue;
}

// What one cue's reader makes of a member of it; what is wrong with it is told with its place.
template <class Read>
auto ReadAt(const Json::ObjectView& of, const char* member, const std::string& place, const Read& read) {
    try {
        return read(data::AsObject(data::Member(of, member), "the cue"));
    } catch (const std::exception& wrong) {
        throw std::runtime_error(place + "." + member + ": " + wrong.what());
    }
}

MonsterCues::Mood ReadMoodCues(const Json::ObjectView& mood, const std::string& what, const SoundSettings& settings) {
    data::OnlyMembers(mood, {"enter", "again"}, what);
    MonsterCues::Mood read;
    if (data::HasMember(mood, "enter")) {
        read.enter = ReadAt(mood, "enter", what, [&](const Json::ObjectView& entry) -> std::optional<MonsterCues::Enter> {
            const auto cue = ReadClipCue(entry, "the cue", settings, {"quiet_seconds"});
            const double quiet = data::HasMember(entry, "quiet_seconds") ? data::PositiveSeconds(data::Member(entry, "quiet_seconds"), "quiet_seconds") : 0.0;
            if (!cue) return std::nullopt;
            return MonsterCues::Enter{*cue, quiet};
        });
    }
    if (data::HasMember(mood, "again")) {
        read.again = ReadAt(mood, "again", what, [&](const Json::ObjectView& entry) -> std::optional<MonsterCues::Again> {
            const auto cue = ReadClipCue(entry, "the cue", settings, {"seconds", "to_seconds"});
            const double from = data::PositiveSeconds(data::Member(entry, "seconds"), "seconds");
            const double to = data::HasMember(entry, "to_seconds") ? data::PositiveSeconds(data::Member(entry, "to_seconds"), "to_seconds") : from;
            if (to < from) throw std::runtime_error("to_seconds is under its seconds");
            if (!cue) return std::nullopt;
            return MonsterCues::Again{*cue, from, to};
        });
    }
    return read;
}

// An attack of the character's file, by its name.
Json::ObjectView AttackNamed(const Json::ObjectView& character, const std::string_view name, const std::string& what) {
    if (data::HasMember(character, "attacks")) {
        const auto attacks = data::Member(character, "attacks").AsArray();
        if (!attacks) throw std::runtime_error("attacks is no array");
        for (const auto entry : *attacks) {
            const auto attack = data::AsObject(entry, "an attack");
            if (data::String(data::Member(attack, "name"), "name") == name) return attack;
        }
    }
    throw std::runtime_error(what + " is of no attack the character has");
}

bool HasMood(const Json::ObjectView& character, const std::string_view name) {
    if (!data::HasMember(character, "moods")) return false;
    const auto moods = data::Member(character, "moods").AsArray();
    if (!moods) throw std::runtime_error("moods is no array");
    for (const auto mood : *moods) {
        if (data::String(mood, "a mood") == name) return true;
    }
    return false;
}

MonsterCues ReadMonsterCues(const Json::ObjectView& character, const SoundSettings& settings) {
    const std::string what = "sounds";
    const auto monster = data::AsObject(data::Member(character, "sounds"), what);
    data::OnlyMembers(monster, {"attacks", "falls", "moods", "footsteps"}, what);
    const auto cueOf = [&](const Json::ObjectView& of, const char* member, const std::string& at) -> std::optional<SoundSettings::Cue> {
        if (!data::HasMember(of, member)) return std::nullopt;
        return ReadAt(of, member, at, [&](const Json::ObjectView& entry) { return ReadClipCue(entry, "the cue", settings); });
    };
    MonsterCues read;
    read.falls = cueOf(monster, "falls", what);
    if (data::HasMember(monster, "moods")) {
        for (const auto entry : data::AsObject(data::Member(monster, "moods"), what + ".moods")) {
            const std::string at = what + ".moods." + std::string(entry.key);
            if (!HasMood(character, entry.key)) throw std::runtime_error(at + " is of no mood the character has");
            read.moods[std::string(entry.key)] = ReadMoodCues(data::AsObject(entry.value, at), at, settings);
        }
    }
    if (data::HasMember(monster, "footsteps")) {
        read.footsteps = ReadAt(monster, "footsteps", what, [&](const Json::ObjectView& entry) -> std::optional<MonsterCues::Footsteps> {
            const auto cue = ReadClipCue(entry, "the cue", settings, {"stride_metres"});
            const float stride = data::Positive(data::Member(entry, "stride_metres"), "stride_metres");
            if (!cue) return std::nullopt;
            return MonsterCues::Footsteps{*cue, stride};
        });
    }
    if (!data::HasMember(monster, "attacks")) return read;
    for (const auto entry : data::AsObject(data::Member(monster, "attacks"), what + ".attacks")) {
        const std::string at = what + ".attacks." + std::string(entry.key);
        const auto attack = data::AsObject(entry.value, at);
        data::OnlyMembers(attack, {"begins", "strikes", "covers"}, at);
        const bool exposes = data::HasMember(AttackNamed(character, entry.key, at), "exposes");
        if (!exposes && data::HasMember(attack, "covers")) throw std::runtime_error(at + ".covers is of an attack that exposes nothing");
        read.attacks[std::string(entry.key)] = {cueOf(attack, "begins", at), cueOf(attack, "strikes", at), cueOf(attack, "covers", at)};
    }
    return read;
}

float PlanarDistance(const Math::Vec3 a, const Math::Vec3 b) noexcept {
    const float dx = b.x - a.x, dz = b.z - a.z;
    return std::sqrt(dx * dx + dz * dz);
}

} // namespace

bool IsShotCue(const SoundCue cue) noexcept { return cue == SoundCue::LocalShot || cue == SoundCue::RemoteShot; }

const char* SoundCueName(const SoundCue cue) noexcept {
    const auto index = static_cast<std::size_t>(cue);
    return index < SoundCueCount ? CueNames[index] : "unknown";
}

std::optional<SoundSettings> ParseSoundSettings(const std::string& text, std::string& error) {
    error.clear();
    try {
        const auto document = data::ParseDocument(text);
        const auto json = data::AsObject(document.Root(), "the settings");
        if (data::Integer(data::Member(json, "version"), "version") != kSettingsVersion) throw std::runtime_error("unsupported version");
        // Version 2's section, moved to the weapon's event sounds: a file
        // still carrying it would sound nothing it names.
        if (data::HasMember(json, "animation_events"))
            throw std::runtime_error("animation event sounds are the weapon's event sounds, not animation_events");
        data::OnlyMembers(json, {"version", "groups", "cues", "spatial", "footsteps"}, "the settings");
        SoundSettings settings;
        // What is not written is left out (not played); what is written is read whole.
        const auto section = [&](const char* name) -> std::optional<Json::ObjectView> {
            if (data::HasMember(json, name)) return data::AsObject(data::Member(json, name), name);
            return std::nullopt;
        };
        if (const auto groups = section("groups")) {
            settings.groups.emplace();
            for (const auto group : *groups) {
                if (group.key.empty()) throw std::runtime_error("a group has a name");
                settings.groups->push_back({std::string(group.key), Bounded(group.value, 0, 1, "group coefficients are in [0, 1]")});
            }
        }
        const auto cues = section("cues");
        if (cues) {
            for (const auto entry : *cues) {
                if (std::find(CueNames.begin(), CueNames.end(), entry.key) == CueNames.end())
                    throw std::runtime_error("cues: unknown cue " + std::string(entry.key));
            }
        }
        for (std::size_t i = 0; i < SoundCueCount; ++i) {
            if (!cues || !data::HasMember(*cues, CueNames[i])) continue;
            const auto entry = data::AsObject(data::Member(*cues, CueNames[i]), CueNames[i]);
            // A shot sounds its weapon's shot sound (the weapon's event sounds): its cue is only how loud and how far.
            if (!IsShotCue(static_cast<SoundCue>(i))) {
                settings.cues[i] = ReadClipCue(entry, CueNames[i], settings, {"delay_seconds"});
                continue;
            }
            if (data::HasMember(entry, "clip") || data::HasMember(entry, "group") || data::HasMember(entry, "delay_seconds"))
                throw std::runtime_error("a shot cue's clip, group and start are its weapon's shot sound's");
            data::OnlyMembers(entry, {"volume", "maximum_distance"}, CueNames[i]);
            settings.cues[i] = ReadLoudness(entry);
        }
        if (const auto spatial = section("spatial")) {
            settings.spatial = SoundSettings::Spatial{
                .referenceDistance = Bounded(data::Member(*spatial, "reference_distance"), 0.01F, 1000, "the reference distance is positive"),
                .minimumGain = Bounded(data::Member(*spatial, "minimum_gain"), 0, 1, "the minimum gain is in [0, 1]"),
                .occludedGain = Bounded(data::Member(*spatial, "occluded_gain"), 0, 1, "the occluded gain is in [0, 1]")};
        }
        if (const auto footsteps = section("footsteps")) {
            settings.footsteps = SoundSettings::Footsteps{
                .strideDistance = Bounded(data::Member(*footsteps, "stride_distance"), 0.01F, 100, "the stride is positive"),
                .teleportDistance = Bounded(data::Member(*footsteps, "teleport_distance"), 0.01F, 1000, "the teleport distance is positive")};
        }
        return settings;
    } catch (const std::exception& failure) {
        error = std::string("sound settings: ") + failure.what();
        return std::nullopt;
    }
}

std::optional<MonsterCues> ParseMonsterCues(const std::string& text, const SoundSettings& settings, std::string& error) {
    error.clear();
    try {
        const auto document = data::ParseDocument(text);
        const auto json = data::AsObject(document.Root(), "the character");
        if (!data::HasMember(json, "sounds")) return MonsterCues{};
        return ReadMonsterCues(json, settings);
    } catch (const std::exception& failure) {
        error = failure.what();
        return std::nullopt;
    }
}

std::vector<std::string> ClipsOf(const MonsterCues& cues) {
    std::vector<std::string> clips;
    const auto add = [&clips](const std::optional<SoundSettings::Cue>& cue) {
        if (cue) clips.push_back(cue->clip);
    };
    for (const auto& [name, attack] : cues.attacks) {
        add(attack.begins);
        add(attack.strikes);
        add(attack.covers);
    }
    add(cues.falls);
    for (const auto& [name, mood] : cues.moods) {
        if (mood.enter) add(mood.enter->cue);
        if (mood.again) add(mood.again->cue);
    }
    if (cues.footsteps) add(cues.footsteps->cue);
    return clips;
}

std::optional<EventSound> ParseEventSound(const std::string& text, const std::string_view event, const SoundSettings& settings,
                                         std::string& error) {
    error.clear();
    try {
        const auto document = data::ParseDocument(text);
        const auto json = data::AsObject(document.Root(), "the event sounds");
        if (data::Integer(data::Member(json, "version"), "version") != kEventSoundsVersion) throw std::runtime_error("unsupported version");
        const auto entry = data::AsObject(data::Member(data::AsObject(data::Member(json, "events"), "events"), event), event);
        EventSound sound;
        sound.clip = data::String(data::Member(entry, "sound_asset_id"), "sound_asset_id");
        if (sound.clip.empty()) throw std::runtime_error("an event names its clip");
        if (data::HasMember(entry, "sync_seconds")) {
            sound.syncSeconds = Bounded(data::Member(entry, "sync_seconds"), 0, std::numeric_limits<float>::max(), "the sync is not negative");
        }
        sound.gain = Bounded(data::Member(entry, "gain"), 0, 4, "gains are in [0, 4]");
        sound.group = GroupNamed(entry, settings);
        return sound;
    } catch (const std::exception& failure) {
        error = std::string("event sounds: ") + failure.what();
        return std::nullopt;
    }
}

std::uint32_t ClipFrameAt(const EventSound& sound, const double secondsSinceEvent, const std::uint32_t framesPerSecond) noexcept {
    const double frames = std::round((static_cast<double>(sound.syncSeconds) + secondsSinceEvent) * framesPerSecond);
    if (!(frames > 0.0)) return 0;
    return frames >= static_cast<double>(std::numeric_limits<std::uint32_t>::max()) ? std::numeric_limits<std::uint32_t>::max()
                                                                                     : static_cast<std::uint32_t>(frames);
}

std::optional<SoundStart> StartOf(const EventSound& sound, const double secondsSinceEvent, const double lookaheadSeconds,
                                  const std::uint32_t framesPerSecond) noexcept {
    const double untilStart = -static_cast<double>(sound.syncSeconds) - secondsSinceEvent;
    if (untilStart > lookaheadSeconds) return std::nullopt;
    if (untilStart > 0.0) return SoundStart{untilStart, 0};
    return SoundStart{0.0, ClipFrameAt(sound, secondsSinceEvent, framesPerSecond)};
}

std::vector<std::string> LeftOut(const SoundSettings& settings) {
    std::vector<std::string> left;
    // Without the groups no cue is played, written or not: told once, not cue by cue.
    if (!settings.groups) {
        left.emplace_back("the groups section (no sound with a group is played)");
    } else {
        for (std::size_t i = 0; i < SoundCueCount; ++i) {
            if (!settings.cues[i]) left.push_back(std::string("the cue ") + CueNames[i] + " (it is not played)");
        }
    }
    if (!settings.spatial) left.emplace_back("the spatial section (no cue is heard from a position)");
    if (!settings.footsteps) left.emplace_back("the footstep section (no footstep or landing is played)");
    return left;
}

StereoGains CentredGains(const float volume) noexcept { return {volume, volume}; }

StereoGains Scaled(const StereoGains gains, const float gain) noexcept {
    return {Math::Min(4.0F, gains.left * gain), Math::Min(4.0F, gains.right * gain)};
}

std::optional<std::size_t> FindGroup(const SoundSettings& settings, const std::string_view name) noexcept {
    if (!settings.groups) return std::nullopt;
    for (std::size_t i = 0; i < settings.groups->size(); ++i) {
        if ((*settings.groups)[i].name == name) return i;
    }
    return std::nullopt;
}

StereoGains Grouped(const StereoGains gains, const std::size_t group, const SoundSettings& settings) noexcept {
    GYO_ASSERT(settings.groups && group < settings.groups->size() && "the group's index FindGroup gave");
    const float coefficient = (*settings.groups)[group].coefficient;
    return {gains.left * coefficient, gains.right * coefficient};
}

StereoGains SpatialGains(const Math::Vec3 listener, const float listenerYaw, const Math::Vec3 source,
                         const float volume, const SoundSettings::Spatial& spatial) noexcept {
    const float dx = source.x - listener.x, dz = source.z - listener.z;
    const float distance = std::sqrt(dx * dx + dz * dz + (source.y - listener.y) * (source.y - listener.y));
    const float falloff = Math::Max(spatial.minimumGain,
        distance <= spatial.referenceDistance ? 1.0F : spatial.referenceDistance / distance);
    // At the listener, or straight above or below, the cue is centred.
    float pan = 0;
    if (dx * dx + dz * dz > 1e-6F) pan = std::sin(Math::WrapRadians(std::atan2(dx, dz) - listenerYaw));
    // Constant power: left = cos, right = sin of (pan + 1) * pi / 4, equal at the centre.
    const float angle = (pan + 1.0F) * std::numbers::pi_v<float> * 0.25F;
    const float scale = volume * falloff * std::numbers::sqrt2_v<float>;
    // Straight to the right the angle rounds to just above pi / 2, whose cosine is just below 0: no gain the mixer takes.
    const auto within = [](const float gain) { return Math::Max(0.0F, Math::Min(4.0F, gain)); };
    return {within(scale * std::cos(angle)), within(scale * std::sin(angle))};
}

std::optional<StereoGains> HeardGains(const SoundCue cue, const Math::Vec3 listener, const float listenerYaw,
                                      const Math::Vec3 source, const bool occluded, const SoundSettings& settings) noexcept {
    const std::optional<SoundSettings::Cue>& c = settings.cues[static_cast<std::size_t>(cue)];
    return c ? HeardGains(*c, listener, listenerYaw, source, occluded, settings) : std::nullopt;
}

std::optional<StereoGains> HeardGains(const SoundSettings::Cue& cue, const Math::Vec3 listener, const float listenerYaw,
                                      const Math::Vec3 source, const bool occluded, const SoundSettings& settings) noexcept {
    if (!settings.spatial) return std::nullopt;
    if (Math::Distance(listener, source) > cue.maximumDistance) return std::nullopt;
    StereoGains gains = SpatialGains(listener, listenerYaw, source, cue.volume, *settings.spatial);
    if (occluded) {
        gains.left *= settings.spatial->occludedGain;
        gains.right *= settings.spatial->occludedGain;
    }
    return gains;
}

bool StrideTracker::Jumps(const Math::Vec3 position, const float teleportDistance) const noexcept {
    return !last_ || PlanarDistance(*last_, position) > teleportDistance;
}

void StrideTracker::Restart(const Math::Vec3 position) noexcept {
    last_ = position;
    travelled_ = 0;
}

bool StrideTracker::Walk(const Math::Vec3 position, const float strideDistance, const float teleportDistance) noexcept {
    if (Jumps(position, teleportDistance)) {
        Restart(position);
        return false;
    }
    travelled_ += PlanarDistance(*last_, position);
    last_ = position;
    if (travelled_ < strideDistance) return false;
    travelled_ = std::fmod(travelled_, strideDistance);
    return true;
}

FootstepTracker::Step FootstepTracker::Observe(const Math::Vec3 position, const bool grounded, const bool crouched,
                                               const std::uint64_t lifeGeneration,
                                               const std::optional<SoundSettings::Footsteps>& tuning) noexcept {
    if (!tuning) return Step::None;
    const bool begins = life_ != lifeGeneration || strides_.Jumps(position, tuning->teleportDistance);
    const bool landed = grounded && !grounded_;
    life_ = lifeGeneration;
    grounded_ = grounded;
    if (begins || landed || (grounded && crouched)) {
        strides_.Restart(position);
        return landed && !begins ? Step::Landing : Step::None;
    }
    if (!grounded) {
        strides_.Carry(position);
        return Step::None;
    }
    return strides_.Walk(position, tuning->strideDistance, tuning->teleportDistance) ? Step::Footstep : Step::None;
}

bool RecordWatch::Observe(const std::uint64_t tick) noexcept {
    if (!last_) {
        last_ = tick;
        return false;
    }
    if (tick <= *last_) return false;
    last_ = tick;
    return true;
}

PlayerSoundWatch::Cues PlayerSoundWatch::Observe(const PlayerSoundState& state) noexcept {
    const auto at = [](const SoundCue cue) { return static_cast<std::size_t>(cue); };
    Cues cues;
    if (state.held) {
        cues[at(SoundCue::WeaponHolster)] = holster_.Observe(state.held->changing ? state.held->since : 0);
        cues[at(SoundCue::WeaponDraw)] = draw_.Observe(state.held->readyTick);
    }
    cues[at(SoundCue::DryFire)] = dry_.Observe(state.dryTick);
    cues[at(SoundCue::PlayerDeath)] = death_.Observe(state.dead ? state.lifeTick : 0);
    if (state.pickupTick) cues[at(SoundCue::ItemPickup)] = pickup_.Observe(*state.pickupTick);
    if (state.use) {
        cues[at(SoundCue::UseBegin)] = use_.Observe(state.use->start);
        const bool gone = using_.end != 0 && state.use->start != using_.start;
        cues[at(SoundCue::UseEnd)] = gone && state.tick >= using_.end;
        using_ = *state.use;
    }
    return cues;
}

} // namespace object_fps_pvp::present
