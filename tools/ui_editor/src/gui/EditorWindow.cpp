// The UI editor's window on world_imgui (master's ui_editor panels, the window, the dialogs and the unsaved prompt now
// imgui_tool_window's): a hierarchy of the canvases and their elements (Hierarchy.cpp), an inspector (Inspector.cpp),
// and the canvas panel (Canvas.cpp), where world_ui lays out and composes a copy of the document into a render target a
// preview camera draws (Preview.cpp) and the panel shows, with the selected element's gizmo over it. Here: the window,
// its menus and keys, the dialogs' answers, and the unsaved prompt before the document is replaced. Everything that
// changes the document is one of the Editor's operations (Operations.hpp), called as the command line and tests call
// them; a continuous edit of a rect (the gizmo, a rect field, an arrow key held) is a transaction of the Editor's. In
// interactive mode the preview's root takes the input: the mouse over the panel is a pointer of its own on the
// preview's render target (picking's Custom pointer, Bevy's render_ui_to_texture), and the keys reach it through
// world_ui.
#include "gui/EditorState.hpp"

#include "ui_editor/Gui.hpp"

#include "engine/base/Error.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "plugins/imgui_tool_window/CloseGuard.hpp"
#include "plugins/imgui_tool_window/DialogWidgets.hpp"
#include "plugins/imgui_tool_window/Dialogs.hpp"
#include "plugins/imgui_tool_window/ImguiToolWindowPlugin.hpp"
#include "plugins/imgui_tool_window/ToolProduct.hpp"

#include <imgui.h>

#include <algorithm>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace ui_editor {
namespace {

namespace Base = GYO::Engine::Base;
namespace C = GYO::Engine::Camera;
namespace K = GYO::Kernel;
namespace Math = GYO::Engine::Math;
namespace O = GYO::Engine::Orchestration;
namespace Picking = GYO::Engine::Picking;
namespace TW = GYO::Plugins::ImguiToolWindow;
namespace Ui = GYO::Engine::Ui;
namespace W = GYO::Engine::Window;
using namespace gui;

constexpr float kHierarchyWidth = 280.0F;
constexpr float kInspectorWidth = 400.0F;

class Window final {
public:
    Window(EditorView& view, K::MessageWriter<W::WindowCloseRequested>& closes, TW::CloseGuard& guard)
        : view_(view), s_(view.s), editor_(view.editor), closes_(closes), guard_(guard) {}

    void Draw() {
        view_.KeepSelection();
        const ImGuiViewport* viewport = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(viewport->WorkPos);
        ImGui::SetNextWindowSize(viewport->WorkSize);
        constexpr ImGuiWindowFlags kFlags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                                            ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_MenuBar |
                                            ImGuiWindowFlags_NoBringToFrontOnFocus;
        ImGui::Begin("GYO UI Editor", nullptr, kFlags);
        Menu();
        Shortcuts();
        static_cast<void>(TW::DrawDialogWaiting(s_.dialogs));
        const float statusHeight = ImGui::GetFrameHeightWithSpacing() * 2.0F;
        ImGui::BeginChild("hierarchy", ImVec2(kHierarchyWidth, -statusHeight), ImGuiChildFlags_Borders);
        DrawHierarchy(view_);
        ImGui::EndChild();
        ImGui::SameLine();
        ImGui::BeginChild("canvas", ImVec2(-kInspectorWidth, -statusHeight));
        DrawCanvas(view_);
        ImGui::EndChild();
        ImGui::SameLine();
        ImGui::BeginChild("inspector", ImVec2(0.0F, -statusHeight), ImGuiChildFlags_Borders);
        DrawInspector(view_);
        ImGui::EndChild();
        StatusBar();
        ImGui::End();
    }

    // The unsaved prompt's turns, each frame: its Save answer saved here (through "save as" when the document has no
    // file), and the replacement it let go on done.
    void Prompt() {
        auto replacement = s_.replace.Turn(guard_, [this]() -> std::optional<bool> {
            if (editor_.DocumentPath().empty()) {
                view_.Ask({DialogPurpose::Kind::SaveDocumentAs, {}});
                return std::nullopt;
            }
            return view_.Call(op::kSave, NoArguments()).has_value();
        });
        if (replacement) ReplaceNow(*replacement);
    }

    // New or open a document: at once when nothing is unsaved, else after the prompt's answer (Prompt).
    void ReplaceDocument(Replacement replacement) {
        if (auto now = s_.replace.Ask(guard_, std::move(replacement))) ReplaceNow(*now);
    }

    // An answer to one of this window's dialogs.
    void Answer(const TW::DialogAnswer<DialogPurpose>& answer) {
        if (answer.outcome == W::FileDialogOutcome::Failed) {
            s_.status = "The system dialog failed" + (answer.error.empty() ? std::string() : ": " + answer.error);
        }
        if (answer.outcome != W::FileDialogOutcome::Chosen) {
            if (answer.purpose.kind == DialogPurpose::Kind::SaveDocumentAs) s_.replace.SaveAsAnswered(guard_, false);
            return;
        }
        switch (answer.purpose.kind) {
        case DialogPurpose::Kind::OpenDocument: ReplaceDocument(OpenDocument{answer.path}); break;
        case DialogPurpose::Kind::SaveDocumentAs: {
            const bool saved = view_.Call(op::kSave, PathArgument(answer.path)).has_value();
            s_.replace.SaveAsAnswered(guard_, saved);
            break;
        }
        case DialogPurpose::Kind::ChooseFile: view_.ChooseFile(answer.purpose.field, answer.path); break;
        }
    }

    // The pointer steps asked for from outside the window, sent as the panel's.
    void SendQueuedPointer() {
        for (const QueuedPointer& queued : std::exchange(s_.queuedPointer, {})) {
            switch (queued.step) {
            case PointerStep::Move: view_.SendPointer(queued.position, Picking::PointerInput::Action::Move); break;
            case PointerStep::Press: view_.SendPointer(queued.position, Picking::PointerInput::Action::Press); break;
            case PointerStep::Release: view_.SendPointer(queued.position, Picking::PointerInput::Action::Release); break;
            }
        }
    }

private:
    void ReplaceNow(const Replacement& replacement) {
        view_.EndRectEdit(true);
        if (const auto* open = std::get_if<OpenDocument>(&replacement)) {
            view_.Call(op::kOpen, PathArgument(open->path));
        } else {
            view_.Call(op::kNew, NoArguments());
        }
        // Another document: its files are read again, and its pictures added anew.
        s_.preview->failed.clear();
        s_.preview->images.clear();
        s_.dragging.reset();
        s_.element.clear();
        s_.canvas.clear();
        view_.KeepSelection();
    }

    void Menu() {
        if (!ImGui::BeginMenuBar()) return;
        if (ImGui::BeginMenu("File")) {
            if (ImGui::MenuItem("New")) ReplaceDocument(NewDocument{});
            if (ImGui::MenuItem("Open...", "Ctrl+O")) view_.Ask({DialogPurpose::Kind::OpenDocument, {}});
            ImGui::Separator();
            if (ImGui::MenuItem("Save", "Ctrl+S")) view_.Save();
            if (ImGui::MenuItem("Save as...")) view_.Ask({DialogPurpose::Kind::SaveDocumentAs, {}});
            ImGui::Separator();
            if (ImGui::MenuItem("Quit")) closes_.Send(W::WindowCloseRequested{});
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Edit")) {
            if (ImGui::MenuItem("Undo", "Ctrl+Z", false, editor_.CanUndo())) view_.Undo();
            if (ImGui::MenuItem("Redo", "Ctrl+Shift+Z", false, editor_.CanRedo())) view_.Redo();
            ImGui::Separator();
            if (ImGui::MenuItem("Copy", "Ctrl+C", false, !s_.element.empty())) view_.Copy();
            if (ImGui::MenuItem("Paste", "Ctrl+V", false, editor_.HasClipboard())) view_.Paste();
            if (ImGui::MenuItem("Duplicate", "Ctrl+D", false, !s_.element.empty())) view_.Duplicate();
            if (ImGui::MenuItem("Remove", "Delete", false, !s_.element.empty())) view_.Remove();
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("View")) {
            ImGui::MenuItem("Interactive preview", nullptr, &s_.interactive);
            ImGui::MenuItem("Snap to grid", nullptr, &s_.snap.enabled);
            ImGui::SetNextItemWidth(80.0F);
            ImGui::InputFloat("grid", &s_.snap.gridSize, 1.0F, 8.0F, "%.0f");
            s_.snap.gridSize = std::max(s_.snap.gridSize, 1.0F);
            ImGui::EndMenu();
        }
        ImGui::EndMenuBar();
    }

    // The editor's keys wait while a text field is typed into: Dear ImGui's, or the preview's (interactive mode).
    void Shortcuts() {
        const ImGuiIO& io = ImGui::GetIO();
        // Arrow keys let go (or taken by a text field, or the preview): the nudge they made is one step.
        if (s_.rectEdit == RectEdit::Keys && (!ArrowHeld() || io.WantTextInput || view_.editingText || s_.interactive)) {
            view_.EndRectEdit(false);
        }
        if (io.WantTextInput || view_.editingText) return;
        const bool command = io.KeyCtrl || io.KeySuper;
        if (command && ImGui::IsKeyPressed(ImGuiKey_S, false)) view_.Save();
        if (command && ImGui::IsKeyPressed(ImGuiKey_O, false)) view_.Ask({DialogPurpose::Kind::OpenDocument, {}});
        if (command && ImGui::IsKeyPressed(ImGuiKey_Z, false)) {
            if (io.KeyShift) {
                view_.Redo();
            } else {
                view_.Undo();
            }
        }
        if (s_.interactive) return; // the keys move the preview's focus
        if (command && ImGui::IsKeyPressed(ImGuiKey_C, false)) view_.Copy();
        if (command && ImGui::IsKeyPressed(ImGuiKey_V, false)) view_.Paste();
        if (command && ImGui::IsKeyPressed(ImGuiKey_D, false)) view_.Duplicate();
        if (!command && ImGui::IsKeyPressed(ImGuiKey_Delete, false)) view_.Remove();
        Nudge();
    }

    static bool ArrowHeld() {
        return ImGui::IsKeyDown(ImGuiKey_LeftArrow) || ImGui::IsKeyDown(ImGuiKey_RightArrow) ||
               ImGui::IsKeyDown(ImGuiKey_UpArrow) || ImGui::IsKeyDown(ImGuiKey_DownArrow);
    }

    // The arrow keys move the selected element one design pixel (ten with Shift) each press and repeat; while one is
    // held, one transaction (one step).
    void Nudge() {
        const UiElement* element = view_.Selected();
        if (element == nullptr || s_.dragging || s_.rectEdit == RectEdit::Field) return;
        const float step = ImGui::GetIO().KeyShift ? 10.0F : 1.0F;
        Math::Vec2 by{};
        if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow)) by.x -= step;
        if (ImGui::IsKeyPressed(ImGuiKey_RightArrow)) by.x += step;
        if (ImGui::IsKeyPressed(ImGuiKey_UpArrow)) by.y -= step;
        if (ImGui::IsKeyPressed(ImGuiKey_DownArrow)) by.y += step;
        if (by.x == 0.0F && by.y == 0.0F) return;
        if (s_.rectEdit != RectEdit::Keys) view_.BeginRectEdit(RectEdit::Keys);
        Ui::UiRectTransform rect = element->rect;
        rect.position = rect.position + by;
        view_.SetRect(rect);
    }

    void StatusBar() {
        ImGui::Separator();
        ImGui::TextUnformatted(s_.status.c_str());
        std::string file = editor_.DocumentPath().empty() ? std::string("(no file)") : editor_.DocumentPath();
        if (!editor_.ImportedFrom().empty()) file += "  imported from " + editor_.ImportedFrom();
        if (editor_.Unsaved()) file += "  (unsaved)";
        if (!s_.preview->actions.empty()) file += "  | preview: " + s_.preview->actions.back();
        ImGui::TextDisabled("%s", file.c_str());
    }

    EditorView& view_;
    EditorState& s_;
    Editor& editor_;
    K::MessageWriter<W::WindowCloseRequested>& closes_;
    TW::CloseGuard& guard_;
};

using EditingQuery = K::Query<K::Read<Ui::UiEditing>>;

K::SystemResult EditorUi(K::ResMut<EditorState> state, K::MessageReader<W::FileDialogResult> answers,
                         K::MessageWriter<W::ShowFileDialog> dialogs, K::ResMut<TW::DialogTags> tags,
                         K::MessageWriter<W::WindowCloseRequested> closes, K::ResMut<TW::CloseGuard> guard,
                         K::MessageWriter<Picking::PointerInput> pointer, K::Query<K::Read<Ui::UiRootState>> roots,
                         K::Query<K::Read<Ui::UiComputedNode>> nodes, EditingQuery editing) {
    EditorState& s = state.Get();
    TW::CloseGuard& g = guard.Get();
    s.replace.Begin(g, s.editor->Unsaved());
    const Ui::UiRootState* root = s.preview->root ? roots.Get<Ui::UiRootState>(*s.preview->root) : nullptr;
    bool editingText = false;
    editing.ForEach([&](K::EntityId, const Ui::UiEditing&) { editingText = true; });
    EditorView view(s, tags.Get(), dialogs, pointer, root, nodes, editingText);
    Window window(view, closes, g);
    for (const W::FileDialogResult* result : answers.Read()) {
        if (const auto answer = s.dialogs.Take(*result)) window.Answer(*answer);
    }
    if (s.replaceRequest) window.ReplaceDocument(std::exchange(s.replaceRequest, std::nullopt).value());
    window.Prompt();
    window.SendQueuedPointer();
    CheckFiles(s, ImGui::GetTime());
    window.Draw();
    CheckFiles(s, ImGui::GetTime());
    s.replace.End(g, s.editor->Unsaved());
    return {};
}

K::SystemOptions InUpdate(std::string name, std::vector<K::OrderTarget> after, std::vector<K::OrderTarget> before) {
    K::SystemOptions options;
    options.name = std::move(name);
    K::Mount mount;
    mount.schedule = std::string(O::DefaultSchedules::frame);
    mount.stage = std::string(O::DefaultSchedules::update);
    mount.after = std::move(after);
    mount.before = std::move(before);
    options.mounts.push_back(std::move(mount));
    return options;
}

struct EditorUiSystem final {
    static constexpr std::string_view kName = "ui_editor.EditorUi";
};

EditorState* StateOf(K::World& world) { return world.ResourceMut<EditorState>(); }

} // namespace

namespace gui {

Editor* EditorOf(K::World& world) {
    EditorState* state = StateOf(world);
    return state != nullptr ? state->editor.get() : nullptr;
}

void RequestReplace(K::World& world, std::optional<std::string> path) {
    if (EditorState* state = StateOf(world)) {
        state->replaceRequest = path ? Replacement{OpenDocument{std::move(*path)}} : Replacement{NewDocument{}};
    }
}

void Select(K::World& world, std::string canvas, std::string element) {
    if (EditorState* state = StateOf(world)) {
        state->canvas = std::move(canvas);
        state->element = std::move(element);
    }
}

void SetInteractive(K::World& world, const bool interactive) {
    if (EditorState* state = StateOf(world)) state->interactive = interactive;
}

void PointPreview(K::World& world, const Math::Vec2 position, const PointerStep step) {
    if (EditorState* state = StateOf(world)) state->queuedPointer.push_back({position, step});
}

std::optional<GizmoFrame> GizmoFrameOf(K::World& world) {
    EditorState* state = StateOf(world);
    return state != nullptr ? state->gizmo : std::nullopt;
}

std::optional<C::CameraTarget> PreviewTarget(K::World& world) {
    EditorState* state = StateOf(world);
    return state != nullptr ? state->preview->target : std::nullopt;
}

std::optional<K::EntityId> PreviewRoot(K::World& world) {
    EditorState* state = StateOf(world);
    return state != nullptr ? state->preview->root : std::nullopt;
}

std::vector<std::string> PreviewProblems(K::World& world) {
    EditorState* state = StateOf(world);
    return state != nullptr ? state->preview->problems : std::vector<std::string>{};
}

std::vector<std::string> PreviewActions(K::World& world) {
    EditorState* state = StateOf(world);
    return state != nullptr ? state->preview->actions : std::vector<std::string>{};
}

} // namespace gui

O::ProductDescription DescribeEditor(const std::string& file, const bool windowed) {
    TW::ToolProductOptions toolWindow;
    toolWindow.name = "ui_editor";
    toolWindow.title = "GYO UI Editor";
    toolWindow.size = {1600, 960};
    toolWindow.settingsApplication = "ui_editor";
    toolWindow.closeMessage = "The document has changes that are not saved.";
    // world_default_fonts: the engine's fallback fonts in world_ui's UiText, so a character the document's font lacks
    // is drawn all the same.
    toolWindow.documentUnits = {"world_asset", "world_picking", "world_ui", "world_default_fonts"};
    toolWindow.renderUnits = {"ui_render"};
    if (windowed) {
        toolWindow.documentBackend = {"sdl_window"};
        toolWindow.renderBackend = {"sdl_gpu"};
    }
    toolWindow.documentBuild = [file](O::WorldSetup& setup) {
        K::Registrar& r = setup.Registrar();
        r.Resource<EditorState>({.name = "ui_editor.EditorState"});
        // The close prompt sees this frame's unsaved state; the preview this frame's panel and document.
        r.AddSystem<&EditorUi>(InUpdate(std::string(EditorUiSystem::kName), {}, {TW::ClosePromptSystem{}}));
        AddPreview(r, InUpdate("ui_editor.PlacePreview", {EditorUiSystem{}}, {}));
        setup.Prepare([file](K::World& w) -> Base::Result<void, O::OrchestrationError> {
            EditorState state;
            if (!file.empty()) Run(state, op::kOpen, PathArgument(file));
            w.SetResource(std::move(state));
            return {};
        });
    };
    return TW::DescribeToolProduct(toolWindow);
}

} // namespace ui_editor
