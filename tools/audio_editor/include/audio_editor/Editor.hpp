#pragma once

#include "audio_editor/Error.hpp"
#include "audio_editor/PreviewPlayer.hpp"
#include "audio_editor/ProjectFile.hpp"
#include "audio_editor/SoundExport.hpp"
#include "audio_editor/Wav.hpp"
#include "audio_editor/Waveform.hpp"

#include "engine/time/MonotonicClock.hpp"
#include "engine/window/Window.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace audio_editor {

// What a path given to the editor is, by its extension in any case: .json a project, .wav or .wave a source.
enum class PathKind : std::uint8_t {
    Unknown,
    Project,
    Source,
};

[[nodiscard]] PathKind ClassifyPath(std::string_view path);

// What a file dialog was shown for.
enum class DialogPurpose : std::uint8_t {
    OpenSource = 1,
    OpenProject,
    SaveProject,
    Output,
};

// The editor's state behind its window, without Dear ImGui: the project, the source it names, the preview, what each
// file dialog asks for, and whether something is unsaved. The window draws it and calls these; a test calls them
// directly. What can fail returns its error and changes no message: Status() is the message the caller last set
// (the window sets each operation's reply or error).
class Editor final {
public:
    explicit Editor(PreviewPlayer player);

    // ---- files
    // A project or a source by ClassifyPath; UnknownFileKind for another path. UTF-8. The message says what opened.
    [[nodiscard]] Result<std::string> Open(const std::string& path);
    // resetSettings false keeps the project's trim and gain for the source it names. The project names the source
    // whether it opens or not; ReadFailed, InvalidWav or UnsupportedFormat when it does not. Trim and gain that do not
    // fit the source are kept and told in the message, not an error.
    [[nodiscard]] Result<std::string> OpenSource(const std::string& path, bool resetSettings);
    // The project is opened once its file loads (LoadProject's ReadFailed or InvalidProject otherwise); a source it
    // names that does not open is told in the message, not an error. A version 2 file is read as version 3 and is
    // unsaved until it is saved (the message says what was dropped).
    [[nodiscard]] Result<std::string> OpenProject(const std::string& path);
    // SaveProject; the project is then the saved one (Unsaved() false).
    [[nodiscard]] Result<void> SaveProjectTo(const std::string& path);
    // ExportSound with the project's request.
    [[nodiscard]] Result<ExportReport> Export();
    // The file the clip is written to.
    void SetOutput(std::string path);

    // ---- file dialogs
    // The dialog to show for the purpose (window's ShowFileDialog, without its tag: the window's DialogBook gives it
    // one, imgui_tool_window's Dialogs.hpp).
    [[nodiscard]] GYO::Engine::Window::ShowFileDialog DialogFor(DialogPurpose purpose) const;

    // ---- closing
    // The project differs from the one last opened or saved, or was read from an older version (a new editor's is the
    // empty project): the window asks before it closes (imgui_tool_window's CloseGuard).
    [[nodiscard]] bool Unsaved() const;

    // ---- editing
    // Keeps the source's frames [start, end): end in [1, frames], start below end; anything else is InvalidSettings,
    // as is no source (nothing to trim). The whole source is "no end", so a project keeps following its source.
    [[nodiscard]] Result<void> SetTrim(std::uint64_t start, std::uint64_t end);
    // A gain in [kMinGainDb, kMaxGainDb]; anything else is InvalidSettings.
    [[nodiscard]] Result<void> SetGain(double gainDb);
    // The trim as it applies to the source: end in [1, frames], start below end, whatever the project file said (0
    // and 0 without a source).
    [[nodiscard]] std::uint64_t TrimStart() const noexcept;
    [[nodiscard]] std::uint64_t TrimEnd() const noexcept;

    // ---- preview
    // Renders the clip export would write and plays it; without a source nothing plays. The render's error otherwise.
    [[nodiscard]] Result<void> Play(GYO::Engine::Time::TimePoint at);
    void Stop(GYO::Engine::Time::TimePoint at);
    void Update(GYO::Engine::Time::TimePoint at);
    void SetVolume(float volume);

    // ---- what the window shows
    [[nodiscard]] const AudioProject& Project() const noexcept { return project_; }
    [[nodiscard]] const std::string& ProjectPath() const noexcept { return projectPath_; }
    [[nodiscard]] const std::optional<DecodedWav>& Source() const noexcept { return source_; }
    [[nodiscard]] double SourcePeak() const noexcept { return sourcePeak_; }
    // One lane per channel, columns wide (kept until the source or the width changes).
    [[nodiscard]] const std::vector<std::vector<WaveColumn>>& Lanes(std::size_t columns);
    [[nodiscard]] const PreviewPlayer& Player() const noexcept { return player_; }
    // The trim start and frames of the clip last played (to place the playhead on the source).
    [[nodiscard]] std::uint64_t PlayedTrimStart() const noexcept { return playedTrimStart_; }
    [[nodiscard]] std::size_t PlayedFrames() const noexcept { return playedFrames_; }
    [[nodiscard]] const std::optional<std::size_t>& LastSaturated() const noexcept { return lastSaturated_; }
    // The message for the operator, as the caller last set it.
    [[nodiscard]] const std::string& Status() const noexcept { return status_; }
    void SetStatus(std::string status) { status_ = std::move(status); }

private:
    void Saved();

    PreviewPlayer player_;
    AudioProject project_;
    AudioProject saved_;
    bool olderVersion_{}; // the project was read from an older version and not saved since
    std::string projectPath_;
    std::optional<DecodedWav> source_;
    double sourcePeak_{};
    std::vector<std::vector<WaveColumn>> lanes_;
    std::size_t laneColumns_{};

    std::uint64_t playedTrimStart_{};
    std::size_t playedFrames_{};
    std::optional<std::size_t> lastSaturated_;

    std::string status_ = "Open a WAV or a project from the File menu.";
};

} // namespace audio_editor
