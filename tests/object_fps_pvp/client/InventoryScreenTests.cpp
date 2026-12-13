// The inventory page's data (client/InventoryView.hpp; inventory-i4-ui declaration 4.2, 4.4, 4.6): its columns read the
// tree, a slot by its slot.<name> line; the search's progress and the tick it is read at; what a result says. The page
// in a running Client: ClientTests.cpp.
#include <doctest/doctest.h>

#include "WorldTestSupport.hpp"

#include "object_fps_pvp/client/InventoryView.hpp"

#include <fstream>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

namespace PC = object_fps_pvp::client;
namespace PW = object_fps_pvp::world;
namespace present = object_fps_pvp::present;

namespace {

present::UiLines ShippedLines() {
    std::ifstream file(std::string(PVP_CONTENT_ROOT) + "/ui/lines.json", std::ios::binary);
    REQUIRE(file);
    std::stringstream text;
    text << file.rdbuf();
    std::string error;
    auto lines = present::ParseUiLines(text.str(), error);
    REQUIRE_MESSAGE(lines.has_value(), error);
    return *lines;
}

PC::InventoryItemSnapshot Item(const GYO::Kernel::EntityId id, const std::string& name, const std::optional<std::uint32_t> count, const std::uint32_t rounds = 0,
                               const bool waiting = false) {
    return PC::InventoryItemSnapshot{id, "", name, count, rounds, waiting};
}

std::string Field(const GYO::Engine::Ui::UiListItem& item, const std::string& name) {
    const auto found = item.fields.find(name);
    REQUIRE(found != item.fields.end());
    return std::get<std::string>(found->second);
}
bool Flag(const GYO::Engine::Ui::UiListItem& item, const std::string& name) {
    const auto found = item.fields.find(name);
    REQUIRE(found != item.fields.end());
    return std::get<bool>(found->second);
}

} // namespace

TEST_CASE("client: inventory: a column is each region's head and slots; a slot reads as its slot line, empty when the file does not write it") {
    const present::UiLines lines = ShippedLines();
    // The character's slots (no head), then a worn backpack (its head, then its slots).
    const PC::InventoryRegionSnapshot own{1, std::nullopt,
                                          {{1, 1, "primary", Item(10, "ネイラー", std::nullopt, 12)}, {1, 3, "pocket_1", Item(11, "釘", 40, 0, true)},
                                           {1, 4, "pocket_2", std::nullopt}}};
    const PC::InventoryRegionSnapshot pack{12, Item(12, "バックパック", std::nullopt), {{12, 1, "pack_1", std::nullopt}, {12, 2, "armor_9", std::nullopt}}};
    const std::vector<PC::InventoryRegionSnapshot> regions{own, pack};
    const PC::InventoryColumn column = PC::ColumnOf(regions, lines);
    REQUIRE(column.rows.size() == 6U);
    REQUIRE(column.list.items.size() == 6U);
    CHECK_MESSAGE(Field(column.list.items[0], "label") == "メイン武器", "[pvp-i4u-slot-line] " << Field(column.list.items[0], "label"));
    CHECK_MESSAGE(Field(column.list.items[0], "item") == "ネイラー（12）", "[pvp-i4u-binding-tree]");
    CHECK_MESSAGE(Field(column.list.items[1], "label") == "ポケット 1", "[pvp-i4u-slot-line]");
    CHECK_MESSAGE(Field(column.list.items[1], "item") == "釘 ×40", "[pvp-i4u-binding-tree]");
    CHECK_MESSAGE(Flag(column.list.items[1], "waiting"), "[pvp-i4u-waiting] its request's result not come");
    CHECK_MESSAGE(!Flag(column.list.items[0], "waiting"), "[pvp-i4u-waiting]");
    CHECK_MESSAGE((Field(column.list.items[2], "item").empty() && !Flag(column.list.items[2], "filled")), "[pvp-i4u-binding-tree] a free pocket");
    CHECK_MESSAGE((Flag(column.list.items[3], "head") && Field(column.list.items[3], "label") == "バックパック"), "[pvp-i4u-binding-tree] the pack's head");
    CHECK_MESSAGE(!Flag(column.list.items[3], "slot"), "[pvp-i4u-binding-tree]");
    CHECK_MESSAGE(Field(column.list.items[4], "label") == "バッグ 1", "[pvp-i4u-slot-line]");
    CHECK_MESSAGE(Field(column.list.items[5], "label").empty(), "[pvp-i4u-slot-line] a slot the file does not name shows no label");
    // Each row is its place: the holder and the slot, the head slot 0.
    CHECK((column.rows[1] == PC::InventoryRow{1, 3, Item(11, "釘", 40, 0, true)}));
    CHECK((column.rows[3].holder == 12 && column.rows[3].slot == 0));
}

TEST_CASE("client: inventory: the search's progress goes from the next item's start to it; nothing left, none; the Match's tick less half the round trip") {
    // A search of 30 steps an item, the next at 130.
    const PW::Searching searching{5, 130};
    CHECK_MESSAGE(PC::SearchProgress(searching, 30, 100.0) == std::optional<double>{0.0}, "[pvp-i4u-search-progress] at its start");
    CHECK_MESSAGE(PC::SearchProgress(searching, 30, 115.0) == std::optional<double>{0.5}, "[pvp-i4u-search-progress] halfway");
    CHECK_MESSAGE(PC::SearchProgress(searching, 30, 90.0) == std::optional<double>{0.0}, "[pvp-i4u-search-progress] before (the first item's too): 0");
    CHECK_MESSAGE(PC::SearchProgress(searching, 30, 140.0) == std::optional<double>{1.0}, "[pvp-i4u-search-progress] past: 1");
    CHECK_MESSAGE(!PC::SearchProgress(PW::Searching{5, 0}, 30, 115.0), "[pvp-i4u-search-progress] nothing left to reveal");
    CHECK_MESSAGE(!PC::SearchProgress(PW::Searching{}, 30, 115.0), "[pvp-i4u-search-progress] not searching");
    PC::ClientView local;
    local.tick = 120;
    CHECK_MESSAGE(PC::SearchClock(local) == 120.0, "[pvp-i4u-search-tick] a Local World: its tick");
    PC::ClientView match;
    match.tick = 140;  // the Sim World's prediction, ahead of the Match
    match.synced = true;
    match.remoteTick = 125.0;
    match.rttTicks = 6.0;
    CHECK_MESSAGE(PC::SearchClock(match) == 122.0, "[pvp-i4u-search-tick] the Match's state the Client can have: " << PC::SearchClock(match));
}

TEST_CASE("client: inventory: each refusal says its refusal.item line of the shipped file; part of a stack left says item.left") {
    const std::vector<std::pair<PW::ItemRefusal, std::string>> said = {
        {PW::ItemRefusal::NoPlayer, "refusal.item.no_player"},       {PW::ItemRefusal::NotPlaying, "refusal.item.not_playing"},
        {PW::ItemRefusal::NotAlive, "refusal.item.not_alive"},       {PW::ItemRefusal::Gone, "refusal.item.gone"},
        {PW::ItemRefusal::OutOfReach, "refusal.item.out_of_reach"},  {PW::ItemRefusal::NoSuchSlot, "refusal.item.no_such_slot"},
        {PW::ItemRefusal::WrongKind, "refusal.item.wrong_kind"},     {PW::ItemRefusal::Cycle, "refusal.item.cycle"},
        {PW::ItemRefusal::TooDeep, "refusal.item.too_deep"},         {PW::ItemRefusal::SlotTaken, "refusal.item.slot_taken"},
        {PW::ItemRefusal::BadCount, "refusal.item.bad_count"},       {PW::ItemRefusal::NotRevealed, "refusal.item.not_revealed"},
    };
    REQUIRE(said.size() == PW::kItemRefusals);
    for (const auto& [refusal, id] : said) {
        CHECK_MESSAGE(present::LineId(PC::RefusalLine(refusal)) == id, "[pvp-i4u-refusal-line] " << present::LineId(PC::RefusalLine(refusal)) << " for " << id);
    }
    const present::UiLines lines = ShippedLines();
    for (const auto& [refusal, id] : said) {
        CAPTURE(id);
        const std::string text = PC::ResultText(PW::ItemRequestResult{0, 1, refusal, 0}, lines);
        CHECK_MESSAGE(!text.empty(), "[pvp-i4u-refusal-line] the shipped file says it");
    }
    CHECK_MESSAGE(PC::ResultText(PW::ItemRequestResult{0, 1, PW::ItemRefusal::SlotTaken, 0}, lines) == "その枠は埋まっている", "[pvp-i4u-refusal-line]");
    CHECK_MESSAGE(PC::ResultText(PW::ItemRequestResult{0, 1, std::nullopt, 15}, lines) == "15 個残り", "[pvp-i4u-left]");
    CHECK_MESSAGE(PC::ResultText(PW::ItemRequestResult{0, 1, std::nullopt, 0}, lines).empty(), "[pvp-i4u-left] done whole: nothing");
    CHECK_MESSAGE(PC::ResultText(std::nullopt, lines).empty(), "[pvp-i4u-left] no result yet");
    CHECK_MESSAGE(PC::ResultText(PW::ItemRequestResult{0, 1, PW::ItemRefusal::Gone, 0}, present::UiLines{}).empty(), "[pvp-i4u-refusal-line] a line not written");
}

TEST_CASE("client: inventory: the page's bindings: no pack worn, the search's column only while searching, its progress while something is left") {
    const present::UiLines lines = ShippedLines();
    PC::InventorySnapshot inventory;
    inventory.own = PC::InventoryRegionSnapshot{1, std::nullopt, {{1, 1, "primary", std::nullopt}}};
    // 1 s a step of 1/60 s, 0.5 s a search: 30 steps an item.
    constexpr std::uint64_t kStep = 16'666'667;
    GYO::Engine::Ui::UiBindings bindings = PC::InventoryBindings(inventory, lines, kStep, 0.5, 100.0);
    CHECK_MESSAGE(*bindings.Find("inv_no_pack") == GYO::Engine::Ui::UiBindingValue{true}, "[pvp-i4u-binding-tree] no pack worn");
    CHECK_MESSAGE(*bindings.Find("inv_searching") == GYO::Engine::Ui::UiBindingValue{false}, "[pvp-i4u-search-column] not searching");
    inventory.searching = PW::Searching{5, 130};
    inventory.searched = {PC::InventoryRegionSnapshot{5, Item(5, "バックパック", std::nullopt), {{5, 1, "pack_1", Item(6, "釘", 20)}}}};
    bindings = PC::InventoryBindings(inventory, lines, kStep, 0.5, 115.0);
    CHECK_MESSAGE(*bindings.Find("inv_searching") == GYO::Engine::Ui::UiBindingValue{true}, "[pvp-i4u-search-column]");
    CHECK_MESSAGE(*bindings.Find("inv_search_running") == GYO::Engine::Ui::UiBindingValue{true}, "[pvp-i4u-search-progress]");
    CHECK_MESSAGE(*bindings.Find("inv_search_percent") == GYO::Engine::Ui::UiBindingValue{std::int64_t{50}}, "[pvp-i4u-search-progress]");
    inventory.searching.next = 0;
    bindings = PC::InventoryBindings(inventory, lines, kStep, 0.5, 115.0);
    CHECK_MESSAGE(*bindings.Find("inv_search_running") == GYO::Engine::Ui::UiBindingValue{false}, "[pvp-i4u-search-progress] all revealed: no progress");
    CHECK_MESSAGE(*bindings.Find("inv_searching") == GYO::Engine::Ui::UiBindingValue{true}, "[pvp-i4u-search-column] the column stays");
}

TEST_CASE("client: inventory: the shipped lines name every slot of the game; a slot not named is told") {
    CHECK_MESSAGE(PC::LeftOutSlotLines(*object_fps_pvp::test::ShippedContent(), ShippedLines()).empty(), "[pvp-i4u-slot-left-out] the shipped content");
    const std::vector<std::string> left = PC::LeftOutSlotLines(*object_fps_pvp::test::ShippedContent(), present::UiLines{});
    CHECK_MESSAGE(left.size() == 13U, "[pvp-i4u-slot-left-out] the character's 7 and the backpack's 6, each once: " << left.size());
    CHECK_MESSAGE(left.front() == "the line slot.primary (the slot's name does not show)", "[pvp-i4u-slot-left-out] " << left.front());
}
