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

    for (std::string& path : *itemPaths) {
        auto text = detail::ReadText(Join(database.root_, std::string(kItemFolder) + path));
        if (!text) {
            database.failures_.push_back(ItemFailure{std::move(path), std::move(text).error()});
            continue;
        }
        auto file = ReadItem(*text);
        if (!file) {
            database.failures_.push_back(ItemFailure{std::move(path), std::move(file).error()});
            continue;
        }
        ItemFields fields = file->fields;
        database.items_.push_back(ItemEntry{std::move(path), std::move(*file), std::move(fields)});
    }
    return database;
}

const ItemEntry* ItemDatabase::Find(const std::string_view id) const noexcept {
    const auto found = std::find_if(items_.begin(), items_.end(), [&](const ItemEntry& entry) { return entry.fields.id == id; });
    return found == items_.end() ? nullptr : &*found;
}

Result<bool> ItemDatabase::Set(const std::string_view id, const std::string_view field, const Json::Value value) {
    const ItemEntry* entry = Find(id);
    if (entry == nullptr) return Base::Err(Error::Make(ErrorCode::UnknownItem, "no item of that id", std::string(id)));
    const FieldInfo* info = FindField(field);
    if (info == nullptr) return Base::Err(Error::Make(ErrorCode::UnknownField, "no field of that name", std::string(field)));
    ItemFields after = entry->fields;
    if (auto set = SetField(after, info->field, value); !set) return Base::Err(std::move(set).error());
    if (after == entry->fields) return false;
    const auto index = static_cast<std::size_t>(entry - items_.data());
    steps_.resize(done_);
    steps_.push_back(Step{index, entry->fields, after});
    items_[index].fields = std::move(after);
    ++done_;
    return true;
}

Result<std::vector<std::string>> ItemDatabase::ListOf(const std::string_view id, const std::string_view field) const {
    const ItemEntry* entry = Find(id);
    if (entry == nullptr) return Base::Err(Error::Make(ErrorCode::UnknownItem, "no item of that id", std::string(id)));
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

Result<bool> ItemDatabase::Insert(const std::string_view id, const std::string_view field, const std::size_t index,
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

Result<bool> ItemDatabase::Remove(const std::string_view id, const std::string_view field, const std::size_t index) {
    auto elements = ListOf(id, field);
    if (!elements) return Base::Err(std::move(elements).error());
    if (index >= elements->size()) return Base::Err(Error::Make(ErrorCode::InvalidValue, "the index is out of the list", std::string(field)));
    elements->erase(elements->begin() + static_cast<std::ptrdiff_t>(index));
    return SetList(id, field, *elements);
}

Result<bool> ItemDatabase::Move(const std::string_view id, const std::string_view field, const std::size_t from, const std::size_t to) {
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

bool ItemDatabase::Undo() {
    if (!CanUndo()) return false;
    --done_;
    items_[steps_[done_].item].fields = steps_[done_].before;
    return true;
}

bool ItemDatabase::Redo() {
    if (!CanRedo()) return false;
    items_[steps_[done_].item].fields = steps_[done_].after;
    ++done_;
    return true;
}

bool ItemDatabase::Unsaved() const noexcept {
    return std::any_of(items_.begin(), items_.end(), [](const ItemEntry& entry) { return entry.fields != entry.saved.fields; });
}

std::vector<Problem> ItemDatabase::Check() const {
    std::vector<Problem> problems;
    std::set<std::string> ids;
    std::map<std::string, std::string> lineTexts;
    std::set<std::string> kinds(characterKinds_.begin(), characterKinds_.end());
    for (const ItemEntry& entry : items_) {
        for (const ContainerSlot& slot : entry.fields.container) kinds.insert(slot.kind);
    }
    const auto lineTaken = [&](const Line& line) {
        const auto [found, fresh] = lineTexts.try_emplace(line.line, line.text);
        return !fresh && found->second != line.text;
    };
    for (const ItemEntry& entry : items_) {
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

std::string ItemDatabase::PathOf(const ItemEntry& entry) const {
    return std::string(kItemFolder) + entry.path;
}

Result<std::vector<std::string>> ItemDatabase::Save() {
    if (const std::vector<Problem> problems = Check(); !problems.empty()) {
        return Base::Err(Error::Make(ErrorCode::InvalidContent, "the items break a rule the game checks", Describe(problems)));
    }
    std::vector<std::string> written;
    for (ItemEntry& entry : items_) {
        if (entry.fields == entry.saved.fields) continue;
        auto text = WriteItem(entry.fields, entry.saved);
        if (!text) return Base::Err(std::move(text).error());
        const std::string path = PathOf(entry);
        if (auto done = detail::WriteTextReplacing(Join(root_, path), *text); !done) return Base::Err(std::move(done).error());
        // What is on disk now: its members as written.
        auto saved = ReadItem(*text);
        GYO_ASSERT(saved.has_value() && saved->fields == entry.fields);
        entry.saved = std::move(*saved);
        written.push_back(path);
    }
    return written;
}

} // namespace item_editor
