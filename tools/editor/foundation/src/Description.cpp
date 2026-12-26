#include "editor/foundation/Description.hpp"

#include "editor/foundation/Values.hpp"

#include "JsonRead.hpp"

#include "engine/asset/ContentPath.hpp"

#include <algorithm>
#include <cstddef>
#include <set>
#include <utility>

namespace editor {
namespace {

namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;
using detail::Invalid;
using detail::Join;

constexpr std::pair<std::string_view, FieldType> kTypes[] = {
    {"number", FieldType::Number},     {"integer", FieldType::Integer},     {"angle", FieldType::Angle},
    {"boolean", FieldType::Boolean},   {"text", FieldType::Text},           {"id", FieldType::Id},
    {"choice", FieldType::Choice},     {"position", FieldType::Position},   {"size", FieldType::Size},
    {"color", FieldType::Color},       {"reference", FieldType::Reference}, {"group", FieldType::Group},
};

// Reading one description; the first thing wrong ends it.
class Reader final {
public:
    Result<Description> Read(const Json::ObjectView& root) {
        for (const auto& [key, into] : {std::pair{"product", &result_.product}, std::pair{"title", &result_.title},
                                        std::pair{"content", &result_.content}, std::pair{"maps", &result_.maps}}) {
            if (auto read = Text(root, key, "", *into); !read) return Base::Err(std::move(read).error());
        }
        if (!IsBelowOrBeside(result_.content)) {
            return Base::Err(Invalid("content is not relative to the project folder", "content"));
        }
        if (auto read = ContentPath(result_.maps, "maps"); !read) return Base::Err(std::move(read).error());
        if (auto read = Player(root); !read) return Base::Err(std::move(read).error());
        if (auto read = Lists(root); !read) return Base::Err(std::move(read).error());
        const auto placeable = detail::RequireArray(root, "placeable", "");
        if (!placeable) return Base::Err(placeable.error());
        for (const Json::Value value : *placeable) {
            if (auto read = ReadKind(value); !read) return Base::Err(std::move(read).error());
        }
        return std::move(result_);
    }

private:
    static Result<void> Text(const Json::ObjectView& object, const std::string_view key, const std::string_view where,
                             std::string& into) {
        auto text = detail::RequireString(object, key, where);
        if (!text) return Base::Err(std::move(text).error());
        into = std::move(*text);
        return {};
    }

    static Result<void> ContentPath(const std::string& path, const std::string& where) {
        if (GYO::Engine::Asset::IsRelativeContentPath(path)) return {};
        return Base::Err(Invalid("not a path under the content root", where));
    }

    // content may leave the project's folder ("../../assets/x"), but starts from it on every platform.
    static bool IsBelowOrBeside(const std::string& path) {
        return !path.starts_with('/') && path.find_first_of("\\:") == std::string::npos;
    }

    // A text for people: none in either language is not read; in one, it is noted.
    Result<LocalText> Label(const Json::ObjectView& object, const std::string_view key, const std::string& where,
                            const bool required) {
        const auto value = object.Find(key);
        if (!value && !required) return LocalText{};
        LocalText text = value ? detail::LocalTextOf(*value) : LocalText{};
        if (text.Empty()) return Base::Err(Invalid("a text in no language", Join(where, key)));
        if (text.ja.empty() || text.en.empty()) {
            result_.untranslated.push_back(Join(where, key) + (text.ja.empty() ? ".ja" : ".en"));
        }
        return text;
    }

    Result<void> Player(const Json::ObjectView& root) {
        const auto player = detail::RequireObject(root, "player", "");
        if (!player) return Base::Err(player.error());
        for (const auto& [key, into] : {std::pair{"file", &result_.player.file}, std::pair{"height", &result_.player.height},
                                        std::pair{"radius", &result_.player.radius}}) {
            if (auto read = Text(*player, key, "player", *into); !read) return read;
        }
        return ContentPath(result_.player.file, "player.file");
    }

    Result<void> Lists(const Json::ObjectView& root) {
        const auto lists = detail::RequireObject(root, "lists", "");
        if (!lists) return Base::Err(lists.error());
        for (const Json::Member member : *lists) {
            ListSource list;
            list.name = member.key;
            const std::string where = Join("lists", list.name);
            const auto object = member.value.AsObject();
            if (!object) return Base::Err(Invalid("not an object", where));
            auto label = Label(*object, "label", where, true);
            if (!label) return Base::Err(std::move(label).error());
            list.label = std::move(*label);
            if (const auto type = detail::StringOf(*object, "catalog_type")) {
                list.catalogType = *type;
            } else {
                if (auto read = Text(*object, "index", where, list.index); !read) return read;
                if (auto read = Text(*object, "member", where, list.member); !read) return read;
                if (auto read = ContentPath(list.index, Join(where, "index")); !read) return read;
            }
            result_.lists.push_back(std::move(list));
        }
        return {};
    }

    Result<void> ReadKind(const Json::Value& value) {
        Kind kind;
        const auto object = value.AsObject();
        if (!object) return Base::Err(Invalid("not an object", "placeable"));
        if (auto read = Text(*object, "kind", "placeable", kind.kind); !read) return read;
        const std::string where = kind.kind;
        if (result_.FindKind(kind.kind) != nullptr) return Base::Err(Invalid("a kind is written twice", where));
        auto label = Label(*object, "label", where, true);
        if (!label) return Base::Err(std::move(label).error());
        kind.label = std::move(*label);
        const auto first = detail::RequireUint(*object, "first_id", where);
        if (!first) return Base::Err(first.error());
        kind.firstId = *first;
        kind.againstWall = detail::TrueOf(*object, "against_wall");
        auto fields = Fields(*object, where);
        if (!fields) return Base::Err(std::move(fields).error());
        kind.fields = std::move(*fields);
        if (auto read = Text(*object, "at", where, kind.at); !read) return read;
        if (auto read = Text(*object, "yaw", where, kind.yaw); !read) return read;
        if (auto read = Names(kind, kind.at, FieldType::Position, Join(where, "at")); !read) return read;
        if (auto read = Names(kind, kind.yaw, FieldType::Angle, Join(where, "yaw")); !read) return read;
        if (auto read = ReadBox(*object, kind); !read) return read;
        result_.kinds.push_back(std::move(kind));
        return {};
    }

    // That name is a field of the kind, of the type.
    static Result<void> Names(const Kind& kind, const std::string& name, const FieldType type, std::string where) {
        const Field* field = kind.FindField(name);
        if (field != nullptr && field->type == type) return {};
        return Base::Err(Invalid("names no field of the kind it needs: " + name, std::move(where)));
    }

    static Result<void> ReadBox(const Json::ObjectView& object, Kind& kind) {
        const std::string where = Join(kind.kind, "box");
        const auto box = detail::RequireObject(object, "box", kind.kind);
        if (!box) return Base::Err(box.error());
        const auto size = box->Find("size");
        const auto pivot = box->Find("pivot");
        const auto color = box->Find("color");
        const auto at = pivot ? detail::ThreeNumbers(*pivot) : std::nullopt;
        if (!size || !color || !at) return Base::Err(Invalid("a box needs size, pivot and color", where));
        kind.box.pivot = *at;
        if (const auto name = size->AsString()) {
            kind.box.size = std::string(*name);
            if (auto read = Names(kind, std::string(*name), FieldType::Size, Join(where, "size")); !read) return read;
        } else if (const auto fixed = detail::ThreeNumbers(*size)) {
            kind.box.size = *fixed;
        } else {
            const auto names = size->AsArray();
            if (!names || names->Size() != 3) return Base::Err(Invalid("not a size", Join(where, "size")));
            std::array<std::string, 3> sides;
            std::size_t index = 0;
            for (const Json::Value side : *names) {
                const auto field = side.AsString();
                if (!field) return Base::Err(Invalid("not a size", Join(where, "size")));
                sides[index] = *field;
                if (auto read = Names(kind, sides[index], FieldType::Number, Join(where, "size")); !read) return read;
                ++index;
            }
            kind.box.size = std::move(sides);
        }
        if (const auto name = color->AsString()) {
            kind.box.color = std::string(*name);
            return Names(kind, std::string(*name), FieldType::Color, Join(where, "color"));
        }
        const auto fixed = detail::ThreeNumbers(*color);
        if (!fixed) return Base::Err(Invalid("not a color", Join(where, "color")));
        kind.box.color = *fixed;
        return {};
    }

    Result<std::vector<Field>> Fields(const Json::ObjectView& object, const std::string& where) {
        const auto array = detail::RequireArray(object, "fields", where);
        if (!array) return Base::Err(array.error());
        std::vector<Field> fields;
        std::set<std::string> names;
        for (const Json::Value value : *array) {
            auto field = ReadField(value, where);
            if (!field) return Base::Err(std::move(field).error());
            if (!names.insert(field->name).second) {
                return Base::Err(Invalid("a field is written twice", Join(where, field->name)));
            }
            fields.push_back(std::move(*field));
        }
        return fields;
    }

    Result<Field> ReadField(const Json::Value& value, const std::string& parent) {
        Field field;
        const auto object = value.AsObject();
        if (!object) return Base::Err(Invalid("not an object", Join(parent, "fields")));
        if (auto read = Text(*object, "name", Join(parent, "fields"), field.name); !read) return Base::Err(read.error());
        const std::string where = Join(parent, field.name);
        std::string type;
        if (auto read = Text(*object, "type", where, type); !read) return Base::Err(read.error());
        const auto* known = std::ranges::find(kTypes, std::string_view(type), &std::pair<std::string_view, FieldType>::first);
        field.type = known == std::end(kTypes) ? FieldType::Raw : known->second;
        auto label = Label(*object, "label", where, true);
        if (!label) return Base::Err(std::move(label).error());
        field.label = std::move(*label);
        auto help = Label(*object, "help", where, false);
        if (!help) return Base::Err(std::move(help).error());
        field.help = std::move(*help);
        field.unit = detail::StringOf(*object, "unit").value_or("");
        field.optional = detail::TrueOf(*object, "optional");
        field.min = detail::NumberOf(*object, "min");
        field.max = detail::NumberOf(*object, "max");
        field.above = detail::NumberOf(*object, "above");
        field.nonzero = detail::TrueOf(*object, "nonzero");
        for (const auto& [key, into] : {std::pair{"min_bytes", &field.minBytes}, std::pair{"max_bytes", &field.maxBytes}}) {
            if (!object->Find(key)) continue;
            const auto bytes = detail::RequireUint(*object, key, where);
            if (!bytes) return Base::Err(bytes.error());
            *into = *bytes;
        }
        if (field.type == FieldType::Group) {
            auto fields = Fields(*object, where);
            if (!fields) return Base::Err(std::move(fields).error());
            field.fields = std::move(*fields);
        }
        if (field.type == FieldType::Reference) {
            if (auto read = Text(*object, "list", where, field.list); !read) return Base::Err(read.error());
            if (std::ranges::find(result_.lists, field.list, &ListSource::name) == result_.lists.end()) {
                return Base::Err(Invalid("refers to a list that is not there: " + field.list, where));
            }
        }
        if (field.type == FieldType::Choice) {
            if (auto read = Choices(*object, where, field); !read) return Base::Err(read.error());
        }
        if (const auto initial = object->Find("initial")) {
            field.initial = detail::TextOf(*initial);
            if (auto fits = InitialFits(field, where); !fits) return Base::Err(std::move(fits).error());
        }
        return field;
    }

    Result<void> Choices(const Json::ObjectView& object, const std::string& where, Field& field) {
        const auto choices = detail::RequireArray(object, "choices", where);
        if (!choices) return Base::Err(choices.error());
        for (const Json::Value value : *choices) {
            const auto one = value.AsObject();
            if (!one) return Base::Err(Invalid("not an object", Join(where, "choices")));
            Choice choice;
            if (auto read = Text(*one, "value", Join(where, "choices"), choice.value); !read) return read;
            auto label = Label(*one, "label", Join(where, choice.value), true);
            if (!label) return Base::Err(std::move(label).error());
            choice.label = std::move(*label);
            field.choices.push_back(std::move(choice));
        }
        return {};
    }

    // The initial value passes the field's own check; which ids a list has is not known here.
    static Result<void> InitialFits(const Field& field, const std::string& where) {
        std::string text = "{\"" + field.name + "\": " + *field.initial + "}";
        const auto document = Json::Parse(text);
        if (!document) return Base::Err(Invalid("a field's name is not plain text", where));
        if (CheckValues({field}, *document->Root().AsObject(), {}).empty()) return {};
        return Base::Err(Invalid("the initial value is not one the field takes", where));
    }

    Description result_;
};

} // namespace

const Field* Kind::FindField(const std::string_view name) const noexcept {
    const auto found = std::ranges::find(fields, name, &Field::name);
    return found == fields.end() ? nullptr : &*found;
}

const Kind* Description::FindKind(const std::string_view kind) const noexcept {
    const auto found = std::ranges::find(kinds, kind, &Kind::kind);
    return found == kinds.end() ? nullptr : &*found;
}

Result<Description> ParseDescription(const std::string_view text) {
    auto document = detail::ReadFormat(text, "gyo.game_description", "description");
    if (!document) return Base::Err(std::move(document).error());
    return Reader().Read(*document->Root().AsObject());
}

} // namespace editor
