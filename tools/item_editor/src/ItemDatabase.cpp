#include "item_editor/ItemDatabase.hpp"

#include "item_editor/ItemDocument.hpp"

#include "FileAccess.hpp"

#include "engine/asset/ContentPath.hpp"
#include "engine/base/Assert.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>

namespace item_editor {
namespace {

namespace Asset = GYO::Engine::Asset;
namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;

Error NoItem(const std::string_view id) {
    return Error::Make(ErrorCode::UnknownItem, "no record of that id", std::string(id));
}

Error NoField(const std::string_view field) {
    return Error::Make(ErrorCode::UnknownField, "no field of that name", std::string(field));
}

Error NoFile() {
    return Error::Make(ErrorCode::InvalidDocument, "the database has no file yet", "save it to a path");
}

// The records with each weapon (the one field that names a file) read from the references a document at documentPath
// holds. InvalidReference for the first that names no file under the content root, named by its record.
Result<std::vector<ItemFields>> ResolvedWeapons(std::vector<ItemFields> items, const std::string_view documentPath) {
    for (ItemFields& fields : items) {
        if (!fields.weapon) continue;
        std::optional<std::string> held = Asset::ResolveReferencePath(documentPath, *fields.weapon);
        if (!held) {
            return Base::Err(Error::Make(ErrorCode::InvalidReference, "the weapon names no file under the content root",
                                         fields.id + ".weapon: " + *fields.weapon));
        }
        fields.weapon = std::move(held).value();
    }
    return items;
}

// The reference a document at documentPath writes for a file it names: both are content paths, so there is one.
std::string ReferenceFrom(const std::string_view documentPath, const std::string_view file) {
    std::optional<std::string> reference = Asset::ReferencePathTo(documentPath, file);
    GYO_ASSERT(reference.has_value());
    return std::move(reference).value();
}

} // namespace

Result<ItemDatabase> ItemDatabase::Open(std::string contentRoot, std::string path) {
    GYO_ASSERT(!contentRoot.empty());
    ItemDatabase database(std::move(contentRoot));
    database.path_ = std::move(path);
    const auto placed = [&](Error error) {
        error.detail = database.path_ + ": " + error.detail;
        return Base::Err(std::move(error));
    };
    const std::string opened = database.File();
    auto stamp = detail::StampOf(opened);
    if (!stamp) return Base::Err(std::move(stamp).error());
    auto text = detail::ReadText(opened);
    if (!text) return Base::Err(std::move(text).error());
    auto items = ParseItemDocument(*text);
    if (!items) return placed(std::move(items).error());
    auto held = ResolvedWeapons(std::move(items).value(), database.path_);
    if (!held) return placed(std::move(held).error());
    database.stamp_ = *stamp;
    database.saved_ = *held;
    database.states_ = {std::move(held).value()};
    database.Refresh();
    return database;
}

std::string ItemDatabase::File() const {
    return path_.empty() ? std::string() : Asset::JoinContentRoot(root_, path_);
}

std::string ItemDatabase::WeaponReference(const std::string_view weapon) const {
    return path_.empty() ? std::string(weapon) : ReferenceFrom(path_, weapon);
}

Result<std::string> ItemDatabase::Text() const {
    if (path_.empty()) return Base::Err(NoFile());
    return TextAt(path_);
}

Result<std::string> ItemDatabase::TextAt(const std::string_view documentPath) const {
    Records references = Now();
    for (ItemFields& fields : references) {
        if (fields.weapon) fields.weapon = ReferenceFrom(documentPath, *fields.weapon);
    }
    return ItemDocumentText(references);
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
        const auto there = detail::Exists(Asset::JoinContentRoot(root_, *fields.weapon));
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
    if (path_.empty()) return Base::Err(NoFile());
    auto now = detail::StampOf(File());
    if (!now) return Base::Err(std::move(now).error());
    if (*now != stamp_) {
        return Base::Err(Error::Make(ErrorCode::ChangedOnDisk, "the file changed since it was opened or saved", path_));
    }
    return Write(path_);
}

Result<void> ItemDatabase::SaveAs(const std::string& path) {
    // Its own file: what changed on disk is not saved over, as Save.
    if (path == path_) return Save();
    return Write(path);
}

Result<void> ItemDatabase::Write(const std::string& path) {
    GYO_ASSERT(!root_.empty());
    auto text = TextAt(path);
    if (!text) return Base::Err(std::move(text).error());
    const std::string file = Asset::JoinContentRoot(root_, path);
    if (auto written = detail::WriteTextReplacing(file, *text); !written) return Base::Err(std::move(written).error());
    // The file is written: it is the database's file from here, whether its stamp reads or not.
    path_ = path;
    saved_ = Now();
    auto stamp = detail::StampOf(file);
    if (!stamp) return Base::Err(std::move(stamp).error());
    stamp_ = *stamp;
    return {};
}

} // namespace item_editor
