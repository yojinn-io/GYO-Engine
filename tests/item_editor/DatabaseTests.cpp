// The database: a document opened from its host path, its records edited a step at a time with undo, the files it names
// looked at, and saved to its file and nowhere else. A weapon is held by its host path and written relative to the
// document's folder.

#include "TestSupport.hpp"

#include "item_editor/ItemDatabase.hpp"
#include "item_editor/ItemDocument.hpp"

#include <map>
#include <string>
#include <vector>

namespace item_editor_tests {
namespace {

using namespace item_editor;

// The shipped document's file in a copy of the fixture: an absolute host path ('/' separated).
std::string DocumentOf(const std::filesystem::path& folder) {
    return Utf8(folder / "items" / "items.item_db.json");
}

// The host path of a file under folder, as a JSON string (the paths here need no escape).
std::string JsonPath(const std::filesystem::path& folder, const std::string_view file) {
    return "\"" + Utf8(folder / file) + "\"";
}

// The document at file (an absolute host path).
ItemDatabase Open(const std::string& file) {
    auto database = ItemDatabase::Open(file);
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

TEST_CASE("a document opens with its records in order, its weapons as host paths, and nothing unsaved") {
    const auto folder = CopyOfShipped("open");
    const ItemDatabase database = Open(DocumentOf(folder));
    CHECK(database.File() == DocumentOf(folder));
    CHECK(Ids(database) == std::vector<std::string>{"nailer_v2", "nail_ammo", "patchwood_ak", "rifle_ammo", "pack_basic"});
    REQUIRE(database.Find("nailer_v2") != nullptr);
    // "../weapons/nailer_v2/weapon.json" from items/: resolved against the document's folder.
    CHECK(database.Find("nailer_v2")->weapon == Utf8(folder / "weapons/nailer_v2/weapon.json"));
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
    CHECK(missing[0].path == Utf8(folder / "weapons/patchwood_ak/weapon.json"));

    // Pointed at a file that is there: nothing missing; the document holds it relative to itself.
    CHECK(Set(database, "patchwood_ak", "weapon", JsonPath(folder, "weapons/nailer_v2/weapon.json")));
    CHECK(database.MissingFiles().empty());
    Saved(database);
    const std::vector<ItemFields> written = ParseItemDocument(ReadText(DocumentOf(folder))).value();
    CHECK(written[2].weapon == "../weapons/nailer_v2/weapon.json");

    // A file not there yet is held and saved all the same.
    CHECK(Set(database, "patchwood_ak", "weapon", JsonPath(folder, "weapons/later/weapon.json")));
    CHECK(database.MissingFiles().size() == 1);
    Saved(database);
    CHECK(ParseItemDocument(ReadText(DocumentOf(folder))).value()[2].weapon == "../weapons/later/weapon.json");
}

TEST_CASE("saved to another folder, a weapon is written relative to the new file") {
    const auto folder = CopyOfShipped("save-as");
    ItemDatabase database = Open(DocumentOf(folder));
    const std::string elsewhere = Utf8(folder / "elsewhere/deeper/copy.item_db.json");
    REQUIRE(database.SaveAs(elsewhere).has_value());
    CHECK(database.File() == elsewhere);
    CHECK_FALSE(database.Unsaved());
    const std::vector<ItemFields> written = ParseItemDocument(ReadText(folder / "elsewhere" / "deeper" / "copy.item_db.json")).value();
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
    // Saved as its own file, the same, however the file is named.
    for (const std::string& own : {DocumentOf(folder), Utf8(folder / "items" / ".." / "items" / "items.item_db.json")}) {
        CAPTURE(own);
        const auto savedAs = database.SaveAs(own);
        REQUIRE_FALSE(savedAs.has_value());
        CHECK(savedAs.error().code == ErrorCode::ChangedOnDisk);
        CHECK(ReadText(DocumentOf(folder)) == theirs);
    }
}

TEST_CASE("a new database has no file until it is saved to one") {
    const auto folder = WorkFolder("new");
    ItemDatabase database;
    CHECK(database.Items().empty());
    CHECK(database.File().empty());
    CHECK_FALSE(database.Unsaved());
    REQUIRE(database.AddItem("rock").has_value());
    CHECK(database.Unsaved());
    const auto noFile = database.Save();
    REQUIRE_FALSE(noFile.has_value());
    CHECK(noFile.error().code == ErrorCode::InvalidDocument);
    const std::string file = Utf8(folder / "items/new.item_db.json");
    REQUIRE(database.SaveAs(file).has_value());
    CHECK_FALSE(database.Unsaved());
    CHECK(database.File() == file);
    CHECK(std::filesystem::exists(folder / "items" / "new.item_db.json"));
    CHECK(Ids(Open(file)) == std::vector<std::string>{"rock"});
}

TEST_CASE("a weapon is held as its host path, with or without a file") {
    const auto folder = CopyOfShipped("weapon-paths");
    ItemDatabase database = Open(DocumentOf(folder));
    const std::string nailer = Utf8(folder / "weapons/nailer_v2/weapon.json");
    CHECK_FALSE(Set(database, "nailer_v2", "weapon", JsonPath(folder, "weapons/nailer_v2/weapon.json")));
    CHECK_FALSE(database.CanUndo());
    CHECK(Set(database, "patchwood_ak", "weapon", JsonPath(folder, "weapons/nailer_v2/weapon.json")));
    CHECK(database.Find("patchwood_ak")->weapon == nailer);
    CHECK(database.MissingFiles().empty());
    // Written as the document names it: relative to its folder.
    CHECK(database.WeaponReference("patchwood_ak").value() == "../weapons/nailer_v2/weapon.json");

    // A database with no file yet holds a weapon all the same, and shows it as its host path.
    ItemDatabase fresh;
    REQUIRE(fresh.AddItem("rock").has_value());
    CHECK(Set(fresh, "rock", "weapon", JsonPath(folder, "weapons/w.json")));
    CHECK(fresh.Find("rock")->weapon == Utf8(folder / "weapons/w.json"));
    CHECK(fresh.WeaponReference("rock").value() == Utf8(folder / "weapons/w.json"));
    CHECK(fresh.WeaponReference("nothing").error().code == ErrorCode::UnknownItem);
}

TEST_CASE("a weapon reference is read relative to the document's folder") {
    const auto folder = WorkFolder("references");
    const auto document = [&](const std::string& weapon) {
        WriteText(folder / "items" / "a.item_db.json",
                  R"j({"schema": "gyo.item_db", "version": 1, "items": [{"id": "rock", "name": "Rock", "slots": [], "weapon": ")j" +
                      weapon + R"j(", "ground_size": [1, 1, 1]}]})j");
        return Open(Utf8(folder / "items" / "a.item_db.json"));
    };
    CHECK(document("w.json").Find("rock")->weapon == Utf8(folder / "items/w.json"));
    const ItemDatabase opened = document("./../weapons/x/../w.json");
    CHECK(opened.Find("rock")->weapon == Utf8(folder / "weapons/w.json"));
    CHECK(opened.Text().value().find(R"j("weapon": "../weapons/w.json")j") != std::string::npos);
    CHECK(opened.BrokenReferences().empty());
    // What AssetBuilder judges (a content path under its content root) the editor does not: a reference out of the
    // folder is read, its file looked for.
    CHECK(document("../../../elsewhere/w.json").MissingFiles().size() == 1);
}

TEST_CASE("a weapon reference that names no file is kept as written and told, and the document opens") {
    const auto folder = WorkFolder("broken");
    const std::string file = Utf8(folder / "items" / "a.item_db.json");
    const auto document = [&](const std::string& weapon) {
        WriteText(file, R"j({"schema": "gyo.item_db", "version": 1, "items": [{"id": "rock", "name": "Rock", "slots": [], "weapon": ")j" +
                            weapon + R"j(", "ground_size": [1, 1, 1]}, {"id": "gem", "name": "Gem", "slots": [], "ground_size": [1, 1, 1]}]})j");
        return Open(file);
    };
    // As many '..' as the document's folder has names reaches the file system's root; one more goes above it.
    const std::string items = Utf8(folder / "items");
    std::string up;
    for (const char name : items) {
        if (name == '/') up += "../";
    }
    CHECK(document(up + "w.json").BrokenReferences().empty());
    // Absolute on any platform, or above the root: no file, as the document has it.
    for (const std::string& reference : {std::string("/w.json"), std::string("C:/w.json"), up + "../w.json"}) {
        CAPTURE(reference);
        const ItemDatabase database = document(reference);
        REQUIRE(database.BrokenReferences().size() == 1);
        CHECK(database.BrokenReferences()[0].id == "rock");
        CHECK(database.BrokenReferences()[0].reference == reference);
        CHECK_FALSE(database.BrokenReferences()[0].reason.empty());
        CHECK(database.Find("rock")->weapon == reference);
        CHECK(database.MissingFiles().empty());
        CHECK(database.WeaponReference("rock").value() == reference);
        CHECK_FALSE(database.Unsaved());
        // Written back as it was read.
        CHECK(database.Text().value().find("\"weapon\": \"" + reference + "\"") != std::string::npos);
    }

    // A '\' anywhere names no file on any platform (the document writes '/'): the document gives it JSON-escaped.
    const ItemDatabase backslash = document(R"(weapons\\w.json)");
    REQUIRE(backslash.BrokenReferences().size() == 1);
    CHECK(backslash.BrokenReferences()[0].reference == "weapons\\w.json");
    CHECK(backslash.MissingFiles().empty());
    CHECK(backslash.Text().value().find(R"j("weapon": "weapons\\w.json")j") != std::string::npos);

    // Set anew, it is a file again; undone, the broken reference is back; a copy holds it as written too.
    ItemDatabase database = document("/w.json");
    CHECK(Set(database, "rock", "weapon", JsonPath(folder, "weapons/w.json")));
    CHECK(database.BrokenReferences().empty());
    CHECK(database.WeaponReference("rock").value() == "../weapons/w.json");
    CHECK(database.Undo());
    CHECK(database.BrokenReferences().size() == 1);
    CHECK_FALSE(database.Unsaved());
    REQUIRE(database.AddItem("pebble", "rock").has_value());
    CHECK(database.BrokenReferences().size() == 2);
    REQUIRE(database.RemoveItem("rock").has_value());
    REQUIRE(database.BrokenReferences().size() == 1);
    CHECK(database.BrokenReferences()[0].id == "pebble");
    Saved(database);
    CHECK(ReadText(file).find(R"j("weapon": "/w.json")j") != std::string::npos);
    CHECK(Open(file).BrokenReferences().size() == 1);

    // The file named by the broken reference's own text, chosen on this machine, repairs it: written from the folder.
    const std::string asText = Utf8(folder / "weapons/w.json");
    ItemDatabase hostText = document(asText);
    REQUIRE(hostText.BrokenReferences().size() == 1);
    CHECK(Set(hostText, "rock", "weapon", "\"" + asText + "\""));
    CHECK(hostText.BrokenReferences().empty());
    CHECK(hostText.Text().value().find(R"j("weapon": "../weapons/w.json")j") != std::string::npos);
}

TEST_CASE("a broken reference goes with its record through every step, and only setting the weapon puts it right") {
    const auto folder = WorkFolder("broken-steps");
    const std::string file = Utf8(folder / "items" / "a.item_db.json");
    const auto document = [&](const std::string& weapon) {
        WriteText(file, R"j({"schema": "gyo.item_db", "version": 1, "items": [{"id": "rock", "name": "Rock", "slots": [], "weapon": ")j" +
                            weapon + R"j(", "ground_size": [1, 1, 1]}, {"id": "gem", "name": "Gem", "slots": [], "weapon": "gem.json", "ground_size": [1, 1, 1]}]})j");
        return Open(file);
    };
    const auto broken = [](const ItemDatabase& database) {
        std::vector<std::string> ids;
        for (const BrokenReference& reference : database.BrokenReferences()) ids.push_back(reference.id);
        return ids;
    };
    using Ids = std::vector<std::string>;

    // Edits of its other fields, and moving it, keep it as it was read.
    ItemDatabase database = document("/w.json");
    CHECK(Set(database, "rock", "name", "\"Big rock\""));
    REQUIRE(database.InsertElement("rock", "slots", 0, JsonValue(R"j("hand")j").Get()).value());
    REQUIRE(database.MoveItem("rock", 1).value());
    CHECK(broken(database) == Ids{"rock"});
    CHECK(database.Text().value().find(R"j("weapon": "/w.json")j") != std::string::npos);
    // Removed, it goes; undone, it is back; a record made anew with its id is not broken.
    REQUIRE(database.RemoveItem("rock").has_value());
    CHECK(broken(database).empty());
    CHECK(database.Undo());
    CHECK(broken(database) == Ids{"rock"});
    REQUIRE(database.RemoveItem("rock").has_value());
    REQUIRE(database.AddItem("rock", "gem").has_value());
    CHECK(broken(database).empty());
    CHECK(database.Find("rock")->weapon == Utf8(folder / "items/gem.json"));
    // No weapon puts it right too.
    ItemDatabase cleared = document("/w.json");
    CHECK(Set(cleared, "rock", "weapon", "null"));
    CHECK(broken(cleared).empty());
    CHECK_FALSE(cleared.Find("rock")->weapon.has_value());

    // The file named by its own text, chosen: a change (unsaved), undone and redone as one.
    const std::string asText = Utf8(folder / "weapons/w.json");
    ItemDatabase same = document(asText);
    CHECK(Set(same, "rock", "weapon", "\"" + asText + "\""));
    CHECK(same.Unsaved());
    CHECK(same.Undo());
    CHECK_FALSE(same.Unsaved());
    CHECK(broken(same) == Ids{"rock"});
    CHECK(same.Redo());
    CHECK(broken(same).empty());
    CHECK(same.Unsaved());
}

TEST_CASE("a broken reference is saved elsewhere as it was read, unless from there it would name a file") {
    const auto folder = WorkFolder("broken-elsewhere");
    // As many '..' as the folder has names: from it, one more goes above the root.
    const auto upFrom = [](const std::filesystem::path& at) {
        std::string up;
        for (const char name : Utf8(at)) {
            if (name == '/') up += "../";
        }
        return up;
    };
    const auto from = folder / "a" / "b";
    const std::string above = upFrom(from) + "../w.json";
    WriteText(from / "x.item_db.json",
              R"j({"schema": "gyo.item_db", "version": 1, "items": [{"id": "rock", "name": "Rock", "slots": [], "weapon": ")j" +
                  above + R"j(", "ground_size": [1, 1, 1]}]})j");
    ItemDatabase database = Open(Utf8(from / "x.item_db.json"));
    REQUIRE(database.BrokenReferences().size() == 1);

    // One folder deeper, the same text reaches a file: refused, nothing written.
    const auto deeper = from / "c" / "x.item_db.json";
    const auto refused = database.SaveAs(Utf8(deeper));
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().code == ErrorCode::InvalidReference);
    CHECK(refused.error().detail.find("rock.weapon") != std::string::npos);
    CHECK_FALSE(std::filesystem::exists(deeper));
    CHECK(database.File() == Utf8(from / "x.item_db.json"));

    // Nearer the root it still names no file: written as it was read.
    const auto nearer = folder / "a" / "x.item_db.json";
    REQUIRE(database.SaveAs(Utf8(nearer)).has_value());
    CHECK(ReadText(nearer).find("\"weapon\": \"" + above + "\"") != std::string::npos);
    CHECK(database.BrokenReferences().size() == 1);
}

TEST_CASE("a weapon with no path from where the document is saved is refused, and nothing is written") {
    // Only Windows has drives (asked at run time: "C:/x" is an absolute path there alone).
    if (!std::filesystem::path("C:/x").is_absolute()) return;
    const auto folder = CopyOfShipped("other-drive");
    ItemDatabase database = Open(DocumentOf(folder));
    const std::string root = Utf8(folder);
    const std::string other = std::string(1, root.front() == 'Q' ? 'R' : 'Q') + ":/weapons/w.json";
    CHECK(Set(database, "patchwood_ak", "weapon", "\"" + other + "\""));
    CHECK(database.WeaponReference("patchwood_ak").error().code == ErrorCode::InvalidReference);
    const std::string before = ReadText(DocumentOf(folder));
    const auto saved = database.Save();
    REQUIRE_FALSE(saved.has_value());
    CHECK(saved.error().code == ErrorCode::InvalidReference);
    CHECK(saved.error().detail.find("patchwood_ak.weapon") != std::string::npos);
    CHECK(ReadText(DocumentOf(folder)) == before);
    CHECK(database.Unsaved());
}

} // namespace item_editor_tests
