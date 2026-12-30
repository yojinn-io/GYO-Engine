#include "object_fps_pvp/sim/PlayerAnimation.hpp"

#include "RoleClipsJson.hpp"
#include "data/JsonFields.hpp"

#include "engine/base/Assert.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace object_fps_pvp::sim {

namespace Json = GYO::Engine::Json;
namespace Math = GYO::Engine::Math;

namespace {

double Positive(const Json::ObjectView& object, const std::string_view key) {
    const double value = data::Number(data::Member(object, key), key);
    if (!std::isfinite(value) || value <= 0) throw std::runtime_error(std::string{key} + " is not a finite positive number");
    return value;
}

float Component(const Json::Value& value, const std::string_view what) {
    const auto number = static_cast<float>(data::Number(value, what));
    if (!std::isfinite(number)) throw std::runtime_error(std::string{what} + " is not finite");
    return number;
}

} // namespace

std::optional<PresentationFile> ParsePresentation(const std::string_view text, std::string& error) {
    error.clear();
    try {
        const auto document = data::ParseDocument(text);
        const auto json = data::AsObject(document.Root(), "the presentation");
        if (data::Integer(data::Member(json, "version"), "version") != 2) throw std::runtime_error("unsupported version");
        PresentationFile file;
        file.referenceSpeed = Positive(json, "reference_speed");
        const auto locomotion = data::AsObject(data::Member(json, "locomotion"), "locomotion");
        const auto gaitClip = [&locomotion](const std::string_view name, ClipRef& clip, double& nativeSpeed) {
            const std::string what = "locomotion." + std::string{name};
            const auto gait = data::AsObject(data::Member(locomotion, name), what);
            const auto ref = data::AsObject(data::Member(gait, "clip"), what + ".clip");
            clip = ClipRef{data::String(data::Member(ref, "library"), what + ".clip library"), data::String(data::Member(ref, "clip"), what + ".clip clip")};
            nativeSpeed = data::Number(data::Member(gait, "native_speed"), what + ".native_speed");
            if (!std::isfinite(nativeSpeed) || nativeSpeed <= 0) throw std::runtime_error(what + ".native_speed is not a finite positive number");
        };
        gaitClip("walk", file.walkClip, file.walkNativeSpeed);
        gaitClip("jog", file.jogClip, file.jogNativeSpeed);
        if (file.jogNativeSpeed <= file.walkNativeSpeed) throw std::runtime_error("the jog is not faster than the walk");
        file.transitionSeconds = Positive(json, "transition_seconds");
        file.maxFrameDeltaSeconds = Positive(json, "max_frame_delta_seconds");
        const auto actions = data::AsObject(data::Member(json, "actions"), "actions");
        file.shotSeconds = Positive(actions, "shot_seconds");
        file.jumpStartSeconds = Positive(actions, "jump_start_seconds");
        file.jumpLandSeconds = Positive(actions, "jump_land_seconds");
        file.hitSeconds = Positive(actions, "hit_seconds");
        const auto aim = data::AsObject(data::Member(json, "aim"), "aim");
        file.aimUpRadians = static_cast<float>(Positive(aim, "up_pitch_radians"));
        file.aimDownRadians = static_cast<float>(Positive(aim, "down_pitch_radians"));
        if (data::HasMember(json, "sockets")) {
            for (const auto member : data::AsObject(data::Member(json, "sockets"), "sockets")) {
                const std::string name{member.key};
                const auto named = [&name](const auto& socket) { return socket.first == name; };
                if (std::any_of(file.sockets.begin(), file.sockets.end(), named)) throw std::runtime_error("the socket '" + name + "' is named twice");
                file.sockets.emplace_back(name, data::String(member.value, "the socket '" + name + "'"));
            }
        }
        return file;
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

std::optional<HeldWeaponFile> ParseHeldWeapon(const std::string_view text, std::string& error) {
    error.clear();
    try {
        const auto document = data::ParseDocument(text);
        const auto json = data::AsObject(document.Root(), "the third-person weapon");
        const auto version = data::Integer(data::Member(json, "version"), "version");
        if (version != 1 && version != 2) throw std::runtime_error("unsupported version");
        HeldWeaponFile file;
        file.model = data::String(data::Member(json, "model_asset_id"), "model_asset_id");
        file.byGripNode = version == 2;
        if (file.byGripNode) file.grip.socket = kWeaponNode;
        if (file.byGripNode && !data::HasMember(json, "grip")) return file;
        const auto grip = data::AsObject(data::Member(json, "grip"), "grip");
        // Version 1 writes them all.
        const auto written = [&](const std::string_view member) { return !file.byGripNode || data::HasMember(grip, member); };
        if (!file.byGripNode) file.grip.socket = data::String(data::Member(grip, "socket"), "grip socket");
        if (written("translation")) {
            const auto translation = data::Member(grip, "translation").AsArray();
            if (!translation || translation.value().Size() != 3) throw std::runtime_error("the grip translation is three numbers");
            float t[3]{};
            std::size_t i = 0;
            for (const auto v : translation.value()) t[i++] = Component(v, "the grip translation");
            file.grip.translation = {t[0], t[1], t[2]};
        }
        if (written("rotation_xyzw")) {
            const auto rotation = data::Member(grip, "rotation_xyzw").AsArray();
            if (!rotation || rotation.value().Size() != 4) throw std::runtime_error("the grip rotation is four numbers");
            std::size_t i = 0;
            for (const auto v : rotation.value()) file.grip.rotation[i++] = Component(v, "the grip rotation");
        }
        if (!file.byGripNode) file.grip.scale = static_cast<float>(Positive(grip, "scale"));
        return file;
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

std::vector<RoleClips> ReadRoleClips(const Json::ObjectView& clips) {
    const auto readClip = [](const Json::Value& value, const std::string& role) {
        const auto clip = data::AsObject(value, "role '" + role + "'");
        return ClipRef{data::String(data::Member(clip, "model_asset_id"), role + " model_asset_id"),
                       data::String(data::Member(clip, "clip"), role + " clip")};
    };
    std::vector<RoleClips> roles;
    for (const auto member : clips) {
        RoleClips read{std::string(member.key), {}};
        if (const auto list = member.value.AsArray()) {
            for (const auto item : list.value()) read.clips.push_back(readClip(item, read.role));
            if (read.clips.empty()) throw std::runtime_error("role '" + read.role + "' is an empty array");
        } else {
            read.clips.push_back(readClip(member.value, read.role));
        }
        roles.push_back(std::move(read));
    }
    return roles;
}

AnimationRules MakeAnimationRules(const PresentationFile& file, const double walkClipSeconds, const double jogClipSeconds) {
    AnimationRules rules;
    rules.referenceSpeed = file.referenceSpeed;
    rules.walkNativeSpeed = file.walkNativeSpeed;
    rules.jogNativeSpeed = file.jogNativeSpeed;
    rules.walkCycleDistance = file.walkNativeSpeed * walkClipSeconds;
    rules.jogCycleDistance = file.jogNativeSpeed * jogClipSeconds;
    rules.transitionSeconds = file.transitionSeconds;
    rules.maxFrameDeltaSeconds = file.maxFrameDeltaSeconds;
    rules.shotSeconds = file.shotSeconds;
    rules.jumpStartSeconds = file.jumpStartSeconds;
    rules.jumpLandSeconds = file.jumpLandSeconds;
    rules.hitSeconds = file.hitSeconds;
    rules.aimUpRadians = file.aimUpRadians;
    rules.aimDownRadians = file.aimDownRadians;
    return rules;
}

bool Advance(Locomotion& state, const AnimationInput& input, const AnimationRules& rules) noexcept {
    // The last reload, kept after it is over; the life it is in (a new one alive: a respawn).
    const auto remember = [&state, &input] {
        if (input.reloadStart && input.reloadEnd) {
            state.reloadStart = input.reloadStart;
            state.reloadEnd = input.reloadEnd;
        }
        const bool newLife = !input.dead && state.life && *state.life != input.lifeSeconds;
        state.life = input.lifeSeconds;
        return newLife;
    };
    if (!state.started) {
        state = Locomotion{};
        state.started = true;
        state.seconds = input.seconds;
        state.feet = input.feet;
        state.grounded = input.grounded;
        // Airborne from this moment, or grounded long since.
        state.jump = input.grounded ? JumpPhase::Grounded : JumpPhase::Airborne;
        state.leftGround = input.seconds - rules.jumpStartSeconds;
        state.landed = input.seconds - rules.jumpLandSeconds;
        remember();
        return false;
    }
    const bool newLife = remember();
    const double dt = std::clamp(input.seconds - state.seconds, 0.0, rules.maxFrameDeltaSeconds);
    const Math::Vec3 delta = input.feet - state.feet;
    const double planar = std::sqrt(static_cast<double>(delta.x) * delta.x + static_cast<double>(delta.z) * delta.z);
    // A respawn or a correction moves further in one step than a stride: not walked.
    const bool teleport = planar > std::max(rules.walkCycleDistance, 0.5);
    const double speed = dt > 0 && !teleport ? planar / dt : 0.0;
    const bool moving = speed > 0.05 * rules.referenceSpeed;
    // Eased toward moving or standing over the transition.
    const double ease = rules.transitionSeconds > 0 ? std::min(1.0, dt / rules.transitionSeconds) : 1.0;
    state.moveWeight += ((moving ? 1.0 : 0.0) - state.moveWeight) * ease;
    if (moving) {
        state.jogWeight = std::clamp((speed - rules.walkNativeSpeed) / (rules.jogNativeSpeed - rules.walkNativeSpeed), 0.0, 1.0);
    }
    if (!teleport && planar > 0) {
        const double cycle = rules.walkCycleDistance + (rules.jogCycleDistance - rules.walkCycleDistance) * state.jogWeight;
        // Backward when the step goes against the view.
        const double forward = std::sin(input.yaw) * delta.x + std::cos(input.yaw) * delta.z;
        state.cycles += (forward < 0 ? -planar : planar) / cycle;
    }
    // The jump: leaving the ground starts it, landing ends it; each phase from the moment it began.
    if (state.grounded && !input.grounded) {
        state.jump = JumpPhase::Start;
        state.leftGround = input.seconds;
    } else if (!state.grounded && input.grounded) {
        state.jump = JumpPhase::Land;
        state.landed = input.seconds;
    } else if (state.jump == JumpPhase::Start && input.seconds - state.leftGround >= rules.jumpStartSeconds) {
        state.jump = JumpPhase::Airborne;
    } else if (state.jump == JumpPhase::Land && input.seconds - state.landed >= rules.jumpLandSeconds) {
        state.jump = JumpPhase::Grounded;
    }
    state.grounded = input.grounded;
    state.seconds = input.seconds;
    state.feet = input.feet;
    return newLife;
}

namespace {

// The shot's span of what a player holds (AnimationRules::shotSecondsByHolding).
double ShotSecondsOf(const AnimationRules& rules, const std::uint32_t holding) {
    GYO_ASSERT(holding < rules.shotSecondsByHolding.size());
    return rules.shotSecondsByHolding[holding];
}

// The aim from the pitch: -1 fully up, 0 neutral, 1 fully down (negative pitch looks up).
float AimOf(const AnimationInput& input, const AnimationRules& rules) noexcept {
    return input.pitch < 0 ? -std::min(1.0F, -input.pitch / rules.aimUpRadians) : std::min(1.0F, input.pitch / rules.aimDownRadians);
}

// A change of weapons: the one in hand goes down to the lowered pose while it is put away, the next comes up from it
// while it is taken out; putting away outranks taking out (a change while the next is taken out starts again). One kept
// down stays there.
float LoweredOf(const AnimationInput& input) noexcept {
    const double now = input.seconds;
    const auto during = [now](const std::optional<double>& start, const std::optional<double>& end) {
        return start && end && now >= *start && now < *end;
    };
    if (during(input.hideStart, input.hideEnd)) return static_cast<float>((now - *input.hideStart) / (*input.hideEnd - *input.hideStart));
    if (input.keptDown && input.hideStart && now >= *input.hideStart) return 1.0F;
    if (during(input.drawStart, input.drawEnd)) return static_cast<float>(1.0 - (now - *input.drawStart) / (*input.drawEnd - *input.drawStart));
    return 0.0F;
}

// Whether an action of this life that started at start and lasts span goes on now.
bool During(const AnimationInput& input, const std::optional<double>& start, const double span) noexcept {
    const double now = input.seconds;
    return start && *start >= input.lifeSeconds && now >= *start && now < *start + span;
}

// The progress, 0 to 1, of an action of this life that started at start and lasts span, held at 1 once it is over;
// 0 without one of this life.
double HeldProgressOf(const AnimationInput& input, const std::optional<double>& start, const double span) noexcept {
    if (!start || *start < input.lifeSeconds || !(span > 0)) return 0.0;
    return std::clamp((input.seconds - *start) / span, 0.0, 1.0);
}

bool Reloading(const AnimationInput& input) noexcept {
    return input.reloadStart && input.reloadEnd && *input.reloadEnd > *input.reloadStart &&
           During(input, input.reloadStart, *input.reloadEnd - *input.reloadStart);
}

} // namespace

ProfileValues ProfileValuesOf(const Locomotion& state, const AnimationInput& input, const AnimationRules& rules) noexcept {
    ProfileValues values;
    values.dead = input.dead;
    values.jump = state.jump;
    values.crouched = input.crouched;
    values.holding = input.holding;
    values.move = static_cast<float>(state.moveWeight);
    values.run = static_cast<float>(state.jogWeight);
    values.aim = AimOf(input, rules);
    values.lowered = LoweredOf(input);
    const double now = input.seconds;
    values.lifeElapsedSeconds = now - input.lifeSeconds;
    // Dead, this death's (from the input: the state may not have seen it yet, a shot judged in the step it begins).
    // Alive, no death's clip plays or fades out: a new life starts afresh (Advance).
    values.deathSeconds = input.dead ? std::max(0.0, now - input.lifeSeconds) : 0.0;
    values.gaitCycles = state.cycles;
    // The jump's phases, each from its moment: going on, or held at its end once over.
    values.jumpStartProgress = std::clamp((now - state.leftGround) / rules.jumpStartSeconds, 0.0, 1.0);
    values.jumpAirSeconds = std::max(0.0, now - (state.leftGround + rules.jumpStartSeconds));
    values.jumpLandProgress = std::clamp((now - state.landed) / rules.jumpLandSeconds, 0.0, 1.0);
    // Each action on its own, while it lasts: which one shows is the profile's (its priorities).
    if (During(input, input.hitSeconds, rules.hitSeconds)) values.hit = input.hitPart;
    values.reloading = Reloading(input);
    const double shotSpan = ShotSecondsOf(rules, input.holding);
    values.firing = During(input, input.shotSeconds, shotSpan);
    values.hitProgress = HeldProgressOf(input, input.hitSeconds, rules.hitSeconds);
    // The reload the input gives, else the last the state kept.
    const bool given = input.reloadStart && input.reloadEnd;
    const std::optional<double>& reloadStart = given ? input.reloadStart : state.reloadStart;
    const std::optional<double>& reloadEnd = given ? input.reloadEnd : state.reloadEnd;
    values.reloadProgress = reloadStart && reloadEnd ? HeldProgressOf(input, reloadStart, *reloadEnd - *reloadStart) : 0.0;
    values.shotProgress = HeldProgressOf(input, input.shotSeconds, shotSpan);
    values.shotClip = input.shotClip;
    return values;
}

} // namespace object_fps_pvp::sim
