#include "model_viewer/Commands.hpp"

#include "model_viewer/Files.hpp"
#include "model_viewer/ModelEvents.hpp"
#include "model_viewer/Models.hpp"
#include "model_viewer/References.hpp"

#include "FileAccess.hpp"

#include <string_view>
#include <utility>

namespace model_viewer {
namespace {

namespace Base = GYO::Engine::Base;

struct ReadDocument final {
    std::string contentRoot;
    std::string path; // its content path
    std::string text;
    ModelEvents events;   // as written
    ModelEvents resolved; // the references resolved: content paths

    [[nodiscard]] bool Exists(const std::string& contentPath) const { return FileExists(contentRoot, contentPath); }
};

// The document at file, under contentRoot.
Result<ReadDocument> Read(const std::string& file, const std::string& contentRoot) {
    auto path = ContentPathOf(contentRoot, file);
    if (!path) return Base::Err(std::move(path).error());
    ReadDocument document;
    document.contentRoot = contentRoot;
    document.path = std::move(path).value();
    auto bytes = detail::ReadFile(FileOf(contentRoot, document.path));
    if (!bytes) return Base::Err(std::move(bytes).error());
    document.text.assign(reinterpret_cast<const char*>(bytes->data()), bytes->size());
    auto parsed = ParseModelEvents(document.text);
    if (!parsed) return Base::Err(At(document.path, std::move(parsed).error()));
    document.events = std::move(parsed).value();
    auto resolved = ResolveReferences(document.events, document.path);
    if (!resolved) return Base::Err(At(document.path, std::move(resolved).error()));
    document.resolved = std::move(resolved).value();
    return document;
}

std::string DocumentInfo(const std::string& path, const ReadDocument& document) {
    const ModelEvents& events = document.events;
    std::size_t count = 0;
    for (const ClipEvents& clip : events.clips) count += clip.events.size();
    std::string out = path + ": " + std::to_string(count) + " events in " + std::to_string(events.clips.size()) +
                      " clips, " + std::to_string(events.sounds.size()) + " sounds\n";
    ModelCache models(document.contentRoot);
    for (std::size_t c = 0; c < events.clips.size(); ++c) {
        const ClipEvents& clip = events.clips[c];
        const ClipEvents& resolved = document.resolved.clips[c];
        out += "  " + clip.model + " " + clip.clip + ": " + std::to_string(clip.events.size()) + " events";
        const ModelCache::Entry entry = models.Get(resolved.model);
        if (!entry.model) {
            out += ", model not loaded: " + entry.problem + "\n";
            continue;
        }
        if (auto checked = CheckClipAgainstModel(resolved, *entry.model, "clips[" + std::to_string(c) + "]"); !checked) {
            out += ", refused: " + Base::Describe(checked.error()) + "\n";
        } else {
            out += "\n";
        }
    }
    for (std::size_t s = 0; s < events.sounds.size(); ++s) {
        const NamedSound& named = events.sounds[s];
        out += "  sound " + named.event + ": " + named.sound.sound +
               (document.Exists(document.resolved.sounds[s].sound.sound) ? "\n" : " (not found)\n");
    }
    if (events.previewMesh) {
        out += "  preview mesh: " + *events.previewMesh +
               (document.Exists(*document.resolved.previewMesh) ? "\n" : " (not found)\n");
    }
    return out;
}

} // namespace

Result<std::string> InfoText(const std::string& path, const std::string& contentRoot) {
    switch (ClassifyPath(path)) {
    case PathKind::Model: {
        auto model = LoadModel(path);
        if (!model) return Base::Err(std::move(model).error());
        return path + "\n" + DescribeModel(*model);
    }
    case PathKind::Document: {
        auto document = Read(path, contentRoot);
        if (!document) return Base::Err(std::move(document).error());
        return DocumentInfo(path, *document);
    }
    case PathKind::Unknown: break;
    }
    return Base::Err(Error::Make(ErrorCode::UnknownFileKind,
                                 "neither a document (" + std::string(kDocumentSuffix) + ") nor a model (" +
                                     std::string(kModelSuffix) + ")",
                                 path));
}

Result<std::string> RoundtripText(const std::string& path, const std::string& contentRoot) {
    auto document = Read(path, contentRoot);
    if (!document) return Base::Err(std::move(document).error());
    ModelCache models(contentRoot);
    if (auto checked = CheckAgainstModels(document->resolved, models); !checked) {
        return Base::Err(At(path, std::move(checked).error()));
    }
    // What the viewer writes for it: its paths resolved, then written from where it is (the shortest form).
    auto references = ReferencesTo(document->resolved, document->path);
    if (!references) return Base::Err(At(path, std::move(references).error()));
    auto written = ModelEventsText(*references);
    if (!written) return Base::Err(At(path, std::move(written).error()));
    if (*written != document->text) {
        return Base::Err(Error::Make(ErrorCode::InvalidDocument, "written again, the text differs from this viewer's layout",
                                     path));
    }
    return path + ": written again byte for byte the same\n";
}

} // namespace model_viewer
