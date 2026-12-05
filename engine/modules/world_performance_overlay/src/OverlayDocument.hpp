#pragma once

// The document world_performance_overlay shows: built from its own gyo.ui text, in the 1280 x 720 design canvas every root
// of ui fits (Ui::FitDesignCanvas). One canvas: a box anchored to the top-right corner with the numbers ("summary"), an
// empty band for performance_overlay_render's graph (GraphArea) and the author's lines ("lines").

#include <memory>
#include <string_view>

#include "engine/math/geometry/Rect.hpp"
#include "engine/math/linear/Vec2.hpp"
#include "engine/ui/UiDocument.hpp"
#include "engine/ui/UiTypes.hpp"

namespace GYO::Engine::WorldPerformanceOverlay::Detail {

// The font's id in the document (UiText::AddFont).
inline constexpr std::string_view kFontId = "gyo.performance_overlay.font";
inline constexpr std::string_view kCanvas = "overlay";
inline constexpr std::string_view kSummaryBinding = "summary";
inline constexpr std::string_view kLinesBinding = "lines";
inline constexpr std::string_view kLineField = "line";

[[nodiscard]] Math::Vec2 DesignSize() noexcept;
// Where the graph goes, in design units: inside the box, between the numbers and the lines.
[[nodiscard]] Math::Rect GraphArea() noexcept;

[[nodiscard]] Ui::UiResult<std::shared_ptr<const Ui::UiDocument>> MakeOverlayDocument();

} // namespace GYO::Engine::WorldPerformanceOverlay::Detail
