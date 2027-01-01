// The player's save file (client/Save.hpp; save-loadout declaration 6.1, 17.3): what is written reads back, what may
// not be read, and the single player's changes to it (6.2, 6.7).
#include <doctest/doctest.h>

#include "object_fps_pvp/client/Save.hpp"
#include "object_fps_pvp/client/Screens.hpp"

#include "../world/CarriedTestSupport.hpp"
#include "../world/WorldTestSupport.hpp"
#include "ShippedLines.hpp"

#include <filesystem>
#include <fstream>
#include <limits>
#include <random>
#include <sstream>
#include <string>
#include <vector>

namespace PC = object_fps_pvp::client;
namespace PW = object_fps_pvp::world;

namespace {

// A directory of the test's own, removed after it.
struct SaveDirectory final {
    std::filesystem::path path;
    SaveDirectory() {
        std::random_device random;
        path = std::filesystem::temp_directory_path() / ("gyo_pvp_save_" + std::to_string(random()) + "_" + std::to_string(random()));
        std::filesystem::create_directories(path);
    }
    ~SaveDirectory() {
        std::error_code ignored;
        std::filesystem::remove_all(path, ignored);
    }
    SaveDirectory(const SaveDirectory&) = delete;
    SaveDirectory& operator=(const SaveDirectory&) = delete;
    [[nodiscard]] std::string Save() const { return PC::SavePath(path.string()); }
    void Write(const std::string& text) const {
        std::ofstream out(Save(), std::ios::binary);
        out << text;
    }
    [[nodiscard]] std::string Text() const {
        std::ifstream in(Save(), std::ios::binary);
        std::ostringstream text;
        text << in.rdbuf();
        return text.str();
    }
};

PC::PlayerSave Sample() {
    PC::PlayerSave save;
    save.body.items = {{"nailer_v2", "primary", 12, 0}, {"nail_ammo", "pocket_1", 0, 60}, {"no_such_item", "pocket_9", 3, 4}};
    save.stash = {{"nail_ammo", 0, 30}, {"nailer_v2", 5, 0}};
    save.record = {3, 5};
    return save;
}

// The items the tests play: nails and rifle rounds stack to 60, the Nailer holds 12.
PW::ItemTables Tables() {
    const auto& content = *object_fps_pvp::test::ShippedContent();
    return {content.weapons, content.items};
}

constexpr const char* kRecord = R"("record": {"games": 0, "deaths": 0})";

} // namespace

TEST_CASE("client: save: what is written reads back -- carried, stash, record; a 0 is not written; the stash has no slot") {
    SaveDirectory directory;
    const PC::PlayerSave save = Sample();
    REQUIRE(PC::WriteSave(directory.Save(), save).has_value());
    const auto read = PC::ReadSave(directory.Save());
    REQUIRE_MESSAGE(read.has_value(), (read ? std::string() : read.error().detail));
    CHECK_MESSAGE(*read == save, "[sv-roundtrip]");
    CHECK_MESSAGE(!read->body.match.has_value(), "[sv-roundtrip] no entry: none written");
    const std::string text = directory.Text();
    CHECK_MESSAGE(text.find("\"version\":2") != std::string::npos, "[sv-version-written] " << text);
    CHECK_MESSAGE(text.find(":0") == std::string::npos, "[sv-zero-not-written] " << text);
    // The stash's entries are the only ones without a slot: two slots, the carried list's own three.
    const auto slots = [&] {
        std::size_t n = 0;
        for (std::size_t at = text.find("\"slot\""); at != std::string::npos; at = text.find("\"slot\"", at + 1)) ++n;
        return n;
    };
    CHECK_MESSAGE(slots() == save.body.items.size(), "[sv-stash-no-slot] " << text);
    // The empty save writes its record as zeros (required), and empty lists.
    REQUIRE(PC::WriteSave(directory.Save(), PC::PlayerSave{}).has_value());
    const auto empty = PC::ReadSave(directory.Save());
    REQUIRE(empty.has_value());
    CHECK(*empty == PC::PlayerSave{});
    CHECK_MESSAGE(directory.Text().find("\"games\":0") != std::string::npos, "[sv-record-written] " << directory.Text());
}

TEST_CASE("client: save: no file is the empty save; another version, broken JSON, an entry without its item or slot do not read") {
    SaveDirectory directory;
    const auto none = PC::ReadSave(directory.Save());
    REQUIRE_MESSAGE(none.has_value(), "[sv-missing-empty]");
    CHECK(*none == PC::PlayerSave{});
    CHECK_MESSAGE(PC::ReadSave(std::string()).error().code == PC::SaveFailureCode::NoDirectory, "[sv-no-directory]");
    const object_fps_pvp::present::UiLines lines = object_fps_pvp::test::ShippedLines();
    const auto refused = [&](const std::string& text, const std::string& why) {
        CAPTURE(text);
        directory.Write(text);
        const auto read = PC::ReadSave(directory.Save());
        REQUIRE_FALSE_MESSAGE(read.has_value(), "[sv-bad-save] " << why);
        CHECK(read.error().code == PC::SaveFailureCode::BadSave);
        CHECK_MESSAGE(read.error().detail.find(why) != std::string::npos, "[sv-bad-save] " << read.error().detail);
        CHECK_MESSAGE(PC::SaveText(lines, read.error()).find(why) != std::string::npos, "[sv-bad-save-text] " << PC::SaveText(lines, read.error()));
    };
    refused(std::string(R"({"version": 6, "carried": [], "stash": [], )") + kRecord + "}", "version is 6 (save-version-too-new; taken: 1 to 5)");
    refused(std::string(R"({"version": 0, "carried": [], "stash": [], )") + kRecord + "}", "version is 0 (save-version-too-old; taken: 1 to 5)");
    refused(R"({"version": 1, "carried": [)", "not JSON");
    refused(std::string(R"({"version": 1, "carried": [{"item": "nailer_v2"}], "stash": [], )") + kRecord + "}", "slot");
    refused(std::string(R"({"version": 1, "carried": [{"slot": "primary"}], "stash": [], )") + kRecord + "}", "item");
    refused(std::string(R"({"version": 1, "carried": [{"item": "nailer_v2", "slot": "primary", "rounds": "12"}], "stash": [], )") + kRecord + "}",
            "rounds");
    refused(R"({"version": 1, "carried": [], "stash": []})", "record");
    refused(R"({"version": 1, "carried": [], "stash": [], "record": {"games": -1, "deaths": 0}})", "record.games");
    refused(std::string(R"({"version": 1, "stash": [], )") + kRecord + "}", "carried");
    refused(std::string(R"({"version": 1, "carried": [], "stash": [{"count": 3}], )") + kRecord + "}", "item");
}

TEST_CASE("client: save: an item id or a slot the game does not know is kept as it is") {
    SaveDirectory directory;
    directory.Write(std::string(R"({"version": 1, "carried": [{"item": "plasma_v9", "slot": "back", "rounds": 2}], "stash": [{"item": "relic", "count": 7}], )") +
                    kRecord + "}");
    const auto read = PC::ReadSave(directory.Save());
    REQUIRE_MESSAGE(read.has_value(), "[sv-unknown-kept] " << (read ? std::string() : read.error().detail));
    REQUIRE(read->body.items.size() == 1);
    CHECK_MESSAGE(read->body.items[0] == (PW::CarriedItem{"plasma_v9", "back", 2, 0}), "[sv-unknown-kept]");
    REQUIRE(read->stash.size() == 1);
    CHECK(read->stash[0] == (PC::StashedItem{"relic", 0, 7}));
    REQUIRE(PC::WriteSave(directory.Save(), *read).has_value());
    CHECK(PC::ReadSave(directory.Save()).value() == *read);
}

TEST_CASE("client: save: the entry reads back with either place; one without a member, or of the wrong kind, does not read") {
    SaveDirectory directory;
    PC::PlayerSave save;
    save.body.match = PC::SaveEntry{0xFEDCBA9876543210ULL, 0x1234ULL, 7, PC::EntryRoom{42, "192.168.3.20:7700"}, 3.5, false};
    REQUIRE(PC::WriteSave(directory.Save(), save).has_value());
    CHECK_MESSAGE(directory.Text().find("\"fedcba9876543210\"") != std::string::npos, "[sv-entry-hex] " << directory.Text());
    auto read = PC::ReadSave(directory.Save());
    REQUIRE_MESSAGE(read.has_value(), (read ? std::string() : read.error().detail));
    CHECK_MESSAGE(*read == save, "[sv-entry-roundtrip] a room");
    save.body.match->where = PC::EntryAddress{"10.0.0.5:7777"};
    save.body.match->received = true;
    save.body.match->holdSeconds = 0.0;
    REQUIRE(PC::WriteSave(directory.Save(), save).has_value());
    read = PC::ReadSave(directory.Save());
    REQUIRE(read.has_value());
    CHECK_MESSAGE(*read == save, "[sv-entry-roundtrip] an address");
    save.body.match->holdSeconds.reset();
    REQUIRE(PC::WriteSave(directory.Save(), save).has_value());
    CHECK_MESSAGE(directory.Text().find("hold_seconds") == std::string::npos, "[ks-entry-until-end] not written: " << directory.Text());
    read = PC::ReadSave(directory.Save());
    REQUIRE(read.has_value());
    CHECK_MESSAGE(*read == save, "[ks-entry-until-end] no hold_seconds: until the game ends");
    const std::string entry = R"({"request": "a1", "match": "b2", "user": "3", "where": {"address": "10.0.0.5:7777"}, "hold_seconds": 3, "received": false})";
    const auto with = [&](std::string text, const std::string& from, const std::string& to) {
        text.replace(text.find(from), from.size(), to);
        return std::string(R"({"version": 1, "carried": [], "stash": [], )") + kRecord + R"(, "entry": )" + text + "}";
    };
    directory.Write(with(entry, "a1", "a1"));
    read = PC::ReadSave(directory.Save());
    REQUIRE_MESSAGE(read.has_value(), (read ? std::string() : read.error().detail));
    CHECK(read->body.match->request == 0xA1);
    CHECK(read->body.match->user == 3);
    const auto refused = [&](const std::string& text, const std::string& why) {
        CAPTURE(text);
        directory.Write(text);
        const auto bad = PC::ReadSave(directory.Save());
        REQUIRE_FALSE_MESSAGE(bad.has_value(), "[sv-entry-bad] " << why);
        CHECK(bad.error().code == PC::SaveFailureCode::BadSave);
        CHECK_MESSAGE(bad.error().detail.find(why) != std::string::npos, "[sv-entry-bad] " << bad.error().detail);
    };
    refused(with(entry, R"("request": "a1", )", ""), "request");
    refused(with(entry, R"("a1")", R"("xyz")"), "entry.request");
    refused(with(entry, R"("b2")", "178"), "entry.match");
    refused(with(entry, R"("hold_seconds": 3)", R"("hold_seconds": "3")"), "entry.hold_seconds");
    refused(with(entry, R"("received": false)", R"("received": 0)"), "entry.received");
    refused(with(entry, R"({"address": "10.0.0.5:7777"})", R"({"room": 4})"), "gateway");
    refused(with(entry, R"({"address": "10.0.0.5:7777"})", R"({"address": "10.0.0.5:7777", "room": 4})"), "room");
}

TEST_CASE("client: save: a save that does not read is not written over; a change rewrites the whole save, keeping the rest") {
    SaveDirectory directory;
    const std::string broken = R"({"version": 9})";
    directory.Write(broken);
    const auto refused = PC::RewriteSave(directory.Save(), [](PC::PlayerSave& save) { ++save.record.games; });
    CHECK_FALSE_MESSAGE(refused.has_value(), "[sv-unreadable-kept]");
    CHECK_MESSAGE(directory.Text() == broken, "[sv-unreadable-kept] the file is as it was");
    REQUIRE(PC::WriteSave(directory.Save(), Sample()).has_value());
    const auto changed = PC::RewriteSave(directory.Save(), [](PC::PlayerSave& save) { save.record.deaths += 2; });
    REQUIRE(changed.has_value());
    PC::PlayerSave expected = Sample();
    expected.record.deaths += 2;
    CHECK_MESSAGE(PC::ReadSave(directory.Save()).value() == expected, "[sv-rewrite-keeps]");
    CHECK(*changed == expected);
    // Written again it would lose the spaces at its end, which reads the same.
    directory.Write(directory.Text() + "\n  \n");
    const std::string spaced = directory.Text();
    CHECK(PC::RewriteSaveIf(directory.Save(), [](PC::PlayerSave&) { return false; }).has_value());
    CHECK_MESSAGE(directory.Text() == spaced, "[st-save] what changes nothing is not written");
}

TEST_CASE("client: save: the single player's refused entries go to the stash once; the settled game writes back what the player has") {
    const std::vector<PW::CarriedItem> entered = {{"nailer_v2", "primary", 12, 0}, {"ghost", "secondary", 0, 0}, {"nail_ammo", "pocket_1", 0, 60}};
    PC::PlayerSave save;
    save.body.items = entered;
    save.stash = {{"nail_ammo", 0, 5}};
    save.record = {2, 1};
    // Nothing refused: the save is as it was.
    PC::PlayerSave same = save;
    PC::StashRefused(same, Tables(), entered, {});
    CHECK(same == save);
    const std::vector<PW::CarriedRefusal> refused = {{9, "ghost", "secondary", "no item has this id", 1}};
    PC::StashRefused(save, Tables(), entered, refused);
    CHECK_MESSAGE(save.body.items == (std::vector<PW::CarriedItem>{entered[0], entered[2]}), "[sv-refused-carried]");
    CHECK_MESSAGE(save.stash == (std::vector<PC::StashedItem>{{"nail_ammo", 0, 5}, {"ghost", 0, 0}}), "[sv-refused-stashed]");
    const std::vector<PW::CarriedItem> now = {{"nailer_v2", "primary", 3, 0}};
    // Settled: the carried list is what the player has; one more game, its deaths added; the stash stays.
    PC::PlayerSave back = save;
    PC::SettleSoloGame(back, now, {1, 2});
    CHECK_MESSAGE(back.body.items == now, "[sv-solo-write-back]");
    CHECK_MESSAGE(back.record == (PC::PlayerRecord{3, 3}), "[sv-solo-record] " << back.record.games << " " << back.record.deaths);
    CHECK(back.stash == save.stash);
}

TEST_CASE("client: save: a single player's failed round counts a game and its deaths; the rest of the save stays as it was") {
    PC::PlayerSave save;
    save.body.items = {{"nailer_v2", "primary", 12, 0}, {"nail_ammo", "pocket_1", 0, 60}};
    save.stash = {{"nail_ammo", 0, 5}};
    save.record = {2, 1};
    PC::PlayerSave failed = save;
    PC::FailSoloGame(failed, {1, 1});
    CHECK_MESSAGE(failed.record == (PC::PlayerRecord{3, 2}), "[pvp-extract-save-failed] " << failed.record.games << " " << failed.record.deaths);
    failed.record = save.record;
    CHECK_MESSAGE(failed == save, "[pvp-extract-save-failed] nothing else is written");
}

TEST_CASE("client: save: a single player's refusal outside the entered list names no entry") {
    const std::vector<PW::CarriedItem> entered = {{"nailer_v2", "primary", 12, 0}, {"nail_ammo", "pocket_1", 0, 60}};
    PC::PlayerSave save;
    save.body.items = entered;
    save.stash = {{"nail_ammo", 0, 5}};
    const PC::PlayerSave before = save;
    PC::StashRefused(save, Tables(), entered, std::vector<PW::CarriedRefusal>{{9, "ghost", "secondary", "no item has this id", 2},
                                                                    {9, "ghost", "secondary", "no item has this id", 70}});
    CHECK_MESSAGE(save == before, "[sv-refused-outside-entered] only indexes outside the list: the save is as it was");
    PC::StashRefused(save, Tables(), entered, std::vector<PW::CarriedRefusal>{{9, "ghost", "secondary", "no item has this id", 5},
                                                                    {9, "nail_ammo", "pocket_1", "count above the stack", 1}});
    CHECK_MESSAGE(save.body.items == (std::vector<PW::CarriedItem>{entered[0]}), "[sv-refused-outside-entered] the entry inside moves, alone");
    CHECK_MESSAGE(save.stash == (std::vector<PC::StashedItem>{{"nail_ammo", 0, 60}, {"nail_ammo", 0, 5}}), "[sv-refused-outside-entered] [pvp-stash-every-way]");
}

// ---- Multiplayer (save-loadout declaration 6.3 point 4, 6.5, 6.7)

namespace {

std::vector<PW::CarriedItem> Entered() {
    return {{"nailer_v2", "primary", 12, 0}, {"nail_ammo", "pocket_1", 0, 60}, {"nailer_v2", "secondary", 12, 0}};
}

PC::PlayerSave EnteredSave() {
    PC::PlayerSave save;
    save.body.items = Entered();
    save.stash = {{"nail_ammo", 0, 30}};
    save.record = {2, 1};
    save.body.match = PC::SaveEntry{7, 9, 1, PC::EntryAddress{"127.0.0.1:40000"}, 0.0, false};
    return save;
}

// The leg of the Match the entry above is received on, in the record.
constexpr PC::EntryLeg kRaid{2, true};

// What the Match says of that entry's player, settled on leg.
PW::CarriedOut Settled(std::vector<PW::RefusedEntry> refused, std::vector<PW::CarriedItem> items, const PC::EntryLeg& leg = kRaid) {
    return PW::CarriedOut{.request = 7, .refused = std::move(refused), .items = std::move(items), .world = leg.world, .counted = leg.counted};
}

} // namespace

TEST_CASE("client: save: the receipt empties the carried list, stashes the refused entries, counts a game and marks the entry") {
    PC::PlayerSave save = EnteredSave();
    PC::TakeReceipt(save, Tables(), 7, Entered(), std::vector<PW::RefusedEntry>{{2, "the item does not go in a slot of kind 'secondary'"}, {9, "none"}}, kRaid);
    CHECK_MESSAGE(save.body.items.empty(), "[sv-receipt-empties]");
    const std::vector<PC::StashedItem> stash = {{"nail_ammo", 0, 30}, {"nailer_v2", 12, 0}};
    CHECK_MESSAGE(save.stash == stash, "[sv-receipt-refused-stashed] the refused entry, once; an index outside the list is none");
    CHECK_MESSAGE(save.record == (PC::PlayerRecord{3, 1}), "[sv-receipt-game]");
    REQUIRE(save.body.match);
    CHECK_MESSAGE(save.body.match->received, "[sv-receipt-entry]");
    PC::PlayerSave other = EnteredSave();
    PC::TakeReceipt(other, Tables(), 8, Entered(), {}, kRaid);
    CHECK_MESSAGE(!other.body.match->received, "another request's receipt does not mark the entry");
}

TEST_CASE("client: save: a settled game written back: the carried list is what came out, the deaths added, the entry cleared") {
    PC::PlayerSave save = EnteredSave();
    const std::vector<PW::RefusedEntry> refused{{2, "no"}};
    PC::TakeReceipt(save, Tables(), 7, Entered(), refused, kRaid);
    const std::vector<PW::CarriedItem> out = {{"nailer_v2", "primary", 3, 0}};
    PC::SettleMultiGame(save, Tables(), true, Entered(), Settled(refused, out), 2);
    CHECK_MESSAGE(save.body.items == out, "[sv-settle-write-back]");
    CHECK_MESSAGE(save.record == (PC::PlayerRecord{3, 3}), "[sv-settle-deaths] the game counted at the receipt, the deaths now");
    CHECK_MESSAGE(!save.body.match, "[sv-settle-entry-cleared]");
    CHECK(save.stash.size() == 2);
}

TEST_CASE("client: save: a settlement whose receipt was not taken takes its step in the same write; the result replaces the entered list") {
    PC::PlayerSave save = EnteredSave();
    const std::vector<PW::RefusedEntry> refused{{2, "no"}};
    const std::vector<PW::CarriedItem> out = {{"nail_ammo", "pocket_1", 0, 12}};
    PC::SettleMultiGame(save, Tables(), false, Entered(), Settled(refused, out), 1);
    CHECK_MESSAGE(save.body.items == out, "[sv-settle-without-receipt] the result, not the entered list");
    const std::vector<PC::StashedItem> stash = {{"nail_ammo", 0, 30}, {"nailer_v2", 12, 0}};
    CHECK_MESSAGE(save.stash == stash, "[sv-settle-without-receipt] only the refused entry joins the stash");
    CHECK_MESSAGE(save.record == (PC::PlayerRecord{3, 2}), "[sv-settle-without-receipt] the game counted with the deaths");
    CHECK(!save.body.match);
}

// (pvp-currency declaration 3.3, 7.)
TEST_CASE("client: save: what stacks fills the stash's stacks of it, in the stash's order; what is left goes to the end, and nothing there changes its place") {
    using Stash = std::vector<PC::StashedItem>;
    const auto put = [](Stash stash, const PW::CarriedItem& item) {
        PC::PlayerSave save;
        save.stash = std::move(stash);
        PC::AddToStash(save, Tables(), item);
        return save.stash;
    };
    const PW::CarriedItem nails{"nail_ammo", "pocket_1", 0, 40};
    CHECK_MESSAGE(put({}, nails) == (Stash{{"nail_ammo", 0, 40}}), "[pvp-stash-stacks] the first");
    CHECK_MESSAGE(put({{"nail_ammo", 0, 5}}, nails) == (Stash{{"nail_ammo", 0, 45}}), "[pvp-stash-stacks]");
    CHECK_MESSAGE(put({{"nail_ammo", 0, 50}}, nails) == (Stash{{"nail_ammo", 0, 60}, {"nail_ammo", 0, 30}}), "[pvp-stash-stacks] what is left");
    CHECK_MESSAGE(put({{"nail_ammo", 0, 20}}, nails) == (Stash{{"nail_ammo", 0, 60}}), "[pvp-stash-stacks] just full: no empty one more");
    CHECK_MESSAGE(put({{"rifle_ammo", 0, 9}, {"nail_ammo", 0, 50}, {"nailer_v2", 3, 0}, {"nail_ammo", 0, 25}, {"pack_basic", 0, 0}}, nails) ==
                      (Stash{{"rifle_ammo", 0, 9}, {"nail_ammo", 0, 60}, {"nailer_v2", 3, 0}, {"nail_ammo", 0, 55}, {"pack_basic", 0, 0}}),
                  "[pvp-stash-stacks] in order, each at its place");
    // Two there already are not put together.
    CHECK_MESSAGE(put({{"nail_ammo", 0, 50}, {"nail_ammo", 0, 25}}, {"rifle_ammo", "pocket_1", 0, 7}) == (Stash{{"nail_ammo", 0, 50}, {"nail_ammo", 0, 25}, {"rifle_ammo", 0, 7}}),
                  "[pvp-stash-stacks]");
}

TEST_CASE("client: save: what does not stack, what the game does not know, and a state it does not make go to the stash's end as they are, and take nothing in") {
    const std::vector<PW::CarriedItem> held{{"nail_ammo", "pack_1", 0, 5}};
    const auto apart = [](const std::string& what, const PC::StashedItem& there, const PC::StashedItem& added) {
        PC::PlayerSave save;
        save.stash = {there};
        PC::AddToStash(save, Tables(), {added.item, "pocket_1", added.rounds, added.count, added.contents});
        CHECK_MESSAGE(save.stash == (std::vector<PC::StashedItem>{there, added}), "[pvp-stash-apart] " << what);
    };
    const PC::StashedItem nails{"nail_ammo", 0, 40};
    apart("guns with the same rounds", {"nailer_v2", 12, 0}, {"nailer_v2", 12, 0});
    apart("guns with others", {"nailer_v2", 12, 0}, {"nailer_v2", 3, 0});
    apart("empty packs", {"pack_basic", 0, 0}, {"pack_basic", 0, 0});
    apart("packs with something in them", {"pack_basic", 0, 0, held}, {"pack_basic", 0, 0, held});
    apart("nails and those in a pack", {"pack_basic", 0, 0, held}, nails);
    apart("an item the game does not know", {"ghost", 0, 3}, {"ghost", 0, 4});
    const std::vector<std::pair<std::string, PC::StashedItem>> wrong{{"none", {"nail_ammo", 0, 0}}, {"more than a stack", {"nail_ammo", 0, 61}}, {"nails with something in them", {"nail_ammo", 0, 9, held}}};
    for (const auto& [what, item] : wrong) {
        apart(what + ", put in", nails, item);
        apart(what + ", there", item, nails);
    }
}

// Each way into the stash but those of a request (ClientTests) and a quest's reward (QuestTests).
TEST_CASE("client: save: a refused stack joins the stash's, at a single player's entry, at the receipt and at a settlement without it") {
    const std::vector<PW::CarriedItem> entered{{"nailer_v2", "primary", 12, 0}, {"nail_ammo", "pocket_1", 0, 20}};
    const auto joins = [&](const std::string& what, const auto& way) {
        PC::PlayerSave save = EnteredSave();
        save.body.items = entered;
        way(save);
        CHECK_MESSAGE(save.stash == (std::vector<PC::StashedItem>{{"nail_ammo", 0, 50}}), "[pvp-stash-every-way] " << what);
    };
    const std::vector<PW::RefusedEntry> refused{{1, "no"}};
    joins("a single player's entry", [&](PC::PlayerSave& save) { PC::StashRefused(save, Tables(), entered, std::vector<PW::CarriedRefusal>{{9, "nail_ammo", "pocket_1", "no", 1}}); });
    joins("the receipt", [&](PC::PlayerSave& save) { PC::TakeReceipt(save, Tables(), 7, entered, refused, kRaid); });
    joins("a settlement without its receipt", [&](PC::PlayerSave& save) { PC::SettleMultiGame(save, Tables(), false, entered, Settled(refused, {}), 0); });
}

TEST_CASE("client: save: a game that is not in the record adds no game and no death; the items are written the same") {
    CHECK_MESSAGE(PC::GameInRecord(true, 2) == (PC::PlayerRecord{1, 2}), "[pvp-res-record-game]");
    const PC::PlayerRecord none = PC::GameInRecord(false, 2);
    CHECK_MESSAGE(none == PC::PlayerRecord{}, "[pvp-res-record-game]");
    const std::vector<PW::RefusedEntry> refused{{2, "no"}};
    const std::vector<PW::CarriedItem> out = {{"nail_ammo", "pocket_1", 0, 12}};
    const auto as = [&](const std::string& what, const auto& uncounted, const auto& counted) {
        CAPTURE(what);
        PC::PlayerSave one = EnteredSave();
        PC::PlayerSave other = EnteredSave();
        uncounted(one);
        counted(other);
        CHECK_MESSAGE(one.record == EnteredSave().record, "[pvp-res-record-game] " << one.record.games << ", " << one.record.deaths);
        CHECK(other.record != EnteredSave().record);
        other.record = one.record;
        if (one.body.match) other.body.match->leg = one.body.match->leg;
        CHECK_MESSAGE(one == other, "[pvp-res-record-game] the rest as of one that is");
    };
    const auto both = [&](const std::string& what, const auto& act) {
        as(what, [&](PC::PlayerSave& save) { act(save, none); }, [&](PC::PlayerSave& save) { act(save, PC::PlayerRecord{1, 2}); });
    };
    const auto leg = [](const PC::PlayerRecord& game) { return PC::EntryLeg{2, game.games == 1}; };
    both("a receipt", [&](PC::PlayerSave& save, const PC::PlayerRecord& game) { PC::TakeReceipt(save, Tables(), 7, Entered(), refused, leg(game)); });
    both("a settlement without its receipt",
         [&](PC::PlayerSave& save, const PC::PlayerRecord& game) { PC::SettleMultiGame(save, Tables(), false, Entered(), Settled(refused, out, leg(game)), game.deaths); });
    both("given up once received", [&](PC::PlayerSave& save, const PC::PlayerRecord& game) {
        PC::TakeReceipt(save, Tables(), 7, Entered(), refused, leg(game));
        PC::AbandonEntry(save, 7, game.deaths);
    });
    both("a single player's", [&](PC::PlayerSave& save, const PC::PlayerRecord& game) { PC::SettleSoloGame(save, out, game); });
    both("a single player's that failed", [&](PC::PlayerSave& save, const PC::PlayerRecord& game) { PC::FailSoloGame(save, game); });
}

// (pvp-save-next-leg declaration 5.2, J11.)
TEST_CASE("client: save: each leg of a game in the record is a game more, once: at its receipt, or at its settlement when none came") {
    PC::PlayerSave save = EnteredSave();
    const PC::PlayerRecord before = save.record;
    const PC::EntryLeg home{1, false};
    PC::TakeReceipt(save, Tables(), 7, Entered(), {}, home);
    CHECK_MESSAGE((save.record == before && save.body.match->leg == home), "[pvp-next-record] the first leg is not in the record");
    PC::PlayerSave expected = save;
    PC::ReachLeg(save, 7, kRaid);
    expected.record.games += 1;
    expected.body.match->leg = kRaid;
    CHECK_MESSAGE(save == expected, "[pvp-next-record] the next one is; the items and the receipt as they were");
    SUBCASE("the same leg again, or an entry of another request") {
        PC::ReachLeg(save, 7, kRaid);
        PC::ReachLeg(save, 8, PC::EntryLeg{3, true});
        CHECK_MESSAGE(save == expected, "[pvp-next-record] once");
    }
    SUBCASE("settled there") {
        PC::SettleMultiGame(save, Tables(), true, Entered(), Settled({}, {}), 0);
        CHECK_MESSAGE(save.record == expected.record, "[pvp-next-record] its receipt was written");
    }
    SUBCASE("settled on a later leg whose receipt did not come") {
        for (const bool counted : {true, false}) {
            PC::PlayerSave settled = save;
            PC::SettleMultiGame(settled, Tables(), true, Entered(), Settled({}, {}, PC::EntryLeg{3, counted}), 0);
            CHECK_MESSAGE(settled.record.games == expected.record.games + (counted ? 1 : 0), "[pvp-next-record] at the settlement");
        }
    }
    SUBCASE("given up") {
        PC::AbandonEntry(save, 7, 0);
        CHECK_MESSAGE(save.record.deaths == before.deaths + 1, "[pvp-next-record-deaths] the leaving counts in the raid");
    }
    SUBCASE("given up on a leg not in the record") {
        PC::ReachLeg(save, 7, PC::EntryLeg{3, false});
        PC::AbandonLastMatch(save);
        CHECK_MESSAGE(save.record == expected.record, "[pvp-next-record-deaths] not at home");
    }
}

TEST_CASE("client: save: a settlement after the receipt finds a carried list (two Clients on one directory): it goes to the stash, not lost") {
    PC::PlayerSave save = EnteredSave();
    PC::TakeReceipt(save, Tables(), 7, Entered(), {}, kRaid);
    save.body.items = {{"nail_ammo", "pocket_2", 0, 5}};
    PC::SettleMultiGame(save, Tables(), true, Entered(), Settled({}, std::vector<PW::CarriedItem>{}), 0);
    CHECK(save.body.items.empty());
    CHECK_MESSAGE(save.stash == (std::vector<PC::StashedItem>{{"nail_ammo", 0, 35}}), "[sv-settle-keeps-carried] [pvp-stash-every-way]");
}

// ---- What a player carries is a tree (inventory-i4-data declaration 4.9)

namespace {

using object_fps_pvp::test::Entry;

// A chain of containers depth levels deep (the top 1) as save text.
std::string ChainText(const std::uint32_t depth) {
    std::string text = R"({"item": "nail_ammo", "slot": "pack_1", "count": 1})";
    for (std::uint32_t level = 1; level < depth; ++level) text = R"({"item": "pack_basic", "slot": "pack_1", "contents": [)" + text + "]}";
    return text;
}

// A backpack (0) holding nails (1) and a pouch (2) with nails (3); the Nailer (4) after it.
std::vector<PW::CarriedItem> PackedEntered() {
    return {Entry("pack_basic", "backpack", 0, 0, {Entry("nail_ammo", "pack_1", 0, 60), Entry("pouch", "pack_2", 0, 0, {Entry("nail_ammo", "pouch_1", 0, 5)})}),
            Entry("nailer_v2", "primary", 12, 0)};
}

} // namespace

TEST_CASE("client: save: version 2 keeps what is inside each item, carried and stashed; contents are written only when there are any") {
    SaveDirectory directory;
    PC::PlayerSave save;
    save.body.items = PackedEntered();
    save.stash = {PC::StashedItem{"pack_basic", 0, 0, {Entry("nail_ammo", "pack_1", 0, 30)}}, PC::StashedItem{"nail_ammo", 0, 7}};
    save.record = {1, 0};
    REQUIRE(PC::WriteSave(directory.Save(), save).has_value());
    const auto read = PC::ReadSave(directory.Save());
    REQUIRE_MESSAGE(read.has_value(), (read ? std::string() : read.error().detail));
    CHECK_MESSAGE(*read == save, "[pvp-i4d-save-round-trip]");
    const std::string text = directory.Text();
    const auto occurrences = [&](const std::string& what) {
        std::size_t n = 0;
        for (std::size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + 1)) ++n;
        return n;
    };
    CHECK_MESSAGE(occurrences("\"contents\"") == 3U, "[pvp-i4d-save-contents-written] the two containers carried and the one stashed: " << text);
    // Inside a stashed container each item has its slot; the stash's own items still have none.
    CHECK_MESSAGE(occurrences("\"slot\"") == 5U + 1U, "[pvp-i4d-save-stash-slot] " << text);
}

TEST_CASE("client: save: a version 1 save reads as version 2 without contents; one with contents, or deeper than 8, does not read") {
    SaveDirectory directory;
    directory.Write(std::string(R"({"version": 1, "carried": [{"item": "nailer_v2", "slot": "primary", "rounds": 12}], "stash": [{"item": "nail_ammo", "count": 3}], )") +
                    kRecord + "}");
    const auto old = PC::ReadSave(directory.Save());
    REQUIRE_MESSAGE(old.has_value(), "[pvp-i4d-save-v1] " << (old ? std::string() : old.error().detail));
    CHECK(old->body.items == (std::vector<PW::CarriedItem>{{"nailer_v2", "primary", 12, 0}}));
    CHECK(old->stash == (std::vector<PC::StashedItem>{{"nail_ammo", 0, 3}}));
    // Written again, it is version 2.
    REQUIRE(PC::WriteSave(directory.Save(), *old).has_value());
    CHECK(directory.Text().find("\"version\":2") != std::string::npos);
    const auto refused = [&](const std::string& text, const std::string& why) {
        CAPTURE(text);
        directory.Write(text);
        const auto read = PC::ReadSave(directory.Save());
        REQUIRE_FALSE_MESSAGE(read.has_value(), "[pvp-i4d-save-refused] " << why);
        CHECK(read.error().code == PC::SaveFailureCode::BadSave);
        CHECK_MESSAGE(read.error().detail.find(why) != std::string::npos, "[pvp-i4d-save-refused] " << read.error().detail);
    };
    refused(std::string(R"({"version": 1, "carried": [{"item": "pack_basic", "slot": "backpack", "contents": []}], "stash": [], )") + kRecord + "}",
            "contents in a version 1 save");
    refused(std::string(R"({"version": 1, "carried": [], "stash": [{"item": "pack_basic", "contents": []}], )") + kRecord + "}", "contents in a version 1 save");
    refused(std::string(R"({"version": 2, "carried": [{"item": "pack_basic", "slot": "backpack", "contents": {}}], "stash": [], )") + kRecord + "}",
            "contents is not an array");
    refused(std::string(R"({"version": 2, "carried": [{"item": "pack_basic", "slot": "backpack", "contents": [{"item": "nail_ammo"}]}], "stash": [], )") + kRecord + "}",
            "slot");
    refused(std::string(R"({"version": 2, "carried": [)") + ChainText(9) + R"(], "stash": [], )" + kRecord + "}", "deeper than 8");
    refused(std::string(R"({"version": 2, "carried": [], "stash": [{"item": "pack_basic", "contents": [)") + ChainText(8) + R"(]}], )" + kRecord + "}",
            "deeper than 8");
    directory.Write(std::string(R"({"version": 2, "carried": [)") + ChainText(8) + R"(], "stash": [], )" + kRecord + "}");
    const auto deepest = PC::ReadSave(directory.Save());
    REQUIRE_MESSAGE(deepest.has_value(), "[pvp-i4d-save-depth] 8 deep reads: " << (deepest ? std::string() : deepest.error().detail));
    CHECK(object_fps_pvp::test::Depth(deepest->body.items) == 8U);
}

// Every build of the game on a computer shares the save: one that knows no quests must go on reading a save without any,
// and must not read (and write again without them) one that has some.
TEST_CASE("client: save: quests are kept, and the version is 3 only with them; a save without any is version 2, as before") {
    SaveDirectory directory;
    PC::PlayerSave save = Sample();
    REQUIRE(PC::WriteSave(directory.Save(), save).has_value());
    CHECK_MESSAGE(directory.Text().find("\"version\":2") != std::string::npos, "[qc-save-version] none: " << directory.Text());
    CHECK_MESSAGE(directory.Text().find("quests") == std::string::npos, "[qc-save-version] none: not written");
    // An id no quest has is the save's all the same.
    save.quests = {{"lost_papers", true}, {"gone_from_the_game", false}};
    REQUIRE(PC::WriteSave(directory.Save(), save).has_value());
    CHECK_MESSAGE(directory.Text().find("\"version\":3") != std::string::npos, "[qc-save-version] some: " << directory.Text());
    const auto read = PC::ReadSave(directory.Save());
    REQUIRE_MESSAGE(read.has_value(), "[qc-save-round-trip] " << (read ? std::string() : read.error().detail));
    CHECK_MESSAGE(*read == save, "[qc-save-round-trip]");
    // Version 3 may have none written.
    directory.Write(std::string(R"({"version": 3, "carried": [], "stash": [], )") + kRecord + "}");
    const auto none = PC::ReadSave(directory.Save());
    REQUIRE_MESSAGE(none.has_value(), "[qc-save-none] " << (none ? std::string() : none.error().detail));
    CHECK_MESSAGE(*none == PC::PlayerSave{}, "[qc-save-none]");

    const auto refused = [&](const std::string& version, const std::string& quests, const std::string& why) {
        const std::string text = R"({"version": )" + version + R"(, "carried": [], "stash": [], )" + kRecord + R"(, "quests": )" + quests + "}";
        CAPTURE(text);
        directory.Write(text);
        const auto bad = PC::ReadSave(directory.Save());
        REQUIRE_FALSE_MESSAGE(bad.has_value(), "[qc-save-refused] " << why);
        CHECK(bad.error().code == PC::SaveFailureCode::BadSave);
        CHECK_MESSAGE(bad.error().detail.find(why) != std::string::npos, "[qc-save-refused] " << bad.error().detail);
        CHECK_FALSE(PC::RewriteSave(directory.Save(), [](PC::PlayerSave&) {}).has_value());
        CHECK_MESSAGE(directory.Text() == text, "[qc-save-refused] not written over");
    };
    refused("2", "[]", "quests in a version 2 save");
    refused("1", R"([{"id": "a", "done": true}])", "quests in a version 1 save");
    refused("3", "{}", "quests is not an array");
    refused("3", R"([{"id": "a"}])", "done");
    refused("3", R"([{"done": true}])", "id");
    refused("3", R"([{"id": "a", "done": 1}])", "done");
    refused("3", R"([{"id": "a", "done": true}, {"id": "b", "done": true}, {"id": "a", "done": false}])", "'a' twice");
}

TEST_CASE("client: save: the offers taken are kept, and the version is 5 only with them") {
    SaveDirectory directory;
    PC::PlayerSave save = Sample();
    save.quests = {{"lost_papers", true}};
    REQUIRE(PC::WriteSave(directory.Save(), save).has_value());
    CHECK_MESSAGE(directory.Text().find("\"version\":3") != std::string::npos, "[pvp-save-merchants] none: " << directory.Text());
    CHECK_MESSAGE(directory.Text().find("merchants") == std::string::npos, "[pvp-save-merchants] none: not written");
    // A merchant and an offer the game does not have are the save's all the same; one id at two merchants is two offers.
    save.merchants = {12, {{"outfitter", "nailer_kit", 1}, {"gone", "nailer_kit", 4'294'967'295U}}};
    REQUIRE(PC::WriteSave(directory.Save(), save).has_value());
    CHECK_MESSAGE(directory.Text().find("\"version\":5") != std::string::npos, "[pvp-save-merchants] some: " << directory.Text());
    CHECK_MESSAGE(directory.Text().ends_with(
                      R"("merchants":{"games":12,"taken":[{"merchant":"outfitter","offer":"nailer_kit","count":1},{"merchant":"gone","offer":"nailer_kit","count":4294967295}]}})"),
                  "[pvp-save-merchants] " << directory.Text());
    const auto read = PC::ReadSave(directory.Save());
    REQUIRE_MESSAGE(read.has_value(), "[pvp-save-merchants] " << (read ? std::string() : read.error().detail));
    CHECK_MESSAGE(*read == save, "[pvp-save-merchants] as it was");

    const auto refused = [&](const std::string& version, const std::string& merchants, const std::string& why) {
        const std::string text = R"({"version": )" + version + R"(, "carried": [], "stash": [], )" + kRecord + R"(, "merchants": )" + merchants + "}";
        CAPTURE(text);
        directory.Write(text);
        const auto bad = PC::ReadSave(directory.Save());
        REQUIRE_FALSE_MESSAGE(bad.has_value(), "[pvp-save-merchants] " << why);
        CHECK_MESSAGE(bad.error().detail.find(why) != std::string::npos, "[pvp-save-merchants] " << bad.error().detail);
    };
    const std::string one = R"({"merchant": "a", "offer": "b", "count": 1})";
    refused("4", R"({"games": 1, "taken": [)" + one + "]}", "merchants in a version 4 save");
    refused("5", "[]", "merchants");
    refused("5", R"({"taken": []})", "games");
    refused("5", R"({"games": 1})", "taken");
    refused("5", R"({"games": 1, "taken": [)" + one + ", " + one + "]}", "'b' of 'a' twice");
    refused("5", R"({"games": 1, "taken": [{"merchant": "a", "offer": "b"}]})", "'b' taken 0 times");
    refused("5", R"({"games": 1, "taken": [{"merchant": "a", "count": 1}]})", "offer");
    refused("5", R"({"games": 1, "taken": [{"offer": "b", "count": 1}]})", "merchant");
}

TEST_CASE("client: save: what games, their receipts and settlements, and giving up do to a save leaves its quests and the offers taken as they were") {
    const std::vector<PC::SaveQuest> quests{{"lost_papers", true}, {"another", false}};
    const std::vector<PW::CarriedItem> out{{"nailer_v2", "primary", 3, 0}};
    const std::vector<PW::RefusedEntry> refused{{2, "no"}};
    const auto kept = [&](const std::string& what, const auto& change) {
        PC::PlayerSave save = EnteredSave();
        save.quests = quests;
        save.merchants = {3, {{"outfitter", "nailer_kit", 2}}};
        change(save);
        CHECK_MESSAGE(save.quests == quests, "[qc-save-quests-kept] " << what);
        CHECK_MESSAGE((save.merchants == PC::SaveMerchants{3, {{"outfitter", "nailer_kit", 2}}}), "[pvp-save-merchants] " << what);
    };
    kept("a receipt", [&](PC::PlayerSave& save) { PC::TakeReceipt(save, Tables(), 7, Entered(), refused, kRaid); });
    kept("a settlement", [&](PC::PlayerSave& save) { PC::SettleMultiGame(save, Tables(), true, Entered(), Settled(refused, out), 1); });
    kept("a settlement without its receipt", [&](PC::PlayerSave& save) { PC::SettleMultiGame(save, Tables(), false, Entered(), Settled(refused, out), 1); });
    kept("given up", [&](PC::PlayerSave& save) { PC::AbandonEntry(save, 7, 1); });
    kept("a single player's game", [&](PC::PlayerSave& save) { PC::SettleSoloGame(save, out, {1, 1}); });
    kept("a failed one", [&](PC::PlayerSave& save) { PC::FailSoloGame(save, {1, 1}); });
}

TEST_CASE("client: save: a refused item goes to the stash whole by its pre-order number; a refused content leaves its container in carried") {
    // The backpack refused (0): it goes whole, with all inside it; the Nailer stays.
    PC::PlayerSave save;
    save.body.items = PackedEntered();
    PC::StashRefused(save, Tables(), PackedEntered(), std::vector<PW::CarriedRefusal>{{9, "pack_basic", "backpack", "no", 0}});
    CHECK_MESSAGE(save.body.items == (std::vector<PW::CarriedItem>{Entry("nailer_v2", "primary", 12, 0)}), "[pvp-i4d-refused-parent]");
    REQUIRE(save.stash.size() == 1);
    CHECK_MESSAGE(save.stash[0] == (PC::StashedItem{"pack_basic", 0, 0, PackedEntered()[0].contents}), "[pvp-i4d-refused-parent] whole, not split");
    // The nails in the pouch refused (3): they go to the stash's top; the backpack and the pouch stay, without them.
    PC::PlayerSave inner;
    inner.body.items = PackedEntered();
    PC::StashRefused(inner, Tables(), PackedEntered(), std::vector<PW::CarriedRefusal>{{9, "nail_ammo", "pouch_1", "no", 3}});
    const std::vector<PW::CarriedItem> kept = {
        Entry("pack_basic", "backpack", 0, 0, {Entry("nail_ammo", "pack_1", 0, 60), Entry("pouch", "pack_2", 0, 0)}), Entry("nailer_v2", "primary", 12, 0)};
    CHECK_MESSAGE(inner.body.items == kept, "[pvp-i4d-refused-child]");
    CHECK_MESSAGE(inner.stash == (std::vector<PC::StashedItem>{{"nail_ammo", 0, 5}}), "[pvp-i4d-refused-child] alone, at the stash's top");
    // The Nailer (4) by its pre-order number, not its place at the top (1).
    PC::PlayerSave last;
    last.body.items = PackedEntered();
    PC::StashRefused(last, Tables(), PackedEntered(), std::vector<PW::CarriedRefusal>{{9, "nailer_v2", "primary", "no", 4}});
    CHECK_MESSAGE(last.body.items == (std::vector<PW::CarriedItem>{PackedEntered()[0]}), "[pvp-i4d-refused-index-flat]");
    CHECK(last.stash == (std::vector<PC::StashedItem>{{"nailer_v2", 12, 0}}));
    // The Match's receipt and settlement read the numbers the same way.
    PC::PlayerSave multi;
    multi.body.items = PackedEntered();
    PC::TakeReceipt(multi, Tables(), 7, PackedEntered(), std::vector<PW::RefusedEntry>{{3, "no"}}, kRaid);
    CHECK(multi.body.items.empty());
    CHECK_MESSAGE(multi.stash == (std::vector<PC::StashedItem>{{"nail_ammo", 0, 5}}), "[pvp-i4d-refused-index-flat] the receipt");
    // A settlement whose receipt was lost: the refused content goes to the stash by the same number; the carried list
    // is the tree carried out.
    PC::PlayerSave settled;
    settled.body.items = PackedEntered();
    PC::SettleMultiGame(settled, Tables(), false, PackedEntered(), Settled(std::vector<PW::RefusedEntry>{{3, "no"}}, kept), 0);
    CHECK_MESSAGE(settled.stash == (std::vector<PC::StashedItem>{{"nail_ammo", 0, 5}}), "[pvp-i4d-refused-index-flat] the settlement");
    CHECK(settled.body.items == kept);
    // A single player's game keeps the tree as it came out.
    PC::PlayerSave solo;
    PC::SettleSoloGame(solo, PackedEntered(), {1, 0});
    CHECK_MESSAGE(solo.body.items == PackedEntered(), "[pvp-i4d-solo-write-back]");
}

TEST_CASE("client: save: a death, a game given up and a new game begun leave the stash as it was") {
    PC::PlayerSave start = EnteredSave();
    start.stash = {{"nail_ammo", 0, 30}, {"nailer_v2", 5, 0}};
    PC::TakeReceipt(start, Tables(), 7, Entered(), {}, kRaid);
    const auto kept = [&](const std::string& what, const auto& change) {
        PC::PlayerSave save = start;
        change(save);
        CHECK_MESSAGE(save.stash == start.stash, "[pvp-mark-stash-untouched] " << what);
        CHECK_MESSAGE(save.record.deaths == start.record.deaths + 1, "[pvp-mark-stash-untouched] one more death: " << what);
    };
    kept("a multiplayer game's death", [&](PC::PlayerSave& save) { PC::SettleMultiGame(save, Tables(), true, Entered(), Settled({}, std::vector<PW::CarriedItem>{}), 1); });
    kept("a single player's", [&](PC::PlayerSave& save) { PC::FailSoloGame(save, {1, 1}); });
    kept("given up", [&](PC::PlayerSave& save) { PC::AbandonEntry(save, 7, 0); });
    kept("a new game begun", [&](PC::PlayerSave& save) { PC::AbandonLastMatch(save); });
}

TEST_CASE("client: save: giving up a match the save does not name leaves the one it names; only the deaths are added") {
    PC::PlayerSave save = EnteredSave();
    REQUIRE(save.body.match.has_value());
    PC::PlayerSave expected = save;
    expected.record.deaths += 2;
    PC::AbandonEntry(save, save.body.match->request + 1, 2);
    CHECK_MESSAGE(save == expected, "[pvp-mark-other-match-kept] deaths " << save.record.deaths << ", match " << save.body.match.has_value());
}

TEST_CASE("client: save: one that no file can hold is not written, and the save there stays as it was") {
    SaveDirectory directory;
    REQUIRE(PC::WriteSave(directory.Save(), Sample()).has_value());
    const std::string before = directory.Text();
    PC::PlayerSave bad = Sample();
    SUBCASE("a string that is not UTF-8") { bad.stash.front().item = "\xFF"; }
    SUBCASE("a number that is not finite") {
        bad.body.match = PC::SaveEntry{7, 9, 1, PC::EntryAddress{"127.0.0.1:40000"}, std::numeric_limits<double>::infinity(), false};
    }
    const auto written = PC::WriteSave(directory.Save(), bad);
    CHECK_MESSAGE((!written && written.error().code == PC::SaveFailureCode::WriteFailed), "[pvp-save-encode-failure]");
    CHECK_MESSAGE(directory.Text() == before, "[pvp-save-encode-failure] " << directory.Text());
}

// The program's two parts of the save (the stash; the body with the match it is in) are not the file's: the file is as
// the versions before wrote it (save-mark declaration 3).
TEST_CASE("client: save: the file is written as before the body had its match, and reads back") {
    const std::string start = R"({"version":2,"carried":[)";
    const std::string items = R"({"item":"nailer_v2","slot":"primary","rounds":12})";
    const std::string rest = R"(],"stash":[{"item":"nail_ammo","count":30}],"record":{"games":3,"deaths":5})";
    const auto entry = [](const std::string& received) {
        return R"(,"entry":{"request":"0000000000000007","match":"0000000000000009","user":"0000000000000001","where":{"address":"127.0.0.1:40000"},"received":)" + received + "}";
    };
    PC::PlayerSave save;
    save.stash = {{"nail_ammo", 0, 30}};
    save.record = {3, 5};
    const PC::SaveEntry match{7, 9, 1, PC::EntryAddress{"127.0.0.1:40000"}, std::nullopt, false};
    std::string text;
    SUBCASE("no match") {
        save.body.items = {{"nailer_v2", "primary", 12, 0}};
        text = start + items + rest + "}";
    }
    SUBCASE("handed in, no receipt") {
        save.body = {{{"nailer_v2", "primary", 12, 0}}, match};
        text = start + items + rest + entry("false") + "}";
    }
    SUBCASE("received") {
        save.body.match = match;
        save.body.match->received = true;
        text = start + rest + entry("true") + "}";
    }
    SUBCASE("with quests") {
        save.quests = {{"nails", true}};
        text = R"({"version":3,"carried":[)" + rest + R"(,"quests":[{"id":"nails","done":true}]})";
    }
    SUBCASE("received, and carrying something again") {
        save.body = {{{"nailer_v2", "primary", 12, 0}}, match};
        save.body.match->received = true;
        text = start + items + rest + entry("true") + "}";
    }
    SUBCASE("received on a leg (pvp-save-next-leg declaration 5.4)") {
        save.body.match = match;
        save.body.match->received = true;
        save.body.match->leg = PC::EntryLeg{4294967295U, false};  // the highest there is
        save.quests = {{"nails", true}};
        text = R"({"version":4,"carried":[)" + rest + entry(R"(true,"leg":{"world":4294967295,"counted":false})") + R"(,"quests":[{"id":"nails","done":true}]})";
    }
    SaveDirectory directory;
    REQUIRE(PC::WriteSave(directory.Save(), save).has_value());
    CHECK_MESSAGE(directory.Text() == text, "[pvp-mark-file-same] [pvp-next-file] " << directory.Text());
    const auto read = PC::ReadSave(directory.Save());
    REQUIRE(read.has_value());
    CHECK_MESSAGE(*read == save, "[pvp-mark-file-same] reads back");
}

TEST_CASE("client: save: an entry's leg that is not whole, or in a version from before it, does not read") {
    SaveDirectory directory;
    const auto refused = [&](const std::string& version, const std::string& leg, const std::string& why) {
        CAPTURE(leg);
        directory.Write(R"({"version": )" + version + R"(, "carried": [], "stash": [], "record": {"games": 0, "deaths": 0}, "entry": {"request": "7", "match": "9", "user": "1",)" +
                        R"( "where": {"address": "127.0.0.1:40000"}, "received": true, "leg": )" + leg + "}}");
        const auto read = PC::ReadSave(directory.Save());
        REQUIRE_FALSE_MESSAGE(read.has_value(), "[pvp-next-file]");
        CHECK_MESSAGE(read.error().detail.find(why) != std::string::npos, "[pvp-next-file] " << read.error().detail);
    };
    refused("3", R"({"world": 2, "counted": true})", "entry.leg in a version 3 save");
    refused("4", R"({"counted": true})", "world");
    refused("4", R"({"world": 2})", "counted");
    refused("4", R"({"world": "2", "counted": true})", "entry.leg.world");
    refused("4", R"({"world": 4294967296, "counted": true})", "entry.leg.world");
    refused("4", R"({"world": 2, "counted": 1})", "entry.leg.counted");
    refused("4", "2", "entry.leg");
}

// J8: a save from when the character had four pockets and the pack six slots, and one with a pack in the pack.
TEST_CASE("client: save: a save of the slots there were before reads, and each item stands in the slot it names; a pack in the worn one goes to the stash with what is in it") {
    using object_fps_pvp::test::Entry;
    const PW::GameRules rules = PW::GameRulesOf(*object_fps_pvp::test::ContentAsShipped(), PW::RuleTables{}, 0);
    const SaveDirectory directory;
    std::ofstream(directory.path / "save.json", std::ios::binary)
        << R"({"version":2,"carried":[{"item":"nailer_v2","slot":"primary","rounds":7},{"item":"nail_ammo","slot":"pocket_1","count":60},)"
           R"({"item":"nail_ammo","slot":"pocket_4","count":10},{"item":"pack_basic","slot":"backpack","contents":[{"item":"nail_ammo","slot":"pack_6","count":5}]}],)"
           R"("stash":[],"record":{"games":1,"deaths":2}})";
    const auto read = PC::ReadSave(PC::SavePath(directory.path.string()));
    REQUIRE_MESSAGE(read.has_value(), "[pvp-invui-old-save]");
    REQUIRE(read->body.items.size() == 4U);
    // What the shipped game does with it on entry: every item has its slot, none is refused.
    const PW::CarriedPlan plan = PW::PlanCarried(rules, 1, read->body.items);
    CHECK_MESSAGE(plan.refused.empty(), "[pvp-invui-old-save] refused: " << plan.refused.size());
    CHECK_MESSAGE(plan.items.size() == 5U, "[pvp-invui-old-save] with the pack's: " << plan.items.size());

    PC::PlayerSave nested;
    nested.body.items = {Entry("pack_basic", "backpack", 0, 0, {Entry("nail_ammo", "pack_1", 0, 10), Entry("pack_basic", "pack_4", 0, 0, {Entry("nail_ammo", "pack_2", 0, 20)})})};
    const std::vector<PW::CarriedItem> entered = nested.body.items;
    PC::StashRefused(nested, Tables(), entered, PW::PlanCarried(rules, 1, entered).refused);
    CHECK_MESSAGE(nested.body.items == (std::vector<PW::CarriedItem>{Entry("pack_basic", "backpack", 0, 0, {Entry("nail_ammo", "pack_1", 0, 10)})}), "[pvp-pack-nested-old] the rest entered with");
    CHECK_MESSAGE(nested.stash == (std::vector<PC::StashedItem>{{"pack_basic", 0, 0, {Entry("nail_ammo", "pack_2", 0, 20)}}}), "[pvp-pack-nested-old] in the stash");
    const std::vector<PC::StashedItem> stash = nested.stash;
    PC::SettleSoloGame(nested, std::vector<PW::CarriedItem>(nested.body.items), {1, 0});
    CHECK_MESSAGE((nested.stash == stash && nested.body.items.size() == 1U && nested.body.items[0].contents.size() == 1U), "[pvp-pack-nested-old] once after the game");
}
