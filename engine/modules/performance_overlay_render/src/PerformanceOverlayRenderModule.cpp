#include "engine/performance_overlay_render/PerformanceOverlayRenderModule.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <utility>

#include "GraphPass.hpp"
#include "engine/camera_render/CameraRenderModule.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/render/Compose.hpp"
#include "engine/render/Pipeline2d.hpp"
#include "engine/render_world/RenderWorldModule.hpp"
#include "engine/ui_render/UiRenderModule.hpp"

namespace GYO::Engine::PerformanceOverlayRender {

namespace {

using Kernel::SystemResult;
using PerformanceOverlay::PerformanceOverlayGraph;

// The source World's graph, copied while it is shown and once when it stops being shown.
SystemResult ExtractOverlayGraph(Kernel::ExtractRes<PerformanceOverlayGraph> source, Kernel::ResMut<ExtractedPerformanceOverlayGraph> out) {
    const bool shown = source.Present() && source->shown;
    if (!shown) {
        if (out.Read().graph.shown) out->graph.shown = false;
        return {};
    }
    out->graph = *source;
    return {};
}

// Into the Overlay phase of the camera the overlay's root is laid out on, after the UI's pass.
SystemResult QueueOverlayGraph(Kernel::Res<Render::ExtractedCameras> cameras, Kernel::Res<ExtractedPerformanceOverlayGraph> extracted,
                               Kernel::ResMut<Render::CameraPasses> passes) {
    const PerformanceOverlayGraph& graph = extracted->graph;
    if (!graph.shown) return {};
    Render::CameraPasses& slots = passes.Get();
    for (std::size_t i = 0; i < cameras->cameras.size() && i < slots.byCamera.size(); ++i) {
        if (cameras->cameras[i].entity != graph.camera) continue;
        if (std::optional<Render::Pass2D> pass = Detail::GraphPass(graph, cameras->cameras[i])) {
            slots.byCamera[i][Render::CameraPhase::Overlay].push_back(std::move(*pass));
        }
    }
    return {};
}

} // namespace

void PerformanceOverlayRenderModule::Build(Orchestration::WorldSetup& setup) {
    const auto* given = setup.Options<UiRender::UiRenderOptions>();
    const UiRender::UiRenderOptions ui = given != nullptr ? *given : UiRender::UiRenderOptions{};
    Kernel::Registrar& r = setup.Registrar();
    r.Resource<ExtractedPerformanceOverlayGraph>({.name = "ExtractedPerformanceOverlayGraph"});

    Kernel::SystemOptions extract;
    extract.name = "ExtractPerformanceOverlayGraph";
    Kernel::Mount extractMount;
    extractMount.schedule = std::string(RenderWorld::kExtractSchedule);
    extractMount.stage = std::string(RenderWorld::kExtractSchedule);
    extract.mounts.push_back(std::move(extractMount));
    r.AddSystem<&ExtractOverlayGraph>(std::move(extract));

    Kernel::SystemOptions queue;
    queue.name = "QueuePerformanceOverlayGraph";
    Kernel::Mount queueMount;
    queueMount.schedule = ui.schedule;
    queueMount.stage = ui.stage;
    queueMount.after.push_back(UiRender::QueueUiPassesSystem{});
    queueMount.before.push_back(CameraRender::ComposeCameraPassesSystem{});
    queue.mounts.push_back(std::move(queueMount));
    r.AddSystem<&QueueOverlayGraph>(std::move(queue));

    setup.Prepare([](Kernel::World& world) -> Base::Result<void, Orchestration::OrchestrationError> {
        if (world.Resource<ExtractedPerformanceOverlayGraph>() == nullptr) world.SetResource(ExtractedPerformanceOverlayGraph{});
        return {};
    });
}

} // namespace GYO::Engine::PerformanceOverlayRender
