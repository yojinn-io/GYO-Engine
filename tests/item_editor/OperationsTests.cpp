// The item editor's operations (tools/item_editor/include/item_editor/Operations.hpp): a call through the table does
// what the database's own call does, its failures are the database's errors, the file commands are the same edits
// saved, and every operation's arguments have a JSON Schema.

#include "TestSupport.hpp"

#include "item_editor/ItemDocument.hpp"
#include "item_editor/Operations.hpp"

#include "engine/base/Error.hpp"
#include "engine/json/Writer.hpp"
#include "engine/shell/Schema.hpp"

#include <string>
#include <string_view>

namespace item_editor_tests {
namespace {

using namespace item_editor;
namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;
namespace Shell = GYO::Engine::Shell;

std::string Quoted(const std::string_view text) {
    std::string out;
    Json::Writer writer(out);
    writer.String(text);
    REQUIRE(writer.Finish().has_value());
    return out;
}

std::string DocumentOf(const std::filesystem::path& folder) {
    return Utf8(folder / "items" / "items.item_db.json");
}

// A file command's arguments: the document in folder, then the rest of the object.
std::string OnFile(const std::filesystem::path& folder, const std::string_view rest = "}") {
    return "{\"document\":" + Quoted(DocumentOf(folder)) + (rest == "}" ? std::string("}") : "," + std::string(rest));
}

Shell::Reply Called(const OperationTable& table, ItemDatabase& database, const std::string_view name,
                    const std::string_view arguments) {
    auto called = table.CallText(database, name, arguments);
    REQUIRE_MESSAGE(called.has_value(), (called ? "" : Base::Describe(called.error())));
    REQUIRE_MESSAGE(called->has_value(), (*called ? "" : Base::Describe(called->error())));
    return std::move(*called).value();
}

Error HandlerError(const OperationTable& table, ItemDatabase& database, const std::string_view name,
                   const std::string_view arguments) {
    CAPTURE(name);
    auto called = table.CallText(database, name, arguments);
    REQUIRE_MESSAGE(called.has_value(), (called ? "" : Base::Describe(called.error())));
    REQUIRE_FALSE(called->has_value());
    return called->error();
}

} // namespace

TEST_CASE("the database's operations open, edit, undo and save a document through the table") {
    const auto folder = CopyOfShipped("operations");
    const OperationTable table = MakeOperationTable();
    ItemDatabase database;
    Called(table, database, "item.open", "{\"path\":" + Quoted(DocumentOf(folder)) + "}");
    CHECK(database.Items().size() == 5);
    CHECK(database.File() == DocumentOf(folder));

    Called(table, database, "item.set", R"j({"id": "nail_ammo", "field": "stack", "value": "90"})j");
    CHECK(database.Find("nail_ammo")->stack == 90U);
    Called(table, database, "item.set", R"j({"id": "nail_ammo", "field": "name", "value": "\"釘弾\""})j");
    CHECK(database.Find("nail_ammo")->name == "釘弾");
    Called(table, database, "item.insert_element",
           R"j({"id": "pack_basic", "field": "container", "index": 18, "element": "{\"name\": \"pack_19\", \"kind\": \"pack\"}"})j");
    CHECK(database.Find("pack_basic")->container->size() == 19);
    Called(table, database, "item.move_element", R"j({"id": "nail_ammo", "field": "slots", "from": 1, "to": 0})j");
    CHECK(database.Find("nail_ammo")->slots == std::vector<std::string>{"pack", "pocket"});
    Called(table, database, "item.remove_element", R"j({"id": "nail_ammo", "field": "slots", "index": 0})j");
    Called(table, database, "item.add", R"j({"id": "bolt_ammo", "from": "nail_ammo"})j");
    Called(table, database, "item.move", R"j({"id": "bolt_ammo", "index": 0})j");
    const Shell::Reply removed = Called(table, database, "item.remove", R"j({"id": "rifle_ammo"})j");
    CHECK(removed.text.find("is not changed") != std::string::npos);
    CHECK(database.Items().front().id == "bolt_ammo");

    const Shell::Reply undone = Called(table, database, "item.undo", "{}");
    CHECK(undone.data.find("\"changed\":true") != std::string::npos);
    CHECK(database.Find("rifle_ammo") != nullptr);
    Called(table, database, "item.redo", "{}");
    CHECK(database.Find("rifle_ammo") == nullptr);

    const Shell::Reply inspected = Called(table, database, "item.inspect", "{}");
    CHECK(inspected.data.find("\"unsaved\":true") != std::string::npos);
    CHECK(inspected.data.find("\"path\":" + Quoted(DocumentOf(folder))) != std::string::npos);
    const Shell::Reply record = Called(table, database, "item.inspect", R"j({"id": "nail_ammo"})j");
    CHECK(record.text.find("stack: 90") != std::string::npos);
    CHECK(record.data.find("\"color\":[0.75,0.6,0.2]") != std::string::npos);

    Called(table, database, "item.save", "{}");
    CHECK_FALSE(database.Unsaved());
    CHECK(ParseItemDocument(ReadText(DocumentOf(folder))).value().front().id == "bolt_ammo");
}

TEST_CASE("an operation's failure is the database's error, and nothing changes") {
    const auto folder = CopyOfShipped("operations-failing");
    const OperationTable table = MakeOperationTable();
    ItemDatabase database = ItemDatabase::Open(DocumentOf(folder)).value();
    CHECK(HandlerError(table, database, "item.set", R"j({"id": "none", "field": "stack", "value": "1"})j").code == ErrorCode::UnknownItem);
    CHECK(HandlerError(table, database, "item.set", R"j({"id": "nail_ammo", "field": "weight", "value": "1"})j").code == ErrorCode::UnknownField);
    CHECK(HandlerError(table, database, "item.set", R"j({"id": "nail_ammo", "field": "color", "value": "[2, 0, 0]"})j").code == ErrorCode::InvalidValue);
    // A string not written in quotes is not JSON.
    CHECK(HandlerError(table, database, "item.set", R"j({"id": "nail_ammo", "field": "name", "value": "釘弾"})j").code == ErrorCode::InvalidValue);
    CHECK(HandlerError(table, database, "item.add", R"j({"id": "nail_ammo"})j").code == ErrorCode::InvalidValue);
    CHECK(HandlerError(table, database, "item.inspect", R"j({"id": "none"})j").code == ErrorCode::UnknownItem);
    CHECK(HandlerError(table, database, "item.open", "{\"path\":" + Quoted(Utf8(folder / "none.item_db.json")) + "}").code ==
          ErrorCode::ReadFailed);
    CHECK(HandlerError(table, database, "item.set", R"j({"id": "nail_ammo", "field": "weapon", "value": "\"\""})j").code ==
          ErrorCode::InvalidReference);
    CHECK(database.Items().size() == 5); // a failed open keeps the database
    CHECK_FALSE(database.Unsaved());
    CHECK_FALSE(database.CanUndo());
    ItemDatabase fresh;
    CHECK(HandlerError(table, fresh, "item.save", "{}").code == ErrorCode::InvalidDocument);
    // Arguments the parameters do not take are the table's refusal, before any handler.
    CHECK_FALSE(table.CallText(database, "item.insert_element",
                               R"j({"id": "nail_ammo", "field": "name", "index": 0, "element": "1"})j").has_value());
    CHECK_FALSE(table.CallText(database, "item.move", R"j({"id": "nail_ammo", "index": -1})j").has_value());
}

TEST_CASE("files of this machine are named by absolute host paths at the operations, wherever they are") {
    const auto folder = CopyOfShipped("operations-paths");
    const OperationTable table = MakeOperationTable();
    ItemDatabase database;
    // Named with '.' and '..': held without them, so one file is one path.
    Called(table, database, "item.open", "{\"path\":" + Quoted(Utf8(folder / "items" / "." / "items.item_db.json")) + "}");
    CHECK(database.File() == DocumentOf(folder));
    const std::string walked = Utf8(folder / "items" / ".." / "weapons" / "nailer_v2" / "weapon.json");
    Called(table, database, "item.set",
           "{\"id\": \"patchwood_ak\", \"field\": \"weapon\", \"value\":" + Quoted(Quoted(walked)) + "}");
    CHECK(database.Find("patchwood_ak")->weapon == Utf8(folder / "weapons/nailer_v2/weapon.json"));
    Called(table, database, "item.set", R"j({"id": "patchwood_ak", "field": "weapon", "value": "null"})j");
    CHECK_FALSE(database.Find("patchwood_ak")->weapon.has_value());

    // Saved anywhere (whether it is content is AssetBuilder's): the weapons written relative to the new file.
    const auto elsewhere = WorkFolder("operations-elsewhere");
    Called(table, database, "item.save", "{\"path\":" + Quoted(Utf8(elsewhere / "copy.item_db.json")) + "}");
    CHECK(database.File() == Utf8(elsewhere / "copy.item_db.json"));
    const std::vector<ItemFields> written = ParseItemDocument(ReadText(elsewhere / "copy.item_db.json")).value();
    CHECK(written[0].weapon == "../operations-paths/weapons/nailer_v2/weapon.json");

    // new: an empty database with no file.
    Called(table, database, "item.new", "{}");
    CHECK(database.Items().empty());
    CHECK(database.File().empty());
}

TEST_CASE("a file command is the database's edit saved: the same bytes as the operations on an open database") {
    const auto byCommand = CopyOfShipped("file-command");
    const auto byOperations = CopyOfShipped("file-operations");
    const OperationTable table = MakeOperationTable();
    ItemDatabase unused;
    Called(table, unused, "item.file_set", OnFile(byCommand, R"j("id": "nail_ammo", "field": "stack", "value": "90"})j"));
    Called(table, unused, "item.file_add", OnFile(byCommand, R"j("id": "bolt_ammo", "from": "nail_ammo"})j"));
    const Shell::Reply removed = Called(table, unused, "item.file_remove", OnFile(byCommand, R"j("id": "rifle_ammo"})j"));
    CHECK(removed.text.find("is not changed") != std::string::npos);
    CHECK(unused.Items().empty());

    ItemDatabase database;
    Called(table, database, "item.open", "{\"path\":" + Quoted(DocumentOf(byOperations)) + "}");
    Called(table, database, "item.set", R"j({"id": "nail_ammo", "field": "stack", "value": "90"})j");
    Called(table, database, "item.add", R"j({"id": "bolt_ammo", "from": "nail_ammo"})j");
    Called(table, database, "item.remove", R"j({"id": "rifle_ammo"})j");
    Called(table, database, "item.save", "{}");
    CHECK(ReadText(DocumentOf(byCommand)) == ReadText(DocumentOf(byOperations)));

    // A refused file command writes nothing.
    const std::string before = ReadText(DocumentOf(byCommand));
    CHECK(HandlerError(table, unused, "item.file_set", OnFile(byCommand, R"j("id": "nail_ammo", "field": "color", "value": "[2, 0, 0]"})j"))
              .code == ErrorCode::InvalidValue);
    CHECK(ReadText(DocumentOf(byCommand)) == before);
}

TEST_CASE("info and roundtrip only read the document") {
    const auto folder = CopyOfShipped("read-only");
    const std::string before = ReadText(DocumentOf(folder));
    const OperationTable table = MakeOperationTable();
    ItemDatabase unused;
    const Shell::Reply info = Called(table, unused, "item.info", OnFile(folder));
    CHECK(info.text.find("5 records") != std::string::npos);
    CHECK(info.text.find("not found: patchwood_ak: " + Utf8(folder / "weapons/patchwood_ak/weapon.json")) != std::string::npos);
    CHECK(info.data.find("\"broken_references\":[]") != std::string::npos);
    const Shell::Reply same = Called(table, unused, "item.roundtrip", OnFile(folder));
    CHECK(same.text.find("byte for byte the same") != std::string::npos);
    // Another layout of the same records is read, and refused: the text does not come back.
    WriteText(DocumentOf(folder), R"j({"schema": "gyo.item_db", "version": 1, "items": []})j");
    const Error differs = HandlerError(table, unused, "item.roundtrip", OnFile(folder));
    CHECK(differs.code == ErrorCode::InvalidDocument);
    CHECK(ReadText(DocumentOf(folder)) == R"j({"schema": "gyo.item_db", "version": 1, "items": []})j");
    CHECK(before != ReadText(DocumentOf(folder)));

    // A weapon reference that names no file is listed with why; the document is read all the same.
    WriteText(DocumentOf(folder), R"j({"schema": "gyo.item_db", "version": 1, "items": [{"id": "rock", "name": "Rock", "slots": [], "weapon": "/w.json", "ground_size": [1, 1, 1]}]})j");
    const Shell::Reply broken = Called(table, unused, "item.info", OnFile(folder));
    CHECK(broken.text.find("broken reference: rock: /w.json (") != std::string::npos);
    CHECK(broken.data.find("\"broken_references\":[{\"id\":\"rock\",\"reference\":\"/w.json\"") != std::string::npos);
    // In this editor's layout it comes back byte for byte: written back as it was read.
    auto layout = ItemDatabase::Open(DocumentOf(folder));
    REQUIRE(layout.has_value());
    WriteText(DocumentOf(folder), layout->Text().value());
    CHECK(Called(table, unused, "item.roundtrip", OnFile(folder)).text.find("byte for byte the same") != std::string::npos);
    // inspect tells it of the record, with why.
    ItemDatabase opened;
    Called(table, opened, "item.open", "{\"path\":" + Quoted(DocumentOf(folder)) + "}");
    const Shell::Reply record = Called(table, opened, "item.inspect", R"j({"id": "rock"})j");
    CHECK(record.text.find(R"j(  weapon: "/w.json")j") != std::string::npos);
    CHECK(record.text.find("  broken reference: ") != std::string::npos);
    CHECK(record.data.find("\"broken_reference\":\"") != std::string::npos);
    // A path given to an operation that is no path is refused.
    CHECK(HandlerError(table, opened, "item.open", R"j({"path": ""})j").code == ErrorCode::InvalidReference);
}

TEST_CASE("every operation has a JSON Schema and the command line's commands name operations of the table") {
    const OperationTable table = MakeOperationTable();
    CHECK(table.Infos().size() == 18);
    for (const Shell::OperationInfo& info : table.Infos()) {
        CAPTURE(info.name);
        CHECK(info.name.starts_with("item."));
        CHECK_FALSE(info.description.empty());
        CHECK(Shell::InputSchema(info).has_value());
    }
    for (const std::string_view command : {"info", "roundtrip", "set", "add", "remove"}) {
        CAPTURE(command);
        CHECK(table.Find(OperationForCommand(command)) != nullptr);
    }
    CHECK(OperationForCommand("open").empty());
}

} // namespace item_editor_tests
