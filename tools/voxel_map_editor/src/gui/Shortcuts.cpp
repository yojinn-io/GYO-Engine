#include "gui/Shortcuts.hpp"

#include <array>

namespace voxel_map_editor::gui {
namespace {

using enum Action;
constexpr ShiftKey kEither = ShiftKey::Either;

constexpr std::array kShortcuts{
    // Tools: brush.c, shape.c, laser.c, plane.c, color_picker.c.
    Shortcut{ImGuiKey_B, false, kEither, ToolBrush, false},
    Shortcut{ImGuiKey_S, false, kEither, ToolShape, false},
    Shortcut{ImGuiKey_L, false, kEither, ToolLaser, false},
    Shortcut{ImGuiKey_P, false, kEither, ToolPlane, false},
    Shortcut{ImGuiKey_C, false, kEither, ToolPicker, false},
    // Modes: goxel.c:1896-1920.
    Shortcut{ImGuiKey_T, false, kEither, ModeAdd, false},
    Shortcut{ImGuiKey_R, false, kEither, ModeSub, false},
    Shortcut{ImGuiKey_G, false, kEither, ModePaint, false},
    // The block's orientation (master's: Goxel has colours, not oriented blocks).
    Shortcut{ImGuiKey_Q, false, ShiftKey::Up, TurnLeft, false},
    Shortcut{ImGuiKey_E, false, ShiftKey::Up, TurnRight, false},
    Shortcut{ImGuiKey_Q, false, ShiftKey::Down, UpPrevious, false},
    Shortcut{ImGuiKey_E, false, ShiftKey::Down, UpNext, false},
    // The brush's size and the edit plane.
    Shortcut{ImGuiKey_LeftBracket, false, kEither, BrushSmaller, true},
    Shortcut{ImGuiKey_RightBracket, false, kEither, BrushLarger, true},
    Shortcut{ImGuiKey_PageUp, false, kEither, PlaneUp, true},
    Shortcut{ImGuiKey_PageDown, false, kEither, PlaneDown, true},
    // Views: goxel.c:1754-1792 (the number keys and the keypad's).
    Shortcut{ImGuiKey_1, false, kEither, ViewFront, false},
    Shortcut{ImGuiKey_Keypad1, false, kEither, ViewFront, false},
    Shortcut{ImGuiKey_3, false, kEither, ViewRight, false},
    Shortcut{ImGuiKey_Keypad3, false, kEither, ViewRight, false},
    Shortcut{ImGuiKey_7, false, kEither, ViewTop, false},
    Shortcut{ImGuiKey_Keypad7, false, kEither, ViewTop, false},
    Shortcut{ImGuiKey_0, false, kEither, ViewFrame, false},
    Shortcut{ImGuiKey_Keypad0, false, kEither, ViewFrame, false},
    // Undo, redo and save: goxel.c:1856-1866.
    Shortcut{ImGuiKey_Z, true, ShiftKey::Up, Undo, true},
    Shortcut{ImGuiKey_Z, true, ShiftKey::Down, Redo, true},
    Shortcut{ImGuiKey_Y, true, kEither, Redo, true},
    Shortcut{ImGuiKey_S, true, kEither, Save, false},
    Shortcut{ImGuiKey_Escape, false, kEither, Cancel, false},
};

} // namespace

std::span<const Shortcut> Shortcuts() noexcept { return kShortcuts; }

std::optional<Action> ActionFor(const ImGuiKey key, const bool command, const bool shift) noexcept {
    for (const Shortcut& shortcut : kShortcuts) {
        if (shortcut.key != key || shortcut.command != command) continue;
        if (shortcut.shift == ShiftKey::Up && shift) continue;
        if (shortcut.shift == ShiftKey::Down && !shift) continue;
        return shortcut.action;
    }
    return std::nullopt;
}

} // namespace voxel_map_editor::gui
