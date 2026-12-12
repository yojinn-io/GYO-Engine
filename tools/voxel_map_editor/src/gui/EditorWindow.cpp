// The window: the editing model (Editing.hpp, Tools.hpp) under Dear ImGui, and the map drawn by a preview camera into
// a render target the panel shows (tools-port declaration section 4.2, point 7). Master's EditorWindow.cpp, its panels
// and tools as they were, without T5's (the line, extrude, the free camera); the preview is the Engine's now: each
// baked chunk a Mesh3d of the voxel_map Module's expansion (ChunkModel.hpp), the camera the camera Module's, picking a
// CPU ray from the camera Module's ViewportToWorld. Everything that changes the grid goes through EditSession; this
// file draws, forwards input and keeps the World's preview entities in step. Opening, saving, importing, undo and
// redo are the document's operations (Operations.hpp), called as the command line and tests call them; a drag edits
// the session directly, frame by frame.
#include "gui/ChunkModel.hpp"
#include "gui/EditorState.hpp"
#include "gui/OrbitView.hpp"
#include "gui/Shortcuts.hpp"

#include "voxel_map_editor/Document.hpp"
#include "voxel_map_editor/Editing.hpp"
#include "voxel_map_editor/GoxImport.hpp"
#include "voxel_map_editor/Gui.hpp"
#include "voxel_map_editor/Operations.hpp"
#include "voxel_map_editor/Tools.hpp"
#include "voxel_map_editor/Visibility.hpp"

#include "engine/base/Error.hpp"
#include "engine/base/Log.hpp"
#include "engine/camera/Camera.hpp"
#include "engine/json/Writer.hpp"
#include "engine/math/linear/VecInt.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/math/linear/Quaternion.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/render/Drawables.hpp"
#include "engine/render/RenderTargets.hpp"
#include "engine/shell/ObjectText.hpp"
#include "engine/transform/Transform.hpp"
#include "engine/window/Window.hpp"
#include "plugins/imgui/ImguiFrame.hpp"
#include "plugins/imgui_tool_window/CloseGuard.hpp"
#include "plugins/imgui_tool_window/DialogWidgets.hpp"
#include "plugins/imgui_tool_window/Dialogs.hpp"
#include "plugins/imgui_tool_window/ToolProduct.hpp"
#include "plugins/imgui_tool_window/ImguiToolWindowPlugin.hpp"

#include <imgui.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace voxel_map_editor::gui {
namespace {

namespace Base = GYO::Engine::Base;
namespace C = GYO::Engine::Camera;
namespace Json = GYO::Engine::Json;
namespace K = GYO::Kernel;
namespace Math = GYO::Engine::Math;
namespace O = GYO::Engine::Orchestration;
namespace R = GYO::Engine::Render;
namespace Shell = GYO::Engine::Shell;
namespace T = GYO::Engine::Transform;
namespace TW = GYO::Plugins::ImguiToolWindow;
namespace W = GYO::Engine::Window;

// Goxel's tools of T2, in the order of their keys in Shortcuts.cpp. Markers are not placed here: the map editor edits
// geometry, the game's scene files place what stands on it (decision v8-arch-map-scene-split).
enum class Tool : std::uint8_t { Brush, Shape, Laser, Plane, Picker };
constexpr std::array<const char*, 5> kToolNames{"Brush (B)", "Shape (S)", "Laser (L)", "Plane (P)", "Picker (C)"};
constexpr std::array<const char*, 3> kModeNames{"Add (T)", "Sub (R)", "Paint (G)"};
constexpr std::array<const char*, 3> kShapeNames{"Cube", "Sphere", "Cylinder"};
constexpr std::array<const char*, 3> kAxisNames{"X", "Y", "Z"};
constexpr std::array<const char*, 6> kUpNames{"+Y", "-Y", "+X", "-X", "+Z", "-Z"};

// What a file dialog was shown for. A grid's dialog is followed by the map folder's.
enum class DialogPurpose : std::uint8_t { OpenGrid, NewGrid, MapFolder, ImportGox };

// The camera's feel (master's numbers).
constexpr float kTurnPerFrame = 0.05F; // arrow keys, radians per frame
constexpr float kTurnPerPixel = 0.01F; // a middle drag
constexpr float kZoomPerNotch = 0.1F;  // the wheel
constexpr int kLaserReach = 256;       // cells a laser cut walks
constexpr R::Color8 kBackground{40, 44, 52, 255};

void LogError(const std::string& text) { Base::Log(Base::LogLevel::Error, "voxel_map_editor", text); }

// The colour of a block the window adds.
constexpr std::array<std::uint8_t, 4> kNewBlockColor{160, 160, 160, 255};

// voxel.add_block's arguments, or voxel.update_block's with the block's number.
Shell::ShellResult<std::string> BlockArguments(const std::optional<std::uint16_t> number, const Block& block) {
    return Shell::ObjectText([&](Json::Writer& writer) {
        if (number) {
            writer.Key("block");
            writer.Uint(*number);
        }
        writer.Key("name");
        writer.String(block.name);
        writer.Key("shape");
        writer.Uint(block.shape);
        writer.Key("color");
        writer.BeginArray();
        for (const std::uint8_t channel : block.color) writer.Uint(channel);
        writer.EndArray();
    });
}

// A text field over a std::string (as Dear ImGui's misc/cpp/imgui_stdlib does, which plugins/imgui does not build).
int ResizeString(ImGuiInputTextCallbackData* data) {
    if (data->EventFlag == ImGuiInputTextFlags_CallbackResize) {
        auto* text = static_cast<std::string*>(data->UserData);
        text->resize(static_cast<std::size_t>(data->BufTextLen));
        data->Buf = text->data();
    }
    return 0;
}

bool InputString(const char* label, std::string& text) {
    return ImGui::InputText(label, text.data(), text.capacity() + 1, ImGuiInputTextFlags_CallbackResize, &ResizeString,
                            &text);
}

ImU32 ColorOf(const std::array<std::uint8_t, 4>& rgba) { return IM_COL32(rgba[0], rgba[1], rgba[2], rgba[3]); }

Math::Vec3 Vec3Of(const Vec3i& v) {
    return {static_cast<float>(v[0]), static_cast<float>(v[1]), static_cast<float>(v[2])};
}

template <class Named>
std::string FreeName(const std::vector<Named>& items) {
    for (std::size_t n = items.size() + 1;; ++n) {
        const std::string name = "new_" + std::to_string(n);
        if (std::none_of(items.begin(), items.end(), [&](const Named& item) { return item.name == name; })) return name;
    }
}

} // namespace

namespace {

// Ctrl, or Cmd on macOS: the modifier of the shortcuts and of Ctrl+click.
bool Command(const ImGuiIO& io) noexcept { return io.KeyCtrl || io.KeySuper; }

} // namespace

// What the preview draws this frame (ShowChunks and PlacePreviewCamera read it).
struct PreviewView final {
    // The panel's size in physical pixels: the render target's (whose scale factor is 1).
    C::TargetSize size;
    T::Transform transform;
    C::PerspectiveProjection projection;
    ChunkView chunks;
};

// What the preview put in the World: the camera, its render target, one entity per baked chunk.
struct PreviewEntities final {
    // A baked chunk; drawn (an entity) only while chosen.
    struct Chunk final {
        std::shared_ptr<const GYO::Engine::Model::ModelData> model;
        Math::Aabb bounds{};
        std::optional<K::EntityId> entity;
    };
    std::optional<K::EntityId> camera;
    std::optional<C::CameraTarget> target;
    Math::Vec2i targetSize{};
    std::map<Vec3i, Chunk> chunks;
    std::shared_ptr<const GYO::Engine::Image::ImageData> palette;
    // The last frame's choice (Visibility.hpp), for the panel.
    std::size_t drawn = 0;
    bool capped = false;
};

class EditorWindow final {
public:
    // The document lives in the Resource beside the window (EditorState); the window calls its operations.
    EditorWindow(VoxelDocument& document, const EditorPaths& paths) : document_(document) {
        if (!paths.grid.empty()) Open(paths.grid, paths.mapDirectory, false);
    }

    struct Frame final {
        K::MessageWriter<W::ShowFileDialog>& dialogs;
        TW::DialogTags& tags;
        K::MessageWriter<W::WindowCloseRequested>& closes;
        const PreviewEntities& preview;
    };

    MapPreview* Preview() noexcept { return document_.Preview(); }
    [[nodiscard]] const std::optional<PreviewView>& View() const noexcept { return view_; }
    [[nodiscard]] bool Unsaved() const noexcept { return document_.Modified(); }
    // The map was replaced (opened anew): the preview's chunks go, taken once.
    [[nodiscard]] bool TakeReplaced() noexcept { return std::exchange(replaced_, false); }

    void Answer(const W::FileDialogResult& result) {
        const auto answer = dialogs_.Take(result);
        if (!answer) return;
        if (answer->outcome == W::FileDialogOutcome::Failed) {
            Report("the system dialog failed" + (answer->error.empty() ? std::string() : ": " + answer->error));
            return;
        }
        if (answer->outcome != W::FileDialogOutcome::Chosen) {
            pendingGrid_.reset();
            return;
        }
        switch (answer->purpose) {
        case DialogPurpose::OpenGrid:
        case DialogPurpose::NewGrid:
            pendingGrid_ = PendingGrid{answer->path, answer->purpose == DialogPurpose::NewGrid};
            askFolder_ = true;
            break;
        case DialogPurpose::MapFolder:
            if (pendingGrid_) Open(pendingGrid_->path, answer->path, pendingGrid_->fresh);
            pendingGrid_.reset();
            break;
        case DialogPurpose::ImportGox: ImportGoxFile(answer->path); break;
        }
    }

    void Draw(Frame& frame) {
        frame_ = &frame;
        if (askFolder_) {
            askFolder_ = false;
            W::ShowFileDialog folder;
            folder.kind = W::FileDialogKind::OpenFolder;
            folder.defaultLocation = pendingGrid_ ? pendingGrid_->path : std::string();
            Ask(DialogPurpose::MapFolder, std::move(folder));
        }
        const ImGuiViewport* viewport = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(viewport->WorkPos);
        ImGui::SetNextWindowSize(viewport->WorkSize);
        constexpr ImGuiWindowFlags kFlags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                                            ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_MenuBar |
                                            ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNavInputs;
        view_.reset();
        if (ImGui::Begin("Voxel Map Editor", nullptr, kFlags)) {
            DrawMenu();
            if (!document_.IsOpen()) {
                DrawStart();
            } else {
                if (document_.Generation() != draftsGeneration_) ReconcileDrafts();
                Shortcuts();
                ImGui::BeginChild("side", ImVec2(380, 0), ImGuiChildFlags_Borders | ImGuiChildFlags_ResizeX,
                                  ImGuiWindowFlags_NoNavInputs);
                // Four groups: what each part of the panel is for, the orientation next to the block.
                if (ImGui::CollapsingHeader("File", ImGuiTreeNodeFlags_DefaultOpen)) DrawFile();
                if (ImGui::CollapsingHeader("Tool and mode", ImGuiTreeNodeFlags_DefaultOpen)) DrawTools();
                if (ImGui::CollapsingHeader("Block and orientation", ImGuiTreeNodeFlags_DefaultOpen)) {
                    DrawOrientation();
                    DrawBlocks();
                }
                if (ImGui::CollapsingHeader("View and camera", ImGuiTreeNodeFlags_DefaultOpen)) DrawView();
                ImGui::EndChild();
                ImGui::SameLine();
                ImGui::BeginChild("view", ImVec2(0, 0), ImGuiChildFlags_None, ImGuiWindowFlags_NoNavInputs);
                DrawPreview();
                ImGui::EndChild();
                DrawChangedPrompt();
            }
        }
        ImGui::End();
        frame_ = nullptr;
    }

private:
    struct PendingGrid final {
        std::string path;
        bool fresh = false; // New: an empty grid whatever the file holds
    };

    // A drag: its changes go into one open stroke and are shown as they are made; releasing keeps them as one undo
    // step, Esc puts them back.
    struct Drag final {
        Tool tool{};
        GridDocument base;          // the map when the drag began (what picks look at)
        Vec3i start{};
        Vec3i normal{};             // shape: the start face's side
        std::optional<Vec3i> last;  // brush: the last stamp
        std::optional<Vec3i> shown; // shape: the corner last applied
        ImVec2 laserAt{-1e9F, -1e9F}; // laser: where the mouse was when it last cut
    };

    // ---- files

    void Ask(const DialogPurpose purpose, W::ShowFileDialog request) {
        frame_->dialogs.Send(dialogs_.Ask(frame_->tags, purpose, std::move(request)));
    }

    void AskGrid(const DialogPurpose purpose) {
        W::ShowFileDialog request;
        request.kind = purpose == DialogPurpose::NewGrid ? W::FileDialogKind::SaveFile : W::FileDialogKind::OpenFile;
        request.filters = {{"Voxel grid (gyo.voxel_grid)", {"json"}}};
        request.defaultLocation = document_.Files().grid.path;
        Ask(purpose, std::move(request));
    }

    // An operation the window calls: the handler's result. Arguments the window cannot write, or a call the shell
    // refuses, are the window's own mistake: reported as they are, and nullopt.
    std::optional<Result<Shell::Reply>> Call(const std::string_view name,
                                             const Shell::ShellResult<std::string>& arguments) {
        if (!arguments) {
            Report(std::string(name) + ": " + Base::Describe(arguments.error()));
            return std::nullopt;
        }
        auto called = operations_.CallText(document_, name, *arguments);
        if (!called) {
            Report(std::string(name) + ": " + Base::Describe(called.error()));
            return std::nullopt;
        }
        return std::move(called).value();
    }

    // An edit through an operation (the block list's buttons): its error reported, as Apply does.
    bool Edit(const std::string_view name, const Shell::ShellResult<std::string>& arguments) {
        auto called = Call(name, arguments);
        if (!called) return false;
        if (!*called) {
            Report(Base::Describe(called->error()));
            return false;
        }
        error_.clear();
        return true;
    }

    // Reads the files; the session, the preview and the drafts start again. fresh: an empty grid (New).
    bool Open(const std::string& gridPath, const std::string& mapDirectory, const bool fresh) {
        if (document_.IsOpen()) CancelDrag();
        auto opened = Call("voxel.open", Shell::ObjectText([&](Json::Writer& writer) {
            writer.Key("grid");
            writer.String(gridPath);
            writer.Key("map_dir");
            writer.String(mapDirectory);
            writer.Key("fresh");
            writer.Bool(fresh);
        }));
        if (!opened) return false;
        if (!*opened) {
            Report(Base::Describe(opened->error()));
            return false;
        }
        replaced_ = true;
        drag_.reset();
        lastStamp_.reset();
        status_ = (*opened)->text;
        error_.clear();
        LoadDrafts();
        FrameCamera();
        return true;
    }

    // A Goxel file's layers as the whole document, one step (Ctrl+Z puts the map back); the options are import-gox's
    // defaults.
    void ImportGoxFile(const std::string& path) {
        if (!document_.IsOpen()) return;
        CancelDrag();
        auto imported = Call("voxel.import_gox", Shell::ObjectText([&](Json::Writer& writer) {
            writer.Key("file");
            writer.String(path);
        }));
        if (!imported) return;
        if (!*imported) return Report(Base::Describe(imported->error()));
        status_ = (*imported)->text;
        error_.clear();
        LoadDrafts();
        FrameCamera();
    }

    void Report(const std::string& error) {
        error_ = error;
        status_.clear();
        LogError(error);
    }

    void Apply(const Result<void>& result) {
        if (!result) Report(Base::Describe(result.error()));
        else error_.clear();
    }

    // Brings the preview's map up to the document (saving writes its chunks).
    bool SyncPreview() {
        auto synced = document_.SyncPreview();
        if (!synced) {
            previewError_ = Base::Describe(synced.error());
            return false;
        }
        if (*synced) previewError_.clear();
        return true;
    }

    void Save(const SaveMode mode = SaveMode::Checked) {
        // A drag in progress is put back first: a save keeps what was released, not half a drag.
        CancelDrag();
        auto saved = Call("voxel.save", mode == SaveMode::Overwrite ? R"({"overwrite":true})" : "{}");
        if (!saved) return;
        if (!*saved) {
            if (saved->error().code == ErrorCode::FileChanged) {
                changedFile_ = saved->error().message;
                openChanged_ = true;
            }
            Report(Base::Describe(saved->error()));
            return;
        }
        error_.clear();
        status_ = (*saved)->text;
    }

    [[nodiscard]] const GridDocument& Document() const { return document_.Session()->Document(); }
    [[nodiscard]] EditSession& Session() { return *document_.Session(); }

    // ---- keys

    void Shortcuts() {
        const ImGuiIO& io = ImGui::GetIO();
        if (io.WantTextInput || ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId)) return;
        const bool command = Command(io);
        for (const Shortcut& shortcut : gui::Shortcuts()) {
            if (!ImGui::IsKeyPressed(shortcut.key, shortcut.repeats)) continue;
            const auto action = ActionFor(shortcut.key, command, io.KeyShift);
            // Each key acts once a frame, by the entry its modifiers choose.
            if (action && *action == shortcut.action) Act(*action);
        }
        // The arrows turn the camera while they are down.
        if (ImGui::IsKeyDown(ImGuiKey_LeftArrow)) Turn(camera_, -kTurnPerFrame, 0.0F);
        if (ImGui::IsKeyDown(ImGuiKey_RightArrow)) Turn(camera_, kTurnPerFrame, 0.0F);
        if (ImGui::IsKeyDown(ImGuiKey_UpArrow)) Turn(camera_, 0.0F, kTurnPerFrame);
        if (ImGui::IsKeyDown(ImGuiKey_DownArrow)) Turn(camera_, 0.0F, -kTurnPerFrame);
    }

    void Act(const Action action) {
        switch (action) {
        case Action::ToolBrush: SelectTool(Tool::Brush); break;
        case Action::ToolShape: SelectTool(Tool::Shape); break;
        case Action::ToolLaser: SelectTool(Tool::Laser); break;
        case Action::ToolPlane: SelectTool(Tool::Plane); break;
        case Action::ToolPicker: SelectTool(Tool::Picker); break;
        case Action::ModeAdd: mode_ = EditMode::Add; break;
        case Action::ModeSub: mode_ = EditMode::Sub; break;
        case Action::ModePaint: mode_ = EditMode::Paint; break;
        // Q and E turn about the up axis; with Shift they choose the up axis.
        case Action::TurnLeft: orientation_ = orientation_ / 4 * 4 + (orientation_ % 4 + 3) % 4; break;
        case Action::TurnRight: orientation_ = orientation_ / 4 * 4 + (orientation_ % 4 + 1) % 4; break;
        case Action::UpPrevious: orientation_ = (orientation_ + 20) % 24; break;
        case Action::UpNext: orientation_ = (orientation_ + 4) % 24; break;
        case Action::BrushSmaller: brushSize_ = std::max(brushSize_ - 1, 1); break;
        case Action::BrushLarger: brushSize_ = std::min(brushSize_ + 1, kMaxBrushSize); break;
        case Action::PlaneUp: plane_.at = std::min(plane_.at + 1, kCellLimit - 1); break;
        case Action::PlaneDown: plane_.at = std::max(plane_.at - 1, -kCellLimit); break;
        case Action::ViewFront: SetView(0.0F, 0.0F); break;
        case Action::ViewRight: SetView(-1.5707964F, 0.0F); break;
        case Action::ViewTop: SetView(0.0F, kMaxPitch); break;
        case Action::ViewFrame: FrameCamera(); break;
        // During a drag, undo and redo put the drag back and do nothing else.
        case Action::Undo:
            if (drag_) CancelDrag();
            else static_cast<void>(Call("voxel.undo", "{}"));
            break;
        case Action::Redo:
            if (drag_) CancelDrag();
            else static_cast<void>(Call("voxel.redo", "{}"));
            break;
        case Action::Save: Save(); break;
        case Action::Cancel: CancelDrag(); break;
        }
    }

    void SelectTool(const Tool tool) {
        if (tool == tool_) return;
        CancelDrag();
        tool_ = tool;
    }

    // ---- the camera

    void SetView(const float yaw, const float pitch) {
        camera_.yaw = yaw;
        camera_.pitch = pitch;
    }

    void FrameCamera() {
        const auto& document = Document();
        const float size = document.cellSize;
        Math::Vec3 low{0, 0, 0};
        Math::Vec3 high{16, 4, 16};
        const auto bounds = ChunkBounds(document);
        if (bounds) {
            low = Vec3Of(bounds->first);
            high = Vec3Of(bounds->second);
        }
        camera_.target = (low + high) * 0.5F * size + Vec3Of(document.origin) * size;
        camera_.yaw = 0.6F;
        camera_.pitch = 0.7F;
        camera_.distance = FrameDistance(bounds, size);
    }

    // The zoom range, kept until the document changes (walking every chunk each frame costs on a km^2 map).
    ZoomRange Zoom() {
        if (zoomGeneration_ != document_.Generation()) {
            zoomRange_ = ZoomLimits(ChunkBounds(Document()), Document().cellSize);
            zoomGeneration_ = document_.Generation();
        }
        return zoomRange_;
    }

    // ---- panels

    void DrawMenu() {
        if (!ImGui::BeginMenuBar()) return;
        if (ImGui::BeginMenu("File")) {
            // Opening another grid drops the edits: save first (the close prompt is for the window).
            const bool keep = Unsaved();
            if (ImGui::MenuItem("Open grid...", nullptr, false, !keep)) AskGrid(DialogPurpose::OpenGrid);
            if (ImGui::MenuItem("New grid...", nullptr, false, !keep)) AskGrid(DialogPurpose::NewGrid);
            if (ImGui::MenuItem("Import .gox...", nullptr, false, document_.IsOpen())) {
                W::ShowFileDialog request;
                request.filters = {{"Goxel", {"gox"}}};
                Ask(DialogPurpose::ImportGox, std::move(request));
            }
            if (ImGui::MenuItem("Save", "Ctrl+S", false, document_.IsOpen())) Save();
            if (keep) ImGui::TextDisabled("Save or undo the edits to open another grid.");
            ImGui::Separator();
            // As the window's close button: imgui_tool_window asks first when something is unsaved.
            if (ImGui::MenuItem("Quit")) frame_->closes.Send(W::WindowCloseRequested{});
            ImGui::EndMenu();
        }
        ImGui::EndMenuBar();
    }

    void DrawStart() {
        ImGui::TextUnformatted("No grid is open.");
        if (ImGui::Button("Open grid...")) AskGrid(DialogPurpose::OpenGrid);
        ImGui::SameLine();
        if (ImGui::Button("New grid...")) AskGrid(DialogPurpose::NewGrid);
        ImGui::TextDisabled("A grid's dialog is followed by the map folder's: each save writes both.");
        DrawWaiting();
        if (!error_.empty()) ImGui::TextColored(ImVec4(1, 0.4F, 0.4F, 1), "%s", error_.c_str());
    }

    void DrawWaiting() {
        if (TW::DrawDialogWaiting(dialogs_)) pendingGrid_.reset();
    }

    void DrawFile() {
        ImGui::TextWrapped("grid: %s", document_.Files().grid.path.c_str());
        ImGui::TextWrapped("map: %s", document_.Files().mapDirectory.c_str());
        if (ImGui::Button("Save (Ctrl+S)")) Save();
        ImGui::SameLine();
        ImGui::BeginDisabled(!Session().CanUndo());
        if (ImGui::Button("Undo")) static_cast<void>(Call("voxel.undo", "{}"));
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::BeginDisabled(!Session().CanRedo());
        if (ImGui::Button("Redo")) static_cast<void>(Call("voxel.redo", "{}"));
        ImGui::EndDisabled();
        if (Session().Modified()) ImGui::TextColored(ImVec4(1, 0.8F, 0.3F, 1), "* unsaved");
        DrawWaiting();
        if (!status_.empty()) ImGui::TextWrapped("%s", status_.c_str());
        if (!error_.empty()) ImGui::TextColored(ImVec4(1, 0.4F, 0.4F, 1), "%s", error_.c_str());
    }

    void DrawTools() {
        ImGui::SeparatorText("Mode");
        for (std::size_t m = 0; m < kModeNames.size(); ++m) {
            if (m != 0) ImGui::SameLine();
            if (ImGui::RadioButton(kModeNames[m], mode_ == static_cast<EditMode>(m))) mode_ = static_cast<EditMode>(m);
        }
        ImGui::SeparatorText("Tool");
        for (std::size_t t = 0; t < kToolNames.size(); ++t) {
            if (t % 3 != 0) ImGui::SameLine();
            if (ImGui::RadioButton(kToolNames[t], tool_ == static_cast<Tool>(t))) SelectTool(static_cast<Tool>(t));
        }
        if (tool_ == Tool::Brush || tool_ == Tool::Shape || tool_ == Tool::Laser) {
            int shape = static_cast<int>(brushShape_);
            if (tool_ != Tool::Laser &&
                ImGui::Combo("shape", &shape, kShapeNames.data(), static_cast<int>(kShapeNames.size()))) {
                brushShape_ = static_cast<BrushShape>(shape);
            }
            if (tool_ != Tool::Shape) ImGui::SliderInt("size ([ ])", &brushSize_, 1, kMaxBrushSize);
            if (tool_ == Tool::Shape) ImGui::Checkbox("stay on the start's plane", &shapePlanar_);
        }
        ImGui::SeparatorText("Snap");
        ImGui::Checkbox("volume", &snapVolume_);
        ImGui::SameLine();
        ImGui::Checkbox("plane", &snapPlane_);
        int axis = plane_.axis;
        if (ImGui::Combo("plane axis", &axis, kAxisNames.data(), 3)) plane_.axis = axis;
        ImGui::InputInt("plane at (PgUp/PgDn)", &plane_.at);
        plane_.at = std::clamp(plane_.at, -kCellLimit, kCellLimit - 1);
    }

    void DrawOrientation() {
        ImGui::SeparatorText("Orientation");
        ImGui::SliderInt("orientation (Q/E, Shift)", &orientation_, 0, 23);
        ImGui::Text("up %s, %d quarter turn(s)", kUpNames[static_cast<std::size_t>(orientation_ / 4)], orientation_ % 4);
    }

    void DrawView() {
        ImGui::TextDisabled("middle drag: rotate  right or Shift+middle drag: pan  wheel: zoom");
        ImGui::TextDisabled("arrows: rotate  1/3/7: front/right/top  0: frame the map");
        // Chunks farther than this from the orbit target (in x and z) are not drawn (Visibility.hpp).
        ImGui::SliderFloat("draw distance (cells)", &drawDistanceCells_, kMinDrawDistanceCells, kMaxDrawDistanceCells,
                           "%.0f", ImGuiSliderFlags_AlwaysClamp);
        // Zoom: a slider over the range, logarithmic, and a lock for the wheel.
        const ZoomRange zoom = Zoom();
        const float size = Document().cellSize;
        float distanceCells = camera_.distance / size;
        if (ImGui::SliderFloat("zoom (cells)", &distanceCells, zoom.minimum / size, zoom.maximum / size, "%.0f",
                               ImGuiSliderFlags_Logarithmic | ImGuiSliderFlags_AlwaysClamp)) {
            camera_.distance = ClampZoom(distanceCells * size, zoom);
        }
        ImGui::Checkbox("lock zoom (wheel off)", &zoomLocked_);
        ImGui::Text("drawn %zu / %zu chunks", frame_->preview.drawn, frame_->preview.chunks.size());
        if (frame_->preview.capped) {
            ImGui::TextColored(ImVec4(1, 0.8F, 0.3F, 1), "at most %zu chunks: the farthest are not drawn", kMaxDrawnChunks);
        }
    }

    // After a change: the block index back in range (an undone "Add block" leaves one past the end), and the draft
    // reloaded only when what it was loaded from changed, so an unapplied draft survives painting.
    void ReconcileDrafts() {
        const auto& blocks = Document().blocks;
        const bool gone = block_ == 0 || block_ > blocks.size() || !(blocks[block_ - 1u] == blockSource_);
        if (gone) LoadDrafts();
        draftsGeneration_ = document_.Generation();
    }

    // The fields of the selected block, applied as one edit.
    void LoadDrafts() {
        const auto& blocks = Document().blocks;
        if (block_ == 0 || block_ > blocks.size()) block_ = blocks.empty() ? 0 : 1;
        if (block_ != 0) {
            blockDraft_ = blockSource_ = blocks[block_ - 1u];
            for (std::size_t c = 0; c < 4; ++c) blockColor_[c] = static_cast<float>(blockDraft_.color[c]) / 255.0F;
        }
        draftsGeneration_ = document_.Generation();
    }

    void DrawBlocks() {
        const auto& document = Document();
        ImGui::SeparatorText("Blocks");
        ImGui::BeginChild("blocks", ImVec2(0, 150), ImGuiChildFlags_Borders);
        for (std::size_t i = 0; i < document.blocks.size(); ++i) {
            const auto& block = document.blocks[i];
            const ImVec2 at = ImGui::GetCursorScreenPos();
            ImGui::GetWindowDrawList()->AddRectFilled(at, ImVec2(at.x + 14, at.y + 14), ColorOf(block.color));
            ImGui::Dummy(ImVec2(16, 14));
            ImGui::SameLine();
            const std::string label = std::to_string(i + 1) + " " + block.name + " (" +
                                      (block.shape < document.shapes.size() ? document.shapes[block.shape].name : "?") +
                                      ")##block" + std::to_string(i);
            if (ImGui::Selectable(label.c_str(), block_ == i + 1)) {
                block_ = static_cast<std::uint16_t>(i + 1);
                LoadDrafts();
            }
        }
        ImGui::EndChild();
        if (ImGui::Button("Add block") &&
            Edit("voxel.add_block", BlockArguments(std::nullopt, Block{FreeName(document.blocks), 0, kNewBlockColor}))) {
            block_ = static_cast<std::uint16_t>(Document().blocks.size());
            LoadDrafts();
        }
        if (block_ == 0) return;
        ImGui::SameLine();
        if (ImGui::Button("Remove block")) {
            static_cast<void>(Edit("voxel.remove_block", Shell::ObjectText([&](Json::Writer& writer) {
                writer.Key("block");
                writer.Uint(block_);
            })));
        }
        InputString("name##block", blockDraft_.name);
        ImGui::ColorEdit4("color", blockColor_.data(), ImGuiColorEditFlags_Uint8);
        const char* shapeName =
            blockDraft_.shape < document.shapes.size() ? document.shapes[blockDraft_.shape].name.c_str() : "?";
        if (ImGui::BeginCombo("shape##block", shapeName)) {
            for (std::size_t s = 0; s < document.shapes.size(); ++s) {
                if (ImGui::Selectable(document.shapes[s].name.c_str(), blockDraft_.shape == s)) {
                    blockDraft_.shape = static_cast<std::uint32_t>(s);
                }
            }
            ImGui::EndCombo();
        }
        if (ImGui::Button("Apply block")) {
            for (std::size_t c = 0; c < 4; ++c) {
                blockDraft_.color[c] =
                    static_cast<std::uint8_t>(std::lround(std::clamp(blockColor_[c], 0.0F, 1.0F) * 255.0F));
            }
            static_cast<void>(Edit("voxel.update_block", BlockArguments(block_, blockDraft_)));
        }
    }

    // ---- the preview

    // The camera at this frame's panel size, for picking and drawing over the picture.
    struct Projected final {
        C::ComputedCamera computed;
        T::GlobalTransform global;
        ImVec2 imageMin;
        ImVec2 scale; // physical pixels per logical pixel
    };

    void DrawPreview() {
        if (!previewError_.empty()) ImGui::TextColored(ImVec4(1, 0.4F, 0.4F, 1), "%s", previewError_.c_str());
        (void)SyncPreview();
        const ImVec2 area = ImGui::GetContentRegionAvail();
        const ImVec2 scale = ImGui::GetIO().DisplayFramebufferScale;
        const auto width = static_cast<std::int32_t>(std::max(area.x * scale.x, 16.0F));
        const auto height = static_cast<std::int32_t>(std::max(area.y * scale.y, 16.0F));
        // The map may have grown or shrunk since the last frame; not during a drag, so the pick ray stays put.
        if (!drag_) camera_.distance = ClampZoom(camera_.distance, Zoom());
        // Zoomed out, farther than the panel's distance is drawn.
        const float panel = drawDistanceCells_ * Document().cellSize;
        PreviewView view;
        view.size = C::TargetSize{{width, height}, 1.0F};
        view.transform = TransformOf(camera_);
        view.projection = ProjectionOf(camera_);
        Projected projected;
        projected.computed = C::Compute(C::Camera{}, C::Projection{view.projection}, &view.size);
        projected.global = T::GlobalTransform{T::ToMatrix(view.transform)};
        view.chunks = MakeChunkView(C::ViewOf(projected.computed, projected.global).clipFromWorld, camera_.target,
                                    DrawDistanceFor(panel, camera_.distance));
        view_ = view;

        const ImVec2 size(static_cast<float>(width) / std::max(scale.x, 1e-3F),
                          static_cast<float>(height) / std::max(scale.y, 1e-3F));
        if (frame_->preview.target) {
            ImGui::Image(ImTextureRef(static_cast<ImTextureID>(GYO::Plugins::Imgui::ImguiTargetTexture(*frame_->preview.target))),
                         size);
        } else {
            ImGui::Dummy(size);
        }
        projected.imageMin = ImGui::GetItemRectMin();
        projected.scale = ImVec2(std::max(scale.x, 1e-3F), std::max(scale.y, 1e-3F));
        const bool hovered = ImGui::IsItemHovered();
        const ImGuiIO& io = ImGui::GetIO();
        hover_.reset();
        if (hovered || drag_) {
            ray_ = RayAt(projected, io.MousePos);
            // During a drag the pick looks at the map as it was when the drag began, so a drag does not climb onto
            // the cells it made (Goxel's snapping to the original).
            if (ray_) hover_ = Pick(drag_ ? drag_->base : Document(), *ray_, plane_, PickOptions{snapVolume_, snapPlane_});
            if (hovered) Navigate(io, size.y);
            Edit(io);
        }
        if (drag_ && !ImGui::IsMouseDown(ImGuiMouseButton_Left)) EndDrag();
        DrawOverlay(projected);
        DrawHint(projected.imageMin);
    }

    static std::optional<Math::Ray> RayAt(const Projected& projected, const ImVec2 mouse) {
        const Math::Vec2 pixel{(mouse.x - projected.imageMin.x) * projected.scale.x,
                               (mouse.y - projected.imageMin.y) * projected.scale.y};
        auto ray = C::ViewportToWorld(projected.computed, projected.global, pixel);
        if (!ray) return std::nullopt;
        // Pick and the laser count cells along a unit direction.
        return Math::Ray{ray->origin, Math::Normalize(ray->direction)};
    }

    static std::optional<ImVec2> OnScreen(const Projected& projected, const Math::Vec3 world) {
        const auto pixel = C::WorldToViewport(projected.computed, projected.global, world);
        if (!pixel) return std::nullopt;
        return ImVec2(projected.imageMin.x + pixel->x / projected.scale.x,
                      projected.imageMin.y + pixel->y / projected.scale.y);
    }

    // Goxel's mouse: the middle button rotates, the right one (or Shift with the middle one) pans, the wheel zooms.
    void Navigate(const ImGuiIO& io, const float height) {
        const bool middle = ImGui::IsMouseDragging(ImGuiMouseButton_Middle);
        if (middle && !io.KeyShift) Turn(camera_, io.MouseDelta.x * kTurnPerPixel, io.MouseDelta.y * kTurnPerPixel);
        if (ImGui::IsMouseDragging(ImGuiMouseButton_Right) || (middle && io.KeyShift)) {
            Pan(camera_, {io.MouseDelta.x, io.MouseDelta.y}, height);
        }
        // Between two cells and framing the whole map; locked, the wheel leaves it.
        if (io.MouseWheel != 0.0F && !zoomLocked_) {
            camera_.distance = ClampZoom(camera_.distance * (1.0F - io.MouseWheel * kZoomPerNotch), Zoom());
        }
    }

    [[nodiscard]] Cell Brush() const {
        return {block_, block_ == 0 ? std::uint8_t{0} : static_cast<std::uint8_t>(orientation_)};
    }

    // The cell an edit at the hover acts on: Add goes beside the face it points at (or onto the plane), Sub and Paint
    // act on the cell itself.
    [[nodiscard]] std::optional<Vec3i> Target() const {
        if (!hover_) return std::nullopt;
        if (mode_ == EditMode::Add) {
            if (!hover_->onPlane && hover_->normal == Vec3i{0, 0, 0}) return std::nullopt; // inside a cell
            return PlacementCell(*hover_);
        }
        return hover_->cell;
    }

    void Edit(const ImGuiIO& io) {
        const bool pressed = ImGui::IsMouseClicked(ImGuiMouseButton_Left) && ImGui::IsItemHovered();
        // Ctrl+click takes the block and orientation, as the picker does, in the tools that place a block (Goxel's
        // TOOL_ALLOW_PICK_COLOR: not the laser).
        const bool picks = tool_ == Tool::Picker || (tool_ != Tool::Laser && Command(io));
        if (pressed && picks) {
            if (hover_ && !hover_->onPlane) {
                const Cell picked = Document().At(hover_->cell);
                block_ = picked.block;
                orientation_ = picked.orientation;
                LoadDrafts();
            }
            return;
        }
        if (pressed) BeginDrag(io);
        if (drag_ && ImGui::IsMouseDown(ImGuiMouseButton_Left)) UpdateDrag(io);
    }

    void BeginDrag(const ImGuiIO& io) {
        const auto target = Target();
        if (tool_ == Tool::Plane) {
            if (hover_) {
                if (const auto plane = PlaneThrough(*hover_)) plane_ = *plane;
            }
            return;
        }
        if (tool_ != Tool::Laser && !target) return;
        Drag drag;
        drag.tool = tool_;
        drag.base = Document();
        if (target) {
            drag.start = *target;
            drag.normal = hover_ ? hover_->normal : Vec3i{};
        }
        Session().BeginStroke();
        // Shift+click with the brush: a line from the last stamp of the previous stroke.
        if (tool_ == Tool::Brush && io.KeyShift && lastStamp_ && target) {
            Apply(ApplyCells(Session(), StrokeCells(*lastStamp_, *target, brushSize_, brushShape_), mode_, Brush()));
        }
        drag_ = std::move(drag);
    }

    // The layer a planar shape stays on: across the start face's side, or the edit plane's axis.
    [[nodiscard]] EditPlane StartPlane(const Drag& drag) const {
        for (int axis = 0; axis < 3; ++axis) {
            if (drag.normal[static_cast<std::size_t>(axis)] != 0) return EditPlane{axis, drag.start[static_cast<std::size_t>(axis)]};
        }
        return EditPlane{plane_.axis, drag.start[static_cast<std::size_t>(plane_.axis)]};
    }

    void UpdateDrag(const ImGuiIO& io) {
        Drag& drag = *drag_;
        const auto target = Target();
        switch (drag.tool) {
        case Tool::Brush: {
            if (!target || (drag.last && *drag.last == *target)) return;
            const Vec3i from = drag.last ? *drag.last : *target;
            Apply(ApplyCells(Session(), StrokeCells(from, *target, brushSize_, brushShape_), mode_, Brush()));
            drag.last = target;
            break;
        }
        case Tool::Shape: {
            std::optional<Vec3i> corner = target;
            if (shapePlanar_ && ray_) {
                // Staying on the start's plane: the corner is where the ray meets that layer.
                const auto planar = Pick(drag.base, *ray_, StartPlane(drag), PickOptions{false, true});
                corner = planar ? std::optional<Vec3i>(planar->cell) : std::nullopt;
            }
            if (!corner || (drag.shown && *drag.shown == *corner)) return;
            // The shape follows the mouse: put back the last one, make the new one.
            Session().CancelStroke();
            Session().BeginStroke();
            Apply(ApplyCells(Session(), ShapeCells(drag.start, *corner, brushShape_), mode_, Brush()));
            drag.shown = corner;
            break;
        }
        case Tool::Laser:
            // Always taking away (Laser in Add or Paint acts as Sub), once per position of the mouse.
            if (!ray_ || (io.MousePos.x == drag.laserAt.x && io.MousePos.y == drag.laserAt.y)) return;
            drag.laserAt = io.MousePos;
            Apply(ApplyCells(Session(), LaserCells(Document(), *ray_, brushSize_, kLaserReach), EditMode::Sub, {}));
            break;
        default: break;
        }
    }

    void EndDrag() {
        if (!drag_) return;
        if (drag_->tool == Tool::Brush && drag_->last) lastStamp_ = drag_->last;
        drag_.reset();
        if (Session().InStroke()) Session().EndStroke();
    }

    void CancelDrag() {
        if (!drag_) return;
        drag_.reset();
        Session().CancelStroke();
    }

    // One line of what the left button does now (Goxel's hints, in our words).
    void DrawHint(const ImVec2 at) const {
        std::string hint;
        switch (tool_) {
        case Tool::Brush: hint = "drag to draw; Shift+click: a line from the last point"; break;
        case Tool::Shape: hint = "drag from corner to corner"; break;
        case Tool::Laser: hint = "drag to cut along the view"; break;
        case Tool::Plane: hint = "click a face to put the edit plane on it"; break;
        case Tool::Picker: hint = "click a block to take it"; break;
        }
        if (tool_ != Tool::Picker && tool_ != Tool::Plane) hint += "; Ctrl+click: take a block";
        if (drag_) hint += "; Esc: cancel";
        ImGui::GetWindowDrawList()->AddText(ImVec2(at.x + 8, at.y + 6), IM_COL32(230, 230, 230, 220), hint.c_str());
    }

    void Line(const Projected& projected, const Math::Vec3 a, const Math::Vec3 b, const ImU32 color,
              const float thickness) const {
        const auto from = OnScreen(projected, a);
        const auto to = OnScreen(projected, b);
        if (from && to) ImGui::GetWindowDrawList()->AddLine(*from, *to, color, thickness);
    }

    // A box of cells from low to high (both included): its 12 edges.
    void Outline(const Projected& projected, const Vec3i& low, const Vec3i& high, const ImU32 color) const {
        const auto& document = Document();
        const Math::Vec3 a = CellCorner(document, low);
        const Math::Vec3 b = CellCorner(document, {high[0] + 1, high[1] + 1, high[2] + 1});
        const std::array<Math::Vec3, 8> c{Math::Vec3{a.x, a.y, a.z}, {b.x, a.y, a.z}, {b.x, a.y, b.z}, {a.x, a.y, b.z},
                                          {a.x, b.y, a.z},           {b.x, b.y, a.z}, {b.x, b.y, b.z}, {a.x, b.y, b.z}};
        constexpr std::array<std::array<std::size_t, 2>, 12> kEdges{
            {{0, 1}, {1, 2}, {2, 3}, {3, 0}, {4, 5}, {5, 6}, {6, 7}, {7, 4}, {0, 4}, {1, 5}, {2, 6}, {3, 7}}};
        for (const auto& edge : kEdges) Line(projected, c[edge[0]], c[edge[1]], color, 2.0F);
    }

    static std::optional<std::pair<Vec3i, Vec3i>> BoundsOfCells(const std::vector<Vec3i>& cells) {
        if (cells.empty()) return std::nullopt;
        Vec3i low = cells.front();
        Vec3i high = cells.front();
        for (const auto& cell : cells) {
            for (std::size_t axis = 0; axis < 3; ++axis) {
                low[axis] = std::min(low[axis], cell[axis]);
                high[axis] = std::max(high[axis], cell[axis]);
            }
        }
        return std::make_pair(low, high);
    }

    void DrawOverlay(const Projected& projected) {
        ImDrawList* list = ImGui::GetWindowDrawList();
        const ImVec2 imageMax(projected.imageMin.x + static_cast<float>(view_->size.physicalSize.x) / projected.scale.x,
                              projected.imageMin.y + static_cast<float>(view_->size.physicalSize.y) / projected.scale.y);
        list->PushClipRect(projected.imageMin, imageMax);
        DrawPlaneGrid(projected);
        // What the left button would touch.
        const ImU32 colour = mode_ == EditMode::Add   ? IM_COL32(120, 230, 120, 255)
                             : mode_ == EditMode::Sub ? IM_COL32(240, 90, 90, 255)
                                                      : IM_COL32(240, 200, 90, 255);
        const auto target = Target();
        if (tool_ == Tool::Brush && target && !drag_) {
            if (const auto box = BoundsOfCells(BrushCells(*target, brushSize_, brushShape_))) {
                Outline(projected, box->first, box->second, colour);
            }
        } else if ((tool_ == Tool::Shape || tool_ == Tool::Picker || tool_ == Tool::Plane) && hover_ && !drag_) {
            Outline(projected, hover_->cell, hover_->cell, IM_COL32(230, 230, 230, 200));
        } else if (tool_ == Tool::Shape && drag_ && drag_->shown) {
            // The box last applied (UpdateDrag), whichever way its corner was found.
            Vec3i low{};
            Vec3i high{};
            for (std::size_t axis = 0; axis < 3; ++axis) {
                low[axis] = std::min(drag_->start[axis], (*drag_->shown)[axis]);
                high[axis] = std::max(drag_->start[axis], (*drag_->shown)[axis]);
            }
            Outline(projected, low, high, colour);
        }
        // The block's orientation where it would go: its up and its front (+Z) as arrows. Paint keeps a cell's
        // orientation, so in Paint the arrows show the cell's own.
        const bool places = tool_ == Tool::Brush || tool_ == Tool::Shape;
        if (places && mode_ != EditMode::Sub && target) {
            DrawOrientationArrows(projected, *target,
                                  mode_ == EditMode::Paint ? Document().At(*target).orientation : orientation_);
        }
        DrawAxes(projected, imageMax);
        list->PopClipRect();
    }

    // The edit plane's grid, around where the mouse is on it (or the camera's target), on the side of the layer the
    // camera looks at.
    void DrawPlaneGrid(const Projected& projected) const {
        const auto& document = Document();
        const auto u = static_cast<std::size_t>((plane_.axis + 1) % 3);
        const auto v = static_cast<std::size_t>((plane_.axis + 2) % 3);
        const auto w = static_cast<std::size_t>(plane_.axis);
        Vec3i centre{};
        if (hover_ && hover_->onPlane) {
            centre = hover_->cell;
        } else {
            const std::array<float, 3> target{camera_.target.x, camera_.target.y, camera_.target.z};
            for (std::size_t axis = 0; axis < 3; ++axis) {
                centre[axis] = static_cast<std::int32_t>(std::floor(target[axis] / document.cellSize)) - document.origin[axis];
            }
        }
        centre[w] = plane_.at;
        const Math::Vec3 eyeAt = view_->transform.translation;
        const std::array<float, 3> eye{eyeAt.x, eyeAt.y, eyeAt.z};
        const float layer = (static_cast<float>(plane_.at + document.origin[w]) + 0.5F) * document.cellSize;
        const std::int32_t side = eye[w] > layer ? plane_.at + 1 : plane_.at;
        const auto corner = [&](const std::int32_t a, const std::int32_t b) {
            Vec3i cell{};
            cell[u] = a;
            cell[v] = b;
            cell[w] = side;
            return CellCorner(document, cell);
        };
        constexpr int kReach = 16;
        const ImU32 grid = IM_COL32(120, 160, 200, 90);
        for (int i = -kReach; i <= kReach + 1; ++i) {
            Line(projected, corner(centre[u] + i, centre[v] - kReach), corner(centre[u] + i, centre[v] + kReach + 1), grid, 1.0F);
            Line(projected, corner(centre[u] - kReach, centre[v] + i), corner(centre[u] + kReach + 1, centre[v] + i), grid, 1.0F);
        }
    }

    void DrawOrientationArrows(const Projected& projected, const Vec3i& cell, const int orientation) const {
        const auto& document = Document();
        const auto& m = OrientationMatrix(static_cast<std::size_t>(orientation));
        const auto turned = [&m](const Vec3i local) {
            std::array<float, 3> r{};
            for (std::size_t row = 0; row < 3; ++row) {
                for (std::size_t col = 0; col < 3; ++col) r[row] += static_cast<float>(m[row][col] * local[col]);
            }
            return Math::Vec3{r[0], r[1], r[2]};
        };
        const Math::Vec3 centre = CellCorner(document, cell) + Math::Vec3{0.5F, 0.5F, 0.5F} * document.cellSize;
        const float length = 0.9F * document.cellSize;
        const auto arrow = [&](const Math::Vec3 direction, const ImU32 color) {
            const Math::Vec3 tip = centre + direction * length;
            Line(projected, centre, tip, color, 3.0F);
            if (const auto at = OnScreen(projected, tip)) ImGui::GetWindowDrawList()->AddCircleFilled(*at, 4.0F, color);
        };
        arrow(turned({0, 1, 0}), IM_COL32(250, 220, 60, 255)); // up: yellow
        arrow(turned({0, 0, 1}), IM_COL32(60, 210, 250, 255)); // front (+Z): cyan
    }

    // The camera's orientation, as Goxel's corner axes: world X, Y and Z turned into the view.
    void DrawAxes(const Projected& projected, const ImVec2 imageMax) const {
        const Math::Quaternion toView = Math::Conjugate(view_->transform.rotation);
        const ImVec2 origin(projected.imageMin.x + 50.0F, imageMax.y - 50.0F);
        constexpr float kSize = 36.0F;
        struct Axis final {
            Math::Vec3 world;
            ImU32 color;
            const char* name;
        };
        const std::array<Axis, 3> axes{{{{1, 0, 0}, IM_COL32(235, 70, 70, 255), "X"},
                                        {{0, 1, 0}, IM_COL32(80, 220, 80, 255), "Y"},
                                        {{0, 0, 1}, IM_COL32(80, 140, 250, 255), "Z"}}};
        ImDrawList* list = ImGui::GetWindowDrawList();
        for (const auto& axis : axes) {
            const Math::Vec3 v = Math::Rotate(toView, axis.world);
            const ImVec2 tip(origin.x + v.x * kSize, origin.y - v.y * kSize);
            list->AddLine(origin, tip, axis.color, 2.5F);
            list->AddText(ImVec2(tip.x + 2.0F, tip.y - 7.0F), axis.color, axis.name);
        }
    }

    // A file changed on disk since it was opened or saved (the save wrote nothing).
    void DrawChangedPrompt() {
        constexpr const char* kPrompt = "File changed";
        if (openChanged_) {
            if (!ImGui::IsPopupOpen(kPrompt)) ImGui::OpenPopup(kPrompt);
            openChanged_ = false;
        }
        if (!ImGui::BeginPopupModal(kPrompt, nullptr, ImGuiWindowFlags_AlwaysAutoResize)) return;
        ImGui::TextUnformatted(changedFile_.c_str());
        if (ImGui::Button("Reload from disk")) {
            // The edits are dropped; what is on disk is opened again.
            const std::string grid = document_.Files().grid.path;
            const std::string map = document_.Files().mapDirectory;
            (void)Open(grid, map, false);
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Overwrite")) {
            Save(SaveMode::Overwrite);
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }

    Frame* frame_ = nullptr;
    TW::DialogBook<DialogPurpose> dialogs_;
    std::optional<PendingGrid> pendingGrid_;
    bool askFolder_ = false;

    VoxelDocument& document_;
    OperationTable operations_ = MakeOperationTable();
    bool replaced_ = false;
    // The document's generation the drafts and the zoom range were made at (kept until it moves).
    std::uint64_t draftsGeneration_ = 0;
    std::optional<std::uint64_t> zoomGeneration_;
    ZoomRange zoomRange_{};
    std::optional<PreviewView> view_;

    std::string status_;
    std::string error_;
    std::string previewError_;
    bool openChanged_ = false;
    std::string changedFile_;

    OrbitView camera_;
    bool zoomLocked_ = false;
    float drawDistanceCells_ = kDefaultDrawDistanceCells;

    Tool tool_ = Tool::Brush;
    EditMode mode_ = EditMode::Add;
    BrushShape brushShape_ = BrushShape::Cube;
    int brushSize_ = 1;
    bool shapePlanar_ = false;
    bool snapVolume_ = true;
    bool snapPlane_ = true;
    EditPlane plane_{};
    std::uint16_t block_ = 1;
    int orientation_ = 0;
    Block blockDraft_;
    Block blockSource_;
    std::array<float, 4> blockColor_{};

    std::optional<Math::Ray> ray_;
    std::optional<PickHit> hover_;
    std::optional<Drag> drag_;
    std::optional<Vec3i> lastStamp_;
};

EditorState::EditorState() = default;
EditorState::EditorState(EditorState&&) noexcept = default;
EditorState& EditorState::operator=(EditorState&&) noexcept = default;
EditorState::~EditorState() = default;

EditSession* SessionOf(EditorState& state) noexcept { return state.document ? state.document->Session() : nullptr; }

namespace {

K::SystemResult EditorUi(K::ResMut<EditorState> state, K::MessageReader<W::FileDialogResult> answers,
                         K::MessageWriter<W::ShowFileDialog> dialogs, K::ResMut<TW::DialogTags> tags,
                         K::MessageWriter<W::WindowCloseRequested> closes, K::ResMut<TW::CloseGuard> guard) {
    EditorState& s = state.Get();
    EditorWindow& window = *s.window;
    for (const W::FileDialogResult* answer : answers.Read()) window.Answer(*answer);
    EditorWindow::Frame frame{dialogs, tags.Get(), closes, *s.entities};
    window.Draw(frame);
    guard.Get().SetUnsaved(window.Unsaved());
    return {};
}

// The preview camera (spawned from the allotter, N1) on a render target the size of the panel: made anew when the
// panel's size changes (RenderTargets has no resize), inactive while nothing is open.
K::SystemResult PlacePreviewCamera(
    K::ResMut<EditorState> state, K::ResMut<R::RenderTargets> targets,
    K::Spawn<K::Bundle<C::Camera, C::Camera3d, C::CameraTarget, C::Projection, C::ComputedCamera, C::CameraView,
                       T::Transform, T::GlobalTransform, R::ClearColorConfig>>
        spawn,
    K::Query<K::Write<C::Camera>, K::Write<C::CameraTarget>, K::Write<C::Projection>, K::Write<T::Transform>> cameras) {
    EditorState& s = state.Get();
    PreviewEntities& preview = *s.entities;
    const std::optional<PreviewView>& view = s.window->View();
    if (view && (!preview.target || preview.targetSize != view->size.physicalSize)) {
        if (preview.target) targets.Get().Release(*preview.target);
        const Math::Vec2i size = view->size.physicalSize;
        preview.target = targets.Get().Create(
            R::SourceTargetDesc{R::TargetSize{static_cast<std::uint32_t>(size.x), static_cast<std::uint32_t>(size.y)}});
        preview.targetSize = size;
    }
    if (!preview.target) return {};
    C::Camera camera;
    camera.active = view.has_value();
    const T::Transform at = view ? view->transform : T::Transform{};
    const C::Projection projection{view ? view->projection : C::PerspectiveProjection{}};
    if (!preview.camera) {
        auto id = spawn.New(camera, C::Camera3d{}, *preview.target, projection, C::ComputedCamera{}, C::CameraView{}, at,
                            T::GlobalTransform{T::ToMatrix(at)}, R::ClearColorConfig{R::ClearColorConfig::Mode::Custom, kBackground});
        if (!id) return Base::Err(std::move(id).error());
        preview.camera = *id;
        return {};
    }
    if (!cameras.Contains(*preview.camera)) return {}; // spawned this frame, there after the sync point
    cameras.GetMut<C::Camera>(*preview.camera)->active = camera.active;
    if (cameras.Get<C::CameraTarget>(*preview.camera)->id != preview.target->id) {
        *cameras.GetMut<C::CameraTarget>(*preview.camera) = *preview.target;
    }
    if (!view) return {};
    *cameras.GetMut<C::Projection>(*preview.camera) = projection;
    *cameras.GetMut<T::Transform>(*preview.camera) = at;
    return {};
}

// The baked chunks, each a model with its box; the ones chosen to be drawn (Visibility.hpp: within the draw distance
// from the orbit's centre, in the frustum, the nearest kMaxDrawnChunks) are entities with a Mesh3d of the model and the
// palette image, and the others have none. Only the chunks an edit changed get a new model.
K::SystemResult ShowChunks(K::ResMut<EditorState> state, K::Spawn<K::Bundle<T::Transform, R::Mesh3d, R::Aabb>> spawn,
                           K::Query<K::Write<R::Mesh3d>, K::Write<R::Aabb>> drawn, K::Despawn despawn) {
    EditorState& s = state.Get();
    PreviewEntities& preview = *s.entities;
    EditorWindow& window = *s.window;
    const auto hide = [&](PreviewEntities::Chunk& chunk) {
        if (chunk.entity) despawn.Entity(*chunk.entity);
        chunk.entity.reset();
    };
    if (window.TakeReplaced()) {
        for (auto& [at, chunk] : preview.chunks) hide(chunk);
        preview.chunks.clear();
    }
    MapPreview* map = window.Preview();
    if (map == nullptr) return {};
    MapPreview::Changes changes = map->TakeChanges();
    if (changes.palette) {
        preview.palette = ImageOf(std::move(*changes.palette));
        for (const auto& [at, chunk] : preview.chunks) {
            if (chunk.entity && drawn.Contains(*chunk.entity)) drawn.GetMut<R::Mesh3d>(*chunk.entity)->image = preview.palette;
        }
    }
    for (auto& [at, geometry] : changes.chunks) {
        const auto found = preview.chunks.find(at);
        if (!geometry) {
            if (found != preview.chunks.end()) {
                hide(found->second);
                preview.chunks.erase(found);
            }
            continue;
        }
        PreviewEntities::Chunk& chunk = preview.chunks[at];
        chunk.model = ModelOf(std::move(*geometry));
        chunk.bounds = BoundsOf(*chunk.model);
        if (chunk.entity && drawn.Contains(*chunk.entity)) {
            drawn.GetMut<R::Mesh3d>(*chunk.entity)->model = chunk.model;
            drawn.GetMut<R::Aabb>(*chunk.entity)->local = chunk.bounds;
        } else {
            // Spawned this frame and not there yet: spawned again below with the new model.
            hide(chunk);
        }
    }
    const std::optional<PreviewView>& view = window.View();
    if (!view) return {};
    std::vector<Math::Aabb> boxes;
    boxes.reserve(preview.chunks.size());
    for (const auto& [at, chunk] : preview.chunks) boxes.push_back(chunk.bounds);
    const ChosenChunks chosen = ChooseChunks(view->chunks, boxes, kMaxDrawnChunks);
    preview.drawn = chosen.indices.size();
    preview.capped = chosen.capped;
    std::size_t index = 0;
    std::size_t next = 0; // chosen.indices are ascending
    for (auto& [at, chunk] : preview.chunks) {
        const bool show = next < chosen.indices.size() && chosen.indices[next] == index;
        if (show) ++next;
        ++index;
        if (!show) {
            hide(chunk);
            continue;
        }
        if (chunk.entity) continue;
        R::Mesh3d mesh;
        mesh.model = chunk.model;
        mesh.image = preview.palette;
        mesh.filter = R::TextureFilter::Nearest;
        auto id = spawn.New(T::Transform{}, std::move(mesh), R::Aabb{chunk.bounds});
        if (!id) return Base::Err(std::move(id).error());
        chunk.entity = *id;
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
    static constexpr std::string_view kName = "voxel_map_editor.EditorUi";
};

} // namespace

} // namespace voxel_map_editor::gui

namespace voxel_map_editor {

GYO::Engine::Orchestration::ProductDescription DescribeEditor(const EditorPaths& paths, const bool windowed) {
    namespace G = gui;
    namespace K = GYO::Kernel;
    namespace O = GYO::Engine::Orchestration;
    namespace TW = GYO::Plugins::ImguiToolWindow;
    TW::ToolProductOptions toolWindow;
    toolWindow.name = "voxel_map_editor";
    toolWindow.title = "GYO Voxel Map Editor";
    toolWindow.size = {1500, 900};
    toolWindow.settingsApplication = "voxel_map_editor";
    toolWindow.closeMessage = "The map has changes that are not saved.";
    // mesh_render extracts the document's AssetView (a Mesh3d may name its pictures by asset id).
    toolWindow.documentUnits = {"world_asset"};
    toolWindow.renderUnits = {"mesh_render"};
    if (windowed) {
        toolWindow.documentBackend = {"sdl_window"};
        toolWindow.renderBackend = {"sdl_gpu"};
    }
    toolWindow.documentBuild = [paths](O::WorldSetup& setup) {
        K::Registrar& r = setup.Registrar();
        r.Resource<G::EditorState>({.name = "voxel_map_editor.EditorState"});
        // The close prompt sees this frame's unsaved state; the preview this frame's view.
        r.AddSystem<&G::EditorUi>(G::InUpdate(std::string(G::EditorUiSystem::kName), {}, {TW::ClosePromptSystem{}}));
        r.AddSystem<&G::PlacePreviewCamera>(G::InUpdate("voxel_map_editor.PlacePreviewCamera", {G::EditorUiSystem{}}, {}));
        r.AddSystem<&G::ShowChunks>(G::InUpdate("voxel_map_editor.ShowChunks", {G::EditorUiSystem{}}, {}));
        setup.Prepare([paths](K::World& w) -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
            G::EditorState state;
            state.document = std::make_unique<VoxelDocument>();
            state.window = std::make_unique<G::EditorWindow>(*state.document, paths);
            state.entities = std::make_unique<G::PreviewEntities>();
            w.SetResource(std::move(state));
            return {};
        });
    };
    return TW::DescribeToolProduct(toolWindow);
}

} // namespace voxel_map_editor
