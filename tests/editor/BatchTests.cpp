// Which of the files saved together go into the game's (K-6, K-20): the game reads all of its data after every one.
#include "editor/data/Batch.hpp"

#include "RecordsExample.hpp"
#include "TestSupport.hpp"

#include <algorithm>
#include <string>
#include <utility>
#include <variant>
#include <vector>

using namespace editor;
using namespace editor::data;
using namespace editor_tests;

namespace {

namespace Asset = GYO::Engine::Asset;

using Said = std::vector<std::string>;

const std::string kCrate = "loot/crate.json";
const std::string kKit = "loot/kit.json";
const std::string kNailer = "weapons/nailer/weapon.json";
const std::string kSmith = "merchants/smith/merchant.json";
const std::string kTown = "scenes/town.json";
const std::string kLoot = "loot/loot.json";

struct Given final {
    explicit Given(const std::string& name) : example(name) {}

    [[nodiscard]] std::string Text(const std::string& path) const { return ReadFile(example.root / "content" / path); }
    // The file as it is but for one place.
    [[nodiscard]] Part But(const std::string& path, const std::string& written, const std::string& instead) const {
        std::string text = Text(path);
        const std::size_t at = text.find(written);
        REQUIRE(at != std::string::npos);
        return {path, text.replace(at, written.size(), instead)};
    }
    [[nodiscard]] IndexEdit Tables(const std::vector<std::string>& names) const {
        return {"loot_tables", Text(kLoot), names};
    }
    [[nodiscard]] Batch Of(std::vector<Part> parts, std::vector<IndexEdit> indexes = {}) const {
        return {example.Read(), Catalogs(), std::move(parts), std::move(indexes)};
    }
    [[nodiscard]] Asset::Content Catalogs() const {
        auto content = Asset::ReadContent(Utf8(example.root / "content"));
        REQUIRE(content.has_value());
        return std::move(*content);
    }
    void Register(const std::string& id, const std::string& type, const std::string& path) const {
        example.Change("asset_catalog.json", "\"assets\": [",
                       "\"assets\": [{\"id\": \"" + id + "\", \"type\": \"" + type + "\", \"path\": \"" + path + "\"}" +
                           (Text("asset_catalog.json").find("\"id\"") == std::string::npos ? "" : ", "));
    }

    Example example;
};

std::string Table(const std::string& id, const std::string& entry) {
    return R"({"version": 1, "id": ")" + id + R"(", "pools": [{"rolls": [1, 1], "entries": [{"weight": 1, )" + entry + "}]}]}";
}

Said Going(const Batch& batch) {
    Said paths;
    for (const Candidate& one : batch.Going()) paths.push_back(one.path);
    return paths;
}

Said Away(const Batch& batch) {
    Said paths;
    for (const Part& one : batch.Writes()) {
        if (!one.text) paths.push_back(one.path);
    }
    return paths;
}

std::string Item(const std::string& id) {
    return R"({"version": 1, "id": ")" + id + R"(", "name": {"line": "item.)" + id + R"(.name", "text": "a"}, "slots": ["pocket"]})";
}

// "path word value", in the order they were held.
Said Held(const Batch& batch) {
    Said said;
    for (const HeldPart& one : batch.Held()) {
        CHECK(Need(Words::Foundation().With(OwnWords())).Has(one.why.word));
        said.push_back(one.path + " " + one.why.word + (one.why.values.empty() ? "" : " " + one.why.values.front().second));
    }
    return said;
}

// "path object member"
Said Where(const Problems& problems) {
    Said said;
    for (const Problem& one : problems) said.push_back(one.path + " " + (one.object ? std::to_string(*one.object) + " " : "") + one.member);
    return said;
}

Problem ErrorIn(const std::string& path, const std::string& member, const std::optional<std::uint64_t> object = {}) {
    return {.path = path, .object = object, .member = member, .message = Phrase{"check.file", {}}, .detail = "said"};
}

// The game has read everything it was asked about.
CheckAnswer Answer(const Batch& batch, const Problems& problems = {}) { return {Going(batch), problems}; }

} // namespace

TEST_CASE("a batch with nothing wrong goes, with its new one in the index") {
    const Given given("batch-goes");
    Batch batch = given.Of({{"loot/inn.json", Table("inn", R"("item": "pack")")}, given.But(kTown, "\"crate\"", "\"inn\"")},
                           {given.Tables({"kit.json", "crate.json", "inn.json"})});
    CHECK(Held(batch).empty());
    CHECK(Going(batch) == Said{kLoot, "loot/inn.json", kTown});
    CHECK(batch.Going().front().text == "{\n  \"version\": 1,\n  \"tables\": [\"kit.json\", \"crate.json\", \"inn.json\"]\n}\n");
    CHECK_FALSE(batch.Judge({}, Answer(batch)));
    CHECK(Held(batch).empty());
}

TEST_CASE("one with an error stays, and what needs it; the others go") {
    const Given given("batch-own");
    const Batch batch = given.Of({{"loot/inn.json", Table("inn", R"("item": "gone")")},
                                  given.But(kTown, "\"crate\"", "\"inn\""),
                                  {"loot/bar.json", Table("bar", R"("table": "inn")")},
                                  {"loot/shop.json", Table("shop", R"("item": "pack")")},
                                  given.But(kNailer, "16.125", "20")},
                                 {given.Tables({"kit.json", "inn.json", "crate.json", "bar.json", "shop.json"})});
    CHECK(Held(batch) == Said{"loot/inn.json save.draft_errors", "loot/bar.json save.draft_waits loot/inn.json", kTown + " save.draft_waits loot/inn.json"});
    CHECK(Going(batch) == Said{kLoot, "loot/shop.json", kNailer});
    CHECK(batch.Going().front().text.find(R"(["kit.json", "crate.json", "shop.json"])") != std::string::npos);
    CHECK(batch.Held()[0].problems.front().member == "pools[0].entries[0].item");
}

TEST_CASE("one that waits and has an error of its own is told the error") {
    const Given given("batch-waits-and-wrong");
    Part town = given.But(kTown, "\"crate\"", "\"inn\"");
    town.text = town.text->replace(town.text->find("\"yaw\": 0"), 8, "\"yaw\": \"\"");
    const Batch batch = given.Of({{"loot/inn.json", "{"}, town}, {given.Tables({"kit.json", "crate.json", "inn.json"})});
    CHECK(Held(batch) == Said{"loot/inn.json save.draft_errors", kTown + " save.draft_errors"});
    CHECK(Going(batch).empty());
}

TEST_CASE("what makes a file outside of the batch wrong stays, by what the place in that file refers to") {
    const Given given("batch-breaks");
    const std::vector<Part> parts{given.But(kNailer, "\"capacity\": 10", "\"capacity\": 5"), given.But(kSmith, "鍛冶屋", "鍛冶"),
                                  given.But("items/nails/item.json", "\"stack\": 50", "\"stack\": 60")};
    // The kit has up to ten rounds in the nailer: by its item, the weapon.
    Batch batch = given.Of(parts);
    const Problem rounds = ErrorIn(kKit, "pools[0].entries[0].rounds");
    CHECK(batch.Judge({}, Answer(batch, {rounds})));
    CHECK(Held(batch) == Said{kNailer + " save.draft_breaks " + kKit});
    REQUIRE(batch.Held().front().problems.size() == 1);
    CHECK(batch.Held().front().problems.front().path == kKit);
    CHECK(Going(batch) == Said{kSmith, "items/nails/item.json"});
    CHECK_FALSE(batch.Judge({}, Answer(batch)));

    // A thing of a map: by its own field, and not by another thing's.
    Batch map = given.Of(parts);
    CHECK(map.Judge({}, Answer(map, {ErrorIn(kTown, "content.count", 201)})));
    CHECK(Held(map) == Said{"items/nails/item.json save.draft_breaks " + kTown});

    Batch pool = given.Of(parts);
    CHECK(pool.Judge({}, Answer(pool, {ErrorIn(kKit, "pools[1].rolls")})));
    CHECK(Held(pool) == Said{"items/nails/item.json save.draft_breaks " + kKit});

    // A row that refers to nothing: by the whole file, here by the kit too, and by everything when that says nothing either.
    Batch file = given.Of(parts);
    CHECK(file.Judge({}, Answer(file, {ErrorIn(kCrate, "pools[0].entries[3].weight")})));
    CHECK(Held(file) == Said{"items/nails/item.json save.draft_breaks " + kCrate, kNailer + " save.draft_breaks " + kCrate});
    Batch all = given.Of(parts);
    CHECK(all.Judge({}, Answer(all, {ErrorIn("characters/player/character.json", "body")})));
    CHECK(all.Held().size() == 3);
    CHECK(Going(all).empty());
    // It has the crate, and the crate has the kit: either may be why.
    Batch through = given.Of({given.But(kCrate, "\"version\": 1", "\"version\":  1"), given.But(kKit, "[5, 50]", "[5, 40]")});
    CHECK(through.Judge({}, Answer(through, {ErrorIn(kTown, "table", 801)})));
    CHECK(Held(through) == Said{kCrate + " save.draft_breaks " + kTown, kKit + " save.draft_breaks " + kTown});
}

TEST_CASE("what was wrong before holds nothing back, and neither does what is told of no file") {
    const Given given("batch-before");
    Batch batch = given.Of({given.But(kNailer, "16.125", "20")});
    const Problems wrong{ErrorIn(kKit, "pools[0].entries[0].rounds"), ErrorIn(kTown, "table", 801), ErrorIn("", "")};
    CheckAnswer disk{{}, wrong};
    CHECK_FALSE(batch.Judge(disk, Answer(batch, wrong)));
    // Another thing of the same map is another place; one not read to its end was not right either.
    disk.unread = {{kCrate, {}, kKit}};
    CHECK_FALSE(batch.Judge(disk, Answer(batch, {ErrorIn(kCrate, "pools[0]")})));
    CHECK(batch.Judge(disk, Answer(batch, {ErrorIn(kTown, "content", 202)})));
    // A warning was not wrong: the game read the file.
    Problem warning = wrong.front();
    warning.severity = Severity::Warning;
    Batch warned = given.Of({given.But(kNailer, "16.125", "20")});
    CHECK(warned.Judge({{}, {warning}}, Answer(warned, {wrong.front()})));
    CHECK(Held(warned) == Said{kNailer + " save.draft_breaks " + kKit});

    // Also what the editor finds itself.
    given.example.Change(kSmith, "\"item\": \"pack\"", "\"item\": \"gone\"");
    CHECK(Held(given.Of({given.But(kNailer, "16.125", "20")})).empty());
}

TEST_CASE("one the game says something of, or did not read, stays") {
    const Given given("batch-judged");
    const std::vector<Part> parts{given.But(kNailer, "16.125", "20"), given.But(kKit, "[5, 50]", "[5, 40]"), given.But(kSmith, "鍛冶屋", "鍛冶")};
    Batch batch = given.Of(parts);
    CheckAnswer answer{{kNailer}, {ErrorIn(kNailer, "rules.shot_damage")}};
    answer.unread = {{kKit, {}, kNailer}};
    answer.unlisted = {kSmith};
    CHECK(batch.Judge({}, answer));
    // The kit may be read without the nailer that is wrong: only the next answer tells.
    CHECK(Held(batch) == Said{kSmith + " save.draft_unlisted", kNailer + " save.draft_errors"});
    REQUIRE(Going(batch) == Said{kKit});
    Batch still = batch;
    CHECK_FALSE(batch.Judge({}, Answer(batch)));
    CHECK(Going(batch) == Said{kKit});
    CheckAnswer again;
    again.unread = {{kKit, {}, kCrate}};
    CHECK(still.Judge({}, again));
    CHECK(Held(still).back() == kKit + " save.draft_not_reached " + kCrate);
    // A game that does not say because of which file: the first that has something wrong.
    Batch unsaid = given.Of({given.But(kKit, "[5, 50]", "[5, 40]")});
    const CheckAnswer before{{}, {ErrorIn("", "member"), ErrorIn(kNailer, "rules.shot_damage")}};
    CHECK(unsaid.Judge(before, before));
    CHECK(Held(unsaid) == Said{kKit + " save.draft_not_reached " + kNailer});
    Batch unasked = given.Of(parts);
    unasked.HoldAll({"save.draft_not_built", {}});
    CHECK(unasked.Held().size() == 3);
    CHECK(Going(unasked).empty());
}

TEST_CASE("a game that stops at a new one is asked again with the index without it, and the other new one goes") {
    const Given given("batch-stopped");
    Batch batch = given.Of({{"loot/inn.json", Table("inn", R"("item": "pack")")}, {"loot/shop.json", Table("shop", R"("item": "pack")")}},
                           {given.Tables({"kit.json", "crate.json", "inn.json", "shop.json"})});
    CheckAnswer stopped{{"loot/inn.json"}, {ErrorIn("loot/inn.json", "pools")}};
    stopped.unread = {{kLoot, {}, "loot/inn.json"}, {"loot/shop.json", {}, "loot/inn.json"}};
    CHECK(batch.Judge({}, stopped));
    CHECK(Held(batch) == Said{"loot/inn.json save.draft_errors"});
    CHECK(Going(batch) == Said{kLoot, "loot/shop.json"});
    CHECK(batch.Going().front().text.find(R"(["kit.json", "crate.json", "shop.json"])") != std::string::npos);
    CHECK_FALSE(batch.Judge({}, Answer(batch)));
}

TEST_CASE("one taken out goes from the index and its file with it, but not while something refers to it") {
    const Given given("batch-away");
    given.example.Write("loot/old.json", Table("old", R"("item": "pack")"));
    given.example.Write(kLoot, R"({"version": 1, "tables": ["kit.json", "old.json", "crate.json"]})");
    const auto without = [&](const std::string& name) {
        IndexEdit edit{"loot_tables", given.Text(kLoot), {"kit.json", "old.json", "crate.json"}};
        std::erase(edit.names, name);
        return edit;
    };
    const Batch free = given.Of({{"loot/old.json", {}}}, {without("old.json")});
    CHECK(Away(free) == Said{"loot/old.json"});
    CHECK(Going(free) == Said{kLoot});
    // The crate gives the kit, and so does a thing of the map. What the kit has in it goes on.
    const Batch used = given.Of({{kKit, {}}, given.But(kNailer, "16.125", "20")}, {without("kit.json")});
    CHECK(Held(used) == Said{kKit + " save.draft_used " + kCrate});
    CHECK(Where(used.Held().front().problems) == Said{kCrate + " pools[0].entries[1].table", kTown + " 202 content.table"});
    CHECK(Away(used).empty());
    CHECK(Going(used) == Said{kNailer});
    // Whether the crate still will cannot be read, so the other one is said.
    CHECK(Held(given.Of({{kKit, {}}, {kCrate, "{"}}, {without("kit.json")})) == Said{kCrate + " save.draft_errors", kKit + " save.draft_used " + kTown + " 202"});
    // With what referred to it changed as well.
    const Batch both = given.Of({{kKit, {}}, given.But(kCrate, "\"table\": \"kit\"", "\"table\": \"old\""), given.But(kTown, "\"kit\"", "\"old\"")},
                                {without("kit.json")});
    CHECK(Held(both).empty());
    CHECK(Away(both) == Said{kKit});
}

TEST_CASE("one that is to go stays for the map that has it, whatever else is wrong there or in its list, and the map goes") {
    const Given given("batch-away-map");
    given.example.Write("loot/old.json", Table("old", R"("item": "pack")"));
    given.example.Write("loot/broken.json", "{");
    given.example.Write(kLoot, R"({"version": 1, "tables": ["kit.json", "crate.json", "old.json"]})");
    const auto away = [&](std::vector<Part> parts, std::vector<std::string> stay = {"kit.json", "crate.json"}) {
        parts.insert(parts.begin(), {"loot/old.json", {}});
        return given.Of(std::move(parts), {given.Tables(stay)});
    };
    CHECK(Away(away({})) == Said{"loot/old.json"});
    const Part names = given.But(kTown, "\"crate\"", "\"old\"");
    // It only now names it: that one is not right, and it goes.
    const Batch now = away({names});
    CHECK(Held(now) == Said{kTown + " save.draft_errors"});
    CHECK(Away(now) == Said{"loot/old.json"});

    given.example.Write(kTown, *names.text);
    const Said stays{"loot/old.json save.draft_used " + kTown + " 801"};
    CHECK(Held(away({})) == stays);
    // Changed at another place it still has it.
    const Batch moved = away({given.But(kTown, "[1, 0, 1]", "[4, 0, 1]")});
    CHECK(Held(moved) == stays);
    CHECK(Going(moved) == Said{kTown});
    // Changed to another there, but that has something else wrong.
    Part other = given.But(kTown, "\"old\"", "\"crate\"");
    CHECK(Held(away({other})).empty());
    other.text->replace(other.text->find("\"yaw\": 0"), 8, "\"yaw\": \"\"");
    CHECK(Held(away({other})) == Said{kTown + " save.draft_errors", "loot/old.json save.draft_waits " + kTown});
    given.example.Change(kTown, "\"yaw\": 0, \"table\"", "\"yaw\": \"north\", \"table\"");
    CHECK(Held(away({})) == stays);
    // Which ids there are is not known then.
    given.example.Write(kLoot, R"({"version": 1, "tables": ["kit.json", "crate.json", "old.json", "broken.json"]})");
    CHECK(Held(away({}, {"kit.json", "crate.json", "broken.json"})) == stays);
}

TEST_CASE("a new one goes into the index after the one it follows; an index that changed outside stays, with what it was to have") {
    const Given given("batch-index");
    given.example.Write(kLoot, R"({"version": 1, "tables": ["kit.json", "crate.json"], "later": 1.50})");
    const Part inn{"loot/inn.json", Table("inn", R"("item": "pack")")};
    IndexEdit tables = given.Tables({"kit.json", "inn.json", "crate.json"});
    CHECK(given.Of({inn}, {tables}).Going().front().text ==
          "{\n  \"version\": 1,\n  \"tables\": [\"kit.json\", \"inn.json\", \"crate.json\"],\n  \"later\": 1.50\n}\n");
    CHECK(Going(given.Of({given.But(kNailer, "16.125", "20")}, {given.Tables({"kit.json", "crate.json"})})) == Said{kNailer});
    tables.changedOutside = true;
    const Batch outside = given.Of({inn, given.But(kNailer, "16.125", "20")}, {tables});
    CHECK(Held(outside) == Said{kLoot + " save.open_again", "loot/inn.json save.draft_waits " + kLoot});
    CHECK(Going(outside) == Said{kNailer});
}

TEST_CASE("wherever the writing stops, everything reads, and all of the new ones are registered") {
    const Given given("batch-writes");
    given.Register("example.loot.kit", "text", kKit);
    given.Register("example.loot.crate", "text", kCrate);
    const IndexEdit items{"items", given.Text("items/items.json"), {"nailer/item.json", "nails/item.json", "pack/item.json", "tape/item.json"}};
    // Given from what refers to what is referred to: the other way round is what is written.
    const Batch batch = given.Of({given.But(kTown, "\"kit\"", "\"inn\""),
                                  given.But(kSmith, "鍛冶屋", "鍛冶"),
                                  given.But(kCrate, "\"table\": \"kit\"", "\"table\": \"inn\""),
                                  {kKit, {}},
                                  {"loot/inn.json", Table("inn", R"("item": "tape")")},
                                  {"items/tape/item.json", Item("tape")},
                                  given.But(kNailer, "16.125", "20")},
                                 {given.Tables({"inn.json", "crate.json"}), items});
    REQUIRE(Held(batch) == Said{});
    const std::vector<Part> writes = batch.Writes();
    Said paths;
    for (const Part& one : writes) paths.push_back(one.path + (one.text ? "" : " goes"));
    CHECK(paths == Said{"loot/inn.json", "items/tape/item.json", "asset_catalog.json", kNailer, "items/items.json", kLoot, kCrate, kSmith, kTown,
                        kLoot, "asset_catalog.json", kKit + " goes"});

    const std::size_t before = Unregistered(given.example.Read(), given.Catalogs()).size();
    for (const Part& one : writes) {
        CAPTURE(one.path);
        if (one.text) given.example.Write(one.path, *one.text);
        else fs::remove(given.example.root / "content" / one.path);
        const Records now = given.example.Read();
        CHECK(std::ranges::none_of(now.Wrong(), [](const Problem& wrong) { return wrong.severity == Severity::Error; }));
        CHECK(now.WrongInScene(kTown).empty());
        CHECK(Unregistered(now, given.Catalogs()).size() <= before);
    }
    CHECK(Said{given.Text(kLoot)} == Said{"{\n  \"version\": 1,\n  \"tables\": [\"inn.json\", \"crate.json\"]\n}\n"});
    const std::string catalog = given.Text("asset_catalog.json");
    CHECK(catalog.find("example.loot.kit") == std::string::npos);
    CHECK(catalog.find("example.loot.crate") != std::string::npos);
    CHECK(catalog.find("example.loot.inn") != std::string::npos);
    CHECK(catalog.find("example.item.tape") != std::string::npos);
}

TEST_CASE("one a catalog cannot take stays with what needs it; every entry of a file that goes is taken out") {
    const Given given("batch-registered");
    given.Register("example.loot.inn", "text", "loot/other.json");
    given.Register("example.loot.old", "text", "loot/elsewhere.json");
    given.Register("own.old", "text", "loot/old.json");
    given.example.Write("loot/old.json", Table("old", R"("item": "pack")"));
    given.example.Write(kLoot, R"({"version": 1, "tables": ["kit.json", "old.json", "crate.json"]})");
    const IndexEdit tables = given.Tables({"kit.json", "crate.json", "inn.json", "bar.json"});
    const Batch batch = given.Of({{"loot/inn.json", Table("inn", R"("item": "pack")")},
                                  {"loot/bar.json", Table("bar", R"("table": "inn")")},
                                  {"loot/old.json", {}}},
                                 {tables});
    CHECK(Held(batch) == Said{"loot/inn.json save.draft_not_registered", "loot/bar.json save.draft_waits loot/inn.json"});
    CHECK(batch.Held().front().problems.front().message == std::variant<Phrase, LocalText>(Phrase{"batch.cannot_register", {{"id", "example.loot.inn"}}}));
    CHECK(Away(batch) == Said{"loot/old.json"});
    const std::vector<Part> writes = batch.Writes();
    REQUIRE(writes.size() == 3); // the index, the catalog and the file
    CHECK(writes[1].text->find("own.old") == std::string::npos);
    CHECK(writes[1].text->find("example.loot.old") != std::string::npos); // of another file

    // Without a catalog only what is there already goes.
    const Batch none(given.example.Read(), {}, {{"loot/inn.json", Table("inn", R"("item": "pack")")}, given.But(kKit, "[5, 50]", "[5, 51]"), given.But(kNailer, "16.125", "20"), {"loot/old.json", {}}}, {tables});
    CHECK(Going(none) == Said{kKit, kNailer});
    CHECK(Away(none).empty());
}

TEST_CASE("the files a clip sounds by go into the game together or stay together, though the game reads none of them") {
    const Given given("batch-sounding");
    const std::string folder = "weapons/nailer/held/";
    const std::string held = folder + "nailer_held.json";
    const Part events{folder + "events.json", R"({"version": 2, "clips": []})"};
    const Part sounds{folder + "sounds.json", R"({"version": 2, "events": {}})"};
    const std::string silent = R"({"version": 1, "scale": 1.0})";
    const auto naming = [](const std::string& scale, const std::string& sound) {
        return R"({"version": 1, "scale": )" + scale + R"(, "events": "example.events.nailer", "event_sounds": ")" + sound + "\"}";
    };
    const std::string named = naming("1.0", "example.sounds.nailer");
    const auto from = [&](const std::string& text, const std::optional<std::string>& there) { return Part{held, text, false, there}; };
    given.example.Write(held, silent);
    given.Register("example.held.nailer", "text", held);

    Batch batch = given.Of({from(named, silent), events, sounds, given.But(kNailer, "16.125", "20")});
    CHECK(Held(batch).empty());
    // The game says what it does not read, also when something else stops it.
    CheckAnswer stopped{{kNailer}, {ErrorIn(kNailer, "rules")}};
    stopped.unlisted = {held, events.path, sounds.path};
    CHECK(batch.Judge({}, stopped));
    CHECK(Held(batch) == Said{kNailer + " save.draft_errors"});
    Said written;
    for (const Part& one : batch.Writes()) {
        written.push_back(one.path);
        if (one.path != "asset_catalog.json") continue;
        for (const char* const id : {"example.events.nailer", "example.sounds.nailer"}) CHECK(one.text->find(id) != std::string::npos);
    }
    CHECK(written == Said{events.path, sounds.path, "asset_catalog.json", held});

    // One of them that waits for another file keeps the others.
    Batch waits = given.Of({from(named, silent), events, sounds});
    CheckAnswer unread;
    unread.unlisted = {held, sounds.path};
    unread.unread = {{events.path, {}, kSmith}};
    CHECK(waits.Judge({}, unread));
    CHECK(Held(waits) == Said{events.path + " save.draft_not_reached " + kSmith, held + " save.draft_waits " + events.path, sounds.path + " save.draft_waits " + events.path});

    // Nobody checks the file that names them: it may say nothing else that is new, nor name what is not there.
    const std::string why = held + " save.draft_more_than_sounds";
    for (const Part& wrong : {from(naming("2.0", "example.sounds.nailer"), silent), from(naming("1.0", "example.sounds.smith"), silent), from(named, std::nullopt)}) {
        CHECK(Held(given.Of({wrong, events, sounds})) == Said{events.path + " save.draft_waits " + held, why, sounds.path + " save.draft_waits " + held});
    }
    CHECK(Held(given.Of({from(named, silent), events})) == Said{events.path + " save.draft_waits " + held, held + " save.draft_waits " + sounds.path});
    // New ones that nothing names, as when the draft that names them cannot be read.
    CHECK(Held(given.Of({events, sounds})) == Said{events.path + " save.draft_waits " + held, sounds.path + " save.draft_waits " + held});
    CHECK(Held(given.Of({from(silent, silent), events})) == Said{events.path + " save.draft_waits " + held, held + " save.draft_waits " + events.path});
    CHECK(Held(given.Of({from(silent, named)})).empty()); // silent again
}

TEST_CASE("a file of a clip's sounds that goes is not registered on its way out") {
    const Given given("batch-sounding-goes");
    const std::string sounds = "weapons/nailer/held/sounds.json";
    given.example.Write(sounds, "{}");
    Said written;
    for (const Part& one : given.Of({{sounds, std::nullopt}}).Writes()) written.push_back(one.path);
    CHECK(written == Said{sounds});
}

TEST_CASE("one no index has does not wait for the index of others, and a draft that stays puts nothing in order") {
    const Given given("batch-stays");
    const Batch odd = given.Of({{"loot/odd.json", Table("odd", R"("item": "pack")")}}, {given.Tables({"kit.json", "crate.json"})});
    CHECK(Held(odd) == Said{"loot/odd.json save.draft_unlisted"});
    given.example.Change(kCrate, "\"table\": \"kit\"", "\"item\": \"pack\"");
    const Part wrong{kKit, R"({"version": 1, "id": "kit", "pools": [{"rolls": [9, 1], "entries": [{"weight": 1, "table": "crate"}]}]})"};
    const Batch stays = given.Of({wrong}, {given.Tables({"kit.json", "crate.json"})});
    CHECK(Held(stays) == Said{kKit + " save.draft_errors"});
    CHECK(*stays.AfterOf(kLoot) == given.Text(kLoot));
    given.example.Write(kLoot, R"({"version": 1})");
    CHECK(given.Of({wrong}, {given.Tables({"kit.json", "crate.json"})}).Writes().empty());
}

TEST_CASE("what is referred to is written first, whatever the description's order of the kinds") {
    const Given given("batch-kinds");
    const fs::path file = given.example.root / "editor/description.json";
    std::string text = ReadFile(file);
    const auto begins = [&](const std::string& kind) { return text.rfind("    {\n", text.find("\"name\": \"" + kind + "\",\n")); };
    const std::size_t weapons = begins("weapons"), items = begins("items"), tables = begins("loot_tables");
    REQUIRE((weapons < items && items < tables && tables < text.size()));
    WriteFile(file, text.substr(0, weapons) + text.substr(items, tables - items) + text.substr(weapons, items - weapons) + text.substr(tables));
    const std::string item = "items/nailer/item.json";
    const Batch batch = given.Of({given.But(item, "ネイラー", "ネイル"), given.But(kNailer, "16.125", "20")});
    REQUIRE(Going(batch).size() == 2);
    const std::vector<Part> writes = batch.Writes();
    const auto weapon = std::ranges::find(writes, kNailer, &Part::path);
    CHECK(weapon < std::ranges::find(writes, item, &Part::path));
    CHECK(weapon != writes.end());
    CHECK(WithId("{id}/{id}.json", "inn") == "inn/inn.json");
}

TEST_CASE("the files no catalog has are told") {
    const Given given("batch-unregistered");
    given.Register("own.kit", "text", kKit);
    const Problems told = Unregistered(given.example.Read(), given.Catalogs());
    Said paths;
    for (const Problem& one : told) paths.push_back(one.path);
    CHECK(std::ranges::find(paths, kKit) == paths.end());
    CHECK(std::ranges::find(paths, kCrate) != paths.end());
    CHECK(paths.size() == 7);
}

TEST_CASE("an index stays when nothing can go into it: it cannot be read, a file is missing, the game does not take it") {
    const Given given("batch-index-stays");
    const Part inn{"loot/inn.json", Table("inn", R"("item": "pack")")};
    // The draft of the bar is gone. The other new one does not wait for it.
    const Batch missing = given.Of({inn, given.But(kNailer, "16.125", "20")}, {given.Tables({"kit.json", "crate.json", "bar.json", "inn.json"})});
    CHECK(Held(missing) == Said{"loot/bar.json save.draft_errors"});
    CHECK(Going(missing) == Said{kLoot, "loot/inn.json", kNailer});
    CHECK(missing.AfterOf(kLoot)->find("bar.json") == std::string::npos);
    // The game says something of the index alone, does not get to it, or does not answer.
    const auto index = [&] { return given.Of({}, {given.Tables({"kit.json"})}); };
    given.example.Change(kTown, "\"crate\"", "\"kit\"");
    for (const auto& answer : {CheckAnswer{{kLoot}, {ErrorIn(kLoot, "tables")}}, CheckAnswer{}}) {
        Batch batch = index();
        REQUIRE(Going(batch) == Said{kLoot});
        CHECK(batch.Judge({}, answer));
        CHECK(batch.Held().front().path == kLoot);
        CHECK(batch.Held().front().problems.size() == answer.problems.size());
        CHECK(batch.Writes().empty());
    }
    Batch unasked = index();
    unasked.HoldAll({"save.draft_not_built", {}});
    CHECK(unasked.Writes().empty());
    // One that cannot be read: nor does the new file go.
    given.example.Write(kLoot, "<<<<<<<");
    const Batch unread = given.Of({inn, given.But(kNailer, "16.125", "20")}, {given.Tables({"crate.json", "inn.json"})});
    CHECK(Held(unread) == Said{"loot/inn.json save.draft_waits " + kLoot, kLoot + " save.draft_not_reached " + kLoot});
    CHECK(unread.Writes().size() == 1);
    CHECK_FALSE(unread.AfterOf(kLoot).has_value());
    // The editor still finds what the rest would make wrong.
    const std::string items = given.Text("items/items.json");
    const Batch breaks = given.Of({inn, {"items/pack/item.json", {}}},
                                  {given.Tables({"crate.json", "inn.json"}),
                                   {"items", items, {"nailer/item.json", "nails/item.json"}}});
    CHECK(Away(breaks).empty());
}

TEST_CASE("a kind with an order has what is referred to first, in the index and in the writing") {
    const Given given("batch-order");
    // The crate has the kit; from now on the kit has the crate, and nothing was done to the index itself.
    const std::vector<Part> parts{given.But(kCrate, "\"table\": \"kit\"", "\"item\": \"pack\""), given.But(kKit, "\"item\": \"nails\", \"count\": [5, 50]", "\"table\": \"crate\"")};
    const Batch batch = given.Of(parts, {given.Tables({"kit.json", "crate.json"})});
    CHECK(batch.AfterOf(kLoot)->find(R"(["crate.json", "kit.json"])") != std::string::npos);
    const std::vector<Part> writes = batch.Writes();
    REQUIRE(writes.size() == 4); // the catalog, the two, and the index once: no order goes with the one and the other
    CHECK(writes[1].path == kCrate);
    // A new one that is put behind what refers to it, and two that have each other.
    const Batch before = given.Of({{"loot/inn.json", Table("inn", R"("item": "pack")")}, given.But(kCrate, "\"table\": \"kit\"", "\"table\": \"inn\"")},
                                  {given.Tables({"kit.json", "crate.json", "inn.json"})});
    CHECK(before.AfterOf(kLoot)->find(R"(["kit.json", "inn.json", "crate.json"])") != std::string::npos);
    const Batch circle = given.Of({parts[1]}, {given.Tables({"kit.json", "crate.json"})});
    CHECK(Going(circle) == Said{kKit});
}

TEST_CASE("a file that cannot be read to its end any more is as one with something wrong") {
    const Given given("batch-unread");
    Batch batch = given.Of({given.But("items/nails/item.json", "\"stack\": 50", "\"stack\": 60"), given.But(kSmith, "鍛冶屋", "鍛冶")});
    CheckAnswer answer = Answer(batch);
    answer.unread = {{kCrate, {}, "weapons/hands/weapon.json"}, {kKit, {}, "weapons/hands/weapon.json"}};
    CheckAnswer disk;
    disk.unread = {answer.unread.back()};
    CHECK(batch.Judge(disk, answer));
    CHECK(Held(batch) == Said{"items/nails/item.json save.draft_breaks " + kCrate});
}
