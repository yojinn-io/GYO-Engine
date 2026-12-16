#include "ui_editor/References.hpp"

#include "FileAccess.hpp"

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

BrokenReason AssetIdReason() { return {.kind = BrokenKind::AssetId, .problem = std::string(kGameIdProblem)}; }

BrokenReason NotChosenReason() { return {.kind = BrokenKind::NotChosen, .problem = std::string(kNotChosenProblem)}; }

Result<std::string> AbsolutePath(const std::string_view file) {
    auto absolute = FS::AbsoluteNativePath(file);
    if (!absolute) return Base::Err(BadReference("not a path", Base::CauseDetail(absolute.error(), file)));
    return std::move(absolute).value();
}

std::vector<BrokenReference> BrokenReferencesOf(const UiDocument& document, const BrokenFields& broken) {
    std::vector<BrokenReference> told;
    static_cast<void>(ForEachPathField(document, [&](const std::string& reference, const std::string& where,
                                                     const PathField& field) -> Result<void> {
        if (const BrokenReason* reason = broken.ReasonOf(field)) told.push_back({where, reference, reason->kind, reason->problem});
        return {};
    }));
    return told;
}

std::vector<MissingFile> MissingFilesOf(const UiDocument& document, const BrokenFields& broken) {
    std::vector<MissingFile> missing;
    static_cast<void>(ForEachPathField(document, [&](const std::string& path, const std::string& where,
                                                     const PathField& field) -> Result<void> {
        if (broken.ReasonOf(field) == nullptr && !detail::FileExists(path)) missing.push_back({where, path});
        return {};
    }));
    return missing;
}

ResolvedReferences ResolveReferences(UiDocument document, const std::string_view documentPath) {
    ResolvedReferences resolved;
    static_cast<void>(ForEachPathField(document, [&](std::string& reference, const std::string&,
                                                     const PathField& field) -> Result<void> {
        auto path = FS::ResolveNativeReference(documentPath, reference);
        if (path) {
            reference = std::move(path).value();
        } else {
            resolved.broken.Add(field, {.kind = BrokenKind::Unresolved, .problem = Base::Describe(path.error())});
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
        broken.Add(field, AssetIdReason());
        return {};
    }));
    return broken;
}

Result<UiDocument> ReferencesTo(UiDocument document, const std::string_view documentPath, const BrokenFields& broken) {
    auto done = ForEachPathField(document, [&](std::string& path, const std::string& where,
                                               const PathField& field) -> Result<void> {
        if (const BrokenReason* reason = broken.ReasonOf(field)) {
            // As it was. A path that did not resolve where it was read, while it names no file from here: else it would
            // name a file the author never chose. An asset id or a file not chosen yet is the author's to choose.
            if (reason->kind == BrokenKind::Unresolved && FS::ResolveNativeReference(documentPath, path)) {
                return Base::Err(At(where, BadReference("a broken reference (" + reason->problem + ") names a file from here",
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

Result<LoadedDocument> LoadDocument(const std::string_view file) {
    auto path = AbsolutePath(file);
    if (!path) return Base::Err(std::move(path).error());
    LoadedDocument loaded;
    loaded.path = std::move(path).value();
    auto stamp = detail::StampOf(loaded.path);
    if (!stamp) return Base::Err(std::move(stamp).error());
    loaded.stamp = *stamp;
    auto bytes = detail::ReadFile(loaded.path);
    if (!bytes) return Base::Err(std::move(bytes).error());
    loaded.text.assign(reinterpret_cast<const char*>(bytes->data()), bytes->size());
    auto read = ParseDocument(loaded.text, loaded.path);
    if (!read) return Base::Err(At(loaded.path, std::move(read).error()));
    loaded.kind = read->kind;
    if (loaded.kind == DocumentKind::GameUi) {
        loaded.broken = ImportedReferences(read->document);
        loaded.document = std::move(read->document);
    } else {
        ResolvedReferences resolved = ResolveReferences(std::move(read->document), loaded.path);
        loaded.document = std::move(resolved.document);
        loaded.broken = std::move(resolved.broken);
    }
    return loaded;
}

} // namespace ui_editor
