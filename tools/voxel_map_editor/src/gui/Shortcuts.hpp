#pragma once

// The window's keys, as Goxel's (goxel/src/goxel.c:1856-1920 for undo, redo and the modes; the tools' own files for
// their keys): one table the window reads and the README lists. Held keys (the arrows turn the camera) are not here:
// they act every frame they are down.

#include <imgui.h>

#include <cstdint>
#include <optional>
#include <span>

namespace voxel_map_editor::gui {

enum class Action : std::uint8_t {
    ToolBrush,
    ToolShape,
    ToolLaser,
    ToolPlane,
    ToolPicker,
    ModeAdd,
    ModeSub,
    ModePaint,
    TurnLeft,  // the block's orientation, a quarter turn about its up axis
    TurnRight,
    UpPrevious, // the block's up axis
    UpNext,
    BrushSmaller,
    BrushLarger,
    PlaneUp, // the edit plane one cell along its axis
    PlaneDown,
    ViewFront,
    ViewRight,
    ViewTop,
    ViewFrame, // back to the start: the whole map framed
    Undo,
    Redo,
    Save,
    Cancel, // a drag put back
};

// Whether Shift must be up, down, or either.
enum class ShiftKey : std::uint8_t { Either, Up, Down };

struct Shortcut final {
    ImGuiKey key;
    bool command; // Ctrl, or Cmd on macOS
    ShiftKey shift;
    Action action;
    bool repeats; // acts again while held (the key's repeat)
};

[[nodiscard]] std::span<const Shortcut> Shortcuts() noexcept;

// The action of a key pressed with these modifiers, or nullopt.
[[nodiscard]] std::optional<Action> ActionFor(ImGuiKey key, bool command, bool shift) noexcept;

} // namespace voxel_map_editor::gui
