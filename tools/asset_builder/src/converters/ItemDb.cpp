// gyo.item_db version 1 (the item editor's document) to object_fps_pvp's item table (items.json, version 1) and its
// item files (item.json, version 4), one per record. The document's own rules are the item editor's, read again here;
// the outputs' members and the values the game takes are the game's (its item, item table and item look readers, and
// what its world checks across the files), kept here and held equal to the game's by the alignment test. Where the
// game's weapon table and character are comes in as parameters.
#include "ItemDb.hpp"

#include "engine/asset/ContentPath.hpp"
#include "engine/asset/TextLoader.hpp"
#include "engine/json/Writer.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace asset_builder::detail {
namespace {

namespace Asset = GYO::Engine::Asset;
namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;

// The game reads both outputs as text; the versions are the game's readers'.
constexpr OutputFormat kList{"list", "object_fps_pvp.items", 1, Asset::TextLoader::kTypeName};
constexpr OutputFormat kItem{"item", "object_fps_pvp.item", 4, Asset::TextLoader::kTypeName, true};
constexpr std::array<OutputFormat, 2> kOutputs{kList, kItem};
// The game's weapon table and character (content paths): an item's weapon must be one the table lists, and an item's
// slot kind one the character or some item's container has.
constexpr std::string_view kWeapons = "weapons";
constexpr std::string_view kCharacter = "character";
constexpr std::array<std::string_view, 2> kParameters{kWeapons, kCharacter};

// The game's limits, in bytes (its item and weapon rules), and the largest stack it takes.
constexpr std::size_t kGameMaxIdBytes = 64;
constexpr std::size_t kGameMaxLineBytes = 64;
constexpr std::size_t kGameMaxNameBytes = 128;
constexpr std::size_t kGameMaxDescriptionBytes = 1024;
constexpr std::size_t kGameMaxSlotBytes = 32;
constexpr std::size_t kGameMaxCaliberBytes = 32;
constexpr std::uint64_t kGameMaxStack = 4'294'967'295ULL;

struct ContainerSlot final {
    std::string name;
    std::string kind;
};

// A record as the document has it; the two number triples kept as written, for the outputs to carry their text.
struct Record final {
    std::string id;
    std::string name;
    std::optional<std::string> description;
    std::vector<std::string> slots;
    std::optional<std::string> weapon; // a path relative to the document
    std::optional<std::uint64_t> stack;
    std::optional<std::string> caliber;
    std::optional<std::vector<ContainerSlot>> container;
    std::optional<Json::Value> groundSize;
    std::optional<Json::Value> color;
};

Error Invalid(std::string message, std::string where) {
    return Error::Make(ErrorCode::InvalidDocument, std::move(message), std::move(where));
}

Error Refused(std::string message, std::string where) {
    return Error::Make(ErrorCode::GameRule, std::move(message), std::move(where));
}

std::string At(const std::string& where, const std::string_view member) { return where + "." + std::string(member); }

std::string RecordAt(const std::size_t index) { return "items[" + std::to_string(index) + "]"; }

std::string RecordAt(const std::size_t index, const Record& record) { return RecordAt(index) + " (" + record.id + ")"; }

// The document's reading, as the item editor reads it: a member written null is one not written.
bool IsNull(const Json::Value value) noexcept { return value.GetKind() == Json::Kind::Null; }

Result<std::string> StringOf(const Json::Value value, const std::string& where) {
    const auto text = value.AsString();
    if (!text) return Base::Err(Invalid("not a string", where));
    return std::string(*text);
}

Result<std::vector<std::string>> StringsOf(const Json::Value value, const std::string& where) {
    const auto array = value.AsArray();
    if (!array) return Base::Err(Invalid("not an array", where));
    std::vector<std::string> strings;
    for (const Json::Value element : *array) {
        auto text = StringOf(element, where + "[" + std::to_string(strings.size()) + "]");
        if (!text) return Base::Err(std::move(text).error());
        strings.push_back(std::move(text).value());
    }
    return strings;
}

Result<std::vector<ContainerSlot>> ContainerOf(const Json::Value value, const std::string& where) {
    const auto array = value.AsArray();
    if (!array) return Base::Err(Invalid("not an array", where));
    std::vector<ContainerSlot> slots;
    for (const Json::Value element : *array) {
        const std::string slotAt = where + "[" + std::to_string(slots.size()) + "]";
        const auto object = element.AsObject();
        std::optional<std::string_view> name;
        std::optional<std::string_view> kind;
        bool other = !object;
        if (object) {
            for (const Json::Member member : *object) {
                const auto text = member.value.AsString();
                if (member.key == "name" && text) {
                    name = *text;
                } else if (member.key == "kind" && text) {
                    kind = *text;
                } else {
                    other = true;
                }
            }
        }
        if (other || !name || !kind) return Base::Err(Invalid("not { \"name\": string, \"kind\": string }", slotAt));
        slots.push_back({std::string(*name), std::string(*kind)});
    }
    return slots;
}

// Three numbers, each finite as a double; the value kept as written.
Result<Json::Value> TripleOf(const Json::Value value, const std::string& where) {
    const auto array = value.AsArray();
    if (!array || array->Size() != 3) return Base::Err(Invalid("not three numbers", where));
    for (const Json::Value element : *array) {
        const auto number = element.AsDouble();
        if (!number) return Base::Err(Invalid("not three numbers", where));
        if (!std::isfinite(*number)) return Base::Err(Invalid("not three finite numbers", where));
    }
    return value;
}

std::array<double, 3> Numbers(const Json::Value triple) {
    std::array<double, 3> numbers{};
    std::size_t index = 0;
    for (const Json::Value element : *triple.AsArray()) numbers[index++] = *element.AsDouble();
    return numbers;
}

// The value read into the member, or the reading's error.
template <class T, class U>
Result<void> Into(T& member, Result<U> read) {
    if (!read) return Base::Err(std::move(read).error());
    member = std::move(read).value();
    return {};
}

// The members a record may leave out, or write null for.
constexpr std::array<std::string_view, 6> kOptional{"description", "weapon", "stack", "caliber", "container", "color"};

Result<Record> ReadRecord(const Json::Value value, const std::string& where) {
    const auto object = value.AsObject();
    if (!object) return Base::Err(Invalid("not an object", where));
    Record record;
    std::set<std::string_view> given;
    for (const Json::Member member : *object) {
        const std::string at = At(where, member.key);
        const std::string_view key = member.key;
        const bool optional = std::find(kOptional.begin(), kOptional.end(), key) != kOptional.end();
        Result<void> read;
        if (optional && IsNull(member.value)) {
            // not written
        } else if (key == "id") {
            read = Into(record.id, StringOf(member.value, at));
        } else if (key == "name") {
            read = Into(record.name, StringOf(member.value, at));
        } else if (key == "description") {
            read = Into(record.description, StringOf(member.value, at));
        } else if (key == "slots") {
            read = Into(record.slots, StringsOf(member.value, at));
        } else if (key == "weapon") {
            read = Into(record.weapon, StringOf(member.value, at));
        } else if (key == "stack") {
            const auto stack = member.value.AsUint64();
            if (stack) record.stack = *stack;
            else read = Base::Err(Invalid("not a whole number from 0", at));
        } else if (key == "caliber") {
            read = Into(record.caliber, StringOf(member.value, at));
        } else if (key == "container") {
            read = Into(record.container, ContainerOf(member.value, at));
        } else if (key == "ground_size") {
            read = Into(record.groundSize, TripleOf(member.value, at));
        } else if (key == "color") {
            read = Into(record.color, TripleOf(member.value, at));
        } else {
            read = Base::Err(Invalid("a member this version does not have", at));
        }
        if (!read) return Base::Err(std::move(read).error());
        given.insert(key);
    }
    for (const std::string_view required : {"id", "name", "slots", "ground_size"}) {
        if (!given.contains(required)) return Base::Err(Invalid("missing", At(where, required)));
    }
    if (record.weapon && record.weapon->empty()) return Base::Err(Invalid("an empty path", At(where, "weapon")));
    if (record.color) {
        for (const double channel : Numbers(*record.color)) {
            if (!(channel >= 0.0 && channel <= 1.0)) return Base::Err(Invalid("a channel not from 0 to 1", At(where, "color")));
        }
    }
    return record;
}

Result<std::vector<Record>> ReadDocument(const Json::Value root) {
    const auto object = root.AsObject();
    if (!object) return Base::Err(Invalid("not an object", "the document"));
    for (const Json::Member member : *object) {
        if (member.key != "schema" && member.key != "version" && member.key != "items") {
            return Base::Err(Invalid("a member this version does not have", std::string(member.key)));
        }
    }
    const std::optional<Json::Value> items = object->Find("items");
    if (!items) return Base::Err(Invalid("missing", "items"));
    const auto array = items->AsArray();
    if (!array) return Base::Err(Invalid("not an array", "items"));
    std::vector<Record> records;
    std::set<std::string, std::less<>> ids;
    for (const Json::Value value : *array) {
        const std::string where = RecordAt(records.size());
        auto record = ReadRecord(value, where);
        if (!record) return Base::Err(std::move(record).error());
        if (record->id.empty()) return Base::Err(Invalid("an empty id", At(where, "id")));
        if (!ids.insert(record->id).second) {
            return Base::Err(Invalid("another record has the id '" + record->id + "'", At(where, "id")));
        }
        records.push_back(std::move(record).value());
    }
    return records;
}

Result<void> Bounded(const std::string_view text, const std::size_t limit, const std::string& where) {
    if (text.empty() || text.size() > limit) {
        return Base::Err(Refused("the game takes 1 to " + std::to_string(limit) + " bytes", where));
    }
    return {};
}

// The checks the game's item reader makes on one file, on the values as it reads them (float).
Result<void> CheckGameItem(const Record& record, const std::string& where) {
    if (auto checked = Bounded(record.id, kGameMaxIdBytes, At(where, "id")); !checked) return checked;
    // The game reads the line ids AssetBuilder makes from the id: item.<id>.name, item.<id>.description.
    if (auto checked = Bounded("item." + record.id + ".name", kGameMaxLineBytes, At(where, "id") + " (the name's line)"); !checked) {
        return checked;
    }
    if (record.description) {
        if (auto checked = Bounded("item." + record.id + ".description", kGameMaxLineBytes, At(where, "id") + " (the description's line)");
            !checked) {
            return checked;
        }
    }
    if (auto checked = Bounded(record.name, kGameMaxNameBytes, At(where, "name")); !checked) return checked;
    if (record.description) {
        if (auto checked = Bounded(*record.description, kGameMaxDescriptionBytes, At(where, "description")); !checked) return checked;
    }
    if (record.slots.empty()) return Base::Err(Refused("the game takes an item with a slot kind", At(where, "slots")));
    for (std::size_t index = 0; index < record.slots.size(); ++index) {
        if (auto checked = Bounded(record.slots[index], kGameMaxSlotBytes, At(where, "slots") + "[" + std::to_string(index) + "]"); !checked) {
            return checked;
        }
    }
    if (record.stack && (*record.stack < 1 || *record.stack > kGameMaxStack)) {
        return Base::Err(Refused("the game takes stacks from 1 to 2^32 - 1", At(where, "stack")));
    }
    if (record.caliber) {
        if (auto checked = Bounded(*record.caliber, kGameMaxCaliberBytes, At(where, "caliber")); !checked) return checked;
        if (!record.stack) return Base::Err(Refused("ammo without stack: the game's ammunition stacks", At(where, "caliber")));
    }
    if (record.weapon && record.stack) return Base::Err(Refused("weapon with stack: the game's weapons do not stack", At(where, "stack")));
    if (record.container) {
        const std::string at = At(where, "container");
        if (record.container->empty()) return Base::Err(Refused("the game takes a container with a slot", at));
        if (record.stack) return Base::Err(Refused("container with stack: the game's stacks hold nothing", at));
        for (std::size_t index = 0; index < record.container->size(); ++index) {
            const ContainerSlot& slot = (*record.container)[index];
            const std::string slotAt = at + "[" + std::to_string(index) + "]";
            if (auto checked = Bounded(slot.name, kGameMaxSlotBytes, slotAt + ".name"); !checked) return checked;
            if (auto checked = Bounded(slot.kind, kGameMaxSlotBytes, slotAt + ".kind"); !checked) return checked;
            for (std::size_t other = 0; other < index; ++other) {
                if ((*record.container)[other].name == slot.name) {
                    return Base::Err(Refused("the game takes a container whose slots have names of their own", slotAt + ".name"));
                }
            }
        }
    }
    for (const double size : Numbers(*record.groundSize)) {
        const auto read = static_cast<float>(size);
        if (!(std::isfinite(read) && read > 0.0F)) {
            return Base::Err(Refused("the game reads ground sizes as positive finite floats", At(where, "ground_size")));
        }
    }
    // A colour channel the document takes, from 0 to 1 as a double, is one as a float too: the game's check holds.
    return {};
}

// The path relative to a folder (a content path, "" for the root), or none when it is not under it. The part of a
// content path below a folder is a content path, which is a path the game takes in its tables.
std::optional<std::string> Below(const std::string_view folder, const std::string_view path) {
    if (folder.empty()) return std::string(path);
    if (path.size() <= folder.size() + 1 || path.substr(0, folder.size()) != folder || path[folder.size()] != '/') return std::nullopt;
    return std::string(path.substr(folder.size() + 1));
}

std::string_view FolderOf(const std::string_view path) {
    const std::size_t slash = path.rfind('/');
    return slash == std::string_view::npos ? std::string_view() : path.substr(0, slash);
}

// A parameter's file parsed, its root an object. InvalidManifest when the parameter is not a content path;
// InvalidDocument when the file is not JSON or not an object.
struct ParameterFile final {
    std::string path;
    Json::Document document;
};

Result<ParameterFile> ReadParameter(ConvertInput& input, const std::string_view name) {
    const std::string& path = *input.build.Parameter(name);
    const std::string where = "params." + std::string(name) + ": " + path;
    if (!Asset::IsRelativeContentPath(path)) return Base::Err(Error::Make(ErrorCode::InvalidManifest, "not a relative content path", where));
    auto bytes = input.files.Read(path);
    if (!bytes) return Base::Err(std::move(bytes).error());
    auto document = Json::Parse(AsText(*bytes));
    if (!document) return Base::Err(Invalid("not JSON", where));
    if (!document->Root().AsObject()) return Base::Err(Invalid("not an object", where));
    return ParameterFile{path, std::move(document).value()};
}

// The weapon table's paths, each relative to its folder: the strings of its "weapons".
Result<std::vector<std::string>> WeaponPaths(const ParameterFile& table) {
    const std::string where = "params." + std::string(kWeapons) + ": " + table.path;
    const std::optional<Json::Value> weapons = table.document.Root().AsObject()->Find("weapons");
    if (!weapons) return Base::Err(Invalid("the weapon table has no weapons", where));
    auto paths = StringsOf(*weapons, where + ": weapons");
    if (!paths) return Base::Err(std::move(paths).error());
    return paths;
}

// The kinds of the character's equipment slots: each "kind" of its "equipment_slots".
Result<std::set<std::string, std::less<>>> CharacterKinds(const ParameterFile& character) {
    const std::string where = "params." + std::string(kCharacter) + ": " + character.path + ": equipment_slots";
    const std::optional<Json::Value> slots = character.document.Root().AsObject()->Find("equipment_slots");
    if (!slots) return Base::Err(Invalid("missing", where));
    const auto array = slots->AsArray();
    if (!array) return Base::Err(Invalid("not an array", where));
    std::set<std::string, std::less<>> kinds;
    for (const Json::Value slot : *array) {
        std::optional<std::string_view> text;
        if (const auto object = slot.AsObject()) {
            if (const std::optional<Json::Value> kind = object->Find("kind")) {
                if (const auto string = kind->AsString()) text = *string;
            }
        }
        if (!text) return Base::Err(Invalid("a slot without a string kind", where));
        kinds.emplace(*text);
    }
    return kinds;
}

// The item's weapon as the game's item file names it: relative to the weapon table's folder, and listed in it.
Result<std::string> GameWeapon(ConvertInput& input, const std::string& reference, const ParameterFile& table,
                               const std::vector<std::string>& listed, const std::string& where) {
    // A path that cannot name a content file is one the item editor kept as written; here it is refused.
    auto path = input.Path(reference, where);
    if (!path) return Base::Err(std::move(path).error());
    if (auto bytes = input.files.Read(*path); !bytes) {
        Error error = std::move(bytes).error();
        if (error.code == ErrorCode::CaseMismatch) return Base::Err(std::move(error));
        return Base::Err(Error::Make(ErrorCode::InvalidReference, "no file can be read at this path",
                                     Base::CauseDetail(error, where + ": " + reference)));
    }
    std::optional<std::string> relative = Below(FolderOf(table.path), *path);
    if (!relative) {
        return Base::Err(Refused("the game takes a weapon in the weapon table's folder", where + ": " + *path));
    }
    if (std::find(listed.begin(), listed.end(), *relative) == listed.end()) {
        return Base::Err(Refused("the game takes a weapon its weapon table lists", where + ": " + *relative + " is not in " + table.path));
    }
    return std::move(*relative);
}

Result<std::string> Finished(Json::Writer& writer, std::string& text, const std::string& where) {
    if (auto done = writer.Finish(); !done) {
        return Base::Err(Invalid("cannot be written as JSON", Base::CauseDetail(done.error(), where)));
    }
    return text + "\n";
}

void Line(Json::Writer& writer, const std::string_view member, const std::string& id, const std::string& text) {
    writer.Key(member);
    writer.BeginObject();
    writer.Key("line");
    writer.String("item." + id + "." + std::string(member));
    writer.Key("text");
    writer.String(text);
    writer.EndObject();
}

// An item file, its members in the order the game's reader lists them; a member the item has not is not written.
Result<std::string> ItemText(const Record& record, const std::optional<std::string>& weapon, const std::string& where) {
    std::string text;
    // Every member on a line of its own, its value on that line.
    Json::Writer writer(text, Json::Layout{.indent = 2, .lines = 1});
    writer.BeginObject();
    writer.Key("version");
    writer.Uint(kItem.version);
    writer.Key("id");
    writer.String(record.id);
    Line(writer, "name", record.id, record.name);
    if (record.description) Line(writer, "description", record.id, *record.description);
    writer.Key("slots");
    writer.BeginArray();
    for (const std::string& kind : record.slots) writer.String(kind);
    writer.EndArray();
    if (weapon) {
        writer.Key("weapon");
        writer.String(*weapon);
    }
    if (record.stack) {
        writer.Key("stack");
        writer.Uint(*record.stack);
    }
    if (record.caliber) {
        writer.Key("ammo");
        writer.BeginObject();
        writer.Key("caliber");
        writer.String(*record.caliber);
        writer.EndObject();
    }
    if (record.container) {
        writer.Key("container");
        writer.BeginArray();
        for (const ContainerSlot& slot : *record.container) {
            writer.BeginObject();
            writer.Key("name");
            writer.String(slot.name);
            writer.Key("kind");
            writer.String(slot.kind);
            writer.EndObject();
        }
        writer.EndArray();
    }
    writer.Key("ground");
    writer.BeginObject();
    writer.Key("size");
    Json::WriteValue(writer, *record.groundSize);
    writer.EndObject();
    if (record.color) {
        writer.Key("look");
        writer.BeginObject();
        writer.Key("color");
        Json::WriteValue(writer, *record.color);
        writer.EndObject();
    }
    writer.EndObject();
    return Finished(writer, text, where);
}

// The item table: each item file's path relative to the table's folder, in the document's order.
Result<std::string> ListText(const std::vector<std::string>& paths) {
    std::string text;
    // One item file per line.
    Json::Writer writer(text, Json::Layout{.indent = 2, .lines = 2});
    writer.BeginObject();
    writer.Key("version");
    writer.Uint(kList.version);
    writer.Key("items");
    writer.BeginArray();
    for (const std::string& path : paths) writer.String(path);
    writer.EndArray();
    writer.EndObject();
    return Finished(writer, text, "items");
}

Result<std::vector<ConvertedOutput>> Convert(ConvertInput& input) {
    auto records = ReadDocument(input.source.Root());
    if (!records) return Base::Err(std::move(records).error());
    if (records->empty()) return Base::Err(Refused("the game's item table names an item", "items"));
    for (std::size_t index = 0; index < records->size(); ++index) {
        if (auto checked = CheckGameItem((*records)[index], RecordAt(index, (*records)[index])); !checked) {
            return Base::Err(std::move(checked).error());
        }
    }

    // Across the files, as the game's world checks them: a weapon its table lists, and every slot kind a place.
    auto table = ReadParameter(input, kWeapons);
    if (!table) return Base::Err(std::move(table).error());
    auto listed = WeaponPaths(*table);
    if (!listed) return Base::Err(std::move(listed).error());
    auto character = ReadParameter(input, kCharacter);
    if (!character) return Base::Err(std::move(character).error());
    auto kinds = CharacterKinds(*character);
    if (!kinds) return Base::Err(std::move(kinds).error());
    for (const Record& record : *records) {
        if (record.container) {
            for (const ContainerSlot& slot : *record.container) kinds->insert(slot.kind);
        }
    }
    std::vector<std::optional<std::string>> weapons;
    for (std::size_t index = 0; index < records->size(); ++index) {
        const Record& record = (*records)[index];
        const std::string where = RecordAt(index, record);
        for (std::size_t slot = 0; slot < record.slots.size(); ++slot) {
            if (!kinds->contains(record.slots[slot])) {
                return Base::Err(Refused("the game takes a slot kind the character or an item's container has",
                                         At(where, "slots") + "[" + std::to_string(slot) + "]: " + record.slots[slot]));
            }
        }
        if (!record.weapon) {
            weapons.emplace_back();
            continue;
        }
        auto weapon = GameWeapon(input, *record.weapon, *table, *listed, At(where, "weapon"));
        if (!weapon) return Base::Err(std::move(weapon).error());
        weapons.emplace_back(std::move(weapon).value());
    }

    // The item files, each where the manifest puts its record, and the table naming them from its own folder.
    const std::string_view listFolder = FolderOf(input.build.Output(kList.role)->path);
    const BuildOutput& item = *input.build.Output(kItem.role);
    std::vector<ConvertedOutput> outputs;
    std::vector<std::string> paths;
    for (std::size_t index = 0; index < records->size(); ++index) {
        const Record& record = (*records)[index];
        const std::string where = RecordAt(index, record);
        const std::string path = item.Expanded(record.id).path;
        std::optional<std::string> relative = Below(listFolder, path);
        if (!relative) {
            return Base::Err(Error::Make(ErrorCode::InvalidManifest, "the game takes item files in the item table's folder",
                                         "outputs." + item.role + " of " + where + ": " + path));
        }
        paths.push_back(std::move(*relative));
        auto text = ItemText(record, weapons[index], where);
        if (!text) return Base::Err(std::move(text).error());
        outputs.push_back({kItem.role, std::move(text).value(), record.id});
    }
    auto list = ListText(paths);
    if (!list) return Base::Err(std::move(list).error());
    outputs.insert(outputs.begin(), ConvertedOutput{kList.role, std::move(list).value()});
    return outputs;
}

} // namespace

const Converter& ItemDbConverter() {
    static const Converter converter{"gyo.item_db", 1, kOutputs, kParameters, &Convert};
    return converter;
}

} // namespace asset_builder::detail
