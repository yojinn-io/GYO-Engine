#pragma once

#include "object_fps_pvp/sim/ClipTable.hpp"
#include "object_fps_pvp/sim/CombatRules.hpp"

#include "engine/math/linear/Vec3.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace object_fps_pvp::sim {

// Which clip plays where, and at what time, from what a player does: the game's rules of its animation (the second
// layer the user left to the game, v8-arch-gyo2-skeletal-animation-layers). Pure: no model types. The Match runs it
// every step for the hit shapes, a Client every frame for the picture, both in seconds of the World's steps (a
// Client on the step its remote players' state belongs to); neither is decision data (port declaration PV6), so the
// two need not agree bit for bit.

// The presentation contract (characters/player/presentation.json, version 1) and the clip lengths it needs.
struct AnimationRules final {
    double referenceSpeed = 3.0;
    double walkNativeSpeed = 0.93;
    double jogNativeSpeed = 6.0;
    // A clip's length times its native speed: the distance one gait cycle covers.
    double walkCycleDistance = 1.0;
    double jogCycleDistance = 4.5;
    double transitionSeconds = 0.1;
    double maxFrameDeltaSeconds = 0.1;
    double shotSeconds = 1.0 / 6.0;
    // The shot's span of each clip set (CharacterRig::sets, by AnimationInput::holding): a weapon's own (its table's
    // shot_seconds) or shotSeconds. AnimationInput::holding is an index into it.
    std::vector<double> setShotSeconds;
    double jumpStartSeconds = 0.1;
    double jumpLandSeconds = 0.1;
    double hitSeconds = 1.0 / 3.0;
    float aimUpRadians = 1.4849F;
    float aimDownRadians = 1.5236F;
};

// The presentation file's members (the clip lengths come from the model: MakeAnimationRules).
struct PresentationFile final {
    double referenceSpeed = 0;
    double walkNativeSpeed = 0;
    double jogNativeSpeed = 0;
    double transitionSeconds = 0;
    double maxFrameDeltaSeconds = 0;
    double shotSeconds = 0;
    double jumpStartSeconds = 0;
    double jumpLandSeconds = 0;
    double hitSeconds = 0;
    float aimUpRadians = 0;
    float aimDownRadians = 0;
    std::string upperBodyRoot;
    // The character's sockets (weapon-switch declaration 3.2 H1): the places an item in its hand hangs from, each a
    // name and the body node it is, in the file's order ("sockets": { "<socket>": "<node>", ... }). A weapon's grip
    // names the socket; the character does not know its weapons.
    std::vector<std::pair<std::string, std::string>> sockets;
};
// nullopt with error: a member missing or of the wrong kind, a number not finite or not positive where it must be, a
// socket's node not a string, or a socket named twice.
[[nodiscard]] std::optional<PresentationFile> ParsePresentation(std::string_view text, std::string& error);

// How the third person holds a weapon (its world definition, weapons/<w>/world/character.json version 1:
// { "model_asset_id": ..., "grip": { "socket": "hand_r", "translation": [x, y, z], "rotation_xyzw": [x, y, z, w],
// "scale": s } }): the character's socket it hangs from and its fixed placement there.
struct WeaponGrip final {
    std::string socket;
    GYO::Engine::Math::Vec3 translation{};
    float rotation[4]{0, 0, 0, 1};  // x y z w
    float scale = 1.0F;
};
struct HeldWeaponFile final {
    std::string model;  // the model's asset id
    WeaponGrip grip;
};
// nullopt with error: not version 1, a member missing or of the wrong kind, the translation not three finite numbers,
// the rotation not four, the scale not a finite positive number.
[[nodiscard]] std::optional<HeldWeaponFile> ParseHeldWeapon(std::string_view text, std::string& error);
// Reads the character's base set (characters/player/animations.animset.json, version 2:
// { "version": 2, "clips": { "<role>": <clip> or [<clip>, ...] } }, a clip { "model_asset_id": ..., "clip": ... }),
// the roles in the file's order. Which roles there are is the character's (character/CharacterRig.hpp). nullopt with
// error: not version 2, clips not an object, a role neither a clip nor a non-empty array of clips, a clip's member
// missing or not a string.
[[nodiscard]] std::optional<std::vector<RoleClips>> ParseAnimationSet(std::string_view text, std::string& error);

[[nodiscard]] AnimationRules MakeAnimationRules(const PresentationFile& file, double walkClipSeconds, double jogClipSeconds);

enum class JumpPhase : std::uint8_t { Grounded = 0, Start = 1, Airborne = 2, Land = 3 };

// What one player is doing at a moment, as both ends know it.
struct AnimationInput final {
    double seconds = 0;  // the moment, on the caller's clock
    GYO::Engine::Math::Vec3 feet{};
    float yaw = 0;
    float pitch = 0;
    bool grounded = true;
    bool crouched = false;
    bool dead = false;
    double lifeSeconds = 0;  // when this life (or this death) began
    std::optional<double> shotSeconds;
    std::optional<double> reloadStart;
    std::optional<double> reloadEnd;
    // A change of weapons: the weapon in hand put away, the next taken out (the first person's clips and the body's
    // lowered pose read them).
    std::optional<double> hideStart;
    std::optional<double> hideEnd;
    std::optional<double> drawStart;
    std::optional<double> drawEnd;
    std::optional<double> hitSeconds;
    HitPart hitPart = HitPart::None;
    // The clip set the body plays (CharacterRig::sets): 0 the character's own, w + 1 the table of weapon w.
    std::uint32_t holding = 0;
    // Which of the set's shot clips a shot plays (taken modulo their count).
    std::uint32_t shotClip = 0;
};

// The locomotion one player carries from moment to moment, and when its last jump, landing, reload and death began:
// their clips keep their own time once they are over (a clip fading out does not start again).
struct Locomotion final {
    bool started = false;
    double seconds = 0;
    GYO::Engine::Math::Vec3 feet{};
    // Gait cycles walked so far (walk, jog and crouched moves share them); going back counts down.
    double cycles = 0;
    double moveWeight = 0;  // 0 standing, 1 moving (eased over transitionSeconds)
    double jogWeight = 0;   // the jog clip's share of the gait
    JumpPhase jump = JumpPhase::Grounded;
    double jumpSince = 0;
    bool grounded = true;
    double leftGround = 0;  // the last jump's start (its Start phase's)
    double landed = 0;      // the last landing's start
    std::optional<double> reloadStart;  // the last reload's span (AnimationInput::reloadStart, reloadEnd)
    std::optional<double> reloadEnd;
    std::optional<double> diedAt;  // the last death's start
};

// Moves the locomotion to input.seconds. A step longer than maxFrameDeltaSeconds counts as that long; a planar jump
// longer than a stride in one step (a respawn, a correction) is not walked.
void Advance(Locomotion& state, const AnimationInput& input, const AnimationRules& rules) noexcept;

// What the lower and the upper body play.
enum class LowerClip : std::uint8_t { Locomotion = 0, JumpStart, JumpLoop, JumpLand, Death };
enum class UpperClip : std::uint8_t { Aim = 0, Shoot, Reload, Hit, HitHead };
struct ActionPose final {
    LowerClip lower = LowerClip::Locomotion;
    // JumpStart and JumpLand: the progress through the phase, 0 to 1 (its span maps onto the whole clip); JumpLoop and
    // Death: the seconds into the clip; Locomotion: unused (the gait's phase is the locomotion's).
    double lowerSeconds = 0;
    UpperClip upper = UpperClip::Aim;
    // The progress through the upper action, 0 to 1 (its span maps onto the whole clip).
    double upperProgress = 0;
    // The aim: -1 fully up, 0 neutral, 1 fully down.
    float aim = 0;
    // The clip set (AnimationInput::holding), how far the upper body has gone to the lowered pose of a change of
    // weapons (0 not at all, 1 fully), and the shot clip (AnimationInput::shotClip).
    std::uint32_t holding = 0;
    float lowered = 0;
    std::uint32_t shotClip = 0;
};
[[nodiscard]] ActionPose ResolveActions(const Locomotion& state, const AnimationInput& input, const AnimationRules& rules) noexcept;

// The hit a player's upper body plays: the head's, or the body's for any other part.
enum class ActionHit : std::uint8_t { None = 0, Body = 1, Head = 2 };

// What the character's animation profile (characters/player/animation_profile.json) picks and plays by, for one player
// at a moment, in the game's words: its dimensions, parameters, clocks and variant. The character turns them into the
// profile's indices (character/CharacterRig.hpp); which clip each means is the profile's.
struct ProfileValues final {
    // The dimensions.
    bool dead = false;
    JumpPhase jump = JumpPhase::Grounded;
    bool crouched = false;
    // Only actions of this life, each while it lasts.
    ActionHit hit = ActionHit::None;
    bool reloading = false;
    bool firing = false;
    std::uint32_t holding = 0;  // AnimationInput::holding
    // The parameters: the gait's share (0 standing, 1 moving) and the jog's share of it, the aim (-1 fully up, 0
    // neutral, 1 fully down), and how far the upper body has gone to the lowered pose of a change of weapons.
    float move = 0;
    float run = 0;
    float aim = 0;
    float lowered = 0;
    // The clocks: the seconds of this life, the seconds of the last death (from 0), the gait cycles walked, the jump's
    // phases (the start's and the landing's progress, 0 to 1, and the seconds in the air), and each action's progress,
    // 0 to 1. Each keeps going, or holds at its end, once its phase or action is over (a clip fading out keeps its own
    // time, as Bevy's do); an action of an earlier life is 0.
    double lifeSeconds = 0;
    double deathSeconds = 0;
    double gaitCycles = 0;
    double jumpStartProgress = 0;
    double jumpAirSeconds = 0;
    double jumpLandProgress = 0;
    double hitProgress = 0;
    double reloadProgress = 0;
    double shotProgress = 0;
    // The variant: which of the shot clips a shot plays (AnimationInput::shotClip).
    std::uint32_t shotClip = 0;
};
[[nodiscard]] ProfileValues ProfileValuesOf(const Locomotion& state, const AnimationInput& input, const AnimationRules& rules) noexcept;

} // namespace object_fps_pvp::sim
