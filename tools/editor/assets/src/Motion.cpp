#include "editor/assets/Motion.hpp"

#include "JsonIn.hpp"
#include "editor/foundation/Files.hpp"
#include "editor/foundation/JsonRead.hpp"

#include "engine/asset/LoadContext.hpp"
#include "engine/base/Error.hpp"
#include "engine/model/FbxLoader.hpp"
#include "engine/model/Retarget.hpp"
#include "engine/os/Files.hpp"

#include <algorithm>
#include <span>
#include <utility>

namespace editor::assets {
namespace {

namespace Asset = GYO::Engine::Asset;
namespace Base = GYO::Engine::Base;
namespace Math = GYO::Engine::Math;
namespace Model = GYO::Engine::Model;

std::optional<SoundAt> SoundIn(const Json::Value& sounds, const std::string_view event) {
    const auto entry = ObjectIn(In(ObjectIn(In(ObjectIn(sounds), "events")), event));
    if (!entry) return std::nullopt;
    return SoundAt{detail::StringOr(*entry, "sound_asset_id"), NumberOr(*entry, "sync_seconds", 0), NumberOr(*entry, "gain", 1), detail::StringOr(*entry, "group")};
}

const AssetEvent* KnownAs(const std::vector<AssetEvent>& events, const std::string_view name) {
    const auto found = std::ranges::find(events, name, &AssetEvent::event);
    return found == events.end() ? nullptr : &*found;
}

// Each bound node where the clip's file has it, also one that the clip does not move.
Model::AnimationClip AsInFile(const Model::ModelData& source, const Model::AnimationClip& clip, const Model::ModelData& target,
                              const std::vector<Model::JointBinding>& bindings) {
    Model::AnimationClip laid;
    laid.name = clip.name;
    laid.duration = clip.duration;
    laid.nodeCount = static_cast<std::uint32_t>(target.nodes.size());
    for (const Model::JointBinding& one : bindings) {
        const auto found = std::ranges::find(clip.tracks, one.source, &Model::Track::node);
        Model::Track track = found == clip.tracks.end() ? Model::Track{} : *found;
        const auto orAtRest = [](auto& keys, const auto& rest) {
            if (keys.times.empty()) keys = {{0}, {rest}};
        };
        const Model::LocalTransform& rest = source.nodes[one.source].rest;
        orAtRest(track.translation, rest.translation);
        orAtRest(track.rotation, rest.rotation);
        orAtRest(track.scale, rest.scale);
        track.node = one.target;
        laid.tracks.push_back(std::move(track));
    }
    std::ranges::sort(laid.tracks, {}, &Model::Track::node);
    return laid;
}

// Where a mesh is in a pose: each of its corners.
template <class Add>
void EachCorner(const Model::ModelData& model, const Pose& pose, const Model::Mesh& mesh, const Add& add) {
    if (mesh.skin == Model::kNoSkin) {
        for (const Math::Vec3 corner : mesh.positions) add(Math::TransformPoint(pose[mesh.node], corner));
        return;
    }
    const Model::Skin& skin = model.skins[mesh.skin];
    Pose joints(skin.joints.size());
    for (std::size_t i = 0; i < joints.size(); ++i) joints[i] = Math::Multiply(pose[skin.joints[i]], skin.inverseBindMatrices[i]);
    for (std::size_t i = 0; i < mesh.positions.size(); ++i) {
        Math::Vec3 at{};
        float weights = 0;
        for (std::size_t one = 0; one < 4; ++one) {
            const float weight = mesh.vertexWeights[i][one];
            if (weight == 0) continue;
            at = at + Math::TransformPoint(joints[mesh.vertexJoints[i][one]], mesh.positions[i]) * weight;
            weights += weight;
        }
        if (weights > 0) add(at);
    }
}

} // namespace

Result<std::shared_ptr<const Model::ModelData>> ReadClips(const std::string_view bytes) {
    Asset::LoadContext context(Asset::AssetId("shown"), "shown", Model::FbxLoader::kDefaultMaxBytes);
    auto loaded = Model::FbxLoader().Load(std::as_bytes(std::span(bytes.data(), bytes.size())), {.meshes = false, .textures = false, .tangents = false}, context);
    if (!loaded) return Base::Err(Error::Make(ErrorCode::InvalidFormat, "the game cannot read it", std::string(ToString(loaded.error().code)) + " " + loaded.error().detail));
    if (loaded->clips.empty()) return Base::Err(Error::Make(ErrorCode::InvalidFormat, "there is no clip in it"));
    return std::make_shared<const Model::ModelData>(std::move(*loaded));
}

const std::optional<ClipLengths::Lengths>& ClipLengths::Of(const std::string& file) {
    const auto status = GYO::Engine::OS::Files::Stat(file);
    Known now;
    if (status) {
        now.size = status->sizeBytes;
        now.modified = status->modifiedSinceUnixEpoch;
    }
    const auto known = known_.find(file);
    if (status && known != known_.end() && known->second.size == now.size && known->second.modified == now.modified) return known->second.lengths;
    const auto bytes = ReadTextIfPresent(file, Model::FbxLoader::kDefaultMaxBytes);
    const auto clips = bytes && *bytes ? std::optional(ReadClips(**bytes)) : std::nullopt;
    if (clips && *clips) {
        now.lengths.emplace();
        for (const auto& clip : (**clips)->clips) now.lengths->emplace(clip.name, clip.duration); // the first of a name, as FindClip
    }
    return known_.insert_or_assign(file, std::move(now)).first->second.lengths;
}

std::optional<Model::AnimationClip> ClipOn(const Model::ModelData& source, const Model::AnimationClip& clip, const Model::ModelData& target,
                                          const bool isTogether) {
    const auto bound = Model::BindByName(source.nodes, target.nodes);
    if (!bound) return std::nullopt;
    // As the game has it: every joint is to be moved. Another part may hang on one that is, as those of a gun do.
    const auto isMoved = [&](const std::uint32_t node) { return std::ranges::find(bound->unmatchedTarget, node) == bound->unmatchedTarget.end(); };
    const bool isWhole = std::ranges::all_of(target.skins, [&](const Model::Skin& skin) { return std::ranges::all_of(skin.joints, isMoved); });
    const auto isNamed = [&](const Model::JointBinding& one) { return target.nodes[one.target].parent != Model::kNoParent; }; // every file has a root
    if (!isWhole || std::ranges::none_of(bound->bindings, isNamed)) return std::nullopt;
    if (isTogether) return AsInFile(source, clip, target, bound->bindings);
    auto moved = Model::Retarget(source.nodes, target.nodes, clip, bound->bindings);
    return moved ? std::optional(std::move(*moved)) : std::nullopt;
}

Pose PoseOf(const Model::ModelData& model, const Model::AnimationClip* const clip, const double seconds, const Model::Wrap wrap) {
    std::vector<Model::LocalTransform> local(model.nodes.size());
    if (clip != nullptr) Model::SampleClip(model.nodes, *clip, static_cast<float>(seconds), wrap, local);
    else Model::RestPose(model.nodes, local);
    Pose pose(model.nodes.size());
    Model::ComputeModelSpace(model.nodes, local, pose);
    return pose;
}

Math::Aabb BoundsOf(const Model::ModelData& model, const Pose& pose) {
    Math::Aabb bounds{};
    bool isFirst = true;
    const auto add = [&](const Math::Vec3 at) {
        if (std::exchange(isFirst, false)) bounds = {at, at};
        Math::Vec3& low = bounds.minimum;
        Math::Vec3& high = bounds.maximum;
        low = {std::min(low.x, at.x), std::min(low.y, at.y), std::min(low.z, at.z)};
        high = {std::max(high.x, at.x), std::max(high.y, at.y), std::max(high.z, at.z)};
    };
    for (const Model::Mesh& mesh : model.meshes) EachCorner(model, pose, mesh, add);
    if (!isFirst) return bounds;
    for (const Math::Matrix4& node : pose) add(Math::TransformPoint(node, {}));
    return bounds;
}

std::vector<Moment> MomentsOf(const AssetKind& kind, const SoundingTexts& texts, const std::string_view model, const std::string_view clip,
                              const std::vector<std::string>& named) {
    std::vector<Moment> moments;
    if (!kind.markers) return moments;
    const auto soundsFile = Json::Parse(texts.sounds.value_or("{}"));
    const auto soundOf = [&](const std::string_view event) { return soundsFile ? SoundIn(soundsFile->Root(), event) : std::nullopt; };
    if (kind.sounds) {
        for (const AssetEvent& event : kind.sounds->events) {
            const auto isIn = [&](const std::string& member) {
                const auto steps = detail::StepsOf(member);
                return steps && std::ranges::find(*steps, detail::PathStep(std::string_view(event.at))) != steps->end();
            };
            if (event.at.empty() || std::ranges::any_of(named, isIn)) moments.push_back({.event = event.event, .known = &event, .sound = soundOf(event.event)});
        }
    }
    const auto first = static_cast<std::ptrdiff_t>(moments.size());
    const auto file = Json::Parse(texts.markers.value_or("{}"));
    const auto clips = file ? ListIn(ObjectIn(file->Root()), "clips") : std::nullopt;
    if (!clips) return moments;
    std::size_t index = 0;
    for (const Json::Value value : *clips) {
        const std::string in = detail::JoinPlace("clips", index++);
        const auto entry = ObjectIn(value);
        if (!entry || detail::StringOr(*entry, "model_asset_id") != model || detail::StringOr(*entry, "clip") != clip) continue;
        const auto events = ListIn(entry, "events");
        if (!events) continue;
        std::size_t at = 0;
        for (const Json::Value one : *events) {
            const std::string place = detail::JoinPlace(detail::Join(in, "events"), at++);
            const auto object = ObjectIn(one);
            if (!object) continue;
            std::string event = detail::StringOr(*object, "event");
            Moment moment{.event = event, .seconds = NumberOr(*object, "seconds", 0), .place = place, .known = KnownAs(kind.markers->events, event), .sound = soundOf(event)};
            moments.push_back(std::move(moment));
        }
    }
    std::stable_sort(moments.begin() + first, moments.end(), [](const Moment& one, const Moment& other) { return one.seconds < other.seconds; });
    return moments;
}

std::string ClipAt(const SoundingTexts& texts, const std::string_view member) {
    const auto file = Json::Parse(texts.markers.value_or("{}"));
    const auto clips = file ? ListIn(ObjectIn(file->Root()), "clips") : std::nullopt;
    if (!clips) return {};
    std::size_t index = 0;
    for (const Json::Value value : *clips) {
        const auto entry = ObjectIn(value);
        if (member.starts_with(detail::JoinPlace("clips", index++))) return entry ? detail::StringOr(*entry, "model_asset_id") : std::string();
    }
    return {};
}

} // namespace editor::assets
