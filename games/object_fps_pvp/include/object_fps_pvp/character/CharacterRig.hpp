#pragma once

// The player's character as the Match and the Client both use it: the body model's skeleton (Player_V20.fbx), its
// clips retargeted from the animation libraries (by node name, characters/player/character.json, which names the body
// nodes no library animates) into one pool, the animation profile that picks and plays them
// (characters/player/animation_profile.json: what each hold of a weapon plays is its equipment's rules, and a weapon may
// join rules of its own) bound to the body and its bone masks (bone_masks.json), how the model stands in the world (scaled to its body's height, its
// lowest point on the feet, turned by the yaw), its parts and hit shapes (character.json, hitbox.json: port inventory PV2) and the
// third-person weapon's mount. The models are the catalog entries the character files name (asset_catalog.json, with
// their settings: the library without meshes). Both ends read them before the World is built, without any renderer
// (port inventory 4.5); a Client draws the same body.
//
// The engine's animation modules pick the clips (animation: Resolve) and pose the body (animation_model: Evaluate);
// the model library samples, retargets and makes the model-space matrices. What a player does, in the profile's words,
// is the game's (sim/PlayerAnimation.hpp: ProfileValuesOf).

#include "object_fps_pvp/sim/BodyParts.hpp"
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
#include "engine/math/linear/Quaternion.hpp"
#include "engine/math/linear/Vec3.hpp"
#include "engine/model/ModelData.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace object_fps_pvp::character {

namespace Animation = GYO::Engine::Animation;
namespace AnimationModel = GYO::Engine::AnimationModel;
namespace Math = GYO::Engine::Math;
namespace Model = GYO::Engine::Model;

// A hit shape of a kind of character (hitbox.json): the part it is of, and where it hangs. radius and half are in world
// units.
struct HitShapeDefinition final {
    // On the bones: a ball on one node (from; offset in that node's space), or a capsule between two.
    struct Bones final {
        std::uint32_t from = 0;
        std::uint32_t to = 0;
    };
    enum class Kind : std::uint8_t { Ball, Capsule, Box };

    sim::HitPart part = sim::HitPart::None;
    Kind kind = Kind::Ball;
    // nullopt: on the entity itself, its offsets in world units from where it stands, turned with it.
    std::optional<Bones> bones;
    // A ball's or a box's middle; a capsule's two ends when it hangs on the entity.
    Math::Vec3 offset{};
    Math::Vec3 offsetTo{};
    Math::Vec3 half{};
    float radius = 0.0F;
};

// One placed hit shape in world space: a capsule from a to b (a ball has a == b), or a box with its middle at a (== b).
struct HitShape final {
    struct Box final {
        Math::Vec3 half{};
        Math::Quaternion rotation{};
    };
    sim::HitPart part = sim::HitPart::None;
    Math::Vec3 a{};
    Math::Vec3 b{};
    float radius = 0.0F;
    std::optional<Box> box{};
};

// A kind's hit shapes as hitbox.json gives them.
struct HitShapes final {
    std::vector<HitShapeDefinition> shapes;
    // The shape the name over the head hangs from (nullopt: a kind without a name).
    std::optional<std::size_t> label;
};

// Reads a hitbox.json (version 2) for a kind of these parts: { shapes: [...], label_part? }. A shape: { part, kind } and
// for a "sphere" { offset, radius, bone? }, for a "capsule" { from, to, radius } between two bones or { offset, offset_to,
// radius } on the entity, for a "box" { offset, half } on the entity. label_part: the part whose first shape the name
// hangs from. node: the node of a bone's name (nullopt: none of that name, as every name for a kind without a skeleton).
// nullopt with error: another version; a member missing or unknown; a part not in parts, or a part no shape is of (a
// shot could never strike it); a bone node does not find; a radius or a half extent not positive.
[[nodiscard]] std::optional<HitShapes> ParseHitShapes(std::string_view text, const sim::BodyParts& parts,
                                                      const std::function<std::optional<std::uint32_t>(std::string_view)>& node,
                                                      std::string& error);

// Where each of sim::ProfileValues goes in the character's animation profile (characters/player/animation_profile.json
// names them), found once at load: the dimensions of the player's state, the parameters and the clocks, each in the
// order of the character's table of them (CharacterRig.cpp), the dimensions of what a player holds, and the variant.
struct ProfileSlots final {
    struct Dimension final {
        Animation::DimensionId id{};
        std::vector<Animation::ValueId> values;
    };
    std::vector<Dimension> states;
    // The hit, by the struck part's number (0: none): the value of the part's own name when the profile has one, else its
    // "any"; one more at the end, "any", for a number past the character's parts.
    Dimension hit;
    // By sim::AnimationInput::holding: the equipment, none without a weapon or a weapon's third_person, else its hold;
    // the weapon, none but for a weapon with rules of its own, then the weapon's (its path in the weapon table).
    Dimension equipment;
    Dimension weapon;
    std::vector<Animation::ParamId> params;
    std::vector<Animation::ClockId> clocks;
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
    // Its base values and its parts (character.json's health) and its equipment slots, in order (character.json's
    // equipment_slots).
    sim::CharacterStats stats;
    sim::BodyParts parts;
    std::vector<sim::EquipmentSlot> equipmentSlots;
    // The weapon it fights with when its hand holds no item (character.json's default_weapon: a weapon file, relative
    // to weapons/ as the weapon table names it; the table resolves it, world::LoadGameContent). It is no item: no
    // entity, no slot.
    std::string defaultWeapon;
    // Every clip the character's set and the profile play, each retargeted once (one per library clip).
    std::vector<Model::AnimationClip> clips;
    // The animation profile (character.json's animation_profile_asset_id) with each weapon's own rules, bound to the
    // body, to clips and to the masks (character.json's bone_masks_asset_id), and where the game's values go in it.
    Animation::CompiledProfile profile;
    AnimationModel::SkeletalBinding binding;
    ProfileSlots slots;
    sim::AnimationRules rules;
    sim::PresentationFile presentation;
    // Model to world: world = translate(feet) x rotateY(yaw) x scale(scale) x translate(-anchor).
    float scale = 1.0F;
    Math::Vec3 anchor{};
    std::vector<HitShapeDefinition> hitShapes;
    // The hit shape the name over its head hangs from (HitShapes::label).
    std::optional<std::size_t> labelShape;
    // The presentation's sockets: each name and the body node it is.
    std::vector<std::pair<std::string, std::uint32_t>> sockets;
};

// Reads the character under root (the game's asset directory), with how it holds each of the weapons (the weapon table,
// read: sim::ParseWeapon). nullopt with error naming the file and what was wrong (character.json not of version 8, its
// body not read (sim::ParseBodySize), its movement not read (sim::ParseMovementAbility), its equipment slots not an array of objects with a name and a kind of 1 to 32
// bytes, two slots of one name, its health not read (sim::ParseHealth), its default_weapon not a path inside the
// content; hitbox.json not read (ParseHitShapes); presentation.json not read (sim::ParsePresentation), its gait's clips not in
// the models; a weapon's rules not in the
// catalog or not read (Animation::ParseRules), its hold no value of the profile's equipment; a library the catalog does not name,
// a clip or node the files name that the models do not have, a library that leaves a body node unanimated that
// animation_binding's unanimated_nodes does not name (AnimationModel::CheckCoverage), a retarget refused; the profile or
// the masks not read or refused (Animation::Compile, AnimationModel::BuildMasks, AnimationModel::Bind), or naming a
// dimension, parameter, clock or variant the game does not give or leaving out one it gives).
[[nodiscard]] std::optional<CharacterRig> LoadCharacterRig(const std::string& root, const std::vector<sim::WeaponDefinition>& weapons,
                                                           std::string& error);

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
// A poser kept from one pose to the next (a system's Local, a Client's resource) for the character it was made for: the
// poser of rig, made anew when the character is another (its content read again).
struct KeptPoser final {
    std::shared_ptr<const CharacterRig> rig;
    BodyPoser poser;
};
[[nodiscard]] BodyPoser& PoserFor(KeptPoser& kept, const std::shared_ptr<const CharacterRig>& rig);

// The fading rules each layer keeps (Animation::MakeFades): a switch while one fades still fades from both.
inline constexpr std::size_t kFadesPerLayer = 2;

// A player's playback plan for the moment, as both ends choose it: the profile's rules for what its locomotion and
// input say (sim::ProfileValuesOf), its fades moved to input.seconds (Animation::Resolve). Fades left empty are made
// for the profile here, as a body's first Resolve (and at a new life: sim::Advance). The plan is the poser's.
const Animation::PlaybackPlan& ResolveBody(const CharacterRig& rig, const sim::Locomotion& locomotion, const sim::AnimationInput& input,
                                           Animation::LayerFades& fades, BodyPoser& poser);
// A player's animation moved to the moment (sim::Advance) and its plan (ResolveBody), as the Match and the Client move
// each player's from moment to moment: at a new life its fades are made anew (nothing of the death fades out over it).
const Animation::PlaybackPlan& AnimateBody(const CharacterRig& rig, sim::Locomotion& locomotion, Animation::LayerFades& fades,
                                           const sim::AnimationInput& input, BodyPoser& poser);

// The body in model space for the poser's plan (ResolveBody's): the plan posed on the body (AnimationModel::Evaluate),
// each node's matrix (ModelSpace).
void PoseBody(const CharacterRig& rig, BodyPoser& poser, std::vector<Math::Matrix4>& modelSpace);

// The body in model space at the end of its death: dead since 0, moved past the end of its longest clip (the death
// clip's clock clamps: its last pose, whatever its length), from the profile's rules with fresh fades.
[[nodiscard]] std::vector<Math::Matrix4> FinalDeathPose(const CharacterRig& rig);

// Every node's model-space matrix of a local pose.
void ModelSpace(const CharacterRig& rig, const std::vector<Model::LocalTransform>& local, std::vector<Math::Matrix4>& out);

// The model's placement in the world for a player standing at feet and looking at yaw.
[[nodiscard]] Math::Matrix4 BodyToWorld(const CharacterRig& rig, const Math::Vec3& feet, float yaw);

// A posed body its shapes on the bones are placed from: the character and its pose (model-space matrices).
struct PosedBody final {
    const CharacterRig& rig;
    const std::vector<Math::Matrix4>& modelSpace;
};

// A kind's hit shapes in the world, in their order, for a character standing at feet and looking at yaw. posed: the body
// under them (nullptr: a kind without a skeleton, whose shapes all hang on the entity).
[[nodiscard]] std::vector<HitShape> PlaceHitShapes(std::span<const HitShapeDefinition> shapes, const PosedBody* posed, const Math::Vec3& feet,
                                                   float yaw);
// The character's own hit shapes of a pose.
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
