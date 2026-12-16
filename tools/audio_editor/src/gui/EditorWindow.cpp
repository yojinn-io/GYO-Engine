// The editor's window on world_imgui: playback, waveform, trim, gain, the project file and export (master's
// AudioEditorWindow.cpp, its panels as they were; the window, the dialogs and the output now shared: imgui_tool_window's
// Product, dialog books and close prompt over window's ShowFileDialog and FileDialogResult, the Product's mixer).
#include "audio_editor/Gui.hpp"
#include "gui/EditorAccess.hpp"

#include "audio_editor/Edit.hpp"
#include "audio_editor/Editor.hpp"
#include "audio_editor/Operations.hpp"
#include "audio_editor/PreviewPlayer.hpp"

#include "engine/audio/AudioFormat.hpp"
#include "engine/audio/Mixer.hpp"
#include "engine/base/Error.hpp"
#include "engine/base/Log.hpp"
#include "engine/json/Writer.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/shell/ObjectText.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/time/MonotonicClock.hpp"
#include "engine/window/Window.hpp"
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
#include <cstdio>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace audio_editor {
namespace {

namespace Audio = GYO::Engine::Audio;
namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;
namespace K = GYO::Kernel;
namespace O = GYO::Engine::Orchestration;
namespace Shell = GYO::Engine::Shell;
namespace Time = GYO::Engine::Time;
namespace TW = GYO::Plugins::ImguiToolWindow;
namespace W = GYO::Engine::Window;

// The preview's submitter, made in the Product's Configure from the Product's mixer (sdl_audio's); taken once by the
// document World's editor.
struct PreviewPort final {
    std::optional<Audio::Submitter> submitter;
    Audio::Mixer* mixer = nullptr;
};

// The document World's editor, its operations and what only the window keeps.
struct EditorWindowState final {
    static constexpr bool kInSummary = false;
    std::unique_ptr<Editor> editor;
    OperationTable operations = MakeOperationTable();
    TW::DialogBook<DialogPurpose> dialogs;
    float volume = 0.8F;
    // What the operator reads under the window: what the last call did, or its error.
    std::string status = "Open a WAV or a project from the File menu.";
    // A WAV or project chosen to open (each replaces what is edited) waiting for the answer to the unsaved prompt
    // (imgui_tool_window's CloseGuard).
    std::optional<std::string> pendingOpen;
    // The "save as" was opened for the prompt's Save: its outcome is the prompt's (CloseGuard::SaveDone).
    bool savingForPrompt = false;
    // An open asked for from outside the window's menu (gui::RequestOpen), made next frame as the menu's.
    std::optional<std::string> openRequest;
};

std::string Format(const char* format, const double value) {
    std::array<char, 64> text{};
    std::snprintf(text.data(), text.size(), format, value);
    return text.data();
}

void LogRefused(const std::string_view name, const Shell::ShellFailure& failure) {
    Base::Log(Base::LogLevel::Error, "audio_editor", std::string(name) + ": " + Base::Describe(failure));
}

// The menu's, the buttons' and the dialogs' calls. The operator reads what the operation did, or its error, in the
// window's status; arguments the window cannot write, or a call the shell refuses, are the window's mistake, logged.
// True when the operation was done.
bool Run(EditorWindowState& state, const std::string_view name, const Shell::ShellResult<std::string>& arguments) {
    if (!arguments) {
        LogRefused(name, arguments.error());
        return false;
    }
    const auto called = state.operations.CallText(*state.editor, name, *arguments);
    if (!called) {
        LogRefused(name, called.error());
        return false;
    }
    state.status = *called ? (*called)->text : std::string(name) + " failed: " + Base::Describe(called->error());
    return static_cast<bool>(*called);
}

// The preview: a render that fails is told.
void Play(EditorWindowState& state) {
    if (auto played = state.editor->Play(Time::Now()); !played) {
        state.status = "Cannot render: " + Base::Describe(played.error());
    }
}

Shell::ShellResult<std::string> PathArgument(const std::string_view path) {
    return Shell::ObjectText([&](Json::Writer& writer) {
        writer.Key("path");
        writer.String(path);
    });
}

class Window final {
public:
    Window(Editor& editor, EditorWindowState& state, TW::DialogTags& tags, K::MessageWriter<W::ShowFileDialog>& dialogs,
           K::MessageWriter<W::WindowCloseRequested>& closes)
        : editor_(editor), state_(state), tags_(tags), dialogs_(dialogs), closes_(closes) {}

    void Draw() {
        const ImGuiViewport* viewport = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(viewport->WorkPos);
        ImGui::SetNextWindowSize(viewport->WorkSize);
        constexpr ImGuiWindowFlags kFlags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                                            ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_MenuBar |
                                            ImGuiWindowFlags_NoBringToFrontOnFocus;
        if (ImGui::Begin("Audio Editor", nullptr, kFlags)) {
            DrawMenu();
            DrawSource();
            DrawWaveform();
            DrawEdit();
            DrawPreview();
            DrawExport();
            ImGui::Separator();
            TW::DrawDialogWaiting(state_.dialogs);
            ImGui::TextWrapped("%s", state_.status.c_str());
        }
        ImGui::End();
        // Space plays from the start, unless a text field takes the typing or a popup (the close prompt) is open.
        if (!ImGui::GetIO().WantTextInput && !ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId) &&
            ImGui::IsKeyPressed(ImGuiKey_Space, false)) {
            Play(state_);
        }
    }

private:
    void Ask(const DialogPurpose purpose) { dialogs_.Send(state_.dialogs.Ask(tags_, purpose, editor_.DialogFor(purpose))); }

    void DrawMenu() {
        if (!ImGui::BeginMenuBar()) return;
        if (ImGui::BeginMenu("File")) {
            if (ImGui::MenuItem("Open WAV...")) Ask(DialogPurpose::OpenSource);
            if (ImGui::MenuItem("Open Project...")) Ask(DialogPurpose::OpenProject);
            if (ImGui::MenuItem("Save Project", nullptr, false, !editor_.ProjectPath().empty())) {
                Run(state_, "audio.save_project", PathArgument(editor_.ProjectPath()));
            }
            if (ImGui::MenuItem("Save Project As...")) Ask(DialogPurpose::SaveProject);
            ImGui::Separator();
            // As the window's close button: imgui_tool_window asks first when something is unsaved.
            if (ImGui::MenuItem("Quit")) closes_.Send(W::WindowCloseRequested{});
            ImGui::EndMenu();
        }
        ImGui::EndMenuBar();
    }

    void DrawSource() {
        ImGui::SeparatorText("Source");
        if (ImGui::Button("Open WAV...")) Ask(DialogPurpose::OpenSource);
        ImGui::SameLine();
        const std::string& source = editor_.Project().request.sourcePath;
        ImGui::TextUnformatted(source.empty() ? "(none)" : source.c_str());
        if (!editor_.ProjectPath().empty()) ImGui::Text("Project: %s", editor_.ProjectPath().c_str());
        if (!editor_.Source()) return;
        const DecodedWav& wav = *editor_.Source();
        const double seconds = static_cast<double>(wav.Frames()) / wav.sampleRate;
        ImGui::Text("%u Hz, %u-bit %s, %zu ch, %zu frames (%s s), peak %s", static_cast<unsigned>(wav.sampleRate),
                    static_cast<unsigned>(wav.bits), wav.format == SampleFormat::Float ? "float" : "integer",
                    wav.planes.size(), wav.Frames(), Format("%.3f", seconds).c_str(),
                    Format("%.3f", editor_.SourcePeak()).c_str());
    }

    void DrawWaveform() {
        if (!editor_.Source() || editor_.Source()->Frames() == 0) return;
        const DecodedWav& wav = *editor_.Source();
        const std::size_t frames = wav.Frames();
        const float width = std::max(ImGui::GetContentRegionAvail().x, 64.0F);
        const auto& lanes = editor_.Lanes(static_cast<std::size_t>(width));
        constexpr float kLaneHeight = 110.0F;
        const ImVec2 origin = ImGui::GetCursorScreenPos();
        const float height = kLaneHeight * static_cast<float>(lanes.size());
        ImGui::InvisibleButton("waveform", {width, height},
                               ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
        // Left click sets where the clip starts, right click where it ends.
        const auto frameAt = [&](const float x) {
            const double t = std::clamp(static_cast<double>(x - origin.x) / width, 0.0, 1.0);
            return static_cast<std::uint64_t>(std::llround(t * static_cast<double>(frames)));
        };
        const std::uint64_t start = editor_.TrimStart();
        const std::uint64_t end = editor_.TrimEnd();
        if (ImGui::IsItemHovered()) {
            const float x = ImGui::GetIO().MousePos.x;
            if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                static_cast<void>(editor_.SetTrim(std::min(frameAt(x), end - 1), end));
            }
            if (ImGui::IsMouseClicked(ImGuiMouseButton_Right)) {
                static_cast<void>(editor_.SetTrim(start, std::max(frameAt(x), start + 1)));
            }
        }
        ImDrawList* draw = ImGui::GetWindowDrawList();
        draw->AddRectFilled(origin, {origin.x + width, origin.y + height}, IM_COL32(18, 20, 26, 255));
        const double factor = std::pow(10.0, editor_.Project().request.settings.gainDb / 20.0);
        const auto xOf = [&](const std::uint64_t frame) {
            return origin.x + static_cast<float>(static_cast<double>(frame) / static_cast<double>(frames)) * width;
        };
        for (std::size_t lane = 0; lane < lanes.size(); ++lane) {
            const float top = origin.y + kLaneHeight * static_cast<float>(lane);
            const float middle = top + kLaneHeight * 0.5F;
            const float half = kLaneHeight * 0.45F;
            // Full scale: what passes it is clamped when the clip is quantized.
            draw->AddLine({origin.x, middle - half}, {origin.x + width, middle - half}, IM_COL32(90, 40, 40, 255));
            draw->AddLine({origin.x, middle + half}, {origin.x + width, middle + half}, IM_COL32(90, 40, 40, 255));
            draw->AddLine({origin.x, middle}, {origin.x + width, middle}, IM_COL32(45, 50, 60, 255));
            const std::vector<WaveColumn>& columns = lanes[lane];
            for (std::size_t column = 0; column < columns.size(); ++column) {
                // The waveform shows the gain, so the operator sees where it clips.
                const double high = std::clamp(columns[column].max * factor, -1.05, 1.05);
                const double low = std::clamp(columns[column].min * factor, -1.05, 1.05);
                const float x = origin.x + static_cast<float>(column);
                const bool clips = columns[column].max * factor > 1.0 || columns[column].min * factor < -1.0;
                draw->AddLine({x, middle - static_cast<float>(high) * half},
                              {x, middle - static_cast<float>(low) * half + 1.0F},
                              clips ? IM_COL32(230, 90, 70, 255) : IM_COL32(110, 190, 240, 255));
            }
        }
        // Outside the trim is dimmed.
        draw->AddRectFilled(origin, {xOf(editor_.TrimStart()), origin.y + height}, IM_COL32(0, 0, 0, 150));
        draw->AddRectFilled({xOf(editor_.TrimEnd()), origin.y}, {origin.x + width, origin.y + height},
                            IM_COL32(0, 0, 0, 150));
        draw->AddLine({xOf(editor_.TrimStart()), origin.y}, {xOf(editor_.TrimStart()), origin.y + height},
                      IM_COL32(120, 230, 120, 255), 2.0F);
        draw->AddLine({xOf(editor_.TrimEnd()), origin.y}, {xOf(editor_.TrimEnd()), origin.y + height},
                      IM_COL32(230, 200, 90, 255), 2.0F);
        // The mixer's playhead, for display only (audio Design Invariant 4).
        const Audio::Playhead playhead = editor_.Player().Position();
        if (playhead.status == Audio::Playhead::Status::Playing) {
            const auto frame = editor_.PlayedTrimStart() +
                               static_cast<std::uint64_t>(static_cast<double>(playhead.clipFrame) * wav.sampleRate /
                                                          Audio::kSampleRate);
            draw->AddLine({xOf(frame), origin.y}, {xOf(frame), origin.y + height}, IM_COL32(255, 255, 255, 220));
        }
        ImGui::TextDisabled("Left click: trim start. Right click: trim end.");
    }

    void DrawEdit() {
        ImGui::SeparatorText("Edit");
        if (!editor_.Source() || editor_.Source()->Frames() == 0) {
            ImGui::TextDisabled("Open a WAV to edit it.");
            return;
        }
        const std::uint64_t frames = editor_.Source()->Frames();
        const double rate = editor_.Source()->sampleRate;
        std::uint64_t start = editor_.TrimStart();
        std::uint64_t end = editor_.TrimEnd();
        const std::uint64_t zero = 0;
        const std::uint64_t lastStart = end - 1;
        const std::uint64_t firstEnd = start + 1;
        ImGui::SetNextItemWidth(360.0F);
        const bool startMoved = ImGui::SliderScalar("Trim start (frames)", ImGuiDataType_U64, &start, &zero, &lastStart);
        ImGui::SameLine();
        ImGui::Text("%s s", Format("%.3f", static_cast<double>(start) / rate).c_str());
        ImGui::SetNextItemWidth(360.0F);
        const bool endMoved = ImGui::SliderScalar("Trim end (frames)", ImGuiDataType_U64, &end, &firstEnd, &frames);
        ImGui::SameLine();
        ImGui::Text("%s s", Format("%.3f", static_cast<double>(end) / rate).c_str());
        // A drag sets the trim frame by frame, directly; it only runs while there is a source. The sliders keep the
        // values within the source (a typed value may leave the slider's range), which the Editor requires.
        if (startMoved || endMoved) {
            end = std::clamp<std::uint64_t>(end, 1, frames);
            start = std::min(start, end - 1);
            static_cast<void>(editor_.SetTrim(start, end));
        }
        if (ImGui::Button("Whole source")) {
            Run(state_, "audio.set_trim", Shell::ObjectText([&](Json::Writer& writer) {
                    writer.Key("start");
                    writer.Uint(0);
                    writer.Key("end");
                    writer.Uint(frames);
                }));
        }
        double gain = editor_.Project().request.settings.gainDb;
        const double minDb = kMinGainDb;
        const double maxDb = kMaxGainDb;
        ImGui::SetNextItemWidth(360.0F);
        if (ImGui::SliderScalar("Gain (dB)", ImGuiDataType_Double, &gain, &minDb, &maxDb, "%.2f dB")) {
            static_cast<void>(editor_.SetGain(std::clamp(gain, minDb, maxDb)));
        }
        ImGui::SameLine();
        if (ImGui::Button("0 dB")) Run(state_, "audio.set_gain", std::string(R"({"gain_db":0})"));
        if (editor_.LastSaturated()) {
            ImGui::Text("Last render: %zu samples clamped at full scale", *editor_.LastSaturated());
        }
    }

    void DrawPreview() {
        ImGui::SeparatorText("Preview");
        ImGui::BeginDisabled(!editor_.Source());
        if (ImGui::Button("Play")) Play(state_);
        ImGui::EndDisabled();
        ImGui::SameLine();
        if (ImGui::Button("Stop")) editor_.Stop(Time::Now());
        ImGui::SameLine();
        ImGui::SetNextItemWidth(200.0F);
        if (ImGui::SliderFloat("Preview volume", &state_.volume, 0.0F, 1.0F, "%.2f")) editor_.SetVolume(state_.volume);
        ImGui::SameLine();
        ImGui::TextDisabled("(playback only; the gain changes the output)");
        const Audio::Playhead playhead = editor_.Player().Position();
        switch (playhead.status) {
        case Audio::Playhead::Status::Playing:
            ImGui::Text("Playing %s / %s s",
                        Format("%.3f", static_cast<double>(playhead.clipFrame) / Audio::kSampleRate).c_str(),
                        Format("%.3f", static_cast<double>(editor_.PlayedFrames()) / Audio::kSampleRate).c_str());
            break;
        case Audio::Playhead::Status::Scheduled: ImGui::TextUnformatted("Starting"); break;
        case Audio::Playhead::Status::NotPlaying: ImGui::TextUnformatted("Not playing"); break;
        }
        if (editor_.Player().Problem()) {
            ImGui::TextColored({1.0F, 0.5F, 0.4F, 1.0F}, "%s", editor_.Player().Problem()->c_str());
        }
    }

    void DrawExport() {
        ImGui::SeparatorText("Export");
        const std::string& output = editor_.Project().request.outputPath;
        ImGui::TextUnformatted(output.empty() ? "Output: (none)" : ("Output: " + output).c_str());
        ImGui::BeginDisabled(!editor_.Source());
        if (ImGui::Button("Export...")) Ask(DialogPurpose::Output);
        ImGui::SameLine();
        ImGui::BeginDisabled(output.empty());
        if (ImGui::Button("Export again")) Run(state_, "audio.export", std::string("{}"));
        ImGui::EndDisabled();
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::TextDisabled("Writes the clip; the source is only read. AssetBuilder's import brings it into a game.");
    }

    Editor& editor_;
    EditorWindowState& state_;
    TW::DialogTags& tags_;
    K::MessageWriter<W::ShowFileDialog>& dialogs_;
    K::MessageWriter<W::WindowCloseRequested>& closes_;
};

void OpenPending(EditorWindowState& state) {
    if (!state.pendingOpen) return;
    Run(state, "audio.open", PathArgument(std::exchange(state.pendingOpen, std::nullopt).value()));
}

// Opening replaces what is edited: at once when nothing is unsaved, else after the prompt's answer.
void RequestOpenNow(EditorWindowState& state, TW::CloseGuard& guard, std::string path) {
    state.pendingOpen = std::move(path);
    if (guard.ReplaceRequested()) OpenPending(state);
}

K::SystemResult EditorUi(K::ResMut<EditorWindowState> state, K::MessageReader<W::FileDialogResult> answers,
                         K::MessageWriter<W::ShowFileDialog> dialogs, K::ResMut<TW::DialogTags> tags,
                         K::MessageWriter<W::WindowCloseRequested> closes, K::ResMut<TW::CloseGuard> guard) {
    EditorWindowState& s = state.Get();
    Editor& editor = *s.editor;
    TW::CloseGuard& g = guard.Get();
    g.OfferSave(true);
    g.SetUnsaved(editor.Unsaved());
    for (const W::FileDialogResult* result : answers.Read()) {
        const auto answer = s.dialogs.Take(*result);
        if (!answer) continue;
        if (answer->outcome == W::FileDialogOutcome::Failed) {
            s.status = "The system dialog failed" + (answer->error.empty() ? std::string() : ": " + answer->error);
        }
        const bool forPrompt = answer->purpose == DialogPurpose::SaveProject && std::exchange(s.savingForPrompt, false);
        if (answer->outcome != W::FileDialogOutcome::Chosen) {
            if (forPrompt) g.SaveDone(false);
            continue;
        }
        switch (answer->purpose) {
        case DialogPurpose::OpenSource:
        case DialogPurpose::OpenProject: RequestOpenNow(s, g, answer->path); break;
        case DialogPurpose::SaveProject: {
            const bool saved = Run(s, OperationForDialog(answer->purpose), PathArgument(answer->path));
            if (forPrompt) g.SaveDone(saved);
            break;
        }
        case DialogPurpose::Output: Run(s, OperationForDialog(answer->purpose), PathArgument(answer->path)); break;
        }
    }
    if (s.openRequest) RequestOpenNow(s, g, std::exchange(s.openRequest, std::nullopt).value());
    // The prompt's Save, saved here (through "save as" when the project has no file).
    if (g.TakeSaveRequest()) {
        if (editor.ProjectPath().empty()) {
            s.savingForPrompt = true;
            dialogs.Send(s.dialogs.Ask(tags.Get(), DialogPurpose::SaveProject, editor.DialogFor(DialogPurpose::SaveProject)));
        } else {
            g.SaveDone(Run(s, "audio.save_project", PathArgument(editor.ProjectPath())));
        }
    }
    if (g.TakeReplace()) OpenPending(s);
    editor.Update(Time::Now());
    Window(editor, s, tags.Get(), dialogs, closes).Draw();
    g.SetUnsaved(editor.Unsaved());
    return {};
}

K::SystemOptions InUpdate(std::string name) {
    K::SystemOptions options;
    options.name = std::move(name);
    K::Mount mount;
    mount.schedule = std::string(O::DefaultSchedules::frame);
    mount.stage = std::string(O::DefaultSchedules::update);
    // The close prompt sees this frame's unsaved state.
    mount.before = {TW::ClosePromptSystem{}};
    options.mounts.push_back(std::move(mount));
    return options;
}

void ConfigurePreview(O::ProductSetup& setup) {
    PreviewPort port;
    port.mixer = setup.Buffer().Find<Audio::Mixer>();
    if (port.mixer == nullptr) {
        Base::Log(Base::LogLevel::Info, "audio_editor",
                  "no mixer in the Product (sdl_audio is not carried): the preview is silent");
    } else if (auto submitter = port.mixer->CreateSubmitter(); submitter) {
        port.submitter.emplace(std::move(submitter).value());
    } else {
        setup.Report("NoSubmitter", "the mixer gave no submitter: " + std::string(Audio::ToString(submitter.error().code)) +
                                        ": " + submitter.error().message);
        return;
    }
    setup.Buffer().Create<PreviewPort>(std::move(port));
}

} // namespace

Editor* gui::EditorOf(K::World& world) {
    EditorWindowState* state = world.ResourceMut<EditorWindowState>();
    return state != nullptr ? state->editor.get() : nullptr;
}

void gui::RequestOpen(K::World& world, std::string path) {
    if (EditorWindowState* state = world.ResourceMut<EditorWindowState>()) state->openRequest = std::move(path);
}

O::ProductDescription DescribeEditor(const std::string& file, const bool windowed) {
    TW::ToolProductOptions toolWindow;
    toolWindow.name = "audio_editor";
    toolWindow.title = "GYO Audio Editor";
    toolWindow.size = {1200, 820};
    toolWindow.settingsApplication = "audio_editor";
    toolWindow.closeMessage = "The project has changes that are not saved.";
    if (windowed) {
        toolWindow.documentBackend = {"sdl_window"};
        toolWindow.renderBackend = {"sdl_gpu"};
    }
    toolWindow.documentBuild = [file](O::WorldSetup& setup) {
        K::Registrar& r = setup.Registrar();
        r.Resource<EditorWindowState>({.name = "audio_editor.EditorWindowState"});
        r.AddSystem<&EditorUi>(InUpdate("audio_editor.EditorUi"));
        PreviewPort* port = setup.ProductBuffer().Find<PreviewPort>();
        setup.Prepare([file, port](K::World& w) -> Base::Result<void, O::OrchestrationError> {
            std::optional<Audio::Submitter> submitter;
            Audio::Mixer* mixer = nullptr;
            if (port != nullptr) {
                // A World built again (replaced) finds the submitter taken: its preview is silent.
                submitter = std::exchange(port->submitter, std::nullopt);
                mixer = submitter ? port->mixer : nullptr;
            }
            EditorWindowState state;
            state.editor = std::make_unique<Editor>(PreviewPlayer(std::move(submitter), mixer));
            state.editor->SetVolume(state.volume);
            if (!file.empty()) Run(state, "audio.open", PathArgument(file));
            w.SetResource(std::move(state));
            return {};
        });
    };
    O::ProductDescription description = TW::DescribeToolProduct(toolWindow);
    description.configure = [](O::ProductSetup& setup) { ConfigurePreview(setup); };
    return description;
}

} // namespace audio_editor
