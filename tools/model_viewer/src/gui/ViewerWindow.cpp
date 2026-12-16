// The viewer's window on world_imgui (master's ModelViewerWindow.cpp, its panels as they were; the window, the dialogs
// and the output now shared: imgui_tool_window's Product, dialog books and close prompt, the Product's mixer). The
// model shown is drawn by a preview camera into a render target the panel shows: a Mesh3d per mesh of the model,
// posed by a SkinPose of the clip at the playhead, and its skeleton drawn over the picture. Everything that changes
// the document is one of the Viewer's operations (Operations.hpp), called as the command line and tests call them;
// playback calls the Viewer directly. This file draws, forwards input and keeps the World's preview entities in step.
#include "gui/OrbitView.hpp"
#include "gui/ViewerAccess.hpp"

#include "model_viewer/Files.hpp"
#include "model_viewer/Gui.hpp"
#include "model_viewer/Operations.hpp"
#include "model_viewer/Sounds.hpp"
#include "model_viewer/Viewer.hpp"

#include "engine/audio/Mixer.hpp"
#include "engine/base/Error.hpp"
#include "engine/base/Log.hpp"
#include "engine/io/path/PathUtils.hpp"
#include "engine/camera/Camera.hpp"
#include "engine/json/Document.hpp"
#include "engine/json/Writer.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/math/geometry/Aabb.hpp"
#include "engine/math/linear/Matrix4.hpp"
#include "engine/model/Animation.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/render/Drawables.hpp"
#include "engine/render/RenderTargets.hpp"
#include "engine/shell/ObjectText.hpp"
#include "engine/time/MonotonicClock.hpp"
#include "engine/transform/Transform.hpp"
#include "engine/window/Window.hpp"
#include "plugins/imgui/ImguiFrame.hpp"
#include "plugins/imgui_tool_window/CloseGuard.hpp"
#include "plugins/imgui_tool_window/DialogWidgets.hpp"
#include "plugins/imgui_tool_window/Dialogs.hpp"
#include "plugins/imgui_tool_window/ImguiToolWindowPlugin.hpp"
#include "plugins/imgui_tool_window/ToolProduct.hpp"

#include <imgui.h>
#include <misc/cpp/imgui_stdlib.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace model_viewer {
namespace {

namespace Audio = GYO::Engine::Audio;
namespace Base = GYO::Engine::Base;
namespace C = GYO::Engine::Camera;
namespace Json = GYO::Engine::Json;
namespace K = GYO::Kernel;
namespace Math = GYO::Engine::Math;
namespace Model = GYO::Engine::Model;
namespace O = GYO::Engine::Orchestration;
namespace R = GYO::Engine::Render;
namespace Shell = GYO::Engine::Shell;
namespace T = GYO::Engine::Transform;
namespace Time = GYO::Engine::Time;
namespace TW = GYO::Plugins::ImguiToolWindow;
namespace W = GYO::Engine::Window;

constexpr R::Color8 kBackground{40, 44, 52, 255};
constexpr float kTurnPerPixel = 0.01F; // a right drag
constexpr float kTimelineHeight = 56.0F;
constexpr float kMarkerHalfWidth = 5.0F;
constexpr std::array<float, 5> kSpeeds{0.25F, 0.5F, 1.0F, 1.5F, 2.0F};

// The preview's submitter, made in the Product's Configure from the Product's mixer (sdl_audio's); taken once by the
// document World's viewer.
struct PreviewPort final {
    std::optional<Audio::Submitter> submitter;
};

// What the preview draws this frame (PlacePreviewCamera and ShowModel read it).
struct PreviewView final {
    C::TargetSize size; // the panel's size in physical pixels: the render target's (whose scale factor is 1)
    T::Transform transform;
    C::PerspectiveProjection projection;
};

// What the preview put in the World: the camera, its render target, one entity per mesh of the model drawn.
struct PreviewEntities final {
    std::optional<K::EntityId> camera;
    std::optional<C::CameraTarget> target;
    Math::Vec2i targetSize{};
    std::shared_ptr<const Model::ModelData> model; // the model the meshes are of (held: its address stays its own)
    std::vector<K::EntityId> meshes;
};

// The sound fields being edited for one event, applied with "Set sound".
struct SoundDraft final {
    std::string event{};
    std::string sound{}; // absolute path
    bool sync = false;
    double syncSeconds = 0.0; // as the document holds them: applying an unchanged draft changes nothing
    double gain = 1.0;
    std::string group{};
};

// The document World's Resource: the viewer and what only the window keeps.
struct ViewerState final {
    static constexpr bool kInSummary = false;
    std::unique_ptr<Viewer> viewer;
    OperationTable operations = MakeOperationTable();
    TW::DialogBook<DialogPurpose> dialogs;
    gui::OrbitView camera;
    std::shared_ptr<const Model::ModelData> framed; // the model the camera was last framed on (held, so not reused)
    std::string status = "Open a document or a model from the File menu."; // the last operation's reply or refusal
    std::optional<PreviewView> view;
    std::vector<Math::Matrix4> pose; // the drawn model's nodes in model space this frame
    bool skeleton = true;            // the skeleton drawn over the picture
    std::optional<Time::TimePoint> lastFrame;
    std::optional<std::size_t> selected; // an event of the clip shown
    // A marker being dragged: the event, and where it is drawn until it is let go (one move, one undo step).
    struct Drag final {
        std::size_t event;
        double seconds;
    };
    std::optional<Drag> dragging;
    std::string newEvent = "event";
    std::string rename;
    SoundDraft sound;
    std::unique_ptr<PreviewEntities> entities = std::make_unique<PreviewEntities>();
    // A replacement of the document (New, or a document chosen to open) waiting for the answer to the unsaved prompt
    // (imgui_tool_window's CloseGuard): the document to open, or none for New.
    std::optional<std::optional<std::string>> pendingReplace;
    // The "save as" was opened for the prompt's Save: its outcome is the prompt's (CloseGuard::SaveDone).
    bool savingForPrompt = false;
    // A replacement asked for from outside the window's menu (gui::RequestReplace), made next frame as the menu's.
    std::optional<std::optional<std::string>> replaceRequest;
};

std::string Format(const char* format, const double value) {
    std::array<char, 64> text{};
    std::snprintf(text.data(), text.size(), format, value);
    return text.data();
}

void LogRefused(const std::string_view operation, const std::string& why) {
    Base::Log(Base::LogLevel::Warning, "model_viewer", std::string(operation) + " refused: " + why);
}

// Calls an operation with its arguments. Its reply's text, or why it was refused, is the status line (a refusal is
// also logged); the reply's data when it was done.
std::optional<std::string> Run(ViewerState& state, const std::string_view name,
                               const Shell::ShellResult<std::string>& arguments) {
    const auto refused = [&](const std::string& why) -> std::optional<std::string> {
        LogRefused(name, why);
        state.status = std::string(name) + " refused: " + why;
        return std::nullopt;
    };
    if (!arguments) return refused(Base::Describe(arguments.error()));
    auto called = state.operations.CallText(*state.viewer, name, *arguments);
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

Shell::ShellResult<std::string> PathArgument(const std::string_view path) {
    return ArgumentsOf([&](Json::Writer& writer) {
        writer.Key(key::kPath);
        writer.String(path);
    });
}

// The "index" of an edit's reply (model.add_event, model.move_event).
std::optional<std::size_t> IndexOf(const std::optional<std::string>& data) {
    if (!data) return std::nullopt;
    const auto document = Json::Parse(*data);
    if (!document) return std::nullopt;
    const auto object = document->Root().AsObject();
    if (!object) return std::nullopt;
    const auto index = object->Find(key::kIndex);
    if (!index) return std::nullopt;
    const auto value = index->AsUint64();
    if (!value) return std::nullopt;
    return static_cast<std::size_t>(*value);
}

// The model's nodes in model space at the rest pose, and the box of its meshes there (a skinned mesh's positions are
// at bind time, near enough to frame the camera on).
Math::Aabb RestBounds(const Model::ModelData& model) {
    std::vector<Model::LocalTransform> local(model.nodes.size());
    Model::RestPose(model.nodes, local);
    std::vector<Math::Matrix4> global(model.nodes.size());
    Model::ComputeModelSpace(model.nodes, local, global);
    Math::Vec3 low{std::numeric_limits<float>::max(), std::numeric_limits<float>::max(), std::numeric_limits<float>::max()};
    Math::Vec3 high{-low.x, -low.y, -low.z};
    const auto add = [&](const Math::Vec3 point) {
        low = {std::min(low.x, point.x), std::min(low.y, point.y), std::min(low.z, point.z)};
        high = {std::max(high.x, point.x), std::max(high.y, point.y), std::max(high.z, point.z)};
    };
    for (const Model::Mesh& mesh : model.meshes) {
        for (const Math::Vec3 position : mesh.positions) {
            add(mesh.skin == Model::kNoSkin && mesh.node < global.size() ? Math::TransformPoint(global[mesh.node], position)
                                                                         : position);
        }
    }
    for (const Math::Matrix4& node : global) add(Math::TransformPoint(node, {}));
    if (low.x > high.x) return Math::Aabb{{-0.5F, -0.5F, -0.5F}, {0.5F, 0.5F, 0.5F}};
    return Math::Aabb{low, high};
}

class Window final {
public:
    Window(ViewerState& state, TW::DialogTags& tags, K::MessageWriter<W::ShowFileDialog>& dialogs,
           K::MessageWriter<W::WindowCloseRequested>& closes, TW::CloseGuard& guard)
        : s_(state), viewer_(*state.viewer), tags_(tags), dialogs_(dialogs), closes_(closes), guard_(guard) {}

    // An operation on the Viewer; the reply's data when it was done.
    std::optional<std::string> Call(const std::string_view name, const Shell::ShellResult<std::string>& arguments) {
        return Run(s_, name, arguments);
    }

    void Draw() {
        const ImGuiViewport* viewport = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(viewport->WorkPos);
        ImGui::SetNextWindowSize(viewport->WorkSize);
        constexpr ImGuiWindowFlags kFlags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                                            ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_MenuBar |
                                            ImGuiWindowFlags_NoBringToFrontOnFocus;
        ImGui::Begin("GYO Model Viewer", nullptr, kFlags);
        Menu();
        Shortcuts();
        static_cast<void>(TW::DrawDialogWaiting(s_.dialogs));
        ImGui::TextUnformatted(s_.status.c_str());
        const float side = 360.0F;
        ImGui::BeginChild("clips", ImVec2(260.0F, 0.0F), ImGuiChildFlags_Borders);
        Clips();
        ImGui::EndChild();
        ImGui::SameLine();
        ImGui::BeginChild("preview", ImVec2(-side, 0.0F));
        Preview();
        Transport();
        Timeline();
        ImGui::EndChild();
        ImGui::SameLine();
        ImGui::BeginChild("events", ImVec2(0.0F, 0.0F), ImGuiChildFlags_Borders);
        Events();
        ImGui::Separator();
        Sounds();
        ImGui::EndChild();
        ImGui::End();
    }

private:
    void Ask(const DialogPurpose purpose) {
        dialogs_.Send(s_.dialogs.Ask(tags_, purpose, gui::DialogFor(purpose, viewer_, s_.sound.sound)));
    }


    void Menu() {
        if (!ImGui::BeginMenuBar()) return;
        if (ImGui::BeginMenu("File")) {
            if (ImGui::MenuItem("New document")) ReplaceDocument(std::nullopt);
            if (ImGui::MenuItem("Open document...", "Ctrl+O")) Ask(DialogPurpose::OpenDocument);
            if (ImGui::MenuItem("Open model...")) Ask(DialogPurpose::OpenModel);
            ImGui::Separator();
            if (ImGui::MenuItem("Save", "Ctrl+S")) Save();
            if (ImGui::MenuItem("Save as...")) Ask(DialogPurpose::SaveDocumentAs);
            ImGui::Separator();
            if (ImGui::MenuItem("Preview mesh...")) Ask(DialogPurpose::PreviewMesh);
            if (ImGui::MenuItem("No preview mesh", nullptr, false, viewer_.Events().previewMesh.has_value())) {
                Call(op::kSetPreviewMesh, NoArguments());
            }
            ImGui::Separator();
            if (ImGui::MenuItem("Quit")) closes_.Send(W::WindowCloseRequested{});
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Edit")) {
            if (ImGui::MenuItem("Undo", "Ctrl+Z", false, viewer_.CanUndo())) Undo();
            if (ImGui::MenuItem("Redo", "Ctrl+Shift+Z", false, viewer_.CanRedo())) Redo();
            ImGui::EndMenu();
        }
        ImGui::EndMenuBar();
    }

    void Shortcuts() {
        const ImGuiIO& io = ImGui::GetIO();
        if (io.WantTextInput) return;
        const bool command = io.KeyCtrl || io.KeySuper;
        if (command && ImGui::IsKeyPressed(ImGuiKey_S, false)) Save();
        if (command && ImGui::IsKeyPressed(ImGuiKey_O, false)) Ask(DialogPurpose::OpenDocument);
        if (command && ImGui::IsKeyPressed(ImGuiKey_Z, false)) {
            if (io.KeyShift) {
                Redo();
            } else {
                Undo();
            }
        }
        if (!command && ImGui::IsKeyPressed(ImGuiKey_Space, false)) PlayOrPause();
        if (!command && s_.selected && ImGui::IsKeyPressed(ImGuiKey_Delete, false)) Remove(*s_.selected);
    }

    // Selections refer to the events as they were; a change of document or clip lets them go.
    template <class F>
    void Replace(F&& change) {
        change();
        Select(std::nullopt);
        s_.dragging.reset();
    }

    // The event selected; its name is what the rename field starts from, and its sound is the one being edited.
    void Select(const std::optional<std::size_t> index) {
        s_.selected = index;
        const ClipEvents* events = viewer_.ShownEvents();
        if (!index || events == nullptr || *index >= events->events.size()) {
            s_.selected.reset();
            return;
        }
        s_.rename = events->events[*index].name;
        LoadSoundDraft(s_.rename);
    }

    void Save() {
        if (viewer_.DocumentPath().empty()) {
            Ask(DialogPurpose::SaveDocumentAs);
            return;
        }
        Call(op::kSave, NoArguments());
    }

public:
    // The unsaved prompt's turns, each frame: its Save answer saved here (through "save as" when the document has no
    // file), and the replacement it let go on done.
    void Prompt() {
        if (guard_.TakeSaveRequest()) {
            if (viewer_.DocumentPath().empty()) {
                s_.savingForPrompt = true;
                Ask(DialogPurpose::SaveDocumentAs);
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

private:
    void DoPendingReplace() {
        if (!s_.pendingReplace) return;
        const std::optional<std::string> path = std::exchange(s_.pendingReplace, std::nullopt).value();
        Replace([&] {
            if (path) {
                Call(op::kOpen, PathArgument(*path));
            } else {
                Call(op::kNew, NoArguments());
            }
        });
    }

    void Undo() { Replace([this] { Call(op::kUndo, NoArguments()); }); }
    void Redo() { Replace([this] { Call(op::kRedo, NoArguments()); }); }

    void PlayOrPause() {
        if (viewer_.Clock().playing) {
            viewer_.Pause();
        } else {
            viewer_.Play();
        }
    }

    void Remove(const std::size_t index) {
        Call(op::kRemoveEvent, IndexArgument(index, [](Json::Writer&) {}));
        Select(std::nullopt);
    }

    // model.*_event's arguments: the event's index and the members more writes.
    template <class More>
    static Shell::ShellResult<std::string> IndexArgument(const std::size_t index, More&& more) {
        return ArgumentsOf([&](Json::Writer& writer) {
            writer.Key(key::kIndex);
            writer.Uint(index);
            more(writer);
        });
    }

    static Shell::ShellResult<std::string> SecondsArgument(const std::size_t index, const double seconds) {
        return IndexArgument(index, [&](Json::Writer& writer) {
            writer.Key(key::kSeconds);
            writer.Double(seconds);
        });
    }

    void Move(const std::size_t index, const double seconds) {
        if (const auto moved = IndexOf(Call(op::kMoveEvent, SecondsArgument(index, seconds)))) Select(*moved);
    }

    void SelectClip(const Model::AnimationClip* clip) {
        Replace([&] {
            Call(op::kSelectClip, ArgumentsOf([&](Json::Writer& writer) {
                     if (clip == nullptr) return;
                     writer.Key(key::kClip);
                     writer.String(clip->name);
                 }));
        });
    }

    // ---- the clips of the model shown

    void Clips() {
        const std::shared_ptr<const Model::ModelData> model = viewer_.Model();
        if (!model) {
            ImGui::TextWrapped("No model. File > Open model, or open a document.");
            return;
        }
        ImGui::TextWrapped("%s", viewer_.ModelPath().c_str());
        ImGui::Text("%zu nodes, %zu meshes", model->nodes.size(), model->meshes.size());
        ImGui::Separator();
        if (ImGui::Selectable("(rest pose)", !viewer_.ClipIndex())) SelectClip(nullptr);
        for (std::size_t c = 0; c < model->clips.size(); ++c) {
            const Model::AnimationClip& clip = model->clips[c];
            const std::string label = clip.name + "  " + Format("%.3f s", clip.duration) + "##" + std::to_string(c);
            if (ImGui::Selectable(label.c_str(), viewer_.ClipIndex() == c)) SelectClip(&clip);
        }
        if (!viewer_.BrokenReferences().empty()) {
            ImGui::Separator();
            ImGui::TextColored(ImVec4(1.0F, 0.5F, 0.4F, 1.0F), "Broken references (choose the file again):");
            for (const BrokenReference& broken : viewer_.BrokenReferences()) {
                ImGui::TextWrapped("%s: %s (%s)", broken.where.c_str(), broken.reference.c_str(), broken.problem.c_str());
            }
        }
        if (!viewer_.MissingFiles().empty()) {
            ImGui::Separator();
            ImGui::TextColored(ImVec4(1.0F, 0.7F, 0.3F, 1.0F), "Files not found:");
            for (const std::string& file : viewer_.MissingFiles()) ImGui::TextWrapped("%s", file.c_str());
        }
        if (!viewer_.Problems().empty()) {
            ImGui::Separator();
            ImGui::TextColored(ImVec4(1.0F, 0.5F, 0.4F, 1.0F), "Problems (the save refuses those of the clips):");
            for (const std::string& problem : viewer_.Problems()) ImGui::TextWrapped("%s", problem.c_str());
        }
    }

    // ---- the preview

    void Preview() {
        const ImVec2 available = ImGui::GetContentRegionAvail();
        const float height = std::max(available.y - kTimelineHeight - ImGui::GetFrameHeightWithSpacing() * 2.0F, 16.0F);
        const ImVec2 area(std::max(available.x, 16.0F), height);
        const std::shared_ptr<const Model::ModelData> model = viewer_.DrawnModel();
        if (model != s_.framed) Frame(model);
        const ImVec2 scale = ImGui::GetIO().DisplayFramebufferScale;
        const auto width = static_cast<std::int32_t>(std::max(area.x * scale.x, 16.0F));
        const auto pixels = static_cast<std::int32_t>(std::max(area.y * scale.y, 16.0F));
        PreviewView view;
        view.size = C::TargetSize{{width, pixels}, 1.0F};
        view.transform = gui::TransformOf(s_.camera);
        view.projection = gui::ProjectionOf(s_.camera);
        s_.view = model != nullptr ? std::optional<PreviewView>(view) : std::nullopt;
        Pose(model.get());

        const ImVec2 size(static_cast<float>(width) / std::max(scale.x, 1e-3F),
                          static_cast<float>(pixels) / std::max(scale.y, 1e-3F));
        if (s_.entities->target && model != nullptr) {
            ImGui::Image(ImTextureRef(static_cast<ImTextureID>(GYO::Plugins::Imgui::ImguiTargetTexture(*s_.entities->target))),
                         size);
        } else {
            ImGui::Dummy(size);
        }
        const ImVec2 at = ImGui::GetItemRectMin();
        if (ImGui::IsItemHovered()) {
            const ImGuiIO& io = ImGui::GetIO();
            if (ImGui::IsMouseDragging(ImGuiMouseButton_Right) || ImGui::IsMouseDragging(ImGuiMouseButton_Left)) {
                gui::Turn(s_.camera, io.MouseDelta.x * kTurnPerPixel, io.MouseDelta.y * kTurnPerPixel);
            }
            if (io.MouseWheel != 0.0F) gui::Zoom(s_.camera, io.MouseWheel);
        }
        if (model != nullptr && s_.skeleton) Skeleton(*model, view, at, size);
    }

    void Frame(const std::shared_ptr<const Model::ModelData>& model) {
        s_.framed = model;
        if (!model) return;
        const Math::Aabb box = RestBounds(*model);
        const Math::Vec3 extent = box.maximum - box.minimum;
        const float radius = std::max(0.5F * std::sqrt(Math::Dot(extent, extent)), 0.01F);
        s_.camera.target = (box.minimum + box.maximum) * 0.5F;
        s_.camera.distance = radius / std::tan(s_.camera.verticalFov * 0.5F) * 1.2F;
    }

    // The drawn model's nodes in model space: the clip at the playhead, or the rest pose.
    void Pose(const Model::ModelData* model) {
        if (model == nullptr) {
            s_.pose.clear();
            return;
        }
        std::vector<Model::LocalTransform> local(model->nodes.size());
        PlaybackClock clock = viewer_.Clock();
        PreviewPose(*model, viewer_.DrawnClip(), clock, local);
        s_.pose.assign(model->nodes.size(), Math::Matrix4{});
        Model::ComputeModelSpace(model->nodes, local, s_.pose);
    }

    // Each node a dot and a line to its parent, over the picture.
    void Skeleton(const Model::ModelData& model, const PreviewView& view, const ImVec2 at, const ImVec2 size) const {
        const C::ComputedCamera computed = C::Compute(C::Camera{}, C::Projection{view.projection}, &view.size);
        const C::CameraView camera = C::ViewOf(computed, T::GlobalTransform{T::ToMatrix(view.transform)});
        if (!camera.valid) return;
        const auto project = [&](const Math::Matrix4& node) -> std::optional<ImVec2> {
            const Math::Vec3 p = Math::TransformPoint(node, {});
            const Math::Vec4 clip = Math::Multiply(camera.clipFromWorld, Math::Vec4{p.x, p.y, p.z, 1.0F});
            if (clip.w <= 1e-6F) return std::nullopt;
            return ImVec2(at.x + (clip.x / clip.w * 0.5F + 0.5F) * size.x, at.y + (0.5F - clip.y / clip.w * 0.5F) * size.y);
        };
        ImDrawList* draw = ImGui::GetWindowDrawList();
        draw->PushClipRect(at, ImVec2(at.x + size.x, at.y + size.y), true);
        for (std::size_t n = 0; n < model.nodes.size() && n < s_.pose.size(); ++n) {
            const auto point = project(s_.pose[n]);
            if (!point) continue;
            const std::uint32_t parent = model.nodes[n].parent;
            if (parent < s_.pose.size()) {
                if (const auto from = project(s_.pose[parent])) draw->AddLine(*from, *point, IM_COL32(120, 200, 255, 200));
            }
            draw->AddCircleFilled(*point, 2.5F, IM_COL32(255, 220, 120, 230));
        }
        draw->PopClipRect();
    }

    // ---- playback

    void Transport() {
        const PlaybackClock& clock = viewer_.Clock();
        if (ImGui::Button(clock.playing ? "Pause" : "Play")) PlayOrPause();
        ImGui::SameLine();
        bool loop = clock.loop;
        if (ImGui::Checkbox("Loop", &loop)) viewer_.SetLoop(loop);
        ImGui::SameLine();
        ImGui::SetNextItemWidth(90.0F);
        const std::string speed = Format("%.2fx", clock.speed);
        if (ImGui::BeginCombo("Speed", speed.c_str())) {
            for (const float each : kSpeeds) {
                if (ImGui::Selectable(Format("%.2fx", each).c_str(), clock.speed == each)) viewer_.SetSpeed(each);
            }
            ImGui::EndCombo();
        }
        ImGui::SameLine();
        ImGui::Checkbox("Skeleton", &s_.skeleton);
        ImGui::SameLine();
        ImGui::Text("%.3f / %.3f s", clock.seconds, clock.durationSeconds);
    }

    // The clip's time across the panel; the playhead, and a marker per event that can be dragged.
    void Timeline() {
        const PlaybackClock& clock = viewer_.Clock();
        const ImVec2 at = ImGui::GetCursorScreenPos();
        const float width = std::max(ImGui::GetContentRegionAvail().x, 16.0F);
        ImGui::InvisibleButton("timeline", ImVec2(width, kTimelineHeight));
        const bool hovered = ImGui::IsItemHovered();
        const bool active = ImGui::IsItemActive();
        ImDrawList* draw = ImGui::GetWindowDrawList();
        const ImVec2 end(at.x + width, at.y + kTimelineHeight);
        draw->AddRectFilled(at, end, IM_COL32(30, 32, 38, 255));
        if (!(clock.durationSeconds > 0.0)) return;
        const auto xOf = [&](const double seconds) {
            return at.x + static_cast<float>(seconds / clock.durationSeconds) * width;
        };
        const auto secondsAt = [&](const float x) {
            return DragSeconds(static_cast<double>((x - at.x) / width) * clock.durationSeconds, clock.durationSeconds);
        };
        const ImGuiIO& io = ImGui::GetIO();
        const ClipEvents* events = viewer_.ShownEvents();
        if (ImGui::IsItemClicked(ImGuiMouseButton_Left)) {
            s_.dragging.reset();
            if (events != nullptr) {
                for (std::size_t e = 0; e < events->events.size(); ++e) {
                    if (std::abs(io.MousePos.x - xOf(events->events[e].seconds)) <= kMarkerHalfWidth) {
                        s_.dragging = ViewerState::Drag{.event = e, .seconds = events->events[e].seconds};
                        Select(e);
                    }
                }
            }
        }
        if (active && s_.dragging) {
            s_.dragging->seconds = secondsAt(io.MousePos.x);
        } else if (active) {
            viewer_.Seek(secondsAt(io.MousePos.x));
        }
        if (!active && s_.dragging) {
            const ViewerState::Drag drag = *s_.dragging;
            s_.dragging.reset();
            if (events != nullptr && drag.event < events->events.size() && drag.seconds != events->events[drag.event].seconds) {
                Move(drag.event, drag.seconds);
            }
        }
        events = viewer_.ShownEvents();
        if (events != nullptr) {
            for (std::size_t e = 0; e < events->events.size(); ++e) {
                const bool dragged = s_.dragging && s_.dragging->event == e;
                const float x = xOf(dragged ? s_.dragging->seconds : events->events[e].seconds);
                const bool crossed = std::ranges::find(viewer_.Crossed(), e) != viewer_.Crossed().end();
                const ImU32 color = s_.selected == e ? IM_COL32(255, 220, 120, 255)
                                    : crossed        ? IM_COL32(255, 255, 255, 255)
                                                     : IM_COL32(120, 200, 255, 255);
                draw->AddRectFilled(ImVec2(x - kMarkerHalfWidth, at.y + 4.0F), ImVec2(x + kMarkerHalfWidth, end.y - 18.0F),
                                    color);
                draw->AddText(ImVec2(x + kMarkerHalfWidth + 2.0F, end.y - 16.0F), color,
                              events->events[e].name.c_str());
            }
        }
        const float playhead = xOf(clock.seconds);
        draw->AddLine(ImVec2(playhead, at.y), ImVec2(playhead, end.y), IM_COL32(255, 90, 90, 255), 2.0F);
        if (hovered && !active) ImGui::SetTooltip("Click to seek, drag a marker to move its event.");
    }

    // ---- the events of the clip shown

    void Events() {
        ImGui::TextUnformatted("Events");
        if (viewer_.Clip() == nullptr) {
            ImGui::TextWrapped("Select a clip to edit its events.");
            return;
        }
        ImGui::SetNextItemWidth(160.0F);
        ImGui::InputText("##new", &s_.newEvent);
        ImGui::SameLine();
        if (ImGui::Button("Add at playhead")) {
            const auto added = IndexOf(Call(op::kAddEvent, ArgumentsOf([&](Json::Writer& writer) {
                                                writer.Key(key::kEvent);
                                                writer.String(s_.newEvent);
                                                writer.Key(key::kSeconds);
                                                writer.Double(viewer_.Clock().seconds);
                                            })));
            if (added) Select(*added);
        }
        const ClipEvents* events = viewer_.ShownEvents();
        if (events == nullptr) return;
        if (ImGui::BeginTable("events", 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH)) {
            ImGui::TableSetupColumn("seconds", ImGuiTableColumnFlags_WidthFixed, 80.0F);
            ImGui::TableSetupColumn("event");
            ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, 24.0F);
            std::optional<std::size_t> removed;
            for (std::size_t e = 0; e < events->events.size(); ++e) {
                const Event& event = events->events[e];
                ImGui::PushID(static_cast<int>(e));
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                if (ImGui::Selectable(Format("%.4f", event.seconds).c_str(), s_.selected == e,
                                      ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowOverlap)) {
                    Select(e);
                    viewer_.Seek(event.seconds);
                }
                ImGui::TableSetColumnIndex(1);
                ImGui::TextUnformatted(event.name.c_str());
                ImGui::TableSetColumnIndex(2);
                if (ImGui::SmallButton("x")) removed = e;
                ImGui::PopID();
            }
            ImGui::EndTable();
            if (removed) Remove(*removed);
        }
        events = viewer_.ShownEvents();
        if (events == nullptr || !s_.selected || *s_.selected >= events->events.size()) return;
        ImGui::SetNextItemWidth(160.0F);
        ImGui::InputText("##rename", &s_.rename);
        ImGui::SameLine();
        double seconds = events->events[*s_.selected].seconds;
        if (ImGui::Button("Rename")) {
            Call(op::kRenameEvent, IndexArgument(*s_.selected, [&](Json::Writer& writer) {
                     writer.Key(key::kEvent);
                     writer.String(s_.rename);
                 }));
            Select(s_.selected); // the event's new name: its sound is edited
            return;              // the events changed: drawn again next frame
        }
        ImGui::SetNextItemWidth(160.0F);
        if (ImGui::InputDouble("seconds", &seconds, 0.0, 0.0, "%.6f", ImGuiInputTextFlags_EnterReturnsTrue)) {
            Move(*s_.selected, seconds);
        }
    }

    // ---- the sounds of event names

    void LoadSoundDraft(const std::string& event) {
        s_.sound = SoundDraft{.event = event};
        if (const NamedSound* named = viewer_.Events().FindSound(event)) {
            const EventSound& sound = named->sound;
            s_.sound.sound = sound.sound;
            s_.sound.sync = sound.syncSeconds.has_value();
            s_.sound.syncSeconds = sound.syncSeconds.value_or(0.0);
            s_.sound.gain = sound.gain;
            s_.sound.group = sound.group.value_or("");
        }
    }

    // model.set_sound's arguments from the fields being edited.
    Shell::ShellResult<std::string> DraftSound() const {
        return ArgumentsOf([&](Json::Writer& writer) {
            writer.Key(key::kEvent);
            writer.String(s_.sound.event);
            writer.Key(key::kSound);
            writer.String(s_.sound.sound);
            if (s_.sound.sync) {
                writer.Key(key::kSyncSeconds);
                writer.Double(s_.sound.syncSeconds);
            }
            writer.Key(key::kGain);
            writer.Double(s_.sound.gain);
            if (!s_.sound.group.empty()) {
                writer.Key(key::kGroup);
                writer.String(s_.sound.group);
            }
        });
    }

    void Sounds() {
        ImGui::TextUnformatted("Sounds");
        for (const NamedSound& named : viewer_.Events().sounds) {
            if (ImGui::Selectable((named.event + "##sound").c_str(), s_.sound.event == named.event)) {
                LoadSoundDraft(named.event);
            }
        }
        ImGui::Separator();
        ImGui::SetNextItemWidth(160.0F);
        std::string event = s_.sound.event;
        if (ImGui::InputText("event", &event)) LoadSoundDraft(event);
        if (s_.sound.event.empty()) return;
        ImGui::TextWrapped("%s", s_.sound.sound.empty() ? "(no file)" : s_.sound.sound.c_str());
        if (ImGui::Button("Choose WAV...")) Ask(DialogPurpose::Sound);
        ImGui::Checkbox("sync", &s_.sound.sync);
        if (s_.sound.sync) {
            ImGui::SameLine();
            ImGui::SetNextItemWidth(120.0F);
            ImGui::InputDouble("sync seconds", &s_.sound.syncSeconds, 0.001, 0.01, "%.4f");
        }
        ImGui::SetNextItemWidth(160.0F);
        constexpr double kNoGain = 0.0;
        ImGui::SliderScalar("gain", ImGuiDataType_Double, &s_.sound.gain, &kNoGain, &kMaxGain, "%.3f");
        ImGui::SetNextItemWidth(160.0F);
        ImGui::InputText("group", &s_.sound.group);
        // The groups the document already uses, to pick from; any other may be typed (the game's are AssetBuilder's).
        std::vector<std::string> groups;
        for (const NamedSound& named : viewer_.Events().sounds) {
            if (named.sound.group && std::ranges::find(groups, *named.sound.group) == groups.end()) {
                groups.push_back(*named.sound.group);
            }
        }
        if (!groups.empty()) {
            ImGui::SameLine();
            ImGui::SetNextItemWidth(120.0F);
            if (ImGui::BeginCombo("##groups", "used", ImGuiComboFlags_NoPreview)) {
                for (const std::string& group : groups) {
                    if (ImGui::Selectable(group.c_str(), s_.sound.group == group)) s_.sound.group = group;
                }
                ImGui::EndCombo();
            }
        }
        ImGui::BeginDisabled(s_.sound.sound.empty());
        if (ImGui::Button("Set sound")) Call(op::kSetSound, DraftSound());
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::BeginDisabled(viewer_.Events().FindSound(s_.sound.event) == nullptr);
        if (ImGui::Button("Remove sound")) {
            Call(op::kRemoveSound, ArgumentsOf([&](Json::Writer& writer) {
                     writer.Key(key::kEvent);
                     writer.String(s_.sound.event);
                 }));
            LoadSoundDraft(s_.sound.event);
        }
        ImGui::EndDisabled();
    }

public:
    // An answer to one of this window's dialogs.
    void Answer(const TW::DialogAnswer<DialogPurpose>& answer) {
        if (answer.outcome == W::FileDialogOutcome::Failed) {
            s_.status = "The system dialog failed" + (answer.error.empty() ? std::string() : ": " + answer.error);
        }
        const bool forPrompt = answer.purpose == DialogPurpose::SaveDocumentAs && std::exchange(s_.savingForPrompt, false);
        if (answer.outcome != W::FileDialogOutcome::Chosen) {
            if (forPrompt) guard_.SaveDone(false);
            return;
        }
        if (answer.purpose == DialogPurpose::Sound) {
            s_.sound.sound = answer.path;
            return;
        }
        const std::string_view operation = OperationForDialog(answer.purpose);
        if (answer.purpose == DialogPurpose::SaveDocumentAs) {
            const bool saved = Call(operation, PathArgument(answer.path)).has_value();
            if (forPrompt) guard_.SaveDone(saved);
        } else if (answer.purpose == DialogPurpose::OpenDocument) {
            ReplaceDocument(answer.path);
        } else {
            Replace([&] { Call(operation, PathArgument(answer.path)); });
        }
    }

private:
    ViewerState& s_;
    Viewer& viewer_;
    TW::DialogTags& tags_;
    K::MessageWriter<W::ShowFileDialog>& dialogs_;
    K::MessageWriter<W::WindowCloseRequested>& closes_;
    TW::CloseGuard& guard_;
};

K::SystemResult ViewerUi(K::ResMut<ViewerState> state, K::MessageReader<W::FileDialogResult> answers,
                         K::MessageWriter<W::ShowFileDialog> dialogs, K::ResMut<TW::DialogTags> tags,
                         K::MessageWriter<W::WindowCloseRequested> closes, K::ResMut<TW::CloseGuard> guard) {
    ViewerState& s = state.Get();
    TW::CloseGuard& g = guard.Get();
    g.OfferSave(true);
    g.SetUnsaved(s.viewer->Unsaved());
    Window window(s, tags.Get(), dialogs, closes, g);
    for (const W::FileDialogResult* result : answers.Read()) {
        if (const auto answer = s.dialogs.Take(*result)) window.Answer(*answer);
    }
    if (s.replaceRequest) window.ReplaceDocument(std::exchange(s.replaceRequest, std::nullopt).value());
    window.Prompt();
    const Time::TimePoint now = Time::Now();
    const double wall = s.lastFrame ? std::chrono::duration<double>(now - *s.lastFrame).count() : 0.0;
    s.lastFrame = now;
    s.viewer->Update(now, wall);
    window.Draw();
    g.SetUnsaved(s.viewer->Unsaved());
    return {};
}

// The preview camera (spawned from the allotter) on a render target the size of the panel: made anew when the panel's
// size changes (RenderTargets has no resize), inactive while no model is shown.
K::SystemResult PlacePreviewCamera(
    K::ResMut<ViewerState> state, K::ResMut<R::RenderTargets> targets,
    K::Spawn<K::Bundle<C::Camera, C::Camera3d, C::CameraTarget, C::Projection, C::ComputedCamera, C::CameraView,
                       T::Transform, T::GlobalTransform, R::ClearColorConfig>>
        spawn,
    K::Query<K::Write<C::Camera>, K::Write<C::CameraTarget>, K::Write<C::Projection>, K::Write<T::Transform>> cameras) {
    ViewerState& s = state.Get();
    PreviewEntities& preview = *s.entities;
    const std::optional<PreviewView>& view = s.view;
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
                            T::GlobalTransform{T::ToMatrix(at)},
                            R::ClearColorConfig{R::ClearColorConfig::Mode::Custom, kBackground});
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

// The model drawn: an entity per mesh with a Mesh3d of the model and its SkinPose this frame; made anew when the
// model drawn changes, gone while there is none.
K::SystemResult ShowModel(K::ResMut<ViewerState> state,
                          K::Spawn<K::Bundle<T::Transform, R::Mesh3d, R::SkinPose, R::NoFrustumCulling>> spawn,
                          K::Query<K::Write<R::SkinPose>> posed, K::Despawn despawn) {
    ViewerState& s = state.Get();
    PreviewEntities& preview = *s.entities;
    std::shared_ptr<const Model::ModelData> model = s.viewer->DrawnModel();
    if (model != preview.model) {
        for (const K::EntityId entity : preview.meshes) despawn.Entity(entity);
        preview.meshes.clear();
        // The Mesh3d shares the model with the Viewer: it stays alive while the entities are.
        preview.model = model;
        if (!model) return {};
        for (std::uint32_t m = 0; m < model->meshes.size(); ++m) {
            R::Mesh3d mesh;
            mesh.model = model;
            mesh.mesh = m;
            const std::uint32_t material = model->meshes[m].material;
            if (material < model->materials.size()) {
                const auto& base = model->materials[material].baseColor;
                const auto channel = [](const float value) {
                    return static_cast<std::uint8_t>(std::lround(std::clamp(value, 0.0F, 1.0F) * 255.0F));
                };
                mesh.color = {channel(base[0]), channel(base[1]), channel(base[2]), 255};
            }
            auto id = spawn.New(T::Transform{}, std::move(mesh), R::SkinPose{s.pose}, R::NoFrustumCulling{});
            if (!id) return Base::Err(std::move(id).error());
            preview.meshes.push_back(*id);
        }
        return {};
    }
    for (const K::EntityId entity : preview.meshes) {
        if (posed.Contains(entity)) posed.GetMut<R::SkinPose>(entity)->nodes = s.pose;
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

struct ViewerUiSystem final {
    static constexpr std::string_view kName = "model_viewer.ViewerUi";
};

void ConfigurePreview(O::ProductSetup& setup) {
    PreviewPort port;
    if (Audio::Mixer* mixer = setup.Buffer().Find<Audio::Mixer>(); mixer == nullptr) {
        Base::Log(Base::LogLevel::Info, "model_viewer", "no mixer in the Product (sdl_audio is not carried): the sounds are silent");
    } else if (auto submitter = mixer->CreateSubmitter(); submitter) {
        port.submitter.emplace(std::move(submitter).value());
    } else {
        setup.Report("NoSubmitter", "the mixer gave no submitter: " + std::string(Audio::ToString(submitter.error().code)) +
                                        ": " + submitter.error().message);
        return;
    }
    setup.Buffer().Create<PreviewPort>(std::move(port));
}

} // namespace

namespace gui {

W::ShowFileDialog DialogFor(const DialogPurpose purpose, const Viewer& viewer, const std::string& sound) {
    const W::FileDialogFilter document{"Model events", {"json"}};
    const W::FileDialogFilter model{"FBX model", {std::string(kModelSuffix.substr(1))}};
    W::ShowFileDialog request;
    request.kind = purpose == DialogPurpose::SaveDocumentAs ? W::FileDialogKind::SaveFile : W::FileDialogKind::OpenFile;
    switch (purpose) {
    case DialogPurpose::OpenDocument:
    case DialogPurpose::SaveDocumentAs:
        request.filters = {document};
        request.defaultLocation = viewer.DocumentPath();
        break;
    case DialogPurpose::OpenModel:
        request.filters = {model};
        request.defaultLocation = viewer.ModelPath();
        break;
    case DialogPurpose::PreviewMesh:
        request.filters = {model};
        request.defaultLocation = viewer.Events().previewMesh.value_or(viewer.ModelPath());
        break;
    case DialogPurpose::Sound:
        request.filters = {{"WAV (" + std::to_string(Audio::kSampleRate) + " Hz PCM16)",
                            {std::string(kSoundSuffix.substr(1))}}};
        // No sound yet: the document's folder, not the document (a WAV is not named after it).
        request.defaultLocation = sound.empty() ? GYO::Engine::IO::Path::Parent(viewer.DocumentPath()) : sound;
        break;
    }
    return request;
}

Viewer* ViewerOf(K::World& world) {
    ViewerState* state = world.ResourceMut<ViewerState>();
    return state != nullptr ? state->viewer.get() : nullptr;
}

void RequestReplace(K::World& world, std::optional<std::string> path) {
    if (ViewerState* state = world.ResourceMut<ViewerState>()) state->replaceRequest = std::move(path);
}

} // namespace gui

O::ProductDescription DescribeViewer(const std::string& file, const bool windowed) {
    TW::ToolProductOptions toolWindow;
    toolWindow.name = "model_viewer";
    toolWindow.title = "GYO Model Viewer";
    toolWindow.size = {1500, 900};
    toolWindow.settingsApplication = "model_viewer";
    toolWindow.closeMessage = "The document has changes that are not saved.";
    toolWindow.documentUnits = {"world_asset"};
    toolWindow.renderUnits = {"mesh_render"};
    if (windowed) {
        toolWindow.documentBackend = {"sdl_window"};
        toolWindow.renderBackend = {"sdl_gpu"};
    }
    toolWindow.documentBuild = [file](O::WorldSetup& setup) {
        K::Registrar& r = setup.Registrar();
        r.Resource<ViewerState>({.name = "model_viewer.ViewerState"});
        // The close prompt sees this frame's unsaved state; the preview this frame's view and pose.
        r.AddSystem<&ViewerUi>(InUpdate(std::string(ViewerUiSystem::kName), {}, {TW::ClosePromptSystem{}}));
        r.AddSystem<&PlacePreviewCamera>(InUpdate("model_viewer.PlacePreviewCamera", {ViewerUiSystem{}}, {}));
        r.AddSystem<&ShowModel>(InUpdate("model_viewer.ShowModel", {ViewerUiSystem{}}, {}));
        PreviewPort* port = setup.ProductBuffer().Find<PreviewPort>();
        setup.Prepare([file, port](K::World& w) -> Base::Result<void, O::OrchestrationError> {
            // A World built again (replaced) finds the submitter taken: its sounds are silent.
            std::optional<Audio::Submitter> submitter = port != nullptr ? std::exchange(port->submitter, std::nullopt)
                                                                        : std::nullopt;
            ViewerState state;
            state.viewer = std::make_unique<Viewer>(PreviewSounds(std::move(submitter)));
            if (!file.empty()) Run(state, op::kOpen, PathArgument(file));
            w.SetResource(std::move(state));
            return {};
        });
    };
    O::ProductDescription description = TW::DescribeToolProduct(toolWindow);
    description.configure = [](O::ProductSetup& setup) { ConfigurePreview(setup); };
    return description;
}

} // namespace model_viewer
