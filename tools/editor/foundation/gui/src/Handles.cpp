#include "editor/foundation/gui/Handles.hpp"

#include "editor/foundation/gui/Look.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <numbers>

namespace editor::gui {
namespace {

namespace Math = GYO::Engine::Math;

// In parts of an arrow's length. The arrows leave the middle to the thing; the ring is outside of them.
constexpr float kArrowFrom = 0.25F;
constexpr float kRing = 1.15F;
constexpr int kRingParts = 48;
constexpr float kNear = 8; // pixels
constexpr float kThick = 3;
constexpr float kThickLit = 5;
constexpr float kTip = 9;
// What points at the eye, in pixels, or a ring seen from the side: a little of the mouse would be very far along it.
constexpr float kShortest = 10;

Math::Vec3 AxisOf(const Handle handle) {
    return {handle == Handle::X ? 1.0F : 0.0F, handle == Handle::Y ? 1.0F : 0.0F, handle == Handle::Z ? 1.0F : 0.0F};
}

ImU32 ColorOf(const Handle handle) {
    switch (handle) {
    case Handle::X: return IM_COL32(214, 62, 62, 255);
    case Handle::Y: return IM_COL32(66, 156, 72, 255);
    case Handle::Z: return IM_COL32(56, 108, 214, 255);
    case Handle::Turn: break;
    }
    return IM_COL32(150, 84, 190, 255);
}

float DistanceTo(const ImVec2 point, const ImVec2 from, const ImVec2 to) {
    const ImVec2 way{to.x - from.x, to.y - from.y};
    const float length = way.x * way.x + way.y * way.y;
    const float t = length > 0 ? std::clamp(((point.x - from.x) * way.x + (point.y - from.y) * way.y) / length, 0.0F, 1.0F) : 0;
    return std::hypot(point.x - from.x - way.x * t, point.y - from.y - way.y * t);
}

} // namespace

Handles::Handles(const Math::Vec3 at, const float size, const bool turns, const OnScreen& onScreen) {
    for (const Handle handle : {Handle::X, Handle::Y, Handle::Z}) {
        const auto from = onScreen(at + AxisOf(handle) * (size * kArrowFrom));
        const auto to = onScreen(at + AxisOf(handle) * size);
        if (from && to && std::hypot(to->x - from->x, to->y - from->y) >= kShortest) lines_.push_back({handle, {from, to}});
    }
    if (!turns) return;
    Line ring{Handle::Turn, {}};
    float high = std::numeric_limits<float>::max();
    float low = std::numeric_limits<float>::lowest();
    for (int i = 0; i <= kRingParts; ++i) {
        const float angle = 2 * std::numbers::pi_v<float> * static_cast<float>(i) / kRingParts;
        ring.points.push_back(onScreen(at + Math::Vec3{std::sin(angle), 0, std::cos(angle)} * (size * kRing)));
        if (!ring.points.back()) continue;
        high = std::min(high, ring.points.back()->y);
        low = std::max(low, ring.points.back()->y);
    }
    if (low - high >= 2 * kShortest) lines_.push_back(std::move(ring));
}

std::optional<Handle> Handles::Under(const ImVec2 mouse) const {
    std::optional<Handle> nearest;
    float least = kNear;
    for (const Line& line : lines_) {
        for (std::size_t i = 1; i < line.points.size(); ++i) {
            if (!line.points[i - 1] || !line.points[i]) continue;
            const float distance = DistanceTo(mouse, *line.points[i - 1], *line.points[i]);
            if (distance >= least) continue;
            least = distance;
            nearest = line.handle;
        }
    }
    return nearest;
}

void Handles::Draw(const std::optional<Handle> lit) const {
    ImDrawList& list = *ImGui::GetWindowDrawList();
    for (const Line& line : lines_) {
        const ImU32 rgba = line.handle == lit ? color::kChosen : ColorOf(line.handle);
        const float thick = line.handle == lit ? kThickLit : kThick;
        for (std::size_t i = 1; i < line.points.size(); ++i) {
            if (line.points[i - 1] && line.points[i]) list.AddLine(*line.points[i - 1], *line.points[i], rgba, thick);
        }
        if (line.handle == Handle::Turn) continue;
        const ImVec2 end = *line.points.back();
        const ImVec2 way{end.x - line.points.front()->x, end.y - line.points.front()->y};
        const float length = std::hypot(way.x, way.y);
        const ImVec2 tip{way.x / length * kTip, way.y / length * kTip};
        list.AddTriangleFilled({end.x + tip.x, end.y + tip.y}, {end.x - tip.y * 0.7F, end.y + tip.x * 0.7F}, {end.x + tip.y * 0.7F, end.y - tip.x * 0.7F}, rgba);
    }
}

std::optional<float> Reach(const Handle handle, const Math::Vec3 at, const Math::Ray& ray) {
    const Math::Vec3 way = at - ray.origin;
    if (handle == Handle::Turn) {
        const float t = way.y / ray.direction.y;
        if (!std::isfinite(t) || t <= 0) return std::nullopt;
        const Math::Vec3 from = Math::PointAt(ray, t) - at;
        return std::atan2(from.x, from.z);
    }
    // The nearest point of the arrow's line is where the plane through it that faces the ray meets the ray.
    const Math::Vec3 axis = AxisOf(handle);
    const float along = Math::Dot(axis, ray.direction);
    const float square = Math::Dot(ray.direction, ray.direction);
    const float apart = square - along * along;
    if (apart < 1e-4F * square) return std::nullopt;
    const float reach = (along * Math::Dot(ray.direction, way) - square * Math::Dot(axis, way)) / apart;
    if (Math::Dot(ray.direction, way) + reach * along <= 0) return std::nullopt;
    return reach;
}

} // namespace editor::gui
