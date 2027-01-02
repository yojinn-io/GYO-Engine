#include "world/GameDescription.hpp"

#include "world/AssetKinds.hpp"
#include "world/Overloaded.hpp"
#include "world/Placeables.hpp"
#include "world/Records.hpp"

#include "gyo/GameConfig.hpp"

#include "engine/base/Assert.hpp"
#include "engine/json/Document.hpp"
#include "engine/json/Writer.hpp"

#include <cmath>
#include <map>

namespace object_fps_pvp::world {

namespace {

using data::FieldChoice;
using data::FieldInitial;
using data::FieldType;
using data::RecordNote;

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
    if (type == FieldType::Integer || type == FieldType::List || type == FieldType::Span) {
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
        case FieldType::List: return "list";
        case FieldType::Line: return "line";
        case FieldType::Span: return "span";
        case FieldType::OneOf: return "one_of";
        case FieldType::Mark: return "mark";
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
                          [&](const std::array<double, 3>& value) { WriteNumbers(writer, value); },
                          [&](const std::array<std::int64_t, 2>& value) {
                              writer.BeginArray();
                              for (const std::int64_t number : value) writer.Int(number);
                              writer.EndArray();
                          }},
               initial);
}

void WriteCount(Json::Writer& writer, const std::string_view key, const std::optional<std::size_t>& count) {
    if (!count) return;
    writer.Key(key);
    writer.Uint(*count);
}

void WriteTrue(Json::Writer& writer, const std::string_view key, const bool said) {
    if (!said) return;
    writer.Key(key);
    writer.Bool(true);
}

void WriteSaid(Json::Writer& writer, const std::string_view key, const std::string_view text) {
    if (!text.empty()) WriteText(writer, key, text);
}

void WriteNames(Json::Writer& writer, const std::string_view key, const std::vector<std::string>& names) {
    writer.Key(key);
    writer.BeginArray();
    for (const std::string& name : names) writer.String(name);
    writer.EndArray();
}

void WriteFields(Json::Writer& writer, const std::vector<FieldNote>& fields);

void WriteField(Json::Writer& writer, const FieldNote& field) {
    writer.BeginObject();
    // What each of a list is has none.
    WriteSaid(writer, "name", field.name);
    WriteText(writer, "type", TypeName(field.type));
    WriteWords(writer, "label", field.label);
    if (field.help) WriteWords(writer, "help", *field.help);
    WriteSaid(writer, "unit", field.unit);
    WriteTrue(writer, "optional", field.optional);
    if (field.unwritten) {
        writer.Key("unwritten");
        writer.Bool(*field.unwritten);
    }
    WriteSaid(writer, "when", field.when);
    WriteBound(writer, "min", field.range.min, field.type);
    WriteBound(writer, "max", field.range.max, field.type);
    WriteBound(writer, "above", field.range.above, field.type);
    WriteTrue(writer, "nonzero", field.range.nonzero);
    WriteBound(writer, "step", field.step, field.type);
    if (field.decimals) {
        writer.Key("decimals");
        writer.Int(*field.decimals);
    }
    WriteSaid(writer, "line", field.line);
    WriteCount(writer, "min_bytes", field.minBytes);
    WriteCount(writer, "max_bytes", field.maxBytes);
    WriteCount(writer, "line_max_bytes", field.lineMaxBytes);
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
    if (field.byFile) WriteText(writer, "written", "file");
    if (field.listen) {
        writer.Key("listen");
        writer.BeginObject();
        WriteText(writer, "volume", field.listen->volume);
        WriteText(writer, "group", field.listen->group);
        writer.EndObject();
    }
    WriteInitial(writer, field.initial);
    if (field.type == FieldType::Group || field.type == FieldType::OneOf) WriteFields(writer, field.fields);
    if (field.type == FieldType::OneOf) {
        writer.Key("cases");
        writer.BeginArray();
        for (const FieldNote::Case& each : field.cases) {
            writer.BeginObject();
            WriteText(writer, "by", each.by);
            WriteWords(writer, "label", each.label);
            WriteFields(writer, each.fields);
            writer.EndObject();
        }
        writer.EndArray();
    }
    if (field.type == FieldType::List) {
        WriteSaid(writer, "unique", field.unique);
        WriteSaid(writer, "chances", field.chances);
        writer.Key("of");
        WriteField(writer, field.of.front());
    }
    writer.EndObject();
}

void WriteFields(Json::Writer& writer, const std::vector<FieldNote>& fields) {
    writer.Key("fields");
    writer.BeginArray();
    for (const FieldNote& field : fields) WriteField(writer, field);
    writer.EndArray();
}

using NamedLists = std::map<std::string, ContentList>;

// The lists the fields name something of, by their names. inner: also what a case, or each of a list, names.
void CollectLists(const std::vector<FieldNote>& fields, const bool inner, NamedLists& lists) {
    for (const FieldNote& field : fields) {
        if (field.list) lists.emplace(field.list->name, *field.list);
        CollectLists(field.fields, inner, lists);
        if (!inner) continue;
        CollectLists(field.of, inner, lists);
        for (const FieldNote::Case& each : field.cases) CollectLists(each.fields, inner, lists);
    }
}

void WriteLists(Json::Writer& writer) {
    NamedLists lists;
    // What a case, or each of a list, of these names is of a kind of file: only an editor that knows records reads those
    // (data-contract 1).
    for (const GameKind& kind : GameKinds()) {
        if (kind.editor) CollectLists(kind.editor->fields, false, lists);
    }
    // What a file names and is of no kind of file itself is nowhere else.
    NamedLists ofFiles;
    const auto records = ContentRecords();
    for (const RecordNote& record : records) CollectLists(record.fields, true, ofFiles);
    for (const RecordNote& record : records) ofFiles.erase(record.files.name);
    lists.merge(ofFiles);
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
                              [](const data::OneFile&) { GYO_ASSERT(false && "no field names a file that is all of its kind"); },
                              [&](const CatalogAssets& assets) {
                                  WriteText(writer, "catalog_type", assets.type);
                                  if (!assets.kinds.empty()) WriteNames(writer, "asset_kind", assets.kinds);
                              }},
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

void WriteRoute(Json::Writer& writer, const PlaceableRoute& route) {
    writer.Key("route");
    writer.BeginObject();
    WriteText(writer, "points", route.points);
    WriteText(writer, "loop", route.loop);
    WriteText(writer, "loop_value", route.loopValue);
    WriteText(writer, "on", route.on);
    WriteText(writer, "radius", route.radius);
    writer.EndObject();
}

// What happens to an object of the kind, and what it can be asked (nothing for a kind without).
void WriteConnections(Json::Writer& writer, const SceneKind& kind) {
    const auto named = [&](const std::string& name, const Words& label) {
        writer.BeginObject();
        WriteText(writer, "name", name);
        WriteWords(writer, "label", label);
    };
    if (kind.usable || !kind.events.empty()) {
        writer.Key("events");
        writer.BeginArray();
        const auto event = [&](const KindEvent& one) {
            named(one.name, one.label);
            writer.EndObject();
        };
        if (kind.usable) event(UsedEvent());
        for (const KindEvent& one : kind.events) event(one);
        writer.EndArray();
    }
    if (kind.actions.empty()) return;
    writer.Key("actions");
    writer.BeginArray();
    for (const KindAction& action : kind.actions) {
        named(action.name, action.label);
        WriteTrue(writer, "used_only", action.usedOnly);
        writer.EndObject();
    }
    writer.EndArray();
}

void WriteRecord(Json::Writer& writer, const RecordNote& record) {
    writer.BeginObject();
    WriteText(writer, "name", record.files.name);
    WriteWords(writer, "label", record.files.label);
    if (!record.page) {
        writer.Key("page");
        writer.Bool(false);
    }
    writer.Key("files");
    writer.BeginObject();
    if (const auto* const one = std::get_if<data::OneFile>(&record.files.source)) {
        WriteText(writer, "file", one->file);
    } else {
        const auto& listed = std::get<ListedFiles>(record.files.source);
        WriteText(writer, "index", listed.index);
        WriteText(writer, "member", listed.member);
    }
    if (record.added) WriteText(writer, "new", record.added->file);
    writer.EndObject();
    WriteSaid(writer, "id", record.id);
    WriteSaid(writer, "title", record.title);
    if (record.titleOf) {
        writer.Key("title_of");
        writer.BeginObject();
        WriteText(writer, "record", record.titleOf->record);
        WriteText(writer, "field", record.titleOf->field);
        writer.EndObject();
    }
    if (record.added) {
        writer.Key("register");
        writer.BeginObject();
        WriteText(writer, "type", record.added->type);
        WriteText(writer, "id", record.added->id);
        writer.EndObject();
    }
    if (record.referencedFirst) WriteText(writer, "order", "referenced_first");
    WriteFields(writer, record.fields);
    writer.EndObject();
}

void WritePlace(Json::Writer& writer, const AssetPlace& place) {
    WriteText(writer, "path", place.path);
    WriteText(writer, "id", place.id);
}

void WriteEvents(Json::Writer& writer, const std::vector<AssetEvent>& events) {
    writer.Key("events");
    writer.BeginArray();
    for (const AssetEvent& event : events) {
        writer.BeginObject();
        WriteText(writer, "event", event.event);
        WriteTrue(writer, "once", event.once);
        if (!event.at.empty()) WriteText(writer, "at", event.at);
        WriteWords(writer, "label", event.label);
        if (event.help) WriteWords(writer, "help", *event.help);
        writer.EndObject();
    }
    writer.EndArray();
}

void WriteAsset(Json::Writer& writer, const AssetKind& kind) {
    writer.BeginObject();
    WriteText(writer, "name", kind.name);
    WriteWords(writer, "label", kind.label);
    if (kind.help) WriteWords(writer, "help", *kind.help);
    WriteText(writer, "holds", kind.holds);
    if (kind.owner) WriteWords(writer, "owner", *kind.owner);
    WritePlace(writer, kind.place);
    if (!kind.canAdd) {
        writer.Key("new");
        writer.Bool(false);
    }
    if (kind.pictures) {
        writer.Key("pictures");
        writer.BeginObject();
        WritePlace(writer, *kind.pictures);
        writer.EndObject();
    }
    if (kind.rules) {
        WriteTrue(writer, "unscaled", kind.rules->unscaled);
        WriteTrue(writer, "bones", kind.rules->bones);
        WriteTrue(writer, "front", kind.rules->front);
        if (kind.rules->groundMetres) {
            writer.Key("ground_metres");
            writer.Double(*kind.rules->groundMetres);
        }
        if (!kind.rules->nodes.empty()) {
            writer.Key("nodes");
            writer.BeginArray();
            for (const ModelRules::Node& node : kind.rules->nodes) {
                writer.BeginObject();
                WriteText(writer, "name", node.name);
                WriteWords(writer, "without", node.without);
                writer.EndObject();
            }
            writer.EndArray();
        }
    }
    if (!kind.moves.empty()) WriteNames(writer, "moves", kind.moves);
    if (kind.markers) {
        writer.Key("markers");
        writer.BeginObject();
        WritePlace(writer, kind.markers->place);
        WriteEvents(writer, kind.markers->events);
        writer.EndObject();
    }
    if (kind.sounds) {
        writer.Key("sounds");
        writer.BeginObject();
        WritePlace(writer, kind.sounds->place);
        WriteNames(writer, "groups", kind.sounds->groups);
        WriteEvents(writer, kind.sounds->events);
        writer.Key("from");
        writer.BeginObject();
        WriteText(writer, "path", kind.sounds->from);
        WriteText(writer, "markers", kind.sounds->markersMember);
        WriteText(writer, "sounds", kind.sounds->soundsMember);
        writer.EndObject();
        writer.EndObject();
    }
    writer.EndObject();
}

// What a map is made of, for the editor to open a new one: ParseScene, ParseArena and ParseExpedition read these once the
// places are filled in. Its expedition is what the room's list shows, by its name.
constexpr std::string_view kNewMap = R"({
  "files": [
    {"path": "scenes/{id}.json", "register": {"type": "text", "id": "object_fps_pvp.scene.{id}"},
     "content": {"version": 1, "id": "{id}", "objects": []}},
    {"path": "maps/{id}.json", "register": {"type": "text", "id": "object_fps_pvp.arena.{id}"},
     "index": {"file": "maps/arenas.json", "member": "arenas"},
     "content": {"version": 5, "id": "{id}", "width": "{width}", "depth": "{depth}", "map": "object_fps_pvp.map.{id}",
                 "scene": "scenes/{id}.json", "kill_height": -10, "spawns": "{spawns}"}},
    {"path": "expeditions/{id}.json", "register": {"type": "text", "id": "object_fps_pvp.expedition.{id}"},
     "index": {"file": "expeditions/expeditions.json", "member": "expeditions"},
     "content": {"version": 5, "id": "{id}", "name": "{name}", "legs": [{"arena": "{id}", "stage": "field"}],
                 "after_last": "leave", "after_failure": {"leave": true}}}
  ],
  "terrain": {"map": "object_fps_pvp.map.{id}", "region": "object_fps_pvp.map.{id}.{file}", "folder": "maps/{id}",
              "source": "maps-src/{id}", "cell": 0.5}
})";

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
        if (placeable.route) WriteRoute(writer, *placeable.route);
        WriteConnections(writer, kind.scene);
        // One of it may have another's state (scene-format 3.2).
        WriteTrue(writer, "state", kind.scene.onOff);
        if (!kind.scene.starts.empty()) WriteText(writer, "starts", kind.scene.starts);
        writer.EndObject();
    }
    writer.EndArray();
    writer.Key("records");
    writer.BeginArray();
    for (const RecordNote& record : ContentRecords()) WriteRecord(writer, record);
    writer.EndArray();
    writer.Key("assets");
    writer.BeginObject();
    writer.Key("kinds");
    writer.BeginArray();
    for (const AssetKind& kind : AssetKinds()) WriteAsset(writer, kind);
    writer.EndArray();
    writer.EndObject();
    // Where a field that is listened to finds how loud its group is.
    writer.Key("sound_groups");
    writer.BeginObject();
    WriteText(writer, "record", present::SoundRecord().files.name);
    WriteText(writer, "field", present::kSoundGroupsField);
    writer.EndObject();
    const auto newMap = Json::Parse(kNewMap);
    GYO_ASSERT(newMap.has_value());
    writer.Key("new_map");
    Json::WriteValue(writer, newMap->Root());
    writer.EndObject();
    const bool written = writer.Finish().has_value();
    GYO_ASSERT(written && "the game's own words and numbers are JSON");
    text += '\n';
    return text;
}

} // namespace object_fps_pvp::world
