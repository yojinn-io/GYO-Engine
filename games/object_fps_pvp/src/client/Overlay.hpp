#pragma once

// The game screen's pages' UI root (client/Pages.hpp, GamePage; assets/object_fps_pvp/ui/pvp_game.json): entering a page
// puts its canvas's root on kOverlay (the HUD camera's), leaving takes it.

#include "client/FrameEntities.hpp"
#include "object_fps_pvp/client/Screens.hpp"

#include "engine/asset/Handle.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/ui/UiAsset.hpp"
#include "engine/ui/UiRoot.hpp"

#include <string>
#include <utility>

namespace object_fps_pvp::client {

// The overlay's document, held for the screen (each page's root finds it loaded), what the pages say of the game: the
// pause's title, a line under it (single player: the arena played, by its name, empty without one; multiplayer: that the match goes on), the words of its way out (single player: the evacuation; multiplayer: the leave), and
// the map played.
struct OverlayDocument final {
    static constexpr bool kInSummary = false;
    GYO::Engine::Asset::Handle<GYO::Engine::Ui::UiAsset> document;
    std::string title;
    std::string note;
    std::string evacuate;
    ExpeditionChoice map;
    bool solo = false;
};

using OverlayRoots = GYO::Kernel::CommandsFor<
    GYO::Kernel::Inserts<GYO::Engine::Ui::UiRoot, GYO::Engine::Ui::UiRootState, GYO::Engine::Ui::UiBindings>,
    GYO::Kernel::Removes<GYO::Engine::Ui::UiRoot, GYO::Engine::Ui::UiRootState, GYO::Engine::Ui::UiBindings>>;

// A page whose canvas is in a document of its own.
inline void PutOverlay(OverlayRoots& roots, const GYO::Engine::Asset::Handle<GYO::Engine::Ui::UiAsset>& document, std::string canvas,
                       GYO::Engine::Ui::UiBindings bindings) {
    GYO::Engine::Ui::UiRoot root;
    root.document = document;
    root.canvas = std::move(canvas);
    root.camera = kHudCamera;
    roots.Insert(kOverlay, std::move(root));
    roots.Insert(kOverlay, GYO::Engine::Ui::UiRootState{});
    roots.Insert(kOverlay, std::move(bindings));
}

inline void PutOverlay(OverlayRoots& roots, const OverlayDocument& overlay, std::string canvas, GYO::Engine::Ui::UiBindings bindings) {
    PutOverlay(roots, overlay.document, std::move(canvas), std::move(bindings));
}

inline GYO::Kernel::SystemResult TakeOverlay(OverlayRoots roots) {
    roots.Remove<GYO::Engine::Ui::UiRoot>(kOverlay);
    roots.Remove<GYO::Engine::Ui::UiRootState>(kOverlay);
    roots.Remove<GYO::Engine::Ui::UiBindings>(kOverlay);
    return {};
}

} // namespace object_fps_pvp::client
