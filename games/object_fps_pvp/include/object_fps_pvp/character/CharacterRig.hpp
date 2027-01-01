#pragma once

// The model of a kind of character as the Match and the Client both use it (the players' is the only one yet, and the
// states its animation knows are a player's): the body model's skeleton (Player_V20.fbx),
// its clips retargeted from the animation libraries (by node name) into one pool, the animation profile that picks and
// plays them (characters/player/animation_profile.json: what each hold of a weapon plays is its equipment's rules, and a
// weapon may join rules of its own) bound to the body and its bone masks (bone_masks.json), how the model stands in the
// world (as large as it is made, its origin at the feet, turned by the yaw), its hit shapes on its bones (port inventory
// PV2) and the third-person weapon's mount. The models are the catalog entries the character files name
// (asset_catalog.json, with their settings: the library without meshes). Both ends read them before the World is built,
// without any renderer (port inventory 4.5); a Client draws the same body.
//
// The engine's animation modules pick the clips (animation: Resolve) and pose the body (animation_model: Evaluate);
// the model library samples, retargets and makes the model-space matrices. What a player does, in the profile's words,
// is the game's (sim/PlayerAnimation.hpp: ProfileValuesOf).

#include "object_fps_pvp/character/CharacterDefinition.hpp"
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
#include "engine/model/Retarget.hpp"

#include <cstddef>
#include <cstdint>
#include <map>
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
namespace Model = GYO::Engine::Model;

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
    // Every clip the character's set and the profile play, each retargeted once (one per library clip).
    std::vector<Model::AnimationClip> clips;
    // The animation profile (character.json's animation_profile_asset_id) with each weapon's own rules, bound to the
    // body, to clips and to the masks (character.json's bone_masks_asset_id), and where the game's values go in it.
    Animation::CompiledProfile profile;
    AnimationModel::SkeletalBinding binding;
    ProfileSlots slots;
    sim::AnimationRules rules;
    sim::PresentationFile presentation;
    // The body model's own height at rest (what it is drawn at; the character's body.height is what it collides with).
    float modelHeight = 0.0F;
    // The body's node a weapon hangs from (sim::kWeaponNode). nullopt: it has none, and its hand is drawn empty.
    std::optional<std::uint32_t> weaponNode;
};

// Reads the model of a kind under root (the game's asset directory) and what animates it, with how it holds each of the
// weapons (the weapon table, read: sim::ParseWeapon). kind: the kind as its character.json says (ParseCharacter);
// characterText: that file, whose model members are read here. nullopt with refusal, its path only a
// weapon's (what is wrong is that file's: its rules, its hold), its detail naming any other file:
// presentation.json not read (sim::ParsePresentation), its gait's clips not in the models; a weapon's rules not in the
// catalog or not read (Animation::ParseRules), its hold no value of the profile's equipment; a library the catalog does not name,
// a clip or node the files name that the models do not have, a scaled model (ScaleRefusal), a library that does not go with
// the body (BindLibrary), a retarget refused; the profile or the masks not read or refused
// (Animation::Compile, AnimationModel::BuildMasks, AnimationModel::Bind), or naming a dimension, parameter, clock or
// variant the game does not give or leaving out one it gives.
[[nodiscard]] std::optional<CharacterRig> LoadCharacterRig(const std::string& root, const CharacterDefinition& kind, std::string_view characterText,
                                                           const std::vector<sim::WeaponDefinition>& weapons, data::FileRefusal& refusal);

// Every node's model-space matrix in the pose the file gives the model.
[[nodiscard]] std::vector<Math::Matrix4> RestNodes(const Model::ModelData& model);

// Every vertex of each mesh of the model in that pose, where render draws it (model.zh-Hant.md 2.1).
[[nodiscard]] std::vector<std::vector<Math::Vec3>> RestPositions(const Model::ModelData& model);

// The models of the content's catalog (asset_catalog.json under root) as a character's are read: without their pictures.
class CatalogModels final {
public:
    struct Entry final {
        std::string path;
        bool meshes = true;
    };

    // Throws std::runtime_error: the catalog does not read.
    explicit CatalogModels(std::string root);
    // Where an asset is, from root; nullptr: the catalog has none of this id.
    [[nodiscard]] const std::string* PathOf(const std::string& id) const;
    // Throws std::runtime_error: there is none, it does not read, or the game does not take it (ScaleRefusal).
    [[nodiscard]] Model::ModelData Read(const std::string& id) const;

private:
    std::string root_;
    std::map<std::string, Entry> entries_;
};

// Why the game does not take a model: a node of it is scaled, or a clip scales one. nullopt: every scale is 1. A model is as
// large in the game as it is made; a scaled node would carry its scale to what hangs from it.
[[nodiscard]] std::optional<std::string> ScaleRefusal(const Model::ModelData& model);

struct LibraryBinding final {
    std::vector<Model::JointBinding> bindings;
    Model::RetargetSettings settings;
};
// An animation library bound to a body, node by node of one name. Nodes that are no bones are bound too: a clip may move
// what a hand holds; they may also stay still (every one that is no bone of a skin, nor between two). The clips'
// translations are multiplied by how much larger the body is than the library's skeleton: 1 when both have the same rest
// pose. nullopt with error: two nodes of one name, a bone the library does not move, how much larger not to be told.
[[nodiscard]] std::optional<LibraryBinding> BindLibrary(const Model::ModelData& library, const Model::ModelData& body, std::string& error);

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
[[nodiscard]] Math::Matrix4 BodyToWorld(const Math::Vec3& feet, float yaw);

// A kind's hit shapes in the world, in their order, for a character standing at feet and looking at yaw. modelSpace: the
// pose of the body under them (nullptr: a kind without a skeleton, whose shapes all hang on the entity).
[[nodiscard]] std::vector<HitShape> PlaceHitShapes(std::span<const HitShapeDefinition> shapes, const std::vector<Math::Matrix4>* modelSpace,
                                                   const Math::Vec3& feet, float yaw);
// The hit shapes of a kind, of a pose (not read for a kind without a model: it has no skeleton to pose).
[[nodiscard]] std::vector<HitShape> PlaceHitShapes(const CharacterDefinition& kind, const std::vector<Math::Matrix4>& modelSpace,
                                                   const Math::Vec3& feet, float yaw);

// What a third-person weapon's file moves it by, in the space of the hand's weapon node.
[[nodiscard]] Math::Matrix4 GripMatrix(const sim::WeaponGrip& grip);

// The third-person weapon's world matrix: its grip on the body's weapon node (CharacterRig::weaponNode), in the body's placement. The
// node is where the pose has it, not where the model's file has it: a clip may move the hand's hold.
[[nodiscard]] Math::Matrix4 WeaponToWorld(const std::vector<Math::Matrix4>& modelSpace, const Math::Vec3& feet, float yaw,
                                          std::uint32_t weaponNode, const Math::Matrix4& grip);

} // namespace object_fps_pvp::character
