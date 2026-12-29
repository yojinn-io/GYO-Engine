// The inspector: the selected element (its rect, its image's file, its gyo.ui text), the shown canvas, and the
// document's declarations and fonts. The texts are the parts' gyo.ui (Fragments.hpp), applied by the operations.
#include "gui/EditorState.hpp"

#include "ui_editor/ElementKinds.hpp"

#include "engine/json/Document.hpp"

#include <imgui.h>
#include <misc/cpp/imgui_stdlib.h>

#include <optional>
#include <string>

namespace ui_editor::gui {
namespace {

namespace Json = GYO::Engine::Json;
namespace Math = GYO::Engine::Math;
namespace Ui = GYO::Engine::Ui;

const char* ScaleModeText(const Ui::UiScaleMode mode) {
    switch (mode) {
    case Ui::UiScaleMode::Fit: return "fit";
    case Ui::UiScaleMode::Expand: return "expand";
    }
    return "";
}

class InspectorPanel final {
public:
    explicit InspectorPanel(EditorView& view) : view_(view), s_(view.s), editor_(view.editor) {}

    void Draw() {
        ReadTexts();
        if (!ImGui::BeginTabBar("inspector")) return;
        if (ImGui::BeginTabItem("Element")) {
            ElementInspector();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Canvas")) {
            CanvasInspector();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Document")) {
            DocumentInspector();
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }

private:
    // The texts are read again when the selection or the document changed, and not while one is typed into.
    void ReadTexts() {
        const std::string selection = s_.canvas + "/" + s_.element;
        if (s_.textsRevision == editor_.Revision() && s_.textsSelection == selection) return;
        if (ImGui::GetIO().WantTextInput) return;
        s_.textsRevision = editor_.Revision();
        s_.textsSelection = selection;
        const auto text = [](Result<std::string> read) { return read ? std::move(read).value() : std::string(); };
        s_.elementText = s_.element.empty() ? std::string() : text(editor_.ElementText(s_.canvas, s_.element));
        s_.canvasText = s_.canvas.empty() ? std::string() : text(editor_.CanvasText(s_.canvas));
        s_.declarationsText = text(editor_.DeclarationsText());
        s_.renameTo = s_.canvas;
    }

    // A file a field names, with its mark (what it holds until a file is chosen, not found, not read by the preview)
    // and Choose....
    void FileRow(const PathField& field, const std::string& file, const char* label) {
        ImGui::PushID(label);
        ImGui::TextUnformatted(label);
        ImGui::SameLine();
        ImGui::TextWrapped("%s", file.c_str());
        if (const BrokenReason* reason = editor_.Broken().ReasonOf(field)) {
            // Saved as it is: told, not refused.
            const char* told = reason->kind == BrokenKind::AssetId     ? "an asset id from the game's gyo.ui: choose its file"
                               : reason->kind == BrokenKind::NotChosen ? "no file chosen yet"
                                                                       : "broken";
            ImGui::TextColored(ImVec4(1.0F, 0.5F, 0.4F, 1.0F), "%s (%s)", told, reason->problem.c_str());
        } else if (s_.files.missing.contains(file)) {
            ImGui::TextColored(ImVec4(1.0F, 0.7F, 0.3F, 1.0F), "not found");
        } else if (const auto failed = s_.preview->failed.find(file); failed != s_.preview->failed.end()) {
            ImGui::TextColored(ImVec4(1.0F, 0.7F, 0.3F, 1.0F), "%s", failed->second.c_str());
        }
        if (ImGui::SmallButton("Choose...")) view_.Ask({DialogPurpose::Kind::ChooseFile, field});
        ImGui::PopID();
    }

    // A rect member: a drag of it is one transaction.
    bool RectField(const char* label, Math::Vec2& value, const float speed) {
        float pair[2]{value.x, value.y};
        const bool changed = ImGui::DragFloat2(label, pair, speed);
        if (ImGui::IsItemActivated() && s_.rectEdit != RectEdit::Field) view_.BeginRectEdit(RectEdit::Field);
        value = {pair[0], pair[1]};
        return changed;
    }

    void ElementInspector() {
        const UiElement* element = view_.Selected();
        if (element == nullptr) {
            ImGui::TextWrapped("Select an element in the hierarchy or on the canvas.");
            return;
        }
        ImGui::Text("%s  (%s)", element->id.c_str(), std::string(KindOf(element->type).type).c_str());
        if (const auto why = GizmoUnsupported(element->rect)) {
            ImGui::TextColored(ImVec4(1.0F, 0.7F, 0.3F, 1.0F), "No gizmo: %s. Its rect is edited here.",
                               std::string(*why).c_str());
        }
        Ui::UiRectTransform rect = element->rect;
        bool changed = false;
        changed |= RectField("anchor min", rect.anchorMin, 0.005F);
        changed |= RectField("anchor max", rect.anchorMax, 0.005F);
        changed |= RectField("pivot", rect.pivot, 0.005F);
        changed |= RectField("position", rect.position, 1.0F);
        changed |= RectField("size delta", rect.sizeDelta, 1.0F);
        if (changed) view_.SetRect(rect);
        if (s_.rectEdit == RectEdit::Field && !ImGui::IsAnyItemActive()) view_.EndRectEdit(false);
        if (element->type == Ui::UiElementType::Image) {
            ImGui::Separator();
            if (element->textureSource) {
                ImGui::TextWrapped("image: read from \"%s\"; the preview draws a checker in its place.",
                                   element->textureSource->id.c_str());
            } else {
                FileRow(PathField::OfTexture(s_.canvas, element->id), element->textureAsset, "image");
            }
        }
        ImGui::Separator();
        ImGui::TextDisabled("The element as gyo.ui (its children aside):");
        ImGui::InputTextMultiline("##element", &s_.elementText, ImVec2(-1.0F, ImGui::GetContentRegionAvail().y - 32.0F));
        if (ImGui::Button("Apply")) {
            const std::string before = element->id;
            view_.Call(op::kSetElement, ArgumentsOf([&](Json::Writer& writer) {
                           Member(writer, key::kCanvas, s_.canvas);
                           Member(writer, key::kElement, before);
                           Member(writer, key::kValue, s_.elementText);
                       }));
            FollowRename();
        }
        ImGui::SameLine();
        if (ImGui::Button("Revert")) s_.textsRevision.reset();
    }

    // The element applied may have a new id: the one its text names.
    void FollowRename() {
        const auto document = Json::Parse(s_.elementText);
        if (!document) return;
        const auto object = document->Root().AsObject();
        if (!object) return;
        const auto id = object->Find("id");
        if (!id) return;
        if (const auto text = id->AsString(); text && view_.Selected() == nullptr) s_.element = std::string(*text);
        view_.KeepSelection();
    }

    void CanvasInspector() {
        if (view_.ShownCanvas() == nullptr) {
            ImGui::TextWrapped("No canvas.");
            return;
        }
        ImGui::SetNextItemWidth(200.0F);
        ImGui::InputText("##rename", &s_.renameTo);
        ImGui::SameLine();
        if (ImGui::Button("Rename")) {
            const std::string to = s_.renameTo;
            if (view_.Call(op::kRenameCanvas, ArgumentsOf([&](Json::Writer& writer) {
                               Member(writer, key::kCanvas, s_.canvas);
                               Member(writer, key::kTo, to);
                           }))) {
                s_.canvas = to;
            }
        }
        ImGui::TextDisabled("The canvas as gyo.ui (its elements aside):");
        ImGui::InputTextMultiline("##canvas", &s_.canvasText, ImVec2(-1.0F, ImGui::GetContentRegionAvail().y - 32.0F));
        if (ImGui::Button("Apply")) {
            view_.Call(op::kSetCanvas, ArgumentsOf([&](Json::Writer& writer) {
                           Member(writer, key::kCanvas, s_.canvas);
                           Member(writer, key::kValue, s_.canvasText);
                       }));
        }
        ImGui::SameLine();
        if (ImGui::Button("Revert")) s_.textsRevision.reset();
    }

    void DocumentInspector() {
        const UiDocument& document = editor_.Document();
        ImGui::Text("gyo.ui version %u, design canvas %.0f x %.0f, %s", document.version, document.designCanvas.size.x,
                    document.designCanvas.size.y,
                    ScaleModeText(document.designCanvas.scaleMode));
        ImGui::TextUnformatted("Fonts");
        for (const auto& [alias, file] : document.fonts) {
            FileRow(PathField::OfFont(alias), file, alias.c_str());
        }
        ImGui::Separator();
        ImGui::TextDisabled("The declarations as gyo.ui (fonts, colors, actions, bindings, ...):");
        ImGui::InputTextMultiline("##declarations", &s_.declarationsText,
                                  ImVec2(-1.0F, ImGui::GetContentRegionAvail().y - 32.0F));
        if (ImGui::Button("Apply")) {
            view_.Call(op::kSetDeclarations,
                       ArgumentsOf([&](Json::Writer& writer) { Member(writer, key::kValue, s_.declarationsText); }));
        }
        ImGui::SameLine();
        if (ImGui::Button("Revert")) s_.textsRevision.reset();
    }

    EditorView& view_;
    EditorState& s_;
    Editor& editor_;
};

} // namespace

void DrawInspector(EditorView& view) { InspectorPanel(view).Draw(); }

} // namespace ui_editor::gui
