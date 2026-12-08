#pragma once

// The player's character as the Match and the Client both use it: the body model's skeleton (Player_V20.fbx), its
// clips retargeted from the animation libraries (by node name, characters/player/character.json, which names the body
// nodes no library animates) into one pool, the animation profile that picks and plays them
// (characters/player/animation_profile.json with each weapon's third-person table as rules of its own) bound to the
// body and its bone masks (bone_masks.json), how the model stands in the world (scaled to its body's height, its
// lowest point on the feet, turned by the yaw), the hit shapes on its bones (hitbox.json: port inventory PV2) and the
// third-person weapon's mount. The models are the catalog entries the character files name (asset_catalog.json, with
// their settings: the library without meshes). Both ends read them before the World is built, without any renderer
// (port inventory 4.5); a Client draws the same body.
//
// The engine's animation modules pick the clips (animation: Resolve) and pose the body (animation_model: Evaluate);
// the model library samples, retargets and makes the model-space matrices. What a player does, in the profile's words,
// is the game's (sim/PlayerAnimation.hpp: ProfileValuesOf). The sets and ComposeBody are the pose as it was before the
// profile, kept for the baseline's comparison (animation-profile declaration 6.1: M5 takes them away).

#include "object_fps_pvp/sim/BodySize.hpp"
#include "object_fps_pvp/sim/CharacterStats.hpp"
#include "object_fps_pvp/sim/CombatRules.hpp"
#include "object_fps_pvp/sim/ItemDefinition.hpp"
#include "object_fps_pvp/sim/MovementAbility.hpp"
#include "object_fps_pvp/sim/PlayerAnimation.hpp"
#include "object_fps_pvp/sim/WeaponRules.hpp"

#include "engine/animation/CompiledProfile.hpp"
#include "engine/animation/Resolve.hpp"
#include "engine/animation_model/Binding.hpp"
#include "engine/animation_model/Evaluate.hpp"
#include "engine/math/linear/Matrix4.hpp"
#include "engine/model/ModelData.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace object_fps_pvp::character {

namespace Animation = GYO::Engine::Animation;
namespace AnimationModel = GYO::Engine::AnimationModel;
namespace Math = GYO::Engine::Math;
namespace Model = GYO::Engine::Model;

// The roles a set gives clips to (animations.animset.json's names: idle, walk, ..., crouch_move, lowered). Lowered is
// the upper body's pose while a weapon is put away and the next taken out; the aims and it are still poses (their
// first frame).
enum class Clip : std::uint8_t {
    Idle = 0, Walk, Jog, Shoot, Reload, JumpStart, JumpLoop, JumpLand, Death,
    AimUp, AimNeutral, AimDown, Hit, HitHead, CrouchIdle, CrouchMove, Lowered, Count
};
inline constexpr std::size_t kClipCount = static_cast<std::size_t>(Clip::Count);

// A hit shape on the bones: a ball on one node (offset in that node's space), or a capsule between two nodes;
// radius in world units.
struct HitShapeDefinition final {
    sim::HitPart part = sim::HitPart::Body;
    bool ball = false;
    std::uint32_t node = 0;
    std::uint32_t nodeTo = 0;
    Math::Vec3 offset{};
    float radius = 0.0F;
};

// One placed hit shape in world space: a capsule from a to b (a ball has a == b).
struct HitShape final {
    sim::HitPart part = sim::HitPart::Body;
    Math::Vec3 a{};
    Math::Vec3 b{};
    float radius = 0.0F;
};

// A set: for each role, the clips it plays (indices into CharacterRig::clips). Empty: the role is the character's set's
// (in the character's set itself: the role is absent, which only shoot and reload may be).
struct ClipSet final {
    std::array<std::vector<std::uint32_t>, kClipCount> roles;
};

// Where each of sim::ProfileValues goes in the character's animation profile (characters/player/animation_profile.json
// names them), found once at load: each dimension and the value of each of the game's values (in the order of
// sim::ProfileValues' enums and false, true), each parameter, clock and the variant.
struct ProfileSlots final {
    struct Dimension final {
        Animation::DimensionId id{};
        std::vector<Animation::ValueId> values;
    };
    Dimension life;       // alive, dead
    Dimension jump;       // sim::JumpPhase: none, start, airborne, land
    Dimension stance;     // stand, crouch
    Dimension hit;        // sim::ActionHit: none, body, head
    Dimension reloading;  // no, yes
    Dimension firing;     // no, yes
    // The weapon's value by sim::AnimationInput::holding: none for the character's own set and for a weapon without
    // rules of its own, else the weapon's (its path in the weapon table).
    Dimension weapon;
    Animation::ParamId move{}, run{}, aim{}, lowered{};
    Animation::ClockId lifeSeconds{}, deathSeconds{}, gaitCycles{}, jumpStart{}, jumpAir{}, jumpLand{}, hitProgress{}, reloadProgress{},
        shotProgress{};
    Animation::VariantId shotClip{};
};

struct CharacterRig final {
    // The body model and its catalog id (a Client draws the store's copy of the same file: its node order is this one).
    std::shared_ptr<const Model::ModelData> body;
    std::string bodyAssetId;
    // The body it plays with (character.json's body): collision, shots, the camera, and the model's scale.
    sim::BodySize bodySize;
    // What its legs can do (character.json's movement): the speeds and the jump, under the world's gravity.
    sim::MovementAbility movementAbility;
    // Its base values (character.json's health) and its equipment slots, in order (character.json's equipment_slots).
    sim::CharacterStats stats;
    std::vector<sim::EquipmentSlot> equipmentSlots;
    // The weapon it fights with when its hand holds no item (character.json's default_weapon: a weapon file, relative
    // to weapons/ as the weapon table names it; the table resolves it, world::LoadGameContent). It is no item: no
    // entity, no slot.
    std::string defaultWeapon;
    // Every clip a set plays, each retargeted once (one per library clip, whatever sets share it).
    std::vector<Model::AnimationClip> clips;
    // The sets, by sim::ActionPose::holding: 0 the character's own, w + 1 the third-person table of weapon w (the weapon
    // table's order); a weapon without a table plays the character's.
    std::vector<ClipSet> sets;
    std::vector<std::uint8_t> upperMask;  // per node: 1 for the upper body
    // The animation profile (character.json's animation_profile_asset_id) with each weapon's rules, bound to the body,
    // to clips and to the masks (character.json's bone_masks_asset_id), and where the game's values go in it.
    Animation::CompiledProfile profile;
    AnimationModel::SkeletalBinding binding;
    ProfileSlots slots;
    sim::AnimationRules rules;
    sim::PresentationFile presentation;
    // Model to world: world = translate(feet) x rotateY(yaw) x scale(scale) x translate(-anchor).
    float scale = 1.0F;
    Math::Vec3 anchor{};
    std::vector<HitShapeDefinition> hitShapes;
    // The presentation's sockets: each name and the body node it is.
    std::vector<std::pair<std::string, std::uint32_t>> sockets;
};

// Reads the character under root (the game's asset directory), with a set for each of the weapons (the weapon table,
// read: sim::ParseWeapon). nullopt with error naming the file and what was wrong (character.json not of version 6, its
// body not read (sim::ParseBodySize), its movement not read (sim::ParseMovementAbility), its equipment slots not an array of objects with a name and a kind of 1 to 32
// bytes, two slots of one name, its health's maximum_hp not a whole number of milli-points from 1 to 2^32 - 1, a
// part's permille (head, body, leg) not a whole number from 0 to 2^32 - 1, its default_weapon not a path inside the
// content; the animation set not read
// (sim::ParseAnimationSet), a role it does not know, a role but shoot and reload missing; a weapon's table giving a
// role it does not know or one the character keeps (walk, jog, the jumps, death, the crouch); a library the catalog does not name,
// a clip or node the files name that the models do not have, a library that leaves a body node unanimated that
// animation_binding's unanimated_nodes does not name (AnimationModel::CheckCoverage), a retarget refused; the profile or
// the masks not read or refused (Animation::Compile, AnimationModel::BuildMasks, AnimationModel::Bind), or naming a
// dimension, parameter, clock or variant the game does not give or leaving out one it gives).
[[nodiscard]] std::optional<CharacterRig> LoadCharacterRig(const std::string& root, const std::vector<sim::WeaponDefinition>& weapons,
                                                           std::string& error);

// The clip a set plays for a role: the set's (sets[holding]; holding is a set's index), else the character's; pick
// chooses among several (modulo their count). nullptr: neither has the role (shoot or reload of a set that is the
// character's own).
[[nodiscard]] const Model::AnimationClip* RoleClip(const CharacterRig& rig, std::uint32_t holding, Clip role, std::uint32_t pick = 0);

// The body's local pose for the moment, with the set actions.holding names (RoleClip): the lower body from the
// locomotion (or the jump, or the death), the upper body from the aim, toward the lowered pose by actions.lowered,
// plus the action's (or the idle's) motion since its first frame, each node from its half. out takes one transform per
// node.
void ComposeBody(const CharacterRig& rig, const sim::Locomotion& locomotion, const sim::ActionPose& actions, bool crouched,
                 double idleSeconds, std::vector<Model::LocalTransform>& out);

// What posing a body takes besides the body's fades, sized for the character once (MakeBodyPoser) and reused: posing
// then allocates nothing but the model-space matrices the first time.
struct BodyPoser final {
    std::vector<Animation::ValueId> values;
    std::vector<float> params;
    std::vector<double> clocks;
    std::vector<std::uint32_t> variants;
    Animation::PlaybackPlan plan;
    AnimationModel::EvaluateScratch scratch;
    std::vector<Model::LocalTransform> local;
};
[[nodiscard]] BodyPoser MakeBodyPoser(const CharacterRig& rig);

// The fading rules each layer keeps (Animation::MakeFades): a switch while one fades still fades from both.
inline constexpr std::size_t kFadesPerLayer = 2;

// A player's playback plan for the moment, as both ends choose it: the profile's rules for what its locomotion and
// input say (sim::ProfileValuesOf), its fades moved to input.seconds (Animation::Resolve). Fades left empty are made
// for the profile here, as a body's first Resolve. The plan is the poser's.
const Animation::PlaybackPlan& ResolveBody(const CharacterRig& rig, const sim::Locomotion& locomotion, const sim::AnimationInput& input,
                                           Animation::LayerFades& fades, BodyPoser& poser);

// The body in model space for the poser's plan (ResolveBody's): the plan posed on the body (AnimationModel::Evaluate),
// each node's matrix (ModelSpace).
void PoseBody(const CharacterRig& rig, BodyPoser& poser, std::vector<Math::Matrix4>& modelSpace);

// Every node's model-space matrix of a local pose.
void ModelSpace(const CharacterRig& rig, const std::vector<Model::LocalTransform>& local, std::vector<Math::Matrix4>& out);

// The model's placement in the world for a player standing at feet and looking at yaw.
[[nodiscard]] Math::Matrix4 BodyToWorld(const CharacterRig& rig, const Math::Vec3& feet, float yaw);

// The hit shapes of a pose (model-space matrices) in the world.
[[nodiscard]] std::vector<HitShape> PlaceHitShapes(const CharacterRig& rig, const std::vector<Math::Matrix4>& modelSpace,
                                                   const Math::Vec3& feet, float yaw);

// The body node of a socket (nullopt: the character has no socket of that name).
[[nodiscard]] std::optional<std::uint32_t> SocketNode(const CharacterRig& rig, std::string_view socket);

// A weapon's grip as a matrix on its socket's node.
[[nodiscard]] Math::Matrix4 GripMatrix(const sim::WeaponGrip& grip);

// The third-person weapon's world matrix: its grip (GripMatrix) on the socket's node (SocketNode), times the body's
// placement.
[[nodiscard]] Math::Matrix4 WeaponToWorld(const CharacterRig& rig, const std::vector<Math::Matrix4>& modelSpace, const Math::Vec3& feet,
                                          float yaw, std::uint32_t socketNode, const Math::Matrix4& grip);

} // namespace object_fps_pvp::character
