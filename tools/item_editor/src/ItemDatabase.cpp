#include "item_editor/ItemDatabase.hpp"

#include "item_editor/ItemDocument.hpp"
#include "item_editor/References.hpp"

#include "FileAccess.hpp"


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

// Whether the path names a file of this machine as it stands (a root, a drive or a share), not one relative to a
// document.
bool IsAbsolute(const std::string_view path) noexcept {
    const bool drive = path.size() >= 2 && path[1] == ':';
    return drive || path.starts_with('/') || path.starts_with('\\');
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
    database.Refresh();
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
    Refresh();
}

void ItemDatabase::Refresh() {
    missing_.clear();
    for (const ItemFields& fields : Now()) {
        if (!fields.weapon) continue;
        const auto there = detail::Exists(*fields.weapon);
        if (!there || !*there) missing_.push_back(MissingFile{fields.id, *fields.weapon});
    }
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
        Result<std::string> held = Base::Err(Error::Make(ErrorCode::InvalidReference,
                                                         "a relative path names a file only once the database has a file",
                                                         *after.weapon));
        if (IsAbsolute(*after.weapon)) {
            held = NormalPath(*after.weapon);
        } else if (!path_.empty()) {
            held = ResolveReference(path_, *after.weapon);
        }
        if (!held) return Base::Err(std::move(held).error());
        after.weapon = std::move(held).value();
    }
    return SetFields(static_cast<std::size_t>(current - Now().data()), std::move(after));
}

template <class Change>
Result<bool> ItemDatabase::ChangeRecord(const std::string_view id, const std::string_view field, Change&& change) {
    const ItemFields* current = Find(id);
    if (current == nullptr) return Base::Err(NoItem(id));
    const FieldInfo* info = FindField(field);
    if (info == nullptr) return Base::Err(NoField(field));
    ItemFields after = *current;
    if (auto changed = change(after, info->field); !changed) return Base::Err(std::move(changed).error());
    return SetFields(static_cast<std::size_t>(current - Now().data()), std::move(after));
}

Result<bool> ItemDatabase::InsertElement(const std::string_view id, const std::string_view field, const std::size_t index,
                                         const Json::Value element) {
    return ChangeRecord(id, field, [&](ItemFields& fields, const Field which) {
        return item_editor::InsertElement(fields, which, index, element);
    });
}

Result<bool> ItemDatabase::RemoveElement(const std::string_view id, const std::string_view field, const std::size_t index) {
    return ChangeRecord(id, field,
                        [&](ItemFields& fields, const Field which) { return item_editor::RemoveElement(fields, which, index); });
}

Result<bool> ItemDatabase::MoveElement(const std::string_view id, const std::string_view field, const std::size_t from,
                                       const std::size_t to) {
    return ChangeRecord(id, field, [&](ItemFields& fields, const Field which) {
        return item_editor::MoveElement(fields, which, from, to);
    });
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
    Refresh();
    return true;
}

bool ItemDatabase::Redo() {
    if (!CanRedo()) return false;
    ++done_;
    Refresh();
    return true;
}

bool ItemDatabase::Unsaved() const noexcept {
    return Now() != saved_;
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
    // The file is written: it is the database's file from here, whether its stamp reads or not.
    path_ = path;
    saved_ = Now();
    auto stamp = detail::StampOf(path);
    if (!stamp) return Base::Err(std::move(stamp).error());
    stamp_ = *stamp;
    return {};
}

} // namespace item_editor
