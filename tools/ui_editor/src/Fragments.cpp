#include "ui_editor/Fragments.hpp"

#include "engine/base/Assert.hpp"
#include "engine/json/Document.hpp"
#include "engine/json/Writer.hpp"
#include "engine/ui/UiDocumentCodec.hpp"

#include <algorithm>
#include <initializer_list>
#include <optional>
#include <utility>
#include <vector>

namespace ui_editor {
namespace {

namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;
namespace Ui = GYO::Engine::Ui;

// Where a part sits in the document it is put in: the first canvas, and the first element of that canvas.
constexpr std::string_view kCanvasAt = "/canvases/0";
constexpr std::string_view kElementAt = "/canvases/0/children/0";
// The id of the canvas a document of declarations alone has (a document has at least one canvas).
constexpr std::string_view kShellCanvas = "shell";

Error InvalidValue(std::string message, std::string where = {}) {
    return Error::Make(ErrorCode::InvalidValue, std::move(message), std::move(where));
}

// A colour every canvas of a document of the document's declarations can have as its backdrop.
std::string ShellBackdrop(const UiDocument& document) {
    return document.colors.empty() ? std::string() : document.colors.begin()->first;
}

// The document's declarations at version, with canvases.
UiDocument WithCanvases(const UiDocument& document, const std::uint32_t version, std::vector<UiCanvas> canvases) {
    UiDocument wrapper;
    wrapper.version = version;
    wrapper.designCanvas = document.designCanvas;
    wrapper.fonts = document.fonts;
    wrapper.defaultFont = document.defaultFont;
    wrapper.colors = document.colors;
    wrapper.actions = document.actions;
    wrapper.bindings = document.bindings;
    wrapper.canvases = std::move(canvases);
    return wrapper;
}

UiCanvas ShellCanvas(const UiDocument& document) {
    UiCanvas canvas;
    canvas.id = std::string(kShellCanvas);
    canvas.backdropColor = ShellBackdrop(document);
    return canvas;
}

// The wrapper as the codec writes it, read back as JSON. CodecError at where (prefix left out) when it is not written.
Result<Json::Document> Written(const UiDocument& wrapper, const std::string_view where, const std::string_view prefix) {
    auto text = Ui::UiDocumentCodec::Serialize(wrapper);
    if (!text) return Base::Err(CodecError(text.error(), where, prefix));
    auto parsed = Json::Parse(*text);
    GYO_ASSERT(parsed.has_value()); // the codec writes JSON
    return std::move(parsed).value();
}

// A member of an object the codec wrote (it writes the members named here).
Json::Value MemberOf(const Json::Value value, const std::string_view name) {
    const auto object = value.AsObject();
    GYO_ASSERT(object.has_value());
    const auto member = object->Find(name);
    GYO_ASSERT(member.has_value());
    return *member;
}

Json::Value FirstOf(const Json::Value value) {
    const auto array = value.AsArray();
    GYO_ASSERT(array.has_value() && array->Size() > 0);
    return *array->begin();
}

// A part's text: an object (InvalidValue otherwise) without the members refused (InvalidValue naming the first one).
Result<Json::Document> PartObject(const std::string_view text, std::initializer_list<std::string_view> refused,
                                  const std::string_view why) {
    auto parsed = Json::Parse(text);
    if (!parsed) return Base::Err(InvalidValue("not JSON", Base::Describe(parsed.error())));
    const auto object = parsed->Root().AsObject();
    if (!object) return Base::Err(InvalidValue("not a JSON object"));
    for (const std::string_view name : refused) {
        if (object->Find(name)) return Base::Err(InvalidValue(std::string(why), std::string(name)));
    }
    return std::move(parsed).value();
}

// value written alone with two-space indentation, and a trailing newline.
Result<std::string> Indented(const Json::Value value, const std::initializer_list<std::string_view> leftOut = {}) {
    std::string text;
    Json::Writer writer(text, {.indent = 2});
    const auto object = value.AsObject();
    GYO_ASSERT(object.has_value());
    writer.BeginObject();
    for (const Json::Member member : *object) {
        if (std::find(leftOut.begin(), leftOut.end(), member.key) != leftOut.end()) continue;
        writer.Key(member.key);
        WriteValue(writer, member.value);
    }
    writer.EndObject();
    if (auto finished = writer.Finish(); !finished) {
        return Base::Err(Error::Make(ErrorCode::WriteFailed, "the text cannot be written", Base::Describe(finished.error())));
    }
    return text + "\n";
}

struct ParsedWrapper final {
    UiDocument document;
    std::uint32_t version;
};

// A document of the document's declarations, those named in overrides replaced, whose canvases writeCanvases writes,
// read by the codec at the lowest version from the document's that it takes (see Fragments.hpp). CodecError at where,
// prefix left out, as the codec refuses it at that version or the newest.
template <class WriteCanvases>
Result<ParsedWrapper> ReadAtLowestVersion(const UiDocument& document, const std::optional<Json::ObjectView> overrides,
                                          WriteCanvases&& writeCanvases, const std::string_view where,
                                          const std::string_view prefix) {
    // The declarations as written at the newest version: what an older one lacks is the codec's to refuse below.
    auto declarations = Written(WithCanvases(document, Ui::kUiSchemaVersion, {ShellCanvas(document)}), "declarations", {});
    if (!declarations) return Base::Err(std::move(declarations).error());
    for (std::uint32_t version = document.version;; ++version) {
        std::string text;
        Json::Writer writer(text);
        writer.BeginObject();
        writer.Key("schema");
        writer.String(Ui::kUiSchemaName);
        writer.Key("version");
        writer.Uint(version);
        for (const std::string_view name : kDeclarationMembers) {
            const auto given = overrides ? overrides->Find(name) : std::nullopt;
            writer.Key(name);
            WriteValue(writer, given ? *given : MemberOf(declarations->Root(), name));
        }
        writer.Key("canvases");
        writer.BeginArray();
        writeCanvases(writer);
        writer.EndArray();
        writer.EndObject();
        if (auto finished = writer.Finish(); !finished) {
            return Base::Err(InvalidValue("the part cannot be written", Base::Describe(finished.error())));
        }
        auto parsed = Ui::UiDocumentCodec::Parse(text, "ui_editor");
        if (parsed) return ParsedWrapper{.document = std::move(parsed).value(), .version = version};
        if (parsed.error().code != Ui::UiFailureCode::UnsupportedVersion || version >= Ui::kUiSchemaVersion) {
            return Base::Err(CodecError(parsed.error(), where, prefix));
        }
    }
}

} // namespace

Result<std::string> ElementText(const UiDocument& document, const std::string_view canvasId, const UiElement& element) {
    UiCanvas canvas = ShellCanvas(document);
    canvas.id = std::string(canvasId);
    canvas.children.push_back(element);
    canvas.children.back().children.clear();
    auto written = Written(WithCanvases(document, document.version, {std::move(canvas)}), "element", kElementAt);
    if (!written) return Base::Err(std::move(written).error());
    return Indented(FirstOf(MemberOf(FirstOf(MemberOf(written->Root(), "canvases")), "children")));
}

Result<ParsedElement> ParseElement(const UiDocument& document, const std::string_view canvasId, const std::string_view text) {
    auto part = PartObject(text, {"children"}, "an element's children are added, removed and moved one by one");
    if (!part) return Base::Err(std::move(part).error());
    const std::string backdrop = ShellBackdrop(document);
    auto read = ReadAtLowestVersion(
        document, std::nullopt,
        [&](Json::Writer& writer) {
            writer.BeginObject();
            writer.Key("id");
            writer.String(canvasId);
            writer.Key("backdrop_color");
            writer.String(backdrop);
            writer.Key("focus_order");
            writer.BeginArray();
            writer.EndArray();
            writer.Key("children");
            writer.BeginArray();
            WriteValue(writer, part->Root());
            writer.EndArray();
            writer.EndObject();
        },
        "element", kElementAt);
    if (!read) return Base::Err(std::move(read).error());
    return ParsedElement{.element = std::move(read->document.canvases.front().children.front()), .version = read->version};
}

Result<std::string> CanvasText(const UiDocument& document, const UiCanvas& canvas) {
    auto written = Written(WithCanvases(document, document.version, {canvas}), "canvas", kCanvasAt);
    if (!written) return Base::Err(std::move(written).error());
    return Indented(FirstOf(MemberOf(written->Root(), "canvases")), {"id", "children"});
}

Result<ParsedCanvas> ParseCanvas(const UiDocument& document, const UiCanvas& current, const std::string_view text) {
    auto part = PartObject(text, {"id", "children"},
                           "a canvas's id is renamed and its elements are added, removed and moved one by one");
    if (!part) return Base::Err(std::move(part).error());
    // The canvas's elements as the codec writes them, for the codec to read the focus order against.
    UiCanvas elements = ShellCanvas(document);
    elements.id = current.id;
    elements.children = current.children;
    auto written = Written(WithCanvases(document, document.version, {std::move(elements)}), "canvas", kCanvasAt);
    if (!written) return Base::Err(std::move(written).error());
    const Json::Value children = MemberOf(FirstOf(MemberOf(written->Root(), "canvases")), "children");
    const auto members = part->Root().AsObject();
    auto read = ReadAtLowestVersion(
        document, std::nullopt,
        [&](Json::Writer& writer) {
            writer.BeginObject();
            writer.Key("id");
            writer.String(current.id);
            for (const Json::Member member : *members) {
                writer.Key(member.key);
                WriteValue(writer, member.value);
            }
            writer.Key("children");
            WriteValue(writer, children);
            writer.EndObject();
        },
        "canvas", kCanvasAt);
    if (!read) return Base::Err(std::move(read).error());
    ParsedCanvas parsed{.canvas = std::move(read->document.canvases.front()), .version = read->version};
    parsed.canvas.children = current.children; // as they are, not as written and read
    return parsed;
}

Result<std::string> DeclarationsText(const UiDocument& document) {
    auto written = Written(WithCanvases(document, document.version, {ShellCanvas(document)}), "declarations", {});
    if (!written) return Base::Err(std::move(written).error());
    return Indented(written->Root(), {"schema", "version", "canvases"});
}

Result<ParsedDeclarations> ParseDeclarations(const UiDocument& document, const std::string_view text) {
    auto part = PartObject(text, {}, {});
    if (!part) return Base::Err(std::move(part).error());
    const auto members = part->Root().AsObject();
    for (const Json::Member member : *members) {
        if (std::find(kDeclarationMembers.begin(), kDeclarationMembers.end(), member.key) == kDeclarationMembers.end()) {
            return Base::Err(InvalidValue("not a declaration", std::string(member.key)));
        }
    }
    // The canvas of a document of declarations alone takes its backdrop from the colours given, when they are.
    std::string backdrop = ShellBackdrop(document);
    if (const auto colors = members->Find("colors")) {
        const auto given = colors->AsObject();
        backdrop = given && given->Size() > 0 ? std::string((*given->begin()).key) : std::string();
    }
    auto read = ReadAtLowestVersion(
        document, *members,
        [&](Json::Writer& writer) {
            writer.BeginObject();
            writer.Key("id");
            writer.String(kShellCanvas);
            writer.Key("backdrop_color");
            writer.String(backdrop);
            writer.Key("focus_order");
            writer.BeginArray();
            writer.EndArray();
            writer.Key("children");
            writer.BeginArray();
            writer.EndArray();
            writer.EndObject();
        },
        "declarations", {});
    if (!read) return Base::Err(std::move(read).error());
    ParsedDeclarations parsed{.declarations = std::move(read->document), .version = read->version};
    parsed.declarations.canvases.clear();
    return parsed;
}

} // namespace ui_editor
