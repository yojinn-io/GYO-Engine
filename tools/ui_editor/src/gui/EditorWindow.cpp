// The UI editor's window on world_imgui (master's ui_editor panels, the window, the dialogs and the unsaved prompt now
// imgui_tool_window's): a hierarchy of the canvases and their elements, an inspector, and the canvas panel, where
// world_ui lays out and composes a copy of the document into a render target a preview camera draws (ui_render) and
// the panel shows, with the selected element's gizmo over it. The copy is the document with its fonts added to UiText
// under their paths and its images added to the AssetStore, each image element naming its picture by the Handle's id;
// the document itself is not changed. Everything that changes the document is one of the Editor's operations
// (Operations.hpp), called as the command line and tests call them; a drag (the gizmo, a rect field) is a transaction
// of the Editor's. In interactive mode the preview's root takes the input: the mouse over the panel is a pointer of
// its own on the preview's render target (picking's Custom pointer, Bevy's render_ui_to_texture), and the keys reach
// it through world_ui.
#include "ElementTree.hpp"
#include "FileAccess.hpp"
#include "gui/EditorAccess.hpp"

#include "ui_editor/Editor.hpp"
#include "ui_editor/ElementKinds.hpp"
#include "ui_editor/GizmoMath.hpp"
#include "ui_editor/Gui.hpp"
#include "ui_editor/Operations.hpp"
#include "ui_editor/UiSource.hpp"

#include "engine/asset/Handle.hpp"
#include "engine/asset/LoadContext.hpp"
#include "engine/base/Error.hpp"
#include "engine/base/Log.hpp"
#include "engine/camera/Camera.hpp"
#include "engine/image/ImageData.hpp"
#include "engine/image/PngLoader.hpp"
#include "engine/io/path/PathUtils.hpp"
#include "engine/json/Document.hpp"
#include "engine/json/Writer.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/picking/Pointer.hpp"
#include "engine/render/Drawables.hpp"
#include "engine/render/RenderTargets.hpp"
#include "engine/shell/ObjectText.hpp"
#include "engine/text/FontData.hpp"
#include "engine/time/MonotonicClock.hpp"
#include "engine/transform/Transform.hpp"
#include "engine/ui/UiLayout.hpp"
#include "engine/ui/UiNode.hpp"
#include "engine/ui/UiRoot.hpp"
#include "engine/ui/UiText.hpp"
#include "engine/window/Window.hpp"
#include "engine/world_asset/AssetRequests.hpp"
#include "plugins/imgui/ImguiFrame.hpp"
#include "plugins/imgui_tool_window/CloseGuard.hpp"
#include "plugins/imgui_tool_window/DialogWidgets.hpp"
#include "plugins/imgui_tool_window/Dialogs.hpp"
#include "plugins/imgui_tool_window/ImguiToolWindowPlugin.hpp"
#include "plugins/imgui_tool_window/ToolProduct.hpp"

#include <imgui.h>
#include <misc/cpp/imgui_stdlib.h>

#include <algorithm>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace ui_editor {
namespace {

namespace Asset = GYO::Engine::Asset;
namespace Base = GYO::Engine::Base;
namespace C = GYO::Engine::Camera;
namespace Image = GYO::Engine::Image;
namespace Json = GYO::Engine::Json;
namespace K = GYO::Kernel;
namespace Math = GYO::Engine::Math;
namespace O = GYO::Engine::Orchestration;
namespace Picking = GYO::Engine::Picking;
namespace R = GYO::Engine::Render;
namespace Shell = GYO::Engine::Shell;
namespace T = GYO::Engine::Transform;
namespace Text = GYO::Engine::Text;
namespace Time = GYO::Engine::Time;
namespace TW = GYO::Plugins::ImguiToolWindow;
namespace Ui = GYO::Engine::Ui;
namespace W = GYO::Engine::Window;
namespace WorldAsset = GYO::Engine::WorldAsset;

constexpr R::Color8 kBackground{30, 32, 38, 255};
constexpr float kHierarchyWidth = 280.0F;
constexpr float kInspectorWidth = 400.0F;
constexpr float kHandleRadius = 5.0F;
constexpr std::size_t kActionsKept = 8;
// The preview's own pointer (picking's Custom kind), apart from the window's mouse.
constexpr Picking::PointerId kPreviewPointer{Picking::PointerId::Kind::Custom, 1};
constexpr const char* kElementPayload = "UI_EDITOR_ELEMENT";

// What a dialog's path is for.
struct DialogPurpose final {
    enum class Kind : std::uint8_t { OpenDocument, SaveDocumentAs, ChooseFile };
    Kind kind = Kind::OpenDocument;
    PathField field{}; // ChooseFile
};

// What the preview put in the World and the copy of the document it shows.
struct PreviewEntities final {
    std::optional<C::CameraTarget> target;
    Math::Vec2i targetSize{};
    std::optional<K::EntityId> camera;
    std::optional<K::EntityId> root;
    // The copy shown, of the Editor's revision.
    std::shared_ptr<const UiDocument> document;
    std::optional<std::uint64_t> revision;
    // The pictures added to the AssetStore by file (each held here, so its id stays known), and the files that could
    // not be read into a font or a picture, with why (not read again until the document is replaced).
    std::map<std::string, Asset::Handle<Image::ImageData>, std::less<>> images;
    std::map<std::string, std::string, std::less<>> failed;
    std::vector<std::string> problems; // this copy's
    std::vector<std::string> actions;  // the latest last
};

// The preview this frame: the panel's size in physical pixels (the render target's, whose scale factor is 1).
struct PreviewView final {
    Math::Vec2i size{};
    bool acceptsInput = false;
};

// A pointer step asked for from outside the window (gui::PointPreview), sent next frame as the panel's.
struct QueuedPointer final {
    Math::Vec2 position{};
    gui::PointerStep step = gui::PointerStep::Move;
};

// The document World's Resource: the editor and what only the window keeps.
struct EditorState final {
    static constexpr bool kInSummary = false;
    std::unique_ptr<Editor> editor = std::make_unique<Editor>();
    OperationTable operations = MakeOperationTable();
    TW::DialogBook<DialogPurpose> dialogs;
    std::string status = "New document. Open a document or a game's gyo.ui from the File menu.";
    std::string canvas;  // shown
    std::string element; // selected; empty: none
    std::string newKind = "panel";
    std::string renameTo;
    // The inspector's texts and what they were read from (selection and revision).
    std::string elementText;
    std::string canvasText;
    std::string declarationsText;
    std::optional<std::uint64_t> textsRevision;
    std::string textsSelection;
    bool interactive = false;
    GizmoSnap snap{false, 8.0F};
    std::optional<PreviewView> view;
    std::optional<GizmoFrame> gizmo; // this frame's
    struct Drag final {
        GizmoHandle handle;
        GizmoFrame start;
        Math::Vec2 grab;
    };
    std::optional<Drag> dragging;
    bool rectEditing = false; // a rect field being dragged (one transaction)
    bool pointerInside = false;
    bool pointerDown = false;
    std::vector<QueuedPointer> queuedPointer;
    std::unique_ptr<PreviewEntities> preview = std::make_unique<PreviewEntities>();
    // A replacement of the document (New, or a document chosen to open) waiting for the answer to the unsaved prompt
    // (imgui_tool_window's CloseGuard): the document to open, or none for New.
    std::optional<std::optional<std::string>> pendingReplace;
    // The "save as" was opened for the prompt's Save: its outcome is the prompt's (CloseGuard::SaveDone).
    bool savingForPrompt = false;
    // A replacement asked for from outside the window's menu (gui::RequestReplace), made next frame as the menu's.
    std::optional<std::optional<std::string>> replaceRequest;
};

void LogRefused(const std::string_view operation, const std::string& why) {
    Base::Log(Base::LogLevel::Warning, "ui_editor", std::string(operation) + " refused: " + why);
}

// Calls an operation with its arguments. Its reply's text, or why it was refused, is the status line (a refusal is
// also logged); the reply's data when it was done.
std::optional<std::string> Run(EditorState& state, const std::string_view name,
                               const Shell::ShellResult<std::string>& arguments) {
    const auto refused = [&](const std::string& why) -> std::optional<std::string> {
        LogRefused(name, why);
        state.status = std::string(name) + " refused: " + why;
        return std::nullopt;
    };
    if (!arguments) return refused(Base::Describe(arguments.error()));
    auto called = state.operations.CallText(*state.editor, name, *arguments);
    if (!called) return refused(Base::Describe(called.error()));
    if (!*called) return refused(Base::Describe(called->error()));
    state.status = std::move((*called)->text);
    return std::move((*called)->data);
}

// The arguments object of members written by write.
template <class Write>
Shell::ShellResult<std::string> ArgumentsOf(Write&& write) {
    return Shell::ObjectText(std::forward<Write>(write));
}

Shell::ShellResult<std::string> NoArguments() {
    return ArgumentsOf([](Json::Writer&) {});
}

void Member(Json::Writer& writer, const std::string_view key, const std::string_view value) {
    writer.Key(key);
    writer.String(value);
}

Shell::ShellResult<std::string> PathArgument(const std::string_view path) {
    return ArgumentsOf([&](Json::Writer& writer) { Member(writer, key::kPath, path); });
}

// The "id" of a reply (ui.add_element, ui.duplicate_element, ui.paste_element).
std::optional<std::string> IdOf(const std::optional<std::string>& data) {
    if (!data) return std::nullopt;
    const auto document = Json::Parse(*data);
    if (!document) return std::nullopt;
    const auto object = document->Root().AsObject();
    if (!object) return std::nullopt;
    const auto id = object->Find("id");
    if (!id) return std::nullopt;
    const auto text = id->AsString();
    if (!text) return std::nullopt;
    return std::string(*text);
}

GizmoRect GizmoRectOf(const Ui::UiRectTransform& rect) {
    return {rect.anchorMin, rect.anchorMax, rect.pivot, rect.position, rect.sizeDelta};
}

// rect's members as the gizmo leaves them; the others (position sources, fit, limits) as they were.
Ui::UiRectTransform WithGizmoRect(Ui::UiRectTransform rect, const GizmoRect& gizmo) {
    rect.anchorMin = gizmo.anchorMin;
    rect.anchorMax = gizmo.anchorMax;
    rect.pivot = gizmo.pivot;
    rect.position = gizmo.position;
    rect.sizeDelta = gizmo.sizeDelta;
    return rect;
}

bool Inside(const Math::Rect rect, const Math::Vec2 point) {
    return point.x >= rect.x && point.y >= rect.y && point.x < rect.x + rect.width && point.y < rect.y + rect.height;
}

ImVec2 ToImVec2(const Math::Vec2 v) { return ImVec2(v.x, v.y); }

// The image elements of elements and below them (templates included), to visit with the canvas's id.
template <class Elements, class Visit>
void ForEachImage(Elements& elements, Visit&& visit) {
    for (auto& element : elements) {
        if (element.type == Ui::UiElementType::Image) visit(element);
        ForEachImage(element.itemTemplate, visit);
        ForEachImage(element.children, visit);
    }
}

// The copy of the document the preview shows: each font file added to text under its path (as the document names it),
// each picture added to the AssetStore and named by its Handle's id. A file that is a broken reference is not read;
// one that cannot be read leaves its text or picture out, and is a problem.
void BuildPreview(const Editor& editor, PreviewEntities& preview, const WorldAsset::AssetRequests& requests, Ui::UiText& text) {
    UiDocument copy = editor.Document();
    preview.problems.clear();
    const auto failed = [&](const std::string& path, std::string why) {
        auto [entry, added] = preview.failed.emplace(path, std::move(why));
        static_cast<void>(added);
        preview.problems.push_back(path + ": " + entry->second);
    };
    for (const auto& [alias, path] : copy.fonts) {
        if (editor.Broken().ProblemOf(PathField::OfFont(alias)) != nullptr || text.HasFont(path)) continue;
        if (const auto known = preview.failed.find(path); known != preview.failed.end()) {
            preview.problems.push_back(path + ": " + known->second);
            continue;
        }
        if (!detail::FileExists(path)) continue; // a file not found (Editor::MissingFiles)
        auto bytes = detail::ReadFile(path);
        if (!bytes) {
            failed(path, Base::Describe(bytes.error()));
            continue;
        }
        auto font = Text::FontData::FromBytes(std::move(bytes).value());
        if (!font) {
            failed(path, "not a font: " + Base::Describe(font.error()));
            continue;
        }
        if (auto added = text.AddFont(path, *font); !added) failed(path, "not a font: " + Base::Describe(added.error()));
    }
    for (UiCanvas& canvas : copy.canvases) {
        ForEachImage(canvas.children, [&](UiElement& element) {
            if (editor.Broken().ProblemOf(PathField::OfTexture(canvas.id, element.id)) != nullptr) return;
            const std::string path = element.textureAsset;
            if (const auto known = preview.images.find(path); known != preview.images.end()) {
                element.textureAsset = known->second.Id().Text();
                return;
            }
            if (const auto known = preview.failed.find(path); known != preview.failed.end()) {
                preview.problems.push_back(path + ": " + known->second);
                return;
            }
            if (!detail::FileExists(path)) return;
            auto bytes = detail::ReadFile(path);
            if (!bytes) {
                failed(path, Base::Describe(bytes.error()));
                return;
            }
            const Image::PngLoader loader;
            // A loader called directly: the id is only for its messages, the file name for the references it declares.
            const std::size_t slash = path.find_last_of('/');
            Asset::LoadContext context(Asset::AssetId("ui_editor.image"),
                                       slash == std::string::npos ? path : path.substr(slash + 1), bytes->size());
            auto image = loader.Load(*bytes, Image::PngSettings{}, context);
            if (!image) {
                failed(path, "not a PNG: " + Base::Describe(image.error()));
                return;
            }
            Asset::Handle<Image::ImageData> handle = requests.Add<Image::ImageData>(std::move(image).value());
            element.textureAsset = handle.Id().Text();
            preview.images.emplace(path, std::move(handle));
        });
    }
    preview.document = std::make_shared<const UiDocument>(std::move(copy));
    preview.revision = editor.Revision();
}

class Window final {
public:
    Window(EditorState& state, TW::DialogTags& tags, K::MessageWriter<W::ShowFileDialog>& dialogs,
           K::MessageWriter<W::WindowCloseRequested>& closes, TW::CloseGuard& guard,
           K::MessageWriter<Picking::PointerInput>& pointer, const Ui::UiRootState* root,
           const K::Query<K::Read<Ui::UiComputedNode>>& nodes, const bool editingText)
        : s_(state), editor_(*state.editor), tags_(tags), dialogs_(dialogs), closes_(closes), guard_(guard),
          pointer_(pointer), root_(root), nodes_(nodes), editingText_(editingText) {}

    std::optional<std::string> Call(const std::string_view name, const Shell::ShellResult<std::string>& arguments) {
        return Run(s_, name, arguments);
    }

    void Draw() {
        KeepSelection();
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
        Hierarchy();
        ImGui::EndChild();
        ImGui::SameLine();
        ImGui::BeginChild("canvas", ImVec2(-kInspectorWidth, -statusHeight));
        Canvas();
        ImGui::EndChild();
        ImGui::SameLine();
        ImGui::BeginChild("inspector", ImVec2(0.0F, -statusHeight), ImGuiChildFlags_Borders);
        Inspector();
        ImGui::EndChild();
        StatusBar();
        ImGui::End();
    }

    // The unsaved prompt's turns, each frame: its Save answer saved here (through "save as" when the document has no
    // file), and the replacement it let go on done.
    void Prompt() {
        if (guard_.TakeSaveRequest()) {
            if (editor_.DocumentPath().empty()) {
                s_.savingForPrompt = true;
                Ask({DialogPurpose::Kind::SaveDocumentAs, {}});
            } else {
                guard_.SaveDone(Call(op::kSave, NoArguments()).has_value());
            }
        }
        if (guard_.TakeReplace()) DoPendingReplace();
    }

    // New (no path) or open a document: at once when nothing is unsaved, else after the prompt's answer (Prompt).
    void ReplaceDocument(std::optional<std::string> path) {
        s_.pendingReplace = std::move(path);
        if (guard_.ReplaceRequested()) DoPendingReplace(); // nothing unsaved
    }

    // An answer to one of this window's dialogs.
    void Answer(const TW::DialogAnswer<DialogPurpose>& answer) {
        if (answer.outcome == W::FileDialogOutcome::Failed) {
            s_.status = "The system dialog failed" + (answer.error.empty() ? std::string() : ": " + answer.error);
        }
        const bool forPrompt =
            answer.purpose.kind == DialogPurpose::Kind::SaveDocumentAs && std::exchange(s_.savingForPrompt, false);
        if (answer.outcome != W::FileDialogOutcome::Chosen) {
            if (forPrompt) guard_.SaveDone(false);
            return;
        }
        switch (answer.purpose.kind) {
        case DialogPurpose::Kind::OpenDocument: ReplaceDocument(answer.path); break;
        case DialogPurpose::Kind::SaveDocumentAs: {
            const bool saved = Call(op::kSave, PathArgument(answer.path)).has_value();
            if (forPrompt) guard_.SaveDone(saved);
            break;
        }
        case DialogPurpose::Kind::ChooseFile: ChooseFile(answer.purpose.field, answer.path); break;
        }
    }

    // The pointer steps asked for from outside the window, sent as the panel's.
    void SendQueuedPointer() {
        for (const QueuedPointer& queued : std::exchange(s_.queuedPointer, {})) {
            switch (queued.step) {
            case gui::PointerStep::Move: SendPointer(queued.position, Picking::PointerInput::Action::Move); break;
            case gui::PointerStep::Press: SendPointer(queued.position, Picking::PointerInput::Action::Press); break;
            case gui::PointerStep::Release: SendPointer(queued.position, Picking::PointerInput::Action::Release); break;
            }
        }
    }

private:
    void Ask(DialogPurpose purpose) {
        W::ShowFileDialog request;
        const W::FileDialogFilter document{"UI document or a game's gyo.ui", {"json"}};
        const std::string folder = editor_.DocumentPath().empty() ? std::string()
                                                                  : GYO::Engine::IO::Path::Parent(editor_.DocumentPath());
        switch (purpose.kind) {
        case DialogPurpose::Kind::OpenDocument:
            request.kind = W::FileDialogKind::OpenFile;
            request.filters = {document};
            request.defaultLocation = editor_.DocumentPath();
            break;
        case DialogPurpose::Kind::SaveDocumentAs:
            request.kind = W::FileDialogKind::SaveFile;
            request.filters = {{"UI document", {"json"}}};
            request.defaultLocation = editor_.DocumentPath();
            break;
        case DialogPurpose::Kind::ChooseFile: {
            request.kind = W::FileDialogKind::OpenFile;
            const bool font = purpose.field.kind == PathField::Kind::Font;
            request.filters = {font ? W::FileDialogFilter{"Font", {"ttf", "otf", "ttc", "otc"}}
                                    : W::FileDialogFilter{"PNG image", {"png"}}};
            // The file chosen now, when it is one; the document's folder otherwise.
            const std::optional<std::string> current = FileOf(purpose.field);
            request.defaultLocation = current && editor_.Broken().ProblemOf(purpose.field) == nullptr ? *current : folder;
            break;
        }
        }
        dialogs_.Send(s_.dialogs.Ask(tags_, std::move(purpose), std::move(request)));
    }

    std::optional<std::string> FileOf(const PathField& field) const {
        const UiDocument& document = editor_.Document();
        if (field.kind == PathField::Kind::Font) {
            const auto found = document.fonts.find(field.alias);
            if (found == document.fonts.end()) return std::nullopt;
            return found->second;
        }
        const UiCanvas* canvas = detail::FindCanvas(document, field.canvas);
        const UiElement* element = canvas != nullptr ? detail::FindElement(canvas->children, field.element) : nullptr;
        if (element == nullptr) return std::nullopt;
        return element->textureAsset;
    }

    void ChooseFile(const PathField& field, const std::string& path) {
        Call(op::kChooseFile, ArgumentsOf([&](Json::Writer& writer) {
                 Member(writer, key::kPath, path);
                 if (field.kind == PathField::Kind::Font) {
                     Member(writer, key::kFont, field.alias);
                 } else {
                     Member(writer, key::kCanvas, field.canvas);
                     Member(writer, key::kElement, field.element);
                 }
             }));
    }

    void DoPendingReplace() {
        if (!s_.pendingReplace) return;
        const std::optional<std::string> path = std::exchange(s_.pendingReplace, std::nullopt).value();
        if (path) {
            Call(op::kOpen, PathArgument(*path));
        } else {
            Call(op::kNew, NoArguments());
        }
        // Another document: its files are read again.
        s_.preview->failed.clear();
        s_.element.clear();
        s_.canvas.clear();
        KeepSelection();
    }

    // The canvas shown is one of the document's (the first when it is not), the element selected one of it.
    void KeepSelection() {
        const UiDocument& document = editor_.Document();
        const UiCanvas* canvas = detail::FindCanvas(document, s_.canvas);
        if (canvas == nullptr) {
            s_.canvas = document.canvases.empty() ? std::string() : document.canvases.front().id;
            canvas = detail::FindCanvas(document, s_.canvas);
            s_.element.clear();
        }
        if (canvas == nullptr || (!s_.element.empty() && detail::FindElement(canvas->children, s_.element) == nullptr)) {
            s_.element.clear();
        }
    }

    const UiCanvas* ShownCanvas() const { return detail::FindCanvas(editor_.Document(), s_.canvas); }

    const UiElement* Selected() const {
        const UiCanvas* canvas = ShownCanvas();
        if (canvas == nullptr || s_.element.empty()) return nullptr;
        return detail::FindElement(canvas->children, s_.element);
    }

    void Save() {
        if (editor_.DocumentPath().empty()) {
            Ask({DialogPurpose::Kind::SaveDocumentAs, {}});
            return;
        }
        Call(op::kSave, NoArguments());
    }

    void Undo() {
        Call(op::kUndo, NoArguments());
        KeepSelection();
    }
    void Redo() {
        Call(op::kRedo, NoArguments());
        KeepSelection();
    }

    Shell::ShellResult<std::string> ElementArgument(const std::string_view id) const {
        return ArgumentsOf([&](Json::Writer& writer) {
            Member(writer, key::kCanvas, s_.canvas);
            Member(writer, key::kElement, id);
        });
    }

    void Copy() {
        if (!s_.element.empty()) Call(op::kCopyElement, ElementArgument(s_.element));
    }

    void Paste() {
        const auto pasted = IdOf(Call(op::kPasteElement, ArgumentsOf([&](Json::Writer& writer) {
                                          Member(writer, key::kCanvas, s_.canvas);
                                          if (!s_.element.empty()) Member(writer, key::kAfter, s_.element);
                                      })));
        if (pasted) s_.element = *pasted;
    }

    void Remove() {
        if (s_.element.empty()) return;
        if (Call(op::kRemoveElement, ElementArgument(s_.element))) s_.element.clear();
    }

    void Duplicate() {
        if (s_.element.empty()) return;
        if (const auto copy = IdOf(Call(op::kDuplicateElement, ElementArgument(s_.element)))) s_.element = *copy;
    }

    // The element to parent's children (none: the canvas's), at index there (none: the end).
    void Move(const std::string& id, const std::optional<std::string>& parent, const std::optional<std::size_t> index) {
        Call(op::kMoveElement, ArgumentsOf([&](Json::Writer& writer) {
                 Member(writer, key::kCanvas, s_.canvas);
                 Member(writer, key::kElement, id);
                 if (parent) Member(writer, key::kParent, *parent);
                 if (index) {
                     writer.Key(key::kIndex);
                     writer.Uint(*index);
                 }
             }));
    }

    // The selected element one place up (-1) or down (+1) among its siblings.
    void Shift(const int by) {
        const UiCanvas* canvas = ShownCanvas();
        if (canvas == nullptr || s_.element.empty()) return;
        const UiElement* parent = detail::ParentOf(canvas->children, s_.element);
        const std::vector<UiElement>& siblings = parent != nullptr ? parent->children : canvas->children;
        const auto at = std::find_if(siblings.begin(), siblings.end(), [&](const UiElement& e) { return e.id == s_.element; });
        if (at == siblings.end()) return;
        const auto index = static_cast<std::ptrdiff_t>(at - siblings.begin()) + by;
        if (index < 0 || index >= static_cast<std::ptrdiff_t>(siblings.size())) return;
        Move(s_.element, parent != nullptr ? std::optional<std::string>(parent->id) : std::nullopt,
             static_cast<std::size_t>(index));
    }

    void Menu() {
        if (!ImGui::BeginMenuBar()) return;
        if (ImGui::BeginMenu("File")) {
            if (ImGui::MenuItem("New")) ReplaceDocument(std::nullopt);
            if (ImGui::MenuItem("Open...", "Ctrl+O")) Ask({DialogPurpose::Kind::OpenDocument, {}});
            ImGui::Separator();
            if (ImGui::MenuItem("Save", "Ctrl+S")) Save();
            if (ImGui::MenuItem("Save as...")) Ask({DialogPurpose::Kind::SaveDocumentAs, {}});
            ImGui::Separator();
            if (ImGui::MenuItem("Quit")) closes_.Send(W::WindowCloseRequested{});
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Edit")) {
            if (ImGui::MenuItem("Undo", "Ctrl+Z", false, editor_.CanUndo())) Undo();
            if (ImGui::MenuItem("Redo", "Ctrl+Shift+Z", false, editor_.CanRedo())) Redo();
            ImGui::Separator();
            if (ImGui::MenuItem("Copy", "Ctrl+C", false, !s_.element.empty())) Copy();
            if (ImGui::MenuItem("Paste", "Ctrl+V", false, editor_.HasClipboard())) Paste();
            if (ImGui::MenuItem("Duplicate", "Ctrl+D", false, !s_.element.empty())) Duplicate();
            if (ImGui::MenuItem("Remove", "Delete", false, !s_.element.empty())) Remove();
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
        if (io.WantTextInput || editingText_) return;
        const bool command = io.KeyCtrl || io.KeySuper;
        if (command && ImGui::IsKeyPressed(ImGuiKey_S, false)) Save();
        if (command && ImGui::IsKeyPressed(ImGuiKey_O, false)) Ask({DialogPurpose::Kind::OpenDocument, {}});
        if (command && ImGui::IsKeyPressed(ImGuiKey_Z, false)) {
            if (io.KeyShift) {
                Redo();
            } else {
                Undo();
            }
        }
        if (s_.interactive) return; // the keys move the preview's focus
        if (command && ImGui::IsKeyPressed(ImGuiKey_C, false)) Copy();
        if (command && ImGui::IsKeyPressed(ImGuiKey_V, false)) Paste();
        if (command && ImGui::IsKeyPressed(ImGuiKey_D, false)) Duplicate();
        if (!command && ImGui::IsKeyPressed(ImGuiKey_Delete, false)) Remove();
        Nudge();
    }

    // The arrow keys move the selected element one design pixel (ten with Shift), one step each.
    void Nudge() {
        const UiElement* element = Selected();
        if (element == nullptr || s_.dragging) return;
        const float step = ImGui::GetIO().KeyShift ? 10.0F : 1.0F;
        Math::Vec2 by{};
        if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow)) by.x -= step;
        if (ImGui::IsKeyPressed(ImGuiKey_RightArrow)) by.x += step;
        if (ImGui::IsKeyPressed(ImGuiKey_UpArrow)) by.y -= step;
        if (ImGui::IsKeyPressed(ImGuiKey_DownArrow)) by.y += step;
        if (by.x == 0.0F && by.y == 0.0F) return;
        Ui::UiRectTransform rect = element->rect;
        rect.position = rect.position + by;
        SetRect(rect);
    }

    void SetRect(const Ui::UiRectTransform& rect) {
        if (auto set = editor_.SetElementRect(s_.canvas, s_.element, rect); !set) {
            s_.status = "The rect is refused: " + Base::Describe(set.error());
        }
    }

    // ---- the hierarchy

    void Hierarchy() {
        const UiDocument& document = editor_.Document();
        ImGui::TextUnformatted("Canvases");
        for (const UiCanvas& canvas : document.canvases) {
            if (ImGui::Selectable((canvas.id + "##canvas").c_str(), canvas.id == s_.canvas)) {
                s_.canvas = canvas.id;
                s_.element.clear();
            }
        }
        if (ImGui::Button("Add canvas")) {
            const auto added = IdOf(Call(op::kAddCanvas, NoArguments()));
            if (added) {
                s_.canvas = *added;
                s_.element.clear();
            }
        }
        ImGui::SameLine();
        ImGui::BeginDisabled(s_.canvas.empty());
        if (ImGui::Button("Remove canvas")) {
            Call(op::kRemoveCanvas, ArgumentsOf([&](Json::Writer& writer) { Member(writer, key::kCanvas, s_.canvas); }));
            KeepSelection();
        }
        ImGui::EndDisabled();
        ImGui::Separator();
        const UiCanvas* canvas = ShownCanvas();
        if (canvas == nullptr) {
            ImGui::TextWrapped("No canvas.");
            return;
        }
        ElementTools();
        if (ImGui::TreeNodeEx((canvas->id + "##root").c_str(),
                              ImGuiTreeNodeFlags_DefaultOpen | (s_.element.empty() ? static_cast<int>(ImGuiTreeNodeFlags_Selected) : 0))) {
            if (ImGui::IsItemClicked()) s_.element.clear();
            DropOnto(std::nullopt);
            std::optional<std::pair<std::string, std::optional<std::string>>> moved;
            for (const UiElement& element : canvas->children) Tree(element, moved);
            ImGui::TreePop();
            if (moved) Move(moved->first, moved->second, std::nullopt);
        }
        References();
    }

    void ElementTools() {
        ImGui::SetNextItemWidth(140.0F);
        if (ImGui::BeginCombo("##kind", s_.newKind.c_str())) {
            for (const ElementKind& kind : ElementKinds()) {
                if (ImGui::Selectable(std::string(kind.type).c_str(), s_.newKind == kind.type)) s_.newKind = kind.type;
            }
            ImGui::EndCombo();
        }
        ImGui::SameLine();
        if (ImGui::Button("Add")) {
            const auto added = IdOf(Call(op::kAddElement, ArgumentsOf([&](Json::Writer& writer) {
                                             Member(writer, key::kCanvas, s_.canvas);
                                             Member(writer, key::kKind, s_.newKind);
                                             if (!s_.element.empty()) Member(writer, key::kParent, s_.element);
                                         })));
            if (added) s_.element = *added;
        }
        const bool none = s_.element.empty();
        ImGui::BeginDisabled(none);
        if (ImGui::SmallButton("Remove")) Remove();
        ImGui::SameLine();
        if (ImGui::SmallButton("Duplicate")) Duplicate();
        ImGui::SameLine();
        if (ImGui::SmallButton("Copy")) Copy();
        ImGui::SameLine();
        ImGui::EndDisabled();
        ImGui::BeginDisabled(!editor_.HasClipboard());
        if (ImGui::SmallButton("Paste")) Paste();
        ImGui::EndDisabled();
        ImGui::BeginDisabled(none);
        if (ImGui::SmallButton("Up")) Shift(-1);
        ImGui::SameLine();
        if (ImGui::SmallButton("Down")) Shift(1);
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::TextDisabled("(drag onto an element to move it in)");
    }

    // An element of the tree: selected by a click, dragged onto another (or the canvas) to move in.
    void Tree(const UiElement& element, std::optional<std::pair<std::string, std::optional<std::string>>>& moved) {
        ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_DefaultOpen;
        if (element.children.empty()) flags |= ImGuiTreeNodeFlags_Leaf;
        if (element.id == s_.element) flags |= ImGuiTreeNodeFlags_Selected;
        const std::string label = element.id + "  (" + std::string(KindOf(element.type).type) + ")##" + element.id;
        const bool open = ImGui::TreeNodeEx(label.c_str(), flags);
        if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen()) s_.element = element.id;
        if (ImGui::BeginDragDropSource()) {
            ImGui::SetDragDropPayload(kElementPayload, element.id.data(), element.id.size());
            ImGui::TextUnformatted(element.id.c_str());
            ImGui::EndDragDropSource();
        }
        if (const auto dropped = DropOnto(element.id)) moved = {*dropped, element.id};
        if (open) {
            for (const UiElement& child : element.children) Tree(child, moved);
            ImGui::TreePop();
        }
    }

    // The element dropped onto the item just drawn (parent: the element it stands for, none for the canvas).
    std::optional<std::string> DropOnto(const std::optional<std::string>& parent) {
        if (!ImGui::BeginDragDropTarget()) return std::nullopt;
        std::optional<std::string> dropped;
        if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(kElementPayload)) {
            dropped = std::string(static_cast<const char*>(payload->Data), static_cast<std::size_t>(payload->DataSize));
        }
        ImGui::EndDragDropTarget();
        if (dropped && !parent) Move(*dropped, std::nullopt, std::nullopt);
        return parent ? dropped : std::nullopt;
    }

    // The references to put right: broken ones, files not found, files the preview could not read.
    void References() {
        const std::vector<BrokenReference> broken = editor_.BrokenReferences();
        const std::vector<std::string> missing = editor_.MissingFiles();
        if (broken.empty() && missing.empty() && s_.preview->problems.empty()) return;
        ImGui::Separator();
        if (!broken.empty()) {
            ImGui::TextColored(ImVec4(1.0F, 0.5F, 0.4F, 1.0F), "Broken references (choose the file):");
            for (const BrokenReference& reference : broken) {
                ImGui::TextWrapped("%s: %s (%s)", reference.where.c_str(), reference.reference.c_str(), reference.problem.c_str());
            }
        }
        if (!missing.empty()) {
            ImGui::TextColored(ImVec4(1.0F, 0.7F, 0.3F, 1.0F), "Files not found:");
            for (const std::string& file : missing) ImGui::TextWrapped("%s", file.c_str());
        }
        if (!s_.preview->problems.empty()) {
            ImGui::TextColored(ImVec4(1.0F, 0.7F, 0.3F, 1.0F), "Not shown in the preview:");
            for (const std::string& problem : s_.preview->problems) ImGui::TextWrapped("%s", problem.c_str());
        }
    }

    // ---- the canvas panel

    void Canvas() {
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
            SendPointer({}, Picking::PointerInput::Action::Leave);
            s_.pointerInside = false;
            s_.pointerDown = false;
        }
        s_.gizmo = Frame(origin, perPixel);
        Gizmo(origin, perPixel, hovered, at, size);
    }

    // The canvas's rectangle in pixels of the root's viewport (FitDesignCanvas: world_ui's fit).
    Math::Rect CanvasRect() const {
        const Ui::UiCanvasFit fit = Ui::FitDesignCanvas(editor_.Document().designCanvas.size, root_->viewport);
        const Math::Vec2 size = editor_.Document().designCanvas.size;
        return {fit.offset.x, fit.offset.y, size.x * fit.scale, size.y * fit.scale};
    }

    // A rectangle in pixels of the root's viewport in screen pixels.
    Math::Rect ToScreen(const Math::Rect rect, const Math::Vec2 origin, const Math::Vec2 perPixel) const {
        const Math::Vec2 offset = root_->viewportPosition;
        return {origin.x + (offset.x + rect.x) / perPixel.x, origin.y + (offset.y + rect.y) / perPixel.y,
                rect.width / perPixel.x, rect.height / perPixel.y};
    }

    std::optional<Math::Rect> BoundsOf(const std::string_view id) const {
        const std::optional<K::EntityId> node = root_->Node(id);
        if (!node) return std::nullopt;
        const auto* computed = nodes_.Get<Ui::UiComputedNode>(*node);
        if (computed == nullptr || !computed->shown) return std::nullopt;
        return computed->boundsPixels;
    }

    // The selected element's gizmo, from where world_ui laid it and its parent out (the last layout).
    std::optional<GizmoFrame> Frame(const Math::Vec2 origin, const Math::Vec2 perPixel) const {
        const UiElement* element = Selected();
        const UiCanvas* canvas = ShownCanvas();
        if (element == nullptr || canvas == nullptr || root_ == nullptr || !root_->shown ||
            root_->spawnedCanvas != s_.canvas) {
            return std::nullopt;
        }
        const std::optional<Math::Rect> bounds = BoundsOf(element->id);
        if (!bounds) return std::nullopt;
        const UiElement* parent = detail::ParentOf(canvas->children, element->id);
        std::optional<Math::Rect> parentBounds = parent != nullptr ? BoundsOf(parent->id) : std::optional<Math::Rect>(CanvasRect());
        if (!parentBounds) return std::nullopt;
        const float fit = Ui::FitDesignCanvas(editor_.Document().designCanvas.size, root_->viewport).scale;
        return GizmoFrame{ToScreen(*parentBounds, origin, perPixel), ToScreen(*bounds, origin, perPixel),
                          GizmoRectOf(element->rect), fit / perPixel.x};
    }

    // The element laid out on top under a screen point, by world_ui's draw order; empty: none.
    std::string TopmostAt(const Math::Vec2 point, const Math::Vec2 origin, const Math::Vec2 perPixel) const {
        if (root_ == nullptr || !root_->shown) return {};
        for (auto it = root_->stack.rbegin(); it != root_->stack.rend(); ++it) {
            const auto* computed = nodes_.Get<Ui::UiComputedNode>(*it);
            if (computed == nullptr || !Inside(ToScreen(computed->boundsPixels, origin, perPixel), point)) continue;
            for (const auto& [id, node] : root_->nodes) {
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
                editor_.BeginEdit();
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
                if (const UiElement* element = Selected()) SetRect(WithGizmoRect(element->rect, rect));
            } else {
                EndDrag(false);
            }
        }
        if (s_.gizmo) DrawGizmo(*s_.gizmo, at, size);
    }

    void EndDrag(const bool cancel) {
        if (!s_.dragging) return;
        s_.dragging.reset();
        if (cancel) {
            editor_.CancelEdit();
        } else {
            editor_.EndEdit();
            s_.status = "Moved " + s_.element;
        }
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
                SendPointer(position, Picking::PointerInput::Action::Release);
                s_.pointerDown = false;
            }
            if (s_.pointerInside && !s_.pointerDown) {
                SendPointer(position, Picking::PointerInput::Action::Leave);
                s_.pointerInside = false;
            }
            return;
        }
        if (!s_.pointerInside || io.MouseDelta.x != 0.0F || io.MouseDelta.y != 0.0F) {
            SendPointer(position, Picking::PointerInput::Action::Move);
            s_.pointerInside = true;
        }
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            SendPointer(position, Picking::PointerInput::Action::Press);
            s_.pointerDown = true;
        }
        if (s_.pointerDown && ImGui::IsMouseReleased(ImGuiMouseButton_Left)) {
            SendPointer(position, Picking::PointerInput::Action::Release);
            s_.pointerDown = false;
        }
    }

    void SendPointer(const Math::Vec2 position, const Picking::PointerInput::Action action) {
        if (!s_.preview->target) return;
        Picking::PointerInput input;
        input.pointer = kPreviewPointer;
        input.location = Picking::PointerLocation{*s_.preview->target, position};
        input.action = action;
        input.button = Picking::PointerButton::Primary;
        input.time = Time::Now();
        pointer_.Send(std::move(input));
    }

    // ---- the inspector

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

    void Inspector() {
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

    // A file a field names, with its mark (broken, not found, not read by the preview) and Choose....
    void FileRow(const PathField& field, const std::string& file, const char* label) {
        ImGui::PushID(label);
        ImGui::TextUnformatted(label);
        ImGui::SameLine();
        ImGui::TextWrapped("%s", file.c_str());
        if (const std::string* problem = editor_.Broken().ProblemOf(field)) {
            ImGui::TextColored(ImVec4(1.0F, 0.5F, 0.4F, 1.0F), "broken: %s", problem->c_str());
        } else if (!detail::FileExists(file)) {
            ImGui::TextColored(ImVec4(1.0F, 0.7F, 0.3F, 1.0F), "not found");
        } else if (const auto failed = s_.preview->failed.find(file); failed != s_.preview->failed.end()) {
            ImGui::TextColored(ImVec4(1.0F, 0.7F, 0.3F, 1.0F), "%s", failed->second.c_str());
        }
        if (ImGui::SmallButton("Choose...")) Ask({DialogPurpose::Kind::ChooseFile, field});
        ImGui::PopID();
    }

    // A rect member: a drag of it is one transaction.
    bool RectField(const char* label, Math::Vec2& value, const float speed) {
        float pair[2]{value.x, value.y};
        const bool changed = ImGui::DragFloat2(label, pair, speed);
        if (ImGui::IsItemActivated() && !s_.rectEditing) {
            editor_.BeginEdit();
            s_.rectEditing = true;
        }
        value = {pair[0], pair[1]};
        return changed;
    }

    void ElementInspector() {
        const UiElement* element = Selected();
        if (element == nullptr) {
            ImGui::TextWrapped("Select an element in the hierarchy or on the canvas.");
            return;
        }
        ImGui::Text("%s  (%s)", element->id.c_str(), std::string(KindOf(element->type).type).c_str());
        Ui::UiRectTransform rect = element->rect;
        bool changed = false;
        changed |= RectField("anchor min", rect.anchorMin, 0.005F);
        changed |= RectField("anchor max", rect.anchorMax, 0.005F);
        changed |= RectField("pivot", rect.pivot, 0.005F);
        changed |= RectField("position", rect.position, 1.0F);
        changed |= RectField("size delta", rect.sizeDelta, 1.0F);
        if (changed) SetRect(rect);
        if (s_.rectEditing && !ImGui::IsAnyItemActive()) {
            editor_.EndEdit();
            s_.rectEditing = false;
        }
        if (element->type == Ui::UiElementType::Image) {
            ImGui::Separator();
            FileRow(PathField::OfTexture(s_.canvas, element->id), element->textureAsset, "image");
        }
        ImGui::Separator();
        ImGui::TextDisabled("The element as gyo.ui (its children aside):");
        ImGui::InputTextMultiline("##element", &s_.elementText, ImVec2(-1.0F, ImGui::GetContentRegionAvail().y - 32.0F));
        if (ImGui::Button("Apply")) {
            const std::string before = element->id;
            Call(op::kSetElement, ArgumentsOf([&](Json::Writer& writer) {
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
        if (const auto text = id->AsString(); text && Selected() == nullptr) s_.element = std::string(*text);
        KeepSelection();
    }

    void CanvasInspector() {
        if (ShownCanvas() == nullptr) {
            ImGui::TextWrapped("No canvas.");
            return;
        }
        ImGui::SetNextItemWidth(200.0F);
        ImGui::InputText("##rename", &s_.renameTo);
        ImGui::SameLine();
        if (ImGui::Button("Rename")) {
            const std::string to = s_.renameTo;
            if (Call(op::kRenameCanvas, ArgumentsOf([&](Json::Writer& writer) {
                         Member(writer, key::kCanvas, s_.canvas);
                         Member(writer, key::kTo, to);
                     }))) {
                s_.canvas = to;
            }
        }
        ImGui::TextDisabled("The canvas as gyo.ui (its elements aside):");
        ImGui::InputTextMultiline("##canvas", &s_.canvasText, ImVec2(-1.0F, ImGui::GetContentRegionAvail().y - 32.0F));
        if (ImGui::Button("Apply")) {
            Call(op::kSetCanvas, ArgumentsOf([&](Json::Writer& writer) {
                     Member(writer, key::kCanvas, s_.canvas);
                     Member(writer, key::kValue, s_.canvasText);
                 }));
        }
        ImGui::SameLine();
        if (ImGui::Button("Revert")) s_.textsRevision.reset();
    }

    void DocumentInspector() {
        const UiDocument& document = editor_.Document();
        ImGui::Text("gyo.ui version %u, design canvas %.0f x %.0f", document.version, document.designCanvas.size.x,
                    document.designCanvas.size.y);
        ImGui::TextUnformatted("Fonts");
        for (const auto& [alias, file] : document.fonts) {
            FileRow(PathField::OfFont(alias), file, alias.c_str());
        }
        ImGui::Separator();
        ImGui::TextDisabled("The declarations as gyo.ui (fonts, colors, actions, bindings, ...):");
        ImGui::InputTextMultiline("##declarations", &s_.declarationsText,
                                  ImVec2(-1.0F, ImGui::GetContentRegionAvail().y - 32.0F));
        if (ImGui::Button("Apply")) {
            Call(op::kSetDeclarations, ArgumentsOf([&](Json::Writer& writer) { Member(writer, key::kValue, s_.declarationsText); }));
        }
        ImGui::SameLine();
        if (ImGui::Button("Revert")) s_.textsRevision.reset();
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

    EditorState& s_;
    Editor& editor_;
    TW::DialogTags& tags_;
    K::MessageWriter<W::ShowFileDialog>& dialogs_;
    K::MessageWriter<W::WindowCloseRequested>& closes_;
    TW::CloseGuard& guard_;
    K::MessageWriter<Picking::PointerInput>& pointer_;
    const Ui::UiRootState* root_; // the preview's, once there
    const K::Query<K::Read<Ui::UiComputedNode>>& nodes_;
    bool editingText_;
};

using EditingQuery = K::Query<K::Read<Ui::UiEditing>>;

K::SystemResult EditorUi(K::ResMut<EditorState> state, K::MessageReader<W::FileDialogResult> answers,
                         K::MessageWriter<W::ShowFileDialog> dialogs, K::ResMut<TW::DialogTags> tags,
                         K::MessageWriter<W::WindowCloseRequested> closes, K::ResMut<TW::CloseGuard> guard,
                         K::MessageWriter<Picking::PointerInput> pointer, K::Query<K::Read<Ui::UiRootState>> roots,
                         K::Query<K::Read<Ui::UiComputedNode>> nodes, EditingQuery editing) {
    EditorState& s = state.Get();
    TW::CloseGuard& g = guard.Get();
    g.OfferSave(true);
    g.SetUnsaved(s.editor->Unsaved());
    const Ui::UiRootState* root = s.preview->root ? roots.Get<Ui::UiRootState>(*s.preview->root) : nullptr;
    bool editingText = false;
    editing.ForEach([&](K::EntityId, const Ui::UiEditing&) { editingText = true; });
    Window window(s, tags.Get(), dialogs, closes, g, pointer, root, nodes, editingText);
    for (const W::FileDialogResult* result : answers.Read()) {
        if (const auto answer = s.dialogs.Take(*result)) window.Answer(*answer);
    }
    if (s.replaceRequest) window.ReplaceDocument(std::exchange(s.replaceRequest, std::nullopt).value());
    window.Prompt();
    window.SendQueuedPointer();
    window.Draw();
    g.SetUnsaved(s.editor->Unsaved());
    return {};
}

// The preview camera on a render target the size of the canvas panel (made anew when it changes: RenderTargets has no
// resize), and the root showing the copy of the document (built again when the Editor's revision changes), its
// bindings at their preview values (and as the preview's actions set them in interactive mode).
K::SystemResult PlacePreview(
    K::ResMut<EditorState> state, K::ResMut<R::RenderTargets> targets, K::Res<WorldAsset::AssetRequests> requests,
    K::ResMut<Ui::UiText> text, K::MessageReader<Ui::UiAction> actions,
    K::Spawn<K::Bundle<C::Camera, C::Camera2d, C::CameraTarget, C::Projection, C::ComputedCamera, C::CameraView,
                       T::Transform, T::GlobalTransform, R::ClearColorConfig>>
        spawnCamera,
    K::Spawn<K::Bundle<Ui::UiRoot, Ui::UiBindings>> spawnRoot,
    K::Query<K::Write<C::CameraTarget>> cameras, K::Query<K::Write<Ui::UiRoot>, K::Write<Ui::UiBindings>> roots) {
    EditorState& s = state.Get();
    PreviewEntities& preview = *s.preview;
    if (!s.view) return {};
    const Math::Vec2i size = s.view->size;
    if (!preview.target || preview.targetSize != size) {
        if (preview.target) targets.Get().Release(*preview.target);
        preview.target = targets.Get().Create(
            R::SourceTargetDesc{R::TargetSize{static_cast<std::uint32_t>(size.x), static_cast<std::uint32_t>(size.y)}});
        preview.targetSize = size;
    }
    if (!preview.camera) {
        const T::Transform at{};
        auto id = spawnCamera.New(C::Camera{}, C::Camera2d{}, *preview.target,
                                  C::Projection{C::OrthographicProjection::Default2d()}, C::ComputedCamera{},
                                  C::CameraView{}, at, T::GlobalTransform{T::ToMatrix(at)},
                                  R::ClearColorConfig{R::ClearColorConfig::Mode::Custom, kBackground});
        if (!id) return Base::Err(std::move(id).error());
        preview.camera = *id;
        return {};
    }
    if (!cameras.Contains(*preview.camera)) return {}; // spawned this frame, there after the sync point
    if (cameras.Get<C::CameraTarget>(*preview.camera)->id != preview.target->id) {
        *cameras.GetMut<C::CameraTarget>(*preview.camera) = *preview.target;
    }

    const bool rebuilt = preview.revision != s.editor->Revision();
    if (rebuilt) BuildPreview(*s.editor, preview, *requests, text.Get());
    const auto bindingsOf = [&] {
        Ui::UiBindings bindings;
        for (auto& [id, value] : Ui::PreviewBindings(*preview.document)) bindings.Set(id, std::move(value));
        return bindings;
    };
    if (!preview.root) {
        Ui::UiRoot root;
        root.document = preview.document;
        root.canvas = s.canvas;
        root.camera = *preview.camera;
        root.acceptsInput = s.view->acceptsInput;
        auto id = spawnRoot.New(std::move(root), bindingsOf());
        if (!id) return Base::Err(std::move(id).error());
        preview.root = *id;
        return {};
    }
    if (!roots.Contains(*preview.root)) return {};
    // Taken mutably only to change (a mutable access marks the component changed).
    const Ui::UiRoot& shown = *roots.Get<Ui::UiRoot>(*preview.root);
    if (rebuilt || shown.canvas != s.canvas || shown.acceptsInput != s.view->acceptsInput) {
        Ui::UiRoot& root = *roots.GetMut<Ui::UiRoot>(*preview.root);
        root.document = preview.document;
        root.canvas = s.canvas;
        root.acceptsInput = s.view->acceptsInput;
    }
    if (rebuilt) *roots.GetMut<Ui::UiBindings>(*preview.root) = bindingsOf();
    // The preview's actions: a slider's or a text field's value set into its binding, as a game would (master's
    // PreviewAdapter); each one noted.
    for (const Ui::UiAction* action : actions.Read()) {
        if (action->root != *preview.root) continue;
        preview.actions.push_back(action->action + " from " + (action->element.empty() ? "the canvas" : action->element));
        if (preview.actions.size() > kActionsKept) preview.actions.erase(preview.actions.begin());
        const UiCanvas* canvas = detail::FindCanvas(*preview.document, s.canvas);
        const UiElement* element = canvas != nullptr ? detail::FindElement(canvas->children, action->element) : nullptr;
        if (element == nullptr || element->binding.empty()) continue;
        if (const auto* number = std::get_if<double>(&action->payload)) {
            roots.GetMut<Ui::UiBindings>(*preview.root)->Set(element->binding, *number);
        } else if (const auto* string = std::get_if<std::string>(&action->payload)) {
            roots.GetMut<Ui::UiBindings>(*preview.root)->Set(element->binding, *string);
        }
    }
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
    if (EditorState* state = StateOf(world)) state->replaceRequest = std::move(path);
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
    toolWindow.documentUnits = {"world_asset", "world_picking", "world_ui"};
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
        r.AddSystem<&PlacePreview>(InUpdate("ui_editor.PlacePreview", {EditorUiSystem{}}, {}));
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
