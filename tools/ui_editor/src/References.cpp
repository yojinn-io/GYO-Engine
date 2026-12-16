#include "ui_editor/References.hpp"

#include "engine/io/fs/NativeFileSystem.hpp"

#include <utility>

namespace ui_editor {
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

std::vector<BrokenReference> BrokenReferencesOf(const UiDocument& document, const BrokenFields& broken) {
    std::vector<BrokenReference> told;
    static_cast<void>(ForEachPathField(document, [&](const std::string& reference, const std::string& where,
                                                     const PathField& field) -> Result<void> {
        if (const std::string* problem = broken.ProblemOf(field)) told.push_back({where, reference, *problem});
        return {};
    }));
    return told;
}

ResolvedReferences ResolveReferences(UiDocument document, const std::string_view documentPath) {
    ResolvedReferences resolved;
    static_cast<void>(ForEachPathField(document, [&](std::string& reference, const std::string&,
                                                     const PathField& field) -> Result<void> {
        auto path = FS::ResolveNativeReference(documentPath, reference);
        if (path) {
            reference = std::move(path).value();
        } else {
            resolved.broken.Add(field, Base::Describe(path.error()));
        }
        return {};
    }));
    resolved.document = std::move(document);
    return resolved;
}

BrokenFields ImportedReferences(const UiDocument& document) {
    BrokenFields broken;
    static_cast<void>(ForEachPathField(document, [&](const std::string&, const std::string&,
                                                     const PathField& field) -> Result<void> {
        broken.Add(field, std::string(kGameIdProblem));
        return {};
    }));
    return broken;
}

Result<UiDocument> ReferencesTo(UiDocument document, const std::string_view documentPath, const BrokenFields& broken) {
    auto done = ForEachPathField(document, [&](std::string& path, const std::string& where,
                                               const PathField& field) -> Result<void> {
        if (const std::string* problem = broken.ProblemOf(field)) {
            // As it was, while it names no file from here: else it would name a file the author never chose.
            if (FS::ResolveNativeReference(documentPath, path)) {
                return Base::Err(At(where, BadReference("a broken reference (" + *problem + ") names a file from here",
                                                        path)));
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
    return document;
}

} // namespace ui_editor
