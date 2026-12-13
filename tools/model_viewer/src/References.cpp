#include "model_viewer/References.hpp"

#include "engine/io/fs/NativeFileSystem.hpp"
#include "engine/io/path/PathUtils.hpp"
#include "engine/os/Files.hpp"

#include <utility>

namespace model_viewer {
namespace {

namespace Base = GYO::Engine::Base;
namespace IO = GYO::Engine::IO;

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

// The document's folder as engine/io takes it: "<document>/..", so a document at a root ("/x", "C:/x") has the root
// for its folder on both sides, read and written.
std::string FolderOf(const std::string_view documentPath) { return std::string(documentPath) + "/.."; }

} // namespace

Result<std::string> AbsolutePath(const std::string_view file) {
    if (file.empty()) return Base::Err(BadReference("an empty path", file));
    auto absolute = GYO::Engine::OS::Files::MakeAbsolute(file);
    if (!absolute) return Base::Err(BadReference("not a path", Base::CauseDetail(absolute.error(), file)));
    bool aboveRoot = false; // '..' at the root names the root, as the OS takes it
    return IO::Path::RemoveDotSegments(*absolute, aboveRoot);
}

Result<ModelEvents> ResolveReferences(ModelEvents events, const std::string_view documentPath) {
    const std::string folder = FolderOf(documentPath);
    auto resolved = WithPaths(std::move(events), [&](const std::string& reference) -> Result<std::string> {
        if (GYO::Engine::OS::Files::IsAbsolutePath(reference)) {
            return Base::Err(BadReference("a reference is relative to the document's folder", reference));
        }
        bool aboveRoot = false;
        std::string path = IO::Path::RemoveDotSegments(folder + "/" + reference, aboveRoot);
        if (aboveRoot) return Base::Err(BadReference("a reference above the file system's root", reference));
        return path;
    });
    if (!resolved) return resolved;
    if (auto checked = CheckModelEvents(*resolved); !checked) return Base::Err(std::move(checked).error());
    return resolved;
}

Result<ModelEvents> ReferencesTo(ModelEvents events, const std::string_view documentPath) {
    const std::string folder = FolderOf(documentPath);
    return WithPaths(std::move(events), [&](const std::string& path) -> Result<std::string> {
        auto reference = IO::FS::RelativeNativePath(path, folder);
        if (!reference) {
            return Base::Err(BadReference("no path from the document's folder", Base::CauseDetail(reference.error(), path)));
        }
        return std::move(reference).value();
    });
}

} // namespace model_viewer
