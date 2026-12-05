#include "GraphPass.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "engine/performance_overlay_render/PerformanceOverlayRenderModule.hpp"
#include "engine/ui/UiRuntime.hpp"

namespace GYO::Engine::PerformanceOverlayRender::Detail {

namespace {

constexpr Render::Color8 kBand{0, 0, 0, 128};
constexpr Render::Color8 kFast{0, 255, 0, 255};
constexpr Render::Color8 kSlow{255, 0, 0, 255};
constexpr double kNanosecondsPerSecond = 1'000'000'000.0;

std::uint32_t Pixels(const float value) { return static_cast<std::uint32_t>(std::max(0L, std::lround(value))); }

std::uint8_t Mix(const std::uint8_t from, const std::uint8_t to, const double t) {
    return static_cast<std::uint8_t>(std::lround(static_cast<double>(from) + (static_cast<double>(to) - static_cast<double>(from)) * t));
}

// Bevy's frame_time_graph.wesl: the height on a log2 scale between the fastest and the slowest, the colour
// mix(green, red, dt / dt_max).
double HeightShare(const double seconds) {
    const double share = (std::log2(seconds) - std::log2(kGraphFastest)) / (std::log2(kGraphSlowest) - std::log2(kGraphFastest));
    return std::clamp(share, 0.0, 1.0);
}
Render::Color8 ColourOf(const double seconds) {
    const double t = std::clamp(seconds / kGraphSlowest, 0.0, 1.0);
    return {Mix(kFast.r, kSlow.r, t), Mix(kFast.g, kSlow.g, t), Mix(kFast.b, kSlow.b, t), 255};
}

void AddRect(Render::Pass2D& pass, const Math::Rect& r, const Render::Color8 color) {
    const auto base = static_cast<std::uint32_t>(pass.vertices.size());
    pass.vertices.push_back({{r.x, r.y}, {0.0F, 0.0F}, color});
    pass.vertices.push_back({{r.x + r.width, r.y}, {1.0F, 0.0F}, color});
    pass.vertices.push_back({{r.x + r.width, r.y + r.height}, {1.0F, 1.0F}, color});
    pass.vertices.push_back({{r.x, r.y + r.height}, {0.0F, 1.0F}, color});
    for (const std::uint32_t i : {0U, 1U, 2U, 0U, 2U, 3U}) pass.indices.push_back(base + i);
}

} // namespace

std::optional<Render::Pass2D> GraphPass(const PerformanceOverlay::PerformanceOverlayGraph& graph) {
    if (!graph.shown || graph.viewport.width <= 0.0F || graph.viewport.height <= 0.0F || graph.designSize.x <= 0.0F ||
        graph.designSize.y <= 0.0F) {
        return std::nullopt;
    }
    const Ui::UiCanvasFit fit = Ui::FitDesignCanvas(graph.designSize, graph.viewport);
    Render::Pass2D pass;
    pass.target = std::nullopt;  // the main target
    pass.viewport = Render::PixelRect{Pixels(graph.viewportPosition.x), Pixels(graph.viewportPosition.y), Pixels(graph.viewport.width),
                                      Pixels(graph.viewport.height)};
    pass.view = Math::Rect{-fit.offset.x / fit.scale, -fit.offset.y / fit.scale, graph.viewport.width / fit.scale,
                           graph.viewport.height / fit.scale};
    const Math::Rect& area = graph.area;
    AddRect(pass, area, kBand);
    const std::size_t count = graph.intervals.Size();
    const float barWidth = area.width / static_cast<float>(PerformanceOverlay::kHistoryFrames);
    for (std::size_t i = 0; i < count; ++i) {
        const double seconds = static_cast<double>(graph.intervals.At(i)) / kNanosecondsPerSecond;
        const float height = std::max(kLeastBarHeight, static_cast<float>(HeightShare(seconds)) * area.height);
        // The newest on the right.
        const float x = area.x + area.width - static_cast<float>(count - i) * barWidth;
        AddRect(pass, Math::Rect{x, area.y + area.height - height, barWidth, height}, ColourOf(seconds));
    }
    Render::Draw2D draw;
    draw.texture = Render::TextureId{};
    draw.blend = Render::BlendMode::Alpha;
    draw.indexOffset = 0;
    draw.indexCount = static_cast<std::uint32_t>(pass.indices.size());
    draw.vertexOffset = 0;
    pass.draws.push_back(draw);
    return pass;
}

} // namespace GYO::Engine::PerformanceOverlayRender::Detail
