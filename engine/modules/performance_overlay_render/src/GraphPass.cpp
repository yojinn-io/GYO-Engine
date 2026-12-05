#include "GraphPass.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "engine/render/Compose.hpp"

namespace GYO::Engine::PerformanceOverlayRender::Detail {

namespace {

using PerformanceOverlay::kHistoryFrames;
using PerformanceOverlay::kLeastBarHeight;

constexpr Render::Color8 kBand{0, 0, 0, 128};
constexpr Render::Color8 kFast{0, 255, 0, 255};
constexpr Render::Color8 kSlow{255, 0, 0, 255};
constexpr double kNanosecondsPerSecond = 1'000'000'000.0;

std::uint8_t Mix(const std::uint8_t from, const std::uint8_t to, const double t) {
    return static_cast<std::uint8_t>(std::lround(static_cast<double>(from) + (static_cast<double>(to) - static_cast<double>(from)) * t));
}

// As Bevy's frame_time_graph.wesl: the height on a log2 scale between the fastest and the slowest, clamped; the colour
// mix(green, red, dt / dt_max), a linear share of the slowest (so a frame at the target is already half red there too).
double HeightShare(const double seconds, const double fastest, const double slowest) {
    const double share = (std::log2(seconds) - std::log2(fastest)) / (std::log2(slowest) - std::log2(fastest));
    return std::clamp(share, 0.0, 1.0);
}
Render::Color8 ColourOf(const double seconds, const double slowest) {
    const double t = std::clamp(seconds / slowest, 0.0, 1.0);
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

std::optional<Render::Pass2D> GraphPass(const PerformanceOverlay::PerformanceOverlayGraph& graph, const Render::ExtractedCamera& camera) {
    const Camera::Viewport& viewport = camera.computed.viewport;
    if (!graph.shown || viewport.size.x <= 0 || viewport.size.y <= 0 || !(graph.view.width > 0.0F) || !(graph.view.height > 0.0F) ||
        !(graph.fastestSeconds > 0.0) || !(graph.slowestSeconds > graph.fastestSeconds)) {
        return std::nullopt;
    }
    Render::Pass2D pass;
    pass.target = Render::PhaseTarget(camera, Render::CameraPhase::Overlay);
    pass.viewport = Render::PixelRect{static_cast<std::uint32_t>(std::max(0, viewport.position.x)),
                                      static_cast<std::uint32_t>(std::max(0, viewport.position.y)),
                                      static_cast<std::uint32_t>(viewport.size.x), static_cast<std::uint32_t>(viewport.size.y)};
    pass.view = graph.view;
    const Math::Rect& area = graph.area;
    AddRect(pass, area, kBand);
    const std::size_t count = graph.intervals.Size();
    const float barWidth = area.width / static_cast<float>(kHistoryFrames);
    for (std::size_t i = 0; i < count; ++i) {
        const double seconds = static_cast<double>(graph.intervals.At(i)) / kNanosecondsPerSecond;
        const double share = HeightShare(seconds, graph.fastestSeconds, graph.slowestSeconds);
        const float height = std::max(kLeastBarHeight, static_cast<float>(share) * area.height);
        // The newest on the right.
        const float x = area.x + area.width - static_cast<float>(count - i) * barWidth;
        AddRect(pass, Math::Rect{x, area.y + area.height - height, barWidth, height}, ColourOf(seconds, graph.slowestSeconds));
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
