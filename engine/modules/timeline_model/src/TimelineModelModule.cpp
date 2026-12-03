#include "engine/timeline_model/TimelineModelModule.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "engine/kernel/Params.hpp"
#include "engine/kernel/Registry.hpp"
#include "engine/asset/AssetLoadFailure.hpp"
#include "engine/model/Animation.hpp"
#include "engine/model/ModelData.hpp"
#include "engine/timeline/Sample.hpp"
#include "engine/transform/Transform.hpp"
#include "engine/world_asset/AssetRequests.hpp"
#include "engine/world_asset/AssetView.hpp"
#include "engine/world_timeline/WorldTimelineModule.hpp"

namespace GYO::Engine::TimelineModel {

namespace {

using SystemResult = Base::Result<void, Kernel::KernelError>;
using WorldTimeline::TimelineIssue;
using WorldTimeline::TimelineIssueCode;

// FollowModelNodes's memory (a Local): a Handle per model asset id, so each model is requested once, and the pose
// buffer.
struct FollowState final {
    std::vector<std::pair<std::string, Asset::Handle<Model::ModelData>>> models;
    std::vector<Model::LocalTransform> pose;

    const Asset::Handle<Model::ModelData>& HandleOf(const std::string& id, const WorldAsset::AssetRequests& requests) {
        for (const auto& entry : models) {
            if (entry.first == id) return entry.second;
        }
        models.emplace_back(id, requests.Load<Model::ModelData>(Asset::AssetId(id)));
        return models.back().second;
    }
};

// The node's pose in model space: parent * local up the chain, by translation, rotation and scale (exact for
// uniform scales).
Model::LocalTransform ModelSpaceOf(const std::vector<Model::Node>& nodes, const std::vector<Model::LocalTransform>& pose,
                                   std::uint32_t node) {
    Model::LocalTransform out = pose[node];
    for (std::uint32_t parent = nodes[node].parent; parent != Model::kNoParent; parent = nodes[parent].parent) {
        const Model::LocalTransform& p = pose[parent];
        out.translation = p.translation + Math::Rotate(p.rotation, Math::Vec3{p.scale.x * out.translation.x,
                                                                              p.scale.y * out.translation.y,
                                                                              p.scale.z * out.translation.z});
        out.rotation = Math::Multiply(p.rotation, out.rotation);
        out.scale = Math::Vec3{p.scale.x * out.scale.x, p.scale.y * out.scale.y, p.scale.z * out.scale.z};
    }
    return out;
}

// The segment that decides the pose at time t: the one playing, else the last one that has ended (held at its end, as
// a curve holds its last key); none before the first.
struct Choice final {
    const Timeline::Segment* segment = nullptr;
    float at = 0.0F; // the timeline time it is sampled at
};
Choice ChooseSegment(const Timeline::Segments& segments, const float t) {
    Choice ended;
    for (const Timeline::Segment& segment : segments) {
        if (Timeline::Plays(segment, t)) return Choice{&segment, t};
        if (segment.end <= t && (ended.segment == nullptr || ended.segment->end <= segment.end)) {
            ended = Choice{&segment, segment.end};
        }
    }
    return ended;
}

SystemResult FollowModelNodes(
    Kernel::Query<Kernel::Read<WorldTimeline::TimelinePlayer>, Kernel::Write<WorldTimeline::TimelineStatus>> players,
    Kernel::Query<Kernel::Read<WorldTimeline::TimelineBindings>> bindings,
    Kernel::Query<Kernel::Write<Transform::Transform>> targets, Kernel::Res<WorldAsset::AssetView> assets,
    Kernel::Res<WorldAsset::AssetRequests> requests, Kernel::Local<FollowState> state,
    Kernel::Local<WorldTimeline::TimelineWrites> writes) {
    players.ForEach([&](const Kernel::EntityId id, const WorldTimeline::TimelinePlayer& player,
                        Kernel::Mut<WorldTimeline::TimelineStatus> status) {
        const Timeline::Timeline* timeline = WorldTimeline::TimelineOf(player, *assets);
        if (timeline == nullptr) return;
        const auto& tracks = timeline->Data().tracks;
        for (std::size_t i = 0; i < tracks.size(); ++i) {
            const Timeline::Track& track = tracks[i];
            const auto* segments = std::get_if<Timeline::Segments>(&track.body);
            if (segments == nullptr || track.kind != kModelNodeKind) continue;
            const Choice choice = ChooseSegment(*segments, player.playhead.time);
            if (choice.segment == nullptr) continue;
            const Timeline::Segment& segment = *choice.segment;
            const auto issue = [&](const TimelineIssueCode code) {
                status.Get().issues.push_back(TimelineIssue{static_cast<std::uint32_t>(i), code});
            };
            const WorldTimeline::TimelineBindings* table = bindings.Get<WorldTimeline::TimelineBindings>(id);
            const std::optional<Kernel::EntityId> bound = table != nullptr ? table->Find(track.binding) : std::nullopt;
            if (!bound) {
                issue(TimelineIssueCode::NoBinding);
                continue;
            }
            const auto index = static_cast<std::uint32_t>(i);
            if (!writes->Needs(id, index, status.Read(), player.playhead.time, *bound)) continue;
            const Asset::Handle<Model::ModelData>& handle = state->HandleOf(segment.asset, *requests);
            const Model::ModelData* model = assets->Get(handle);
            if (model == nullptr) {
                // Not loaded yet: the Transform keeps what it had. Failed: what the segment reads is not there.
                if (assets->State(handle) == Asset::AssetState::Failed) issue(TimelineIssueCode::NoSource);
                continue;
            }
            const std::optional<std::uint32_t> clip = model->FindClip(segment.clip);
            const std::optional<std::uint32_t> node = model->FindNode(segment.payload.empty() ? track.binding : segment.payload);
            if (!clip || !node) {
                issue(TimelineIssueCode::NoSource);
                continue;
            }
            Kernel::Mut<Transform::Transform> target = targets.GetMut<Transform::Transform>(*bound);
            if (!target) {
                issue(TimelineIssueCode::NoTarget);
                continue;
            }
            state->pose.resize(model->nodes.size());
            Model::SampleClip(model->nodes, model->clips[*clip], Timeline::ClipTime(segment, choice.at), Model::Wrap::Clamp,
                              state->pose);
            const Model::LocalTransform placed = ModelSpaceOf(model->nodes, state->pose, *node);
            Transform::Transform& written = target.Get();
            written.translation = placed.translation;
            written.rotation = placed.rotation;
            written.scale = placed.scale;
            writes->Written(id, index, status.Read(), player.playhead.time, *bound);
        }
    });
    return {};
}

} // namespace

void TimelineModelModule::Build(Orchestration::WorldSetup& setup) {
    Kernel::SystemOptions system = WorldTimeline::TimelineSystemOptions(setup, kModelNodeKind);
    setup.Registrar().AddSystem<&FollowModelNodes>(std::move(system));
}

} // namespace GYO::Engine::TimelineModel
