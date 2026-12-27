#include "engine/render/Pipeline3d.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <compare>
#include <map>
#include <numeric>
#include <memory>
#include <utility>
#include <variant>

#include "engine/base/Assert.hpp"
#include "engine/math/linear/Vec4.hpp"
#include "engine/render/Compose.hpp"
#include "engine/render/Lights.hpp"
#include "engine/world_asset/AssetView.hpp"

namespace GYO::Engine::Render {

namespace {

// What two items must share to be instances of one draw (IN-1): the retained mesh (Bevy's BatchCompareData, the mesh
// asset, bevy_pbr/src/render/mesh.rs:2910), the material (Bevy's material bind group, :2892-2899; here its value: one
// index of Extracted3dItems::materials is one value) and the pipeline (blend, depth, cull, and whether it crossfades:
// the dithered variants, Bevy's VISIBILITY_RANGE_DITHER pipeline key; Bevy's pipeline id,
// bevy_render/src/batching/mod.rs:41-52). The world, the colour and the visibility range go with each instance.
struct BatchKey final {
    std::uint32_t mesh = 0;
    std::uint32_t material = 0;
    BlendMode blend = BlendMode::Opaque;
    bool depthTest = true;
    bool depthWrite = true;
    CullMode cull = CullMode::None;
    bool crossfade = false;

    friend auto operator<=>(const BatchKey&, const BatchKey&) = default;
};

BatchKey KeyOf(const Extracted3dItem& item) {
    BatchKey key;
    key.mesh = item.mesh.value;
    key.material = item.material;
    key.blend = item.blend;
    key.depthTest = item.depthTest;
    key.depthWrite = item.depthWrite;
    key.cull = item.cull;
    key.crossfade = item.crossfade;
    return key;
}

} // namespace

std::vector<Vertex3D> MeshVertices(const Model::Mesh& mesh) {
    std::vector<Vertex3D> out(mesh.positions.size());
    for (std::size_t i = 0; i < out.size(); ++i) {
        out[i].position = mesh.positions[i];
        if (i < mesh.normals.size()) out[i].normal = mesh.normals[i];
        if (i < mesh.uvs.size()) out[i].uv = mesh.uvs[i];
        if (i < mesh.tangents.size()) {
            const std::array<float, 4>& t = mesh.tangents[i];
            out[i].tangent = Math::Vec4{t[0], t[1], t[2], t[3]};
        }
    }
    return out;
}

Math::Vec3 TransformNormal(const Math::Matrix4& m, const Math::Vec3 normal) noexcept {
    // The 3x3's columns; its cofactor matrix's columns are their cross products, and cofactor = det * inverse-transpose.
    const Math::Vec3 c0{m.values[0], m.values[1], m.values[2]};
    const Math::Vec3 c1{m.values[4], m.values[5], m.values[6]};
    const Math::Vec3 c2{m.values[8], m.values[9], m.values[10]};
    const Math::Vec3 c12 = Math::Cross(c1, c2);
    const Math::Vec3 cofactor = c12 * normal.x + Math::Cross(c2, c0) * normal.y + Math::Cross(c0, c1) * normal.z;
    const float det = Math::Dot(c0, c12);
    return Math::NormalizeOrZero(det < 0.0F ? cofactor * -1.0F : cofactor);
}

Math::Vec4 TransformTangent(const Math::Matrix4& m, const Math::Vec4 tangent) noexcept {
    const Math::Vec3 t = Math::NormalizeOrZero(Math::TransformVector(m, Math::Vec3{tangent.x, tangent.y, tangent.z}));
    const Math::Vec3 c0{m.values[0], m.values[1], m.values[2]};
    const Math::Vec3 c1{m.values[4], m.values[5], m.values[6]};
    const Math::Vec3 c2{m.values[8], m.values[9], m.values[10]};
    const float det = Math::Dot(c0, Math::Cross(c1, c2));
    return Math::Vec4{t.x, t.y, t.z, det < 0.0F ? -tangent.w : tangent.w};
}

ResolvedModel ResolveModel(const ModelRef& model, const WorldAsset::AssetView* view) {
    ResolvedModel out;
    if (const auto* handle = std::get_if<Asset::Handle<Model::ModelData>>(&model)) {
        out.key.asset = handle->Id().Text();
        out.key.life = Asset::Detail::HandleAccess::Life(*handle);
        if (view != nullptr && !out.key.asset.empty()) {
            out.data = view->Get(*handle);
            out.key.revision = view->Revision(*handle);
        }
    } else if (const auto* held = std::get_if<std::shared_ptr<const Model::ModelData>>(&model)) {
        out.current = *held;
        out.holder = out.current;
        out.data = out.current.get();
        out.key.held = out.data;
    } else if (const auto& handed = std::get<std::shared_ptr<HandedModel>>(model)) {
        out.current = handed->Model();
        out.holder = handed;
        out.handed = handed;
        out.data = out.current.get();
        out.key.held = handed.get();
    }
    return out;
}

void HandedModel::TakeVertices() {
    const std::lock_guard lock(mutex_);
    if (taken_ || model_ == nullptr) return;
    auto left = std::make_shared<Model::ModelData>();
    left->nodes = model_->nodes;
    left->skins = model_->skins;
    left->clips = model_->clips;
    left->materials = model_->materials;
    left->meshes.reserve(model_->meshes.size());
    for (const Model::Mesh& mesh : model_->meshes) {
        if (mesh.skin != Model::kNoSkin) {
            left->meshes.push_back(mesh);
            continue;
        }
        Model::Mesh stays;
        stays.name = mesh.name;
        stays.node = mesh.node;
        stays.material = mesh.material;
        stays.skin = mesh.skin;
        left->meshes.push_back(std::move(stays));
    }
    model_ = std::move(left);
    taken_ = true;
}

bool HasGeometry(const Model::Mesh& mesh) noexcept {
    return !mesh.positions.empty() && !mesh.indices.empty() && mesh.indices.size() % 3 == 0;
}

std::optional<MeshId> RenderModelMeshes::Use(const ModelMeshKey& key, const Model::Mesh& mesh, std::shared_ptr<const void> holder,
                                             RenderMeshes& meshes, std::uint32_t& indexCount, const bool whileHeld) {
    auto found = entries_.find(key);
    if (found == entries_.end()) {
        if (!HasGeometry(mesh)) return std::nullopt;
        // This frame's bytes are spent: a later frame makes it.
        if (bytesPerFrame_ && bytesThisFrame_ >= *bytesPerFrame_) {
            ++waitingThisFrame_;
            return std::nullopt;
        }
        // A new life or a reload of the asset: the old value's meshes can never be drawn again (as RenderImages).
        for (auto it = entries_.begin(); key.held == nullptr && it != entries_.end();) {
            if (it->first.held == nullptr && it->first.asset == key.asset &&
                (it->first.life != key.life || it->first.revision != key.revision)) {
                meshes.Release(it->second.mesh);
                it = entries_.erase(it);
            } else {
                ++it;
            }
        }
        const MeshId id = meshes.Create(MeshVertices(mesh), mesh.indices);
        bytesThisFrame_ += mesh.positions.size() * sizeof(Vertex3D) + mesh.indices.size() * sizeof(std::uint32_t);
        found = entries_.emplace(key, Entry{id, static_cast<std::uint32_t>(mesh.indices.size()), std::move(holder), false, whileHeld}).first;
    }
    found->second.used = true;
    indexCount = found->second.indexCount;
    return found->second.mesh;
}

void RenderModelMeshes::EndFrame(RenderMeshes& meshes) {
    bytesThisFrame_ = 0;
    waiting_ = waitingThisFrame_;
    waitingThisFrame_ = 0;
    // How many of this cache's entries hold each handed holder: the holder is held elsewhere when it has more owners.
    std::map<const void*, long> ours;
    for (const auto& [key, entry] : entries_) {
        if (entry.whileHeld) ++ours[entry.holder.get()];
    }
    for (auto it = entries_.begin(); it != entries_.end();) {
        const bool gone = it->second.whileHeld ? it->second.holder.use_count() <= ours[it->second.holder.get()]
                                               : it->first.held != nullptr && !it->second.used;
        if (gone) {
            meshes.Release(it->second.mesh);
            it = entries_.erase(it);
            continue;
        }
        it->second.used = false;
        ++it;
    }
}

std::vector<Vertex3D> SkinVertices(const Model::ModelData& model, const Model::Mesh& mesh, const std::span<const Math::Matrix4> nodes) {
    const Model::Skin& skin = model.skins[mesh.skin];
    // The joint palette: nodes[joint] x inverseBind(joint), once per joint for this mesh (a model whose skin is shared
    // by several meshes computes it once per mesh; RC-RD 6 covers the cost).
    std::vector<Math::Matrix4> palette(skin.joints.size());
    for (std::size_t j = 0; j < palette.size(); ++j) palette[j] = Math::Multiply(nodes[skin.joints[j]], skin.inverseBindMatrices[j]);
    std::vector<Vertex3D> out = MeshVertices(mesh);
    for (std::size_t v = 0; v < out.size() && v < mesh.vertexJoints.size() && v < mesh.vertexWeights.size(); ++v) {
        const auto& joints = mesh.vertexJoints[v];
        const auto& weights = mesh.vertexWeights[v];
        // The vertex's skin matrix: its influences' palette matrices blended by their weights (as Bevy's skin_model,
        // bevy_pbr/src/render/skinning.wesl): the position by it, the normal by its inverse-transpose, the tangent by it.
        Math::Matrix4 blended = Math::Zero();
        float total = 0.0F;
        for (std::size_t k = 0; k < 4; ++k) {
            const float w = weights[k];
            if (w == 0.0F) continue;
            const Math::Matrix4& m = palette[joints[k]];
            for (std::size_t e = 0; e < 16; ++e) blended.values[e] += m.values[e] * w;
            total += w;
        }
        // No influence: the vertex sits at the mesh's node as a mesh without a skin does (model.zh-Hant.md 2.1),
        // brought into model space here because a skinned mesh's world is the entity's alone (PlaceMesh).
        if (total == 0.0F) {
            if (mesh.node >= nodes.size()) continue;
            blended = nodes[mesh.node];
        }
        out[v].position = Math::TransformPoint(blended, out[v].position);
        out[v].normal = TransformNormal(blended, out[v].normal);
        out[v].tangent = TransformTangent(blended, out[v].tangent);
    }
    return out;
}

Math::Matrix4 PlaceMesh(const Math::Matrix4& global, const Model::Mesh& mesh, const std::span<const Math::Matrix4> nodes) {
    if (mesh.skin != Model::kNoSkin) return global;
    return mesh.node < nodes.size() ? Math::Multiply(global, nodes[mesh.node]) : global;
}

std::uint32_t AddVisibilityRange(std::vector<Math::Vec4>& ranges, const VisibilityRange& range) {
    const Math::Vec4 value = VisibilityRangeVec4(range);
    const auto same = std::find_if(ranges.begin(), ranges.end(), [&value](const Math::Vec4& v) {
        return v.x == value.x && v.y == value.y && v.z == value.z && v.w == value.w;
    });
    if (same != ranges.end()) return static_cast<std::uint32_t>(same - ranges.begin());
    ranges.push_back(value);
    return static_cast<std::uint32_t>(ranges.size() - 1);
}

Math::Matrix4 ClipFromWorld3d(const ExtractedCamera& camera) noexcept {
    return camera.taa ? camera.taa->jitteredClipFromWorld : camera.view.clipFromWorld;
}

std::optional<Pass3D> Queue3d(const ExtractedCamera& camera, const std::span<const Extracted3dItem> items,
                              const std::span<const ExtractedMaterial> materials, const std::span<const Queued3dDraw> queued,
                              const std::span<const Math::Vec4> visibilityRanges, PreviousGeometry* previous) {
    if (!camera.is3d || !camera.computed.valid || !camera.view.valid) return std::nullopt;
    // The camera's view (camera's CM-7): world to clip space for the pass, view space for the distances.
    const Math::Matrix4& viewFromWorld = camera.view.viewFromWorld;
    Pass3D pass;
    pass.target = PhaseTarget(camera, CameraPhase::Opaque);
    pass.depth = camera.depth;
    const Camera::Viewport& vp = camera.computed.viewport;
    pass.viewport = PixelRect{static_cast<std::uint32_t>(vp.position.x), static_cast<std::uint32_t>(vp.position.y),
                              static_cast<std::uint32_t>(vp.size.x), static_cast<std::uint32_t>(vp.size.y)};
    pass.clipFromWorld = ClipFromWorld3d(camera);
    // The camera's GlobalTransform (a valid view's view point has an inverse, CameraView) and its position, for a
    // material's vertex stage (a billboard's axes, a level of detail's distance).
    const std::optional<Math::Matrix4> worldFromView = Math::Inverse(viewFromWorld);
    const bool hasWorldFromView = worldFromView.has_value();
    if (worldFromView) {
        pass.worldFromView = *worldFromView;
        pass.lodPosition = Math::TransformPoint(*worldFromView, Math::Vec3{});
    }
    pass.visibilityRanges.assign(visibilityRanges.begin(), visibilityRanges.end());
    pass.clearDepth = camera.clearDepth;
    // Only where a nearClipPlane is in force, slanted or square to the view: the two projections differ. A plane that
    // falls on nearClip itself may round either way, and then only what is nearer than nearClip is cut or clamped by it.
    pass.clipDepth = camera.computed.clipFromView.values != camera.computed.ordinaryClipFromView.values;
    // The camera's part of the lighting; its lights are mesh_render's (LightsFor).
    pass.lighting = ViewLightingOf(camera);
    // Its sky (C declaration 4.3 point 3), after the opaque depth-tested draws (group 0 below, drawsBefore at the end).
    // Without a view to world or a projection to undo, no sky.
    if (camera.skybox && hasWorldFromView) {
        // Without its nearClipPlane: the sky takes each pixel's direction through its point on the near plane, which the
        // directions along that plane or away from it never meet.
        if (const std::optional<Math::Matrix4> viewFromClip = Math::Inverse(camera.computed.ordinaryClipFromView)) {
            pass.skybox = PassSkybox{camera.skybox->cube, camera.skybox->brightness * camera.exposure, camera.skybox->cubeFromWorld,
                                     *viewFromClip, 0};
        }
    }

    // 0: opaque and depth-tested, near to far; 1: blended and depth-tested, far to near; 2: not depth-tested, far to near.
    // An entry is a mesh item (items[index]) or a queued draw (queued[index]), sorted alike (RD-26).
    struct Entry {
        std::size_t index;
        int group;
        float distance;
        bool queued;
    };
    const auto groupOf = [](const bool depthTest, const BlendMode blend) { return !depthTest ? 2 : (blend == BlendMode::Opaque ? 0 : 1); };
    const auto distanceOf = [&viewFromWorld](const Math::Vec3 origin) { return Math::TransformPoint(viewFromWorld, origin).z; };
    std::vector<Entry> order;
    for (std::size_t i = 0; i < items.size(); ++i) {
        const Extracted3dItem& item = items[i];
        if ((item.layers & camera.layers) == 0) continue;
        if (std::binary_search(camera.culled.begin(), camera.culled.end(), item.entity)) continue;
        if (item.mesh == MeshId{} && item.indices.empty()) continue;
        if (SamplesUndrawn(camera, materials[item.material].textures)) continue;
        const Math::Vec3 origin{item.world.values[12], item.world.values[13], item.world.values[14]};
        order.push_back(Entry{i, groupOf(item.depthTest, item.blend), distanceOf(origin), false});
    }
    // The producer chose its camera already (layers, frustum): only a draw of nothing, or of a picture this camera
    // cannot sample, is left out.
    for (std::size_t i = 0; i < queued.size(); ++i) {
        const Queued3dDraw& draw = queued[i];
        if (draw.instances.empty() || (draw.mesh == MeshId{} && draw.indices.empty())) continue;
        if (SamplesUndrawn(camera, draw.material.textures)) continue;
        order.push_back(Entry{i, groupOf(draw.depthTest, draw.blend), distanceOf(draw.origin), true});
    }
    const auto entityOf = [&](const Entry& e) { return e.queued ? queued[e.index].entity : items[e.index].entity; };
    std::sort(order.begin(), order.end(), [&](const Entry& a, const Entry& b) {
        if (a.group != b.group) return a.group < b.group;
        if (a.distance != b.distance) return a.group == 0 ? a.distance < b.distance : a.distance > b.distance;
        if (entityOf(a) != entityOf(b)) return entityOf(a) < entityOf(b);
        if (a.queued != b.queued) return !a.queued;
        return a.index < b.index;
    });

    // Automatic batching (big-map declaration section 16; Bevy's batch_and_prepare_*_render_phase,
    // bevy_render/src/batching/): each batch is one draw, its items the draw's instances. The opaque group is binned by
    // key (Bevy's Opaque3d bins, no_gpu_preprocessing.rs:122-154): a bin is made where its nearest item stands, so the
    // bins are drawn by their nearest instance and a pass where nothing shares a key is drawn as before. The blended and
    // the not depth-tested are sorted phases: only neighbours with the same key join (Bevy's batching/mod.rs:236-243),
    // so the far-to-near order holds. Items with geometry of their own (skinned on the CPU) never join, nor does a queued
    // draw join or take anything in (it is a draw made already).
    // batchOf[k]: the batch of order[k]; firstOf[b]: the entry (of order) that opened batch b (its draw's state).
    std::vector<std::size_t> batchOf(order.size());
    std::vector<std::size_t> firstOf;
    std::map<BatchKey, std::size_t> bins;
    for (std::size_t k = 0; k < order.size(); ++k) {
        const Entry& e = order[k];
        if (e.queued || items[e.index].mesh == MeshId{}) {
            batchOf[k] = firstOf.size();
            firstOf.push_back(k);
            continue;
        }
        const BatchKey key = KeyOf(items[e.index]);
        if (e.group == 0) {
            const auto [bin, made] = bins.try_emplace(key, firstOf.size());
            if (made) firstOf.push_back(k);
            batchOf[k] = bin->second;
            continue;
        }
        // An item with geometry of its own has mesh 0 in its key, so it never matches an item with a mesh.
        const Entry* last = firstOf.empty() ? nullptr : &order[firstOf.back()];
        if (last != nullptr && !last->queued && KeyOf(items[last->index]) == key) {
            batchOf[k] = firstOf.size() - 1;
        } else {
            batchOf[k] = firstOf.size();
            firstOf.push_back(k);
        }
    }

    // Each batch's instances in one range, in the order of its items (near to far in a bin), a queued draw's in its
    // own order: a count, then a fill.
    const auto instancesOf = [&](const Entry& e) { return e.queued ? queued[e.index].instances.size() : std::size_t{1}; };
    std::vector<std::uint32_t> offsetOf(firstOf.size() + 1, 0);
    for (std::size_t k = 0; k < order.size(); ++k) offsetOf[batchOf[k] + 1] += static_cast<std::uint32_t>(instancesOf(order[k]));
    for (std::size_t b = 0; b < firstOf.size(); ++b) offsetOf[b + 1] += offsetOf[b];
    std::vector<std::uint32_t> cursor(offsetOf.begin(), offsetOf.end() - 1);
    pass.instances.resize(offsetOf.back());
    const bool motion = previous != nullptr && camera.history.has_value();
    if (motion) previous->instances.resize(offsetOf.back());
    for (std::size_t k = 0; k < order.size(); ++k) {
        std::uint32_t& at = cursor[batchOf[k]];
        if (order[k].queued) {
            for (const Instance3D& instance : queued[order[k].index].instances) {
                if (motion) previous->instances[at] = instance;
                pass.instances[at++] = instance;
            }
            continue;
        }
        const Extracted3dItem& item = items[order[k].index];
        GYO_ASSERT((!item.crossfade || item.visibilityRange < visibilityRanges.size()) && "an item that crossfades names a range of its extract");
        const Instance3D instance{item.world, item.color, item.receivesShadows ? 0U : kInstanceNotShadowReceiver, item.visibilityRange};
        if (motion) {
            previous->instances[at] = instance;
            previous->instances[at].world = item.previousWorld.value_or(item.world);
        }
        pass.instances[at++] = instance;
    }

    // The materials the draws name, each once, in the order they are first named: passOf[m] is item material m's index
    // in the pass's. The items' are each one value already (their extract's AddMaterial): put in as they are, unless a
    // queued draw's, which may equal one of them, is there too.
    std::map<std::uint32_t, std::uint32_t> passOf;
    const auto itemMaterial = [&](const std::uint32_t m) {
        const auto [named, added] = passOf.try_emplace(m, 0);
        if (added) {
            if (queued.empty()) {
                named->second = static_cast<std::uint32_t>(pass.materials.size());
                pass.materials.push_back(materials[m]);
            } else {
                named->second = AddMaterial(pass.materials, materials[m]);
            }
        }
        return named->second;
    };
    const auto geometry = [&pass, motion, previous](Draw3D& draw, const MeshId mesh, const std::uint32_t indexCount, const std::vector<Vertex3D>& vertices,
                                                   const std::vector<std::uint32_t>& indices, const std::vector<Vertex3D>& previousVertices) {
        if (mesh != MeshId{}) {
            draw.mesh = mesh;
            draw.indexCount = indexCount;
            return;
        }
        draw.vertexOffset = static_cast<std::uint32_t>(pass.vertices.size());
        draw.indexOffset = static_cast<std::uint32_t>(pass.indices.size());
        draw.indexCount = static_cast<std::uint32_t>(indices.size());
        pass.vertices.insert(pass.vertices.end(), vertices.begin(), vertices.end());
        pass.indices.insert(pass.indices.end(), indices.begin(), indices.end());
        if (motion) {
            const std::vector<Vertex3D>& before = previousVertices.size() == vertices.size() ? previousVertices : vertices;
            previous->vertices.insert(previous->vertices.end(), before.begin(), before.end());
        }
    };
    pass.draws.reserve(firstOf.size());
    for (std::size_t b = 0; b < firstOf.size(); ++b) {
        const Entry& e = order[firstOf[b]];
        Draw3D draw;
        draw.instanceOffset = offsetOf[b];
        draw.instanceCount = offsetOf[b + 1] - offsetOf[b];
        if (e.queued) {
            const Queued3dDraw& q = queued[e.index];
            draw.material = AddMaterial(pass.materials, q.material);
            draw.blend = q.blend;
            draw.depthTest = q.depthTest;
            draw.depthWrite = q.depthWrite;
            draw.cull = q.cull;
            geometry(draw, q.mesh, q.indexCount, q.vertices, q.indices, q.vertices);
        } else {
            const Extracted3dItem& item = items[e.index];
            GYO_ASSERT(item.material < materials.size() && "an item names a material of its extract");
            draw.material = itemMaterial(item.material);
            draw.blend = item.blend;
            draw.depthTest = item.depthTest;
            draw.depthWrite = item.depthWrite;
            draw.cull = item.cull;
            draw.crossfade = item.crossfade;
            geometry(draw, item.mesh, item.indexCount, item.vertices, item.indices, item.previousVertices);
        }
        pass.draws.push_back(draw);
        if (pass.skybox && e.group == 0) pass.skybox->drawsBefore = pass.draws.size();
    }
    return pass;
}

} // namespace GYO::Engine::Render
