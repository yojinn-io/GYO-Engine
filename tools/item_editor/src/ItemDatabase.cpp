#include "item_editor/ItemDatabase.hpp"

#include "FileAccess.hpp"

#include "engine/base/Assert.hpp"
#include "engine/json/Writer.hpp"

#include <algorithm>
#include <cstddef>
#include <map>
#include <optional>
#include <set>
#include <utility>

namespace item_editor {
namespace {

namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;

// The member's value as an array or a string, when it has one of that kind.
std::optional<Json::ArrayView> ArrayMember(const std::optional<Json::ObjectView> object, const std::string_view key) {
    const auto value = object ? object->Find(key) : std::nullopt;
    if (!value) return std::nullopt;
    const auto array = value->AsArray();
    if (!array) return std::nullopt;
    return *array;
}

std::optional<std::string_view> StringMember(const std::optional<Json::ObjectView> object, const std::string_view key) {
    const auto value = object ? object->Find(key) : std::nullopt;
    if (!value) return std::nullopt;
    const auto text = value->AsString();
    if (!text) return std::nullopt;
    return *text;
}

std::optional<Json::ObjectView> ObjectOf(const Json::Value value) {
    const auto object = value.AsObject();
    if (!object) return std::nullopt;
    return *object;
}

Error TableError(const std::string_view file, std::string why) {
    return Error::Make(ErrorCode::InvalidTable, "not the table the game reads", std::string(file) + ": " + std::move(why));
}

// A table of paths: { "version": 1, "<key>": ["<path>", ...] } with at least one path, each once (the game's
// ParseItemList and ParseWeaponList).
Result<std::vector<std::string>> ReadPathTable(const std::string_view text, const std::string_view file,
                                               const std::string_view key) {
    const auto document = Json::Parse(text);
    if (!document) return Base::Err(TableError(file, Base::CauseDetail(document.error())));
    const auto root = ObjectOf(document->Root());
    if (!root) return Base::Err(TableError(file, "is not an object"));
    const auto version = root->Find("version");
    const auto versionNumber = version ? version->AsInt64() : Json::JsonResult<std::int64_t>(0);
    if (!versionNumber || *versionNumber != 1) return Base::Err(TableError(file, "is not of version 1"));
    const auto array = ArrayMember(root, key);
    if (!array) return Base::Err(TableError(file, std::string(key) + " is not an array"));
    std::vector<std::string> paths;
    for (const Json::Value entry : *array) {
        const auto path = entry.AsString();
        if (!path) return Base::Err(TableError(file, "an entry is not a string"));
        if (std::find(paths.begin(), paths.end(), *path) != paths.end()) {
            return Base::Err(TableError(file, "names '" + std::string(*path) + "' twice"));
        }
        paths.emplace_back(*path);
    }
    if (paths.empty()) return Base::Err(TableError(file, "names nothing"));
    return paths;
}

// The kinds of the character's equipment_slots, each once.
Result<std::vector<std::string>> ReadCharacterKinds(const std::string_view text) {
    const auto document = Json::Parse(text);
    if (!document) return Base::Err(TableError(kCharacterFile, Base::CauseDetail(document.error())));
    const auto array = ArrayMember(ObjectOf(document->Root()), "equipment_slots");
    if (!array) return Base::Err(TableError(kCharacterFile, "has no equipment_slots array"));
    std::vector<std::string> kinds;
    for (const Json::Value slot : *array) {
        const auto kindText = StringMember(ObjectOf(slot), "kind");
        if (!kindText) return Base::Err(TableError(kCharacterFile, "has an equipment slot without a kind"));
        if (std::find(kinds.begin(), kinds.end(), *kindText) == kinds.end()) kinds.emplace_back(*kindText);
    }
    return kinds;
}

std::string Join(const std::string& root, const std::string_view path) {
    return root + "/" + std::string(path);
}

std::string Describe(const std::vector<Problem>& problems) {
    std::string text;
    for (const Problem& problem : problems) {
        if (!text.empty()) text += "; ";
        text += problem.item;
        if (!problem.field.empty()) text += "." + problem.field;
        text += ": " + problem.message;
    }
    return text;
}

// A record's id names its folder: a part of a path inside the content.
bool FolderName(const std::string_view id) {
    return !id.empty() && id.size() <= kMaxIdBytes && id != "." && id != ".." && id.find_first_of("/\\:") == std::string_view::npos;
}

// items.json as the editor writes it: one line, as the shipped one.
std::string WriteTable(const std::vector<std::string>& paths) {
    std::string text;
    Json::Writer writer(text);
    writer.BeginArray();
    for (const std::string& path : paths) writer.String(path);
    writer.EndArray();
    const auto done = writer.Finish();
    GYO_ASSERT(done.has_value()); // paths read from JSON or checked ids
    return "{ \"version\": 1, \"items\": " + text + " }\n";
}

Error NoItem(const std::string_view id) {
    return Error::Make(ErrorCode::UnknownItem, "no item of that id", std::string(id));
}

} // namespace

Result<ItemDatabase> ItemDatabase::Open(std::string root) {
    ItemDatabase database(std::move(root));
    const auto readTable = [&](const std::string_view file) { return detail::ReadText(Join(database.root_, file)); };

    auto itemTable = readTable(kItemTable);
    if (!itemTable) return Base::Err(std::move(itemTable).error());
    auto itemPaths = ReadPathTable(*itemTable, kItemTable, "items");
    if (!itemPaths) return Base::Err(std::move(itemPaths).error());
    auto weaponTable = readTable(kWeaponTable);
    if (!weaponTable) return Base::Err(std::move(weaponTable).error());
    auto weapons = ReadPathTable(*weaponTable, kWeaponTable, "weapons");
    if (!weapons) return Base::Err(std::move(weapons).error());
    auto character = readTable(kCharacterFile);
    if (!character) return Base::Err(std::move(character).error());
    auto kinds = ReadCharacterKinds(*character);
    if (!kinds) return Base::Err(std::move(kinds).error());
    database.weapons_ = std::move(*weapons);
    database.characterKinds_ = std::move(*kinds);

    State opened;
    opened.table = *itemPaths;
    for (const std::string& path : *itemPaths) {
        auto text = detail::ReadText(Join(database.root_, std::string(kItemFolder) + path));
        if (!text) {
            database.failures_.push_back(ItemFailure{path, std::move(text).error()});
            continue;
        }
        auto file = ReadItem(*text);
        if (!file) {
            database.failures_.push_back(ItemFailure{path, std::move(file).error()});
            continue;
        }
        opened.items.push_back(ItemEntry{path, file->fields});
        database.savedFiles_.emplace(path, std::move(*file));
    }
    database.savedTable_ = std::move(*itemPaths);
    database.states_.push_back(std::move(opened));
    return database;
}

const ItemEntry* ItemDatabase::Find(const std::string_view id) const noexcept {
    const std::vector<ItemEntry>& items = Now().items;
    const auto found = std::find_if(items.begin(), items.end(), [&](const ItemEntry& entry) { return entry.fields.id == id; });
    return found == items.end() ? nullptr : &*found;
}

void ItemDatabase::Step(State state) {
    states_.resize(done_ + 1);
    states_.push_back(std::move(state));
    ++done_;
}

Result<bool> ItemDatabase::Set(const std::string_view id, const std::string_view field, const Json::Value value) {
    const ItemEntry* entry = Find(id);
    if (entry == nullptr) return Base::Err(NoItem(id));
    const FieldInfo* info = FindField(field);
    if (info == nullptr) return Base::Err(Error::Make(ErrorCode::UnknownField, "no field of that name", std::string(field)));
    ItemFields after = entry->fields;
    if (auto set = SetField(after, info->field, value); !set) return Base::Err(std::move(set).error());
    if (after == entry->fields) return false;
    const auto index = static_cast<std::size_t>(entry - Now().items.data());
    State next = Now();
    next.items[index].fields = std::move(after);
    Step(std::move(next));
    return true;
}

Result<std::vector<std::string>> ItemDatabase::ListOf(const std::string_view id, const std::string_view field) const {
    const ItemEntry* entry = Find(id);
    if (entry == nullptr) return Base::Err(NoItem(id));
    const FieldInfo* info = FindField(field);
    if (info == nullptr) return Base::Err(Error::Make(ErrorCode::UnknownField, "no field of that name", std::string(field)));
    if (info->field != Field::Slots && info->field != Field::Container) {
        return Base::Err(Error::Make(ErrorCode::InvalidValue, "not a list field", std::string(field)));
    }
    const std::string text = FieldText(entry->fields, info->field);
    const auto document = Json::Parse(text);
    GYO_ASSERT(document.has_value()); // FieldText writes JSON
    std::vector<std::string> elements;
    const auto array = document->Root().AsArray();
    if (!array) return elements; // null: no container yet
    for (const Json::Value element : *array) {
        std::string compact;
        Json::Writer writer(compact);
        Json::WriteValue(writer, element);
        const auto done = writer.Finish();
        GYO_ASSERT(done.has_value()); // a value of a parsed document
        elements.push_back(std::move(compact));
    }
    return elements;
}

Result<bool> ItemDatabase::SetList(const std::string_view id, const std::string_view field, const std::vector<std::string>& elements) {
    std::string text = "[";
    for (std::size_t index = 0; index < elements.size(); ++index) {
        if (index > 0) text += ",";
        text += elements[index];
    }
    text += "]";
    const auto document = Json::Parse(text);
    GYO_ASSERT(document.has_value()); // compact JSON values joined
    return Set(id, field, document->Root());
}

Result<bool> ItemDatabase::InsertElement(const std::string_view id, const std::string_view field, const std::size_t index,
                                         const Json::Value element) {
    auto elements = ListOf(id, field);
    if (!elements) return Base::Err(std::move(elements).error());
    if (index > elements->size()) return Base::Err(Error::Make(ErrorCode::InvalidValue, "the index is out of the list", std::string(field)));
    std::string compact;
    Json::Writer writer(compact);
    Json::WriteValue(writer, element);
    if (auto done = writer.Finish(); !done) {
        return Base::Err(Error::Make(ErrorCode::InvalidValue, "the element cannot be written as JSON", Base::CauseDetail(done.error(), field)));
    }
    elements->insert(elements->begin() + static_cast<std::ptrdiff_t>(index), std::move(compact));
    return SetList(id, field, *elements);
}

Result<bool> ItemDatabase::RemoveElement(const std::string_view id, const std::string_view field, const std::size_t index) {
    auto elements = ListOf(id, field);
    if (!elements) return Base::Err(std::move(elements).error());
    if (index >= elements->size()) return Base::Err(Error::Make(ErrorCode::InvalidValue, "the index is out of the list", std::string(field)));
    elements->erase(elements->begin() + static_cast<std::ptrdiff_t>(index));
    return SetList(id, field, *elements);
}

Result<bool> ItemDatabase::MoveElement(const std::string_view id, const std::string_view field, const std::size_t from,
                                       const std::size_t to) {
    auto elements = ListOf(id, field);
    if (!elements) return Base::Err(std::move(elements).error());
    if (from >= elements->size() || to >= elements->size()) {
        return Base::Err(Error::Make(ErrorCode::InvalidValue, "the index is out of the list", std::string(field)));
    }
    std::string moved = std::move((*elements)[from]);
    elements->erase(elements->begin() + static_cast<std::ptrdiff_t>(from));
    elements->insert(elements->begin() + static_cast<std::ptrdiff_t>(to), std::move(moved));
    return SetList(id, field, *elements);
}

Result<void> ItemDatabase::AddItem(const std::string_view id, const std::optional<std::string_view> from) {
    const auto refuse = [&](std::string why) {
        return Base::Err(Error::Make(ErrorCode::InvalidValue, "the item cannot be added", std::string(id) + " " + std::move(why)));
    };
    if (!FolderName(id)) return refuse("is not 1 to 64 bytes that make a folder name");
    if (Find(id) != nullptr) return refuse("is another item's id");
    const std::string path = std::string(id) + "/item.json";
    const State& now = Now();
    if (std::find(now.table.begin(), now.table.end(), path) != now.table.end()) return refuse("has a file items.json names");
    // A file items.json does not name, or one removed but not yet saved, is still on the disk.
    auto there = detail::Exists(Join(root_, std::string(kItemFolder) + path));
    if (!there) return Base::Err(std::move(there).error());
    if (*there) return refuse("has a file at " + std::string(kItemFolder) + path);

    ItemFields fields;
    if (from) {
        const ItemEntry* source = Find(*from);
        if (source == nullptr) return Base::Err(NoItem(*from));
        fields = source->fields;
        if (fields.description) fields.description->line = "item." + std::string(id) + ".description";
    } else {
        fields.name.text = std::string(id);
        if (!characterKinds_.empty()) fields.slots.push_back(characterKinds_.front());
        fields.groundSize = Triple{0.2, 0.2, 0.2};
    }
    fields.id = std::string(id);
    fields.name.line = "item." + std::string(id) + ".name";
    State next = now;
    next.table.push_back(path);
    next.items.push_back(ItemEntry{path, std::move(fields)});
    Step(std::move(next));
    return {};
}

Result<void> ItemDatabase::RemoveItem(const std::string_view id) {
    const ItemEntry* entry = Find(id);
    if (entry == nullptr) return Base::Err(NoItem(id));
    State next = Now();
    const std::string path = entry->path;
    next.table.erase(std::find(next.table.begin(), next.table.end(), path));
    next.items.erase(next.items.begin() + (entry - Now().items.data()));
    Step(std::move(next));
    return {};
}

bool ItemDatabase::Undo() {
    if (!CanUndo()) return false;
    --done_;
    return true;
}

bool ItemDatabase::Redo() {
    if (!CanRedo()) return false;
    ++done_;
    return true;
}

bool ItemDatabase::Unsaved() const noexcept {
    const State& now = Now();
    if (now.table != savedTable_) return true;
    return std::any_of(now.items.begin(), now.items.end(), [&](const ItemEntry& entry) {
        const auto saved = savedFiles_.find(entry.path);
        return saved == savedFiles_.end() || saved->second.fields != entry.fields;
    });
}

std::vector<Problem> ItemDatabase::Check() const {
    const std::vector<ItemEntry>& items = Now().items;
    std::vector<Problem> problems;
    std::set<std::string> ids;
    std::map<std::string, std::string> lineTexts;
    std::set<std::string> kinds(characterKinds_.begin(), characterKinds_.end());
    for (const ItemEntry& entry : items) {
        for (const ContainerSlot& slot : entry.fields.container) kinds.insert(slot.kind);
    }
    const auto lineTaken = [&](const Line& line) {
        const auto [found, fresh] = lineTexts.try_emplace(line.line, line.text);
        return !fresh && found->second != line.text;
    };
    for (const ItemEntry& entry : items) {
        const ItemFields& fields = entry.fields;
        std::vector<Problem> own = CheckRecord(fields);
        problems.insert(problems.end(), own.begin(), own.end());
        if (!ids.insert(fields.id).second) problems.push_back(Problem{fields.id, "", "another item has the id (" + entry.path + ")"});
        if (fields.weapon && std::find(weapons_.begin(), weapons_.end(), *fields.weapon) == weapons_.end()) {
            problems.push_back(Problem{fields.id, "weapon", "'" + *fields.weapon + "' is not in " + std::string(kWeaponTable)});
        }
        if (lineTaken(fields.name)) {
            problems.push_back(Problem{fields.id, "name", "the line '" + fields.name.line + "' has another text in another place"});
        }
        if (fields.description && lineTaken(*fields.description)) {
            problems.push_back(Problem{fields.id, "description",
                                       "the line '" + fields.description->line + "' has another text in another place"});
        }
        for (const std::string& kind : fields.slots) {
            if (!kinds.contains(kind)) {
                problems.push_back(Problem{fields.id, "slots",
                                           "no slot of the kind '" + kind + "': not the character's, nor inside any item"});
            }
        }
    }
    return problems;
}

Result<std::vector<std::string>> ItemDatabase::Save() {
    if (const std::vector<Problem> problems = Check(); !problems.empty()) {
        return Base::Err(Error::Make(ErrorCode::InvalidContent, "the items break a rule the game checks", Describe(problems)));
    }
    const State& now = Now();
    std::vector<std::string> done;
    for (const ItemEntry& entry : now.items) {
        const auto saved = savedFiles_.find(entry.path);
        if (saved != savedFiles_.end() && saved->second.fields == entry.fields) continue;
        auto text = WriteItem(entry.fields, saved != savedFiles_.end() ? saved->second : ItemFile{});
        if (!text) return Base::Err(std::move(text).error());
        const std::string path = std::string(kItemFolder) + entry.path;
        if (auto written = detail::WriteTextReplacing(Join(root_, path), *text); !written) return Base::Err(std::move(written).error());
        // What is on the disk now: its members as written.
        auto file = ReadItem(*text);
        GYO_ASSERT(file.has_value() && file->fields == entry.fields);
        savedFiles_.insert_or_assign(entry.path, std::move(*file));
        done.push_back(path);
    }
    if (now.table != savedTable_) {
        if (auto written = detail::WriteTextReplacing(Join(root_, kItemTable), WriteTable(now.table)); !written) {
            return Base::Err(std::move(written).error());
        }
        const std::vector<std::string> before = std::exchange(savedTable_, now.table);
        done.emplace_back(kItemTable);
        for (const std::string& path : before) {
            if (std::find(now.table.begin(), now.table.end(), path) != now.table.end()) continue;
            const std::string file = std::string(kItemFolder) + path;
            if (auto removed = detail::RemoveFile(Join(root_, file)); !removed) return Base::Err(std::move(removed).error());
            savedFiles_.erase(path);
            done.push_back(file);
        }
    }
    return done;
}

} // namespace item_editor
