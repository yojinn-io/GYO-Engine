// The player's save file (client/Save.hpp; save-loadout declaration 6.1, 17.3): what is written reads back, what may
// not be read, and the single player's changes to it (6.2, 6.7).
#include <doctest/doctest.h>

#include "object_fps_pvp/client/Save.hpp"
#include "object_fps_pvp/client/Screens.hpp"

#include <filesystem>
#include <fstream>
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
    save.carried = {{"nailer_v2", "primary", 12, 0}, {"nail_ammo", "pocket_1", 0, 60}, {"no_such_item", "pocket_9", 3, 4}};
    save.stash = {{"nail_ammo", 0, 30}, {"nailer_v2", 5, 0}};
    save.record = {3, 5};
    return save;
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
    CHECK_MESSAGE(!read->entry.has_value(), "[sv-roundtrip] no entry: none written");
    const std::string text = directory.Text();
    CHECK_MESSAGE(text.find("\"version\":1") != std::string::npos, "[sv-version-written] " << text);
    CHECK_MESSAGE(text.find(":0") == std::string::npos, "[sv-zero-not-written] " << text);
    // The stash's entries are the only ones without a slot: two slots, the carried list's own three.
    const auto slots = [&] {
        std::size_t n = 0;
        for (std::size_t at = text.find("\"slot\""); at != std::string::npos; at = text.find("\"slot\"", at + 1)) ++n;
        return n;
    };
    CHECK_MESSAGE(slots() == save.carried.size(), "[sv-stash-no-slot] " << text);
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
    const auto refused = [&](const std::string& text, const std::string& why) {
        CAPTURE(text);
        directory.Write(text);
        const auto read = PC::ReadSave(directory.Save());
        REQUIRE_FALSE_MESSAGE(read.has_value(), "[sv-bad-save] " << why);
        CHECK(read.error().code == PC::SaveFailureCode::BadSave);
        CHECK_MESSAGE(read.error().detail.find(why) != std::string::npos, "[sv-bad-save] " << read.error().detail);
        CHECK_MESSAGE(PC::SaveText(read.error()).find(why) != std::string::npos, "[sv-bad-save-text] " << PC::SaveText(read.error()));
    };
    refused(std::string(R"({"version": 2, "carried": [], "stash": [], )") + kRecord + "}", "version is 2");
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
    REQUIRE(read->carried.size() == 1);
    CHECK_MESSAGE(read->carried[0] == (PW::CarriedItem{"plasma_v9", "back", 2, 0}), "[sv-unknown-kept]");
    REQUIRE(read->stash.size() == 1);
    CHECK(read->stash[0] == (PC::StashedItem{"relic", 0, 7}));
    REQUIRE(PC::WriteSave(directory.Save(), *read).has_value());
    CHECK(PC::ReadSave(directory.Save()).value() == *read);
}

TEST_CASE("client: save: the entry reads back with either place; one without a member, or of the wrong kind, does not read") {
    SaveDirectory directory;
    PC::PlayerSave save;
    save.entry = PC::SaveEntry{0xFEDCBA9876543210ULL, 0x1234ULL, 7, PC::EntryRoom{42, "192.168.3.20:7700"}, 3.5, false};
    REQUIRE(PC::WriteSave(directory.Save(), save).has_value());
    CHECK_MESSAGE(directory.Text().find("\"fedcba9876543210\"") != std::string::npos, "[sv-entry-hex] " << directory.Text());
    auto read = PC::ReadSave(directory.Save());
    REQUIRE_MESSAGE(read.has_value(), (read ? std::string() : read.error().detail));
    CHECK_MESSAGE(*read == save, "[sv-entry-roundtrip] a room");
    save.entry->where = PC::EntryAddress{"10.0.0.5:7777"};
    save.entry->received = true;
    save.entry->holdSeconds = 0.0;
    REQUIRE(PC::WriteSave(directory.Save(), save).has_value());
    read = PC::ReadSave(directory.Save());
    REQUIRE(read.has_value());
    CHECK_MESSAGE(*read == save, "[sv-entry-roundtrip] an address");
    save.entry->holdSeconds.reset();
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
    CHECK(read->entry->request == 0xA1);
    CHECK(read->entry->user == 3);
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
}

TEST_CASE("client: save: the single player's refused entries go to the stash once; the game settles by the mode's result rules") {
    const std::vector<PW::CarriedItem> entered = {{"nailer_v2", "primary", 12, 0}, {"ghost", "secondary", 0, 0}, {"nail_ammo", "pocket_1", 0, 60}};
    PC::PlayerSave save;
    save.carried = entered;
    save.stash = {{"nail_ammo", 0, 5}};
    save.record = {2, 1};
    // Nothing refused: the save is as it was.
    PC::PlayerSave same = save;
    PC::StashRefused(same, entered, {});
    CHECK(same == save);
    const std::vector<PW::CarriedRefusal> refused = {{9, "ghost", "secondary", "no item has this id", 1}};
    PC::StashRefused(save, entered, refused);
    CHECK_MESSAGE(save.carried == (std::vector<PW::CarriedItem>{entered[0], entered[2]}), "[sv-refused-carried]");
    CHECK_MESSAGE(save.stash == (std::vector<PC::StashedItem>{{"nail_ammo", 0, 5}, {"ghost", 0, 0}}), "[sv-refused-stashed]");
    const std::vector<PW::CarriedItem> now = {{"nailer_v2", "primary", 3, 0}};
    // Written back: the carried list is what the player has; one more game, its deaths added; the stash stays.
    PC::PlayerSave back = save;
    PC::SettleSoloGame(back, true, now, 2);
    CHECK_MESSAGE(back.carried == now, "[sv-solo-write-back]");
    CHECK_MESSAGE(back.record == (PC::PlayerRecord{3, 3}), "[sv-solo-record] " << back.record.games << " " << back.record.deaths);
    CHECK(back.stash == save.stash);
    // Not written back: the carried list stays (the refused entry stays in the stash only), the record still counts.
    PC::PlayerSave kept = save;
    PC::SettleSoloGame(kept, false, now, 0);
    CHECK_MESSAGE(kept.carried == (std::vector<PW::CarriedItem>{entered[0], entered[2]}), "[sv-solo-no-write-back]");
    CHECK_MESSAGE(kept.record == (PC::PlayerRecord{3, 1}), "[sv-solo-record-no-write-back]");
    CHECK(kept.stash == save.stash);
}

TEST_CASE("client: save: a single player's refusal outside the entered list names no entry") {
    const std::vector<PW::CarriedItem> entered = {{"nailer_v2", "primary", 12, 0}, {"nail_ammo", "pocket_1", 0, 60}};
    PC::PlayerSave save;
    save.carried = entered;
    save.stash = {{"nail_ammo", 0, 5}};
    const PC::PlayerSave before = save;
    PC::StashRefused(save, entered, std::vector<PW::CarriedRefusal>{{9, "ghost", "secondary", "no item has this id", 2},
                                                                    {9, "ghost", "secondary", "no item has this id", 70}});
    CHECK_MESSAGE(save == before, "[sv-refused-outside-entered] only indexes outside the list: the save is as it was");
    PC::StashRefused(save, entered, std::vector<PW::CarriedRefusal>{{9, "ghost", "secondary", "no item has this id", 5},
                                                                    {9, "nail_ammo", "pocket_1", "count above the stack", 1}});
    CHECK_MESSAGE(save.carried == (std::vector<PW::CarriedItem>{entered[0]}), "[sv-refused-outside-entered] the entry inside moves, alone");
    CHECK(save.stash == (std::vector<PC::StashedItem>{{"nail_ammo", 0, 5}, {"nail_ammo", 0, 60}}));
}

// ---- Multiplayer (save-loadout declaration 6.3 point 4, 6.5, 6.7)

namespace {

std::vector<PW::CarriedItem> Entered() {
    return {{"nailer_v2", "primary", 12, 0}, {"nail_ammo", "pocket_1", 0, 60}, {"nailer_v2", "secondary", 12, 0}};
}

PC::PlayerSave EnteredSave() {
    PC::PlayerSave save;
    save.carried = Entered();
    save.stash = {{"nail_ammo", 0, 30}};
    save.record = {2, 1};
    save.entry = PC::SaveEntry{7, 9, 1, PC::EntryAddress{"127.0.0.1:40000"}, 0.0, false};
    return save;
}

} // namespace

TEST_CASE("client: save: the receipt empties the carried list, stashes the refused entries, counts a game and marks the entry") {
    PC::PlayerSave save = EnteredSave();
    PC::TakeReceipt(save, 7, Entered(), std::vector<PW::RefusedEntry>{{2, "the item does not go in a slot of kind 'secondary'"}, {9, "none"}});
    CHECK_MESSAGE(save.carried.empty(), "[sv-receipt-empties]");
    const std::vector<PC::StashedItem> stash = {{"nail_ammo", 0, 30}, {"nailer_v2", 12, 0}};
    CHECK_MESSAGE(save.stash == stash, "[sv-receipt-refused-stashed] the refused entry, once; an index outside the list is none");
    CHECK_MESSAGE(save.record == (PC::PlayerRecord{3, 1}), "[sv-receipt-game]");
    REQUIRE(save.entry);
    CHECK_MESSAGE(save.entry->received, "[sv-receipt-entry]");
    PC::PlayerSave other = EnteredSave();
    PC::TakeReceipt(other, 8, Entered(), {});
    CHECK_MESSAGE(!other.entry->received, "another request's receipt does not mark the entry");
}

TEST_CASE("client: save: a settled game written back: the carried list is what came out, the deaths added, the entry cleared") {
    PC::PlayerSave save = EnteredSave();
    const std::vector<PW::RefusedEntry> refused{{2, "no"}};
    PC::TakeReceipt(save, 7, Entered(), refused);
    const std::vector<PW::CarriedItem> out = {{"nailer_v2", "primary", 3, 0}};
    PC::SettleMultiGame(save, true, true, Entered(), refused, out, 2);
    CHECK_MESSAGE(save.carried == out, "[sv-settle-write-back]");
    CHECK_MESSAGE(save.record == (PC::PlayerRecord{3, 3}), "[sv-settle-deaths] the game counted at the receipt, the deaths now");
    CHECK_MESSAGE(!save.entry, "[sv-settle-entry-cleared]");
    CHECK(save.stash.size() == 2);
}

TEST_CASE("client: save: a settled game not written back: the entered list without the refused entries; the refused one only in the stash") {
    PC::PlayerSave save = EnteredSave();
    const std::vector<PW::RefusedEntry> refused{{2, "no"}};
    PC::TakeReceipt(save, 7, Entered(), refused);
    PC::SettleMultiGame(save, true, false, Entered(), refused, std::vector<PW::CarriedItem>{{"nailer_v2", "primary", 3, 0}}, 1);
    CHECK_MESSAGE(save.record == (PC::PlayerRecord{3, 2}), "[sv-settle-no-write-back-record] the record is written all the same");
    const std::vector<PW::CarriedItem> kept = {{"nailer_v2", "primary", 12, 0}, {"nail_ammo", "pocket_1", 0, 60}};
    CHECK_MESSAGE(save.carried == kept, "[sv-settle-no-write-back] the entered list less the refused entry, not what came out");
    const std::vector<PC::StashedItem> stash = {{"nail_ammo", 0, 30}, {"nailer_v2", 12, 0}};
    CHECK_MESSAGE(save.stash == stash, "[sv-settle-no-write-back] the refused entry once, in the stash");
    CHECK(!save.entry);
}

TEST_CASE("client: save: a settlement whose receipt was not taken takes its step in the same write; the result replaces the entered list") {
    PC::PlayerSave save = EnteredSave();
    const std::vector<PW::RefusedEntry> refused{{2, "no"}};
    const std::vector<PW::CarriedItem> out = {{"nail_ammo", "pocket_1", 0, 12}};
    PC::SettleMultiGame(save, false, true, Entered(), refused, out, 1);
    CHECK_MESSAGE(save.carried == out, "[sv-settle-without-receipt] the result, not the entered list");
    const std::vector<PC::StashedItem> stash = {{"nail_ammo", 0, 30}, {"nailer_v2", 12, 0}};
    CHECK_MESSAGE(save.stash == stash, "[sv-settle-without-receipt] only the refused entry joins the stash");
    CHECK_MESSAGE(save.record == (PC::PlayerRecord{3, 2}), "[sv-settle-without-receipt] the game counted with the deaths");
    CHECK(!save.entry);
}

TEST_CASE("client: save: a settlement after the receipt finds a carried list (two Clients on one directory): it goes to the stash, not lost") {
    PC::PlayerSave save = EnteredSave();
    PC::TakeReceipt(save, 7, Entered(), {});
    save.carried = {{"nail_ammo", "pocket_2", 0, 5}};
    PC::SettleMultiGame(save, true, true, Entered(), {}, std::vector<PW::CarriedItem>{}, 0);
    CHECK(save.carried.empty());
    REQUIRE(!save.stash.empty());
    CHECK_MESSAGE(save.stash.back() == (PC::StashedItem{"nail_ammo", 0, 5}), "[sv-settle-keeps-carried]");
}
