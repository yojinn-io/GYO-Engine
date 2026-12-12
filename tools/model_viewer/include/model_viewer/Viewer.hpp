#pragma once

#include "model_viewer/Error.hpp"
#include "model_viewer/EventHistory.hpp"
#include "model_viewer/ModelEvents.hpp"
#include "model_viewer/Playback.hpp"
#include "model_viewer/Sounds.hpp"

#include "engine/io/helpers/UserFiles.hpp"
#include "engine/model/ModelData.hpp"
#include "engine/time/MonotonicClock.hpp"
#include "engine/window/Window.hpp"

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace model_viewer {

// What a path given to the viewer is, by its extension in any case: .json a document, .fbx a model.
enum class PathKind : std::uint8_t {
    Unknown,
    Document,
    Model,
};

[[nodiscard]] PathKind ClassifyPath(std::string_view path);

// The models a document names, each loaded once by path (LoadModel); one that does not load is kept as its reason.
class ModelCache final {
public:
    struct Entry final {
        std::shared_ptr<const GYO::Engine::Model::ModelData> model; // null when it did not load
        std::string problem;                                         // why, when it did not
    };
    const Entry& Get(const std::string& path);
    void Clear() noexcept { entries_.clear(); }

private:
    std::map<std::string, Entry, std::less<>> entries_;
};

// The rules a document keeps against the models it names, for the models that load: each clip is one of its model's,
// and each event is within the clip's duration. InvalidDocument naming the first entry that breaks one. A model that
// does not load is not a reason to refuse (the document may be saved before its files are in place). paths: the
// document's references as absolute paths (the Viewer's form).
[[nodiscard]] Result<void> CheckAgainstModels(const ModelEvents& events, ModelCache& models);

// What a file dialog was shown for.
enum class DialogPurpose : std::uint8_t {
    OpenDocument = 1,
    OpenModel,
    SaveDocumentAs,
    PreviewMesh,
    Sound,
};

// The viewer's state behind its window, without Dear ImGui: the document (its references as absolute paths while it
// is edited, relative ones in its file), the model shown and its clip, the preview mesh, playback and the sounds. The
// window draws it and calls these; a test calls them directly. Every message for the operator goes to Status(); what
// can fail also returns its error.
class Viewer final {
public:
    explicit Viewer(PreviewSounds sounds);

    // ---- files
    // A document or a model by ClassifyPath; UnknownFileKind for another path. UTF-8.
    [[nodiscard]] Result<void> Open(const std::string& path);
    // The document is opened once its file reads and parses (ReadFailed, InvalidDocument or InvalidReference
    // otherwise; the document before stays). Files it names that are not there are told in Status() and
    // MissingFiles(), not an error. The model of its first clip is shown.
    [[nodiscard]] Result<void> OpenDocument(const std::string& path);
    // Shows the model (its first clip selected). The model before goes whether this one loads or not.
    [[nodiscard]] Result<void> OpenModel(const std::string& path);
    // An empty document, not saved anywhere.
    void NewDocument();
    // Saves to the document's file: ChangedOnDisk when that file is no longer what was opened or last saved;
    // SaveDocumentAs's errors otherwise. A document never saved has no file: InvalidDocument.
    [[nodiscard]] Result<void> SaveDocument();
    // Writes the document at path with its references relative to path's folder: InvalidReference when one cannot be
    // (another drive), InvalidDocument when the document breaks CheckModelEvents or CheckAgainstModels, WriteFailed.
    // The document's file is then path, and it is saved (Unsaved() false).
    [[nodiscard]] Result<void> SaveDocumentAs(const std::string& path);

    // ---- file dialogs
    [[nodiscard]] GYO::Engine::Window::ShowFileDialog DialogFor(DialogPurpose purpose) const;
    void DialogFailed(const std::string& error);

    // ---- what is shown
    // The clip of the model shown, by index; nullopt shows the rest pose. An index the model has not is ignored.
    void SelectClip(std::optional<std::size_t> clip);
    // The mesh model the clips are shown on (nullopt: none), kept in the document. A mesh that does not load, or a
    // clip that cannot move onto it, is told in Status() and the clip's own model is drawn.
    void SetPreviewMesh(std::optional<std::string> path);

    // ---- editing the clip shown (a model and a clip selected; InvalidDocument otherwise)
    [[nodiscard]] Result<std::size_t> AddEvent(std::string name, double seconds);
    [[nodiscard]] Result<std::size_t> MoveEvent(std::size_t index, double seconds);
    [[nodiscard]] Result<void> RenameEvent(std::size_t index, std::string name);
    [[nodiscard]] Result<void> RemoveEvent(std::size_t index);
    // The sound of an event name (absolute path to the sound file). InvalidDocument for a value the document does not
    // hold (CheckModelEvents' rules of a sound); the sound is loaded for the preview (a file that does not load is
    // told in Status(), not an error).
    [[nodiscard]] Result<void> SetSound(std::string event, EventSound sound);
    [[nodiscard]] Result<void> RemoveSound(std::string_view event);
    bool Undo();
    bool Redo();

    // ---- playback
    void Play();
    void Pause();
    void Seek(double clipSeconds);
    void SetSpeed(double speed);
    void SetLoop(bool loop);
    // Once per frame: moves the clock on by wallSeconds, notes the events crossed and sends the sounds due.
    void Update(GYO::Engine::Time::TimePoint now, double wallSeconds);

    // ---- what the window shows
    [[nodiscard]] const ModelEvents& Events() const noexcept { return history_.Events(); }
    [[nodiscard]] bool Unsaved() const noexcept { return history_.Unsaved(); }
    [[nodiscard]] bool CanUndo() const noexcept { return history_.CanUndo(); }
    [[nodiscard]] bool CanRedo() const noexcept { return history_.CanRedo(); }
    [[nodiscard]] const std::string& DocumentPath() const noexcept { return documentPath_; }
    [[nodiscard]] const std::string& ModelPath() const noexcept { return modelPath_; }
    [[nodiscard]] const GYO::Engine::Model::ModelData* Model() const noexcept { return model_.get(); }
    [[nodiscard]] std::optional<std::size_t> ClipIndex() const noexcept { return clip_; }
    [[nodiscard]] const GYO::Engine::Model::AnimationClip* Clip() const noexcept;
    // The document's events of the clip shown, or null when it has none.
    [[nodiscard]] const ClipEvents* ShownEvents() const noexcept;
    // What the preview draws: the mesh model with the clip moved onto it, or the clip's own model; null without one.
    [[nodiscard]] const GYO::Engine::Model::ModelData* DrawnModel() const noexcept;
    [[nodiscard]] const GYO::Engine::Model::AnimationClip* DrawnClip() const noexcept;
    [[nodiscard]] const PlaybackClock& Clock() const noexcept { return clock_; }
    // The events of the clip shown crossed by the last Update, by index.
    [[nodiscard]] const std::vector<std::size_t>& Crossed() const noexcept { return crossed_; }
    // The files the document names that are not there (absolute paths), as of the last open, save or change.
    [[nodiscard]] const std::vector<std::string>& MissingFiles() const noexcept { return missing_; }
    [[nodiscard]] const std::string& Status() const noexcept { return status_; }

private:
    // Rebuilds what the preview draws for the clip shown (the mesh model and the moved clip).
    void ShowClip();
    void FindMissing();
    [[nodiscard]] std::string MissingNote() const;
    void ScheduleChanged();
    [[nodiscard]] Result<void> NeedClip() const;

    EventHistory history_;
    std::string documentPath_;
    GYO::Engine::IO::Helpers::FileStamp stamp_; // what the document's file was when opened or last saved
    ModelCache models_;

    std::string modelPath_;
    std::shared_ptr<const GYO::Engine::Model::ModelData> model_;
    std::optional<std::size_t> clip_;
    std::shared_ptr<const GYO::Engine::Model::ModelData> mesh_; // the preview mesh, when the clip moved onto it
    std::optional<GYO::Engine::Model::AnimationClip> movedClip_;

    PlaybackClock clock_;
    std::vector<std::size_t> crossed_;
    PreviewSounds sounds_;
    SoundPlayback soundPlayback_;
    std::vector<ScheduledSound> schedule_;
    std::uint64_t scheduleVersion_ = 0;
    bool wrapped_ = false;

    std::vector<std::string> missing_;
    std::string status_ = "Open a document or a model from the File menu.";
};

} // namespace model_viewer
