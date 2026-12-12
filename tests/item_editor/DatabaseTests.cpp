// The database: a document opened, its records edited a step at a time with undo, the files it names looked at, and
// saved to its file and nowhere else.

#include "TestSupport.hpp"

#include "item_editor/ItemDatabase.hpp"
#include "item_editor/ItemDocument.hpp"

#include <map>
#include <string>
#include <vector>

namespace item_editor_tests {
namespace {

using namespace item_editor;

std::string DocumentOf(const std::filesystem::path& folder) {
    return Utf8(folder / "items" / "items.item_db.json");
}

ItemDatabase Open(const std::string& path) {
    auto database = ItemDatabase::Open(path);
    REQUIRE_MESSAGE(database.has_value(), (database.has_value() ? "" : database.error().detail));
    return std::move(database).value();
}

bool Set(ItemDatabase& database, const std::string_view id, const std::string_view field, const std::string_view json) {
    const JsonValue value(json);
    const auto set = database.Set(id, field, value.Get());
    REQUIRE_MESSAGE(set.has_value(), (set.has_value() ? "" : set.error().detail));
    return set.value();
}

void Saved(ItemDatabase& database) {
    const auto saved = database.Save();
    REQUIRE_MESSAGE(saved.has_value(), (saved.has_value() ? "" : saved.error().detail));
}

// Every file under folder, by its path relative to it.
std::map<std::string, std::string> Files(const std::filesystem::path& folder) {
    std::map<std::string, std::string> texts;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(folder)) {
        if (entry.is_regular_file()) texts[Utf8(std::filesystem::relative(entry.path(), folder))] = ReadText(entry.path());
    }
    return texts;
}

std::vector<std::string> Ids(const ItemDatabase& database) {
    std::vector<std::string> ids;
    for (const ItemFields& fields : database.Items()) ids.push_back(fields.id);
    return ids;
}

} // namespace

TEST_CASE("a document opens with its records in order, its weapons as absolute paths, and nothing unsaved") {
    const auto folder = CopyOfShipped("open");
    const ItemDatabase database = Open(DocumentOf(folder));
    CHECK(database.Path() == DocumentOf(folder));
    CHECK(Ids(database) == std::vector<std::string>{"nailer_v2", "nail_ammo", "patchwood_ak", "rifle_ammo", "pack_basic"});
    REQUIRE(database.Find("nailer_v2") != nullptr);
    const std::string weapon = *database.Find("nailer_v2")->weapon;
    CHECK(std::filesystem::path(weapon).is_absolute());
    CHECK(std::filesystem::equivalent(std::filesystem::path(weapon), folder / "weapons" / "nailer_v2" / "weapon.json"));
    CHECK(database.Find("nothing") == nullptr);
    CHECK_FALSE(database.Unsaved());
    CHECK_FALSE(database.CanUndo());
}

TEST_CASE("a document that does not read is refused with its path") {
    const auto folder = WorkFolder("refused");
    const auto missing = ItemDatabase::Open(Utf8(folder / "none.item_db.json"));
    REQUIRE_FALSE(missing.has_value());
    CHECK(missing.error().code == ErrorCode::ReadFailed);
    WriteText(folder / "bad.item_db.json", R"j({"schema": "gyo.item_db", "version": 2, "items": []})j");
    const auto bad = ItemDatabase::Open(Utf8(folder / "bad.item_db.json"));
    REQUIRE_FALSE(bad.has_value());
    CHECK(bad.error().code == ErrorCode::InvalidDocument);
    CHECK(bad.error().detail.starts_with(Utf8(folder / "bad.item_db.json")));
}

TEST_CASE("saving writes the document byte for byte as it was when nothing changed, and only the document") {
    const auto folder = CopyOfShipped("save-same");
    const auto before = Files(folder);
    ItemDatabase database = Open(DocumentOf(folder));
    Saved(database);
    CHECK(Files(folder) == before);

    CHECK(Set(database, "rifle_ammo", "stack", "90"));
    CHECK(Set(database, "rifle_ammo", "name", R"j("ライフル弾 (箱)")j"));
    CHECK(database.Unsaved());
    Saved(database);
    CHECK_FALSE(database.Unsaved());
    const auto after = Files(folder);
    REQUIRE(after.size() == before.size());
    for (const auto& [path, text] : before) {
        CAPTURE(path);
        if (path == "items/items.item_db.json") {
            CHECK(after.at(path) != text);
        } else {
            CHECK(after.at(path) == text);
        }
    }
    const ItemDatabase read = Open(DocumentOf(folder));
    CHECK(read.Find("rifle_ammo")->stack == 90U);
    CHECK(read.Find("rifle_ammo")->name == "ライフル弾 (箱)");
    CHECK(read.Find("nail_ammo")->stack == 60U);
}

TEST_CASE("each change is one step: undo takes it back, redo does it again, a new change drops what was undone") {
    const auto folder = CopyOfShipped("undo");
    ItemDatabase database = Open(DocumentOf(folder));
    CHECK(Set(database, "nail_ammo", "stack", "90"));
    CHECK(Set(database, "nail_ammo", "color", "null"));
    CHECK_FALSE(Set(database, "nail_ammo", "color", "null")); // already that: no step
    CHECK(database.Undo());
    CHECK(database.Find("nail_ammo")->color == Triple{0.75, 0.6, 0.2});
    CHECK(database.Find("nail_ammo")->stack == 90U);
    CHECK(database.Undo());
    CHECK(database.Find("nail_ammo")->stack == 60U);
    CHECK_FALSE(database.Unsaved());
    CHECK_FALSE(database.Undo());
    CHECK(database.Redo());
    CHECK(database.Find("nail_ammo")->stack == 90U);
    CHECK(database.Unsaved());
    CHECK(Set(database, "nail_ammo", "caliber", R"j("rivet")j"));
    CHECK_FALSE(database.CanRedo());
    CHECK_FALSE(database.Redo());
}

TEST_CASE("a refused change changes nothing and is no step") {
    const auto folder = CopyOfShipped("refused-change");
    ItemDatabase database = Open(DocumentOf(folder));
    const auto unknownItem = database.Set("nothing", "name", JsonValue(R"j("x")j").Get());
    REQUIRE_FALSE(unknownItem.has_value());
    CHECK(unknownItem.error().code == ErrorCode::UnknownItem);
    const auto unknownField = database.Set("nail_ammo", "ammo.caliber", JsonValue(R"j("x")j").Get());
    REQUIRE_FALSE(unknownField.has_value());
    CHECK(unknownField.error().code == ErrorCode::UnknownField);
    const auto badValue = database.Set("nail_ammo", "color", JsonValue("[2, 0, 0]").Get());
    REQUIRE_FALSE(badValue.has_value());
    CHECK(badValue.error().code == ErrorCode::InvalidValue);
    CHECK_FALSE(database.CanUndo());
    CHECK_FALSE(database.Unsaved());
}

TEST_CASE("a list field changes an element at a time, each one step") {
    const auto folder = CopyOfShipped("lists");
    ItemDatabase database = Open(DocumentOf(folder));
    REQUIRE(database.InsertElement("nail_ammo", "slots", 0, JsonValue(R"j("backpack")j").Get()).value());
    CHECK(database.Find("nail_ammo")->slots == std::vector<std::string>{"backpack", "pocket", "pack"});
    REQUIRE(database.MoveElement("nail_ammo", "slots", 0, 2).value());
    CHECK(database.Find("nail_ammo")->slots == std::vector<std::string>{"pocket", "pack", "backpack"});
    REQUIRE(database.RemoveElement("nail_ammo", "slots", 1).value());
    CHECK(database.Find("nail_ammo")->slots == std::vector<std::string>{"pocket", "backpack"});
    REQUIRE(database.RemoveElement("nail_ammo", "slots", 1).value());
    REQUIRE(database.RemoveElement("nail_ammo", "slots", 0).value());
    CHECK(database.Find("nail_ammo")->slots.empty()); // the document holds an empty list

    // A container is made by its first slot.
    CHECK_FALSE(database.Find("rifle_ammo")->container.has_value());
    REQUIRE(database.InsertElement("rifle_ammo", "container", 0, JsonValue(R"j({"name": "a", "kind": "pocket"})j").Get()).value());
    REQUIRE(database.Find("rifle_ammo")->container.has_value());
    CHECK(*database.Find("rifle_ammo")->container == std::vector<ContainerSlot>{{"a", "pocket"}});

    for (int step = 0; step < 6; ++step) CHECK(database.Undo());
    CHECK_FALSE(database.Unsaved());

    const auto out = database.RemoveElement("nail_ammo", "slots", 2);
    REQUIRE_FALSE(out.has_value());
    CHECK(out.error().code == ErrorCode::InvalidValue);
    const auto notList = database.InsertElement("nail_ammo", "name", 0, JsonValue(R"j("x")j").Get());
    REQUIRE_FALSE(notList.has_value());
    CHECK(notList.error().code == ErrorCode::UnknownField);
    const auto badSlot = database.InsertElement("pack_basic", "container", 0, JsonValue(R"j({"name": "a"})j").Get());
    REQUIRE_FALSE(badSlot.has_value());
    CHECK(badSlot.error().code == ErrorCode::InvalidValue);
    CHECK_FALSE(database.CanUndo()); // nothing refused was a step
}

TEST_CASE("records are added, copied, moved and removed in the document, each one step") {
    const auto folder = CopyOfShipped("records");
    ItemDatabase database = Open(DocumentOf(folder));
    REQUIRE(database.AddItem("bolt_ammo", "nail_ammo").has_value());
    REQUIRE(database.AddItem("rock").has_value());
    const ItemFields& bolt = *database.Find("bolt_ammo");
    CHECK(bolt.name == "釘");
    CHECK(bolt.stack == 60U);
    const ItemFields& rock = *database.Find("rock");
    CHECK(rock.name == "rock");
    CHECK(rock.slots.empty());
    CHECK(rock.groundSize == Triple{0.2, 0.2, 0.2});
    CHECK_FALSE(rock.color.has_value());
    REQUIRE(database.MoveItem("rock", 0).value());
    CHECK_FALSE(database.MoveItem("rock", 0).value());
    REQUIRE(database.RemoveItem("patchwood_ak").has_value());
    CHECK(Ids(database) == std::vector<std::string>{"rock", "nailer_v2", "nail_ammo", "rifle_ammo", "pack_basic", "bolt_ammo"});

    Saved(database);
    CHECK(Ids(Open(DocumentOf(folder))) == Ids(database));
    CHECK(Files(folder).size() == Files(kShipped).size()); // no file made or removed for a record

    for (int step = 0; step < 4; ++step) CHECK(database.Undo());
    CHECK(Ids(database) == std::vector<std::string>{"nailer_v2", "nail_ammo", "patchwood_ak", "rifle_ammo", "pack_basic"});
    CHECK(database.Unsaved());

    const auto taken = database.AddItem("nail_ammo");
    REQUIRE_FALSE(taken.has_value());
    CHECK(taken.error().code == ErrorCode::InvalidValue);
    CHECK_FALSE(database.AddItem("").has_value());
    const auto noSource = database.AddItem("x", "nothing");
    REQUIRE_FALSE(noSource.has_value());
    CHECK(noSource.error().code == ErrorCode::UnknownItem);
    CHECK(database.RemoveItem("nothing").error().code == ErrorCode::UnknownItem);
    CHECK(database.MoveItem("rock", 0).error().code == ErrorCode::UnknownItem);
    CHECK(database.MoveItem("nail_ammo", 5).error().code == ErrorCode::InvalidValue);
}

TEST_CASE("a weapon file that is not there is shown, and saving goes on") {
    const auto folder = CopyOfShipped("missing");
    ItemDatabase database = Open(DocumentOf(folder));
    const std::vector<MissingFile> missing = database.MissingFiles();
    REQUIRE(missing.size() == 1);
    CHECK(missing[0].id == "patchwood_ak");
    CHECK(missing[0].path.ends_with("weapons/patchwood_ak/weapon.json"));

    // Pointed at a file that is there: nothing missing; the document holds it relative to itself.
    CHECK(Set(database, "patchwood_ak", "weapon", "\"" + Utf8(folder / "weapons" / "nailer_v2" / "weapon.json") + "\""));
    CHECK(database.MissingFiles().empty());
    Saved(database);
    const std::vector<ItemFields> written = ParseItemDocument(ReadText(DocumentOf(folder))).value();
    CHECK(written[2].weapon == "../weapons/nailer_v2/weapon.json");

    // A file not there yet is held and saved all the same.
    CHECK(Set(database, "patchwood_ak", "weapon", "\"" + Utf8(folder / "weapons" / "later" / "weapon.json") + "\""));
    CHECK(database.MissingFiles().size() == 1);
    Saved(database);
    CHECK(ParseItemDocument(ReadText(DocumentOf(folder))).value()[2].weapon == "../weapons/later/weapon.json");
}

TEST_CASE("saved to another folder, a weapon is written relative to the new file") {
    const auto folder = CopyOfShipped("save-as");
    ItemDatabase database = Open(DocumentOf(folder));
    const std::string elsewhere = Utf8(folder / "elsewhere" / "deeper" / "copy.item_db.json");
    REQUIRE(database.SaveAs(elsewhere).has_value());
    CHECK(database.Path() == elsewhere);
    CHECK_FALSE(database.Unsaved());
    const std::vector<ItemFields> written = ParseItemDocument(ReadText(elsewhere)).value();
    CHECK(written[0].weapon == "../../weapons/nailer_v2/weapon.json");
    CHECK(Open(elsewhere).Find("nailer_v2")->weapon == database.Find("nailer_v2")->weapon);
}

TEST_CASE("a file changed on disk since it was opened is not saved over") {
    const auto folder = CopyOfShipped("changed");
    ItemDatabase database = Open(DocumentOf(folder));
    CHECK(Set(database, "nail_ammo", "stack", "90"));
    const std::string theirs = R"j({"schema": "gyo.item_db", "version": 1, "items": []})j";
    WriteText(DocumentOf(folder), theirs);
    const auto saved = database.Save();
    REQUIRE_FALSE(saved.has_value());
    CHECK(saved.error().code == ErrorCode::ChangedOnDisk);
    CHECK(ReadText(DocumentOf(folder)) == theirs);
    CHECK(database.Unsaved());
}

TEST_CASE("a new database has no file until it is saved to one") {
    const auto folder = WorkFolder("new");
    ItemDatabase database;
    CHECK(database.Items().empty());
    CHECK(database.Path().empty());
    CHECK_FALSE(database.Unsaved());
    REQUIRE(database.AddItem("rock").has_value());
    CHECK(database.Unsaved());
    const auto noFile = database.Save();
    REQUIRE_FALSE(noFile.has_value());
    CHECK(noFile.error().code == ErrorCode::InvalidDocument);
    const std::string path = Utf8(folder / "items" / "new.item_db.json");
    REQUIRE(database.SaveAs(path).has_value());
    CHECK_FALSE(database.Unsaved());
    CHECK(Ids(Open(path)) == std::vector<std::string>{"rock"});
}

TEST_CASE("a weapon is one path however it is named: relative to the database's file, or absolute with . and ..") {
    const auto folder = CopyOfShipped("weapon-paths");
    ItemDatabase database = Open(DocumentOf(folder));
    const std::string held = database.Find("nailer_v2")->weapon.value();
    // The document's own way of naming it, and an absolute path that walks there: the same file, no change.
    CHECK_FALSE(Set(database, "nailer_v2", "weapon", R"j("../weapons/nailer_v2/weapon.json")j"));
    const std::string walked = Utf8(folder / "items" / "." / ".." / "weapons" / "nailer_v2" / "weapon.json");
    CHECK_FALSE(Set(database, "nailer_v2", "weapon", "\"" + walked + "\""));
    CHECK(database.Find("nailer_v2")->weapon == held);
    CHECK_FALSE(database.CanUndo());
    // A relative path is the document's: it does not depend on the working folder.
    CHECK(Set(database, "patchwood_ak", "weapon", R"j("../weapons/nailer_v2/weapon.json")j"));
    CHECK(database.Find("patchwood_ak")->weapon == held);
    CHECK(database.MissingFiles().empty());

    // A database with no file has nothing a relative path is relative to.
    ItemDatabase fresh;
    REQUIRE(fresh.AddItem("rock").has_value());
    const JsonValue path(R"j("weapons/w.json")j");
    const auto relative = fresh.Set("rock", "weapon", path.Get());
    REQUIRE_FALSE(relative.has_value());
    CHECK(relative.error().code == ErrorCode::InvalidReference);
    CHECK_FALSE(fresh.Find("rock")->weapon.has_value());
}

TEST_CASE("a document whose weapon goes above the root of its drive is refused") {
    const auto folder = WorkFolder("above-root");
    std::string up;
    for (const auto& part : folder / "items") {
        static_cast<void>(part);
        up += "../";
    }
    WriteText(folder / "items" / "high.item_db.json",
              R"j({"schema": "gyo.item_db", "version": 1, "items": [{"id": "rock", "name": "Rock", "slots": [], "weapon": ")j" +
                  up + "../w.json" + R"j(", "ground_size": [1, 1, 1]}]})j");
    const auto opened = ItemDatabase::Open(Utf8(folder / "items" / "high.item_db.json"));
    REQUIRE_FALSE(opened.has_value());
    CHECK(opened.error().code == ErrorCode::InvalidReference);
}

} // namespace item_editor_tests
