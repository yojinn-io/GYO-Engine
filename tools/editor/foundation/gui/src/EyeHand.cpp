#include "editor/foundation/gui/EyeHand.hpp"

#include <imgui.h>

#include <cmath>

namespace editor::gui {
namespace {

namespace Math = GYO::Engine::Math;

constexpr float kTurnPerPixel = 0.005F;
constexpr float kFlySpeed = 12.0F; // metres a second
constexpr float kFlyFaster = 4.0F; // times, with Shift

} // namespace

EyeHand::Hold EyeHand::Move(FlyView& eye, const float height, const std::function<Math::Vec3()>& lookedAt) {
    const ImGuiIO& io = ImGui::GetIO();
    if (ImGui::IsItemActivated()) {
        const bool middle = ImGui::IsMouseDown(ImGuiMouseButton_Middle);
        const bool left = ImGui::IsMouseDown(ImGuiMouseButton_Left);
        hold_ = ImGui::IsMouseDown(ImGuiMouseButton_Right) ? Hold::Look
                : middle && io.KeyShift                    ? Hold::Pan
                : middle || (left && io.KeyAlt)            ? Hold::Orbit
                                                           : Hold::None;
        around_ = lookedAt();
    }
    if (!ImGui::IsItemActive()) hold_ = Hold::None;
    const ImVec2 moved = io.MouseDelta;
    switch (hold_) {
    case Hold::None: break;
    case Hold::Look: {
        Turn(eye, moved.x * kTurnPerPixel, moved.y * kTurnPerPixel);
        const auto held = [](const ImGuiKey key) { return ImGui::IsKeyDown(key) ? 1.0F : 0.0F; };
        const Math::Vec3 way{held(ImGuiKey_D) - held(ImGuiKey_A), held(ImGuiKey_E) - held(ImGuiKey_Q), held(ImGuiKey_W) - held(ImGuiKey_S)};
        Fly(eye, way * (kFlySpeed * (io.KeyShift ? kFlyFaster : 1.0F) * io.DeltaTime));
        break;
    }
    case Hold::Orbit: Orbit(eye, around_, moved.x * kTurnPerPixel, moved.y * kTurnPerPixel); break;
    case Hold::Pan: {
        // What was under the mouse stays under it.
        const float metres = 2 * std::tan(Projection().verticalFov / 2) * Math::Length(around_ - eye.eye) / height;
        Fly(eye, {-moved.x * metres, moved.y * metres, 0});
        break;
    }
    }
    return hold_;
}

} // namespace editor::gui
