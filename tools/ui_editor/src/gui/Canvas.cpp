// The canvas panel: the preview's render target, and over it the selected element's gizmo (from where world_ui laid
// the element and its parent out). In interactive mode the mouse over the panel is the preview's own pointer on its
// render target (picking's Custom pointer, Bevy's render_ui_to_texture) instead.
#include "gui/EditorState.hpp"

#include "ElementTree.hpp"

#include "engine/ui/UiLayout.hpp"
#include "plugins/imgui/ImguiFrame.hpp"

#include <imgui.h>

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace ui_editor::gui {
namespace {

namespace Math = GYO::Engine::Math;
namespace Picking = GYO::Engine::Picking;
namespace Ui = GYO::Engine::Ui;

constexpr float kHandleRadius = 5.0F;

bool Inside(const Math::Rect rect, const Math::Vec2 point) {
    return point.x >= rect.x && point.y >= rect.y && point.x < rect.x + rect.width && point.y < rect.y + rect.height;
}

ImVec2 ToImVec2(const Math::Vec2 v) { return ImVec2(v.x, v.y); }

class CanvasPanel final {
public:
    explicit CanvasPanel(EditorView& view) : view_(view), s_(view.s), editor_(view.editor) {}

    void Draw() {
        ImGui::Checkbox("Interactive", &s_.interactive);
        ImGui::SameLine();
        ImGui::Checkbox("Snap", &s_.snap.enabled);
        ImGui::SameLine();
        ImGui::TextDisabled(s_.interactive ? "the preview takes the mouse and the keys"
                                           : "click to select, drag the handles; arrows nudge (Shift: 10)");
        const ImVec2 available = ImGui::GetContentRegionAvail();
        const ImVec2 area(std::max(available.x, 16.0F), std::max(available.y, 16.0F));
        const ImVec2 scale = ImGui::GetIO().DisplayFramebufferScale;
        const auto width = static_cast<std::int32_t>(std::max(area.x * scale.x, 16.0F));
        const auto height = static_cast<std::int32_t>(std::max(area.y * scale.y, 16.0F));
        s_.view = PreviewView{{width, height}, s_.interactive};
        const ImVec2 size(static_cast<float>(width) / std::max(scale.x, 1e-3F),
                          static_cast<float>(height) / std::max(scale.y, 1e-3F));
        if (s_.preview->target) {
            ImGui::Image(ImTextureRef(static_cast<ImTextureID>(GYO::Plugins::Imgui::ImguiTargetTexture(*s_.preview->target))),
                         size);
        } else {
            ImGui::Dummy(size);
        }
        const ImVec2 at = ImGui::GetItemRectMin();
        const bool hovered = ImGui::IsItemHovered();
        // Screen pixels (Dear ImGui's) to physical pixels of the target, which are its logical pixels (scale factor 1).
        const Math::Vec2 origin{at.x, at.y};
        const Math::Vec2 perPixel{std::max(scale.x, 1e-3F), std::max(scale.y, 1e-3F)};
        if (s_.interactive) {
            EndDrag(false);
            s_.gizmo.reset();
            Interact(origin, perPixel, hovered);
            return;
        }
        if (s_.pointerInside) {
            view_.SendPointer({}, Picking::PointerInput::Action::Leave);
            s_.pointerInside = false;
            s_.pointerDown = false;
        }
        s_.gizmo = Frame(origin, perPixel);
        Gizmo(origin, perPixel, hovered, at, size);
    }

private:
    // The canvas's rectangle in pixels of the root's viewport (FitDesignCanvas: world_ui's fit).
    Math::Rect CanvasRect() const {
        const Ui::UiCanvasFit fit = Ui::FitDesignCanvas(editor_.Document().designCanvas.size, view_.root->viewport);
        const Math::Vec2 size = editor_.Document().designCanvas.size;
        return {fit.offset.x, fit.offset.y, size.x * fit.scale, size.y * fit.scale};
    }

    // A rectangle in pixels of the root's viewport in screen pixels.
    Math::Rect ToScreen(const Math::Rect rect, const Math::Vec2 origin, const Math::Vec2 perPixel) const {
        const Math::Vec2 offset = view_.root->viewportPosition;
        return {origin.x + (offset.x + rect.x) / perPixel.x, origin.y + (offset.y + rect.y) / perPixel.y,
                rect.width / perPixel.x, rect.height / perPixel.y};
    }

    std::optional<Math::Rect> BoundsOf(const std::string_view id) const {
        const std::optional<GYO::Kernel::EntityId> node = view_.root->Node(id);
        if (!node) return std::nullopt;
        const auto* computed = view_.nodes.Get<Ui::UiComputedNode>(*node);
        if (computed == nullptr || !computed->shown) return std::nullopt;
        return computed->boundsPixels;
    }

    // The selected element's gizmo, from where world_ui laid it and its parent out (the last layout). None for an
    // element world_ui lays out by members the gizmo does not hold (GizmoUnsupported): a drag would not land there.
    std::optional<GizmoFrame> Frame(const Math::Vec2 origin, const Math::Vec2 perPixel) const {
        const UiElement* element = view_.Selected();
        const UiCanvas* canvas = view_.ShownCanvas();
        if (element == nullptr || canvas == nullptr || view_.root == nullptr || !view_.root->shown ||
            view_.root->spawnedCanvas != s_.canvas || GizmoUnsupported(element->rect)) {
            return std::nullopt;
        }
        const std::optional<Math::Rect> bounds = BoundsOf(element->id);
        if (!bounds) return std::nullopt;
        const UiElement* parent = detail::ParentOf(canvas->children, element->id);
        std::optional<Math::Rect> parentBounds = parent != nullptr ? BoundsOf(parent->id) : std::optional<Math::Rect>(CanvasRect());
        if (!parentBounds) return std::nullopt;
        const float fit = Ui::FitDesignCanvas(editor_.Document().designCanvas.size, view_.root->viewport).scale;
        return GizmoFrame{ToScreen(*parentBounds, origin, perPixel), ToScreen(*bounds, origin, perPixel),
                          GizmoRectOf(element->rect), fit / perPixel.x};
    }

    // The element laid out on top under a screen point, by world_ui's draw order; empty: none.
    std::string TopmostAt(const Math::Vec2 point, const Math::Vec2 origin, const Math::Vec2 perPixel) const {
        if (view_.root == nullptr || !view_.root->shown) return {};
        for (auto it = view_.root->stack.rbegin(); it != view_.root->stack.rend(); ++it) {
            const auto* computed = view_.nodes.Get<Ui::UiComputedNode>(*it);
            if (computed == nullptr || !Inside(ToScreen(computed->boundsPixels, origin, perPixel), point)) continue;
            for (const auto& [id, node] : view_.root->nodes) {
                if (node == *it) return id;
            }
        }
        return {};
    }

    void Gizmo(const Math::Vec2 origin, const Math::Vec2 perPixel, const bool hovered, const ImVec2 at, const ImVec2 size) {
        const ImGuiIO& io = ImGui::GetIO();
        const Math::Vec2 mouse{io.MousePos.x, io.MousePos.y};
        if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            const std::string topmost = TopmostAt(mouse, origin, perPixel);
            const std::optional<GizmoHandle> handle =
                s_.gizmo ? HitGizmoHandle(*s_.gizmo, mouse, !topmost.empty() && topmost == s_.element) : std::nullopt;
            if (handle) {
                view_.BeginRectEdit(RectEdit::Gizmo);
                s_.dragging = EditorState::Drag{*handle, *s_.gizmo, mouse};
            } else {
                s_.element = topmost;
            }
        }
        if (s_.dragging) {
            if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
                EndDrag(true);
            } else if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
                const GizmoModifiers modifiers{io.KeyAlt, io.KeyShift};
                const GizmoRect rect = DragGizmo(s_.dragging->handle, s_.dragging->start, s_.dragging->grab, mouse, s_.snap,
                                                 modifiers);
                if (const UiElement* element = view_.Selected()) view_.SetRect(WithGizmoRect(element->rect, rect));
            } else {
                EndDrag(false);
            }
        }
        if (s_.gizmo) {
            DrawGizmo(*s_.gizmo, at, size);
        } else if (const UiElement* element = view_.Selected()) {
            if (const auto why = GizmoUnsupported(element->rect)) {
                // Told on the canvas: the rect is edited in the inspector instead.
                const std::string told = "No gizmo for " + element->id + ": " + std::string(*why) + ".";
                ImGui::GetWindowDrawList()->AddText(ImVec2(at.x + 8.0F, at.y + 8.0F), IM_COL32(255, 200, 80, 255),
                                                    told.c_str());
            }
        }
    }

    void EndDrag(const bool cancel) {
        if (!s_.dragging) return;
        s_.dragging.reset();
        if (s_.rectEdit != RectEdit::Gizmo) return;
        view_.EndRectEdit(cancel);
        if (!cancel) s_.status = "Moved " + s_.element;
    }

    static void DrawGizmo(const GizmoFrame& frame, const ImVec2 at, const ImVec2 size) {
        const GizmoPoints points = ComputeGizmoPoints(frame);
        ImDrawList* draw = ImGui::GetWindowDrawList();
        draw->PushClipRect(at, ImVec2(at.x + size.x, at.y + size.y), true);
        const Math::Rect p = frame.parentBounds;
        const Math::Rect e = frame.elementBounds;
        draw->AddRect(ImVec2(p.x, p.y), ImVec2(p.x + p.width, p.y + p.height), IM_COL32(120, 120, 140, 160));
        draw->AddRect(ImVec2(e.x, e.y), ImVec2(e.x + e.width, e.y + e.height), IM_COL32(255, 200, 80, 255), 0.0F, 0, 2.0F);
        const auto square = [&](const float x, const float y) {
            draw->AddRectFilled(ImVec2(x - kHandleRadius, y - kHandleRadius), ImVec2(x + kHandleRadius, y + kHandleRadius),
                                IM_COL32(255, 200, 80, 255));
        };
        for (const float x : {e.x, e.x + e.width * 0.5F, e.x + e.width}) {
            for (const float y : {e.y, e.y + e.height * 0.5F, e.y + e.height}) {
                if (x != e.x + e.width * 0.5F || y != e.y + e.height * 0.5F) square(x, y);
            }
        }
        draw->AddTriangleFilled(ToImVec2(points.anchorMinHandle), ImVec2(points.anchorMinHandle.x - 8.0F, points.anchorMinHandle.y - 12.0F),
                                ImVec2(points.anchorMinHandle.x + 8.0F, points.anchorMinHandle.y - 12.0F), IM_COL32(120, 200, 255, 230));
        draw->AddTriangleFilled(ToImVec2(points.anchorMaxHandle), ImVec2(points.anchorMaxHandle.x - 8.0F, points.anchorMaxHandle.y + 12.0F),
                                ImVec2(points.anchorMaxHandle.x + 8.0F, points.anchorMaxHandle.y + 12.0F), IM_COL32(120, 200, 255, 230));
        draw->AddCircle(ToImVec2(points.pivotHandle), kHandleRadius + 1.0F, IM_COL32(255, 255, 255, 255), 0, 2.0F);
        draw->PopClipRect();
    }

    // ---- interactive mode: the mouse over the panel is the preview's pointer

    void Interact(const Math::Vec2 origin, const Math::Vec2 perPixel, const bool hovered) {
        const ImGuiIO& io = ImGui::GetIO();
        const Math::Vec2 position{(io.MousePos.x - origin.x) * perPixel.x, (io.MousePos.y - origin.y) * perPixel.y};
        if (!hovered) {
            if (s_.pointerDown && !ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
                view_.SendPointer(position, Picking::PointerInput::Action::Release);
                s_.pointerDown = false;
            }
            if (s_.pointerInside && !s_.pointerDown) {
                view_.SendPointer(position, Picking::PointerInput::Action::Leave);
                s_.pointerInside = false;
            }
            return;
        }
        if (!s_.pointerInside || io.MouseDelta.x != 0.0F || io.MouseDelta.y != 0.0F) {
            view_.SendPointer(position, Picking::PointerInput::Action::Move);
            s_.pointerInside = true;
        }
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            view_.SendPointer(position, Picking::PointerInput::Action::Press);
            s_.pointerDown = true;
        }
        if (s_.pointerDown && ImGui::IsMouseReleased(ImGuiMouseButton_Left)) {
            view_.SendPointer(position, Picking::PointerInput::Action::Release);
            s_.pointerDown = false;
        }
    }

    EditorView& view_;
    EditorState& s_;
    Editor& editor_;
};

} // namespace

void DrawCanvas(EditorView& view) { CanvasPanel(view).Draw(); }

} // namespace ui_editor::gui
