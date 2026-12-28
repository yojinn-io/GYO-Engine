#include "world/GameDescription.hpp"

#include "world/Overloaded.hpp"
#include "world/Placeables.hpp"

#include "gyo/GameConfig.hpp"

#include "engine/base/Assert.hpp"
#include "engine/json/Writer.hpp"

#include <cmath>
#include <map>

namespace object_fps_pvp::world {

namespace {

void WriteText(Json::Writer& writer, const std::string_view key, const std::string_view text) {
    writer.Key(key);
    writer.String(text);
}

void WriteWords(Json::Writer& writer, const std::string_view key, const Words& words) {
    writer.Key(key);
    writer.BeginObject();
    WriteText(writer, "ja", words.ja);
    WriteText(writer, "en", words.en);
    writer.EndObject();
}

template <std::size_t Count>
void WriteNumbers(Json::Writer& writer, const std::array<double, Count>& numbers) {
    writer.BeginArray();
    for (const double number : numbers) writer.Double(number);
    writer.EndArray();
}

// A bound of a whole number is written as one, as its field's values are.
void WriteBound(Json::Writer& writer, const std::string_view key, const std::optional<double>& bound, const FieldType type) {
    if (!bound) return;
    writer.Key(key);
    if (type == FieldType::Integer) {
        writer.Int(std::llround(*bound));
    } else {
        writer.Double(*bound);
    }
}

std::string_view TypeName(const FieldType type) {
    switch (type) {
        case FieldType::Number: return "number";
        case FieldType::Integer: return "integer";
        case FieldType::Angle: return "angle";
        case FieldType::Boolean: return "boolean";
        case FieldType::Text: return "text";
        case FieldType::Id: return "id";
        case FieldType::Choice: return "choice";
        case FieldType::Position: return "position";
        case FieldType::Size: return "size";
        case FieldType::Color: return "color";
        case FieldType::Reference: return "reference";
        case FieldType::Group: return "group";
        case FieldType::Raw: return "raw";
    }
    GYO_ASSERT(false && "every field type has its name");
    return {};
}

void WriteInitial(Json::Writer& writer, const FieldInitial& initial) {
    if (std::holds_alternative<std::monostate>(initial)) return;
    writer.Key("initial");
    std::visit(Overloaded{[](std::monostate) {}, [&](const bool value) { writer.Bool(value); }, [&](const std::int64_t value) { writer.Int(value); },
                          [&](const double value) { writer.Double(value); }, [&](const std::string& value) { writer.String(value); },
                          [&](const std::array<double, 2>& value) { WriteNumbers(writer, value); },
                          [&](const std::array<double, 3>& value) { WriteNumbers(writer, value); }},
               initial);
}

void WriteFields(Json::Writer& writer, const std::vector<FieldNote>& fields) {
    writer.Key("fields");
    writer.BeginArray();
    for (const FieldNote& field : fields) {
        writer.BeginObject();
        WriteText(writer, "name", field.name);
        WriteText(writer, "type", TypeName(field.type));
        WriteWords(writer, "label", field.label);
        if (field.help) WriteWords(writer, "help", *field.help);
        if (!field.unit.empty()) WriteText(writer, "unit", field.unit);
        if (field.optional) {
            writer.Key("optional");
            writer.Bool(true);
        }
        WriteBound(writer, "min", field.range.min, field.type);
        WriteBound(writer, "max", field.range.max, field.type);
        WriteBound(writer, "above", field.range.above, field.type);
        if (field.range.nonzero) {
            writer.Key("nonzero");
            writer.Bool(true);
        }
        if (field.maxBytes) {
            writer.Key("max_bytes");
            writer.Uint(*field.maxBytes);
        }
        if (field.type == FieldType::Choice) {
            writer.Key("choices");
            writer.BeginArray();
            for (const FieldChoice& choice : field.choices) {
                writer.BeginObject();
                WriteText(writer, "value", choice.value);
                WriteWords(writer, "label", choice.label);
                writer.EndObject();
            }
            writer.EndArray();
        }
        if (field.list) WriteText(writer, "list", field.list->name);
        WriteInitial(writer, field.initial);
        if (field.type == FieldType::Group) WriteFields(writer, field.fields);
        writer.EndObject();
    }
    writer.EndArray();
}

// The lists the fields name something of, by their names.
void CollectLists(const std::vector<FieldNote>& fields, std::map<std::string, ContentList>& lists) {
    for (const FieldNote& field : fields) {
        if (field.list) lists.emplace(field.list->name, *field.list);
        CollectLists(field.fields, lists);
    }
}

void WriteLists(Json::Writer& writer) {
    std::map<std::string, ContentList> lists;
    for (const GameKind& kind : GameKinds()) {
        if (kind.editor) CollectLists(kind.editor->fields, lists);
    }
    writer.Key("lists");
    writer.BeginObject();
    for (const auto& [name, list] : lists) {
        writer.Key(name);
        writer.BeginObject();
        WriteWords(writer, "label", list.label);
        std::visit(Overloaded{[&](const ListedFiles& files) {
                                  WriteText(writer, "index", files.index);
                                  WriteText(writer, "member", files.member);
                              },
                              [&](const CatalogAssets& assets) { WriteText(writer, "catalog_type", assets.type); }},
                   list.source);
        writer.EndObject();
    }
    writer.EndObject();
}

void WriteBox(Json::Writer& writer, const PlaceableBox& box) {
    const Overloaded value{[&](const std::string& field) { writer.String(field); },
                           [&](const std::array<std::string, 3>& fields) {
                               writer.BeginArray();
                               for (const std::string& field : fields) writer.String(field);
                               writer.EndArray();
                           },
                           [&](const std::array<double, 3>& numbers) { WriteNumbers(writer, numbers); }};
    writer.Key("box");
    writer.BeginObject();
    writer.Key("size");
    std::visit(value, box.size);
    writer.Key("pivot");
    WriteNumbers(writer, box.pivot);
    writer.Key("color");
    std::visit(value, box.color);
    writer.EndObject();
}

} // namespace

std::string DescribeGame() {
    std::string text;
    // A line for each field: a change of one is a change of one line.
    Json::Writer writer(text, {.indent = 2, .lines = 4});
    writer.BeginObject();
    WriteText(writer, "schema", "gyo.game_description");
    writer.Key("version");
    writer.Int(1);
    WriteText(writer, "product", GYO_GAME_ID);
    WriteText(writer, "title", GYO_GAME_DISPLAY_NAME);
    // From the project's folder (games/<id>), where the description is in editor/.
    WriteText(writer, "content", "../../" GYO_GAME_ASSETS);
    WriteText(writer, "maps", "maps/arenas.json");
    writer.Key("player");
    writer.BeginObject();
    WriteText(writer, "file", "characters/player/character.json");
    WriteText(writer, "height", "body.height");
    WriteText(writer, "radius", "body.radius");
    writer.EndObject();
    WriteLists(writer);
    writer.Key("placeable");
    writer.BeginArray();
    for (const GameKind& kind : GameKinds()) {
        if (!kind.editor) continue;
        const Placeable& placeable = *kind.editor;
        writer.BeginObject();
        WriteText(writer, "kind", kind.scene.name);
        WriteWords(writer, "label", placeable.label);
        WriteText(writer, "icon", placeable.icon);
        writer.Key("first_id");
        writer.Uint(placeable.firstId);
        WriteText(writer, "at", placeable.at);
        WriteText(writer, "yaw", placeable.yaw);
        WriteBox(writer, placeable.box);
        writer.Key("against_wall");
        writer.Bool(placeable.againstWall);
        WriteFields(writer, placeable.fields);
        writer.EndObject();
    }
    writer.EndArray();
    writer.EndObject();
    const bool written = writer.Finish().has_value();
    GYO_ASSERT(written && "the game's own words and numbers are JSON");
    text += '\n';
    return text;
}

} // namespace object_fps_pvp::world
