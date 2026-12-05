#include "GraphPass.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

#include "engine/math/scalar/ColorSpace.hpp"
#include "engine/render/Compose.hpp"

namespace GYO::Engine::PerformanceOverlayRender::Detail {

namespace {

using PerformanceOverlay::FrameLevel;
using PerformanceOverlay::kLeastBarHeight;

constexpr double kNanosecondsPerSecond = 1'000'000'000.0;
// The target line's thickness, in pixels.
constexpr float kTargetLine = 1.0F;

std::uint8_t Channel(const float value) { return static_cast<std::uint8_t>(std::lround(std::clamp(value, 0.0F, 1.0F) * 255.0F)); }
// As ui_render gives a gyo.ui colour (linear) to a 2D pass: sRGB-encoded, so a graph colour is the text's of the same name.
Render::Color8 Colour8(const Math::Vec4& colour) {
    return {Channel(Math::EncodeSrgb(colour.x)), Channel(Math::EncodeSrgb(colour.y)), Channel(Math::EncodeSrgb(colour.z)), Channel(colour.w)};
}

// As Bevy's frame_time_graph.wesl: the height on a log2 scale between the fastest and the slowest, clamped.
double HeightShare(const double seconds, const double fastest, const double slowest) {
    const double share = (std::log2(seconds) - std::log2(fastest)) / (std::log2(slowest) - std::log2(fastest));
    return std::clamp(share, 0.0, 1.0);
}

const Math::Vec4& ColourOf(const FrameLevel level, const PerformanceOverlay::GraphColours& colours) {
    switch (level) {
    case FrameLevel::Good: return colours.good;
    case FrameLevel::Warn: return colours.warn;
    case FrameLevel::Bad: return colours.bad;
    }
    return colours.bad;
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
    if (!graph.shown || viewport.size.x <= 0 || viewport.size.y <= 0 || !(graph.area.width > 0.0F) || !(graph.area.height > 0.0F) ||
        !(graph.fastestSeconds > 0.0) || !(graph.slowestSeconds > graph.fastestSeconds)) {
        return std::nullopt;
    }
    Render::Pass2D pass;
    pass.target = Render::PhaseTarget(camera, Render::CameraPhase::Overlay);
    pass.viewport = Render::PixelRect{static_cast<std::uint32_t>(std::max(0, viewport.position.x)),
                                      static_cast<std::uint32_t>(std::max(0, viewport.position.y)),
                                      static_cast<std::uint32_t>(viewport.size.x), static_cast<std::uint32_t>(viewport.size.y)};
    // The viewport's own pixels, where the UI laid the graph's element out.
    pass.view = Math::Rect{0.0F, 0.0F, static_cast<float>(viewport.size.x), static_cast<float>(viewport.size.y)};
    const Math::Rect& area = graph.area;
    const std::size_t count = graph.intervals.Size();
    const float barWidth = area.width / static_cast<float>(PerformanceOverlay::kHistoryFrames);
    for (std::size_t i = 0; i < count; ++i) {
        const double seconds = static_cast<double>(graph.intervals.At(i)) / kNanosecondsPerSecond;
        const double share = HeightShare(seconds, graph.fastestSeconds, graph.slowestSeconds);
        const float height = std::max(kLeastBarHeight, static_cast<float>(share) * area.height);
        const PerformanceOverlay::FrameLevel level = PerformanceOverlay::FrameLevelOf(seconds, graph.targetSeconds, graph.slowestSeconds);
        // The newest on the right.
        const float x = area.x + area.width - static_cast<float>(count - i) * barWidth;
        AddRect(pass, Math::Rect{x, area.y + area.height - height, barWidth, height}, Colour8(ColourOf(level, graph.colours)));
    }
    // The target over the bars, across the whole area (Metal HUD's line at the frame interval it is paced to).
    const float target = static_cast<float>(HeightShare(graph.targetSeconds, graph.fastestSeconds, graph.slowestSeconds)) * area.height;
    AddRect(pass, Math::Rect{area.x, area.y + area.height - target - kTargetLine / 2.0F, area.width, kTargetLine},
            Colour8(graph.colours.target));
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
