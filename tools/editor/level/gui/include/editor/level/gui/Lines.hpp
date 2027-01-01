#pragma once

#include <imgui.h>

// The lines that are drawn over a map's picture, whatever they connect: seen on every ground, and found by the mouse.
namespace editor::level::gui {

// A bow from one point to another; straight where over is between them.
struct Bow final {
    ImVec2 from;
    ImVec2 over;
    ImVec2 to;

    [[nodiscard]] ImVec2 At(float t) const;
    [[nodiscard]] float DistanceTo(ImVec2 point) const;
};

[[nodiscard]] float Apart(ImVec2 a, ImVec2 b);

// Under a line, so that it is seen on every ground; a chosen one's is wider and in that color.
void DrawEdge(const Bow& bow, bool isChosen);
void DrawWhole(const Bow& bow, ImU32 rgba);
void DrawDashes(const Bow& bow, ImU32 rgba);
// An arrow's, at a point, the way a line comes there.
void DrawTip(ImVec2 at, ImVec2 way, ImU32 rgba);

} // namespace editor::level::gui
