#pragma once

// What the UI editor's window keeps in the document World, and what its parts share: the window itself, the menus
// and the unsaved prompt (EditorWindow.cpp), the hierarchy (Hierarchy.cpp), the canvas panel with the gizmo and the
// preview's pointer (Canvas.cpp), the inspector (Inspector.cpp), and the preview the canvas panel shows (Preview.cpp).
// Everything that changes the document is one of the Editor's operations (Operations.hpp), called through Run.
#include "gui/EditorAccess.hpp"

#include "ui_editor/Editor.hpp"
#include "ui_editor/GizmoMath.hpp"
#include "ui_editor/Operations.hpp"
#include "ui_editor/UiSource.hpp"

#include "engine/asset/Handle.hpp"
#include "engine/camera/Camera.hpp"
#include "engine/image/ImageData.hpp"
#include "engine/json/Writer.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/math/geometry/Rect.hpp"
#include "engine/picking/Pointer.hpp"
#include "engine/shell/ObjectText.hpp"
#include "engine/ui/UiNode.hpp"
#include "engine/ui/UiRoot.hpp"
#include "engine/window/Window.hpp"
#include "plugins/imgui_tool_window/Dialogs.hpp"
#include "plugins/imgui_tool_window/ReplacePrompt.hpp"

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace ui_editor::gui {

// What a dialog's path is for.
struct DialogPurpose final {
    enum class Kind : std::uint8_t { OpenDocument, SaveDocumentAs, ChooseFile };
    Kind kind = Kind::OpenDocument;
    PathField field{}; // ChooseFile
};

// What replaces the document: a new one, or one opened from a file (or a game's gyo.ui imported).
struct NewDocument final {};
struct OpenDocument final {
    std::string path;
};
using Replacement = std::variant<NewDocument, OpenDocument>;

// What the preview put in the World and the copy of the document it shows.
struct PreviewEntities final {
    std::optional<GYO::Engine::Camera::CameraTarget> target;
    GYO::Engine::Math::Vec2i targetSize{};
    std::optional<GYO::Kernel::EntityId> camera;
    std::optional<GYO::Kernel::EntityId> root;
    // The copy shown, of the Editor's revision and of the files' check (FileChecks::generation).
    std::shared_ptr<const UiDocument> document;
    std::optional<std::uint64_t> revision;
    std::optional<std::uint64_t> filesGeneration;
    // The pictures added to the AssetStore by file (each held here, so its id stays known), and the files that could
    // not be read into a font or a picture, with why (not read again until the document is replaced).
    std::map<std::string, GYO::Engine::Asset::Handle<GYO::Engine::Image::ImageData>, std::less<>> images;
    std::map<std::string, std::string, std::less<>> failed;
    // The picture drawn for an image whose file is not read (Preview.cpp), added once.
    std::optional<GYO::Engine::Asset::Handle<GYO::Engine::Image::ImageData>> substitute;
    std::vector<std::string> problems; // this copy's
    std::vector<std::string> actions;  // the latest last
};

// The preview this frame: the panel's size in physical pixels (the render target's, whose scale factor is 1).
struct PreviewView final {
    GYO::Engine::Math::Vec2i size{};
    bool acceptsInput = false;
};

// A pointer step asked for from outside the window (gui::PointPreview), sent next frame as the panel's.
struct QueuedPointer final {
    GYO::Engine::Math::Vec2 position{};
    PointerStep step = PointerStep::Move;
};

// The document's broken references (read again when the Editor's revision changes) and the files it names that are
// not there (Editor::MissingFiles): looked for again when the paths the document names change, and every
// kRecheckSeconds (a file put there from outside), not every frame (a rect dragged changes the revision every frame).
struct FileChecks final {
    static constexpr double kRecheckSeconds = 1.0;
    std::optional<std::uint64_t> revision;
    std::vector<BrokenReference> broken;
    // The document's paths in the order written, each with whether it holds a broken reference (not looked for), when
    // the files were looked for.
    std::vector<std::pair<std::string, bool>> paths;
    double checkedAt = 0.0;
    std::set<std::string, std::less<>> missing;
    // Grows when missing changes: the preview is built again.
    std::uint64_t generation = 0;
};

// A rect changed by ui.set_rect and nothing else since the revision before it: the preview's copy takes the rect alone.
struct RectChange final {
    std::uint64_t before = 0;
    std::uint64_t after = 0;
    std::string canvas;
    std::string element;
    GYO::Engine::Ui::UiRectTransform rect;
};

// The continuous edit of a rect under way, one transaction of the Editor's (one undo step).
enum class RectEdit : std::uint8_t {
    None,
    Gizmo, // a handle dragged
    Field, // a rect field of the inspector dragged
    Keys,  // an arrow key held
};

// The document World's Resource: the editor and what only the window keeps.
struct EditorState final {
    static constexpr bool kInSummary = false;
    std::unique_ptr<Editor> editor = std::make_unique<Editor>();
    OperationTable operations = MakeOperationTable();
    GYO::Plugins::ImguiToolWindow::DialogBook<DialogPurpose> dialogs;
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
        GYO::Engine::Math::Vec2 grab;
    };
    std::optional<Drag> dragging;
    RectEdit rectEdit = RectEdit::None;
    std::optional<RectChange> rectChange;
    bool pointerInside = false;
    bool pointerDown = false;
    std::vector<QueuedPointer> queuedPointer;
    FileChecks files;
    std::unique_ptr<PreviewEntities> preview = std::make_unique<PreviewEntities>();
    // A replacement of the document (New, or a document chosen to open) and the unsaved prompt's answer to it
    // (imgui_tool_window's CloseGuard).
    GYO::Plugins::ImguiToolWindow::ReplacePrompt<Replacement> replace;
    // A replacement asked for from outside the window's menu (gui::RequestReplace), made next frame as the menu's.
    std::optional<Replacement> replaceRequest;
};

// Calls an operation with its arguments. Its reply's text, or why it was refused, is the status line (a refusal is
// also logged); the reply's data when it was done.
std::optional<std::string> Run(EditorState& state, std::string_view name,
                               const GYO::Engine::Shell::ShellResult<std::string>& arguments);

// The arguments object of members written by write.
template <class Write>
GYO::Engine::Shell::ShellResult<std::string> ArgumentsOf(Write&& write) {
    return GYO::Engine::Shell::ObjectText(std::forward<Write>(write));
}
[[nodiscard]] GYO::Engine::Shell::ShellResult<std::string> NoArguments();
[[nodiscard]] GYO::Engine::Shell::ShellResult<std::string> PathArgument(std::string_view path);
void Member(GYO::Engine::Json::Writer& writer, std::string_view key, std::string_view value);
// The "id" of a reply (ui.add_element, ui.duplicate_element, ui.paste_element).
[[nodiscard]] std::optional<std::string> IdOf(const std::optional<std::string>& data);

[[nodiscard]] GizmoRect GizmoRectOf(const GYO::Engine::Ui::UiRectTransform& rect);
// rect's members as the gizmo leaves them; the others (position sources, fit, limits) as they were.
[[nodiscard]] GYO::Engine::Ui::UiRectTransform WithGizmoRect(GYO::Engine::Ui::UiRectTransform rect, const GizmoRect& gizmo);

// The files the document names that are not there, and its broken references, looked for again when they may have
// changed (FileChecks); now: the time in seconds.
void CheckFiles(EditorState& state, double now);

// One frame of the window: the state, the Editor, and what the parts send or read, with what they do alike.
class EditorView final {
public:
    EditorView(EditorState& state, GYO::Plugins::ImguiToolWindow::DialogTags& tags,
               GYO::Kernel::MessageWriter<GYO::Engine::Window::ShowFileDialog>& dialogs,
               GYO::Kernel::MessageWriter<GYO::Engine::Picking::PointerInput>& pointer,
               const GYO::Engine::Ui::UiRootState* root,
               const GYO::Kernel::Query<GYO::Kernel::Read<GYO::Engine::Ui::UiComputedNode>>& nodes, bool editingText)
        : s(state), editor(*state.editor), root(root), nodes(nodes), editingText(editingText), tags_(tags),
          dialogs_(dialogs), pointer_(pointer) {}

    std::optional<std::string> Call(std::string_view name, const GYO::Engine::Shell::ShellResult<std::string>& arguments) {
        return Run(s, name, arguments);
    }
    // A file dialog for purpose; its answer comes back to the window (EditorWindow.cpp).
    void Ask(DialogPurpose purpose);
    // The file a font alias or an image names now; none when there is no such field.
    [[nodiscard]] std::optional<std::string> FileOf(const PathField& field) const;
    void ChooseFile(const PathField& field, const std::string& path);

    // The canvas shown is one of the document's (the first when it is not), the element selected one of it.
    void KeepSelection();
    [[nodiscard]] const UiCanvas* ShownCanvas() const;
    [[nodiscard]] const UiElement* Selected() const;

    void Save();
    void Undo();
    void Redo();
    void Copy();
    void Paste();
    void Remove();
    void Duplicate();
    // The element to parent's children (none: the canvas's), at index there (none: the end).
    void Move(const std::string& id, const std::optional<std::string>& parent, std::optional<std::size_t> index);
    // The selected element one place up (-1) or down (+1) among its siblings.
    void Shift(int by);

    // The selected element's rect (ui.set_rect), in the rect edit under way when there is one.
    void SetRect(const GYO::Engine::Ui::UiRectTransform& rect);
    // A continuous edit of a rect begins (one transaction), the one under way ending first; it ends, kept or cancelled.
    void BeginRectEdit(RectEdit by);
    void EndRectEdit(bool cancel);

    // A step of the preview's pointer at position (logical pixels of the preview's render target).
    void SendPointer(GYO::Engine::Math::Vec2 position, GYO::Engine::Picking::PointerInput::Action action);

    EditorState& s;
    Editor& editor;
    const GYO::Engine::Ui::UiRootState* root; // the preview's, once there
    const GYO::Kernel::Query<GYO::Kernel::Read<GYO::Engine::Ui::UiComputedNode>>& nodes;
    bool editingText; // a text field of the preview is typed into

private:
    [[nodiscard]] GYO::Engine::Shell::ShellResult<std::string> ElementArgument(std::string_view id) const;

    GYO::Plugins::ImguiToolWindow::DialogTags& tags_;
    GYO::Kernel::MessageWriter<GYO::Engine::Window::ShowFileDialog>& dialogs_;
    GYO::Kernel::MessageWriter<GYO::Engine::Picking::PointerInput>& pointer_;
};

// The window's parts, each drawn into the Dear ImGui child the window gives it.
void DrawHierarchy(EditorView& view);
void DrawCanvas(EditorView& view);
void DrawInspector(EditorView& view);

// The preview's System (Preview.cpp), added with options.
void AddPreview(GYO::Kernel::Registrar& registrar, GYO::Kernel::SystemOptions options);

} // namespace ui_editor::gui
