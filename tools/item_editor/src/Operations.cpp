#include "item_editor/Operations.hpp"

#include "item_editor/ItemDocument.hpp"

#include "FileAccess.hpp"

#include "engine/base/Error.hpp"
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
    "; what else names its id (a scene, a merchant, a save) is not changed: making the game's data without it is "
    "where that shows";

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
    const std::vector<std::string> missing = database.MissingFiles();
    if (!missing.empty()) text += ", " + std::to_string(missing.size()) + " files not found";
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

std::size_t IndexOf(const Shell::Arguments& arguments, const std::string_view name) {
    return static_cast<std::size_t>(arguments.Integer(name));
}

std::optional<std::string_view> FromOf(const Shell::Arguments& arguments) {
    if (!arguments.Has("from")) return std::nullopt;
    return arguments.String("from");
}

// A record as text: each field that it has, one a line.
std::string RecordText(const ItemFields& fields) {
    std::string text = fields.id + "\n";
    for (const FieldInfo& info : Fields()) {
        const std::string value = FieldText(fields, info.field);
        if (value == "null") continue;
        text += "  " + std::string(info.name) + ": " + value + "\n";
    }
    return text;
}

// ---- on files

Result<ItemDatabase> OpenFile(const Shell::Arguments& arguments) {
    return ItemDatabase::Open(std::string(arguments.String("document")));
}

Reply Info(ItemDatabase&, const Shell::Arguments& arguments) {
    auto database = OpenFile(arguments);
    if (!database) return Base::Err(std::move(database).error());
    std::string text = std::string(arguments.String("document")) + ": " + std::to_string(database->Items().size()) + " records\n";
    for (const ItemFields& fields : database->Items()) text += "  " + fields.id + "  " + fields.name + "\n";
    const std::vector<std::string> missing = database->MissingFiles();
    for (const std::string& file : missing) text += "  not found: " + file + "\n";
    return Answer(std::move(text), [&](Json::Writer& writer) {
        writer.Key("ids");
        writer.BeginArray();
        for (const ItemFields& fields : database->Items()) writer.String(fields.id);
        writer.EndArray();
        writer.Key("missing_files");
        writer.BeginArray();
        for (const std::string& file : missing) writer.String(file);
        writer.EndArray();
    });
}

Reply Roundtrip(ItemDatabase&, const Shell::Arguments& arguments) {
    const std::string path(arguments.String("document"));
    auto text = detail::ReadText(path);
    if (!text) return Base::Err(std::move(text).error());
    auto items = ParseItemDocument(*text);
    if (!items) {
        Error error = std::move(items).error();
        error.detail = path + ": " + error.detail;
        return Base::Err(std::move(error));
    }
    auto written = ItemDocumentText(*items);
    if (!written) return Base::Err(std::move(written).error());
    const bool same = *written == *text;
    return Answer(path + (same ? ": written again byte for byte the same\n"
                               : ": read and written again; the text differs from this editor's layout\n"),
                  [&](Json::Writer& writer) {
                      writer.Key("same");
                      writer.Bool(same);
                  });
}

// Opens the document, makes one change with change, saves it.
template <class Change>
Reply EditFile(const Shell::Arguments& arguments, Change&& change) {
    auto database = OpenFile(arguments);
    if (!database) return Base::Err(std::move(database).error());
    auto changed = change(*database);
    if (!changed) return Base::Err(std::move(changed).error());
    if (auto saved = database->Save(); !saved) return Base::Err(std::move(saved).error());
    return Answer(std::string(arguments.String("document")) + ": " + *changed + "\n", [](Json::Writer&) {});
}

Reply FileSet(ItemDatabase&, const Shell::Arguments& arguments) {
    return EditFile(arguments, [&](ItemDatabase& database) -> Result<std::string> {
        auto value = ValueOf(arguments, "value");
        if (!value) return Base::Err(std::move(value).error());
        auto set = database.Set(arguments.String("id"), arguments.String("field"), value->Root());
        if (!set) return Base::Err(std::move(set).error());
        const std::string what = std::string(arguments.String("id")) + "." + std::string(arguments.String("field"));
        return *set ? "set " + what : what + " was already so";
    });
}

Reply FileAdd(ItemDatabase&, const Shell::Arguments& arguments) {
    return EditFile(arguments, [&](ItemDatabase& database) -> Result<std::string> {
        if (auto added = database.AddItem(arguments.String("id"), FromOf(arguments)); !added) return Base::Err(std::move(added).error());
        return "added " + std::string(arguments.String("id"));
    });
}

Reply FileRemove(ItemDatabase&, const Shell::Arguments& arguments) {
    return EditFile(arguments, [&](ItemDatabase& database) -> Result<std::string> {
        if (auto removed = database.RemoveItem(arguments.String("id")); !removed) return Base::Err(std::move(removed).error());
        return "removed " + std::string(arguments.String("id")) + std::string(kRemovalNote);
    });
}

// ---- on the database

Reply Open(ItemDatabase& database, const Shell::Arguments& arguments) {
    const std::string path(arguments.String("path"));
    auto opened = ItemDatabase::Open(path);
    if (!opened) return Base::Err(std::move(opened).error());
    database = std::move(opened).value();
    return Done(database, "Opened " + path);
}

Reply New(ItemDatabase& database, const Shell::Arguments&) {
    database = ItemDatabase();
    return Done(database, "New database");
}

Reply Save(ItemDatabase& database, const Shell::Arguments& arguments) {
    auto saved = arguments.Has("path") ? database.SaveAs(std::string(arguments.String("path"))) : database.Save();
    if (!saved) return Base::Err(std::move(saved).error());
    return Done(database, "Saved " + database.Path());
}

Reply Add(ItemDatabase& database, const Shell::Arguments& arguments) {
    if (auto added = database.AddItem(arguments.String("id"), FromOf(arguments)); !added) return Base::Err(std::move(added).error());
    return Done(database, "Added " + std::string(arguments.String("id")));
}

Reply Remove(ItemDatabase& database, const Shell::Arguments& arguments) {
    if (auto removed = database.RemoveItem(arguments.String("id")); !removed) return Base::Err(std::move(removed).error());
    return Done(database, "Removed " + std::string(arguments.String("id")) + std::string(kRemovalNote));
}

Reply Move(ItemDatabase& database, const Shell::Arguments& arguments) {
    return Changed(database, database.MoveItem(arguments.String("id"), IndexOf(arguments, "index")),
                   "Moved " + std::string(arguments.String("id")));
}

Reply Set(ItemDatabase& database, const Shell::Arguments& arguments) {
    auto value = ValueOf(arguments, "value");
    if (!value) return Base::Err(std::move(value).error());
    return Changed(database, database.Set(arguments.String("id"), arguments.String("field"), value->Root()),
                   "Set " + std::string(arguments.String("id")) + "." + std::string(arguments.String("field")));
}

Reply InsertElement(ItemDatabase& database, const Shell::Arguments& arguments) {
    auto element = ValueOf(arguments, "element");
    if (!element) return Base::Err(std::move(element).error());
    return Changed(database,
                   database.InsertElement(arguments.String("id"), arguments.String("field"), IndexOf(arguments, "index"),
                                          element->Root()),
                   "Inserted into " + std::string(arguments.String("id")) + "." + std::string(arguments.String("field")));
}

Reply RemoveElement(ItemDatabase& database, const Shell::Arguments& arguments) {
    return Changed(database, database.RemoveElement(arguments.String("id"), arguments.String("field"), IndexOf(arguments, "index")),
                   "Removed from " + std::string(arguments.String("id")) + "." + std::string(arguments.String("field")));
}

Reply MoveElement(ItemDatabase& database, const Shell::Arguments& arguments) {
    return Changed(database,
                   database.MoveElement(arguments.String("id"), arguments.String("field"), IndexOf(arguments, "from"),
                                        IndexOf(arguments, "to")),
                   "Moved in " + std::string(arguments.String("id")) + "." + std::string(arguments.String("field")));
}

Reply Undo(ItemDatabase& database, const Shell::Arguments&) {
    const bool undone = database.Undo();
    return Changed(database, Result<bool>(undone), "Undone");
}

Reply Redo(ItemDatabase& database, const Shell::Arguments&) {
    const bool redone = database.Redo();
    return Changed(database, Result<bool>(redone), "Redone");
}

Reply Inspect(ItemDatabase& database, const Shell::Arguments& arguments) {
    if (arguments.Has("id")) {
        const ItemFields* fields = database.Find(arguments.String("id"));
        if (fields == nullptr) {
            return Base::Err(Error::Make(ErrorCode::UnknownItem, "no record of that id", std::string(arguments.String("id"))));
        }
        return Answer(RecordText(*fields), [&](Json::Writer& writer) {
            writer.Key("id");
            writer.String(fields->id);
            for (const FieldInfo& info : Fields()) {
                writer.Key(info.name);
                const auto value = Json::Parse(FieldText(*fields, info.field));
                if (value) {
                    Json::WriteValue(writer, value->Root());
                } else {
                    writer.Null();
                }
            }
        });
    }
    std::string text = "Database " + (database.Path().empty() ? std::string("(not saved)") : database.Path()) + "; " +
                       Describe(database) + "\n";
    for (const ItemFields& fields : database.Items()) text += "  " + fields.id + "  " + fields.name + "\n";
    const std::vector<std::string> missing = database.MissingFiles();
    for (const std::string& file : missing) text += "  not found: " + file + "\n";
    return Answer(std::move(text), [&](Json::Writer& writer) {
        writer.Key("path");
        writer.String(database.Path());
        writer.Key("ids");
        writer.BeginArray();
        for (const ItemFields& fields : database.Items()) writer.String(fields.id);
        writer.EndArray();
        writer.Key("missing_files");
        writer.BeginArray();
        for (const std::string& file : missing) writer.String(file);
        writer.EndArray();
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
    {"info", "item.info"},
    {"roundtrip", "item.roundtrip"},
    {"set", "item.file_set"},
    {"add", "item.file_add"},
    {"remove", "item.file_remove"},
}};

} // namespace

void AddOperations(OperationTable& table) {
    const std::string fields = "The field: " + FieldNames();
    const std::string value = "The value as JSON: 90, \"text\" (in quotes), [0.2, 0.1, 0.1], null to remove";
    table.Add({.name = "item.info",
               .description = "List a document's records and the files it names that are not there.",
               .parameters = {Positional("document", "The document (.item_db.json); only read")},
               .effect = Effect::ReadOnly},
              &Info);
    table.Add({.name = "item.roundtrip",
               .description = "Read a document and write it again in memory: whether the text comes back byte for byte.",
               .parameters = {Positional("document", "The document (.item_db.json); only read")},
               .effect = Effect::ReadOnly},
              &Roundtrip);
    table.Add({.name = "item.file_set",
               .description = "Open a document, set a field of a record, save it.",
               .parameters = {Positional("document", "The document (.item_db.json)"), Positional("id", "The record's id"),
                              Positional("field", fields), Positional("value", value)},
               .effect = Effect::WritesOutside},
              &FileSet);
    table.Add({.name = "item.file_add",
               .description = "Open a document, add a record at the end (a copy of another, or a plain one), save it.",
               .parameters = {Positional("document", "The document (.item_db.json)"), Positional("id", "The new record's id"),
                              Optional("from", ValueShape::String(), "The record to copy (default: a plain one)")},
               .effect = Effect::WritesOutside},
              &FileAdd);
    table.Add({.name = "item.file_remove",
               .description = "Open a document, remove a record, save it. What else names its id is not changed.",
               .parameters = {Positional("document", "The document (.item_db.json)"), Positional("id", "The record's id")},
               .effect = Effect::WritesOutside},
              &FileRemove);
    table.Add({.name = "item.open",
               .description = "Open a document.",
               .parameters = {Required("path", ValueShape::String(), "The document (.item_db.json)")},
               .effect = Effect::ChangesState},
              &Open);
    table.Add({.name = "item.new",
               .description = "An empty database, not saved anywhere.",
               .parameters = {},
               .effect = Effect::ChangesState},
              &New);
    table.Add({.name = "item.save",
               .description = "Save the database: to its own file (refused when the file changed since it was opened or "
                              "saved), or to path, which is then its file.",
               .parameters = {Optional("path", ValueShape::String(), "Where to save (default: the database's file)")},
               .effect = Effect::WritesOutside},
              &Save);
    table.Add({.name = "item.add",
               .description = "Add a record at the end: a copy of another, or a plain one.",
               .parameters = {Required("id", ValueShape::String(), "The new record's id"),
                              Optional("from", ValueShape::String(), "The record to copy (default: a plain one)")},
               .effect = Effect::ChangesState},
              &Add);
    table.Add({.name = "item.remove",
               .description = "Remove a record. What else names its id is not changed.",
               .parameters = {Required("id", ValueShape::String(), "The record's id")},
               .effect = Effect::ChangesState},
              &Remove);
    table.Add({.name = "item.move",
               .description = "Move a record to another place in the order.",
               .parameters = {Required("id", ValueShape::String(), "The record's id"),
                              Required("index", ValueShape::Integer(0), "Its new place, from 0")},
               .effect = Effect::ChangesState},
              &Move);
    table.Add({.name = "item.set",
               .description = "Set a field of a record.",
               .parameters = {Required("id", ValueShape::String(), "The record's id"),
                              Required("field", ValueShape::String(), fields),
                              Required("value", ValueShape::String(), value)},
               .effect = Effect::ChangesState},
              &Set);
    table.Add({.name = "item.insert_element",
               .description = "Insert an element into a list field (slots, container) of a record.",
               .parameters = {Required("id", ValueShape::String(), "The record's id"),
                              Required("field", ValueShape::Choice({"slots", "container"}), "The list field"),
                              Required("index", ValueShape::Integer(0), "Where, from 0 (the list's size: at the end)"),
                              Required("element", ValueShape::String(),
                                       "The element as JSON: \"pocket\", {\"name\": \"a\", \"kind\": \"pocket\"}")},
               .effect = Effect::ChangesState},
              &InsertElement);
    table.Add({.name = "item.remove_element",
               .description = "Remove an element of a list field (slots, container) of a record.",
               .parameters = {Required("id", ValueShape::String(), "The record's id"),
                              Required("field", ValueShape::Choice({"slots", "container"}), "The list field"),
                              Required("index", ValueShape::Integer(0), "The element, from 0")},
               .effect = Effect::ChangesState},
              &RemoveElement);
    table.Add({.name = "item.move_element",
               .description = "Move an element of a list field (slots, container) of a record.",
               .parameters = {Required("id", ValueShape::String(), "The record's id"),
                              Required("field", ValueShape::Choice({"slots", "container"}), "The list field"),
                              Required("from", ValueShape::Integer(0), "The element, from 0"),
                              Required("to", ValueShape::Integer(0), "Its new place, from 0")},
               .effect = Effect::ChangesState},
              &MoveElement);
    table.Add({.name = "item.undo",
               .description = "Undo the last change to the database.",
               .parameters = {},
               .effect = Effect::ChangesState},
              &Undo);
    table.Add({.name = "item.redo",
               .description = "Redo the last change undone.",
               .parameters = {},
               .effect = Effect::ChangesState},
              &Redo);
    table.Add({.name = "item.inspect",
               .description = "The database (its file, records, files not found, whether it is unsaved), or one record's "
                              "fields.",
               .parameters = {Optional("id", ValueShape::String(), "A record's id (default: the whole database)")},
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
