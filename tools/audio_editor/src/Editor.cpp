#include "audio_editor/Editor.hpp"

#include "audio_editor/Conversion.hpp"
#include "audio_editor/Edit.hpp"
#include "audio_editor/SoundExport.hpp"

#include "FileAccess.hpp"

#include "engine/audio/WavLoader.hpp"
#include "engine/base/Error.hpp"

#include <algorithm>
#include <cmath>
#include <string_view>
#include <utility>

namespace audio_editor {
namespace {

namespace Base = GYO::Engine::Base;
namespace Time = GYO::Engine::Time;
namespace Audio = GYO::Engine::Audio;
namespace Window = GYO::Engine::Window;

} // namespace

PathKind ClassifyPath(const std::string_view path) {
    const std::string extension = detail::Extension(path);
    if (extension == "json") return PathKind::Project;
    if (extension == "wav" || extension == "wave") return PathKind::Source;
    return PathKind::Unknown;
}

Editor::Editor(audio_preview::PreviewPlayer player) : player_(std::move(player)) {}

// ---- files

Result<std::string> Editor::Open(const std::string& path) {
    switch (ClassifyPath(path)) {
    case PathKind::Project: return OpenProject(path);
    case PathKind::Source: return OpenSource(path, true);
    case PathKind::Unknown: break;
    }
    return Base::Err(Error::Make(ErrorCode::UnknownFileKind, "not a WAV (.wav, .wave) or a project (.json)", path));
}

Result<std::string> Editor::OpenSource(const std::string& path, const bool resetSettings) {
    Stop(Time::Now());
    project_.request.sourcePath = path;
    source_.reset();
    lanes_.clear();
    // What was last played is of the source before.
    lastSaturated_.reset();
    playedTrimStart_ = 0;
    playedFrames_ = 0;
    auto bytes = detail::ReadFile(path);
    if (!bytes) return Base::Err(std::move(bytes).error());
    auto decoded = DecodeWav(*bytes);
    if (!decoded) return Base::Err(std::move(decoded).error());
    source_ = std::move(decoded).value();
    sourcePeak_ = Peak(*source_);
    if (resetSettings) project_.request.settings = {};
    std::string message = "Opened " + path;
    if (const auto valid = ValidateSettings(project_.request.settings, source_->Frames()); !valid) {
        message += ". The project's trim or gain does not fit this source: " + Base::Describe(valid.error());
    }
    return message;
}

Result<std::string> Editor::OpenProject(const std::string& path) {
    auto loaded = LoadProject(path);
    if (!loaded) return Base::Err(std::move(loaded).error());
    project_ = std::move(loaded->project);
    projectPath_ = path;
    // The project stays as the file has it (opened is saved): what does not fit is told, not changed.
    Saved();
    std::string message = "Opened project " + path + ". ";
    // The source's failure is not the project's: it is told.
    if (auto opened = OpenSource(project_.request.sourcePath, false); opened) {
        message += *opened;
    } else {
        message += "Cannot open the source: " + Base::Describe(opened.error());
    }
    if (loaded->version != kProjectVersion) {
        olderVersion_ = true;
        message += ". A version " + std::to_string(loaded->version) + " project: the clip goes to " +
                   (project_.request.outputPath.empty() ? std::string("no output yet") : project_.request.outputPath) +
                   ", its catalog and id are dropped (AssetBuilder's import registers the clip); saving writes version " +
                   std::to_string(kProjectVersion);
    }
    return message;
}

Result<void> Editor::SaveProjectTo(const std::string& path) {
    if (auto saved = SaveProject(path, project_); !saved) return saved;
    projectPath_ = path;
    Saved();
    return {};
}

Result<ExportReport> Editor::Export() { return ExportSound(project_.request); }

void Editor::SetOutput(std::string path) { project_.request.outputPath = std::move(path); }

// ---- file dialogs

Window::ShowFileDialog Editor::DialogFor(const DialogPurpose purpose) const {
    Window::ShowFileDialog request;
    const Window::FileDialogFilter project{"Audio editor project", {"json"}};
    const Window::FileDialogFilter wav{"WAV", {"wav", "wave"}};
    switch (purpose) {
    case DialogPurpose::OpenSource:
        request.kind = Window::FileDialogKind::OpenFile;
        request.filters = {wav};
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
    case DialogPurpose::Output:
        request.kind = Window::FileDialogKind::SaveFile;
        request.filters = {{"WAV", {Audio::WavLoader::kFormats.begin(), Audio::WavLoader::kFormats.end()}}};
        request.defaultLocation = project_.request.outputPath;
        break;
    }
    return request;
}

// ---- closing

bool Editor::Unsaved() const { return olderVersion_ || !(project_ == saved_); }

void Editor::Saved() {
    saved_ = project_;
    olderVersion_ = false;
}

// ---- editing

Result<void> Editor::SetTrim(const std::uint64_t start, const std::uint64_t end) {
    if (!source_ || source_->Frames() == 0) return Base::Err(Error::Make(ErrorCode::InvalidSettings, "no source to trim"));
    const std::uint64_t frames = source_->Frames();
    if (end < 1 || end > frames || start >= end) {
        return Base::Err(Error::Make(ErrorCode::InvalidSettings, "a trim keeps [start, end) with end in [1, frames]",
                                     std::to_string(start) + ".." + std::to_string(end) + " of " + std::to_string(frames)));
    }
    EditSettings& settings = project_.request.settings;
    settings.trimStart = static_cast<std::size_t>(start);
    settings.trimEnd = end == frames ? std::nullopt : std::optional<std::size_t>(static_cast<std::size_t>(end));
    return {};
}

Result<void> Editor::SetGain(const double gainDb) {
    if (!(gainDb >= kMinGainDb && gainDb <= kMaxGainDb)) {
        return Base::Err(Error::Make(ErrorCode::InvalidSettings, "a gain is in [" + std::to_string(kMinGainDb) + ", " +
                                                                     std::to_string(kMaxGainDb) + "] dB",
                                     std::to_string(gainDb)));
    }
    project_.request.settings.gainDb = gainDb;
    return {};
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

Result<void> Editor::Play(const Time::TimePoint at) {
    if (!source_) return {};
    auto clip = RenderClip(*source_, project_.request.settings, SourceDitherSeed(project_.request.sourcePath));
    if (!clip) return Base::Err(std::move(clip).error());
    lastSaturated_ = clip->saturated;
    playedTrimStart_ = project_.request.settings.trimStart;
    playedFrames_ = clip->Frames();
    auto heard = Audio::Clip::Make(std::move(clip->samples), clip->channels, clip->sampleRate);
    if (!heard) return Base::Err(Error::Make(ErrorCode::UnsupportedFormat, "the clip does not play", Base::Describe(heard.error())));
    player_.Play(std::move(heard).value(), 1.0F, at);
    return {};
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
