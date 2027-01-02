// The game's description for the level editor (games/object_fps_pvp/editor/description.json, as committed; that it is
// what gyo_object_fps_pvp-inspect writes is object_fps_pvp.description's to say), read as the editor reads it: what it
// says a field may be is what the game takes. Every field of every kind, and of every kind of file (its records), is tried,
// from the description alone: a field added to it is tried without a line here.
#include <doctest/doctest.h>

#include "SceneFieldSupport.hpp"
#include "WorldTestSupport.hpp"

#include "object_fps_pvp/present/Controls.hpp"
#include "object_fps_pvp/present/SoundCues.hpp"
#include "object_fps_pvp/sim/Arena.hpp"
#include "object_fps_pvp/sim/EffectDefinition.hpp"
#include "object_fps_pvp/sim/ItemDefinition.hpp"
#include "object_fps_pvp/sim/WeaponRules.hpp"
#include "object_fps_pvp/world/ContentCheck.hpp"
#include "object_fps_pvp/world/Expeditions.hpp"
#include "object_fps_pvp/world/Loot.hpp"
#include "object_fps_pvp/world/Merchants.hpp"
#include "object_fps_pvp/world/Props.hpp"
#include "object_fps_pvp/world/Quests.hpp"
#include "object_fps_pvp/world/Scene.hpp"

#include "engine/json/Document.hpp"
#include "engine/json/Writer.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <functional>
#include <limits>
#include <map>
#include <optional>
#include <regex>
#include <set>
#include <string>
#include <string_view>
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
std::string Text(const Json::ObjectView& object, const std::string& name, const std::string& otherwise) { return object.Find(name) ? Text(object, name) : otherwise; }
std::optional<double> Bound(const Json::ObjectView& field, const std::string& name) {
    const auto value = field.Find(name);
    return value ? std::optional<double>(value->AsDouble().value()) : std::nullopt;
}
bool Says(const Json::ObjectView& field, const std::string& name) {
    const auto value = field.Find(name);
    return value && value->AsBool().value();
}

std::vector<Json::ObjectView> Objects(const Json::Value& value) {
    std::vector<Json::ObjectView> objects;
    const auto array = value.AsArray();
    REQUIRE(array.has_value());
    for (const auto item : array.value()) objects.push_back(Object(item));
    REQUIRE(!objects.empty());
    return objects;
}
// The kinds the editor can place, and the kinds of file it can change.
std::vector<Json::ObjectView> Kinds() { return Objects(The(Object(Description().Root()), "placeable")); }
std::vector<Json::ObjectView> Records() { return Objects(The(Object(Description().Root()), "records")); }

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

using FieldList = std::vector<Json::ObjectView>;
// The fields of a kind, a group, or what the cases of a one_of share (which may be none).
FieldList Fields(const Json::ObjectView& of) {
    return The(of, "fields").AsArray().value().Size() == 0 ? FieldList{} : Objects(The(of, "fields"));
}
Json::ObjectView Field(const FieldList& fields, const std::string& name) {
    const auto found = std::find_if(fields.begin(), fields.end(), [&](const Json::ObjectView& field) { return Text(field, "name") == name; });
    REQUIRE_MESSAGE(found != fields.end(), "no field " << name);
    return *found;
}
// All a one_of has when it is this case.
FieldList FieldsOf(const Json::ObjectView& oneOf, const Json::ObjectView& which) {
    FieldList fields = Fields(oneOf);
    for (const Json::ObjectView& field : Fields(which)) fields.push_back(field);
    return fields;
}

std::filesystem::path Content() {
    return std::filesystem::path(PVP_DESCRIPTION).parent_path().parent_path() / Text(Object(Description().Root()), "content");
}

// Where one of the description's lists is: of its lists, or a kind of file (data-contract 1).
Json::ObjectView Listed(const std::string& name) {
    if (const auto list = Object(The(Object(Description().Root()), "lists")).Find(name)) return Object(*list);
    for (const Json::ObjectView& record : Records()) {
        if (Text(record, "name") == name) return Object(The(record, "files"));
    }
    FAIL("no list " << name);
    return Object(Description().Root());
}

// Whether a path or an id is written this way, by which a kind of assets says where its own are. A set has one name in both.
bool IsWritten(std::string way, const std::string& text) {
    way = std::regex_replace(way, std::regex("\\."), "\\.");
    way = std::regex_replace(way, std::regex("\\{file\\}"), "[^/ ]+");
    way = std::regex_replace(way, std::regex("\\{name\\}"), "[a-z0-9_.]+");
    way = std::regex_replace(way, std::regex("\\{owner\\}"), "([a-z0-9_]+)", std::regex_constants::format_first_only);
    way = std::regex_replace(way, std::regex("\\{owner\\}"), "\\1");
    return std::regex_match(text, std::regex(way));
}
bool IsAt(const Json::ObjectView& place, const Json::ObjectView& asset) {
    return IsWritten(Text(place, "path") + " " + Text(place, "id"), Text(asset, "path") + " " + Text(asset, "id"));
}
std::vector<Json::ObjectView> AssetKinds() { return Objects(The(Object(The(Object(Description().Root()), "assets")), "kinds")); }

// The ids of a list, or its files as it names them (files), read as the editor reads them (game-contract 2.1).
std::vector<std::string> ReadList(const std::string& name, const bool files = false) {
    const Json::ObjectView list = Listed(name);
    const std::filesystem::path content = Content();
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
        const auto isListed = [&](const Json::ObjectView& asset) {
            if (Text(asset, "type") != Text(list, "catalog_type")) return false;
            const auto only = list.Find("asset_kind");
            if (!only) return true;
            std::set<std::string> names;
            const Json::ArrayView written = only->AsArray().value();
            for (const Json::Value one : written) names.emplace(one.AsString().value());
            const std::vector<Json::ObjectView> kinds = AssetKinds();
            return std::ranges::any_of(kinds, [&](const Json::ObjectView& kind) { return names.contains(Text(kind, "name")) && IsAt(kind, asset); });
        };
        for (const auto asset : assets.value()) {
            if (isListed(Object(asset))) ids.push_back(Text(Object(asset), "id"));
        }
        return ids;
    }
    const std::filesystem::path index = content / Text(list, "index");
    const Json::Document listing = parsed(index);
    const auto names = The(Object(listing.Root()), Text(list, "member")).AsArray();
    REQUIRE(names.has_value());
    for (const auto file : names.value()) {
        if (files) {
            ids.emplace_back(file.AsString().value());
            continue;
        }
        const Json::Document one = parsed(index.parent_path() / std::string(file.AsString().value()));
        ids.push_back(Text(Object(one.Root()), "id"));
    }
    return ids;
}
// What a reference field's file may write.
std::vector<std::string> Named(const Json::ObjectView& field) { return ReadList(Text(field, "list"), field.Find("written").has_value()); }

// A file of a kind, by what a reference field writes of it.
Json::ObjectView RecordNamed(const Json::ObjectView& field, const std::string& written) {
    static std::map<std::string, Json::Document> files;
    const std::string list = Text(field, "list");
    const std::vector<std::string> names = Named(field);
    const auto found = std::find(names.begin(), names.end(), written);
    REQUIRE_MESSAGE(found != names.end(), written << " is not in " << list);
    const std::string file = ReadList(list, true)[static_cast<std::size_t>(found - names.begin())];
    const std::filesystem::path path = (Content() / Text(Listed(list), "index")).parent_path() / file;
    if (!files.contains(path.string())) files.emplace(path.string(), Json::Parse(ContentFolder::ReadText(path)).value());
    return Object(files.at(path.string()).Root());
}
FieldList FieldsOfRecord(const std::string& name) {
    for (const Json::ObjectView& record : Records()) {
        if (Text(record, "name") == name) return Fields(record);
    }
    FAIL("no kind of file " << name);
    return {};
}
// Whether the way of a when is there to its end, from an object of the fields (data-contract 2.2).
bool Reaches(const FieldList& fields, const Json::ObjectView& object, const std::string& way) {
    const std::size_t dot = way.find('.');
    const std::string name = way.substr(0, dot);
    const auto value = object.Find(name);
    if (!value || dot == std::string::npos) return value.has_value();
    const Json::ObjectView field = Field(fields, name);
    const std::string rest = way.substr(dot + 1);
    if (Text(field, "type") != "reference") return Reaches(Fields(field), Object(*value), rest);
    return Reaches(FieldsOfRecord(Text(field, "list")), RecordNamed(field, std::string(value->AsString().value())), rest);
}
bool Reaches(const FieldList& fields, const Data& data, const std::string& way) {
    const auto object = Json::Parse(Written(data));
    REQUIRE(object.has_value());
    return Reaches(fields, Object(object.value().Root()), way);
}

// The data a kind's new object has: each field's initial value, or one its type takes; without the optional ones and
// those whose when is not there. raw: what the raw fields hold, which only the game knows, and any other whose initial
// value a rule would refuse here; an optional field it names is there too (the game wants one of some, which is a rule's
// to say), with "" as its type has it. data: what is said already.
Data NewData(const FieldList& fields, const std::map<std::string, std::string>& raw, Data data = {});
std::string ListOf(const Json::ObjectView& list, std::size_t count, const std::map<std::string, std::string>& raw);
std::string NewValue(const Json::ObjectView& field, const std::map<std::string, std::string>& raw) {
    if (const auto known = raw.find(Text(field, "name", "")); known != raw.end() && !known->second.empty()) return known->second;
    if (const auto initial = field.Find("initial")) return Written(*initial);
    const std::string type = Text(field, "type");
    if (type == "position") return "[1.5, 0.0, -2.5]";
    if (type == "text" || type == "id") return "\"a\"";
    // As it is written for a new one, so no two of an object are of one line id.
    if (type == "line") return R"({"line": ")" + Text(field, "line") + R"(", "text": "a"})";
    if (type == "mark") return "true";
    if (type == "one_of") return Written(NewData(FieldsOf(field, Objects(The(field, "cases")).front()), raw));
    if (type == "list") return ListOf(field, static_cast<std::size_t>(Bound(field, "min").value_or(0.0)), raw);
    if (type == "reference") {
        const std::vector<std::string> ids = Named(field);
        // The shipped content may have none of a kind yet: any name then, which a reader that knows the list refuses.
        return "\"" + (ids.empty() ? "a" : ids.front()) + "\"";
    }
    if (type == "group") return Written(NewData(Fields(field), raw));
    if (type == "raw") FAIL("the test knows no value of the raw field " << Text(field, "name"));
    // A number without an initial value: just inside its range, or 1.
    const auto above = Bound(field, "above");
    return Number(above ? *above + 1.0 : Bound(field, "min").value_or(1.0), type == "integer");
}
bool Has(const Data& data, const std::string& name) {
    return std::any_of(data.begin(), data.end(), [&](const auto& member) { return member.first == name; });
}
Data NewData(const FieldList& fields, const std::map<std::string, std::string>& raw, Data data) {
    for (const Json::ObjectView& field : fields) {
        const std::string name = Text(field, "name");
        if ((Says(field, "optional") && !raw.contains(name)) || Has(data, name) || (field.Find("when") && !Reaches(fields, data, Text(field, "when")))) continue;
        data.emplace_back(name, NewValue(field, raw));
    }
    return data;
}

// What the last of a list is: as each of it is, but that no other has its name when no two may.
std::string LastOf(const Json::ObjectView& list, const std::size_t place, const std::string& value, const std::map<std::string, std::string>& raw) {
    if (!list.Find("unique")) return value;
    const Json::ObjectView of = Object(The(list, "of"));
    const FieldList fields = Text(of, "type") == "one_of" ? FieldsOf(of, Objects(The(of, "cases")).front()) : Fields(of);
    return Written(With(NewData(fields, raw), Text(list, "unique"), "\"e" + std::to_string(place) + "\""));
}
std::string ListOf(const Json::ObjectView& list, const std::size_t count, const std::map<std::string, std::string>& raw) {
    std::string text;
    for (std::size_t i = 0; i < count; ++i) text += (i == 0 ? "" : ", ") + LastOf(list, i, NewValue(Object(The(list, "of")), raw), raw);
    return "[" + text + "]";
}

// A value of a field and whether the description says the game takes it.
struct Tried final {
    std::string value;
    bool taken = false;
    // The name of the object (none: "") a member the description does not list was put in.
    std::optional<std::string> unlistedIn = std::nullopt;
    // What the others of its object change one thing of.
    bool isWhole = false;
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
    if (const auto decimals = Bound(field, "decimals")) {
        // Every last decimal there is up to 100, by the number: many a one times the unit is not a whole number.
        const double unit = std::pow(10.0, *decimals);
        const double least = std::round(min.value_or(0.0) * unit);
        for (double count = 0.0; count <= 100.0 * unit; count += 7.0) number((least + count) / unit, true);
        number(min.value_or(0.0) + 0.5 / unit, false);
        number(min.value_or(0.0) + 16.0 + 1.5 / unit, false);
    }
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

// A member the description does not list.
constexpr std::string_view kUnlisted = "no_such_member";

std::vector<Tried> ValuesOf(const Json::ObjectView& field, const std::map<std::string, std::string>& raw);
// The field whose greatest value is held down further by what only the game knows (a rule): all that the table gives.
// LootTests has it.
bool GreatestIsTheGames(const std::string& name) { return name == "rolls"; }

// object: its name, or none.
std::vector<Tried> GroupsOf(const FieldList& fields, const std::map<std::string, std::string>& raw, const std::string& object = {}) {
    // Where a when walks through a reference: what is there is another with each thing it may name.
    std::string from;
    for (const Json::ObjectView& field : fields) {
        if (const auto when = field.Find("when")) {
            const std::string way(when->AsString().value());
            if (way.find('.') != std::string::npos) from = way.substr(0, way.find('.'));
        }
    }
    std::vector<Data> wholes;
    if (from.empty()) {
        wholes.push_back(NewData(fields, raw));
    } else {
        for (const std::string& named : Named(Field(fields, from))) wholes.push_back(NewData(fields, raw, {{from, "\"" + named + "\""}}));
    }
    std::vector<Tried> tried{{"1", false}};
    for (const Data& whole : wholes) {
        tried.push_back({.value = Written(whole), .taken = true, .isWhole = true});
        tried.push_back({Written(With(whole, std::string(kUnlisted), "1")), false, object});
        for (const Json::ObjectView& field : fields) {
            const std::string name = Text(field, "name");
            Data with = whole;
            if (const auto when = field.Find("when")) {
                // It is only there with another of the object's own fields, or with something of what one names.
                const std::string way(when->AsString().value());
                const bool own = way.find('.') == std::string::npos;
                if (own || !Reaches(fields, whole, way)) tried.push_back({Written(With(own ? Without(whole, way) : whole, name, NewValue(field, raw))), false});
                if (own) with = With(whole, way, NewValue(Field(fields, way), raw));
                if (!Reaches(fields, with, way)) continue;
            }
            tried.push_back({Written(Without(with, name)), Says(field, "optional")});
            if (name == from) continue;
            const std::string greatest = GreatestIsTheGames(name) ? Number(Bound(field, "max").value(), true) : "";
            for (const Tried& value : ValuesOf(field, raw)) {
                if (value.taken && !greatest.empty() && value.value.find(greatest) != std::string::npos) continue;
                const Data other = With(with, name, value.value);
                // With what must be there once this is.
                tried.push_back({Written(value.taken ? NewData(fields, raw, other) : other), value.taken, value.unlistedIn});
            }
        }
    }
    return tried;
}

std::vector<Tried> CasesOf(const Json::ObjectView& oneOf, const std::map<std::string, std::string>& raw) {
    std::vector<Tried> tried{{Written(NewData(Fields(oneOf), raw)), false}};
    const std::vector<Json::ObjectView> cases = Objects(The(oneOf, "cases"));
    for (const Json::ObjectView& which : cases) {
        const FieldList fields = FieldsOf(oneOf, which);
        for (Tried& each : GroupsOf(fields, raw)) tried.push_back(std::move(each));
        const Data whole = NewData(fields, raw);
        for (const Json::ObjectView& other : cases) {
            for (const Json::ObjectView& field : Fields(other)) {
                const std::string name = Text(field, "name");
                const bool own = std::any_of(fields.begin(), fields.end(), [&](const Json::ObjectView& of) { return Text(of, "name") == name; });
                if (!own) tried.push_back({Written(With(whole, name, NewValue(field, raw))), false});
            }
        }
    }
    return tried;
}

std::vector<Tried> SpansOf(const Json::ObjectView& span) {
    const double min = Bound(span, "min").value();
    const double max = Bound(span, "max").value();
    const auto both = [](const double least, const double most) { return "[" + Number(least, true) + ", " + Number(most, true) + "]"; };
    return {{both(min, min + 1.0), true}, {both(min, max), true}, {both(max, max), true}, {both(min - 1.0, min + 1.0), false}, {both(min, max + 1.0), false},
            {both(min + 2.0, min + 1.0), false}, {"[" + Number(min, true) + "]", false}, {"[1, 1, 1]", false}, {"[1, 1.5]", false}, {"1", false}};
}

std::vector<Tried> TextsOf(const Json::ObjectView& field, const bool empty, const std::string& most) {
    std::vector<Tried> tried{{"1", false}, {"\"\"", empty}};
    const auto bytes = Bound(field, most);
    const auto size = static_cast<std::size_t>(bytes.value_or(4096.0));
    tried.push_back({"\"" + std::string(size, 'a') + "\"", true});
    if (bytes) tried.push_back({"\"" + std::string(size + 1, 'a') + "\"", false});
    return tried;
}

std::vector<Tried> ListsOf(const Json::ObjectView& list, const std::map<std::string, std::string>& raw) {
    const auto least = static_cast<std::size_t>(Bound(list, "min").value_or(0.0));
    const auto most = Bound(list, "max");
    std::vector<Tried> tried{{"{}", false}, {ListOf(list, least, raw), true}, {ListOf(list, least + 1, raw), !most || *most > static_cast<double>(least)}};
    if (least > 0) tried.push_back({ListOf(list, least - 1, raw), false});
    if (most) {
        tried.push_back({ListOf(list, static_cast<std::size_t>(*most), raw), true});
        tried.push_back({ListOf(list, static_cast<std::size_t>(*most) + 1, raw), false});
    }
    const Json::ObjectView of = Object(The(list, "of"));
    // Behind as many as there must be before it: a value refused of one that is not the first.
    std::string before = ListOf(list, std::max<std::size_t>(least, 1), raw);
    before.pop_back();
    if (!most || *most > static_cast<double>(least)) {
        // Where no two may have one name and only one is known, each is alone: behind another it would be refused for that.
        const bool isAlone = least <= 1 && list.Find("unique") && raw.contains(Text(list, "unique"));
        for (const Tried& value : ValuesOf(of, raw)) tried.push_back({(isAlone ? "[" : before + ", ") + value.value + "]", value.taken, value.unlistedIn});
        if (list.Find("unique")) tried.push_back({before + ", " + LastOf(list, 0, "", raw) + "]", false});
    }
    return tried;
}

std::vector<Tried> ValuesOf(const Json::ObjectView& field, const std::map<std::string, std::string>& raw) {
    const std::string type = Text(field, "type");
    if (type == "number" || type == "angle") return NumbersOf(field, false);
    if (type == "integer") return NumbersOf(field, true);
    if (type == "boolean") return {{"true", true}, {"false", true}, {"1", false}};
    if (type == "text") return TextsOf(field, !field.Find("min_bytes"), "max_bytes");
    if (type == "id") {
        std::vector<Tried> tried = TextsOf(field, false, "max_bytes");
        tried.push_back({"\"az_09\"", true});
        for (const std::string other : {"A", "a-b", "a.b", "a b", "a/b", "あ"}) tried.push_back({"\"" + other + "\"", false});
        return tried;
    }
    if (type == "line") {
        const std::string text = R"(, "text": "a"})";
        std::vector<Tried> tried{{"\"a\"", false}, {R"({"line": "a"})", false}, {R"({"text": "a"})", false}, {R"({"line": "a", "other": 1)" + text, false}};
        for (const Tried& value : TextsOf(field, false, "line_max_bytes")) tried.push_back({R"({"line": )" + value.value + text, value.taken});
        for (const Tried& value : TextsOf(field, false, "max_bytes")) tried.push_back({R"({"line": "a", "text": )" + value.value + "}", value.taken});
        return tried;
    }
    if (type == "list") return ListsOf(field, raw);
    if (type == "choice") {
        std::vector<Tried> tried{{"\"no_such_choice\"", false}};
        const auto choices = The(field, "choices").AsArray();
        for (const auto choice : choices.value()) tried.push_back({Written(The(Object(choice), "value")), true});
        return tried;
    }
    if (type == "reference") {
        // What is in none of them is the kind's to say: a merchant or a cutscene the content does not have is taken.
        std::vector<Tried> tried{{"1", false}};
        const std::vector<std::string> ids = Named(field);
        for (const std::string& id : ids) tried.push_back({"\"" + id + "\"", true});
        if (field.Find("initial")) CHECK_MESSAGE(std::ranges::find(ids, Text(field, "initial")) != ids.end(), "[pvp-description-initial] " << Text(field, "name"));
        return tried;
    }
    if (type == "position") return ThreeOf({{-1e4, true}, {1e4, true}});
    if (type == "size") return ThreeOf({{0.0, false}, {Off(0.0, 1.0), true}, {1e4, true}});
    if (type == "color") return ThreeOf({{0.0, true}, {1.0, true}, {Off(0.0, -1.0), false}, {Off(1.0, 1.0), false}});
    if (type == "group") return GroupsOf(Fields(field), raw, field.Find("name") ? Text(field, "name") : std::string());
    if (type == "one_of") return CasesOf(field, raw);
    if (type == "span") return SpansOf(field);
    if (type == "mark") return {{"true", true}, {"false", false}, {"1", false}};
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

// The tables of the description's lists. The items and the weapons as their files have them, but for what a stack and a
// magazine hold, which is as much as a field may say: an author may change it, and that a number is above it is a rule's
// to say (LootTests, PickupTests). Each loot table gives one item: how many a table gives next to the places there are is
// no field's to say.
OwnTables ListedTables() {
    namespace PS = object_fps_pvp::sim;
    OwnTables tables;
    std::string error;
    const auto text = [](const std::string& list, const std::string& file) {
        return ContentFolder::ReadText((Content() / Text(Listed(list), "index")).parent_path() / file);
    };
    const std::vector<std::string> weapons = ReadList("weapons", true);
    tables.weapons.clear();
    constexpr std::uint32_t most = std::numeric_limits<std::uint32_t>::max();
    for (const std::string& file : weapons) {
        PS::WeaponDefinition& weapon = tables.weapons.emplace_back(PS::ParseWeapon(text("weapons", file), error).value());
        if (weapon.rules.magazine) weapon.rules.magazine->capacity = most;
    }
    tables.items.clear();
    for (const std::string& file : ReadList("items", true)) {
        PS::ItemDefinition& item = tables.items.emplace_back(PS::ParseItem(text("items", file), error).value());
        if (item.stack) item.stack = most;
        if (item.weaponPath) item.weapon = static_cast<std::uint32_t>(std::find(weapons.begin(), weapons.end(), *item.weaponPath) - weapons.begin());
    }
    tables.loot.clear();
    for (const std::string& id : ReadList("loot_tables")) {
        tables.loot.emplace_back();
        tables.loot.back().id = id;
        tables.loot.back().maxItems = 1;
    }
    tables.monsterSpawns.clear();
    // The brains as their files have them, and each spawn with its own: what a point may say of its monster goes by it.
    for (const std::string& file : ReadList("brains", true)) tables.brains.push_back(PS::ParseBrain(text("brains", file), error).value());
    for (const std::string& file : ReadList("monster_spawns", true)) {
        const auto document = Json::Parse(text("monster_spawns", file));
        REQUIRE(document.has_value());
        const Json::ObjectView spawn = Object(document.value().Root());
        PW::MonsterSpawn& made = tables.monsterSpawns.emplace_back(PW::MonsterSpawn{.id = Text(spawn, "id"), .character = 1});
        if (!spawn.Find("brain")) continue;
        made.brain = static_cast<std::uint32_t>(std::ranges::find(tables.brains, Text(spawn, "brain"), &PS::Brain::id) - tables.brains.begin());
        REQUIRE(*made.brain < tables.brains.size());
    }
    return tables;
}

} // namespace

TEST_CASE("world: description: the models a prop can be are the prop models, of all the content's") {
    const std::vector<std::string> ids = ReadList("prop_models");
    REQUIRE_FALSE(ids.empty());
    const PW::PropModels models = PW::PropModelsUnder(Content().string());
    for (const std::string& id : ids) {
        CAPTURE(id);
        CHECK_MESSAGE(id.starts_with("object_fps_pvp.model.prop."), "[pvp-prop-list]");
        CHECK_MESSAGE(!models(id, "model")->boxes.empty(), "[pvp-prop-list] each can be read");
    }
}

TEST_CASE("world: description: what it says a field may be is what the game takes") {
    const OwnTables tables = ListedTables();
    REQUIRE_MESSAGE(std::ranges::any_of(tables.brains, [](const object_fps_pvp::sim::Brain& brain) { return brain.behaviours.any(); }), "no brain has a behaviour: a point's are not tried");
    for (const Json::ObjectView& kind : Kinds()) {
        const std::string name = Text(kind, "kind");
        const auto firstId = static_cast<std::uint32_t>(The(kind, "first_id").AsUint64().value());
        // The kind's data is read as a group's fields are; its values name what was tried when the game says otherwise.
        for (const Tried& tried : GroupsOf(Fields(kind), {})) {
            std::string error;
            const bool taken = PW::ParseScene(SceneOf(ObjectOf(firstId, name, tried.value)), PW::SceneKinds(), tables.Named(), error).has_value();
            // A rule between two fields, which no range of one tells (MonsterPatrolTests has it).
            if (!taken && tried.taken && error.ends_with("rest_to_seconds is under rest_seconds")) continue;
            CHECK_MESSAGE(taken == tried.taken, "[pvp-description-range] " << name << " " << tried.value << ": the description says "
                                                                          << std::string(tried.taken ? "taken" : "refused") << "; the game: " << (taken ? std::string("taken") : error));
        }
    }
}

TEST_CASE("world: description: what it says a file of the content may be is what the game takes") {
    namespace PS = object_fps_pvp::sim;
    // By the kind of file: its version, which is the game's own to write, what only the game knows of its raw fields, and
    // whether every reader of it takes a text. Where the game takes more than the description says, since it always has
    // (InventoryRulesTests, "a member the game has no use for"): a member not listed, in the objects of others; and wield
    // and wear of a slot inside an item, when false. The editor leaves them as they are.
    struct File final {
        int version = 0;
        std::map<std::string, std::string> raw;
        std::set<std::string> others;
        std::function<bool(const std::string&, std::string&)> read;
        // How the refusal of a rule between fields, or between the elements of one list, ends, but for a name it ends with:
        // no range tells of it.
        std::vector<std::string> rules = {};
    };
    const OwnTables tables = ListedTables();
    // Whom any brain and any table suits: what does not is a rule's to say (ContentCheckTests).
    object_fps_pvp::character::CharacterTable characters;
    std::string monster;
    for (const std::string& id : ReadList("characters")) {
        const bool player = id == ContentAsShipped()->characters.Player().name;
        if (player) characters.player = static_cast<std::uint8_t>(characters.kinds.size());
        if (!player) monster = "\"" + id + "\"";
        auto& kind = characters.kinds.emplace_back();
        kind.name = id;
        kind.corpseSlots = 1;
    }
    REQUIRE_FALSE(monster.empty());
    std::vector<PS::Brain> brains;
    for (const std::string& id : ReadList("brains")) brains.emplace_back().id = id;
    const std::map<std::string, File> files{
        // The rest of a map is its own to read: a whole one, but for what the description says. A new place is on a new map
        // here, 1 m wide with its kill height at 1 m; a size or a place that leaves one outside is a rule's (ArenaTests).
        {"maps", {5, {}, {"maps", ""}, [](std::string text, std::string& error) {
             const std::string place = "[1.5, 0.0, -2.5]";
             for (std::size_t at = 0; (at = text.find(place, at)) != std::string::npos;) text.replace(at, place.size(), "[0.5, 2.0, 0.5]");
             if (text.front() == '{') text.insert(1, R"("map": "a", )");
             return PS::ParseArena(text, error).has_value();
         }, {"a spawn is below the floor, not above the kill height or outside the arena"}}},
        {"weapons", {3, {{"viewmodel", R"("viewmodel/a.json")"}}, {"weapons", "rules", "magazine"}, [](const std::string& text, std::string& error) { return PS::ParseWeapon(text, error).has_value(); }}},
        // Two of what a use does, so that either may be left out: one that does nothing is refused (InventoryRulesTests),
        // as is an effect given twice.
        {"items", {5, {{"hp", ""}, {"cures", ""}}, {"ammo"}, [](const std::string& text, std::string& error) {
             const bool item = PS::ParseItem(text, error).has_value();
             std::string other;
             CHECK_MESSAGE(PS::ParseItemLook(text, other).has_value() == item, "[pvp-description-readers] " << text << ": " << error << other);
             return item;
         }, {"' twice"}}},
        {"loot_tables", {1, {}, {}, [&](const std::string& text, std::string& error) {
             return PW::ParseLootTable(text, tables.Named().items, tables.loot, error).has_value();
         }}},
        // Both, so that either may be left out: one that does nothing is refused (EffectTests).
        {"effects", {1, {{"every", ""}, {"changes", ""}}, {}, [](const std::string& text, std::string& error) { return PS::ParseEffect(text, error).has_value(); }}},
        {"merchants", {1, {}, {}, [&](const std::string& text, std::string& error) {
             return PW::ParseMerchant(text, tables.Named().items, error).has_value();
         }}},
        // Two objectives here ask for the first item, so the game refuses both whatever else they are: the case below tries one.
        {"quests", {1, {}, {}, [&](const std::string& text, std::string& error) {
             return PW::ParseQuest(text, tables.Named().items, error).has_value();
         }, {"' twice"}}},
        // What it says it has and what it asks for, and a wander's numbers, are rules between fields (BrainTests).
        {"brains", {5, {{"think_seconds", "0.1"}, {"hearing", "1"}, {"states", R"([{"name": "a", "do": {"action": "stand"}}])"}}, {}, [](const std::string& text, std::string& error) {
             return PS::ParseBrain(text, error).has_value();
         }, {": they do not go together"}}},
        {"monster_spawns", {3, {{"character", monster}}, {}, [&](const std::string& text, std::string& error) {
             return PW::ParseMonsterSpawn(text, characters, brains, tables.loot, error).has_value();
         }, {"is the players'"}}},
        // A monster without a model, with what goes with what else it has; ContentCheckTests and CharacterFileTests have the
        // rules. A part is named as the first of its list is here.
        {"characters", {21, {{"hitbox", R"("a/hitbox.json")"}, {"remains_seconds", ""}, {"color", ""}, {"corpse_name", ""}, {"turn_degrees_per_second", ""},
                             {"crouch_height", ""}, {"crouch_eye_height", ""}, {"crouch_walk_eye_height", ""}, {"part", R"("e0")"}},
                        {}, [](const std::string& text, std::string& error) { return object_fps_pvp::character::ParseCharacter(text, false, error).has_value(); },
                        {"an eye is above the top of its body", "a body is shorter than its two caps", "the crouched body is not shorter than the standing one",
                         "the crouched walk's eye is not between the crouched one and the standing one",
                         "missing member crouch_height", "missing member crouch_eye_height", ", of a character without a model", "missing member remains_seconds",
                         "missing member turn_degrees_per_second in movement", "missing member corpse_name", "missing member name", "lethal without a maximum_hp of its own",
                         "to_seconds is under its seconds", "exposes a part for longer than recovery_seconds", "covers is of an attack that exposes nothing",
                         "several landings at one target (aim turns has one for each)", "for a landing it does not have", "is longer than windup_seconds",
                         "is longer than recovery_seconds", "is not shorter than windup_seconds", "and width_metres, not with flies", "the character has no part '", "' twice"}}},
        {"expeditions", {5, {}, {}, [](const std::string& text, std::string& error) { return PW::ParseExpedition(text, error).has_value(); },
                         {" legs (counted from 1)"}}},
        {"sound_settings", {8, {}, {}, [](const std::string& text, std::string& error) { return object_fps_pvp::present::ParseSoundSettings(text, error).has_value(); }}},
        // The ring of a hold comes before the hold ends.
        {"controls", {2, {}, {}, [](const std::string& text, std::string& error) { return object_fps_pvp::present::ParseControlsSettings(text, error).has_value(); },
                      {"is not under pick_up_hold_seconds"}}},
    };
    for (const Json::ObjectView& record : Records()) {
        const std::string name = Text(record, "name");
        const auto file = files.find(name);
        REQUIRE_MESSAGE(file != files.end(), "the test has no reader of " << name);
        for (const Tried& tried : GroupsOf(Fields(record), file->second.raw, name)) {
            const bool other = tried.unlistedIn && file->second.others.contains(*tried.unlistedIn);
            std::string text = tried.value;
            if (text.front() == '{') text.insert(1, "\"version\": " + std::to_string(file->second.version) + (text.starts_with("{}") ? "" : ", "));
            std::string error;
            const bool taken = file->second.read(text, error);
            // Were a rule to refuse it, it would refuse all of the others too, and nothing would be seen.
            if (tried.isWhole) REQUIRE_MESSAGE(taken, "[pvp-description-range] " << name << " " << text << ": a new one is refused: " << error);
            const std::string unnamed = error.ends_with('\'') ? error.substr(0, error.rfind('\'', error.size() - 2) + 1) : error;
            const auto said = [&](const std::string& rule) { return error.ends_with(rule) || unnamed.ends_with(rule); };
            if (!taken && tried.taken && std::ranges::any_of(file->second.rules, said)) continue;
            CHECK_MESSAGE(taken == (tried.taken || other), "[pvp-description-range] " << name << " " << text << ": the description says "
                                                                          << std::string(tried.taken || other ? "taken" : "refused") << "; the game: " << (taken ? std::string("taken") : error));
        }
    }
}

TEST_CASE("world: description: what one objective of a quest may be is what the game takes") {
    const OwnTables tables = ListedTables();
    const Json::ObjectView objectives = Field(FieldsOfRecord("quests"), "objectives");
    std::size_t taken = 0;
    std::size_t refused = 0;
    for (const Tried& tried : ValuesOf(Object(The(objectives, "of")), {})) {
        const std::string text = R"({"version": 1, "id": "a", "name": {"line": "a", "text": "a"}, "text": {"line": "b", "text": "b"}, "after": [], "objectives": [)" +
                                 tried.value + R"(], "reward": {"items": [{"item": "case_file"}]}})";
        std::string error;
        const bool read = PW::ParseQuest(text, tables.Named().items, error).has_value();
        CHECK_MESSAGE(read == tried.taken, "[pvp-quest-objective] " << tried.value << ": " << (read ? std::string("taken") : error));
        ++(tried.taken ? taken : refused);
    }
    CHECK_MESSAGE((taken > 2U && refused > 2U), "[pvp-quest-objective] both sides are tried");
}

TEST_CASE("world: description: a new file goes, and is registered, where the shipped ones of its kind are") {
    const auto catalog = Json::Parse(ContentFolder::ReadText(Content() / "asset_catalog.json"));
    REQUIRE(catalog.has_value());
    std::map<std::string, std::pair<std::string, std::string>> assets;
    for (const Json::ObjectView& asset : Objects(The(Object(catalog.value().Root()), "assets"))) assets[Text(asset, "id")] = {Text(asset, "type"), Text(asset, "path")};
    for (const Json::ObjectView& record : Records()) {
        const Json::ObjectView files = Object(The(record, "files"));
        if (!files.Find("new")) continue;
        const std::string name = Text(record, "name");
        const Json::ObjectView registered = Object(The(record, "register"));
        const std::vector<std::string> ids = ReadList(name);
        const std::vector<std::string> listed = ReadList(name, true);
        const auto of = [](std::string way, const std::string& id) { return way.replace(way.find("{id}"), 4, id); };
        for (std::size_t i = 0; i < ids.size(); ++i) {
            const std::string file = (std::filesystem::path(Text(files, "index")).parent_path() / listed[i]).generic_string();
            CHECK_MESSAGE(of(Text(files, "new"), ids[i]) == file, "[pvp-description-new] " << name << ": " << file);
            CHECK_MESSAGE(assets[of(Text(registered, "id"), ids[i])] == std::pair(Text(registered, "type"), file), "[pvp-description-new] " << name << ": " << ids[i]);
        }
    }
}

TEST_CASE("world: description: every shipped model, clip and sound is of one kind of assets, and what goes with them is as it says") {
    const auto catalog = Json::Parse(ContentFolder::ReadText(Content() / "asset_catalog.json"));
    REQUIRE(catalog.has_value());
    const auto kinds = AssetKinds();
    const auto assets = Objects(The(Object(catalog.value().Root()), "assets"));
    const auto isIn = [](const Json::ObjectView& place, const Json::ObjectView& asset) { return IsWritten(Text(place, "path"), Text(asset, "path")); };
    const auto events = [](const Json::ObjectView& of) {
        std::set<std::string> names;
        for (const Json::ObjectView& event : Objects(The(of, "events"))) names.insert(Text(event, "event"));
        return names;
    };
    int sounding = 0;
    int named = 0;
    for (const Json::ObjectView& asset : assets) {
        const std::string type = Text(asset, "type");
        int of = 0;
        for (const Json::ObjectView& kind : kinds) {
            const std::string holds = Text(kind, "holds");
            const bool isClips = asset.Find("settings").has_value(); // read without its meshes
            if (IsAt(kind, asset) && type == (holds == "sound" ? "sound" : "model") && isClips == (holds == "clips")) ++of;
            if (kind.Find("pictures") && isIn(Object(The(kind, "pictures")), asset)) CHECK_MESSAGE(type == "image", "[pvp-description-assets] a picture: " << Text(asset, "id"));
            for (const char* const with : {"markers", "sounds"}) {
                if (!kind.Find(with)) continue;
                const Json::ObjectView place = Object(The(kind, with));
                CHECK_MESSAGE(isIn(place, asset) == IsAt(place, asset), "[pvp-description-assets] " << with << ": " << Text(asset, "id"));
            }
            if (!kind.Find("sounds")) continue;
            const Json::ObjectView markers = Object(The(kind, "markers"));
            const Json::ObjectView sounds = Object(The(kind, "sounds"));
            const Json::ObjectView from = Object(The(sounds, "from"));
            if (isIn(from, asset)) {
                const auto definition = Json::Parse(ContentFolder::ReadText(Content() / Text(asset, "path")));
                for (const auto& [member, place] : {std::pair{"markers", markers}, std::pair{"sounds", sounds}}) {
                    const auto id = Object(definition.value().Root()).Find(Text(from, member));
                    if (!id) continue;
                    ++named;
                    CHECK_MESSAGE(std::ranges::any_of(assets, [&](const Json::ObjectView& one) { return IsAt(place, one) && Text(one, "id") == id->AsString().value(); }),
                                  "[pvp-description-assets] " << Text(asset, "id") << " names other " << member);
                }
            }
            if (!IsAt(sounds, asset)) continue;
            ++sounding;
            std::set<std::string> known = events(markers);
            known.merge(events(sounds));
            const auto text = Json::Parse(ContentFolder::ReadText(Content() / Text(asset, "path")));
            const std::string group((*The(sounds, "groups").AsArray().value().begin()).AsString().value());
            const Json::ObjectView written = Object(The(Object(text.value().Root()), "events"));
            for (const Json::Member member : written) {
                CHECK_MESSAGE(known.contains(std::string(member.key)), "[pvp-description-assets] no event " << member.key);
                CHECK_MESSAGE(Text(Object(member.value), "group") == group, "[pvp-description-assets] group");
            }
        }
        if (type == "model" || type == "sound") CHECK_MESSAGE(of == 1, "[pvp-description-assets] " << Text(asset, "id") << " is of " << of << " kinds");
    }
    CHECK(sounding == 2);
    CHECK(named == 4);
}

TEST_CASE("world: description: the sounds heard once and the ambience are apart, and every shipped place's ambience is one of it") {
    const std::vector<std::string> sounds = ReadList("sounds");
    const std::vector<std::string> ambience = ReadList("ambience");
    CHECK(std::ranges::find(sounds, "object_fps_pvp.audio.gun_shoot") != sounds.end());
    for (const std::string& id : ambience) CHECK_MESSAGE(std::ranges::find(sounds, id) == sounds.end(), "[pvp-ambience-list] " << id);
    const auto isThere = [&](const std::string& where, const std::optional<object_fps_pvp::data::Ambience>& place) {
        // None is its author's to say.
        if (place) CHECK_MESSAGE(std::ranges::find(ambience, place->clip) != ambience.end(), "[pvp-ambience-shipped] " << where << ": " << place->clip);
    };
    for (const auto& arena : ShippedContent()->arenas) isThere(arena.id, arena.ambience);
    std::string error;
    const auto settings = object_fps_pvp::present::ParseSoundSettings(ContentFolder::ReadText(Content() / "audio/sfx.json"), error);
    REQUIRE_MESSAGE(settings.has_value(), error);
    if (settings->ambience) isThere("the title screen", settings->ambience->menu);
}

TEST_CASE("world: description: sounds, music and props can be added, a weapon's files not, and every kind of clips moves a model") {
    std::set<std::string> added, moving;
    for (const Json::ObjectView& kind : Objects(The(Object(The(Object(Description().Root()), "assets")), "kinds"))) {
        if (const auto isNew = kind.Find("new"); !isNew || isNew->AsBool().value()) added.insert(Text(kind, "name"));
        if (const auto moves = kind.Find("moves"); moves && Written(*moves) != "[]") moving.insert(Text(kind, "name"));
    }
    CHECK(added == std::set<std::string>{"sound", "music", "ambience", "prop"});
    CHECK(moving == std::set<std::string>{"body_clip", "player_clip", "viewmodel_clip"});
}

TEST_CASE("world: description: where it says the content, the maps and the player's size are is where the game reads them") {
    // The way is from the game's folder, where the description is in editor/.
    const Json::ObjectView root = Object(Description().Root());
    const std::filesystem::path content = Content();
    CHECK_MESSAGE(std::filesystem::equivalent(content, PVP_SHIPPED_ROOT), "[pvp-description-content] the content is not at " << content.string());

    std::string error;
    const auto arenas = object_fps_pvp::sim::ParseArenaList(ContentFolder::ReadText(content / Text(root, "maps")), error);
    REQUIRE_MESSAGE(arenas.has_value(), "[pvp-description-content] the maps: " << error);
    CHECK(arenas->size() == ShippedContent()->arenas.size());

    // The character the game plays, which the content names.
    const auto& played = ContentAsShipped()->characters.Player();
    const Json::ObjectView player = Object(The(root, "player"));
    const std::string file = Text(player, "file");
    CHECK_MESSAGE(file == "characters/" + played.file, "[pvp-description-content] the player's file is " << file);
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
    std::vector<std::string> told;
    for (const Json::ObjectView& kind : Kinds()) told.push_back(Text(kind, "kind"));
    std::vector<std::string> played;
    for (const PW::SceneKind& kind : PW::SceneKinds()) played.push_back(kind.name);
    CHECK_MESSAGE(told == played, "[pvp-description-kinds] the description has " << told.size() << " kinds, the game " << played.size());

    // Each kind's new objects have ids of their own to begin from.
    std::set<double> first;
    for (const Json::ObjectView& kind : Kinds()) {
        CHECK_MESSAGE(first.insert(*Bound(kind, "first_id")).second, "[pvp-description-kinds] two kinds begin at the first_id of " << Text(kind, "kind"));
    }
}

TEST_CASE("world: description: the box a monster point is drawn as holds every monster that walks one can bring out") {
    // The editor tells by it whether there is room. (It has one size for them all: with one as large as what stands in its
    // own hall, no room would do for the others. One that does not walk is told of by MonsterAreaTests.cpp if it is in a wall.)
    const PW::GameContent& content = *ContentAsShipped();
    REQUIRE_FALSE(content.monsterSpawns.empty());
    for (const Json::ObjectView& kind : Kinds()) {
        if (Text(kind, "kind") != "monsters") continue;
        std::vector<double> size;
        const auto along = The(Object(The(kind, "box")), "size").AsArray();
        for (const auto axis : along.value()) size.push_back(axis.AsDouble().value());
        REQUIRE(size.size() == 3);
        std::size_t walk = 0;
        for (const PW::MonsterSpawn& spawn : content.monsterSpawns) {
            const auto& comes = content.characters.Of(spawn.character);
            if (!comes.movementAbility) continue;
            ++walk;
            const auto& body = comes.bodySize;
            const bool holds = size[0] >= 2.0F * body.radius && size[1] >= body.height && size[2] >= 2.0F * body.radius;
            CHECK_MESSAGE(holds, "[pvp-description-monster-box] '" << spawn.id << "' is larger than the box of Monsters.cpp's PlaceableMonster");
        }
        REQUIRE_MESSAGE(walk > 0U, "[pvp-description-monster-box] none that walks is shipped: this tells nothing");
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
    std::vector<std::string> brains;
    for (const object_fps_pvp::sim::Brain& brain : ShippedContent()->brains) brains.push_back(brain.id);
    CHECK_MESSAGE(ReadList("brains") == brains, "[pvp-description-list] the monsters' brains are not the game's");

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
        if (const auto starts = kind.Find("starts")) names("starts", *starts, "boolean");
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

TEST_CASE("world: description: the ways of a monster point's route lead to fields of the types the editor asks for, and a brain has no page") {
    // Of a way (data-contract 2.2), the field at its end.
    const auto at = [](FieldList fields, std::string way) {
        while (true) {
            const std::size_t dot = way.find('.');
            const Json::ObjectView field = Field(fields, way.substr(0, dot));
            if (dot == std::string::npos) return field;
            way = way.substr(dot + 1);
            fields = Text(field, "type") == "reference" ? FieldsOfRecord(Text(field, "list")) : Fields(field);
        }
    };
    std::vector<std::string> with;
    for (const Json::ObjectView& kind : Kinds()) {
        if (!kind.Find("route")) continue;
        with.push_back(Text(kind, "kind"));
        const Json::ObjectView route = Object(The(kind, "route"));
        const Json::ObjectView points = at(Fields(kind), Text(route, "points"));
        CHECK_MESSAGE(Text(points, "type") == "list", "[mp2-description]");
        CHECK_MESSAGE(Text(Fields(Object(The(points, "of"))).front(), "type") == "position", "[mp2-description]");
        const Json::ObjectView loop = at(Fields(kind), Text(route, "loop"));
        const std::vector<Json::ObjectView> choices = Objects(The(loop, "choices"));
        CHECK_MESSAGE(std::ranges::any_of(choices, [&](const Json::ObjectView& one) { return Text(one, "value") == Text(route, "loop_value"); }), "[mp2-description]");
        const Json::ObjectView on = at(Fields(kind), Text(route, "on"));
        CHECK_MESSAGE((Text(on, "type") == "boolean" && Says(on, "unwritten")), "[mp2-description]");
        CHECK_MESSAGE(Text(at(Fields(kind), Text(route, "radius")), "type") == "number", "[mp2-description]");
    }
    CHECK_MESSAGE(with == std::vector<std::string>{"monsters"}, "[mp2-description]");
    for (const Json::ObjectView& record : Records()) {
        const auto page = record.Find("page");
        CHECK_MESSAGE((page && !page->AsBool().value()) == (Text(record, "name") == "brains"), "[mp2-description] the page of " << Text(record, "name"));
    }
}

TEST_CASE("world: description: what a kind sends and what it can be asked are the game's, in its order") {
    std::size_t at = 0;
    for (const Json::ObjectView& kind : Kinds()) {
        const PW::SceneKind& played = PW::SceneKinds().at(at++);
        const auto told = [&](const std::string& list) {
            std::vector<std::string> lines;
            if (!kind.Find(list)) return lines;
            const auto members = The(kind, list).AsArray();
            for (const auto one : members.value()) {
                const Json::ObjectView each = Object(one);
                const auto used = each.Find("used_only");
                lines.push_back(Text(each, "name") + (used && used->AsBool().value() ? " (used only)" : ""));
            }
            return lines;
        };
        std::vector<std::string> events, actions;
        if (played.usable) events.push_back("used");
        for (const PW::KindEvent& event : played.events) events.push_back(event.name);
        for (const PW::KindAction& action : played.actions) actions.push_back(action.name + (action.usedOnly ? " (used only)" : ""));
        CHECK_MESSAGE(told("events") == events, "[pvp-description-connections] the events of " << played.name);
        CHECK_MESSAGE(told("actions") == actions, "[pvp-description-connections] the actions of " << played.name);
        CHECK_MESSAGE(Says(kind, "state") == played.onOff, "[pvp-description-connections] whether it is on or off: " << played.name);
        // One that is on or off says which of its fields that begins with.
        CHECK_MESSAGE(kind.Find("starts").has_value() == played.onOff, "[pvp-description-connections] how it starts: " << played.name);
    }
}

TEST_CASE("world: description: every kind names its icon") {
    for (const Json::ObjectView& kind : Kinds()) {
        const auto icon = kind.Find("icon");
        CHECK_MESSAGE((icon && icon->AsString() && !icon->AsString().value().empty()), "[pvp-description-icon] " << Text(kind, "kind") << " names no icon");
    }
}

TEST_CASE("world: description: a kind of one file says which, where the game reads it, and nothing of new ones") {
    std::map<std::string, std::string> files;
    for (const Json::ObjectView& record : Records()) {
        const Json::ObjectView where = Object(The(record, "files"));
        if (!where.Find("file")) continue;
        files[Text(record, "name")] = Text(where, "file");
        CHECK_MESSAGE((!where.Find("index") && !where.Find("new") && !record.Find("id") && !record.Find("register")), "[pvp-description-one-file] " << Text(record, "name"));
        CHECK_MESSAGE(std::filesystem::exists(Content() / Text(where, "file")), "[pvp-description-one-file] " << Text(where, "file"));
    }
    const std::map<std::string, std::string> settings{{"controls", "controls/controls.json"}, {"sound_settings", "audio/sfx.json"}};
    CHECK_MESSAGE(files == settings, "[pvp-description-one-file]");
}

// An id is the exception: it is a code, whose label says so. A whole number is a count, or its label says what of. (What
// is placed in a level is not among the files, and a kind without a page is shown to nobody.)
TEST_CASE("world: description: each value of the files says what it does, and a number what it is counted in") {
    std::size_t values = 0;
    const std::function<void(const Json::ObjectView&, const std::string&)> each = [&](const Json::ObjectView& field, const std::string& at) {
        const std::string type = Text(field, "type");
        const bool isNamed = field.Find("name").has_value();
        const std::string where = isNamed ? at + "." + Text(field, "name") : at + "[]";
        if (isNamed && type != "id") CHECK_MESSAGE(field.Find("help"), "[pvp-description-help] " << where);
        if (type == "number") CHECK_MESSAGE((field.Find("unit") && !Text(field, "unit").empty()), "[pvp-description-unit] " << where);
        // What an author is given to begin with is no mistake of theirs.
        if (type == "number" || type == "integer" || type == "angle") {
            if (const auto initial = Bound(field, "initial")) {
                CHECK_MESSAGE((*initial >= Bound(field, "min").value_or(*initial) && *initial <= Bound(field, "max").value_or(*initial) &&
                               *initial > Bound(field, "above").value_or(*initial - 1.0)),
                              "[pvp-description-initial] " << where << ": " << *initial);
            }
        }
        ++values;
        if (field.Find("fields")) {
            for (const Json::ObjectView& inner : Fields(field)) each(inner, where);
        }
        if (field.Find("cases")) {
            for (const Json::ObjectView& one : Objects(The(field, "cases"))) {
                for (const Json::ObjectView& inner : Fields(one)) each(inner, where);
            }
        }
        if (field.Find("of")) each(Object(The(field, "of")), where);
    };
    for (const Json::ObjectView& record : Records()) {
        if (const auto page = record.Find("page"); page && !page->AsBool().value()) continue;
        for (const Json::ObjectView& field : Fields(record)) each(field, Text(record, "name"));
    }
    CHECK(values > 0U);
}

TEST_CASE("world: description: each sound that is chosen can be heard: as loud as the field beside it says, times its group's size") {
    const Json::ObjectView groups = Object(The(Object(Description().Root()), "sound_groups"));
    const Json::ObjectView sizes = Field(FieldsOfRecord(Text(groups, "record")), Text(groups, "field"));
    std::set<std::string> known;
    for (const Json::ObjectView& size : Fields(sizes)) {
        CHECK(Text(size, "type") == "number");
        known.insert(Text(size, "name"));
    }
    std::size_t sounds = 0;
    const std::function<void(const FieldList&, const std::string&)> each = [&](const FieldList& fields, const std::string& at) {
        for (const Json::ObjectView& field : fields) {
            const std::string where = at + "." + Text(field, "name");
            const Json::ObjectView of = field.Find("of") ? Object(The(field, "of")) : field;
            if (of.Find("fields")) each(Fields(of), where);
            if (of.Find("cases")) {
                for (const Json::ObjectView& which : Objects(The(of, "cases"))) each(Fields(which), where);
            }
            if (Text(field, "type") != "reference" || Text(field, "list") != "sounds") continue;
            ++sounds;
            REQUIRE_MESSAGE(field.Find("listen"), "[pvp-description-listen] " << where);
            const Json::ObjectView listen = Object(The(field, "listen"));
            CHECK_MESSAGE(Text(Field(fields, Text(listen, "volume")), "type") == "number", "[pvp-description-listen] " << where);
            for (const Json::ObjectView& choice : Objects(The(Field(fields, Text(listen, "group")), "choices"))) {
                CHECK_MESSAGE(known.contains(Text(choice, "value")), "[pvp-description-listen] " << where << " is of a group without a size: " << Text(choice, "value"));
            }
        }
    };
    for (const Json::ObjectView& record : Records()) each(Fields(record), Text(record, "name"));
    // The two shots' sounds are their weapons'. A character has seven: three of an attack, two of a mood, its fall and its steps.
    CHECK_MESSAGE(sounds == object_fps_pvp::present::SoundCueCount - 2U + 7U, "[pvp-description-listen] " << sounds);
}

TEST_CASE("world: description: what a new map is made of reads, once its places are filled in") {
    const auto filled = [](std::string text) {
        for (const auto& [place, value] : std::vector<std::pair<std::string, std::string>>{
                 {"\"{width}\"", "40"}, {"\"{depth}\"", "30"}, {"\"{spawns}\"", R"([{"position": [19, 0, 14], "yaw": 0}, {"position": [21, 0, 16], "yaw": 0}])"},
                 {"{id}", "inn"}, {"{name}", "宿"}}) {
            for (std::size_t at = text.find(place); at != std::string::npos; at = text.find(place, at + value.size())) text.replace(at, place.size(), value);
        }
        return text;
    };
    const ContentFolder folder;
    std::vector<PW::ReplacedFile> made;
    for (const Json::ObjectView& file : Objects(The(Object(The(Object(Description().Root()), "new_map")), "files"))) {
        std::string content;
        Json::Writer writer(content);
        Json::WriteValue(writer, The(file, "content"));
        REQUIRE(writer.Finish());
        made.push_back({.path = filled(Text(file, "path")), .text = filled(content)});
        const auto index = file.Find("index");
        if (!index) continue;
        const std::string path = Text(Object(*index), "file");
        std::string list = ContentFolder::ReadText(folder.root / path);
        const std::string name = std::filesystem::path(made.back().path).filename().string();
        made.push_back({.path = path, .text = list.insert(list.rfind(']'), ", \"" + name + "\"")});
    }
    const PW::ContentRead read = PW::CheckGameContent(folder.root.string(), PW::SceneKinds(), made);
    REQUIRE_MESSAGE(read.problems.empty(), "[pvp-description-new-map] " << read.problems.front().path << ": " << read.problems.front().what.detail);
    CHECK_MESSAGE(read.checked.size() == made.size(), "[pvp-description-new-map] a file was not read");
    const auto trip = read.content->FindExpedition("inn");
    REQUIRE_MESSAGE(trip.has_value(), "[pvp-description-new-map] a room does not offer it");
    const PW::ExpeditionContent& expedition = read.content->expeditions[*trip];
    CHECK(expedition.name == "宿");
    CHECK(expedition.legs[0].stage == read.content->FindStage("field"));
    CHECK(read.content->arenas[expedition.legs[0].arena].width == 40.0F);
}

TEST_CASE("world: description: every word is in both languages") {
    std::size_t seen = 0;
    BothLanguages(Description().Root(), "description", seen);
    CHECK(seen > 0);
}
