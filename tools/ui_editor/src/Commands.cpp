#include "ui_editor/Commands.hpp"

#include "ui_editor/References.hpp"
#include "ui_editor/UiSource.hpp"

#include "FileAccess.hpp"

#include <string_view>
#include <utility>

namespace ui_editor {
namespace {

namespace Base = GYO::Engine::Base;

struct OpenedFile final {
    std::string path; // its AbsolutePath
    std::string text;
    DocumentKind kind{};
    UiDocument document; // a gyo.ui_source's paths resolved (absolute host paths, the broken ones as written)
    BrokenFields broken;
};

Result<OpenedFile> Read(const std::string& file) {
    auto path = AbsolutePath(file);
    if (!path) return Base::Err(std::move(path).error());
    OpenedFile opened;
    opened.path = std::move(path).value();
    auto bytes = detail::ReadFile(opened.path);
    if (!bytes) return Base::Err(std::move(bytes).error());
    opened.text.assign(reinterpret_cast<const char*>(bytes->data()), bytes->size());
    auto read = ParseDocument(opened.text, opened.path);
    if (!read) return Base::Err(At(opened.path, std::move(read).error()));
    opened.kind = read->kind;
    if (opened.kind == DocumentKind::GameUi) {
        opened.broken = ImportedReferences(read->document);
        opened.document = std::move(read->document);
    } else {
        ResolvedReferences resolved = ResolveReferences(std::move(read->document), opened.path);
        opened.document = std::move(resolved.document);
        opened.broken = std::move(resolved.broken);
    }
    return opened;
}

std::size_t CountElements(const std::vector<UiElement>& elements) {
    std::size_t count = 0;
    for (const UiElement& element : elements) count += 1 + CountElements(element.itemTemplate) + CountElements(element.children);
    return count;
}

// The broken references and the files not there, a line each.
std::string ReferenceLines(const OpenedFile& opened) {
    std::string out;
    for (const BrokenReference& broken : BrokenReferencesOf(opened.document, opened.broken)) {
        out += "  broken reference " + broken.where + ": " + broken.reference + " (" + broken.problem + ")\n";
    }
    static_cast<void>(ForEachPathField(opened.document, [&](const std::string& path, const std::string& where,
                                                            const PathField& field) -> Result<void> {
        if (opened.broken.ProblemOf(field) == nullptr && !detail::FileExists(path)) {
            out += "  not found " + where + ": " + path + "\n";
        }
        return {};
    }));
    return out;
}

std::string KindText(const OpenedFile& opened) {
    return opened.kind == DocumentKind::GameUi ? "a game's gyo.ui, opened as an import" : "gyo.ui_source";
}

} // namespace

Result<std::string> InfoText(const std::string& path) {
    auto opened = Read(path);
    if (!opened) return Base::Err(std::move(opened).error());
    const UiDocument& document = opened->document;
    std::string out = path + ": " + KindText(*opened) + ", gyo.ui version " + std::to_string(document.version) + ", " +
                      std::to_string(document.canvases.size()) + " canvases\n";
    for (const auto& [alias, font] : document.fonts) {
        out += "  font " + alias + (alias == document.defaultFont ? " (default)" : "") + ": " + font + "\n";
    }
    out += "  " + std::to_string(document.colors.size()) + " colors, " + std::to_string(document.actions.size()) +
           " actions, " + std::to_string(document.bindings.size()) + " bindings\n";
    for (const UiCanvas& canvas : document.canvases) {
        out += "  canvas " + canvas.id + ": " + std::to_string(CountElements(canvas.children)) + " elements, " +
               std::to_string(canvas.focusOrder.size()) + " in focus order\n";
    }
    return out + ReferenceLines(*opened);
}

Result<std::string> ValidateText(const std::string& path) {
    auto opened = Read(path);
    if (!opened) return Base::Err(std::move(opened).error());
    std::string out = path + ": valid (" + KindText(*opened) + ")\n";
    return out + ReferenceLines(*opened);
}

Result<std::string> RoundtripText(const std::string& path) {
    auto opened = Read(path);
    if (!opened) return Base::Err(std::move(opened).error());
    if (opened->kind == DocumentKind::GameUi) {
        return Base::Err(Error::Make(ErrorCode::InvalidDocument,
                                     "a game's gyo.ui is imported and saved as a gyo.ui_source, not written back", path));
    }
    // What the editor writes for it: its paths resolved, then written relative to its folder again.
    auto references = ReferencesTo(opened->document, opened->path, opened->broken);
    if (!references) return Base::Err(At(path, std::move(references).error()));
    auto written = UiSourceText(*references);
    if (!written) return Base::Err(At(path, std::move(written).error()));
    if (*written != opened->text) {
        return Base::Err(Error::Make(ErrorCode::InvalidDocument, "written again, the text differs from this editor's layout",
                                     path));
    }
    return path + ": written again byte for byte the same\n";
}

} // namespace ui_editor
