#include "item_editor/ItemDocument.hpp"

#include "item_editor/References.hpp"

#include "FieldWriting.hpp"

#include "engine/json/Writer.hpp"

#include <algorithm>
#include <set>
#include <utility>

namespace item_editor {
namespace {

namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;

Error Invalid(std::string message, std::string where) {
    return Error::Make(ErrorCode::InvalidDocument, std::move(message), std::move(where));
}

std::string At(const std::size_t index) {
    return "items[" + std::to_string(index) + "]";
}

std::string At(const std::size_t index, const std::string_view member) {
    return At(index) + "." + std::string(member);
}

// A record's weapon refused by CheckReference, with where it is in the document put before its detail (the path).
Error PlacedWeapon(Error error, const std::size_t index) {
    error.detail = At(index, "weapon") + ": " + error.detail;
    return error;
}

// The record's value of field written as JSON and read back by SetField: the record's own rules on its values.
Result<void> CheckValue(const ItemFields& fields, const Field field) {
    std::string text;
    Json::Writer writer(text);
    detail::WriteField(writer, fields, field);
    if (auto done = writer.Finish(); !done) {
        return Base::Err(Error::Make(ErrorCode::InvalidValue, "cannot be written as JSON",
                                     Base::CauseDetail(done.error(), Fields()[static_cast<std::size_t>(field)].name)));
    }
    const auto document = Json::Parse(text);
    if (!document) {
        return Base::Err(Error::Make(ErrorCode::InvalidValue, "does not read back",
                                     std::string(Fields()[static_cast<std::size_t>(field)].name)));
    }
    ItemFields copy = fields;
    return SetField(copy, field, document->Root());
}

Result<ItemFields> ReadRecord(const Json::Value value, const std::size_t index) {
    const auto object = value.AsObject();
    if (!object) return Base::Err(Invalid("not an object", At(index)));
    ItemFields fields;
    bool hasId = false;
    std::set<Field> given;
    for (const Json::Member member : *object) {
        if (member.key == "id") {
            const auto id = member.value.AsString();
            if (!id) return Base::Err(Invalid("not a string", At(index, "id")));
            fields.id = std::string(*id);
            hasId = true;
            continue;
        }
        const FieldInfo* info = FindField(member.key);
        if (info == nullptr) return Base::Err(Invalid("a member this version does not have", At(index, member.key)));
        if (auto set = SetField(fields, info->field, member.value); !set) {
            return Base::Err(Invalid(set.error().message, At(index, set.error().detail)));
        }
        given.insert(info->field);
    }
    if (!hasId) return Base::Err(Invalid("missing", At(index, "id")));
    for (const FieldInfo& info : Fields()) {
        if (!info.optional && !given.contains(info.field)) return Base::Err(Invalid("missing", At(index, info.name)));
    }
    return fields;
}

} // namespace

Result<void> CheckItemDocument(const std::span<const ItemFields> items) {
    std::set<std::string, std::less<>> ids;
    for (std::size_t index = 0; index < items.size(); ++index) {
        const ItemFields& fields = items[index];
        if (fields.id.empty()) return Base::Err(Invalid("an empty id", At(index, "id")));
        if (!ids.insert(fields.id).second) return Base::Err(Invalid("another record has the id '" + fields.id + "'", At(index, "id")));
        for (const FieldInfo& info : Fields()) {
            if (!detail::HasField(fields, info.field)) continue;
            if (auto checked = CheckValue(fields, info.field); !checked) {
                return Base::Err(Invalid(checked.error().message, At(index, checked.error().detail)));
            }
        }
        if (fields.weapon) {
            if (auto checked = CheckReference(*fields.weapon); !checked) return Base::Err(PlacedWeapon(std::move(checked).error(), index));
        }
    }
    return {};
}

Result<std::string> ItemDocumentText(const std::span<const ItemFields> items) {
    if (auto checked = CheckItemDocument(items); !checked) return Base::Err(std::move(checked).error());
    std::string text;
    Json::Writer writer(text, Json::Layout{.indent = 2});
    writer.BeginObject();
    writer.Key("schema");
    writer.String(kFormat);
    writer.Key("version");
    writer.Uint(kVersion);
    writer.Key("items");
    writer.BeginArray();
    for (const ItemFields& fields : items) {
        writer.BeginObject();
        writer.Key("id");
        writer.String(fields.id);
        for (const FieldInfo& info : Fields()) {
            if (!detail::HasField(fields, info.field)) continue;
            writer.Key(info.name);
            detail::WriteField(writer, fields, info.field);
        }
        writer.EndObject();
    }
    writer.EndArray();
    writer.EndObject();
    if (auto done = writer.Finish(); !done) {
        return Base::Err(Error::Make(ErrorCode::InvalidDocument, "cannot be written as JSON", Base::CauseDetail(done.error())));
    }
    text += '\n';
    return text;
}

Result<std::vector<ItemFields>> ParseItemDocument(const std::string_view text) {
    const auto document = Json::Parse(text);
    if (!document) return Base::Err(Error::Make(ErrorCode::InvalidDocument, "not JSON", Base::CauseDetail(document.error())));
    const auto root = document->Root().AsObject();
    if (!root) return Base::Err(Invalid("not an object", "the document"));
    for (const Json::Member member : *root) {
        if (member.key != "schema" && member.key != "version" && member.key != "items") {
            return Base::Err(Invalid("a member this version does not have", std::string(member.key)));
        }
    }
    const auto schema = root->Find("schema");
    if (!schema) return Base::Err(Invalid("missing", "schema"));
    if (const auto name = schema->AsString(); !name || *name != kFormat) {
        return Base::Err(Invalid("not \"" + std::string(kFormat) + "\"", "schema"));
    }
    const auto version = root->Find("version");
    if (!version) return Base::Err(Invalid("missing", "version"));
    if (const auto number = version->AsUint64(); !number || *number != kVersion) return Base::Err(Invalid("not 1", "version"));
    const auto itemsValue = root->Find("items");
    if (!itemsValue) return Base::Err(Invalid("missing", "items"));
    const auto array = itemsValue->AsArray();
    if (!array) return Base::Err(Invalid("not an array", "items"));
    std::vector<ItemFields> items;
    std::size_t index = 0;
    for (const Json::Value value : *array) {
        auto record = ReadRecord(value, index++);
        if (!record) return Base::Err(std::move(record).error());
        items.push_back(std::move(record).value());
    }
    if (auto checked = CheckItemDocument(items); !checked) return Base::Err(std::move(checked).error());
    return items;
}

} // namespace item_editor
