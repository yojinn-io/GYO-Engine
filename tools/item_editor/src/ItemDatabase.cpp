#include "item_editor/ItemDatabase.hpp"

#include "item_editor/ItemDocument.hpp"
#include "item_editor/References.hpp"

#include "FileAccess.hpp"

#include "engine/base/Assert.hpp"
#include "engine/json/Writer.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>

namespace item_editor {
namespace {

namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;

Error NoItem(const std::string_view id) {
    return Error::Make(ErrorCode::UnknownItem, "no record of that id", std::string(id));
}

Error NoField(const std::string_view field) {
    return Error::Make(ErrorCode::UnknownField, "no field of that name", std::string(field));
}

Error OutOfList(const std::string_view field) {
    return Error::Make(ErrorCode::InvalidValue, "the index is out of the list", std::string(field));
}

// Every weapon through convert; the first error stops it.
template <class Convert>
Result<std::vector<ItemFields>> WithWeapons(std::vector<ItemFields> items, Convert&& convert) {
    for (ItemFields& fields : items) {
        if (!fields.weapon) continue;
        auto converted = convert(*fields.weapon);
        if (!converted) return Base::Err(std::move(converted).error());
        fields.weapon = std::move(converted).value();
    }
    return items;
}

std::string Compact(const Json::Value value) {
    std::string text;
    Json::Writer writer(text);
    Json::WriteValue(writer, value);
    const auto done = writer.Finish();
    GYO_ASSERT(done.has_value()); // a value of a parsed document
    return text;
}

} // namespace

Result<ItemDatabase> ItemDatabase::Open(const std::string& path) {
    const auto placed = [&](Error error) {
        error.detail = path + ": " + error.detail;
        return Base::Err(std::move(error));
    };
    auto stamp = detail::StampOf(path);
    if (!stamp) return Base::Err(std::move(stamp).error());
    auto text = detail::ReadText(path);
    if (!text) return Base::Err(std::move(text).error());
    auto items = ParseItemDocument(*text);
    if (!items) return placed(std::move(items).error());
    auto absolute = WithWeapons(std::move(items).value(),
                                [&](const std::string& reference) { return ResolveReference(path, reference); });
    if (!absolute) return placed(std::move(absolute).error());
    ItemDatabase database;
    database.path_ = path;
    database.stamp_ = *stamp;
    database.saved_ = *absolute;
    database.states_ = {std::move(absolute).value()};
    return database;
}

const ItemFields* ItemDatabase::Find(const std::string_view id) const noexcept {
    const Records& items = Now();
    const auto found = std::find_if(items.begin(), items.end(), [&](const ItemFields& fields) { return fields.id == id; });
    return found == items.end() ? nullptr : &*found;
}

void ItemDatabase::Step(Records records) {
    states_.resize(done_ + 1);
    states_.push_back(std::move(records));
    ++done_;
}

Result<bool> ItemDatabase::SetFields(const std::size_t index, ItemFields fields) {
    if (fields == Now()[index]) return false;
    Records next = Now();
    next[index] = std::move(fields);
    Step(std::move(next));
    return true;
}

Result<bool> ItemDatabase::Set(const std::string_view id, const std::string_view field, const Json::Value value) {
    const ItemFields* current = Find(id);
    if (current == nullptr) return Base::Err(NoItem(id));
    const FieldInfo* info = FindField(field);
    if (info == nullptr) return Base::Err(NoField(field));
    ItemFields after = *current;
    if (auto set = SetField(after, info->field, value); !set) return Base::Err(std::move(set).error());
    if (info->field == Field::Weapon && after.weapon) {
        auto absolute = Absolute(*after.weapon);
        if (!absolute) return Base::Err(std::move(absolute).error());
        after.weapon = std::move(absolute).value();
    }
    return SetFields(static_cast<std::size_t>(current - Now().data()), std::move(after));
}

Result<std::vector<std::string>> ItemDatabase::ListOf(const std::string_view id, const std::string_view field) const {
    const ItemFields* fields = Find(id);
    if (fields == nullptr) return Base::Err(NoItem(id));
    const FieldInfo* info = FindField(field);
    if (info == nullptr || (info->field != Field::Slots && info->field != Field::Container)) return Base::Err(NoField(field));
    const auto document = Json::Parse(FieldText(*fields, info->field));
    GYO_ASSERT(document.has_value()); // FieldText writes JSON
    std::vector<std::string> elements;
    const auto array = document->Root().AsArray();
    if (!array) return elements; // null: no container yet
    for (const Json::Value element : *array) elements.push_back(Compact(element));
    return elements;
}

Result<bool> ItemDatabase::SetList(const std::string_view id, const std::string_view field,
                                   const std::vector<std::string>& elements) {
    std::string text = "[";
    for (std::size_t index = 0; index < elements.size(); ++index) text += (index > 0 ? "," : "") + elements[index];
    text += "]";
    const auto document = Json::Parse(text);
    GYO_ASSERT(document.has_value()); // compact JSON values joined
    return Set(id, field, document->Root());
}

Result<bool> ItemDatabase::InsertElement(const std::string_view id, const std::string_view field, const std::size_t index,
                                         const Json::Value element) {
    auto elements = ListOf(id, field);
    if (!elements) return Base::Err(std::move(elements).error());
    if (index > elements->size()) return Base::Err(OutOfList(field));
    std::string compact;
    Json::Writer writer(compact);
    Json::WriteValue(writer, element);
    if (auto done = writer.Finish(); !done) {
        return Base::Err(Error::Make(ErrorCode::InvalidValue, "the element cannot be written as JSON",
                                     Base::CauseDetail(done.error(), field)));
    }
    elements->insert(elements->begin() + static_cast<std::ptrdiff_t>(index), std::move(compact));
    return SetList(id, field, *elements);
}

Result<bool> ItemDatabase::RemoveElement(const std::string_view id, const std::string_view field, const std::size_t index) {
    auto elements = ListOf(id, field);
    if (!elements) return Base::Err(std::move(elements).error());
    if (index >= elements->size()) return Base::Err(OutOfList(field));
    elements->erase(elements->begin() + static_cast<std::ptrdiff_t>(index));
    return SetList(id, field, *elements);
}

Result<bool> ItemDatabase::MoveElement(const std::string_view id, const std::string_view field, const std::size_t from,
                                       const std::size_t to) {
    auto elements = ListOf(id, field);
    if (!elements) return Base::Err(std::move(elements).error());
    if (from >= elements->size() || to >= elements->size()) return Base::Err(OutOfList(field));
    std::string moved = std::move((*elements)[from]);
    elements->erase(elements->begin() + static_cast<std::ptrdiff_t>(from));
    elements->insert(elements->begin() + static_cast<std::ptrdiff_t>(to), std::move(moved));
    return SetList(id, field, *elements);
}

Result<void> ItemDatabase::AddItem(const std::string_view id, const std::optional<std::string_view> from) {
    const auto refuse = [&](std::string why) {
        return Base::Err(Error::Make(ErrorCode::InvalidValue, "the record cannot be added", std::string(id) + " " + std::move(why)));
    };
    if (id.empty()) return refuse("is an empty id");
    if (Find(id) != nullptr) return refuse("is another record's id");
    ItemFields fields;
    if (from) {
        const ItemFields* source = Find(*from);
        if (source == nullptr) return Base::Err(NoItem(*from));
        fields = *source;
    } else {
        fields.name = std::string(id);
        fields.groundSize = Triple{0.2, 0.2, 0.2};
    }
    fields.id = std::string(id);
    Records next = Now();
    next.push_back(std::move(fields));
    Step(std::move(next));
    return {};
}

Result<void> ItemDatabase::RemoveItem(const std::string_view id) {
    const ItemFields* fields = Find(id);
    if (fields == nullptr) return Base::Err(NoItem(id));
    Records next = Now();
    next.erase(next.begin() + (fields - Now().data()));
    Step(std::move(next));
    return {};
}

Result<bool> ItemDatabase::MoveItem(const std::string_view id, const std::size_t index) {
    const ItemFields* fields = Find(id);
    if (fields == nullptr) return Base::Err(NoItem(id));
    if (index >= Now().size()) return Base::Err(Error::Make(ErrorCode::InvalidValue, "the index is out of the records", std::string(id)));
    const auto from = static_cast<std::size_t>(fields - Now().data());
    if (from == index) return false;
    Records next = Now();
    ItemFields moved = std::move(next[from]);
    next.erase(next.begin() + static_cast<std::ptrdiff_t>(from));
    next.insert(next.begin() + static_cast<std::ptrdiff_t>(index), std::move(moved));
    Step(std::move(next));
    return true;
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
    return Now() != saved_;
}

std::vector<std::string> ItemDatabase::MissingFiles() const {
    std::vector<std::string> missing;
    for (const ItemFields& fields : Now()) {
        if (!fields.weapon) continue;
        const auto there = detail::Exists(*fields.weapon);
        if (!there || !*there) missing.push_back(fields.id + ": " + *fields.weapon);
    }
    return missing;
}

Result<void> ItemDatabase::Save() {
    if (path_.empty()) {
        return Base::Err(Error::Make(ErrorCode::InvalidDocument, "the database has no file yet", "save it to a path"));
    }
    auto now = detail::StampOf(path_);
    if (!now) return Base::Err(std::move(now).error());
    if (*now != stamp_) {
        return Base::Err(Error::Make(ErrorCode::ChangedOnDisk, "the file changed since it was opened or saved", path_));
    }
    return SaveAs(path_);
}

Result<void> ItemDatabase::SaveAs(const std::string& path) {
    auto relative = WithWeapons(Now(), [&](const std::string& file) { return ReferenceTo(path, file); });
    if (!relative) return Base::Err(std::move(relative).error());
    auto text = ItemDocumentText(*relative);
    if (!text) return Base::Err(std::move(text).error());
    if (auto written = detail::WriteTextReplacing(path, *text); !written) return Base::Err(std::move(written).error());
    auto stamp = detail::StampOf(path);
    if (!stamp) return Base::Err(std::move(stamp).error());
    path_ = path;
    stamp_ = *stamp;
    saved_ = Now();
    return {};
}

} // namespace item_editor
