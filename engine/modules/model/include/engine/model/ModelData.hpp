#pragma once

#include <array>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "engine/asset/AssetRef.hpp"
#include "engine/asset/AssetTypeName.hpp"
#include "engine/base/Error.hpp"
#include "engine/base/Result.hpp"
#include "engine/image/ImageData.hpp"
#include "engine/math/linear/Matrix4.hpp"
#include "engine/math/linear/Quaternion.hpp"
#include "engine/math/linear/Vec2.hpp"
#include "engine/math/linear/Vec3.hpp"

// A model as plain CPU data (docs/architecture/target/v2/model.zh-Hant.md,
// section 2; Design Invariant MD-2): the node hierarchy with its rest pose,
// materials as data, triangle meshes with their skins, and animation clips.
// No renderer handle, no decoded texture, no importer pointer, no file path
// that is opened: a Match, a test or a tool uses it with no device.
//
// Model space follows the Math conventions: metres, +Y up, +Z forward, a
// left-handed basis, column vectors (Math::Multiply(parent, local)).
//
// Immutable once loaded; read it from any thread and destroy it on any thread
// (asset AS-10 (c)). Its type name for the catalog is "model".

namespace GYO::Engine::Model {

// A pose relative to the parent node: translation, rotation, scale (TRS).
struct LocalTransform final {
    Math::Vec3 translation{};
    Math::Quaternion rotation{};
    Math::Vec3 scale{1.0F, 1.0F, 1.0F};
};

// Translation * Rotation * Scale.
[[nodiscard]] inline Math::Matrix4 ToMatrix(const LocalTransform& transform) noexcept {
    return Math::ComposeTRS(transform.translation, transform.rotation, transform.scale);
}

inline constexpr std::uint32_t kNoParent = std::numeric_limits<std::uint32_t>::max();
inline constexpr std::uint32_t kNoMaterial = std::numeric_limits<std::uint32_t>::max();

// One node of the hierarchy. A skeleton is the node list itself: every node
// may be a joint, and a clip or a skin names nodes by index.
struct Node final {
    std::string name;
    // An earlier node (parents precede their children), or kNoParent for a
    // root.
    std::uint32_t parent = kNoParent;
    // The pose the file gives the node when nothing animates it.
    LocalTransform rest{};
};

// A material is data a renderer reads. Textures are never read or decoded
// here: the loader declares each one as a reference, and the asset store
// loads it as an image (asset decision 11: the Engine infers the
// dependencies).
struct Material final {
    std::string name;
    // Linear RGB with straight alpha; white when the file gives none.
    std::array<float, 4> baseColor{1.0F, 1.0F, 1.0F, 1.0F};
    // The base colour texture's file name as written in the file (relative
    // when the file has a relative one), with '/' where the file has '\'; empty
    // when there is none.
    std::string baseColorTexture;
    // The image the loader declared for that file name, by path relative to
    // the model's file: its id once the store maps the path to a catalog
    // entry; an empty id when the loader declared none (no texture, or the
    // entry's settings turn textures off) or the path maps to no entry.
    Asset::AssetRef<Image::ImageData> baseColorImage;

    [[nodiscard]] friend bool operator==(const Material&, const Material&) = default;
};

inline constexpr std::uint32_t kNoSkin = std::numeric_limits<std::uint32_t>::max();

// What a skin shares across the meshes it moves (as Bevy's GltfSkin and the
// SkinnedMeshInverseBindposes every primitive of it points at): the joints
// and their inverse bind matrices. A renderer builds one joint palette per
// skin, not per mesh.
struct Skin final {
    // The nodes that move the meshes.
    std::vector<std::uint32_t> joints;
    // One per joint: from the meshes' space to the joint's space at bind time.
    // A skinned position in model space is the sum over the vertex's four
    // influences of weight * global(joint) * inverseBind(joint) * position.
    std::vector<Math::Matrix4> inverseBindMatrices;
};

// A triangle list with one material. A mesh without a skin sits at its node;
// a skinned mesh's vertices land in model space through its skin.
struct Mesh final {
    std::string name;
    std::uint32_t node = 0;
    std::uint32_t material = kNoMaterial;
    std::vector<Math::Vec3> positions;
    std::vector<Math::Vec3> normals;
    // Empty, or one per vertex. (0, 0) is the top-left corner of the texture,
    // the corner the first byte of an image's pixels is (image IM-2).
    std::vector<Math::Vec2> uvs;
    // Empty, or one per vertex: the tangent space of normal mapping (as Bevy's
    // tangent attribute), the unit tangent in x, y, z (the direction u grows
    // in) and in w +1 or -1, so that w * cross(normal, tangent) is the
    // bitangent, the direction v falls in (up in the texture, a normal map's
    // green). GenerateTangents (Tangents.hpp) makes them with MikkTSpace.
    std::vector<std::array<float, 4>> tangents;
    // Three per triangle, counter-clockwise on the screen seen from the side the
    // normals point to (render's front face). Model space is left-handed, so
    // cross(b - a, c - a) points against the normals.
    std::vector<std::uint32_t> indices;
    // A skin of the model, or kNoSkin.
    std::uint32_t skin = kNoSkin;
    // With a skin, one per vertex (as Bevy's joint index and weight
    // attributes): indices into the skin's joints, then the weights, largest
    // first, summing to 1 or all 0 (no influence). Without a skin, empty.
    std::vector<std::array<std::uint16_t, 4>> vertexJoints;
    std::vector<std::array<float, 4>> vertexWeights;
};

// Keys of one channel. Times in seconds, strictly increasing, within the
// clip's duration; values interpolate linearly (rotations by slerp).
template <class T>
struct Keys final {
    std::vector<float> times;
    std::vector<T> values;

    [[nodiscard]] bool Empty() const noexcept { return times.empty(); }
};

// The animated channels of one node. An empty channel leaves the node's rest
// value.
struct Track final {
    std::uint32_t node = 0;
    Keys<Math::Vec3> translation;
    Keys<Math::Quaternion> rotation;
    Keys<Math::Vec3> scale;
};

// An animation clip of one node list. Nodes without a track keep their rest
// pose.
struct AnimationClip final {
    std::string name;
    float duration = 0.0F;
    // The size of the node list the clip was made for; sampling it against
    // another list is a Programmer Error.
    std::uint32_t nodeCount = 0;
    // At most one per node.
    std::vector<Track> tracks;
};

struct ModelData final {
    std::vector<Node> nodes;
    std::vector<Material> materials;
    std::vector<Skin> skins;
    std::vector<Mesh> meshes;
    std::vector<AnimationClip> clips;

    // The first node or clip with the name.
    [[nodiscard]] std::optional<std::uint32_t> FindNode(std::string_view name) const noexcept;
    [[nodiscard]] std::optional<std::uint32_t> FindClip(std::string_view name) const noexcept;
};

// The code of the first rule a ModelData breaks (model.zh-Hant.md section 2.2),
// in the order Validate checks them.
enum class ModelDataCode : std::uint8_t {
    // A node's parent is not an earlier node, or a rest value is not finite.
    BadNode = 1,
    // A mesh's node or material is out of range, its vertex arrays differ in
    // length, an index is out of range, the index count is not a multiple of
    // 3, or a value is not finite.
    BadMesh = 2,
    // A skin's joint is out of range, or its joints and inverse bind
    // matrices differ in count or a matrix is not finite; or a mesh's skin is
    // out of range, its per-vertex joints and weights are not one per vertex
    // (or not empty without a skin), a vertex names a joint the skin does not
    // have, or a weight is negative, not finite, or the weights neither sum
    // to 1 nor are all 0.
    BadSkin = 3,
    // A clip's node count is not the node list's, a track names a node out of
    // range or the same node twice, a channel's times and values differ in
    // count, the times are not strictly increasing or leave [0, duration], or
    // a value or the duration is not finite.
    BadClip = 4,
};

[[nodiscard]] constexpr const char* ToString(const ModelDataCode code) noexcept {
    switch (code) {
    case ModelDataCode::BadNode: return "BadNode";
    case ModelDataCode::BadMesh: return "BadMesh";
    case ModelDataCode::BadSkin: return "BadSkin";
    case ModelDataCode::BadClip: return "BadClip";
    }
    return "Unknown";
}

using ModelDataFailure = Base::Error<ModelDataCode>;

// The rules every ModelData the loader returns keeps. A tool or a test that
// builds one by hand checks it here before the functions of Animation.hpp
// read it.
[[nodiscard]] Base::Result<void, ModelDataFailure> Validate(const ModelData& model);

// The clip rules alone, against a node list (a clip made by Retarget, for
// example).
[[nodiscard]] Base::Result<void, ModelDataFailure> ValidateClip(std::span<const Node> nodes,
                                                                const AnimationClip& clip);

} // namespace GYO::Engine::Model

template <>
struct GYO::Engine::Asset::AssetTypeName<GYO::Engine::Model::ModelData> {
    static constexpr std::string_view value = "model";
};
