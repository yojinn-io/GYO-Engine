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

TEST_CASE("client: inventory: a drag released asks what DropOf says: another slot a Move to it, Shift on a stack its count first, off the lists a Drop, else nothing") {
    const PC::InventoryRow box{1, 3, Item(41, "釘", 60U)};
    const PC::InventoryRow free{1, 4, std::nullopt};
    const PC::InventoryRow packSlot{77, 2, std::nullopt};
    const PC::InventoryRow head{77, 0, Item(77, "バックパック", std::nullopt)};
    // Onto another slot, the player's or a container's: a Move to that holder's slot.
    CHECK_MESSAGE((PC::DropOf(box, free, true, false) ==
                   PC::InventoryDrop{PC::InventoryDropKind::Send, PW::ItemOp{.kind = PW::ItemOpKind::Move, .item = 41, .holder = 1, .slot = 4}}),
                  "[pvp-i4u-move] the slot released on");
    CHECK_MESSAGE((PC::DropOf(box, packSlot, true, false).op == PW::ItemOp{.kind = PW::ItemOpKind::Move, .item = 41, .holder = 77, .slot = 2}),
                  "[pvp-i4u-move] a container's slot");
    // With Shift a stack asks its count first; one that does not split moves whole.
    CHECK_MESSAGE((PC::DropOf(box, free, true, true) ==
                   PC::InventoryDrop{PC::InventoryDropKind::AskCount, PW::ItemOp{.kind = PW::ItemOpKind::Split, .item = 41, .holder = 1, .slot = 4}}),
                  "[pvp-i4u-split] Shift on a stack");
    const PC::InventoryRow weapon{1, 1, Item(40, "ネイラー", std::nullopt, 12)};
    CHECK_MESSAGE(PC::DropOf(weapon, free, true, true).kind == PC::InventoryDropKind::Send, "[pvp-i4u-split] no stack: moved whole");
    const PC::InventoryRow single{1, 3, Item(41, "釘", 1U)};
    CHECK_MESSAGE(PC::DropOf(single, free, true, true).op.kind == PW::ItemOpKind::Move, "[pvp-i4u-split] a stack of one: moved whole");
    // Off every list: a Drop of it (a container with what is in it: the authority's).
    CHECK_MESSAGE((PC::DropOf(box, std::nullopt, false, false) ==
                   PC::InventoryDrop{PC::InventoryDropKind::Send, PW::ItemOp{.kind = PW::ItemOpKind::Drop, .item = 41}}),
                  "[pvp-i4u-drop] off the lists");
    // On a list but no slot (between rows, a region's head), back onto its own slot, or from no item: nothing.
    CHECK_MESSAGE(PC::DropOf(box, std::nullopt, true, false).kind == PC::InventoryDropKind::Nothing, "[pvp-i4u-drop-inside] between rows");
    CHECK_MESSAGE(PC::DropOf(box, head, true, false).kind == PC::InventoryDropKind::Nothing, "[pvp-i4u-drop-inside] a region's head");
    CHECK_MESSAGE(PC::DropOf(box, box, true, false).kind == PC::InventoryDropKind::Nothing, "[pvp-i4u-same-slot]");
    CHECK_MESSAGE(PC::DropOf(free, box, true, false).kind == PC::InventoryDropKind::Nothing, "a free slot drags nothing");
}

TEST_CASE("client: stash page: a drag released asks what StashDropOf says: onto the stash put away, a stashed item onto a carried slot taken out, a carried one moved") {
    constexpr GYO::Kernel::EntityId stash = 999;
    const PC::InventoryRow box{1, 3, Item(4, "釘", 60U)};
    const PC::InventoryRow free{1, 4, std::nullopt};
    const PC::InventoryRow packSlot{7, 2, std::nullopt};
    const PC::InventoryRow head{7, 0, Item(7, "バックパック", std::nullopt)};
    const PC::InventoryRow stashed{stash, 2, Item(0, "ネイラー", std::nullopt, 12)};
    const auto kind = [&](const PC::InventoryRow& from, const std::optional<PC::InventoryRow>& to, const std::optional<PC::InventoryList> list) {
        return PC::StashDropOf(from, to, list, stash).kind;
    };
    // A carried item onto the stash list, a row of it or between them: put away.
    CHECK_MESSAGE((PC::StashDropOf(box, stashed, PC::InventoryList::Search, stash) == PC::StashDrop{PC::StashDropKind::PutAway, box, stashed}),
                  "[pvp-i4u-stash-drop] onto a stashed row");
    CHECK_MESSAGE(kind(box, std::nullopt, PC::InventoryList::Search) == PC::StashDropKind::PutAway, "[pvp-i4u-stash-drop] between the stash's rows");
    CHECK_MESSAGE(kind(head, std::nullopt, PC::InventoryList::Search) == PC::StashDropKind::Nothing, "[pvp-i4u-stash-drop] a head drags nothing");
    // A stashed item onto a carried slot (the character's, a container's, free or not: the save says): taken out into it.
    CHECK_MESSAGE((PC::StashDropOf(stashed, free, PC::InventoryList::Own, stash) == PC::StashDrop{PC::StashDropKind::TakeOut, stashed, free}),
                  "[pvp-i4u-stash-drop] a stashed item onto a free slot");
    CHECK_MESSAGE(kind(stashed, packSlot, PC::InventoryList::Worn) == PC::StashDropKind::TakeOut, "[pvp-i4u-stash-drop] into the pack");
    CHECK_MESSAGE(kind(stashed, box, PC::InventoryList::Own) == PC::StashDropKind::TakeOut, "[pvp-i4u-stash-drop] a taken slot: the save refuses it");
    CHECK_MESSAGE(kind(stashed, head, PC::InventoryList::Worn) == PC::StashDropKind::Nothing, "[pvp-i4u-stash-drop] a head is no slot");
    CHECK_MESSAGE(kind(stashed, stashed, PC::InventoryList::Search) == PC::StashDropKind::Nothing, "[pvp-i4u-stash-drop] back onto the stash");
    CHECK_MESSAGE(kind(stashed, std::nullopt, PC::InventoryList::Own) == PC::StashDropKind::Nothing, "[pvp-i4u-stash-drop] between rows");
    // A carried item onto another carried slot: moved there; its own slot, a head, between rows or off the lists: nothing.
    CHECK_MESSAGE((PC::StashDropOf(box, packSlot, PC::InventoryList::Worn, stash) == PC::StashDrop{PC::StashDropKind::Move, box, packSlot}),
                  "[pvp-i4u-stash-drop] moved into the pack");
    CHECK_MESSAGE(kind(box, free, PC::InventoryList::Own) == PC::StashDropKind::Move, "[pvp-i4u-stash-drop] to a pocket");
    CHECK_MESSAGE(kind(box, box, PC::InventoryList::Own) == PC::StashDropKind::Nothing, "[pvp-i4u-stash-drop] its own slot");
    CHECK_MESSAGE(kind(box, head, PC::InventoryList::Worn) == PC::StashDropKind::Nothing, "[pvp-i4u-stash-drop] a head");
    CHECK_MESSAGE(kind(box, std::nullopt, PC::InventoryList::Own) == PC::StashDropKind::Nothing, "[pvp-i4u-stash-drop] between rows");
    CHECK_MESSAGE(kind(box, std::nullopt, std::nullopt) == PC::StashDropKind::Nothing, "[pvp-i4u-stash-drop] off the lists: no ground here");
    CHECK_MESSAGE(kind(free, packSlot, PC::InventoryList::Worn) == PC::StashDropKind::Nothing, "a free slot drags nothing");
}

TEST_CASE("client: inventory: a split's count is 1 to the stack less one, half as the box opens; the slider's place maps to it and back") {
    CHECK_MESSAGE(!PC::SplitCountOf(std::nullopt), "[pvp-i4u-split-whole] no stack");
    CHECK_MESSAGE(!PC::SplitCountOf(1U), "[pvp-i4u-split-whole] one does not split");
    CHECK_MESSAGE((PC::SplitCountOf(2U) == PC::SplitCount{1, 1}), "[pvp-i4u-split-whole] two: one of them");
    const std::optional<PC::SplitCount> sixty = PC::SplitCountOf(60U);
    REQUIRE(sixty);
    CHECK_MESSAGE(sixty->maximum == 59U, "[pvp-i4u-split-whole] a part stays: " << sixty->maximum);
    CHECK_MESSAGE(sixty->initial == 30U, "[pvp-i4u-split-whole] half");
    CHECK_MESSAGE(PC::CountAt(*sixty, 0.0) == 1U, "[pvp-i4u-split-count] the left end");
    CHECK_MESSAGE(PC::CountAt(*sixty, 1.0) == 59U, "[pvp-i4u-split-count] the right end");
    CHECK_MESSAGE(PC::CountAt(*sixty, 2.0) == 59U, "[pvp-i4u-split-count] past it");
    for (std::uint32_t count = 1; count <= 59; ++count) {
        CHECK_MESSAGE(PC::CountAt(*sixty, PC::FractionOf(*sixty, count)) == count, "[pvp-i4u-split-count] round trip " << count);
    }
    CHECK_MESSAGE(PC::CountAt(PC::SplitCount{1, 1}, 0.7) == 1U, "[pvp-i4u-split-count] one choice");
}

TEST_CASE("client: inventory: the page's lists by their binding; a window point on the design canvas, as the layout fits it") {
    CHECK(PC::InventoryListOf("inv_own") == PC::InventoryList::Own);
    CHECK(PC::InventoryListOf("inv_worn") == PC::InventoryList::Worn);
    CHECK(PC::InventoryListOf("inv_search") == PC::InventoryList::Search);
    CHECK(!PC::InventoryListOf("carried"));
    PC::InventorySnapshot inventory;
    inventory.own = PC::InventoryRegionSnapshot{1, std::nullopt, {}};
    inventory.worn = {PC::InventoryRegionSnapshot{77, std::nullopt, {}}, PC::InventoryRegionSnapshot{78, std::nullopt, {}}};
    CHECK(PC::RegionsIn(inventory, PC::InventoryList::Own).size() == 1U);
    CHECK(PC::RegionsIn(inventory, PC::InventoryList::Worn).size() == 2U);
    CHECK(PC::RegionsIn(inventory, PC::InventoryList::Search).empty());
    CHECK(PC::RegionsIn(PC::InventorySnapshot{}, PC::InventoryList::Own).empty());
    // A 2560 x 1080 viewport (twice the logical pixels) shows the 1280 x 720 canvas at 1.5, 320 pixels in from the left.
    GYO::Engine::Ui::UiRootState state;
    state.viewport = {2560.0F, 1080.0F};
    state.scaleFactor = 2.0F;
    const GYO::Engine::Math::Vec2 corner = PC::CanvasPoint(state, {1280.0F, 720.0F}, {160.0F, 0.0F});
    CHECK_MESSAGE(corner.x == doctest::Approx(0.0), "[pvp-i4u-canvas-point] " << corner.x);
    CHECK_MESSAGE(corner.y == doctest::Approx(0.0), "[pvp-i4u-canvas-point] " << corner.y);
    const GYO::Engine::Math::Vec2 middle = PC::CanvasPoint(state, {1280.0F, 720.0F}, {640.0F, 270.0F});
    CHECK_MESSAGE(middle.x == doctest::Approx(640.0), "[pvp-i4u-canvas-point] " << middle.x);
    CHECK_MESSAGE(middle.y == doctest::Approx(360.0), "[pvp-i4u-canvas-point] " << middle.y);
}
