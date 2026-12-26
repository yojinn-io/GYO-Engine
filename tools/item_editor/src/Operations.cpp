#include "item_editor/Operations.hpp"

#include "item_editor/ItemDocument.hpp"

#include "FileAccess.hpp"

#include "engine/base/Assert.hpp"
#include "engine/base/Error.hpp"
#include "engine/io/fs/NativeFileSystem.hpp"
#include "engine/json/Document.hpp"
#include "engine/json/Writer.hpp"
#include "engine/shell/ObjectText.hpp"

#include <array>
#include <optional>
#include <string>
#include <utility>

namespace item_editor {
namespace {

namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;
namespace Shell = GYO::Engine::Shell;
using Shell::Effect;
using Shell::Optional;
using Shell::Positional;
using Shell::Required;
using Shell::ValueShape;
using Reply = Result<Shell::Reply>;

// What a removal does not do, said wherever a record is removed.
constexpr std::string_view kRemovalNote =
    "; what else names its id is not changed: making the game's data without it is where that shows";

template <class Write>
Reply Answer(std::string text, Write&& write) {
    auto data = Shell::ObjectText(std::forward<Write>(write));
    if (!data) {
        return Base::Err(Error::Make(ErrorCode::WriteFailed, "the reply's data could not be written", Base::Describe(data.error())));
    }
    return Shell::Reply{.text = std::move(text), .data = std::move(data).value()};
}

std::string Describe(const ItemDatabase& database) {
    std::string text = std::to_string(database.Items().size()) + " records";
    if (database.Unsaved()) text += ", unsaved";
    const std::size_t missing = database.MissingFiles().size();
    if (missing > 0) text += ", " + std::to_string(missing) + " files not found";
    const std::size_t broken = database.BrokenReferences().size();
    if (broken > 0) text += ", " + std::to_string(broken) + " broken references";
    return text;
}

Reply Done(const ItemDatabase& database, std::string text) {
    return Answer(std::move(text) + " (" + Describe(database) + ")", [&](Json::Writer& writer) {
        writer.Key("unsaved");
        writer.Bool(database.Unsaved());
    });
}

// A change that answers whether it changed anything.
Reply Changed(const ItemDatabase& database, Result<bool> changed, const std::string& what) {
    if (!changed) return Base::Err(std::move(changed).error());
    return Answer((*changed ? what : "Already so: " + what) + " (" + Describe(database) + ")", [&](Json::Writer& writer) {
        writer.Key("changed");
        writer.Bool(*changed);
        writer.Key("unsaved");
        writer.Bool(database.Unsaved());
    });
}

// Undo and redo: whether there was a step to take.
Reply Stepped(const ItemDatabase& database, const bool stepped, const std::string& what) {
    return Changed(database, Result<bool>(stepped), what);
}

std::string Text(const Shell::Arguments& arguments, const std::string_view name) {
    return std::string(arguments.String(name));
}

// The JSON text of a value argument, read.
Result<Json::Document> ValueOf(const Shell::Arguments& arguments, const std::string_view name) {
    const std::string_view text = arguments.String(name);
    auto document = Json::Parse(text);
    if (!document) {
        return Base::Err(Error::Make(ErrorCode::InvalidValue, "not JSON (a string is written in quotes)",
                                     std::string(name) + ": " + std::string(text)));
    }
    return std::move(document).value();
}

// A file the author gives, as the database names it: its host path (engine/io's AbsoluteNativePath), so one file is one
// path however it was named. InvalidReference for what is not a path.
Result<std::string> HostPath(const std::string_view file) {
    auto path = GYO::Engine::IO::FS::AbsoluteNativePath(file);
    if (!path) {
        return Base::Err(Error::Make(ErrorCode::InvalidReference, "not a path", Base::CauseDetail(path.error(), file)));
    }
    return std::move(path).value();
}

std::size_t IndexOf(const Shell::Arguments& arguments, const std::string_view name) {
    return static_cast<std::size_t>(arguments.Integer(name));
}

std::optional<std::string_view> FromOf(const Shell::Arguments& arguments) {
    if (!arguments.Has(key::kFrom)) return std::nullopt;
    return arguments.String(key::kFrom);
}

std::string Where(const Shell::Arguments& arguments) {
    return Text(arguments, key::kId) + "." + Text(arguments, key::kField);
}

// The database's records (id and name each) and the files they name that are not there: what info and inspect list.
std::string Listing(const ItemDatabase& database) {
    std::string text;
    for (const ItemFields& fields : database.Items()) text += "  " + fields.id + "  " + fields.name + "\n";
    for (const MissingFile& file : database.MissingFiles()) text += "  not found: " + file.id + ": " + file.path + "\n";
    for (const BrokenReference& broken : database.BrokenReferences()) {
        text += "  broken reference: " + broken.id + ": " + broken.reference + " (" + broken.reason + ")\n";
    }
    return text;
}

void WriteListing(Json::Writer& writer, const ItemDatabase& database) {
    writer.Key("ids");
    writer.BeginArray();
    for (const ItemFields& fields : database.Items()) writer.String(fields.id);
    writer.EndArray();
    writer.Key("missing_files");
    writer.BeginArray();
    for (const MissingFile& file : database.MissingFiles()) {
        writer.BeginObject();
        writer.Key("id");
        writer.String(file.id);
        writer.Key("path");
        writer.String(file.path);
        writer.EndObject();
    }
    writer.EndArray();
    writer.Key("broken_references");
    writer.BeginArray();
    for (const BrokenReference& broken : database.BrokenReferences()) {
        writer.BeginObject();
        writer.Key("id");
        writer.String(broken.id);
        writer.Key("reference");
        writer.String(broken.reference);
        writer.Key("reason");
        writer.String(broken.reason);
        writer.EndObject();
    }
    writer.EndArray();
}

// A record as text: each field that it has, one a line.
std::string RecordText(const ItemFields& fields) {
    std::string text = fields.id + "\n";
    for (const FieldInfo& info : Fields()) {
        if (!HasField(fields, info.field)) continue;
        text += "  " + std::string(info.name) + ": " + FieldText(fields, info.field) + "\n";
    }
    if (fields.brokenWeapon) text += "  broken reference: " + *fields.brokenWeapon + "\n";
    return text;
}

// The value of a field as the database holds it: a weapon, given as a file of this machine, as its HostPath;
// anything else as given (SetField judges it).
Result<Json::Document> HeldValue(const Shell::Arguments& arguments) {
    auto value = ValueOf(arguments, key::kValue);
    if (!value) return value;
    const FieldInfo* info = FindField(arguments.String(key::kField));
    const auto file = value->Root().AsString();
    if (info == nullptr || info->field != Field::Weapon || !file) return value;
    auto path = HostPath(*file);
    if (!path) return Base::Err(std::move(path).error());
    std::string text;
    Json::Writer writer(text);
    writer.String(*path);
    auto written = writer.Finish();
    GYO_ASSERT(written.has_value());
    auto held = Json::Parse(text);
    GYO_ASSERT(held.has_value());
    return std::move(held).value();
}

// ---- on files

Result<ItemDatabase> OpenFile(const Shell::Arguments& arguments) {
    auto file = HostPath(arguments.String(key::kDocument));
    if (!file) return Base::Err(std::move(file).error());
    return ItemDatabase::Open(std::move(file).value());
}

Reply Info(ItemDatabase&, const Shell::Arguments& arguments) {
    auto database = OpenFile(arguments);
    if (!database) return Base::Err(std::move(database).error());
    std::string text = database->File() + ": " + std::to_string(database->Items().size()) + " records\n" +
                       Listing(*database);
    return Answer(std::move(text), [&](Json::Writer& writer) { WriteListing(writer, *database); });
}

Reply Roundtrip(ItemDatabase&, const Shell::Arguments& arguments) {
    auto database = OpenFile(arguments);
    if (!database) return Base::Err(std::move(database).error());
    const std::string& path = database->File();
    auto text = detail::ReadText(path);
    if (!text) return Base::Err(std::move(text).error());
    auto written = database->Text();
    if (!written) return Base::Err(std::move(written).error());
    if (*written != *text) {
        return Base::Err(Error::Make(ErrorCode::InvalidDocument, "written again, the text differs from this editor's layout",
                                     path));
    }
    return Answer(path + ": written again byte for byte the same\n", [](Json::Writer&) {});
}

// Opens the document, makes one change with change, saves it.
template <class Change>
Reply EditFile(const Shell::Arguments& arguments, Change&& change) {
    auto database = OpenFile(arguments);
    if (!database) return Base::Err(std::move(database).error());
    auto changed = change(*database);
    if (!changed) return Base::Err(std::move(changed).error());
    if (auto saved = database->Save(); !saved) return Base::Err(std::move(saved).error());
    return Answer(database->File() + ": " + *changed + "\n", [](Json::Writer&) {});
}

Reply FileSet(ItemDatabase&, const Shell::Arguments& arguments) {
    return EditFile(arguments, [&](ItemDatabase& database) -> Result<std::string> {
        auto value = HeldValue(arguments);
        if (!value) return Base::Err(std::move(value).error());
        auto set = database.Set(arguments.String(key::kId), arguments.String(key::kField), value->Root());
        if (!set) return Base::Err(std::move(set).error());
        return *set ? "set " + Where(arguments) : Where(arguments) + " was already so";
    });
}

Reply FileAdd(ItemDatabase&, const Shell::Arguments& arguments) {
    return EditFile(arguments, [&](ItemDatabase& database) -> Result<std::string> {
        if (auto added = database.AddItem(arguments.String(key::kId), FromOf(arguments)); !added) {
            return Base::Err(std::move(added).error());
        }
        return "added " + Text(arguments, key::kId);
    });
}

Reply FileRemove(ItemDatabase&, const Shell::Arguments& arguments) {
    return EditFile(arguments, [&](ItemDatabase& database) -> Result<std::string> {
        if (auto removed = database.RemoveItem(arguments.String(key::kId)); !removed) {
            return Base::Err(std::move(removed).error());
        }
        return "removed " + Text(arguments, key::kId) + std::string(kRemovalNote);
    });
}

// ---- on the database

Reply Open(ItemDatabase& database, const Shell::Arguments& arguments) {
    auto file = HostPath(arguments.String(key::kPath));
    if (!file) return Base::Err(std::move(file).error());
    auto opened = ItemDatabase::Open(std::move(file).value());
    if (!opened) return Base::Err(std::move(opened).error());
    database = std::move(opened).value();
    return Done(database, "Opened " + database.File());
}

Reply New(ItemDatabase& database, const Shell::Arguments&) {
    database = ItemDatabase();
    return Done(database, "New database");
}

Reply Save(ItemDatabase& database, const Shell::Arguments& arguments) {
    std::optional<Result<std::string>> file;
    if (arguments.Has(key::kPath)) {
        file = HostPath(arguments.String(key::kPath));
        if (!*file) return Base::Err(std::move(*file).error());
    }
    auto saved = file ? database.SaveAs(**file) : database.Save();
    if (!saved) return Base::Err(std::move(saved).error());
    return Done(database, "Saved " + database.File());
}

Reply Add(ItemDatabase& database, const Shell::Arguments& arguments) {
    if (auto added = database.AddItem(arguments.String(key::kId), FromOf(arguments)); !added) {
        return Base::Err(std::move(added).error());
    }
    return Done(database, "Added " + Text(arguments, key::kId));
}

Reply Remove(ItemDatabase& database, const Shell::Arguments& arguments) {
    if (auto removed = database.RemoveItem(arguments.String(key::kId)); !removed) {
        return Base::Err(std::move(removed).error());
    }
    return Done(database, "Removed " + Text(arguments, key::kId) + std::string(kRemovalNote));
}

Reply Move(ItemDatabase& database, const Shell::Arguments& arguments) {
    return Changed(database, database.MoveItem(arguments.String(key::kId), IndexOf(arguments, key::kIndex)),
                   "Moved " + Text(arguments, key::kId));
}

Reply Set(ItemDatabase& database, const Shell::Arguments& arguments) {
    auto value = HeldValue(arguments);
    if (!value) return Base::Err(std::move(value).error());
    return Changed(database, database.Set(arguments.String(key::kId), arguments.String(key::kField), value->Root()),
                   "Set " + Where(arguments));
}

Reply InsertInto(ItemDatabase& database, const Shell::Arguments& arguments) {
    auto element = ValueOf(arguments, key::kElement);
    if (!element) return Base::Err(std::move(element).error());
    return Changed(database,
                   database.InsertElement(arguments.String(key::kId), arguments.String(key::kField),
                                          IndexOf(arguments, key::kIndex), element->Root()),
                   "Inserted into " + Where(arguments));
}

Reply RemoveFrom(ItemDatabase& database, const Shell::Arguments& arguments) {
    return Changed(database,
                   database.RemoveElement(arguments.String(key::kId), arguments.String(key::kField),
                                          IndexOf(arguments, key::kIndex)),
                   "Removed from " + Where(arguments));
}

Reply MoveWithin(ItemDatabase& database, const Shell::Arguments& arguments) {
    return Changed(database,
                   database.MoveElement(arguments.String(key::kId), arguments.String(key::kField),
                                        IndexOf(arguments, key::kFrom), IndexOf(arguments, key::kTo)),
                   "Moved in " + Where(arguments));
}

Reply Undo(ItemDatabase& database, const Shell::Arguments&) {
    const bool undone = database.Undo();
    return Stepped(database, undone, "Undone");
}

Reply Redo(ItemDatabase& database, const Shell::Arguments&) {
    const bool redone = database.Redo();
    return Stepped(database, redone, "Redone");
}

Reply Inspect(ItemDatabase& database, const Shell::Arguments& arguments) {
    if (arguments.Has(key::kId)) {
        const ItemFields* fields = database.Find(arguments.String(key::kId));
        if (fields == nullptr) {
            return Base::Err(Error::Make(ErrorCode::UnknownItem, "no record of that id", Text(arguments, key::kId)));
        }
        return Answer(RecordText(*fields), [&](Json::Writer& writer) {
            writer.Key(key::kId);
            writer.String(fields->id);
            for (const FieldInfo& info : Fields()) {
                writer.Key(info.name);
                WriteField(writer, *fields, info.field);
            }
            // A weapon kept as the document writes it, naming no file: why (null when it names one).
            writer.Key("broken_reference");
            if (fields->brokenWeapon) {
                writer.String(*fields->brokenWeapon);
            } else {
                writer.Null();
            }
        });
    }
    std::string text = "Database " + (database.File().empty() ? std::string("(not saved)") : database.File()) + "; " +
                       Describe(database) + "\n" + Listing(database);
    return Answer(std::move(text), [&](Json::Writer& writer) {
        writer.Key(key::kPath);
        writer.String(database.File());
        WriteListing(writer, database);
        writer.Key("unsaved");
        writer.Bool(database.Unsaved());
        writer.Key("can_undo");
        writer.Bool(database.CanUndo());
        writer.Key("can_redo");
        writer.Bool(database.CanRedo());
    });
}

std::string FieldNames() {
    std::string names;
    for (const FieldInfo& info : Fields()) names += (names.empty() ? "" : ", ") + std::string(info.name);
    return names;
}

constexpr std::array<std::pair<std::string_view, std::string_view>, 5> kCommands{{
    {"info", op::kInfo},
    {"roundtrip", op::kRoundtrip},
    {"set", op::kFileSet},
    {"add", op::kFileAdd},
    {"remove", op::kFileRemove},
}};

} // namespace

void AddOperations(OperationTable& table) {
    const std::string fields = "The field: " + FieldNames();
    const std::string value = "The value as JSON: 90, \"text\" (in quotes), [0.2, 0.1, 0.1], null to remove";
    const auto document = [](const std::string_view how) {
        return Positional(std::string(key::kDocument), "The document (.item_db.json)" + std::string(how));
    };
    const auto lists = ValueShape::Choice({"slots", "container"});
    table.Add({.name = std::string(op::kInfo),
               .description = "List a document's records and the files it names that are not there.",
               .parameters = {document("; only read")},
               .effect = Effect::ReadOnly},
              &Info);
    table.Add({.name = std::string(op::kRoundtrip),
               .description = "Read a document and write it again in memory: refused when the text does not come back "
                              "byte for byte.",
               .parameters = {document("; only read")},
               .effect = Effect::ReadOnly},
              &Roundtrip);
    table.Add({.name = std::string(op::kFileSet),
               .description = "Open a document, set a field of a record, save it.",
               .parameters = {document(""), Positional(std::string(key::kId), "The record's id"), Positional(std::string(key::kField), fields),
                              Positional(std::string(key::kValue), value)},
               .effect = Effect::WritesOutside},
              &FileSet);
    table.Add({.name = std::string(op::kFileAdd),
               .description = "Open a document, add a record at the end (a copy of another, or a plain one), save it.",
               .parameters = {document(""), Positional(std::string(key::kId), "The new record's id"),
                              Optional(std::string(key::kFrom), ValueShape::String(), "The record to copy (default: a plain one)")},
               .effect = Effect::WritesOutside},
              &FileAdd);
    table.Add({.name = std::string(op::kFileRemove),
               .description = "Open a document, remove a record, save it. What else names its id is not changed.",
               .parameters = {document(""), Positional(std::string(key::kId), "The record's id")},
               .effect = Effect::WritesOutside},
              &FileRemove);
    table.Add({.name = std::string(op::kOpen),
               .description = "Open a document.",
               .parameters = {Required(std::string(key::kPath), ValueShape::String(), "The document (.item_db.json)")},
               .effect = Effect::ChangesState},
              &Open);
    table.Add({.name = std::string(op::kNew),
               .description = "An empty database, not saved anywhere.",
               .parameters = {},
               .effect = Effect::ChangesState},
              &New);
    table.Add({.name = std::string(op::kSave),
               .description = "Save the database: to its own file (refused when the file changed since it was opened or "
                              "saved), or to path, which is then its file.",
               .parameters = {Optional(std::string(key::kPath), ValueShape::String(), "Where to save (default: the database's file)")},
               .effect = Effect::WritesOutside},
              &Save);
    table.Add({.name = std::string(op::kAdd),
               .description = "Add a record at the end: a copy of another, or a plain one.",
               .parameters = {Required(std::string(key::kId), ValueShape::String(), "The new record's id"),
                              Optional(std::string(key::kFrom), ValueShape::String(), "The record to copy (default: a plain one)")},
               .effect = Effect::ChangesState},
              &Add);
    table.Add({.name = std::string(op::kRemove),
               .description = "Remove a record. What else names its id is not changed.",
               .parameters = {Required(std::string(key::kId), ValueShape::String(), "The record's id")},
               .effect = Effect::ChangesState},
              &Remove);
    table.Add({.name = std::string(op::kMove),
               .description = "Move a record to another place in the order.",
               .parameters = {Required(std::string(key::kId), ValueShape::String(), "The record's id"),
                              Required(std::string(key::kIndex), ValueShape::Integer(0), "Its new place, from 0")},
               .effect = Effect::ChangesState},
              &Move);
    table.Add({.name = std::string(op::kSet),
               .description = "Set a field of a record. A weapon is a file of this machine (absolute, or relative to the working folder).",
               .parameters = {Required(std::string(key::kId), ValueShape::String(), "The record's id"),
                              Required(std::string(key::kField), ValueShape::String(), fields),
                              Required(std::string(key::kValue), ValueShape::String(), value)},
               .effect = Effect::ChangesState},
              &Set);
    table.Add({.name = std::string(op::kInsertElement),
               .description = "Insert an element into a list field (slots, container) of a record.",
               .parameters = {Required(std::string(key::kId), ValueShape::String(), "The record's id"),
                              Required(std::string(key::kField), lists, "The list field"),
                              Required(std::string(key::kIndex), ValueShape::Integer(0), "Where, from 0 (the list's size: at the end)"),
                              Required(std::string(key::kElement), ValueShape::String(),
                                       "The element as JSON: \"a kind\", {\"name\": \"a\", \"kind\": \"b\"}")},
               .effect = Effect::ChangesState},
              &InsertInto);
    table.Add({.name = std::string(op::kRemoveElement),
               .description = "Remove an element of a list field (slots, container) of a record.",
               .parameters = {Required(std::string(key::kId), ValueShape::String(), "The record's id"),
                              Required(std::string(key::kField), lists, "The list field"),
                              Required(std::string(key::kIndex), ValueShape::Integer(0), "The element, from 0")},
               .effect = Effect::ChangesState},
              &RemoveFrom);
    table.Add({.name = std::string(op::kMoveElement),
               .description = "Move an element of a list field (slots, container) of a record.",
               .parameters = {Required(std::string(key::kId), ValueShape::String(), "The record's id"),
                              Required(std::string(key::kField), lists, "The list field"),
                              Required(std::string(key::kFrom), ValueShape::Integer(0), "The element, from 0"),
                              Required(std::string(key::kTo), ValueShape::Integer(0), "Its new place, from 0")},
               .effect = Effect::ChangesState},
              &MoveWithin);
    table.Add({.name = std::string(op::kUndo),
               .description = "Undo the last change to the database.",
               .parameters = {},
               .effect = Effect::ChangesState},
              &Undo);
    table.Add({.name = std::string(op::kRedo),
               .description = "Redo the last change undone.",
               .parameters = {},
               .effect = Effect::ChangesState},
              &Redo);
    table.Add({.name = std::string(op::kInspect),
               .description = "The database (its file, records, files not found, "
                              "whether it is unsaved), or one record's fields.",
               .parameters = {Optional(std::string(key::kId), ValueShape::String(), "A record's id (default: the whole database)")},
               .effect = Effect::ReadOnly},
              &Inspect);
}

OperationTable MakeOperationTable() {
    OperationTable table;
    AddOperations(table);
    return table;
}

std::string_view OperationForCommand(const std::string_view command) {
    for (const auto& [name, operation] : kCommands) {
        if (name == command) return operation;
    }
    return {};
}

} // namespace item_editor
