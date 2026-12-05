#pragma once

// The documents world_performance_overlay shows: its own (data/performance_overlay.ui.json, carried in the program) or
// the author's, and what it reads of either by the contract in PerformanceOverlay.hpp: the fields of the lines' items,
// the element the graph is drawn over and the graph's colours.

#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "engine/performance_overlay/PerformanceOverlay.hpp"
#include "engine/ui/UiDocument.hpp"
#include "engine/ui/UiTypes.hpp"

namespace GYO::Engine::WorldPerformanceOverlay::Detail {

// The engine's document as written (generated from data/performance_overlay.ui.json).
[[nodiscard]] std::string_view OverlayDocumentText() noexcept;
[[nodiscard]] Ui::UiResult<std::shared_ptr<const Ui::UiDocument>> MakeOverlayDocument();

// The fields the document declares for the lines' items (kLabelField, kValueField or both); none declared: both.
[[nodiscard]] std::set<std::string, std::less<>> LineFields(const Ui::UiDocument& document);
// Whether the canvas the overlay shows has an element of that id (outside a list's template).
[[nodiscard]] bool HasElement(const Ui::UiDocument& document, std::string_view id);
// The graph's colours from the document's "colors", and the names of those it lacks (the colours are whole when none).
struct GraphColoursRead final {
    PerformanceOverlay::GraphColours colours;
    std::vector<std::string> missing;
};
[[nodiscard]] GraphColoursRead GraphColoursOf(const Ui::UiDocument& document);

} // namespace GYO::Engine::WorldPerformanceOverlay::Detail
