#pragma once

// The game screen's pages' UI root (client/Pages.hpp, GamePage; assets/object_fps_pvp/ui/pvp_game.json): entering a page
// puts its canvas's root on kOverlay (the HUD camera's), leaving takes it.

#include "client/FrameEntities.hpp"
#include "client/ScreenBuilds.hpp"

#include "engine/asset/Handle.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/ui/UiAsset.hpp"
#include "engine/ui/UiRoot.hpp"

#include <string>
#include <utility>

namespace object_fps_pvp::client {

// The overlay's document, held for the screen (each page's root finds it loaded), the pause's title and the words of its
// way out (single player: the evacuation; multiplayer: the leave).
struct OverlayDocument final {
    static constexpr bool kInSummary = false;
    GYO::Engine::Asset::Handle<GYO::Engine::Ui::UiAsset> document;
    std::string title;
    std::string evacuate;
};

using OverlayRoots = PageRoots;

// A page whose canvas is in a document of its own.
inline void PutOverlay(OverlayRoots& roots, const GYO::Engine::Asset::Handle<GYO::Engine::Ui::UiAsset>& document, std::string canvas,
                       GYO::Engine::Ui::UiBindings bindings) {
    PutPageRoot(roots, kOverlay, document, std::move(canvas), std::move(bindings), kHudCamera);
}

inline void PutOverlay(OverlayRoots& roots, const OverlayDocument& overlay, std::string canvas, GYO::Engine::Ui::UiBindings bindings) {
    PutOverlay(roots, overlay.document, std::move(canvas), std::move(bindings));
}

inline GYO::Kernel::SystemResult TakeOverlay(OverlayRoots roots) {
    TakePageRoot(roots, kOverlay);
    return {};
}

} // namespace object_fps_pvp::client
