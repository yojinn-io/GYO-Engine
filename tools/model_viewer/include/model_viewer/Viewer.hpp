#pragma once

#include "model_viewer/Error.hpp"
#include "model_viewer/EventHistory.hpp"
#include "model_viewer/Models.hpp"
#include "model_viewer/References.hpp"
#include "model_viewer/ModelEvents.hpp"
#include "model_viewer/Playback.hpp"
#include "model_viewer/Sounds.hpp"

#include "engine/io/helpers/UserFiles.hpp"
#include "engine/model/ModelData.hpp"
#include "engine/time/MonotonicClock.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace model_viewer {

// The viewer's state behind its window, without Dear ImGui: the document (its paths as absolute host paths while it is
// edited, references relative to its folder in its file), the model shown and its clip, the preview mesh,
// playback and the sounds. The window draws it and calls it through the operations (Operations.hpp); a test calls it
// directly. What fails returns its error; what the preview cannot show, and why, is kept in Problems() and
// MissingFiles(), recomputed after every change (Refresh). A file given is a host path (UTF-8), held as its
// AbsolutePath, so one file is one path however it was named and wherever the current directory is later.
class Viewer final {
public:
    explicit Viewer(PreviewSounds sounds);

    // ---- files
    // A document or a model by ClassifyPath; UnknownFileKind for another path. UTF-8.
    [[nodiscard]] Result<void> Open(const std::string& path);
    // The document is opened once its file reads and parses (ReadFailed, InvalidDocument or InvalidReference
    // otherwise; the document before stays). Its models are read anew. Files it names that are not there are in
    // MissingFiles(), and a clip that does not fit its model in Problems(): not errors, so the author can put them
    // right. A reference that names no file from the document's folder is kept as written in BrokenReferences(): the
    // document still opens, and the file is not read. The model of its first clip is shown, with that clip.
    [[nodiscard]] Result<void> OpenDocument(const std::string& path);
    // Shows the model, read anew, with its first clip (the rest pose when it has none); the loop and speed stay. The
    // model before goes whether this one loads or not (InvalidModel).
    [[nodiscard]] Result<void> OpenModel(const std::string& path);
    // An empty document, not saved anywhere; the model shown stays.
    void NewDocument();
    // Saves to the document's file: ChangedOnDisk when that file is no longer what was opened or last saved;
    // SaveDocumentAs's errors otherwise. A document never saved has no file: InvalidDocument.
    [[nodiscard]] Result<void> SaveDocument();
    // Writes the document at path (its name ending in kDocumentSuffix; InvalidDocument otherwise) with its references
    // relative to it (ReferencesTo: InvalidReference when they cannot be): InvalidDocument when the document breaks
    // CheckModelEvents or CheckAgainstModels, WriteFailed. The document's own file, however path names it, is
    // SaveDocument (ChangedOnDisk included). The document's file is then path, and it is saved (Unsaved() false).
    [[nodiscard]] Result<void> SaveDocumentAs(const std::string& path);

    // ---- what is shown
    // The clip of the model shown, by index; nullopt shows the rest pose (and stops playing). An index the model has
    // not is ignored.
    void SelectClip(std::optional<std::size_t> clip);
    // The mesh model the clips are shown on (nullopt: none), kept in the document and read anew. A mesh that does not
    // load, or a clip that cannot move onto it, is in Problems() and the clip's own model is drawn.
    [[nodiscard]] Result<void> SetPreviewMesh(std::optional<std::string> path);

    // ---- editing the clip shown (a model and a clip selected; InvalidDocument otherwise). Each value is checked when
    // it is given, as the save checks it: CheckEvent, within the clip's duration, CheckEventSound.
    [[nodiscard]] Result<std::size_t> AddEvent(std::string name, double seconds);
    [[nodiscard]] Result<std::size_t> MoveEvent(std::size_t index, double seconds);
    [[nodiscard]] Result<void> RenameEvent(std::size_t index, std::string name);
    [[nodiscard]] Result<void> RemoveEvent(std::size_t index);
    // The sound of an event name; the sound file is loaded for the preview (one that does not load is in Problems()).
    // No step when the sound does not change.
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
    // Absolute host paths; empty when there is none.
    [[nodiscard]] const std::string& DocumentPath() const noexcept { return documentPath_; }
    [[nodiscard]] const std::string& ModelPath() const noexcept { return modelPath_; }
    // Shared: a holder keeps the model it was given, whatever the viewer shows next.
    [[nodiscard]] std::shared_ptr<const GYO::Engine::Model::ModelData> Model() const noexcept { return model_; }
    [[nodiscard]] std::optional<std::size_t> ClipIndex() const noexcept { return clip_; }
    [[nodiscard]] const GYO::Engine::Model::AnimationClip* Clip() const noexcept;
    // The document's events of the clip shown, or null when it has none.
    [[nodiscard]] const ClipEvents* ShownEvents() const noexcept;
    // What the preview draws: the mesh model with the clip moved onto it, or the clip's own model; null without one.
    [[nodiscard]] std::shared_ptr<const GYO::Engine::Model::ModelData> DrawnModel() const noexcept;
    [[nodiscard]] const GYO::Engine::Model::AnimationClip* DrawnClip() const noexcept;
    [[nodiscard]] const PlaybackClock& Clock() const noexcept { return clock_; }
    // The events of the clip shown crossed by the last Update, by index.
    [[nodiscard]] const std::vector<std::size_t>& Crossed() const noexcept { return crossed_; }
    // The files the document names that are not there.
    [[nodiscard]] const std::vector<std::string>& MissingFiles() const noexcept { return missing_; }
    // The references of the document opened that name no file, as long as the document still has them (chosen again,
    // a path is no longer one): kept as written, written back as written, and not read.
    [[nodiscard]] const std::vector<BrokenReference>& BrokenReferences() const noexcept { return brokenShown_; }
    // What does not fit, one line each: a clip against its model (CheckAgainstModels), a model or sound that is there
    // but does not load, a preview mesh the clip cannot move onto.
    [[nodiscard]] const std::vector<std::string>& Problems() const noexcept { return problems_; }

private:
    // After anything the derived state reads changed (the document, the model or clip shown, the speed): what the
    // preview draws, the sounds loaded and scheduled, the files missing and the problems.
    void Refresh();
    // OpenModel by AbsolutePath.
    [[nodiscard]] Result<void> ShowModel(std::string path);
    // SaveDocumentAs by AbsolutePath.
    [[nodiscard]] Result<void> WriteDocument(std::string path);
    // The document replaced: playback and sounds stopped and let go, its models to be read anew.
    void ResetDocument(EventHistory history, std::string path, GYO::Engine::IO::Helpers::FileStamp stamp,
                       std::vector<BrokenReference> broken);
    // Whether path is a broken reference of the document (not to be read).
    [[nodiscard]] bool Broken(const std::string& path) const;
    void ShowClip();
    void LoadSounds();
    void FindMissing();
    void CheckModels();
    void ScheduleChanged();
    [[nodiscard]] Result<void> NeedClip() const;
    [[nodiscard]] Result<void> NeedEvent(std::size_t index) const;
    [[nodiscard]] Result<void> NeedWithinClip(double seconds, const std::string& where) const;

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
    SoundSchedule schedule_;
    GYO::Engine::Time::TimePoint lastUpdate_{}; // the time of the last Update; sounds are stopped at it

    std::vector<BrokenReference> broken_;      // as the document opened had them
    std::vector<BrokenReference> brokenShown_; // those the document still has
    std::vector<std::string> missing_;
    std::vector<std::string> previewProblems_; // ShowClip's and LoadSounds'
    std::vector<std::string> problems_;
};

} // namespace model_viewer
