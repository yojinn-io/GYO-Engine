#include "ui_editor/Commands.hpp"

#include "ui_editor/References.hpp"
#include "ui_editor/UiSource.hpp"

#include <string_view>
#include <utility>

namespace ui_editor {
namespace {

namespace Base = GYO::Engine::Base;

std::size_t CountElements(const std::vector<UiElement>& elements) {
    std::size_t count = 0;
    for (const UiElement& element : elements) count += 1 + CountElements(element.itemTemplate) + CountElements(element.children);
    return count;
}

// The broken references and the files not there, a line each.
std::string ReferenceLines(const LoadedDocument& opened) {
    std::string out;
    for (const BrokenReference& broken : BrokenReferencesOf(opened.document, opened.broken)) {
        out += "  broken reference " + broken.where + ": " + broken.reference + " (" + broken.problem + ")\n";
    }
    for (const MissingFile& missing : MissingFilesOf(opened.document, opened.broken)) {
        out += "  not found " + missing.where + ": " + missing.path + "\n";
    }
    return out;
}

std::string KindText(const LoadedDocument& opened) {
    return opened.kind == DocumentKind::GameUi ? "a game's gyo.ui, opened as an import" : "gyo.ui_source";
}

} // namespace

Result<std::string> InfoText(const std::string& path) {
    auto opened = LoadDocument(path);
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
    auto opened = LoadDocument(path);
    if (!opened) return Base::Err(std::move(opened).error());
    std::string out = path + ": valid (" + KindText(*opened) + ")\n";
    return out + ReferenceLines(*opened);
}

Result<std::string> RoundtripText(const std::string& path) {
    auto opened = LoadDocument(path);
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
