// The game's description for the level editor (games/object_fps_pvp/editor/description.json, as committed; that it is
// what gyo_object_fps_pvp-inspect writes is object_fps_pvp.description's to say), read as the editor reads it: what it
// says a field may be is what the game takes. Every field of every kind is tried, from the description alone: a kind or
// a field added to it is tried without a line here.
#include <doctest/doctest.h>

#include "SceneFieldSupport.hpp"
#include "WorldTestSupport.hpp"

#include "object_fps_pvp/sim/Arena.hpp"
#include "object_fps_pvp/world/Scene.hpp"

#include "engine/json/Document.hpp"
#include "engine/json/Writer.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

using namespace object_fps_pvp::test;

namespace {

namespace Json = GYO::Engine::Json;

const Json::Document& Description() {
    static const Json::Document document = [] {
        auto read = Json::Parse(ContentFolder::ReadText(PVP_DESCRIPTION));
        REQUIRE_MESSAGE(read.has_value(), "no JSON at " PVP_DESCRIPTION);
        return std::move(read).value();
    }();
    return document;
}

Json::ObjectView Object(const Json::Value& value) {
    const auto object = value.AsObject();
    REQUIRE(object.has_value());
    return object.value();
}
Json::Value The(const Json::ObjectView& object, const std::string& name) {
    const auto value = object.Find(name);
    REQUIRE_MESSAGE(value.has_value(), "no member " << name);
    return *value;
}
std::string Text(const Json::ObjectView& object, const std::string& name) { return std::string(The(object, name).AsString().value()); }
std::optional<double> Bound(const Json::ObjectView& field, const std::string& name) {
    const auto value = field.Find(name);
    return value ? std::optional<double>(value->AsDouble().value()) : std::nullopt;
}
bool Says(const Json::ObjectView& field, const std::string& name) {
    const auto value = field.Find(name);
    return value && value->AsBool().value();
}

// The kinds the editor can place.
std::vector<Json::ObjectView> Kinds() {
    std::vector<Json::ObjectView> kinds;
    const auto array = The(Object(Description().Root()), "placeable").AsArray();
    REQUIRE(array.has_value());
    for (const auto kind : array.value()) kinds.push_back(Object(kind));
    REQUIRE(!kinds.empty());
    return kinds;
}

std::string Written(const Json::Value& value) {
    std::string text;
    Json::Writer writer(text);
    Json::WriteValue(writer, value);
    REQUIRE(writer.Finish().has_value());
    return text;
}
std::string Number(const double number, const bool whole) {
    std::string text;
    Json::Writer writer(text);
    if (whole) {
        writer.Int(std::llround(number));
    } else {
        writer.Double(number);
    }
    REQUIRE(writer.Finish().has_value());
    return text;
}

// An object's data, as (member, value): a member taken out is one not written.
using Data = std::vector<std::pair<std::string, std::string>>;
std::string Written(const Data& data) {
    std::string text;
    for (const auto& [name, value] : data) text += (text.empty() ? "\"" : ", \"") + name + "\": " + value;
    return "{" + text + "}";
}
Data With(Data data, const std::string& name, const std::string& value) {
    const auto at = std::find_if(data.begin(), data.end(), [&](const auto& member) { return member.first == name; });
    if (at == data.end()) {
        data.emplace_back(name, value);
    } else {
        at->second = value;
    }
    return data;
}
Data Without(Data data, const std::string& name) {
    std::erase_if(data, [&](const auto& member) { return member.first == name; });
    return data;
}

std::vector<Json::ObjectView> Fields(const Json::ObjectView& of) {
    std::vector<Json::ObjectView> fields;
    const auto array = The(of, "fields").AsArray();
    REQUIRE(array.has_value());
    for (const auto field : array.value()) fields.push_back(Object(field));
    return fields;
}

// The ids of one of the description's lists, read as the editor reads them (game-contract 2.1).
std::vector<std::string> ReadList(const std::string& name) {
    const Json::ObjectView root = Object(Description().Root());
    const Json::ObjectView list = Object(The(Object(The(root, "lists")), name));
    const std::filesystem::path content = std::filesystem::path(PVP_DESCRIPTION).parent_path().parent_path() / Text(root, "content");
    const auto parsed = [](const std::filesystem::path& file) {
        auto document = Json::Parse(ContentFolder::ReadText(file));
        REQUIRE_MESSAGE(document.has_value(), "no JSON at " << file.string());
        return std::move(document).value();
    };
    std::vector<std::string> ids;
    if (list.Find("catalog_type")) {
        const Json::Document catalog = parsed(content / "asset_catalog.json");
        const auto assets = The(Object(catalog.Root()), "assets").AsArray();
        REQUIRE(assets.has_value());
        for (const auto asset : assets.value()) {
            if (Text(Object(asset), "type") == Text(list, "catalog_type")) ids.push_back(Text(Object(asset), "id"));
        }
        return ids;
    }
    const std::filesystem::path index = content / Text(list, "index");
    const Json::Document files = parsed(index);
    const auto names = The(Object(files.Root()), Text(list, "member")).AsArray();
    REQUIRE(names.has_value());
    for (const auto file : names.value()) {
        const Json::Document one = parsed(index.parent_path() / std::string(file.AsString().value()));
        ids.push_back(Text(Object(one.Root()), "id"));
    }
    return ids;
}

// The data a kind's new object has: each field's initial value, or one its type takes; without the optional ones. raw:
// what the raw fields hold, which only the game knows.
Data NewData(const Json::ObjectView& of, const std::map<std::string, std::string>& raw);
std::string NewValue(const Json::ObjectView& field, const std::map<std::string, std::string>& raw) {
    if (const auto initial = field.Find("initial")) return Written(*initial);
    const std::string type = Text(field, "type");
    if (type == "position") return "[1.5, 0.0, -2.5]";
    if (type == "text" || type == "id") return "\"a\"";
    if (type == "reference") {
        const std::vector<std::string> ids = ReadList(Text(field, "list"));
        REQUIRE_MESSAGE(!ids.empty(), "[pvp-description-list] nothing in " << Text(field, "list"));
        return "\"" + ids.front() + "\"";
    }
    if (type == "group") return Written(NewData(field, raw));
    if (type == "raw") {
        const auto known = raw.find(Text(field, "name"));
        REQUIRE_MESSAGE(known != raw.end(), "the test knows no value of the raw field " << Text(field, "name"));
        return known->second;
    }
    // A number without an initial value: just inside its range, or 1.
    const auto above = Bound(field, "above");
    return Number(above ? *above + 1.0 : Bound(field, "min").value_or(1.0), type == "integer");
}
Data NewData(const Json::ObjectView& of, const std::map<std::string, std::string>& raw) {
    Data data;
    for (const Json::ObjectView& field : Fields(of)) {
        if (!Says(field, "optional")) data.emplace_back(Text(field, "name"), NewValue(field, raw));
    }
    return data;
}

// A value of a field and whether the description says the game takes it.
struct Tried final {
    std::string value;
    bool taken = false;
};

// A step off a bound that a float still sees.
double Off(const double bound, const double way) { return bound + way * 1e-6 * std::max(1.0, std::abs(bound)); }

std::vector<Tried> NumbersOf(const Json::ObjectView& field, const bool whole) {
    std::vector<Tried> tried;
    const auto number = [&](const double value, const bool taken) { tried.push_back({Number(value, whole), taken}); };
    const auto off = [&](const double bound, const double way) { return whole ? bound + way : Off(bound, way); };
    const std::optional<double> min = Bound(field, "min");
    const std::optional<double> max = Bound(field, "max");
    const std::optional<double> above = Bound(field, "above");
    if (min) {
        number(*min, true);
        number(off(*min, -1.0), false);
    }
    if (max) {
        number(*max, true);
        number(off(*max, 1.0), false);
    }
    if (above) {
        number(*above, false);
        number(off(*above, 1.0), true);
    }
    // A bound the game has and the description does not say.
    if (!min && !above) number(-1e6, true);
    if (!max) number(1e6, true);
    if (Says(field, "nonzero")) {
        number(0.0, false);
    } else if (min.value_or(-1.0) <= 0.0 && max.value_or(1.0) >= 0.0 && above.value_or(-1.0) < 0.0) {
        number(0.0, true);
    }
    if (whole) tried.push_back({Number(min.value_or(0.0) + 0.5, false), false});
    tried.push_back({"\"1\"", false});
    return tried;
}

std::vector<Tried> ThreeOf(const std::vector<std::pair<double, bool>>& numbers) {
    std::vector<Tried> tried{{"[0.5, 0.5]", false}, {"[0.5, 0.5, 0.5, 0.5]", false}, {"0.5", false}};
    for (const auto& [number, taken] : numbers) {
        const std::string value = Number(number, false);
        tried.push_back({"[" + value + ", 0.5, 0.5]", taken});
        tried.push_back({"[0.5, " + value + ", 0.5]", taken});
        tried.push_back({"[0.5, 0.5, " + value + "]", taken});
    }
    return tried;
}

std::vector<Tried> ValuesOf(const Json::ObjectView& field, const std::map<std::string, std::string>& raw);
std::vector<Tried> GroupsOf(const Json::ObjectView& group, const std::map<std::string, std::string>& raw) {
    const Data whole = NewData(group, raw);
    std::vector<Tried> tried{{Written(whole), true}, {Written(With(whole, "no_such_member", "1")), false}, {"1", false}};
    for (const Json::ObjectView& field : Fields(group)) {
        const std::string name = Text(field, "name");
        tried.push_back({Written(Without(whole, name)), Says(field, "optional")});
        for (const Tried& value : ValuesOf(field, raw)) tried.push_back({Written(With(whole, name, value.value)), value.taken});
    }
    return tried;
}

std::vector<Tried> ValuesOf(const Json::ObjectView& field, const std::map<std::string, std::string>& raw) {
    const std::string type = Text(field, "type");
    if (type == "number" || type == "angle") return NumbersOf(field, false);
    if (type == "integer") return NumbersOf(field, true);
    if (type == "boolean") return {{"true", true}, {"false", true}, {"1", false}};
    if (type == "text") {
        const auto most = static_cast<std::size_t>(Bound(field, "max_bytes").value());
        return {{"\"" + std::string(most, 'a') + "\"", true}, {"\"" + std::string(most + 1, 'a') + "\"", false}, {"1", false}};
    }
    if (type == "id") {
        const auto most = static_cast<std::size_t>(Bound(field, "max_bytes").value());
        std::vector<Tried> tried{{"\"" + std::string(most, 'a') + "\"", true}, {"\"" + std::string(most + 1, 'a') + "\"", false}, {"\"az_09\"", true}, {"1", false}};
        for (const std::string other : {"", "A", "a-b", "a.b", "a b", "a/b", "あ"}) tried.push_back({"\"" + other + "\"", false});
        return tried;
    }
    if (type == "choice") {
        std::vector<Tried> tried{{"\"no_such_choice\"", false}};
        const auto choices = The(field, "choices").AsArray();
        for (const auto choice : choices.value()) tried.push_back({Written(The(Object(choice), "value")), true});
        return tried;
    }
    if (type == "reference") {
        // What is in none of them is the kind's to say: a merchant or a cutscene the content does not have is taken.
        std::vector<Tried> tried{{"1", false}};
        for (const std::string& id : ReadList(Text(field, "list"))) tried.push_back({"\"" + id + "\"", true});
        return tried;
    }
    if (type == "position") return ThreeOf({{-1e4, true}, {1e4, true}});
    if (type == "size") return ThreeOf({{0.0, false}, {Off(0.0, 1.0), true}, {1e4, true}});
    if (type == "color") return ThreeOf({{0.0, true}, {1.0, true}, {Off(0.0, -1.0), false}, {Off(1.0, 1.0), false}});
    if (type == "group") return GroupsOf(field, raw);
    if (type == "raw") return {};
    FAIL("the test tries no values of the type " << type);
    return {};
}

// Every {"ja", "en"} under the value has both; where: the way to it.
void BothLanguages(const Json::Value& value, const std::string& where, std::size_t& seen) {
    if (const auto array = value.AsArray()) {
        std::size_t index = 0;
        for (const auto item : array.value()) BothLanguages(item, where + "[" + std::to_string(index++) + "]", seen);
        return;
    }
    const auto object = value.AsObject();
    if (!object) return;
    for (const auto member : object.value()) {
        const std::string at = where + "." + std::string(member.key);
        if (member.key == "label" || member.key == "help") {
            const Json::ObjectView words = Object(member.value);
            for (const std::string language : {"ja", "en"}) {
                const auto text = words.Find(language);
                CHECK_MESSAGE((text && !text->AsString().value().empty()), "[pvp-description-words] " << at << " has no " << language);
            }
            ++seen;
        } else {
            BothLanguages(member.value, at, seen);
        }
    }
}

} // namespace

TEST_CASE("world: description: what it says a field may be is what the game takes") {
    // What only the game knows of a raw field, by kind.
    const std::map<std::string, std::map<std::string, std::string>> raw{{"pickups", {{"content", R"({"item": "nails", "count": 1})"}}}};
    OwnTables tables;
    // The loot tables of the description's list, each of one item: how many a table gives next to the slots there are is no
    // field's to say.
    tables.loot.clear();
    for (const std::string& id : ReadList("loot_tables")) {
        tables.loot.emplace_back();
        tables.loot.back().id = id;
        tables.loot.back().maxItems = 1;
    }
    tables.monsterSpawns.clear();
    for (const std::string& id : ReadList("monster_spawns")) tables.monsterSpawns.push_back({.id = id, .character = 1});
    for (const Json::ObjectView& kind : Kinds()) {
        const std::string name = Text(kind, "kind");
        const auto firstId = static_cast<std::uint32_t>(The(kind, "first_id").AsUint64().value());
        const auto known = raw.find(name);
        // The kind's data is read as a group's fields are; its values name what was tried when the game says otherwise.
        for (const Tried& tried : GroupsOf(kind, known == raw.end() ? std::map<std::string, std::string>{} : known->second)) {
            std::string error;
            const bool taken = PW::ParseScene(SceneOf(ObjectOf(firstId, name, tried.value)), PW::SceneKinds(), tables.Named(), error).has_value();
            CHECK_MESSAGE(taken == tried.taken, "[pvp-description-range] " << name << " " << tried.value << ": the description says "
                                                                          << std::string(tried.taken ? "taken" : "refused") << "; the game: " << (taken ? std::string("taken") : error));
        }
    }
}

TEST_CASE("world: description: where it says the content, the maps and the player's size are is where the game reads them") {
    // The way is from the game's folder, where the description is in editor/.
    const Json::ObjectView root = Object(Description().Root());
    const std::filesystem::path content = std::filesystem::path(PVP_DESCRIPTION).parent_path().parent_path() / Text(root, "content");
    CHECK_MESSAGE(std::filesystem::equivalent(content, PVP_SHIPPED_ROOT), "[pvp-description-content] the content is not at " << content.string());

    std::string error;
    const auto arenas = object_fps_pvp::sim::ParseArenaList(ContentFolder::ReadText(content / Text(root, "maps")), error);
    REQUIRE_MESSAGE(arenas.has_value(), "[pvp-description-content] the maps: " << error);
    CHECK(arenas->size() == ShippedContent()->arenas.size());

    // The character the game plays, which the content names.
    const auto& played = ShippedContent()->characters.Player();
    const Json::ObjectView player = Object(The(root, "player"));
    const std::string file = Text(player, "file");
    CHECK_MESSAGE(file == "characters/" + played.name + "/character.json", "[pvp-description-content] the player's file is " << file);
    const auto character = Json::Parse(ContentFolder::ReadText(content / file));
    REQUIRE(character.has_value());
    const auto size = [&](const std::string& way) {
        Json::Value at = character.value().Root();
        std::size_t from = 0;
        while (from <= way.size()) {
            const std::size_t dot = std::min(way.find('.', from), way.size());
            at = The(Object(at), way.substr(from, dot - from));
            from = dot + 1;
        }
        return static_cast<float>(at.AsDouble().value());
    };
    CHECK_MESSAGE(size(Text(player, "height")) == played.bodySize.height, "[pvp-description-content] the player's height");
    CHECK_MESSAGE(size(Text(player, "radius")) == played.bodySize.radius, "[pvp-description-content] the player's radius");
}

TEST_CASE("world: description: every kind of the game the editor places is in it, once") {
    // The rooms behind portals: their fields for the editor come with their own picture (portal declaration 6.1).
    const std::set<std::string> untold{"portal_shells", "portal_rooms"};
    std::vector<std::string> told;
    for (const Json::ObjectView& kind : Kinds()) told.push_back(Text(kind, "kind"));
    std::vector<std::string> played;
    for (const PW::SceneKind& kind : PW::SceneKinds()) {
        if (!untold.contains(kind.name)) played.push_back(kind.name);
    }
    CHECK_MESSAGE(told == played, "[pvp-description-kinds] the description has " << told.size() << " kinds, the game " << played.size());

    // Each kind's new objects have ids of their own to begin from.
    std::set<double> first;
    for (const Json::ObjectView& kind : Kinds()) {
        CHECK_MESSAGE(first.insert(*Bound(kind, "first_id")).second, "[pvp-description-kinds] two kinds begin at the first_id of " << Text(kind, "kind"));
    }
}

TEST_CASE("world: description: the box a monster point is drawn as holds every monster one can bring out") {
    // The editor tells by it whether there is room.
    const PW::GameContent& content = *ShippedContent();
    REQUIRE_FALSE(content.monsterSpawns.empty());
    for (const Json::ObjectView& kind : Kinds()) {
        if (Text(kind, "kind") != "monsters") continue;
        std::vector<double> size;
        const auto along = The(Object(The(kind, "box")), "size").AsArray();
        for (const auto axis : along.value()) size.push_back(axis.AsDouble().value());
        REQUIRE(size.size() == 3);
        for (const PW::MonsterSpawn& spawn : content.monsterSpawns) {
            const auto& body = content.characters.Of(spawn.character).bodySize;
            const bool holds = size[0] >= 2.0F * body.radius && size[1] >= body.height && size[2] >= 2.0F * body.radius;
            CHECK_MESSAGE(holds, "[pvp-description-monster-box] '" << spawn.id << "' is larger than the box of Monsters.cpp's PlaceableMonster");
        }
        return;
    }
    FAIL("no kind 'monsters'");
}

TEST_CASE("world: description: a list has what the shipped scenes name of it") {
    std::vector<std::string> loot;
    for (const PW::LootTable& table : ShippedContent()->loot) loot.push_back(table.id);
    CHECK_MESSAGE(ReadList("loot_tables") == loot, "[pvp-description-list] the loot tables are not the game's");
    std::vector<std::string> spawns;
    for (const PW::MonsterSpawn& spawn : ShippedContent()->monsterSpawns) spawns.push_back(spawn.id);
    CHECK_MESSAGE(ReadList("monster_spawns") == spawns, "[pvp-description-list] the monsters' spawns are not the game's");

    // By kind, the fields that name something of a list.
    std::map<std::string, std::vector<std::pair<std::string, std::string>>> references;
    for (const Json::ObjectView& kind : Kinds()) {
        for (const Json::ObjectView& field : Fields(kind)) {
            if (Text(field, "type") == "reference") references[Text(kind, "kind")].emplace_back(Text(field, "name"), Text(field, "list"));
        }
    }
    std::map<std::string, std::size_t> named;
    for (const auto& arena : ShippedContent()->arenas) {
        if (!arena.scene) continue;
        const auto scene = Json::Parse(ContentFolder::ReadText(std::filesystem::path(PVP_CONTENT_ROOT) / *arena.scene));
        REQUIRE(scene.has_value());
        const auto objects = The(Object(scene.value().Root()), "objects").AsArray();
        for (const auto item : objects.value()) {
            const Json::ObjectView object = Object(item);
            const Json::ObjectView data = Object(The(object, "data"));
            for (const auto& [field, list] : references[Text(object, "set")]) {
                if (!data.Find(field)) continue;
                const std::vector<std::string> ids = ReadList(list);
                CHECK_MESSAGE(std::find(ids.begin(), ids.end(), Text(data, field)) != ids.end(),
                              "[pvp-description-list] '" << Text(data, field) << "' is not in " << list);
                ++named[list];
            }
        }
    }
    for (const std::string list : {"merchants", "timelines"}) {
        CHECK_MESSAGE(named[list] > 0, "no shipped scene names something of " << list << ": nothing says where that list is");
    }
}

TEST_CASE("world: description: the fields a kind is placed and drawn by are there, of the types the editor asks for") {
    for (const Json::ObjectView& kind : Kinds()) {
        std::map<std::string, std::string> types;
        for (const Json::ObjectView& field : Fields(kind)) types[Text(field, "name")] = Text(field, "type");
        const auto names = [&](const std::string& member, const Json::Value& value, const std::string& type) {
            const std::string field(value.AsString().value());
            CHECK_MESSAGE(types[field] == type, "[pvp-description-names] " << Text(kind, "kind") << ": " << member << " names '" << field << "', no "
                                                                          << type << " field of it");
        };
        names("at", The(kind, "at"), "position");
        names("yaw", The(kind, "yaw"), "angle");
        const Json::ObjectView box = Object(The(kind, "box"));
        const Json::Value size = The(box, "size");
        if (size.AsString()) names("box.size", size, "size");
        if (const auto three = size.AsArray()) {
            for (const auto one : three.value()) {
                if (one.AsString()) names("box.size", one, "number");
            }
        }
        if (The(box, "color").AsString()) names("box.color", The(box, "color"), "color");
    }
}

TEST_CASE("world: description: every kind names its icon") {
    for (const Json::ObjectView& kind : Kinds()) {
        const auto icon = kind.Find("icon");
        CHECK_MESSAGE((icon && icon->AsString() && !icon->AsString().value().empty()), "[pvp-description-icon] " << Text(kind, "kind") << " names no icon");
    }
}

TEST_CASE("world: description: every word is in both languages") {
    std::size_t seen = 0;
    BothLanguages(Description().Root(), "description", seen);
    CHECK(seen > 0);
}
