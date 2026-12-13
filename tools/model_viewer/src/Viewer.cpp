#include "model_viewer/Viewer.hpp"

#include "model_viewer/Files.hpp"
#include "model_viewer/References.hpp"

#include "FileAccess.hpp"

#include "engine/io/fs/NativeFileSystem.hpp"

#include <algorithm>
#include <chrono>
#include <span>
#include <utility>

namespace model_viewer {
namespace {

namespace Base = GYO::Engine::Base;
namespace Model = GYO::Engine::Model;
namespace Time = GYO::Engine::Time;

// How the preview sends its sounds: a little more than a frame ahead; a sound due up to 100 ms before a seek is
// still joined part way through (a frame or two late), one due longer ago is left out.
const SoundTiming kSoundTiming{.horizon = std::chrono::milliseconds(250),
                               .lateness = std::chrono::milliseconds(100),
                               .mostPerUpdate = PreviewMixerConfig().queueCapacity};

Error InvalidDocument(std::string message, std::string where = {}) {
    return Error::Make(ErrorCode::InvalidDocument, std::move(message), std::move(where));
}

// The document's paths, each once, in the order written.
std::vector<std::string> PathsOf(const ModelEvents& events) {
    std::vector<std::string> paths;
    static_cast<void>(ForEachPath(events, [&](const std::string& path, const std::string&) -> Result<void> {
        if (std::find(paths.begin(), paths.end(), path) == paths.end()) paths.push_back(path);
        return {};
    }));
    return paths;
}

} // namespace

Viewer::Viewer(PreviewSounds sounds) : sounds_(std::move(sounds)) {}

// ---- files


void Viewer::ResetDocument(EventHistory history, std::string path, const GYO::Engine::IO::Helpers::FileStamp stamp,
                           std::vector<BrokenReference> broken) {
    soundPlayback_.Stop(sounds_, lastUpdate_);
    sounds_.Clear(lastUpdate_);
    history_ = std::move(history);
    documentPath_ = std::move(path);
    stamp_ = stamp;
    broken_ = std::move(broken);
    models_ = ModelCache(); // the document's models are read anew
}

Result<void> Viewer::Open(const std::string& path) {
    switch (ClassifyPath(path)) {
    case PathKind::Document: return OpenDocument(path);
    case PathKind::Model: return OpenModel(path);
    case PathKind::Unknown: break;
    }
    return Base::Err(Error::Make(ErrorCode::UnknownFileKind, "neither a document nor a model", path));
}

Result<void> Viewer::OpenDocument(const std::string& given) {
    auto path = AbsolutePath(given);
    if (!path) return Base::Err(std::move(path).error());
    const std::string& file = *path;
    auto stamp = detail::StampOf(file);
    if (!stamp) return Base::Err(std::move(stamp).error());
    auto bytes = detail::ReadFile(file);
    if (!bytes) return Base::Err(std::move(bytes).error());
    auto parsed = ParseModelEvents(std::string_view(reinterpret_cast<const char*>(bytes->data()), bytes->size()));
    if (!parsed) return Base::Err(At(*path, std::move(parsed).error()));
    auto resolved = ResolveReferences(std::move(parsed).value(), *path);
    if (!resolved) return Base::Err(At(*path, std::move(resolved).error()));

    ResetDocument(EventHistory(std::move(resolved->events), true), std::move(path).value(), *stamp,
                  std::move(resolved->broken));
    if (!Events().clips.empty()) {
        const ClipEvents& first = Events().clips.front();
        if (!Broken(first.model) && ShowModel(first.model) && model_) {
            if (const auto index = model_->FindClip(first.clip)) SelectClip(*index);
        }
    }
    Refresh();
    return {};
}

Result<void> Viewer::OpenModel(const std::string& given) {
    auto path = AbsolutePath(given);
    if (!path) return Base::Err(std::move(path).error());
    return ShowModel(std::move(path).value());
}

Result<void> Viewer::ShowModel(std::string path) {
    modelPath_ = std::move(path);
    ModelCache::Entry entry = models_.Reload(modelPath_);
    model_ = std::move(entry.model);
    clip_.reset();
    SelectClip(model_ && !model_->clips.empty() ? std::optional<std::size_t>(0) : std::nullopt);
    if (!model_) return Base::Err(Error::Make(ErrorCode::InvalidModel, "the model does not load", entry.problem));
    return {};
}

void Viewer::NewDocument() {
    ResetDocument(EventHistory(), {}, {}, {});
    Refresh();
}

Result<void> Viewer::SaveDocument() {
    if (documentPath_.empty()) return Base::Err(InvalidDocument("the document has no file yet"));
    auto now = detail::StampOf(documentPath_);
    if (!now) return Base::Err(std::move(now).error());
    if (*now != stamp_) {
        return Base::Err(Error::Make(ErrorCode::ChangedOnDisk, "the file changed since it was opened or saved",
                                     documentPath_));
    }
    return WriteDocument(documentPath_);
}

Result<void> Viewer::SaveDocumentAs(const std::string& given) {
    if (!EndsWith(given, kDocumentSuffix)) {
        return Base::Err(InvalidDocument("a document's name ends in " + std::string(kDocumentSuffix), given));
    }
    auto path = AbsolutePath(given);
    if (!path) return Base::Err(std::move(path).error());
    // Its own file, however it is named (engine/io compares the names as the OS resolves them): a save, so what changed
    // on disk is not saved over.
    if (!documentPath_.empty()) {
        if (const auto own = GYO::Engine::IO::FS::IsNativePathWithin(*path, documentPath_); own && *own) {
            return SaveDocument();
        }
    }
    return WriteDocument(std::move(path).value());
}

Result<void> Viewer::WriteDocument(std::string path) {
    std::vector<std::string> unread;
    for (const BrokenReference& broken : broken_) unread.push_back(broken.reference);
    if (auto checked = CheckAgainstModels(Events(), models_, unread); !checked) return Base::Err(std::move(checked).error());
    auto relative = ReferencesTo(Events(), path, broken_);
    if (!relative) return Base::Err(std::move(relative).error());
    if (auto checked = CheckModelEvents(*relative); !checked) return Base::Err(std::move(checked).error());
    auto text = ModelEventsText(*relative);
    if (!text) return Base::Err(std::move(text).error());
    if (auto written = detail::WriteFileReplacing(path, std::as_bytes(std::span(text->data(), text->size()))); !written) {
        return Base::Err(std::move(written).error());
    }
    auto stamp = detail::StampOf(path);
    if (!stamp) return Base::Err(std::move(stamp).error());
    documentPath_ = std::move(path);
    stamp_ = *stamp;
    history_.MarkSaved();
    Refresh();
    return {};
}

// ---- what is shown

void Viewer::SelectClip(const std::optional<std::size_t> clip) {
    if (clip && (!model_ || *clip >= model_->clips.size())) return;
    clip_ = clip;
    clock_.seconds = 0.0;
    clock_.durationSeconds = clip_ ? model_->clips[*clip_].duration : 0.0;
    if (!clip_) clock_.playing = false;
    crossed_.clear();
    Refresh();
}

Result<void> Viewer::SetPreviewMesh(std::optional<std::string> given) {
    std::optional<std::string> path;
    if (given) {
        auto absolute = AbsolutePath(*given);
        if (!absolute) return Base::Err(std::move(absolute).error());
        path = std::move(absolute).value();
        static_cast<void>(models_.Reload(*path));
    }
    history_.SetPreviewMesh(std::move(path));
    Refresh();
    return {};
}

void Viewer::Refresh() {
    previewProblems_.clear();
    ShowClip();
    LoadSounds();
    FindMissing();
    CheckModels();
    ScheduleChanged();
}

void Viewer::ShowClip() {
    mesh_.reset();
    movedClip_.reset();
    const auto& previewMesh = Events().previewMesh;
    if (!previewMesh || !model_ || Broken(*previewMesh)) return;
    const ModelCache::Entry entry = models_.Get(*previewMesh);
    if (!entry.model) {
        if (detail::FileExists(*previewMesh)) previewProblems_.push_back("preview mesh " + *previewMesh + ": " + entry.problem);
        return;
    }
    if (entry.model == model_) return; // the model itself
    if (const Model::AnimationClip* clip = Clip()) {
        auto moved = MoveClip(*model_, *clip, *entry.model);
        if (!moved) {
            previewProblems_.push_back("preview mesh " + *previewMesh + ": " + Base::Describe(moved.error()));
            return;
        }
        movedClip_ = std::move(moved->clip);
    }
    mesh_ = entry.model;
}

void Viewer::LoadSounds() {
    for (const NamedSound& named : Events().sounds) {
        const std::string& path = named.sound.sound;
        if (Broken(path) || sounds_.Loaded(path) || !detail::FileExists(path)) continue;
        if (auto loaded = sounds_.Load(path); !loaded) {
            previewProblems_.push_back("sound " + path + ": " + Base::Describe(loaded.error()));
        }
    }
}

void Viewer::FindMissing() {
    missing_.clear();
    brokenShown_.clear();
    ModelEvents events = Events();
    static_cast<void>(ForEachPath(events, [&](std::string& path, const std::string& where) -> Result<void> {
        if (!Broken(path)) {
            if (!detail::FileExists(path)) missing_.push_back(path);
            return {};
        }
        const auto broken = std::find_if(broken_.begin(), broken_.end(),
                                         [&](const BrokenReference& b) { return b.reference == path; });
        brokenShown_.push_back({where, path, broken->problem});
        return {};
    }));
}

bool Viewer::Broken(const std::string& path) const { return IsBroken(broken_, path); }

void Viewer::CheckModels() {
    problems_ = previewProblems_;
    std::vector<std::string> told;
    for (std::size_t c = 0; c < Events().clips.size(); ++c) {
        const ClipEvents& clip = Events().clips[c];
        if (Broken(clip.model)) continue;
        const ModelCache::Entry entry = models_.Get(clip.model);
        const std::string where = "clips[" + std::to_string(c) + "]";
        if (!entry.model) {
            if (detail::FileExists(clip.model) && std::find(told.begin(), told.end(), clip.model) == told.end()) {
                problems_.push_back("model " + clip.model + ": " + entry.problem);
                told.push_back(clip.model);
            }
            continue;
        }
        if (auto checked = CheckClipAgainstModel(clip, *entry.model, where); !checked) {
            problems_.push_back(Base::Describe(checked.error()));
        }
    }
}

void Viewer::ScheduleChanged() {
    const ClipEvents* events = ShownEvents();
    schedule_.sounds = events ? ScheduleSounds(Events(), *events, clock_.durationSeconds, clock_.speed)
                              : std::vector<ScheduledSound>{};
    ++schedule_.version;
}

const Model::AnimationClip* Viewer::Clip() const noexcept {
    return model_ && clip_ ? &model_->clips[*clip_] : nullptr;
}

const ClipEvents* Viewer::ShownEvents() const noexcept {
    const Model::AnimationClip* clip = Clip();
    return clip ? Events().FindClip(modelPath_, clip->name) : nullptr;
}

std::shared_ptr<const Model::ModelData> Viewer::DrawnModel() const noexcept { return mesh_ ? mesh_ : model_; }

const Model::AnimationClip* Viewer::DrawnClip() const noexcept {
    if (mesh_) return movedClip_ ? &*movedClip_ : nullptr;
    return Clip();
}

// ---- editing

Result<void> Viewer::NeedClip() const {
    if (!Clip()) return Base::Err(InvalidDocument("no model and clip are shown"));
    return {};
}

Result<void> Viewer::NeedEvent(const std::size_t index) const {
    if (auto shown = NeedClip(); !shown) return shown;
    const ClipEvents* events = ShownEvents();
    if (!events || index >= events->events.size()) return Base::Err(InvalidDocument("no such event"));
    return {};
}

Result<void> Viewer::NeedWithinClip(const double seconds, const std::string& where) const {
    if (seconds > Clip()->duration) return Base::Err(InvalidDocument("after the clip's end", where));
    return {};
}

Result<std::size_t> Viewer::AddEvent(std::string name, const double seconds) {
    if (auto shown = NeedClip(); !shown) return Base::Err(std::move(shown).error());
    Event event{.seconds = seconds, .name = std::move(name)};
    if (auto checked = CheckEvent(event, "event"); !checked) return Base::Err(std::move(checked).error());
    if (auto within = NeedWithinClip(seconds, "event.seconds"); !within) return Base::Err(std::move(within).error());
    const std::size_t index = history_.AddEvent(modelPath_, Clip()->name, std::move(event));
    Refresh();
    return index;
}

Result<std::size_t> Viewer::MoveEvent(const std::size_t index, const double seconds) {
    if (auto found = NeedEvent(index); !found) return Base::Err(std::move(found).error());
    if (auto checked = CheckEvent({.seconds = seconds, .name = ShownEvents()->events[index].name}, "event"); !checked) {
        return Base::Err(std::move(checked).error());
    }
    if (auto within = NeedWithinClip(seconds, "event.seconds"); !within) return Base::Err(std::move(within).error());
    const std::size_t moved = history_.MoveEvent(modelPath_, Clip()->name, index, seconds);
    Refresh();
    return moved;
}

Result<void> Viewer::RenameEvent(const std::size_t index, std::string name) {
    if (auto found = NeedEvent(index); !found) return found;
    if (auto checked = CheckEvent({.seconds = ShownEvents()->events[index].seconds, .name = name}, "event"); !checked) {
        return checked;
    }
    history_.RenameEvent(modelPath_, Clip()->name, index, std::move(name));
    Refresh();
    return {};
}

Result<void> Viewer::RemoveEvent(const std::size_t index) {
    if (auto found = NeedEvent(index); !found) return found;
    history_.RemoveEvent(modelPath_, Clip()->name, index);
    Refresh();
    return {};
}

Result<void> Viewer::SetSound(std::string event, EventSound sound) {
    if (auto checked = CheckEventSound(event, sound, "sound"); !checked) return checked;
    if (sound.sound.empty()) return Base::Err(InvalidDocument("no sound file", "sound.sound"));
    auto path = AbsolutePath(sound.sound);
    if (!path) return Base::Err(std::move(path).error());
    sound.sound = std::move(path).value();
    history_.SetSound(event, std::move(sound));
    Refresh();
    return {};
}

Result<void> Viewer::RemoveSound(const std::string_view event) {
    if (!Events().FindSound(event)) return Base::Err(InvalidDocument("no sound for the event", std::string(event)));
    history_.RemoveSound(event);
    Refresh();
    return {};
}

bool Viewer::Undo() {
    if (!history_.Undo()) return false;
    Refresh();
    return true;
}

bool Viewer::Redo() {
    if (!history_.Redo()) return false;
    Refresh();
    return true;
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
    lastUpdate_ = now;
    const auto interval = clock_.Advance(wallSeconds);
    crossed_.clear();
    if (interval) {
        if (const ClipEvents* events = ShownEvents()) crossed_ = CrossedEvents(*events, *interval, clock_);
    }
    soundPlayback_.Update(sounds_, schedule_, clock_, now, kSoundTiming);
}

} // namespace model_viewer
