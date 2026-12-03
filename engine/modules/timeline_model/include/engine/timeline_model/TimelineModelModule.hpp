#pragma once

// timeline_model (docs/architecture/target/v2/timeline.zh-Hant.md section 4.1): the glue between world_timeline and
// model, as window_camera is between window and camera. A segment track of kind kModelNodeKind makes its bound
// entity follow one node of a model's clip: the segment's asset is the model's asset id, its clip the clip's name and
// its payload the node's name (empty: the track's binding name). The node, posed by the clip at the segment's clip
// time, in the model's space, is written into the bound entity's Transform. So a camera path animated in Blender and
// exported as FBX drives a camera (cutscene declaration Q4 B).
//
// It writes on the frames world_timeline's TimelineStatus::writing says (world_timeline's WriteTracks). Which segment
// decides: the first one playing; else the last one that has ended, held at its end (as a curve holds its
// last key, so a timeline played to its end or skipped leaves the camera at the path's end); none before the first.
// The node's pose in model space is composed from its ancestors' local translations, rotations and scales: exact
// for uniform scales, as the model Module's IK takes them. Before the model is loaded the Transform keeps what it
// had. Issues of the track (TimelineStatus::issues): a missing binding (NoBinding), a model still loading (Waiting), a
// model that failed to load or has no clip or node of those names (NoSource), a bound entity without a Transform
// (NoTarget).
//
// The System keeps a Handle of each model it was asked for until the World ends (the end pose is sampled for as
// long as the player plays). It is mounted with world_timeline's TimelineSystemOptions. The World needs
// world_timeline, world_asset and transform; the product registers the model loader (model::FbxLoader).

#include <string_view>

#include "engine/orchestration/Module.hpp"
#include "engine/orchestration/Setup.hpp"

namespace GYO::Engine::TimelineModel {

// The kind name of a segment track that follows a model node.
inline constexpr std::string_view kModelNodeKind = "model.node";

class TimelineModelModule final : public Orchestration::Module {
public:
    TimelineModelModule() = default;

    void Build(Orchestration::WorldSetup& setup) override;
};

} // namespace GYO::Engine::TimelineModel
