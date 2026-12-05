#include "engine/performance_overlay_render/PerformanceOverlayRenderModule.hpp"

#include <optional>
#include <string>
#include <utility>

#include "GraphPass.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/performance_overlay/PerformanceOverlay.hpp"
#include "engine/render/RenderCommands.hpp"
#include "engine/render_world/RenderWorldModule.hpp"

namespace GYO::Engine::PerformanceOverlayRender {

namespace {

using Kernel::SystemResult;
using PerformanceOverlay::PerformanceOverlayGraph;

// The source World's graph, copied while it is shown and once when it stops being shown.
SystemResult ExtractOverlayGraph(Kernel::ExtractRes<PerformanceOverlayGraph> source, Kernel::ResMut<PerformanceOverlayGraph> graph) {
    const bool shown = source.Present() && source->shown;
    if (!shown) {
        if (graph.Read().shown) graph->shown = false;
        return {};
    }
    *graph = *source;
    return {};
}

SystemResult QueueOverlayGraph(Kernel::Res<PerformanceOverlayGraph> graph, Kernel::ResMut<Render::RenderCommands> commands) {
    if (std::optional<Render::Pass2D> pass = Detail::GraphPass(*graph)) commands->passes.push_back(std::move(*pass));
    return {};
}

Kernel::SystemOptions At(std::string name, std::string schedule, std::string_view stage) {
    Kernel::SystemOptions options;
    options.name = std::move(name);
    Kernel::Mount mount;
    mount.schedule = std::move(schedule);
    mount.stage = std::string(stage);
    options.mounts.push_back(std::move(mount));
    return options;
}

} // namespace

void PerformanceOverlayRenderModule::Build(Orchestration::WorldSetup& setup) {
    const auto* given = setup.Options<RenderWorld::RenderWorldOptions>();
    const std::string schedule = given != nullptr ? given->schedule : RenderWorld::RenderWorldOptions{}.schedule;
    Kernel::Registrar& r = setup.Registrar();
    r.InsertStage(schedule, RenderWorld::kSubmitStage, Kernel::StagePlace::Before, std::string(kPerformanceOverlayStage));
    // One World with both ends: world_performance_overlay registers the graph and writes it in this World.
    if (!setup.ExtractFrom().empty()) {
        r.Resource<PerformanceOverlayGraph>({.name = "PerformanceOverlayGraph"});
        r.AddSystem<&ExtractOverlayGraph>(
            At("ExtractPerformanceOverlayGraph", std::string(RenderWorld::kExtractSchedule), RenderWorld::kExtractSchedule));
        setup.Prepare([](Kernel::World& world) -> Base::Result<void, Orchestration::OrchestrationError> {
            world.SetResource(PerformanceOverlayGraph{});
            return {};
        });
    }
    r.AddSystem<&QueueOverlayGraph>(At("QueuePerformanceOverlayGraph", schedule, kPerformanceOverlayStage));
}

} // namespace GYO::Engine::PerformanceOverlayRender
