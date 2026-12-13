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

bool IsBroken(const std::vector<BrokenReference>& broken, const std::string_view path) {
    return std::any_of(broken.begin(), broken.end(), [&](const BrokenReference& b) { return b.reference == path; });
}

Result<ResolvedReferences> ResolveReferences(ModelEvents events, const std::string_view documentPath) {
    ResolvedReferences resolved;
    auto done = ForEachPath(events, [&](std::string& reference, const std::string& where) -> Result<void> {
        auto path = FS::ResolveNativeReference(documentPath, reference);
        if (path) {
            reference = std::move(path).value();
        } else {
            resolved.broken.push_back({where, reference, Base::Describe(path.error())});
        }
        return {};
    });
    if (!done) return Base::Err(std::move(done).error());
    if (auto checked = CheckModelEvents(events); !checked) return Base::Err(std::move(checked).error());
    resolved.events = std::move(events);
    return resolved;
}

Result<ModelEvents> ReferencesTo(ModelEvents events, const std::string_view documentPath,
                                 const std::vector<BrokenReference>& broken) {
    auto done = ForEachPath(events, [&](std::string& path, const std::string& where) -> Result<void> {
        if (IsBroken(broken, path)) return {};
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
