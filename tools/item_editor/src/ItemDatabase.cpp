#include "item_editor/ItemDatabase.hpp"

#include "item_editor/ItemDocument.hpp"

#include "FileAccess.hpp"

#include "engine/base/Error.hpp"
#include "engine/io/fs/NativeFileSystem.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>

namespace item_editor {
namespace {

namespace IO = GYO::Engine::IO;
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

// The reference a document at documentFile writes for a weapon (NativeReferenceTo). InvalidReference, its detail
// starting with where, when there is none (another drive or share).
Result<std::string> ReferenceFrom(const std::string& documentFile, const std::string& weapon, const std::string& where) {
    auto reference = IO::FS::NativeReferenceTo(weapon, documentFile);
    if (!reference) {
        return Base::Err(Error::Make(ErrorCode::InvalidReference, "no path from the document's folder",
                                     where + Base::CauseDetail(reference.error(), weapon)));
    }
    return std::move(reference).value();
}

} // namespace

Result<ItemDatabase> ItemDatabase::Open(std::string file) {
    ItemDatabase database;
    database.file_ = std::move(file);
    auto stamp = detail::StampOf(database.file_);
    if (!stamp) return Base::Err(std::move(stamp).error());
    auto text = detail::ReadText(database.file_);
    if (!text) return Base::Err(std::move(text).error());
    auto items = ParseItemDocument(*text);
    if (!items) {
        Error error = std::move(items).error();
        error.detail = database.file_ + ": " + error.detail;
        return Base::Err(std::move(error));
    }
    // Each weapon (the one field that names a file) read from the reference the document holds. One that names no
    // file (its form, or '..' above the root) is kept as written and told: the document opens, so it can be put right.
    State opened{.records = std::move(items).value()};
    for (ItemFields& fields : opened.records) {
        if (!fields.weapon) continue;
        auto held = IO::FS::ResolveNativeReference(database.file_, *fields.weapon);
        if (!held) {
            opened.broken.emplace(fields.id, Base::Describe(held.error()));
            continue;
        }
        fields.weapon = std::move(held).value();
    }
    database.stamp_ = *stamp;
    database.saved_ = opened;
    database.states_ = {std::move(opened)};
    database.Refresh();
    return database;
}

Result<std::string> ItemDatabase::WeaponReference(const std::string_view id) const {
    const ItemFields* fields = Find(id);
    if (fields == nullptr) return Base::Err(NoItem(id));
    if (!fields->weapon) return std::string();
    if (file_.empty() || states_[done_].broken.contains(fields->id)) return *fields->weapon;
    return ReferenceFrom(file_, *fields->weapon, "");
}

Result<std::string> ItemDatabase::Text() const {
    if (file_.empty()) return Base::Err(NoFile());
    return TextAt(file_);
}

Result<std::string> ItemDatabase::TextAt(const std::string& documentFile) const {
    Records references = Now();
    for (ItemFields& fields : references) {
        // A broken reference is written back as it was read.
        if (!fields.weapon || states_[done_].broken.contains(fields.id)) continue;
        auto reference = ReferenceFrom(documentFile, *fields.weapon, fields.id + ".weapon: ");
        if (!reference) return Base::Err(std::move(reference).error());
        fields.weapon = std::move(reference).value();
    }
    return ItemDocumentText(references);
}

const ItemFields* ItemDatabase::Find(const std::string_view id) const noexcept {
    const Records& items = Now();
    const auto found = std::find_if(items.begin(), items.end(), [&](const ItemFields& fields) { return fields.id == id; });
    return found == items.end() ? nullptr : &*found;
}

void ItemDatabase::Step(State state) {
    states_.resize(done_ + 1);
    states_.push_back(std::move(state));
    ++done_;
    Refresh();
}

void ItemDatabase::Refresh() {
    missing_.clear();
    broken_.clear();
    const State& now = states_[done_];
    for (const ItemFields& fields : now.records) {
        if (!fields.weapon) continue;
        if (const auto broken = now.broken.find(fields.id); broken != now.broken.end()) {
            broken_.push_back(BrokenReference{fields.id, *fields.weapon, broken->second});
            continue;
        }
        const auto there = detail::Exists(*fields.weapon);
        if (!there || !*there) missing_.push_back(MissingFile{fields.id, *fields.weapon});
    }
}

Result<bool> ItemDatabase::SetFields(const std::size_t index, ItemFields fields, const bool weaponSet) {
    State next = states_[done_];
    // A weapon set is a file of this machine, even one whose host path is the text of the broken reference it replaces
    // ("/x/w.json" read, then that file chosen): the reference is no longer the one read.
    const bool repaired = weaponSet && next.broken.erase(fields.id) > 0;
    if (!repaired && fields == Now()[index]) return false;
    next.records[index] = std::move(fields);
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
    return SetFields(static_cast<std::size_t>(current - Now().data()), std::move(after), info->field == Field::Weapon);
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
    State next = states_[done_];
    // A copy of a record whose reference is broken holds it as written too.
    if (from) {
        if (const auto broken = next.broken.find(*from); broken != next.broken.end()) {
            next.broken.emplace(fields.id, broken->second);
        }
    }
    next.records.push_back(std::move(fields));
    Step(std::move(next));
    return {};
}

Result<void> ItemDatabase::RemoveItem(const std::string_view id) {
    const ItemFields* fields = Find(id);
    if (fields == nullptr) return Base::Err(NoItem(id));
    State next = states_[done_];
    next.broken.erase(fields->id);
    next.records.erase(next.records.begin() + (fields - Now().data()));
    Step(std::move(next));
    return {};
}

Result<bool> ItemDatabase::MoveItem(const std::string_view id, const std::size_t index) {
    const ItemFields* fields = Find(id);
    if (fields == nullptr) return Base::Err(NoItem(id));
    if (index >= Now().size()) return Base::Err(Error::Make(ErrorCode::InvalidValue, "the index is out of the records", std::string(id)));
    const auto from = static_cast<std::size_t>(fields - Now().data());
    if (from == index) return false;
    State next = states_[done_];
    ItemFields moved = std::move(next.records[from]);
    next.records.erase(next.records.begin() + static_cast<std::ptrdiff_t>(from));
    next.records.insert(next.records.begin() + static_cast<std::ptrdiff_t>(index), std::move(moved));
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
    return states_[done_] != saved_;
}

Result<void> ItemDatabase::Save() {
    if (file_.empty()) return Base::Err(NoFile());
    auto now = detail::StampOf(file_);
    if (!now) return Base::Err(std::move(now).error());
    if (*now != stamp_) {
        return Base::Err(Error::Make(ErrorCode::ChangedOnDisk, "the file changed since it was opened or saved", file_));
    }
    return Write(file_);
}

Result<void> ItemDatabase::SaveAs(const std::string& file) {
    // Its own file, however it is named (engine/io compares the names as the OS resolves them): what changed on disk is
    // not saved over, as Save.
    if (const auto own = IO::FS::IsNativePathWithin(file, file_); own && *own) return Save();
    return Write(file);
}

Result<void> ItemDatabase::Write(const std::string& file) {
    auto text = TextAt(file);
    if (!text) return Base::Err(std::move(text).error());
    if (auto written = detail::WriteTextReplacing(file, *text); !written) return Base::Err(std::move(written).error());
    // The file is written: it is the database's file from here, whether its stamp reads or not.
    file_ = file;
    saved_ = states_[done_];
    auto stamp = detail::StampOf(file);
    if (!stamp) return Base::Err(std::move(stamp).error());
    stamp_ = *stamp;
    return {};
}

} // namespace item_editor
