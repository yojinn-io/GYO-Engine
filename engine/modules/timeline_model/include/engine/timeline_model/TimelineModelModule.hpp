#pragma once

// timeline_model (docs/architecture/target/v2/timeline.zh-Hant.md section 4.1): the glue between world_timeline and
// model, as window_camera is between window and camera. A segment track of kind kModelNodeKind makes its bound
// entity follow one node of a model's clip: while a segment plays, the node named like the track's binding, posed
// by the segment's clip (the segment's asset is the model's asset id, its clip the clip's name) at the segment's
// clip time, in the model's space, is written into the bound entity's Transform. So a camera path animated in
// Blender and exported as FBX drives a camera (cutscene declaration Q4 B).
//
// The node's pose in model space is composed from its ancestors' local translations, rotations and scales: exact
// for uniform scales, as the model Module's IK takes them. Between segments, and before the model is loaded, the
// Transform keeps what it had. A clip or node the model does not have, a missing binding or a bound entity without a
// Transform is an issue of that track (TimelineStatus::issues), as with world_timeline's kinds.
//
// The World needs world_timeline, world_asset and transform; the product registers the model loader
// (model::FbxLoader) for the model to load.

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
