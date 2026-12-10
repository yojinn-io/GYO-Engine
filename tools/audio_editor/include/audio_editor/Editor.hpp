#pragma once

#include "audio_editor/PreviewPlayer.hpp"
#include "audio_editor/ProjectFile.hpp"
#include "audio_editor/Wav.hpp"
#include "audio_editor/Waveform.hpp"

#include "engine/time/MonotonicClock.hpp"
#include "engine/window/Window.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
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
    ContentRoot,
};

// The editor's state behind its window, without Dear ImGui: the project, the source it names, the preview, the file
// dialog it waits for and whether it may close. The window draws it and calls these; a test calls them directly.
// Every message for the operator goes to Status().
class Editor final {
public:
    explicit Editor(PreviewPlayer player);

    // ---- files
    // A project or a source by ClassifyPath; another path is refused in Status(). UTF-8.
    void Open(const std::string& path);
    // resetSettings false keeps the project's trim and gain for the source it names.
    void OpenSource(const std::string& path, bool resetSettings);
    void OpenProject(const std::string& path);
    // SaveProject; the project is then the saved one (Unsaved() false).
    void SaveProjectTo(const std::string& path);
    // ExportSound with the project's request.
    void Export();
    // The content root the clip goes into; its content.json's catalogs become Catalogs(). A catalog named that the new
    // root does not list is dropped (a new id then goes to the first one), and Status() says so.
    void SetContentRoot(const std::string& path);
    // The export's catalog (nullopt: the first content.json lists), id and clip path.
    void SetCatalog(std::optional<std::string> catalog);
    void SetId(std::string id);
    void SetPath(std::string path);

    // ---- file dialogs
    // The dialog to send (window's ShowFileDialog) for the purpose, under a tag of its own. Only the latest one's
    // answer counts.
    [[nodiscard]] GYO::Engine::Window::ShowFileDialog Ask(DialogPurpose purpose);
    // Applies the answer to the latest dialog; answers to earlier ones and after StopWaiting are ignored. A Failed
    // answer keeps waiting (window's FileDialogResult: one more may follow for the same tag).
    void Answer(const GYO::Engine::Window::FileDialogResult& result);
    [[nodiscard]] bool Waiting() const noexcept { return dialog_.has_value(); }
    void StopWaiting() noexcept { dialog_.reset(); }

    // ---- closing
    // The project differs from the one last opened or saved (a new editor's is the empty project).
    [[nodiscard]] bool Unsaved() const;
    // Somebody asked to close the window: true to close now; false while the operator is asked about unsaved changes
    // (ClosePending).
    [[nodiscard]] bool RequestClose();
    [[nodiscard]] bool ClosePending() const noexcept { return closePending_; }
    // The operator's answer while ClosePending: true discards the changes and closes, false keeps the window open.
    // Without a pending request it closes nothing.
    [[nodiscard]] bool AnswerClose(bool discard);

    // ---- editing
    // Keeps at least one frame: end in [1, frames], start below end. The whole source is "no end", so a project keeps
    // following its source.
    void SetTrim(std::uint64_t start, std::uint64_t end);
    void SetGain(double gainDb);
    // The trim as it applies to the source: end in [1, frames], start below end, whatever the project file said (0
    // and 0 without a source).
    [[nodiscard]] std::uint64_t TrimStart() const noexcept;
    [[nodiscard]] std::uint64_t TrimEnd() const noexcept;

    // ---- preview
    void Play(GYO::Engine::Time::TimePoint at);
    void Stop(GYO::Engine::Time::TimePoint at);
    void Update(GYO::Engine::Time::TimePoint at);
    void SetVolume(float volume);

    // ---- what the window shows
    [[nodiscard]] const AudioProject& Project() const noexcept { return project_; }
    [[nodiscard]] const std::string& ProjectPath() const noexcept { return projectPath_; }
    [[nodiscard]] const std::optional<DecodedWav>& Source() const noexcept { return source_; }
    [[nodiscard]] double SourcePeak() const noexcept { return sourcePeak_; }
    // The catalogs content.json lists, empty when the content root does not read.
    [[nodiscard]] const std::vector<std::string>& Catalogs() const noexcept { return catalogs_; }
    // One lane per channel, columns wide (kept until the source or the width changes).
    [[nodiscard]] const std::vector<std::vector<WaveColumn>>& Lanes(std::size_t columns);
    [[nodiscard]] const PreviewPlayer& Player() const noexcept { return player_; }
    // The trim start and frames of the clip last played (to place the playhead on the source).
    [[nodiscard]] std::uint64_t PlayedTrimStart() const noexcept { return playedTrimStart_; }
    [[nodiscard]] std::size_t PlayedFrames() const noexcept { return playedFrames_; }
    [[nodiscard]] const std::optional<std::size_t>& LastSaturated() const noexcept { return lastSaturated_; }
    [[nodiscard]] const std::string& Status() const noexcept { return status_; }

private:
    void Saved();
    // Reads the content root's catalogs into Catalogs(); why it does not read, or empty.
    [[nodiscard]] std::string ReadCatalogs();
    // No catalog is named, or Catalogs() lists it.
    [[nodiscard]] bool CatalogListed() const;

    PreviewPlayer player_;
    AudioProject project_;
    AudioProject saved_;
    std::string projectPath_;
    std::optional<DecodedWav> source_;
    double sourcePeak_{};
    std::vector<std::string> catalogs_;
    std::vector<std::vector<WaveColumn>> lanes_;
    std::size_t laneColumns_{};

    std::uint64_t playedTrimStart_{};
    std::size_t playedFrames_{};
    std::optional<std::size_t> lastSaturated_;

    std::uint64_t lastTag_{};
    std::optional<DialogPurpose> dialog_;
    bool closePending_{};
    std::string status_ = "Open a WAV or a project from the File menu.";
};

} // namespace audio_editor
