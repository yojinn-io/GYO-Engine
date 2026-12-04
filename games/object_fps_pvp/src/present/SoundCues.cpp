#include "object_fps_pvp/present/SoundCues.hpp"

#include "data/JsonFields.hpp"
#include "engine/math/scalar/Angle.hpp"
#include "engine/math/scalar/Scalar.hpp"

#include <cmath>
#include <numbers>
#include <stdexcept>

namespace object_fps_pvp::present {

namespace Json = GYO::Engine::Json;
namespace Math = GYO::Engine::Math;

namespace {

constexpr const char* CueNames[SoundCueCount] = {"local_shot", "remote_shot", "hit_taken", "hit_confirmed", "footstep",
                                                 "landing", "door_open", "door_close", "weapon_holster", "weapon_draw",
                                                 "dry_fire", "player_death", "item_pickup"};

float Bounded(const Json::Value& value, const float low, const float high, const char* what) {
    const auto number = static_cast<float>(data::Number(value, what));
    if (!std::isfinite(number) || number < low || number > high) throw std::runtime_error(what);
    return number;
}

float PlanarDistance(const Math::Vec3 a, const Math::Vec3 b) noexcept {
    const float dx = b.x - a.x, dz = b.z - a.z;
    return std::sqrt(dx * dx + dz * dz);
}

} // namespace

const char* SoundCueName(const SoundCue cue) noexcept {
    const auto index = static_cast<std::size_t>(cue);
    return index < SoundCueCount ? CueNames[index] : "unknown";
}

std::optional<SoundSettings> ParseSoundSettings(const std::string& text, std::string& error) {
    error.clear();
    try {
        const auto document = data::ParseDocument(text);
        const auto json = data::AsObject(document.Root(), "the settings");
        if (data::Integer(data::Member(json, "version"), "version") != 6) throw std::runtime_error("unsupported version");
        SoundSettings settings;
        for (const auto group : data::AsObject(data::Member(json, "groups"), "groups")) {
            if (group.key.empty()) throw std::runtime_error("a group has a name");
            settings.groups[std::string(group.key)] = Bounded(group.value, 0, 1, "group coefficients are in [0, 1]");
        }
        const auto cues = data::AsObject(data::Member(json, "cues"), "cues");
        for (std::size_t i = 0; i < SoundCueCount; ++i) {
            const auto cue = data::AsObject(data::Member(cues, CueNames[i]), CueNames[i]);
            settings.cues[i].clip = data::String(data::Member(cue, "clip"), "clip");
            if (settings.cues[i].clip.empty()) throw std::runtime_error("a cue names its clip");
            settings.cues[i].volume = Bounded(data::Member(cue, "volume"), 0, 4, "volumes are in [0, 4]");
            if (data::HasMember(cue, "maximum_distance")) {
                settings.cues[i].maximumDistance =
                    Bounded(data::Member(cue, "maximum_distance"), 0.01F, 100000, "the maximum distance is positive");
            }
            settings.cues[i].group = data::String(data::Member(cue, "group"), "group");
            if (!HasGroup(settings, settings.cues[i].group)) throw std::runtime_error("a cue's group is one of groups");
        }
        const auto spatial = data::AsObject(data::Member(json, "spatial"), "spatial");
        settings.referenceDistance =
            Bounded(data::Member(spatial, "reference_distance"), 0.01F, 1000, "the reference distance is positive");
        settings.minimumGain = Bounded(data::Member(spatial, "minimum_gain"), 0, 1, "the minimum gain is in [0, 1]");
        settings.occludedGain = Bounded(data::Member(spatial, "occluded_gain"), 0, 1, "the occluded gain is in [0, 1]");
        const auto footsteps = data::AsObject(data::Member(json, "footsteps"), "footsteps");
        settings.strideDistance = Bounded(data::Member(footsteps, "stride_distance"), 0.01F, 100, "the stride is positive");
        settings.teleportDistance =
            Bounded(data::Member(footsteps, "teleport_distance"), 0.01F, 1000, "the teleport distance is positive");
        // Version 2's section, moved to the weapon's event sounds: a file
        // still carrying it would sound nothing it names.
        if (data::HasMember(json, "animation_events"))
            throw std::runtime_error("animation event sounds are the weapon's event sounds, not animation_events");
        return settings;
    } catch (const std::exception& failure) {
        error = std::string("sound settings: ") + failure.what();
        return std::nullopt;
    }
}

std::optional<EventSound> ParseEventSound(const std::string& text, const std::string_view event, const SoundSettings& settings,
                                         std::string& error) {
    error.clear();
    try {
        const auto document = data::ParseDocument(text);
        const auto json = data::AsObject(document.Root(), "the event sounds");
        if (data::Integer(data::Member(json, "version"), "version") != 2) throw std::runtime_error("unsupported version");
        const auto entry = data::AsObject(data::Member(data::AsObject(data::Member(json, "events"), "events"), event), event);
        EventSound sound;
        sound.clip = data::String(data::Member(entry, "sound_asset_id"), "sound_asset_id");
        sound.syncSeconds = static_cast<float>(data::Number(data::Member(entry, "sync_seconds"), "sync_seconds"));
        sound.gain = static_cast<float>(data::Number(data::Member(entry, "gain"), "gain"));
        sound.group = data::String(data::Member(entry, "group"), "group");
        if (!HasGroup(settings, sound.group)) throw std::runtime_error("an event's group is one of the sound settings' groups");
        return sound;
    } catch (const std::exception& failure) {
        error = std::string("event sounds: ") + failure.what();
        return std::nullopt;
    }
}

StereoGains CentredGains(const float volume) noexcept { return {volume, volume}; }

bool HasGroup(const SoundSettings& settings, const std::string_view group) noexcept { return settings.groups.contains(group); }

StereoGains Grouped(const StereoGains gains, const std::string_view group, const SoundSettings& settings) noexcept {
    const auto found = settings.groups.find(group);
    if (found == settings.groups.end()) return {};
    return {gains.left * found->second, gains.right * found->second};
}

StereoGains SpatialGains(const Math::Vec3 listener, const float listenerYaw, const Math::Vec3 source,
                         const float volume, const SoundSettings& settings) noexcept {
    const float dx = source.x - listener.x, dz = source.z - listener.z;
    const float distance = std::sqrt(dx * dx + dz * dz + (source.y - listener.y) * (source.y - listener.y));
    const float falloff = Math::Max(settings.minimumGain,
        distance <= settings.referenceDistance ? 1.0F : settings.referenceDistance / distance);
    // At the listener, or straight above or below, the cue is centred.
    float pan = 0;
    if (dx * dx + dz * dz > 1e-6F) pan = std::sin(Math::WrapRadians(std::atan2(dx, dz) - listenerYaw));
    // Constant power: left = cos, right = sin of (pan + 1) * pi / 4, equal at the centre.
    const float angle = (pan + 1.0F) * std::numbers::pi_v<float> * 0.25F;
    const float scale = volume * falloff * std::numbers::sqrt2_v<float>;
    return {Math::Min(4.0F, scale * std::cos(angle)), Math::Min(4.0F, scale * std::sin(angle))};
}

std::optional<StereoGains> HeardGains(const SoundCue cue, const Math::Vec3 listener, const float listenerYaw,
                                      const Math::Vec3 source, const bool occluded, const SoundSettings& settings) noexcept {
    const SoundSettings::Cue& c = settings.cues[static_cast<std::size_t>(cue)];
    if (Math::Distance(listener, source) > c.maximumDistance) return std::nullopt;
    StereoGains gains = SpatialGains(listener, listenerYaw, source, c.volume, settings);
    if (occluded) {
        gains.left *= settings.occludedGain;
        gains.right *= settings.occludedGain;
    }
    return gains;
}

FootstepTracker::Step FootstepTracker::Observe(const Math::Vec3 position, const bool grounded, const bool crouched,
                                               const std::uint64_t lifeGeneration,
                                               const SoundSettings& settings) noexcept {
    if (!started_ || life_ != lifeGeneration || PlanarDistance(last_, position) > settings.teleportDistance) {
        started_ = true;
        life_ = lifeGeneration;
        last_ = position;
        grounded_ = grounded;
        travelled_ = 0;
        return Step::None;
    }
    const float moved = PlanarDistance(last_, position);
    last_ = position;
    const bool landed = grounded && !grounded_;
    grounded_ = grounded;
    if (landed) {
        travelled_ = 0;
        return Step::Landing;
    }
    if (!grounded) return Step::None;
    if (crouched) {
        travelled_ = 0;
        return Step::None;
    }
    travelled_ += moved;
    if (travelled_ < settings.strideDistance) return Step::None;
    travelled_ = std::fmod(travelled_, settings.strideDistance);
    return Step::Footstep;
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

WeaponChangeWatch::Sounds WeaponChangeWatch::Observe(const std::optional<WeaponChangeTicks>& held) noexcept {
    Sounds sounds;
    if (!started_) {
        started_ = true;
        if (held) {
            since_ = held->since;
            ready_ = held->readyTick;
        }
        return sounds;
    }
    if (!held) return sounds;
    if (held->changing && held->since > since_) {
        since_ = held->since;
        sounds.holster = true;
    }
    if (held->readyTick > ready_) {
        ready_ = held->readyTick;
        sounds.draw = true;
    }
    return sounds;
}

bool DeathWatch::Observe(const bool dead, const std::uint64_t lifeTick) noexcept {
    if (!started_) {
        started_ = true;
        heard_ = dead ? lifeTick : 0;
        return false;
    }
    if (!dead || lifeTick <= heard_) return false;
    heard_ = lifeTick;
    return true;
}

} // namespace object_fps_pvp::present
