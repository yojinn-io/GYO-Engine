#include "audio_editor/Editor.hpp"

#include "audio_editor/Conversion.hpp"
#include "audio_editor/Edit.hpp"
#include "audio_editor/SoundExport.hpp"

#include "FileAccess.hpp"

#include "engine/asset/Catalog.hpp"
#include "engine/base/Error.hpp"

#include <algorithm>
#include <cmath>
#include <string_view>
#include <utility>

namespace audio_editor {
namespace {

namespace Base = GYO::Engine::Base;
namespace Time = GYO::Engine::Time;
namespace Window = GYO::Engine::Window;

} // namespace

PathKind ClassifyPath(const std::string_view path) {
    const std::size_t dot = path.rfind('.');
    if (dot == std::string_view::npos) return PathKind::Unknown;
    std::string extension(path.substr(dot + 1));
    for (char& c : extension) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    if (extension == "json") return PathKind::Project;
    if (extension == "wav" || extension == "wave") return PathKind::Source;
    return PathKind::Unknown;
}

Editor::Editor(PreviewPlayer player) : player_(std::move(player)) {}

// ---- files

Result<void> Editor::Open(const std::string& path) {
    switch (ClassifyPath(path)) {
    case PathKind::Project: return OpenProject(path);
    case PathKind::Source: return OpenSource(path, true);
    case PathKind::Unknown: break;
    }
    status_ = "Not a WAV (.wav, .wave) or a project (.json): " + path;
    return Base::Err(Error::Make(ErrorCode::UnknownFileKind, "not a WAV (.wav, .wave) or a project (.json)", path));
}

Result<void> Editor::OpenSource(const std::string& path, const bool resetSettings) {
    Stop(Time::Now());
    project_.request.sourcePath = path;
    source_.reset();
    lanes_.clear();
    // What was last played is of the source before.
    lastSaturated_.reset();
    playedTrimStart_ = 0;
    playedFrames_ = 0;
    auto bytes = detail::ReadFile(path);
    if (!bytes) {
        status_ = "Cannot read the source: " + Base::Describe(bytes.error());
        return Base::Err(std::move(bytes).error());
    }
    auto decoded = DecodeWav(*bytes);
    if (!decoded) {
        status_ = "Not a WAV the editor reads: " + Base::Describe(decoded.error());
        return Base::Err(std::move(decoded).error());
    }
    source_ = std::move(decoded).value();
    sourcePeak_ = Peak(*source_);
    if (resetSettings) project_.request.settings = {};
    status_ = "Opened " + path;
    if (const auto valid = ValidateSettings(project_.request.settings, source_->Frames()); !valid) {
        status_ += ". The project's trim or gain does not fit this source: " + Base::Describe(valid.error());
    }
    return {};
}

Result<void> Editor::OpenProject(const std::string& path) {
    auto loaded = LoadProject(path);
    if (!loaded) {
        status_ = "Cannot open the project: " + Base::Describe(loaded.error());
        return Base::Err(std::move(loaded).error());
    }
    project_ = std::move(loaded).value();
    projectPath_ = path;
    // The project stays as the file has it (opened is saved): what does not fit is told, not changed.
    Saved();
    std::string root;
    if (const auto read = ReadCatalogs(); !read) {
        root = "The content root does not read: " + read.error().detail;
    } else if (!CatalogListed() && !catalogs_.empty()) {
        root = "content.json lists no catalog " + *project_.request.catalog +
               "; export refuses it until another is chosen";
    }
    // OpenSource's message says whether the source opened and the settings fit it; its failure is not the project's.
    static_cast<void>(OpenSource(project_.request.sourcePath, false));
    status_ = "Opened project " + path + ". " + status_ + (root.empty() ? "" : ". " + root);
    return {};
}

Result<void> Editor::SaveProjectTo(const std::string& path) {
    if (auto saved = SaveProject(path, project_); !saved) {
        status_ = "Cannot save the project: " + Base::Describe(saved.error());
        return Base::Err(std::move(saved).error());
    }
    projectPath_ = path;
    Saved();
    status_ = "Saved project " + path;
    return {};
}

Result<ExportReport> Editor::Export() {
    auto report = ExportSound(project_.request);
    if (!report) {
        status_ = "Export failed: " + Base::Describe(report.error());
        return report;
    }
    status_ = std::string(report->added ? "Added " : "Updated ") + project_.request.id + " in " + report->catalog + ": " +
              report->outputPath + ", " + std::to_string(report->frames) + " frames, saturated " +
              std::to_string(report->saturated) + ".";
    if (report->previousPath) {
        status_ += " " + *report->previousPath + " is no longer registered; remove it if nothing else uses it.";
    }
    return report;
}

Result<void> Editor::SetContentRoot(const std::string& path) {
    project_.request.contentRoot = path;
    if (auto read = ReadCatalogs(); !read) {
        status_ = "The content root does not read: " + read.error().detail;
        return read;
    }
    if (!CatalogListed()) {
        status_ = "content.json lists no catalog " + *project_.request.catalog + "; a new id goes to the first one";
        project_.request.catalog.reset();
    }
    return {};
}

void Editor::SetCatalog(std::optional<std::string> catalog) { project_.request.catalog = std::move(catalog); }

void Editor::SetId(std::string id) { project_.request.id = std::move(id); }

void Editor::SetPath(std::string path) { project_.request.path = std::move(path); }

Result<void> Editor::ReadCatalogs() {
    catalogs_.clear();
    const std::string& root = project_.request.contentRoot;
    if (root.empty()) return {};
    auto content = GYO::Engine::Asset::ReadContent(root);
    if (!content) {
        const ErrorCode code = content.error().code == GYO::Engine::Asset::CatalogFailureCode::Unreadable
                                   ? ErrorCode::ReadFailed
                                   : ErrorCode::InvalidCatalog;
        return Base::Err(Error::Make(code, "the content root does not read", Base::Describe(content.error())));
    }
    catalogs_ = content->manifest.catalogs;
    return {};
}

bool Editor::CatalogListed() const {
    const auto& named = project_.request.catalog;
    return !named || std::find(catalogs_.begin(), catalogs_.end(), *named) != catalogs_.end();
}

// ---- file dialogs

Window::ShowFileDialog Editor::DialogFor(const DialogPurpose purpose) const {
    Window::ShowFileDialog request;
    const Window::FileDialogFilter project{"Audio editor project", {"json"}};
    switch (purpose) {
    case DialogPurpose::OpenSource:
        request.kind = Window::FileDialogKind::OpenFile;
        request.filters = {{"WAV", {"wav", "wave"}}};
        request.defaultLocation = project_.request.sourcePath;
        break;
    case DialogPurpose::OpenProject:
        request.kind = Window::FileDialogKind::OpenFile;
        request.filters = {project};
        request.defaultLocation = projectPath_;
        break;
    case DialogPurpose::SaveProject:
        request.kind = Window::FileDialogKind::SaveFile;
        request.filters = {project};
        request.defaultLocation = projectPath_;
        break;
    case DialogPurpose::ContentRoot:
        request.kind = Window::FileDialogKind::OpenFolder;
        request.defaultLocation = project_.request.contentRoot;
        break;
    }
    return request;
}

void Editor::Chose(const DialogPurpose purpose, const std::string& path) {
    // The operator reads the outcome in Status().
    switch (purpose) {
    case DialogPurpose::OpenSource: static_cast<void>(OpenSource(path, true)); break;
    case DialogPurpose::OpenProject: static_cast<void>(OpenProject(path)); break;
    case DialogPurpose::SaveProject: static_cast<void>(SaveProjectTo(path)); break;
    case DialogPurpose::ContentRoot: static_cast<void>(SetContentRoot(path)); break;
    }
}

void Editor::DialogFailed(const std::string& error) {
    status_ = "The system dialog failed" + (error.empty() ? std::string() : ": " + error);
}

// ---- closing

bool Editor::Unsaved() const { return !(project_ == saved_); }

void Editor::Saved() { saved_ = project_; }

// ---- editing

void Editor::SetTrim(std::uint64_t start, std::uint64_t end) {
    if (!source_ || source_->Frames() == 0) return;
    const std::uint64_t frames = source_->Frames();
    end = std::clamp<std::uint64_t>(end, 1, frames);
    start = std::min(start, end - 1);
    EditSettings& settings = project_.request.settings;
    settings.trimStart = static_cast<std::size_t>(start);
    settings.trimEnd = end == frames ? std::nullopt : std::optional<std::size_t>(static_cast<std::size_t>(end));
}

void Editor::SetGain(const double gainDb) {
    project_.request.settings.gainDb = std::clamp(gainDb, kMinGainDb, kMaxGainDb);
}

std::uint64_t Editor::TrimStart() const noexcept {
    const std::uint64_t end = TrimEnd();
    return end == 0 ? 0 : std::min<std::uint64_t>(project_.request.settings.trimStart, end - 1);
}

std::uint64_t Editor::TrimEnd() const noexcept {
    const std::uint64_t frames = source_ ? source_->Frames() : 0;
    if (frames == 0) return 0;
    return std::clamp<std::uint64_t>(project_.request.settings.trimEnd.value_or(frames), 1, frames);
}

// ---- preview

void Editor::Play(const Time::TimePoint at) {
    if (!source_) return;
    auto clip = RenderClip(*source_, project_.request.settings, DitherSeed(project_.request.id));
    if (!clip) {
        status_ = "Cannot render: " + Base::Describe(clip.error());
        return;
    }
    lastSaturated_ = clip->saturated;
    playedTrimStart_ = project_.request.settings.trimStart;
    playedFrames_ = clip->Frames();
    player_.Play(std::move(clip).value(), at);
}

void Editor::Stop(const Time::TimePoint at) { player_.Stop(at); }

void Editor::Update(const Time::TimePoint at) { player_.Update(at); }

void Editor::SetVolume(const float volume) { player_.SetVolume(volume); }

const std::vector<std::vector<WaveColumn>>& Editor::Lanes(const std::size_t columns) {
    if (!source_) {
        lanes_.clear();
        return lanes_;
    }
    if (lanes_.size() != source_->planes.size() || laneColumns_ != columns) {
        lanes_.clear();
        for (const auto& plane : source_->planes) lanes_.push_back(Waveform(plane, columns));
        laneColumns_ = columns;
    }
    return lanes_;
}

} // namespace audio_editor
