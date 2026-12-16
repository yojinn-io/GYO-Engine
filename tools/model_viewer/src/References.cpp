#include "model_viewer/References.hpp"

#include "engine/io/fs/NativeFileSystem.hpp"

#include <algorithm>
#include <utility>

namespace model_viewer {
namespace {

namespace Base = GYO::Engine::Base;
namespace FS = GYO::Engine::IO::FS;

Error BadReference(std::string message, const std::string_view path) {
    return Error::Make(ErrorCode::InvalidReference, std::move(message), std::string(path));
}

} // namespace

Result<std::string> AbsolutePath(const std::string_view file) {
    auto absolute = FS::AbsoluteNativePath(file);
    if (!absolute) return Base::Err(BadReference("not a path", Base::CauseDetail(absolute.error(), file)));
    return std::move(absolute).value();
}

std::vector<BrokenReference> BrokenReferencesOf(const ModelEvents& events, const BrokenFields& broken) {
    std::vector<BrokenReference> told;
    static_cast<void>(ForEachPathField(events, [&](const std::string& reference, const std::string& where,
                                                   const PathField& field) -> Result<void> {
        if (const std::string* problem = broken.ProblemOf(field)) told.push_back({where, reference, *problem});
        return {};
    }));
    return told;
}

Result<ResolvedReferences> ResolveReferences(ModelEvents events, const std::string_view documentPath) {
    ResolvedReferences resolved;
    static_cast<void>(ForEachPathField(events, [&](std::string& reference, const std::string&,
                                                   const PathField& field) -> Result<void> {
        auto path = FS::ResolveNativeReference(documentPath, reference);
        if (path) {
            reference = std::move(path).value();
        } else {
            resolved.broken.Add(field, Base::Describe(path.error()));
        }
        return {};
    }));
    if (auto checked = CheckModelEvents(events); !checked) return Base::Err(std::move(checked).error());
    resolved.events = std::move(events);
    return resolved;
}

Result<ModelEvents> ReferencesTo(ModelEvents events, const std::string_view documentPath,
                                 const BrokenFields& broken) {
    auto done = ForEachPathField(events, [&](std::string& path, const std::string& where, const PathField& field) -> Result<void> {
        if (broken.ProblemOf(field)) {
            // As it was, while it names no file from here: else it would name a file the author never chose.
            if (FS::ResolveNativeReference(documentPath, path)) {
                return Base::Err(At(where, BadReference("a broken reference names a file from here", path)));
            }
            return {};
        }
        auto reference = FS::NativeReferenceTo(path, documentPath);
        if (!reference) {
            return Base::Err(At(where, BadReference("no path from the document's folder",
                                                    Base::CauseDetail(reference.error(), path))));
        }
        path = std::move(reference).value();
        return {};
    });
    if (!done) return Base::Err(std::move(done).error());
    return events;
}

} // namespace model_viewer
