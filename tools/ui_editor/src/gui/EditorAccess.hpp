#pragma once

#include "ui_editor/Editor.hpp"
#include "ui_editor/GizmoMath.hpp"

#include "engine/camera/Camera.hpp"
#include "engine/kernel/World.hpp"
#include "engine/math/linear/Vec2.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace ui_editor::gui {

// The editor behind the document World's window, for a test to change it as the window's operations would; null
// before the window's state is in the World.
[[nodiscard]] Editor* EditorOf(GYO::Kernel::World& world);

// New document (no path) or open the document at path, as the window's File menu asks for it, on the next frame: at
// once when nothing is unsaved, else after the answer to imgui_tool_window's unsaved prompt.
void RequestReplace(GYO::Kernel::World& world, std::optional<std::string> path);

// The canvas shown and the element selected (empty: none), as a click in the hierarchy chooses them.
void Select(GYO::Kernel::World& world, std::string canvas, std::string element);

// The preview's interactive mode: the preview's root takes the input (the preview's own pointer, the keys) and the
// gizmo is put away.
void SetInteractive(GYO::Kernel::World& world, bool interactive);

// What the preview's pointer does next frame, as the mouse over the canvas panel does in interactive mode: it moves to
// position (logical pixels of the preview's render target), then presses or releases its primary button.
enum class PointerStep : std::uint8_t { Move, Press, Release };
void PointPreview(GYO::Kernel::World& world, GYO::Engine::Math::Vec2 position, PointerStep step);

// The selected element's gizmo as the window drew it this frame (from world_ui's layout of the preview); none when no
// element is selected, it is not laid out, world_ui lays it out by members the gizmo does not hold (GizmoUnsupported),
// or the preview is interactive.
[[nodiscard]] std::optional<GizmoFrame> GizmoFrameOf(GYO::Kernel::World& world);

// The preview's render target and root entity, once they are made.
[[nodiscard]] std::optional<GYO::Engine::Camera::CameraTarget> PreviewTarget(GYO::Kernel::World& world);
[[nodiscard]] std::optional<GYO::Kernel::EntityId> PreviewRoot(GYO::Kernel::World& world);

// The files the preview could not read into a font or an image, each with why (the preview draws without them).
[[nodiscard]] std::vector<std::string> PreviewProblems(GYO::Kernel::World& world);

// The actions the preview's root sent in interactive mode, the latest last ("<action> from <element>").
[[nodiscard]] std::vector<std::string> PreviewActions(GYO::Kernel::World& world);

} // namespace ui_editor::gui
