#pragma once

// The documents world_performance_overlay shows: its own (data/performance_overlay.ui.json, carried in the program) or
// the author's, and what it reads of either by the contract in PerformanceOverlay.hpp: the bindings it declares, the
// element the graph is drawn over and the graph's colours.

#include <memory>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

#include "engine/performance_overlay/PerformanceOverlay.hpp"
#include "engine/ui/UiDocument.hpp"
#include "engine/ui/UiTypes.hpp"

namespace GYO::Engine::WorldPerformanceOverlay::Detail {

// The font's id in the engine's document (its "fonts"; UiText::AddFont gives it the author's font asset).
inline constexpr std::string_view kFontId = "gyo.performance_overlay.font";

// The engine's document as written (generated from data/performance_overlay.ui.json).
[[nodiscard]] std::string_view OverlayDocumentText() noexcept;
[[nodiscard]] Ui::UiResult<std::shared_ptr<const Ui::UiDocument>> MakeOverlayDocument();

// The ids of the bindings a document declares.
[[nodiscard]] std::unordered_set<std::string> DeclaredBindings(const Ui::UiDocument& document);
// Whether the canvas the overlay shows has an element of that id (outside a list's template).
[[nodiscard]] bool HasElement(const Ui::UiDocument& document, std::string_view id);
// The graph's colours from the document's "colors"; the names of those it lacks into missing.
[[nodiscard]] PerformanceOverlay::GraphColours GraphColoursOf(const Ui::UiDocument& document, std::vector<std::string>& missing);

} // namespace GYO::Engine::WorldPerformanceOverlay::Detail
