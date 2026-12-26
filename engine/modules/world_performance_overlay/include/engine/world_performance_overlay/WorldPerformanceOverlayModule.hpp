#pragma once

// world_performance_overlay (docs/architecture/target/v2/performance-overlay.zh-Hant.md): the performance overlay's end
// in the World the UI lives in (world_ui and world_time; default=no: a product lists it). Its data is performance_overlay's
// (PerformanceOverlay.hpp); its graph is drawn by performance_overlay_render in the World that draws.
//
// Each frame, in the frame schedule's Update stage, it adds RealTime::delta to PerformanceOverlayHistory, shown or not.
// While PerformanceOverlayConfig::visible it shows one UI root of its own (marked PerformanceOverlayRoot, order
// kOverlayOrder, no input) once its document is ready, and every PerformanceOverlayConfig::refreshNanoseconds of real
// time writes the bindings the document declares (the contract in PerformanceOverlay.hpp: the numbers, their levels,
// the process's resident memory, the author's lines); hidden, the root is despawned. In the Last stage it writes
// PerformanceOverlayGraph: the history and where the document's "graph" element is laid out on the root's camera.
// PerformanceOverlayConfig and PerformanceOverlayHistory are carried to the World that replaces this one
// (WorldSetup::CarryOver).
//
// The look is the document's. The engine's own (data/performance_overlay.ui.json, carried in the program) is drawn in
// the font asset the author names (PerformanceOverlayOptions::font: the engine has no font); the author's
// (PerformanceOverlayOptions::document, a "ui" asset) replaces it whole, with its own fonts. A font or a document
// refused or that fails to load is in PerformanceOverlayFailure, and no root is shown.

#include "engine/orchestration/Module.hpp"
#include "engine/orchestration/Setup.hpp"

namespace GYO::Engine::WorldPerformanceOverlay {

class WorldPerformanceOverlayModule final : public Orchestration::Module {
public:
    WorldPerformanceOverlayModule() = default;

    // The options and the document every World shows, into the Product's buffer.
    void Configure(Orchestration::ProductSetup& setup) override;
    void Build(Orchestration::WorldSetup& setup) override;
};

} // namespace GYO::Engine::WorldPerformanceOverlay
