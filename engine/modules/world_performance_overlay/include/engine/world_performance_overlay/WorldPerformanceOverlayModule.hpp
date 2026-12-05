#pragma once

// world_performance_overlay (docs/architecture/target/v2/performance-overlay.zh-Hant.md): the performance overlay's end
// in the World the UI lives in (world_ui and world_time; default=no: a product lists it). Its data is performance_overlay's
// (PerformanceOverlay.hpp); its graph is drawn by performance_overlay_render in the World that draws.
//
// Each frame, in the frame schedule's Update stage, it adds RealTime::delta to PerformanceOverlayHistory, shown or not.
// While PerformanceOverlayConfig::visible it shows one UI root of its own (marked PerformanceOverlayRoot: a document it
// holds, the author's font asset, order kOverlayOrder, no input) once the font is loaded, and writes the numbers every
// PerformanceOverlayConfig::refreshNanoseconds of real time; hidden, the root is despawned. In the Last stage it writes
// PerformanceOverlayGraph: the history and where the root's design canvas lies on its camera. PerformanceOverlayConfig
// and PerformanceOverlayHistory are carried to the World that replaces this one (WorldSetup::CarryOver).
//
// The engine has no font: the author gives a font asset's id (PerformanceOverlayOptions::font), loaded through
// world_asset as any asset; one refused or that fails to load is in PerformanceOverlayFontFailure, and no root is shown.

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
