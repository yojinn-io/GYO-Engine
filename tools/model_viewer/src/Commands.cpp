#include "model_viewer/Commands.hpp"

#include "model_viewer/Files.hpp"
#include "model_viewer/ModelEvents.hpp"
#include "model_viewer/Models.hpp"
#include "model_viewer/References.hpp"

#include "FileAccess.hpp"

#include "engine/os/Files.hpp"

#include <string_view>
#include <utility>

namespace model_viewer {
namespace {

namespace Base = GYO::Engine::Base;

struct ReadDocument final {
    std::string text;
    ModelEvents events;   // as written
    ModelEvents absolute; // the references resolved against the file
};

Result<ReadDocument> Read(const std::string& path) {
    auto bytes = detail::ReadFile(path);
    if (!bytes) return Base::Err(std::move(bytes).error());
    ReadDocument document;
    document.text.assign(reinterpret_cast<const char*>(bytes->data()), bytes->size());
    auto parsed = ParseModelEvents(document.text);
    if (!parsed) return Base::Err(At(path, std::move(parsed).error()));
    document.events = std::move(parsed).value();
    auto absolute = ResolveReferences(document.events, path);
    if (!absolute) return Base::Err(At(path, std::move(absolute).error()));
    document.absolute = std::move(absolute).value();
    return document;
}

bool Exists(const std::string& path) {
    const auto exists = GYO::Engine::OS::Files::Exists(path);
    return exists && *exists;
}

std::string DocumentInfo(const std::string& path, const ReadDocument& document) {
    const ModelEvents& events = document.events;
    std::size_t count = 0;
    for (const ClipEvents& clip : events.clips) count += clip.events.size();
    std::string out = path + ": " + std::to_string(count) + " events in " + std::to_string(events.clips.size()) +
                      " clips, " + std::to_string(events.sounds.size()) + " sounds\n";
    ModelCache models;
    for (std::size_t c = 0; c < events.clips.size(); ++c) {
        const ClipEvents& clip = events.clips[c];
        const ClipEvents& resolved = document.absolute.clips[c];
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
               (Exists(document.absolute.sounds[s].sound.sound) ? "\n" : " (not found)\n");
    }
    if (events.previewMesh) {
        out += "  preview mesh: " + *events.previewMesh + (Exists(*document.absolute.previewMesh) ? "\n" : " (not found)\n");
    }
    return out;
}

} // namespace

Result<std::string> InfoText(const std::string& path) {
    switch (ClassifyPath(path)) {
    case PathKind::Model: {
        auto model = LoadModel(path);
        if (!model) return Base::Err(std::move(model).error());
        return path + "\n" + DescribeModel(*model);
    }
    case PathKind::Document: {
        auto document = Read(path);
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

Result<std::string> RoundtripText(const std::string& path) {
    auto document = Read(path);
    if (!document) return Base::Err(std::move(document).error());
    ModelCache models;
    if (auto checked = CheckAgainstModels(document->absolute, models); !checked) {
        return Base::Err(At(path, std::move(checked).error()));
    }
    auto written = ModelEventsText(document->events);
    if (!written) return Base::Err(At(path, std::move(written).error()));
    if (*written != document->text) {
        return Base::Err(Error::Make(ErrorCode::InvalidDocument, "written again, the text differs from this viewer's layout",
                                     path));
    }
    return path + ": written again byte for byte the same\n";
}

} // namespace model_viewer
