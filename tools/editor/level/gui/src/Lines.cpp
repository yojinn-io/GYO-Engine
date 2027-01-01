#include "editor/level/gui/Lines.hpp"

#include "editor/foundation/gui/Look.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace editor::level::gui {
namespace {

namespace color = editor::gui::color;

// All in pixels.
constexpr float kThick = 4;
constexpr float kEdge = 4;
constexpr float kDash = 11;
constexpr float kDashApart = 6;
constexpr float kTip = 13;
constexpr int kParts = 32;

} // namespace

float Apart(const ImVec2 a, const ImVec2 b) { return std::hypot(a.x - b.x, a.y - b.y); }

ImVec2 Bow::At(const float t) const {
    const float a = (1 - t) * (1 - t);
    const float b = 2 * t * (1 - t);
    const float c = t * t;
    return {a * from.x + b * over.x + c * to.x, a * from.y + b * over.y + c * to.y};
}

float Bow::DistanceTo(const ImVec2 point) const {
    float least = std::numeric_limits<float>::max();
    for (int i = 1; i <= kParts; ++i) {
        const ImVec2 a = At(static_cast<float>(i - 1) / kParts);
        const ImVec2 b = At(static_cast<float>(i) / kParts);
        const ImVec2 way{b.x - a.x, b.y - a.y};
        const float length = way.x * way.x + way.y * way.y;
        const float t = length > 0 ? std::clamp(((point.x - a.x) * way.x + (point.y - a.y) * way.y) / length, 0.0F, 1.0F) : 0;
        least = std::min(least, Apart(point, {a.x + way.x * t, a.y + way.y * t}));
    }
    return least;
}

void DrawEdge(const Bow& bow, const bool isChosen) {
    ImGui::GetWindowDrawList()->AddBezierQuadratic(bow.from, bow.over, bow.to, isChosen ? color::kChosen : IM_COL32_WHITE, kThick + kEdge * (isChosen ? 1.5F : 1));
}

void DrawWhole(const Bow& bow, const ImU32 rgba) {
    ImGui::GetWindowDrawList()->AddBezierQuadratic(bow.from, bow.over, bow.to, rgba, kThick);
}

void DrawDashes(const Bow& bow, const ImU32 rgba) {
    // As even as short pieces of the bow are.
    float along = 0;
    ImVec2 last = bow.from;
    for (int i = 1; i <= kParts * 4; ++i) {
        const ImVec2 next = bow.At(static_cast<float>(i) / (kParts * 4));
        if (std::fmod(along, kDash + kDashApart) < kDash) ImGui::GetWindowDrawList()->AddLine(last, next, rgba, kThick);
        along += Apart(last, next);
        last = next;
    }
}

void DrawTip(const ImVec2 at, const ImVec2 way, const ImU32 rgba) {
    const float length = std::max(std::hypot(way.x, way.y), 1.0F);
    const ImVec2 ahead{way.x / length * kTip, way.y / length * kTip};
    const ImVec2 foot{at.x - ahead.x, at.y - ahead.y};
    ImGui::GetWindowDrawList()->AddTriangleFilled(at, {foot.x - ahead.y / 2, foot.y + ahead.x / 2}, {foot.x + ahead.y / 2, foot.y - ahead.x / 2}, rgba);
}

} // namespace editor::level::gui
