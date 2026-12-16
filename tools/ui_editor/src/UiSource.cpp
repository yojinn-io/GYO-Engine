#include "ui_editor/UiSource.hpp"

#include "engine/base/Assert.hpp"
#include "engine/json/Document.hpp"
#include "engine/json/Writer.hpp"
#include "engine/ui/UiDocumentCodec.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <utility>

namespace ui_editor {
namespace {

namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;
namespace Ui = GYO::Engine::Ui;

constexpr std::array<std::string_view, 3> kMembers{"schema", "version", "document"};

Error Invalid(std::string message, std::string where) {
    return Error::Make(ErrorCode::InvalidDocument, std::move(message), std::move(where));
}

// The schema member of a JSON object's text; empty when there is none (or it is not a string). InvalidDocument when
// the text is not a JSON object.
Result<std::string> SchemaOf(const Json::Document& document) {
    const auto root = document.Root().AsObject();
    if (!root) return Base::Err(Invalid("not an object", "the document"));
    const auto schema = root->Find("schema");
    if (!schema) return std::string();
    const auto text = schema->AsString();
    return text ? std::string(*text) : std::string();
}

} // namespace

bool EndsWith(const std::string_view path, const std::string_view suffix) noexcept {
    if (path.size() < suffix.size()) return false;
    return std::equal(suffix.begin(), suffix.end(), path.end() - static_cast<std::ptrdiff_t>(suffix.size()),
                      [](const char a, const char b) {
                          return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b));
                      });
}

Error CodecError(const Ui::UiFailure& failure, const std::string_view where, const std::string_view prefix) {
    std::string pointer = failure.jsonPointer;
    if (!prefix.empty() && pointer.starts_with(prefix)) pointer.erase(0, prefix.size());
    return Error::Make(ErrorCode::InvalidDocument, failure.message, Base::CauseDetail(failure, std::string(where) + pointer));
}

Result<UiDocument> ParseUiSource(const std::string_view text, const std::string_view source) {
    const auto parsed = Json::Parse(text);
    if (!parsed) return Base::Err(Invalid("not JSON", Base::Describe(parsed.error())));
    const auto root = parsed->Root().AsObject();
    if (!root) return Base::Err(Invalid("not an object", "the document"));
    for (const Json::Member member : *root) {
        if (std::find(kMembers.begin(), kMembers.end(), member.key) == kMembers.end()) {
            return Base::Err(Invalid("a member this version does not have", std::string(member.key)));
        }
    }
    for (const std::string_view name : kMembers) {
        if (!root->Find(name)) return Base::Err(Invalid("missing", std::string(name)));
    }
    if (const auto schema = root->Find("schema")->AsString(); !schema || *schema != kFormat) {
        return Base::Err(Invalid("not a gyo.ui_source document", "schema"));
    }
    if (const auto version = root->Find("version")->AsUint64(); !version || *version != kVersion) {
        return Base::Err(Invalid("a version this editor does not read", "version"));
    }
    // The document's own text, its numbers as written, for the codec.
    std::string document;
    Json::Writer writer(document);
    WriteValue(writer, *root->Find("document"));
    if (auto finished = writer.Finish(); !finished) {
        return Base::Err(Invalid("the document cannot be read", Base::Describe(finished.error())));
    }
    auto read = Ui::UiDocumentCodec::Parse(document, source);
    if (!read) return Base::Err(CodecError(read.error(), "document"));
    return std::move(read).value();
}

Result<ReadDocument> ParseDocument(const std::string_view text, const std::string_view source) {
    const auto parsed = Json::Parse(text);
    if (!parsed) return Base::Err(Invalid("not JSON", Base::Describe(parsed.error())));
    auto schema = SchemaOf(*parsed);
    if (!schema) return Base::Err(std::move(schema).error());
    if (*schema == kFormat) {
        auto document = ParseUiSource(text, source);
        if (!document) return Base::Err(std::move(document).error());
        return ReadDocument{.document = std::move(document).value(), .kind = DocumentKind::Source};
    }
    if (*schema == Ui::kUiSchemaName) {
        auto document = Ui::UiDocumentCodec::Parse(text, source);
        if (!document) return Base::Err(CodecError(document.error(), "the game's document"));
        return ReadDocument{.document = std::move(document).value(), .kind = DocumentKind::GameUi};
    }
    return Base::Err(Invalid("neither a gyo.ui_source nor a gyo.ui document", "schema"));
}

Result<std::string> UiSourceText(const UiDocument& document) {
    auto serialized = Ui::UiDocumentCodec::Serialize(document);
    if (!serialized) return Base::Err(CodecError(serialized.error(), "document"));
    // The codec writes JSON: read back, it is embedded as it was written.
    const auto written = Json::Parse(*serialized);
    GYO_ASSERT(written.has_value());
    std::string text;
    Json::Writer writer(text, {.indent = 2});
    writer.BeginObject();
    writer.Key("schema");
    writer.String(kFormat);
    writer.Key("version");
    writer.Uint(kVersion);
    writer.Key("document");
    WriteValue(writer, written->Root());
    writer.EndObject();
    if (auto finished = writer.Finish(); !finished) {
        return Base::Err(Invalid("the document cannot be written", Base::Describe(finished.error())));
    }
    return text + "\n";
}

void BrokenFields::Add(PathField field, std::string problem) {
    Clear(field);
    fields_.emplace_back(std::move(field), std::move(problem));
}

const std::string* BrokenFields::ProblemOf(const PathField& field) const noexcept {
    const auto found = std::find_if(fields_.begin(), fields_.end(), [&](const auto& each) { return each.first == field; });
    return found != fields_.end() ? &found->second : nullptr;
}

void BrokenFields::Clear(const PathField& field) {
    std::erase_if(fields_, [&](const auto& each) { return each.first == field; });
}

void BrokenFields::ClearCanvas(const std::string_view canvas) {
    std::erase_if(fields_, [&](const auto& each) {
        return each.first.kind == PathField::Kind::Texture && each.first.canvas == canvas;
    });
}

void BrokenFields::RenameCanvas(const std::string_view from, const std::string& to) {
    for (auto& [field, problem] : fields_) {
        if (field.kind == PathField::Kind::Texture && field.canvas == from) field.canvas = to;
    }
}

} // namespace ui_editor
