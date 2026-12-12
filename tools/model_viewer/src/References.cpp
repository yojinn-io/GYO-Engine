#include "model_viewer/References.hpp"

#include "engine/asset/ContentPath.hpp"
#include "engine/io/fs/NativeFileSystem.hpp"
#include "engine/os/Files.hpp"

#include <utility>

namespace model_viewer {
namespace {

namespace Asset = GYO::Engine::Asset;
namespace Base = GYO::Engine::Base;

Error BadReference(std::string message, const std::string_view path) {
    return Error::Make(ErrorCode::InvalidReference, std::move(message), std::string(path));
}

// Every path of the document through convert (ForEachPath); the first error stops it, with where it is.
template <class Convert>
Result<ModelEvents> WithPaths(ModelEvents events, Convert&& convert) {
    auto done = ForEachPath(events, [&](std::string& path, const std::string& where) -> Result<void> {
        auto converted = convert(path);
        if (!converted) return Base::Err(At(where, std::move(converted).error()));
        path = std::move(converted).value();
        return {};
    });
    if (!done) return Base::Err(std::move(done).error());
    return events;
}

} // namespace

Result<std::string> ContentPathOf(const std::string_view contentRoot, const std::string_view file) {
    if (contentRoot.empty()) return Base::Err(BadReference("no content root is set", file));
    auto within = GYO::Engine::IO::FS::NativePathWithin(file, contentRoot);
    if (!within) {
        if (within.error().code == GYO::Engine::IO::IOErrorCode::PathEscapesRoot) {
            return Base::Err(BadReference("not a file under the content root " + std::string(contentRoot), file));
        }
        return Base::Err(BadReference("not a path", Base::CauseDetail(within.error(), file)));
    }
    // The root itself (empty) is not a file either.
    if (!Asset::IsRelativeContentPath(*within)) {
        return Base::Err(BadReference("not a file whose names under the content root are a content path", file));
    }
    return std::move(within).value();
}

std::string FileOf(const std::string_view contentRoot, const std::string_view contentPath) {
    return Asset::JoinContentRoot(contentRoot, contentPath);
}

bool FileExists(const std::string_view contentRoot, const std::string_view contentPath) {
    const auto exists = GYO::Engine::OS::Files::Exists(FileOf(contentRoot, contentPath));
    return exists && *exists;
}

Result<ModelEvents> ResolveReferences(ModelEvents events, const std::string_view documentPath) {
    auto resolved = WithPaths(std::move(events), [&](const std::string& reference) -> Result<std::string> {
        auto path = Asset::ResolveReferencePath(documentPath, reference);
        if (!path) return Base::Err(BadReference("not a reference to a file under the content root", reference));
        return std::move(path).value();
    });
    if (!resolved) return resolved;
    if (auto checked = CheckModelEvents(*resolved); !checked) return Base::Err(std::move(checked).error());
    return resolved;
}

Result<ModelEvents> ReferencesTo(ModelEvents events, const std::string_view documentPath) {
    return WithPaths(std::move(events), [&](const std::string& path) -> Result<std::string> {
        auto reference = Asset::ReferencePathTo(documentPath, path);
        if (!reference) return Base::Err(BadReference("not a content path", path));
        return std::move(reference).value();
    });
}

} // namespace model_viewer
