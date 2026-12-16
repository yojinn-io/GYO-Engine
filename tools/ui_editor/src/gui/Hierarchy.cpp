// The hierarchy: the canvases, the shown canvas's elements as a tree (a click selects, a drag onto another element or
// the canvas moves in), the buttons that add and change elements, and the references to put right.
#include "gui/EditorState.hpp"

#include "ui_editor/ElementKinds.hpp"

#include <imgui.h>

#include <cstddef>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace ui_editor::gui {
namespace {

namespace Json = GYO::Engine::Json;

constexpr const char* kElementPayload = "UI_EDITOR_ELEMENT";

// The element dropped onto the item just drawn (parent: the element it stands for, none for the canvas).
std::optional<std::string> DropOnto(EditorView& view, const std::optional<std::string>& parent) {
    if (!ImGui::BeginDragDropTarget()) return std::nullopt;
    std::optional<std::string> dropped;
    if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(kElementPayload)) {
        dropped = std::string(static_cast<const char*>(payload->Data), static_cast<std::size_t>(payload->DataSize));
    }
    ImGui::EndDragDropTarget();
    if (dropped && !parent) view.Move(*dropped, std::nullopt, std::nullopt);
    return parent ? dropped : std::nullopt;
}

// An element of the tree: selected by a click, dragged onto another (or the canvas) to move in.
void Tree(EditorView& view, const UiElement& element, std::optional<std::pair<std::string, std::optional<std::string>>>& moved) {
    ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_DefaultOpen;
    if (element.children.empty()) flags |= ImGuiTreeNodeFlags_Leaf;
    if (element.id == view.s.element) flags |= ImGuiTreeNodeFlags_Selected;
    const std::string label = element.id + "  (" + std::string(KindOf(element.type).type) + ")##" + element.id;
    const bool open = ImGui::TreeNodeEx(label.c_str(), flags);
    if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen()) view.s.element = element.id;
    if (ImGui::BeginDragDropSource()) {
        ImGui::SetDragDropPayload(kElementPayload, element.id.data(), element.id.size());
        ImGui::TextUnformatted(element.id.c_str());
        ImGui::EndDragDropSource();
    }
    if (const auto dropped = DropOnto(view, element.id)) moved = {*dropped, element.id};
    if (open) {
        for (const UiElement& child : element.children) Tree(view, child, moved);
        ImGui::TreePop();
    }
}

void ElementTools(EditorView& view) {
    EditorState& s = view.s;
    ImGui::SetNextItemWidth(140.0F);
    if (ImGui::BeginCombo("##kind", s.newKind.c_str())) {
        for (const ElementKind& kind : ElementKinds()) {
            if (ImGui::Selectable(std::string(kind.type).c_str(), s.newKind == kind.type)) s.newKind = kind.type;
        }
        ImGui::EndCombo();
    }
    ImGui::SameLine();
    if (ImGui::Button("Add")) {
        const auto added = IdOf(view.Call(op::kAddElement, ArgumentsOf([&](Json::Writer& writer) {
                                              Member(writer, key::kCanvas, s.canvas);
                                              Member(writer, key::kKind, s.newKind);
                                              if (!s.element.empty()) Member(writer, key::kParent, s.element);
                                          })));
        if (added) s.element = *added;
    }
    const bool none = s.element.empty();
    ImGui::BeginDisabled(none);
    if (ImGui::SmallButton("Remove")) view.Remove();
    ImGui::SameLine();
    if (ImGui::SmallButton("Duplicate")) view.Duplicate();
    ImGui::SameLine();
    if (ImGui::SmallButton("Copy")) view.Copy();
    ImGui::SameLine();
    ImGui::EndDisabled();
    ImGui::BeginDisabled(!view.editor.HasClipboard());
    if (ImGui::SmallButton("Paste")) view.Paste();
    ImGui::EndDisabled();
    ImGui::BeginDisabled(none);
    if (ImGui::SmallButton("Up")) view.Shift(-1);
    ImGui::SameLine();
    if (ImGui::SmallButton("Down")) view.Shift(1);
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::TextDisabled("(drag onto an element to move it in)");
}

// The references to put right: broken ones, files not found, files the preview could not read.
void References(const EditorView& view) {
    const FileChecks& files = view.s.files;
    const std::vector<std::string>& problems = view.s.preview->problems;
    if (files.broken.empty() && files.missing.empty() && problems.empty()) return;
    ImGui::Separator();
    if (!files.broken.empty()) {
        ImGui::TextColored(ImVec4(1.0F, 0.5F, 0.4F, 1.0F), "Files to choose (saved as written until then):");
        for (const BrokenReference& reference : files.broken) {
            ImGui::TextWrapped("%s: %s (%s)", reference.where.c_str(), reference.reference.c_str(), reference.problem.c_str());
        }
    }
    if (!files.missing.empty()) {
        ImGui::TextColored(ImVec4(1.0F, 0.7F, 0.3F, 1.0F), "Files not found:");
        for (const std::string& file : files.missing) ImGui::TextWrapped("%s", file.c_str());
    }
    if (!problems.empty()) {
        ImGui::TextColored(ImVec4(1.0F, 0.7F, 0.3F, 1.0F), "Not shown in the preview:");
        for (const std::string& problem : problems) ImGui::TextWrapped("%s", problem.c_str());
    }
}

} // namespace

void DrawHierarchy(EditorView& view) {
    EditorState& s = view.s;
    const UiDocument& document = view.editor.Document();
    ImGui::TextUnformatted("Canvases");
    for (const UiCanvas& canvas : document.canvases) {
        if (ImGui::Selectable((canvas.id + "##canvas").c_str(), canvas.id == s.canvas)) {
            s.canvas = canvas.id;
            s.element.clear();
        }
    }
    if (ImGui::Button("Add canvas")) {
        const auto added = IdOf(view.Call(op::kAddCanvas, NoArguments()));
        if (added) {
            s.canvas = *added;
            s.element.clear();
        }
    }
    ImGui::SameLine();
    ImGui::BeginDisabled(s.canvas.empty());
    if (ImGui::Button("Remove canvas")) {
        view.Call(op::kRemoveCanvas, ArgumentsOf([&](Json::Writer& writer) { Member(writer, key::kCanvas, s.canvas); }));
        view.KeepSelection();
    }
    ImGui::EndDisabled();
    ImGui::Separator();
    const UiCanvas* canvas = view.ShownCanvas();
    if (canvas == nullptr) {
        ImGui::TextWrapped("No canvas.");
        return;
    }
    ElementTools(view);
    if (ImGui::TreeNodeEx((canvas->id + "##root").c_str(),
                          ImGuiTreeNodeFlags_DefaultOpen | (s.element.empty() ? static_cast<int>(ImGuiTreeNodeFlags_Selected) : 0))) {
        if (ImGui::IsItemClicked()) s.element.clear();
        DropOnto(view, std::nullopt);
        std::optional<std::pair<std::string, std::optional<std::string>>> moved;
        for (const UiElement& element : canvas->children) Tree(view, element, moved);
        ImGui::TreePop();
        if (moved) view.Move(moved->first, moved->second, std::nullopt);
    }
    References(view);
}

} // namespace ui_editor::gui
