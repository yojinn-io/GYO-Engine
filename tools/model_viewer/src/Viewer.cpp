#include "model_viewer/Viewer.hpp"

#include "model_viewer/Files.hpp"
#include "model_viewer/References.hpp"

#include "FileAccess.hpp"

#include "engine/os/Files.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <span>
#include <utility>

namespace model_viewer {
namespace {

namespace Base = GYO::Engine::Base;
namespace Model = GYO::Engine::Model;
namespace Time = GYO::Engine::Time;
namespace Window = GYO::Engine::Window;

// A sound due this long ago is still joined part way through (a frame or two late); one due longer ago is left out.
constexpr auto kSoundLateness = std::chrono::milliseconds(100);

bool EndsWith(const std::string_view text, const std::string_view suffix) {
    if (text.size() < suffix.size()) return false;
    return std::equal(suffix.begin(), suffix.end(), text.end() - static_cast<std::ptrdiff_t>(suffix.size()),
                      [](const char a, const char b) {
                          return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b));
                      });
}

Error InvalidDocument(std::string message, std::string where = {}) {
    return Error::Make(ErrorCode::InvalidDocument, std::move(message), std::move(where));
}

// The document's paths, each once, in the order written.
std::vector<std::string> PathsOf(const ModelEvents& events) {
    std::vector<std::string> paths;
    const auto add = [&](const std::string& path) {
        if (std::find(paths.begin(), paths.end(), path) == paths.end()) paths.push_back(path);
    };
    if (events.previewMesh) add(*events.previewMesh);
    for (const ClipEvents& clip : events.clips) add(clip.model);
    for (const NamedSound& named : events.sounds) add(named.sound.sound);
    return paths;
}

} // namespace

PathKind ClassifyPath(const std::string_view path) {
    if (EndsWith(path, ".json")) return PathKind::Document;
    if (EndsWith(path, ".fbx")) return PathKind::Model;
    return PathKind::Unknown;
}

const ModelCache::Entry& ModelCache::Get(const std::string& path) {
    if (const auto found = entries_.find(path); found != entries_.end()) return found->second;
    Entry entry;
    if (auto model = LoadModel(path)) {
        entry.model = std::make_shared<const Model::ModelData>(std::move(model).value());
    } else {
        entry.problem = Base::Describe(model.error());
    }
    return entries_.emplace(path, std::move(entry)).first->second;
}

Result<void> CheckAgainstModels(const ModelEvents& events, ModelCache& models) {
    for (std::size_t c = 0; c < events.clips.size(); ++c) {
        const ClipEvents& clip = events.clips[c];
        const ModelCache::Entry& entry = models.Get(clip.model);
        if (!entry.model) continue;
        const std::string where = "clips[" + std::to_string(c) + "]";
        const auto index = entry.model->FindClip(clip.clip);
        if (!index) return Base::Err(InvalidDocument("the model has no clip " + clip.clip, where + ".clip"));
        const double duration = entry.model->clips[*index].duration;
        for (std::size_t e = 0; e < clip.events.size(); ++e) {
            if (clip.events[e].seconds > duration) {
                return Base::Err(InvalidDocument("after the clip's end",
                                                 where + ".events[" + std::to_string(e) + "].seconds"));
            }
        }
    }
    return {};
}

Viewer::Viewer(PreviewSounds sounds) : sounds_(std::move(sounds)) {}

// ---- files

Result<void> Viewer::Open(const std::string& path) {
    switch (ClassifyPath(path)) {
    case PathKind::Document: return OpenDocument(path);
    case PathKind::Model: return OpenModel(path);
    case PathKind::Unknown: break;
    }
    status_ = "Not a document (.json) or a model (.fbx): " + path;
    return Base::Err(Error::Make(ErrorCode::UnknownFileKind, "neither a document nor a model", path));
}

Result<void> Viewer::OpenDocument(const std::string& path) {
    const auto fail = [&](Error error) -> Result<void> {
        status_ = "Not opened: " + Base::Describe(error);
        return Base::Err(std::move(error));
    };
    auto stamp = detail::StampOf(path);
    if (!stamp) return fail(std::move(stamp).error());
    auto bytes = detail::ReadFile(path);
    if (!bytes) return fail(std::move(bytes).error());
    auto parsed = ParseModelEvents(std::string_view(reinterpret_cast<const char*>(bytes->data()), bytes->size()));
    if (!parsed) {
        Error error = std::move(parsed).error();
        error.detail = path + ": " + error.detail;
        return fail(std::move(error));
    }
    auto absolute = ResolveReferences(std::move(parsed).value(), path);
    if (!absolute) return fail(std::move(absolute).error());

    soundPlayback_.Stop(sounds_, Time::MonotonicClock::now());
    sounds_.Clear(Time::MonotonicClock::now());
    models_.Clear();
    history_ = EventHistory(std::move(absolute).value(), true);
    documentPath_ = path;
    stamp_ = *stamp;
    for (const NamedSound& named : Events().sounds) static_cast<void>(sounds_.Load(named.sound.sound));
    status_ = "Opened " + path;
    if (!Events().clips.empty()) {
        const ClipEvents& first = Events().clips.front();
        if (OpenModel(first.model)) {
            if (const auto index = model_->FindClip(first.clip)) SelectClip(*index);
        }
        status_ = "Opened " + path;
    } else {
        ShowClip();
    }
    FindMissing();
    status_ += MissingNote();
    ScheduleChanged();
    return {};
}

Result<void> Viewer::OpenModel(const std::string& path) {
    modelPath_ = path;
    const ModelCache::Entry& entry = models_.Get(path);
    model_ = entry.model;
    clip_.reset();
    clock_ = {};
    crossed_.clear();
    if (!model_) {
        ShowClip();
        status_ = "Model not opened: " + entry.problem;
        return Base::Err(Error::Make(ErrorCode::InvalidModel, "the model does not load", entry.problem));
    }
    if (!model_->clips.empty()) clip_ = 0;
    ShowClip();
    status_ = "Model " + path;
    return {};
}

void Viewer::NewDocument() {
    soundPlayback_.Stop(sounds_, Time::MonotonicClock::now());
    history_ = EventHistory();
    documentPath_.clear();
    stamp_ = {};
    missing_.clear();
    ShowClip();
    ScheduleChanged();
    status_ = "New document";
}

Result<void> Viewer::SaveDocument() {
    if (documentPath_.empty()) {
        status_ = "Not saved: the document has no file yet; use Save As";
        return Base::Err(InvalidDocument("the document has no file yet"));
    }
    auto now = detail::StampOf(documentPath_);
    if (!now) {
        status_ = "Not saved: " + Base::Describe(now.error());
        return Base::Err(std::move(now).error());
    }
    if (*now != stamp_) {
        status_ = "Not saved: " + documentPath_ + " changed on disk since it was opened or saved";
        return Base::Err(Error::Make(ErrorCode::ChangedOnDisk, "the file changed since it was opened or saved",
                                     documentPath_));
    }
    return SaveDocumentAs(documentPath_);
}

Result<void> Viewer::SaveDocumentAs(const std::string& path) {
    const auto fail = [&](Error error) -> Result<void> {
        status_ = "Not saved: " + Base::Describe(error);
        return Base::Err(std::move(error));
    };
    if (auto checked = CheckAgainstModels(Events(), models_); !checked) return fail(std::move(checked).error());
    auto relative = ReferencesTo(Events(), path);
    if (!relative) return fail(std::move(relative).error());
    if (auto checked = CheckModelEvents(*relative); !checked) return fail(std::move(checked).error());
    const std::string text = ModelEventsText(*relative);
    if (text.empty()) return fail(InvalidDocument("a text is not UTF-8"));
    if (auto written = detail::WriteFileReplacing(path, std::as_bytes(std::span(text.data(), text.size())));
        !written) {
        return fail(std::move(written).error());
    }
    auto stamp = detail::StampOf(path);
    if (!stamp) return fail(std::move(stamp).error());
    documentPath_ = path;
    stamp_ = *stamp;
    history_.MarkSaved();
    FindMissing();
    status_ = "Saved " + path + MissingNote();
    return {};
}

// ---- file dialogs

Window::ShowFileDialog Viewer::DialogFor(const DialogPurpose purpose) const {
    Window::ShowFileDialog request;
    const Window::FileDialogFilter document{"Model events", {"json"}};
    const Window::FileDialogFilter model{"FBX model", {"fbx"}};
    switch (purpose) {
    case DialogPurpose::OpenDocument:
        request.kind = Window::FileDialogKind::OpenFile;
        request.filters = {document};
        request.defaultLocation = documentPath_;
        break;
    case DialogPurpose::OpenModel:
        request.kind = Window::FileDialogKind::OpenFile;
        request.filters = {model};
        request.defaultLocation = modelPath_;
        break;
    case DialogPurpose::SaveDocumentAs:
        request.kind = Window::FileDialogKind::SaveFile;
        request.filters = {document};
        request.defaultLocation = documentPath_;
        break;
    case DialogPurpose::PreviewMesh:
        request.kind = Window::FileDialogKind::OpenFile;
        request.filters = {model};
        request.defaultLocation = Events().previewMesh.value_or(modelPath_);
        break;
    case DialogPurpose::Sound:
        request.kind = Window::FileDialogKind::OpenFile;
        request.filters = {{"WAV (48000 Hz PCM16)", {"wav"}}};
        request.defaultLocation = documentPath_;
        break;
    }
    return request;
}

void Viewer::DialogFailed(const std::string& error) {
    status_ = "The system dialog failed" + (error.empty() ? std::string() : ": " + error);
}

// ---- what is shown

void Viewer::SelectClip(const std::optional<std::size_t> clip) {
    if (clip && (!model_ || *clip >= model_->clips.size())) return;
    clip_ = clip;
    clock_.seconds = 0.0;
    clock_.durationSeconds = clip_ ? model_->clips[*clip_].duration : 0.0;
    crossed_.clear();
    ShowClip();
    ScheduleChanged();
}

void Viewer::SetPreviewMesh(std::optional<std::string> path) {
    history_.SetPreviewMesh(std::move(path));
    ShowClip();
    FindMissing();
}

void Viewer::ShowClip() {
    mesh_.reset();
    movedClip_.reset();
    const auto& previewMesh = Events().previewMesh;
    if (!previewMesh || !model_) return;
    const ModelCache::Entry& entry = models_.Get(*previewMesh);
    if (!entry.model) {
        status_ = "Preview mesh not shown: " + entry.problem;
        return;
    }
    if (entry.model == model_) return; // the model itself
    if (const Model::AnimationClip* clip = Clip()) {
        auto moved = MoveClip(*model_, *clip, *entry.model);
        if (!moved) {
            status_ = "Preview mesh not shown: " + Base::Describe(moved.error());
            return;
        }
        movedClip_ = std::move(moved->clip);
    }
    mesh_ = entry.model;
}

const Model::AnimationClip* Viewer::Clip() const noexcept {
    return model_ && clip_ ? &model_->clips[*clip_] : nullptr;
}

const ClipEvents* Viewer::ShownEvents() const noexcept {
    const Model::AnimationClip* clip = Clip();
    return clip ? Events().FindClip(modelPath_, clip->name) : nullptr;
}

const Model::ModelData* Viewer::DrawnModel() const noexcept { return mesh_ ? mesh_.get() : model_.get(); }

const Model::AnimationClip* Viewer::DrawnClip() const noexcept {
    if (mesh_) return movedClip_ ? &*movedClip_ : nullptr;
    return Clip();
}

// ---- editing

Result<void> Viewer::NeedClip() const {
    if (!Clip()) return Base::Err(InvalidDocument("no model and clip are shown"));
    return {};
}

Result<std::size_t> Viewer::AddEvent(std::string name, const double seconds) {
    if (auto shown = NeedClip(); !shown) return Base::Err(std::move(shown).error());
    const std::size_t index = history_.AddEvent(modelPath_, Clip()->name, {.seconds = seconds, .name = std::move(name)});
    FindMissing();
    ScheduleChanged();
    return index;
}

Result<std::size_t> Viewer::MoveEvent(const std::size_t index, const double seconds) {
    if (auto shown = NeedClip(); !shown) return Base::Err(std::move(shown).error());
    const ClipEvents* events = ShownEvents();
    if (!events || index >= events->events.size()) return Base::Err(InvalidDocument("no such event"));
    const std::size_t moved = history_.MoveEvent(modelPath_, Clip()->name, index, seconds);
    ScheduleChanged();
    return moved;
}

Result<void> Viewer::RenameEvent(const std::size_t index, std::string name) {
    if (auto shown = NeedClip(); !shown) return Base::Err(std::move(shown).error());
    const ClipEvents* events = ShownEvents();
    if (!events || index >= events->events.size()) return Base::Err(InvalidDocument("no such event"));
    history_.RenameEvent(modelPath_, Clip()->name, index, std::move(name));
    ScheduleChanged();
    return {};
}

Result<void> Viewer::RemoveEvent(const std::size_t index) {
    if (auto shown = NeedClip(); !shown) return Base::Err(std::move(shown).error());
    const ClipEvents* events = ShownEvents();
    if (!events || index >= events->events.size()) return Base::Err(InvalidDocument("no such event"));
    history_.RemoveEvent(modelPath_, Clip()->name, index);
    FindMissing();
    ScheduleChanged();
    return {};
}

Result<void> Viewer::SetSound(std::string event, EventSound sound) {
    // The rules of one sound, on a document of that sound alone (its path made relative to itself).
    ModelEvents alone;
    alone.sounds.push_back({.event = event, .sound = sound});
    alone.sounds.front().sound.sound = "sound";
    if (auto checked = CheckModelEvents(alone); !checked) {
        status_ = "Sound not set: " + Base::Describe(checked.error());
        return Base::Err(std::move(checked).error());
    }
    const std::string path = sound.sound;
    history_.SetSound(event, std::move(sound));
    if (auto loaded = sounds_.Load(path); !loaded) {
        status_ = "The sound does not play in the preview: " + Base::Describe(loaded.error());
    } else {
        status_ = "Sound of " + event + ": " + path;
    }
    FindMissing();
    ScheduleChanged();
    return {};
}

Result<void> Viewer::RemoveSound(const std::string_view event) {
    if (!Events().FindSound(event)) return Base::Err(InvalidDocument("no sound for the event", std::string(event)));
    history_.RemoveSound(event);
    FindMissing();
    ScheduleChanged();
    return {};
}

bool Viewer::Undo() {
    const bool undone = history_.Undo();
    if (undone) {
        ShowClip();
        FindMissing();
        ScheduleChanged();
    }
    return undone;
}

bool Viewer::Redo() {
    const bool redone = history_.Redo();
    if (redone) {
        ShowClip();
        FindMissing();
        ScheduleChanged();
    }
    return redone;
}

// ---- playback

void Viewer::Play() {
    if (!Clip()) return;
    if (!clock_.loop && clock_.seconds >= clock_.durationSeconds) clock_.seconds = 0.0;
    clock_.playing = true;
}

void Viewer::Pause() { clock_.playing = false; }

void Viewer::Seek(const double clipSeconds) {
    clock_.Seek(clipSeconds);
    crossed_.clear();
}

void Viewer::SetSpeed(const double speed) {
    clock_.speed = speed;
    ScheduleChanged();
}

void Viewer::SetLoop(const bool loop) { clock_.loop = loop; }

void Viewer::Update(const Time::TimePoint now, const double wallSeconds) {
    const double before = clock_.seconds;
    const auto interval = clock_.Advance(wallSeconds);
    crossed_.clear();
    wrapped_ = interval && clock_.loop && clock_.seconds < before;
    if (interval) {
        if (const ClipEvents* events = ShownEvents()) crossed_ = CrossedEvents(*events, *interval, clock_);
    }
    soundPlayback_.Update(sounds_, schedule_, scheduleVersion_,
                          {.playing = clock_.playing,
                           .loop = clock_.loop,
                           .speed = clock_.speed,
                           .seconds = clock_.seconds,
                           .durationSeconds = clock_.durationSeconds,
                           .wrapped = wrapped_},
                          now, kSoundLateness);
}

void Viewer::ScheduleChanged() {
    const ClipEvents* events = ShownEvents();
    schedule_ = events ? ScheduleSounds(Events(), *events, clock_.durationSeconds, clock_.speed)
                       : std::vector<ScheduledSound>{};
    ++scheduleVersion_;
}

void Viewer::FindMissing() {
    missing_.clear();
    for (const std::string& path : PathsOf(Events())) {
        const auto exists = GYO::Engine::OS::Files::Exists(path);
        if (!exists || !*exists) missing_.push_back(path);
    }
}

std::string Viewer::MissingNote() const {
    if (missing_.empty()) return {};
    return " (" + std::to_string(missing_.size()) + " file" + (missing_.size() == 1 ? "" : "s") + " not found)";
}

} // namespace model_viewer
