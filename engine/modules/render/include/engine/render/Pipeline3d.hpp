#pragma once

// The 3D pipeline as data and functions (docs/architecture/target/v2/render.zh-Hant.md, section 8; SDL declaration
// section 6.4, R2b; batch r2b-3d): what the render World extracts of the source World's Mesh3ds each frame and how
// one 3D camera's Pass3D is made. mesh_render's Systems call these; everything here runs without a World.
//
// Per kind (SDL declaration section 6.1 point 8, render.zh-Hant.md section 8.3): a mesh item is data for this frame
// (Extracted3dItems, rebuilt each extract; Bevy keeps RenderMeshInstances keyed by the source entity,
// bevy_pbr/src/render/mesh.rs:1214, because it keeps per-instance GPU data; here each frame's instances are written
// again, as Bevy's CPU path clears its instance buffer every frame, no_gpu_preprocessing.rs:64). What stays is keyed by
// the model mesh: its retained GPU mesh (RenderModelMeshes).

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "engine/math/geometry/Aabb.hpp"
#include "engine/math/linear/Matrix4.hpp"
#include "engine/math/linear/Vec4.hpp"
#include "engine/model/ModelData.hpp"
#include "engine/render/Drawables.hpp"
#include "engine/render/Pipeline2d.hpp"
#include "engine/render/RenderCommands.hpp"
#include "engine/render/RenderMeshes.hpp"
#include "engine/render/RenderShaders.hpp"

namespace GYO::Engine::Render {

// One mesh to draw this frame.
struct Extracted3dItem final {
    std::uint64_t entity = 0;
    // Local to world: the entity's GlobalTransform times the mesh's node (no skin), or the GlobalTransform alone (a
    // skinned mesh's vertices are in model space already).
    Math::Matrix4 world{};
    std::uint32_t layers = RenderLayers{}.mask;
    // An index of Extracted3dItems::materials.
    std::uint32_t material = 0;
    Color8 color{255, 255, 255, 255};
    BlendMode blend = BlendMode::Opaque;
    bool depthTest = true;
    bool depthWrite = true;
    CullMode cull = CullMode::None;
    // Its shadows (C declaration 2.3 point 2): whether it casts one (no NotShadowCaster) and whether one falls on it
    // (no NotShadowReceiver), and its bounds in the world (its Aabb's eight corners through its GlobalTransform, the box
    // around them; nullopt: no Aabb, unbounded: every cascade draws it).
    bool castsShadows = true;
    bool receivesShadows = true;
    std::optional<Math::Aabb> worldBounds;
    // Its VisibilityRange crossfades (not IsAbrupt; F declaration 2.3 point 2): its instances are drawn with the
    // dithered variants, their level of detail fading by Extracted3dItems::visibilityRanges[visibilityRange]. false (no
    // range, or an abrupt one): drawn whole, visibilityRange unused.
    bool crossfade = false;
    std::uint32_t visibilityRange = 0;
    // A retained mesh (no skin) and its index count, or MeshId{} with this frame's vertices and indices (skinned).
    MeshId mesh{};
    std::uint32_t indexCount = 0;
    std::vector<Vertex3D> vertices;
    std::vector<std::uint32_t> indices;
    // Where it was the frame before, for a TAA camera's motion prepass (render-pipeline D declaration 3.3 point 5),
    // while the source has a camera with TemporalAntiAliasing: its world by its PreviousGlobalTransform (as world by the
    // GlobalTransform; nullopt: none, the frame before taken as this one), and a skinned mesh's vertices by its
    // PreviousSkinPose (empty: none, the frame before's vertices taken as this one's).
    std::optional<Math::Matrix4> previousWorld;
    std::vector<Vertex3D> previousVertices;
};

// render's Resource in the render World (mesh_render): this frame's mesh items, in source entity order, the materials
// they name, each value once (AddMaterial), and the visibility ranges of those that crossfade, each value once
// (AddVisibilityRange; Bevy's RenderVisibilityRanges, bevy_render/src/view/visibility/range.rs:63-180, which keeps it
// across frames by entity instead: RC-F2-2).
struct Extracted3dItems final {
    static constexpr bool kInSummary = false;
    std::vector<Extracted3dItem> items;
    std::vector<ExtractedMaterial> materials;
    std::vector<Math::Vec4> visibilityRanges;
};

// One draw another Module made for one camera, made already (render-effects declaration E.2 point 3, RD-26; a phase
// item of Bevy's ViewSortedRenderPhases<Transparent3d>, bevy_core_pipeline/src/core_3d/mod.rs:382-437, that several
// producers add to): Queue3d sorts it among the camera's mesh items by its group and distance and draws it as it is,
// joined with nothing. Its material goes into the pass's materials by its value (AddMaterial).
struct Queued3dDraw final {
    // The source entity (ties of distance go by it).
    std::uint64_t entity = 0;
    // Where it stands in the world: its distance is the view-space z of it.
    Math::Vec3 origin{};
    ExtractedMaterial material;
    BlendMode blend = BlendMode::Opaque;
    bool depthTest = true;
    bool depthWrite = true;
    CullMode cull = CullMode::None;
    // A retained mesh and its index count, or MeshId{} with its own vertices and indices.
    MeshId mesh{};
    std::uint32_t indexCount = 0;
    std::vector<Vertex3D> vertices;
    std::vector<std::uint32_t> indices;
    // Its instances, drawn in this order.
    std::vector<Instance3D> instances;
};

// render's Resource in the render World (mesh_render): each extracted camera's Queued3dDraws this frame, by the
// cameras' order (as CameraPasses::byCamera). A producer writes its camera's slot before mesh_render's Queue3dPasses,
// which hands each slot to Queue3d and empties it.
struct Queued3dDraws final {
    // Not in the World summary: the frame's draws on their way to the pipeline, not simulation state.
    static constexpr bool kInSummary = false;

    std::vector<std::vector<Queued3dDraw>> byCamera;
};

// What a frame's materials got wrong in their data (render-pipeline declaration 18.3 points 6 and 7): told, never
// prescribed (mesh_render's MeshRenderStatus shows it).
struct MaterialReport final {
    // Named parameters the shader has no member of that name and type for: not used, the mesh drawn.
    std::uint64_t parametersNotUsed = 0;
    std::string lastParameterNotUsed;
    // Materials that cannot be drawn as they are (named parameters for a shader with no reflection): not drawn.
    std::uint64_t materialsRefused = 0;
    std::string lastRefusal;
};

// The material a Mesh3d is drawn with (Drawables.hpp, Mesh3d): its entity's MeshMaterial3d's (given: not null), else the
// built-in unlit one of the Mesh3d's own image, filter, blend, depth and cull. A material file's asset not loaded yet in
// view: nullopt (the mesh is not drawn this frame). fromContent: whether it came from a material file.
[[nodiscard]] std::optional<Material3d> MaterialOf(const Mesh3d& mesh, const MeshMaterial3d* given, const WorldAsset::AssetView* view,
                                                   bool& fromContent);

// A material's shader's variants' ids (the one way a ShaderRef becomes ids), in ascending key order: a built-in one's
// names through RenderShaders::Named (an empty name: none of that variant); each of a game shader's variants through
// RenderShaders::Loaded, keyed by its asset's id and life (AssetView::Life for a reference) or the address the author
// holds it at. nullopt: a game shader not loaded yet in view.
[[nodiscard]] std::optional<std::vector<ExtractedShaderVariant>> ShaderIdsOf(const ShaderRef& shader, const WorldAsset::AssetView* view,
                                                                            RenderShaders& shaders);
// The id of one variant of a shader (ShaderIdsOf's of that key); ShaderId{}: the shader has none of that kind. A
// full-screen pass whose author holds a ShaderRef takes its id here too.
[[nodiscard]] std::optional<ShaderId> ShaderIdOf(const ShaderRef& shader, const WorldAsset::AssetView* view, RenderShaders& shaders,
                                                 ShaderVariantKey key);

// A material as this frame draws it: each texture's picture as a drawable's (TextureOf; one not ready yet: nullopt, the
// mesh is not drawn this frame; a camera's picture asked decoded: refused), its shaders' ids through ShaderIdsOf, the vertex variants of
// its vertexShader standing for its shader's (a game shader not loaded yet: nullopt; one not for materials, or a
// vertexShader of no vertex variant: refused), its named parameters laid out as the game shader's reflection says
// (PackParameters). A material of a game shader is from content (ExtractedMaterial::fromContent). view: as
// ResolveImage's.
[[nodiscard]] std::optional<ExtractedMaterial> ExtractMaterial(const Material3d& material, const WorldAsset::AssetView* view,
                                                               RenderImages& images, RenderTextures& textures, const TargetTextures& targets,
                                                               RenderShaders& shaders, MaterialReport& report);

// Named parameters as the bytes of a game shader's parameters (layout: its reflection, every variant's; Godot's
// update_uniform_buffer, servers/rendering/renderer_rd/storage_rd/material_storage.cpp:747-825): each of the shader's
// parameters at its offset, zero when not given; a named one the shader has no member of that name for, or whose
// values do not fit its type (their count, an integer type's whole numbers in range), is not used and counted in report.
// The size is the shader's, rounded up to float4 lanes.
[[nodiscard]] std::vector<std::uint8_t> PackParameters(const std::vector<NamedParameter>& parameters, const ShaderLayout& layout,
                                                       MaterialReport& report);

// The index of material in materials, added at the end when no equal one is there: materials of the same value are one
// (whatever they were made from; from content when any of them is), so their meshes may be instances of one draw
// (render-pipeline declaration 17.3 point 7; Bevy keys its batches by the material's bind group instead,
// bevy_core_pipeline/src/core_3d/mod.rs:207).
std::uint32_t AddMaterial(std::vector<ExtractedMaterial>& materials, ExtractedMaterial material);

// A visibility range as the dithered vertex stages read it (Bevy's layout, range.rs:63-180): its start margin's two
// ends, then its end margin's.
[[nodiscard]] constexpr Math::Vec4 VisibilityRangeVec4(const VisibilityRange& range) noexcept {
    return Math::Vec4{range.startMargin.start, range.startMargin.end, range.endMargin.start, range.endMargin.end};
}

// The index of range in ranges (VisibilityRangeVec4), added at the end when no equal one is there: entities of the same
// range share it (Bevy's RenderVisibilityRanges::insert, range.rs:122-140).
std::uint32_t AddVisibilityRange(std::vector<Math::Vec4>& ranges, const VisibilityRange& range);

// The key of a model mesh's retained GPU mesh: the asset (id, life and revision: render-pipeline declaration 20, RD-9)
// or the model the author holds (the address of
// its ModelData, or of its HandedModel: kept alive by RenderModelMeshes while it has a mesh), and the mesh's index.
struct ModelMeshKey final {
    std::string asset;
    std::uint64_t life = 0;
    std::uint64_t revision = 0;
    const void* held = nullptr;
    std::uint32_t mesh = 0;

    friend auto operator<=>(const ModelMeshKey&, const ModelMeshKey&) = default;
};

// A model as this frame draws it: its key (the mesh index still 0), its data (null: an asset not loaded yet, or no
// source asset view), and for a model the author holds, the holder that keeps its key alive (as ResolveImage) and
// the data alive this frame. handed: the HandedModel, when it is one.
struct ResolvedModel final {
    ModelMeshKey key;
    const Model::ModelData* data = nullptr;
    std::shared_ptr<const void> holder;
    std::shared_ptr<const Model::ModelData> current;
    std::shared_ptr<HandedModel> handed;
};
// view: the source World's AssetView (read through ExtractRes), or null when the source has none (an asset then does
// not resolve; a held model does).
[[nodiscard]] ResolvedModel ResolveModel(const ModelRef& model, const WorldAsset::AssetView* view);

// render's Resource in the render World (mesh_render): the retained meshes made from model meshes, made the first
// time one is drawn (Bevy's RenderAssets<RenderMesh>). As RenderImages: a new life of an asset lets the old life's
// meshes go, and an asset's stay while the render World lives; a held model's go after a frame in which no Mesh3d drew
// it (EndFrame), a handed model's (HandedModel) once nothing but this cache holds it (Bevy lets a GPU asset go when its
// last Handle is dropped, bevy_render/src/render_asset.rs:331-339: its vertices are gone, so a frame it is not drawn
// in -- a Mesh3d taken off for a while, an image still loading -- must not lose it). bytesPerFrame: how many bytes of
// new meshes one frame makes (Bevy's RenderAssetBytesPerFrame,
// bevy_render/src/render_asset.rs:509-560; none: no limit), a soft limit as Bevy's: meshes are made until the frame's
// bytes reach it (the one that passes it is made), the next ones wait for a later frame.
class RenderModelMeshes final {
public:
    static constexpr bool kInSummary = false;
    explicit RenderModelMeshes(std::optional<std::uint64_t> bytesPerFrame = std::nullopt) : bytesPerFrame_(bytesPerFrame) {}

    // The retained mesh of this model mesh, made on meshes when there is none; its index count in indexCount. holder
    // keeps a held model's key alive while its mesh is kept (null for an asset); whileHeld: the mesh stays while
    // something else holds holder too (a handed model), not by the frames it is drawn in. A mesh without geometry
    // (HasGeometry), or a new one past this frame's bytes: nullopt (nothing to draw this frame).
    std::optional<MeshId> Use(const ModelMeshKey& key, const Model::Mesh& mesh, std::shared_ptr<const void> holder,
                              RenderMeshes& meshes, std::uint32_t& indexCount, bool whileHeld = false);
    // At the end of the frame's extract (ExtractMeshes3d, the one user): the meshes of held models no Mesh3d drew this
    // frame are released (their release goes with this frame's asks).
    void EndFrame(RenderMeshes& meshes);
    [[nodiscard]] std::size_t Count() const noexcept { return entries_.size(); }
    // The bytes of the meshes made this frame (vertices and indices as they are handed to RenderMeshes).
    [[nodiscard]] std::uint64_t BytesThisFrame() const noexcept { return bytesThisFrame_; }
    // The new meshes the last ended frame did not make for its bytes (asked again in a later frame).
    [[nodiscard]] std::uint64_t Waiting() const noexcept { return waiting_; }

private:
    struct Entry {
        MeshId mesh;
        std::uint32_t indexCount = 0;
        std::shared_ptr<const void> holder;
        bool used = false;
        bool whileHeld = false;
    };
    std::map<ModelMeshKey, Entry> entries_;
    std::optional<std::uint64_t> bytesPerFrame_;
    std::uint64_t bytesThisFrame_ = 0;
    std::uint64_t waitingThisFrame_ = 0;
    std::uint64_t waiting_ = 0;
};

// Whether a model mesh has something to draw: vertices, and indices of whole triangles.
[[nodiscard]] bool HasGeometry(const Model::Mesh& mesh) noexcept;

// A model mesh's vertices as Vertex3D: positions, normals (zero when the mesh has none), uvs (zero when none) and
// tangents (zero when none).
[[nodiscard]] std::vector<Vertex3D> MeshVertices(const Model::Mesh& mesh);

// A normal under a matrix's 3x3: by its inverse-transpose (its cofactor matrix, which is the determinant times the
// inverse-transpose, turned round when the determinant is negative), unit length; zero for a zero normal. Normals stay
// perpendicular to the surface under a scale that is not the same on every axis (render-pipeline declaration 19.3
// point 7; Bevy's mesh_normal_local_to_world, bevy_pbr/src/render/mesh_functions.wesl:65). The 3D vertex shader turns
// normals the same way.
[[nodiscard]] Math::Vec3 TransformNormal(const Math::Matrix4& m, Math::Vec3 normal) noexcept;
// A tangent under a matrix's 3x3: x, y, z by it, unit length (zero stays zero); w turned round when the determinant is
// negative (a mirroring matrix), so w * cross(normal, tangent) is still where v falls (Bevy's
// mesh_tangent_local_to_world, mesh_functions.wesl:95-114).
[[nodiscard]] Math::Vec4 TransformTangent(const Math::Matrix4& m, Math::Vec4 tangent) noexcept;

// Layer 3 of skeletal animation on the CPU (model.zh-Hant.md section 2.1, the formula render follows): each vertex's
// skin matrix is the sum over its four influences of weight x nodes[joint] x inverseBind(joint); its model-space
// position is that matrix times its position, its normal and tangent turned by it (TransformNormal, TransformTangent).
// A vertex whose weights are all 0 is placed by its mesh's node. nodes: the model-space matrix of every node
// (SkinPose). The mesh must have a skin of model.
[[nodiscard]] std::vector<Vertex3D> SkinVertices(const Model::ModelData& model, const Model::Mesh& mesh,
                                                 std::span<const Math::Matrix4> nodes);

// Local to world of a model mesh: the entity's GlobalTransform times the mesh's node in model space (nodes) when the
// mesh has no skin; the GlobalTransform alone for a skinned mesh (its vertices are in model space once skinned).
[[nodiscard]] Math::Matrix4 PlaceMesh(const Math::Matrix4& global, const Model::Mesh& mesh, std::span<const Math::Matrix4> nodes);

// The world to clip space a camera's 3D passes draw with (its 3D pass, its prepass): a TAA camera's jittered one
// (CameraTaa::jitteredClipFromWorld, render-pipeline D declaration 3.3 point 4), else its view's. Its 2D passes and
// visibility take its view's, unjittered.
[[nodiscard]] Math::Matrix4 ClipFromWorld3d(const ExtractedCamera& camera) noexcept;

// What a TAA camera's motion prepass needs of the 3D pass Queue3d made, beside it (PassDepth::previousInstances,
// previousVertices): each of its instances and each of its own vertices as the frame before left them, in its order.
// A queued draw's (Queued3dDraws) are taken as this frame's: their producers keep no frame before.
struct PreviousGeometry final {
    std::vector<Instance3D> instances;
    std::vector<Vertex3D> vertices;
};

// The 3D pass one camera draws: its viewport, its clip-from-world, and the items whose layers it draws: first the
// opaque, depth-tested ones near to far (fewer pixels shaded behind nearer ones; Bevy bins its Opaque3d by pipeline,
// material and mesh instead, bevy_core_pipeline/src/core_3d/mod.rs:172-188), then the blended, depth-tested ones far
// to near (Bevy's Transparent3d), then those not depth-tested far to near (overlays
// in the world); ties by source entity. Distance: the view-space z of the item's origin. Items that draw the same
// retained mesh with the same material (its value), blend, depth and cull are instances of one draw, each with its
// world, colour and flags (kInstanceNotShadowReceiver when it receives no shadow) (automatic batching, big-map
// declaration section 16, Design Invariant IN-1): the opaque ones
// wherever they stand (a draw where its nearest instance stands, its instances near to far), the others only when they
// are neighbours in that order. An item with geometry of its own (skinned) is a draw of its own. materials: the ones
// the items name (Extracted3dItems::materials, each value once); the pass holds those its draws name, each once, in the
// order they are first named. queued: the draws other Modules made for this camera (Queued3dDraws), each sorted into
// the same groups by its blend and depth test and its origin's distance (ties: by entity, a mesh item before a queued
// draw), a draw of its own with its instances in their order, its material put in by its value (AddMaterial); none:
// the pass is as without them. visibilityRanges: the ones the items that crossfade name (Extracted3dItems'), the pass's
// as they are; an item that crossfades and one that does not are never one draw (IN-1), and the first's draw
// crossfades. No level of detail is computed here: the pass carries the camera's position (lodPosition) and the ranges,
// the same whatever the distance (VS-1). Its lighting has the camera's part (ViewLightingOf), no lights. Its clip from
// world is ClipFromWorld3d's. previous: filled for a camera with TemporalAntiAliasing, each instance with the item's
// previousWorld (else its world) and each vertex of an item's own with its previousVertices (else its vertices), left
// as it is for another. nullopt: the camera is not valid or not a 3D camera.
[[nodiscard]] std::optional<Pass3D> Queue3d(const ExtractedCamera& camera, std::span<const Extracted3dItem> items,
                                            std::span<const ExtractedMaterial> materials, std::span<const Queued3dDraw> queued,
                                            std::span<const Math::Vec4> visibilityRanges = {}, PreviousGeometry* previous = nullptr);

} // namespace GYO::Engine::Render
