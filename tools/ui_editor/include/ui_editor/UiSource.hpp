#pragma once

#include "ui_editor/Error.hpp"

#include "engine/ui/UiDocument.hpp"
#include "engine/ui/UiTypes.hpp"

#include <concepts>
#include <cstdint>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

// gyo.ui_source, the UI editor's own document (README, "The document"): one gyo.ui document, the ui Module's
// UiDocument, with the font and image files it uses named by path instead of by asset id. The editor owns the outer
// form; the document inside is read, checked and written by the ui Module's codec (UiDocumentCodec) alone. AssetBuilder
// reads it and writes the game's gyo.ui. Nothing here knows a catalog or a game.
namespace ui_editor {

using UiDocument = GYO::Engine::Ui::UiDocument;
using UiElement = GYO::Engine::Ui::UiElement;
using UiCanvas = GYO::Engine::Ui::UiCanvas;

inline constexpr std::string_view kFormat = "gyo.ui_source";
inline constexpr std::uint64_t kVersion = 1;
// The end of a document's name, compared in any case.
inline constexpr std::string_view kDocumentSuffix = ".ui_source.json";

// What a file the editor opens holds, told by its schema member (not by its name).
enum class DocumentKind : std::uint8_t {
    Source = 1, // gyo.ui_source: the editor's document
    GameUi,     // gyo.ui: a game's document, opened as an import
};

struct ReadDocument final {
    UiDocument document;
    DocumentKind kind = DocumentKind::Source;
};

// The codec's refusal as the editor's InvalidDocument: its message, and its cause with where (where followed by the
// JSON pointer of the value refused, the part of it that starts with prefix left out).
[[nodiscard]] Error CodecError(const GYO::Engine::Ui::UiFailure& failure, std::string_view where,
                               std::string_view prefix = {});

// Version 1: an object with exactly schema "gyo.ui_source", version 1 and document, a gyo.ui document the codec reads
// (its paths are text to it). InvalidDocument for anything else: not JSON, another member, another schema or version,
// or the codec's refusal (CodecError at "document"). source names the text in the codec's failures.
[[nodiscard]] Result<UiDocument> ParseUiSource(std::string_view text, std::string_view source = {});

// A gyo.ui_source (ParseUiSource) or a game's gyo.ui (the codec), by the schema member. InvalidDocument for text with
// neither schema, or as the reader of its kind refuses it.
[[nodiscard]] Result<ReadDocument> ParseDocument(std::string_view text, std::string_view source = {});

// The text of version 1: two-space indentation, schema, version and document in that order, the document as the
// codec writes it (fixed member order; its numbers as the codec wrote them), a trailing newline. Read again and
// written, it is the same text. InvalidDocument (CodecError) when the codec does not write the document.
[[nodiscard]] Result<std::string> UiSourceText(const UiDocument& document);

// A path member of a document by what it belongs to, not by where it is (an element's index changes as elements come
// and go): the file of a font alias (document.fonts), or the image file of an image element (texture_asset), named by
// its canvas and its id (the codec keeps element ids unique in a canvas, its lists' templates included). An image
// whose picture is read from a value source has none: it reads the game's asset ids.
struct PathField final {
    enum class Kind : std::uint8_t { Font = 1, Texture };
    Kind kind = Kind::Font;
    std::string alias;   // Font
    std::string canvas;  // Texture: the canvas's id
    std::string element; // Texture: the image element's id
    [[nodiscard]] static PathField OfFont(std::string alias) {
        return {.kind = Kind::Font, .alias = std::move(alias), .canvas = {}, .element = {}};
    }
    [[nodiscard]] static PathField OfTexture(std::string canvas, std::string element) {
        return {.kind = Kind::Texture, .alias = {}, .canvas = std::move(canvas), .element = std::move(element)};
    }
    [[nodiscard]] bool operator==(const PathField&) const = default;
};

namespace detail {

template <class Elements, class Visit>
Result<void> ForEachTexture(Elements& elements, const std::string& canvas, Visit& visit) {
    for (auto& element : elements) {
        if (element.type == GYO::Engine::Ui::UiElementType::Image && !element.textureSource) {
            const std::string where = "canvases." + canvas + "." + element.id + ".texture_asset";
            if (auto done = visit(element.textureAsset, where, PathField::OfTexture(canvas, element.id)); !done) {
                return done;
            }
        }
        if (auto done = ForEachTexture(element.itemTemplate, canvas, visit); !done) return done;
        if (auto done = ForEachTexture(element.children, canvas, visit); !done) return done;
    }
    return {};
}

} // namespace detail

// Every image path of elements and of what is below them (a list's template, then children), in canvas, in the order
// the codec writes them: visit(path, where, field) as ForEachPathField.
template <class Elements, class Visit>
Result<void> ForEachTexturePath(Elements&& elements, const std::string& canvas, Visit&& visit) {
    return detail::ForEachTexture(elements, canvas, visit);
}

// Every path the document names, in the order written (the fonts by alias, then each canvas's images), with where it
// is (fonts.ui, canvases.main.logo.texture_asset) and its PathField (taken before visit, which may change the path):
// visit(path, where, field) returns Result<void>, and the first error stops the walk and is returned. The one list of
// the document's paths; a new path member is added here.
template <class Document, class Visit>
    requires std::same_as<std::remove_const_t<Document>, UiDocument>
Result<void> ForEachPathField(Document& document, Visit&& visit) {
    for (auto& [alias, path] : document.fonts) {
        if (auto done = visit(path, "fonts." + alias, PathField::OfFont(alias)); !done) return done;
    }
    for (auto& canvas : document.canvases) {
        if (auto done = detail::ForEachTexture(canvas.children, canvas.id, visit); !done) return done;
    }
    return {};
}

// Why a member holds a reference kept as written (References.hpp).
enum class BrokenKind : std::uint8_t {
    Unresolved = 1, // a document's path that did not resolve when the document was read
    AssetId,        // an asset id of a game's gyo.ui opened as an import
    NotChosen,      // what a new document's font or a new image holds until the author chooses a file
};

struct BrokenReason final {
    BrokenKind kind = BrokenKind::Unresolved;
    std::string problem; // as told to the author
    [[nodiscard]] bool operator==(const BrokenReason&) const = default;
};

// The path members of a document that hold a reference kept as written because it names no file the author chose
// (References.hpp), each with why: by member, so another member naming the same text is not one.
class BrokenFields final {
public:
    void Add(PathField field, BrokenReason reason);
    // Its reason; null when the member holds no broken reference.
    [[nodiscard]] const BrokenReason* ReasonOf(const PathField& field) const noexcept;
    // The member holds what the author set: no longer a broken reference, whatever its text.
    void Clear(const PathField& field);
    // The images of the canvas: it went.
    void ClearCanvas(std::string_view canvas);
    // The images of the canvas belong to a canvas of another id.
    void RenameCanvas(std::string_view from, const std::string& to);
    [[nodiscard]] bool Empty() const noexcept { return fields_.empty(); }
    [[nodiscard]] bool operator==(const BrokenFields&) const = default;

private:
    std::vector<std::pair<PathField, BrokenReason>> fields_;
};

} // namespace ui_editor
