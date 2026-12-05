#pragma once

// world_performance_overlay (docs/architecture/target/v2/performance-overlay.zh-Hant.md): the performance overlay's end
// in the World the UI lives in (world_ui and world_time; default=no: a product lists it). Its data is performance_overlay's
// (PerformanceOverlay.hpp); its graph is drawn by performance_overlay_render in the World that draws.
//
// Each frame, in the frame schedule's Update stage, it adds RealTime::delta to the frame intervals (kept in the
// Product's buffer: a World replaced goes on with the same history), and while PerformanceOverlayConfig::visible it
// shows them: one UI root of its own (a document it holds, the author's font, order kOverlayOrder, no input) whose
// numbers it writes every kRefreshNanoseconds of real time. Hidden, it still measures (shown again, the history is
// there) and its root shows an empty canvas. In the Last stage it writes PerformanceOverlayGraph: the history and where
// the root's design canvas lies.
//
// The engine has no font: the author gives one (PerformanceOverlayOptions::font; PO-E1 to PO-E3 when it is not there or
// cannot be read: the startup error of each World that lists the unit).

#include "engine/orchestration/Module.hpp"
#include "engine/orchestration/Setup.hpp"

namespace GYO::Engine::WorldPerformanceOverlay {

class WorldPerformanceOverlayModule final : public Orchestration::Module {
public:
    WorldPerformanceOverlayModule() = default;

    // Reads the options and the font into the Product's buffer.
    void Configure(Orchestration::ProductSetup& setup) override;
    // A font that could not be read: registers nothing.
    void Build(Orchestration::WorldSetup& setup) override;
    // A font that could not be read is this World's startup error (PO-E1 to PO-E3): reported in each World the unit
    // joins, not by Configure (an executable carries every unit it links, whether a World lists it or not).
    void Finish(const Kernel::FrozenRegistry& registry, Orchestration::WorldFinish& context) override;
};

} // namespace GYO::Engine::WorldPerformanceOverlay
