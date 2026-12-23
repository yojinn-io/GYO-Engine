// The inventory page's data (client/InventoryView.hpp; inventory-i4-ui declaration 4.2, 4.4, 4.6): its columns read the
// tree, a slot by its slot.<name> line; the search's progress and the tick it is read at; what a result says. The page
// in a running Client: ClientTests.cpp.
#include <doctest/doctest.h>

#include "WorldTestSupport.hpp"

#include "object_fps_pvp/client/InventoryView.hpp"

#include "engine/ui/UiDocumentCodec.hpp"

#include <algorithm>
#include <array>
#include <fstream>
#include <functional>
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

std::string ShippedText(const std::string& path) {
    std::ifstream file(std::string(PVP_CONTENT_ROOT) + "/" + path, std::ios::binary);
    REQUIRE(file);
    std::stringstream text;
    text << file.rdbuf();
    return text.str();
}

present::InventoryLayout ShippedLayout() {
    std::string error;
    auto settings = present::ParseInventorySettings(ShippedText("ui/inventory.json"), error);
    REQUIRE_MESSAGE(settings.has_value(), error);
    REQUIRE(settings->layout.has_value());
    return *settings->layout;
}

// The shipped character's slots, each free (holder 1), and the rules they are played by.
PC::InventoryRegionSnapshot ShippedOwn() {
    PC::InventoryRegionSnapshot own{1, std::nullopt, {}};
    for (const auto& slot : object_fps_pvp::test::ShippedContent()->character->equipmentSlots) {
        own.slots.push_back({1, static_cast<std::uint32_t>(own.slots.size() + 1), slot.name, std::nullopt});
    }
    return own;
}
PW::GameRules ShippedRules() { return PW::GameRulesOf(*object_fps_pvp::test::ShippedContent(), PW::RuleTables{}, 0); }

// A holder of this many slots, an item in each (ids from 100).
PC::InventoryRegionSnapshot Filled(const GYO::Kernel::EntityId holder, const std::uint32_t slots) {
    PC::InventoryRegionSnapshot region{holder, std::nullopt, {}};
    for (std::uint32_t slot = 1; slot <= slots; ++slot) region.slots.push_back({holder, slot, "", Item(99 + slot, "釘", slot)});
    return region;
}

double Number(const GYO::Engine::Ui::UiListItem& item, const std::string& name) {
    const auto found = item.fields.find(name);
    REQUIRE(found != item.fields.end());
    return std::get<double>(found->second);
}

} // namespace

TEST_CASE("client: inventory: the cells: each slot in its list and at its place, read as its slot line and its item; none without a layout") {
    const present::UiLines lines = ShippedLines();
    PC::InventorySnapshot inventory;
    inventory.own = PC::InventoryRegionSnapshot{1, std::nullopt,
                                                {{1, 1, "primary", Item(10, "ネイラー", std::nullopt, 12)}, {1, 3, "pocket_1", Item(11, "釘", 40, 0, true)},
                                                 {1, 7, "backpack", Item(12, "バックパック", std::nullopt)}, {1, 8, "pocket_5", std::nullopt}}};
    inventory.worn = {PC::InventoryRegionSnapshot{12, Item(12, "バックパック", std::nullopt), {{12, 1, "pack_1", std::nullopt}, {12, 2, "armor_9", std::nullopt}}}};
    PC::InventoryPageState page;
    page.selected = PC::InventoryRow{1, 1, Item(10, "ネイラー", std::nullopt, 12)};
    const PC::InventoryCells cells = PC::CellsOf(inventory, lines, ShippedLayout(), page);
    const auto& weapon = cells.Of(PC::InventoryList::Weapon);
    REQUIRE(weapon.rows.size() == 1U);
    CHECK_MESSAGE(Field(weapon.list.items[0], "label") == "武器 1", "[pvp-i4u-slot-line] " << Field(weapon.list.items[0], "label"));
    CHECK_MESSAGE(Field(weapon.list.items[0], "item") == "ネイラー（12）", "[pvp-i4u-binding-tree]");
    CHECK_MESSAGE((Field(weapon.list.items[0], "name") == "ネイラー" && Field(weapon.list.items[0], "count") == "12"), "[pvp-invui-cell-name-count]");
    CHECK_MESSAGE(Field(weapon.list.items[0], "key") == "1", "[pvp-invui-cell-name-count] the number key of its slot");
    CHECK_MESSAGE(Flag(weapon.list.items[0], "selected"), "[pvp-invui-selected]");
    CHECK_MESSAGE(!Flag(weapon.list.items[0], "waiting"), "[pvp-i4u-waiting]");
    // The pockets by the order of the slots, the backpack's place not theirs.
    const auto& pocket = cells.Of(PC::InventoryList::Pocket);
    REQUIRE(pocket.rows.size() == 2U);
    CHECK_MESSAGE(Field(pocket.list.items[0], "item") == "釘 ×40", "[pvp-i4u-binding-tree]");
    CHECK_MESSAGE(Field(pocket.list.items[0], "count") == "40", "[pvp-invui-cell-name-count]");
    CHECK_MESSAGE((Flag(pocket.list.items[0], "waiting") && !Flag(pocket.list.items[0], "selected")), "[pvp-i4u-waiting] its request's result not come");
    CHECK_MESSAGE((Number(pocket.list.items[1], "x") == 128.0 && Number(pocket.list.items[1], "y") == 0.0), "[pvp-invui-grid]");
    CHECK_MESSAGE((Field(pocket.list.items[1], "item").empty() && !Flag(pocket.list.items[1], "filled")), "[pvp-i4u-binding-tree] a free pocket");
    CHECK_MESSAGE(Field(pocket.list.items[1], "count").empty(), "[pvp-invui-cell-name-count] no count in a free pocket");
    CHECK((pocket.rows[0] == PC::InventoryRow{1, 3, Item(11, "釘", 40, 0, true)}));
    CHECK(cells.Of(PC::InventoryList::Gear).rows.size() == 1U);
    const auto& pack = cells.Of(PC::InventoryList::Pack);
    REQUIRE(pack.rows.size() == 2U);
    CHECK_MESSAGE(Field(pack.list.items[0], "label") == "バッグ 1", "[pvp-i4u-slot-line]");
    CHECK_MESSAGE(Field(pack.list.items[1], "label").empty(), "[pvp-i4u-slot-line] a slot the file does not name shows no label");
    // While something is opened the gear stands elsewhere.
    const present::InventoryLayout layout = ShippedLayout();
    const present::SlotPlace& gear = *layout.PlaceOf("backpack");
    using Look = present::InventoryLook;
    REQUIRE((gear.place.In(Look::Worn) != gear.place.In(Look::Searched) && gear.place.In(Look::Searched) != gear.place.In(Look::Stash)));
    const auto gearAt = [&](const PC::InventoryCells& of) {
        const GYO::Engine::Ui::UiListItem& item = of.Of(PC::InventoryList::Gear).list.items[0];
        return std::array<float, 2>{static_cast<float>(Number(item, "x")), static_cast<float>(Number(item, "y"))};
    };
    CHECK_MESSAGE(gearAt(cells) == gear.place.In(Look::Worn), "[pvp-invui-at-opened]");
    inventory.searched = {Filled(5, 1)};
    CHECK_MESSAGE(gearAt(PC::CellsOf(inventory, lines, layout, page)) == gear.place.In(Look::Searched), "[pvp-invui-at-opened]");
    inventory.stash = true;
    CHECK_MESSAGE(gearAt(PC::CellsOf(inventory, lines, layout, page)) == gear.place.In(Look::Stash), "[pvp-invui-at-opened]");
    inventory.stash = false;
    for (const auto& list : PC::CellsOf(inventory, lines, std::nullopt, page).lists) CHECK(list.rows.empty());
    // More pockets than their grid has cells (the load warns of it): those past it have no cell.
    inventory.own = Filled(1, 7);
    CHECK_MESSAGE(PC::CellsOf(inventory, lines, ShippedLayout(), page).Of(PC::InventoryList::Pocket).rows.size() == 6U, "[pvp-invui-grid]");
}

TEST_CASE("client: inventory: a list of more slots than its page turns: each slot is on one page, a page past the last is the last") {
    const present::UiLines lines = ShippedLines();
    PC::InventorySnapshot inventory;
    inventory.own = ShippedOwn();
    // A corpse with a full pack: 27 slots, as two holders.
    inventory.searched = {Filled(5, 9), Filled(6, 18)};
    const auto opened = [&](const std::uint32_t page) {
        return PC::CellsOf(inventory, lines, ShippedLayout(), PC::InventoryPageState{0, page, std::nullopt}).Of(PC::InventoryList::Opened);
    };
    CHECK_MESSAGE((opened(0).pages == 1U && opened(0).rows.size() == 27U), "[pvp-stash-page] all on one page: " << opened(0).rows.size());
    // Two packs' more.
    inventory.searched = {Filled(5, 15), Filled(6, 18)};
    CHECK_MESSAGE((opened(0).pages == 2U && opened(0).rows.size() == 30U), "[pvp-invui-pages] " << opened(0).rows.size());
    REQUIRE_MESSAGE(opened(1).rows.size() == 3U, "[pvp-invui-pages]");
    CHECK_MESSAGE((opened(1).rows[0].holder == 6 && opened(1).rows[0].slot == 16U), "[pvp-invui-pages] the 31st");
    CHECK_MESSAGE((Number(opened(1).list.items[0], "x") == 0.0 && Number(opened(1).list.items[0], "y") == 0.0), "[pvp-invui-pages] from the first cell");
    CHECK_MESSAGE((opened(9).page == 1U && opened(9).rows == opened(1).rows), "[pvp-invui-pages] past the last");
    inventory.searched = {Filled(5, 30)};
    CHECK_MESSAGE(opened(0).pages == 1U, "[pvp-invui-pages] one page exactly full");
    inventory.searched = {Filled(5, 0)};
    CHECK_MESSAGE((opened(0).pages == 1U && opened(0).rows.empty()), "[pvp-invui-pages] nothing: still a page");
    // The stash: its page filled with free cells, each at its place; the holders searched above have only their own.
    inventory.stash = true;
    for (const std::uint32_t count : {0U, 30U, 34U}) {
        CAPTURE(count);
        inventory.searched = {Filled(5, count)};
        const PC::InventoryCells::List last = opened(9);
        CHECK_MESSAGE((last.pages == (count > 30U ? 2U : 1U) && last.rows.size() == 30U), "[pvp-stash-grid] " << last.rows.size());
        const std::uint32_t held = count - last.page * 30U;
        for (std::uint32_t i = 0; i < last.rows.size(); ++i) {
            CHECK_MESSAGE((last.rows[i].item.has_value() == (i < held) && Flag(last.list.items[i], "filled") == (i < held)), "[pvp-stash-grid] " << i);
            CHECK_MESSAGE((Number(last.list.items[i], "x") == 128.0 * (i % 6) && Number(last.list.items[i], "y") == 128.0 * (i / 6)), "[pvp-stash-grid] " << i);
        }
    }
}

// J5: the shipped canvas and settings together.
TEST_CASE("client: inventory: the shipped page: every slot of the character and a pack has a cell, inside its list and its panel, none over another") {
    namespace Ui = GYO::Engine::Ui;
    const auto parsed = Ui::UiDocumentCodec::Parse(ShippedText("ui/pvp_inventory.json"));
    REQUIRE(parsed.has_value());
    REQUIRE(parsed->canvases.size() == 1U);
    // On a screen that is not 16:9 the canvas leaves strips beside it: its backdrop covers them, no game shows through.
    const auto backdrop = parsed->colors.find(parsed->canvases[0].backdropColor);
    REQUIRE(backdrop != parsed->colors.end());
    CHECK_MESSAGE(backdrop->second.alpha == 1.0F, "[pvp-invui-whole-screen]");
    CHECK_MESSAGE(PC::SlotPlaceProblems(*object_fps_pvp::test::ShippedContent(), ShippedLayout()).empty(), "[pvp-invui-place-left-out]");
    struct Box {
        double x, y, w, h;
        [[nodiscard]] bool In(const Box& o) const { return x >= o.x && y >= o.y && x + w <= o.x + o.w && y + h <= o.y + o.h; }
        [[nodiscard]] bool Over(const Box& o) const { return x < o.x + o.w && o.x < x + w && y < o.y + o.h && o.y < y + h; }
    };
    const auto boxOf = [](const Ui::UiElement& e) { return Box{e.rect.position.x, e.rect.position.y, e.rect.sizeDelta.x, e.rect.sizeDelta.y}; };
    std::vector<Box> panels;
    std::vector<const Ui::UiElement*> lists;
    for (const Ui::UiElement& element : parsed->canvases[0].children) {
        if (element.id == "inv_left" || element.id == "inv_right") panels.push_back(boxOf(element));
        if (element.type == Ui::UiElementType::FixedStepList) lists.push_back(&element);
    }
    REQUIRE((panels.size() == 2U && lists.size() == PC::kInventoryLists));
    PC::InventorySnapshot inventory;
    inventory.own = ShippedOwn();
    inventory.worn = {Filled(12, 18)};
    for (const present::InventoryLook look : {present::InventoryLook::Worn, present::InventoryLook::Searched, present::InventoryLook::Stash}) {
        const bool stash = look == present::InventoryLook::Stash;
        const bool opened = look != present::InventoryLook::Worn;
        CAPTURE(static_cast<int>(look));
        if (opened) inventory.searched = {Filled(5, 30)};
        inventory.stash = stash;
        const PC::InventoryCells cells = PC::CellsOf(inventory, ShippedLines(), ShippedLayout(), {});
        std::vector<Box> all;
        for (const Ui::UiElement* list : lists) {
            CAPTURE(list->id);
            const auto which = PC::InventoryListOf(list->binding);
            REQUIRE(which.has_value());
            // At the stash the page does not show the weapons' (inv_weapon_shown; the user's 2026-12-23).
            const bool weapons = list->visible && list->visible->id == "inv_weapon_shown";
            CHECK_MESSAGE(weapons == (*which == PC::InventoryList::Weapon), "[pvp-stash-no-weapons]");
            if (weapons && stash) continue;
            REQUIRE(list->itemTemplate.size() == 1U);
            CHECK_MESSAGE(cells.Of(*which).rows.size() <= list->maxItems, "[pvp-invui-canvas] the canvas shows them all");
            const present::InventoryLayout layout = ShippedLayout();
            if (*which == PC::InventoryList::Pocket) CHECK_MESSAGE(present::PageSize(layout.pocket) <= list->maxItems, "[pvp-invui-canvas] a full page");
            if (*which == PC::InventoryList::Pack) CHECK_MESSAGE(present::PageSize(layout.pack) <= list->maxItems, "[pvp-invui-canvas] a full page");
            if (*which == PC::InventoryList::Opened) CHECK_MESSAGE(present::PageSize(layout.opened) <= list->maxItems, "[pvp-invui-canvas] a full page");
            Box area = boxOf(*list);
            const auto& x = list->rect.positionSources[0];
            for (std::size_t i = 0; x && i < present::kMovedElements.size(); ++i) {
                if (x->id != "inv_at_" + std::string(present::kMovedElements[i]) + "_x") continue;
                area.x = cells.elements->at(i)[0];
                area.y = cells.elements->at(i)[1];
            }
            const Box cell = boxOf(list->itemTemplate[0]);
            for (const Ui::UiListItem& item : cells.Of(*which).list.items) {
                const Box box{area.x + Number(item, "x"), area.y + Number(item, "y"), cell.w, cell.h};
                CHECK_MESSAGE(box.In(area), "[pvp-invui-canvas] in its list");
                // Something opened: it alone on the right, all that is carried on the left (the user's 2026-12-23).
                const bool right = opened ? *which == PC::InventoryList::Opened : *which == PC::InventoryList::Pocket || *which == PC::InventoryList::Pack;
                CHECK_MESSAGE(box.In(panels[right ? 1 : 0]), "[pvp-stash-sides] in its panel");
                for (const Box& other : all) CHECK_MESSAGE(!box.Over(other), "[pvp-invui-canvas] over none");
                all.push_back(box);
            }
        }
        CHECK_MESSAGE(all.size() == inventory.own->slots.size() - (stash ? 2U : 0U) + 18U + (opened ? 30U : 0U), "[pvp-invui-canvas] " << all.size());
    }
}

// J4.
TEST_CASE("client: inventory: 装備 takes the first free slot whose item can be held and that takes it; all taken: none; not offered for what no such slot takes") {
    const PW::GameRules rules = ShippedRules();
    PC::InventorySnapshot inventory;
    inventory.own = ShippedOwn();
    const auto gun = [](const GYO::Kernel::EntityId id) { return PC::InventoryItemSnapshot{id, "nailer_v2", "ネイラー", std::nullopt, 12, false}; };
    auto& slots = inventory.own->slots;
    slots[2].item = gun(41);
    const PC::InventoryRow pocketed{1, 3, gun(41)};
    CHECK_MESSAGE((PC::EquipOf(rules, inventory, pocketed) == PC::InventoryEquip{true, PC::InventoryRow{1, 1, std::nullopt}}), "[pvp-invui-equip] primary, not the free pockets");
    inventory.stash = true;
    CHECK_MESSAGE(PC::EquipOf(rules, inventory, pocketed) == PC::InventoryEquip{}, "[pvp-stash-no-equip] the stash page shows no weapon slot");
    inventory.stash = false;
    slots[0].item = gun(40);
    const PC::InventoryEquip second = PC::EquipOf(rules, inventory, pocketed);
    CHECK_MESSAGE((second == PC::InventoryEquip{true, PC::InventoryRow{1, 2, std::nullopt}}), "[pvp-weapon-slots-alike] the other weapon slot");
    slots[1].item = gun(42);
    CHECK_MESSAGE((PC::EquipOf(rules, inventory, pocketed) == PC::InventoryEquip{true, std::nullopt}), "[pvp-invui-equip-full] all taken: offered, to none");
    CHECK_MESSAGE(PC::EquipOf(rules, inventory, PC::InventoryRow{1, 1, gun(40)}) == PC::InventoryEquip{}, "[pvp-invui-equip] in its slot already");
    PC::InventoryItemSnapshot nails{43, "nail_ammo", "釘", 60U, 0, false};
    CHECK_MESSAGE(PC::EquipOf(rules, inventory, PC::InventoryRow{1, 4, nails}) == PC::InventoryEquip{}, "[pvp-invui-equip] a box is not held");
    CHECK_MESSAGE(PC::EquipOf(rules, inventory, std::nullopt) == PC::InventoryEquip{}, "nothing selected");
    inventory.own.reset();
    CHECK_MESSAGE(PC::EquipOf(rules, inventory, pocketed) == PC::InventoryEquip{}, "[pvp-invui-equip] no character of one's own");
}

TEST_CASE("client: inventory: the item of a row is followed to the slot it went to; gone, or a stashed one of another kind there, none") {
    PC::InventorySnapshot inventory;
    inventory.own = ShippedOwn();
    inventory.worn = {Filled(12, 2)};
    const PC::InventoryRow was{1, 3, inventory.worn[0].slots[1].item};
    const auto now = PC::RowNow(inventory, was);
    REQUIRE_MESSAGE(now.has_value(), "[pvp-invui-follow]");
    CHECK_MESSAGE((now->holder == 12 && now->slot == 2U), "[pvp-invui-follow] by its id");
    CHECK_MESSAGE(!PC::RowNow(inventory, PC::InventoryRow{1, 3, Item(999, "釘", 1)}), "[pvp-invui-follow] gone");
    // A stashed item (no id) is its place and its kind.
    PC::InventoryItemSnapshot stashed{0, "nail_ammo", "釘", 30U, 0, false};
    inventory.searched = {PC::InventoryRegionSnapshot{5, std::nullopt, {{5, 1, "", stashed}}}};
    CHECK(PC::RowNow(inventory, PC::InventoryRow{5, 1, stashed}).has_value());
    PC::InventoryItemSnapshot other = stashed;
    other.item = "nailer_v2";
    CHECK_MESSAGE(!PC::RowNow(inventory, PC::InventoryRow{5, 1, other}), "[pvp-invui-follow] another item there now");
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

TEST_CASE("client: inventory: of the results come in one frame the refused one is said, whatever came after it") {
    const PW::ItemRequestResult refused{0, 1, PW::ItemRefusal::WrongKind, 0};
    const std::vector<PW::ItemRequestResult> recent{{0, 0, PW::ItemRefusal::Gone, 0}, refused, {0, 2, std::nullopt, 0}};
    CHECK_MESSAGE(PC::LastRefused(recent) == refused, "[pvp-stash-refused-said]");
    CHECK_MESSAGE(!PC::LastRefused(std::span(recent).last(1)), "[pvp-stash-refused-said] none refused");
}

TEST_CASE("client: inventory: each refusal says its refusal.item line of the shipped file; part of a stack left says item.left") {
    const std::vector<std::pair<PW::ItemRefusal, std::string>> said = {
        {PW::ItemRefusal::NoPlayer, "refusal.item.no_player"},       {PW::ItemRefusal::NotPlaying, "refusal.item.not_playing"},
        {PW::ItemRefusal::NotAlive, "refusal.item.not_alive"},       {PW::ItemRefusal::Gone, "refusal.item.gone"},
        {PW::ItemRefusal::OutOfReach, "refusal.item.out_of_reach"},  {PW::ItemRefusal::NoSuchSlot, "refusal.item.no_such_slot"},
        {PW::ItemRefusal::WrongKind, "refusal.item.wrong_kind"},     {PW::ItemRefusal::Cycle, "refusal.item.cycle"},
        {PW::ItemRefusal::TooDeep, "refusal.item.too_deep"},         {PW::ItemRefusal::SlotTaken, "refusal.item.slot_taken"},
        {PW::ItemRefusal::BadCount, "refusal.item.bad_count"},       {PW::ItemRefusal::NotRevealed, "refusal.item.not_revealed"},
        {PW::ItemRefusal::WornFromSave, "refusal.item.worn_from_save"},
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

namespace {

// Where the shipped layout puts an element in a look.
std::array<float, 2> PlaceIn(const std::string_view name, const present::InventoryLook look) {
    const auto found = std::find(present::kMovedElements.begin(), present::kMovedElements.end(), name);
    REQUIRE(found != present::kMovedElements.end());
    return ShippedLayout().elements[static_cast<std::size_t>(found - present::kMovedElements.begin())].In(look);
}

} // namespace

TEST_CASE("client: inventory: the shipped page: a list's title, rule and pager go where it goes, as far from it in every look") {
    using Look = present::InventoryLook;
    const std::array<std::pair<std::string_view, std::string_view>, 4> pairs{{{"pocket_label", "pocket"}, {"pack_label", "pack"}, {"pack_rule", "pack"}, {"pack_pager", "pack"}}};
    for (const auto& [name, list] : pairs) {
        CAPTURE(name);
        const auto from = [&](const Look look) {
            return std::array<float, 2>{PlaceIn(name, look)[0] - PlaceIn(list, look)[0], PlaceIn(name, look)[1] - PlaceIn(list, look)[1]};
        };
        for (const Look look : {Look::Searched, Look::Stash}) CHECK_MESSAGE(from(look) == from(Look::Worn), "[pvp-stash-elements]");
    }
}

TEST_CASE("client: inventory: the page's bindings: no pack worn, the search's column only while searching, its progress while something is left") {
    const present::UiLines lines = ShippedLines();
    PC::InventorySnapshot inventory;
    inventory.own = PC::InventoryRegionSnapshot{1, std::nullopt, {{1, 1, "primary", std::nullopt}}};
    // 1 s a step of 1/60 s, 0.5 s a search: 30 steps an item.
    constexpr std::uint64_t kStep = 16'666'667;
    const auto bindingsAt = [&](const double t) { return PC::InventoryBindings(inventory, PC::CellsOf(inventory, lines, ShippedLayout(), {}), lines, kStep, 0.5, t); };
    GYO::Engine::Ui::UiBindings bindings = bindingsAt(100.0);
    CHECK_MESSAGE(*bindings.Find("inv_page") == GYO::Engine::Ui::UiBindingValue{std::string("worn")}, "[pvp-invui-left-page]");
    CHECK_MESSAGE(*bindings.Find("inv_opened_title") == GYO::Engine::Ui::UiBindingValue{std::string()}, "[pvp-invui-opened-title] nothing opened");
    CHECK_MESSAGE(*bindings.Find("inv_worn_shown") == GYO::Engine::Ui::UiBindingValue{true}, "[pvp-invui-left-page]");
    CHECK_MESSAGE(*bindings.Find("inv_no_pack") == GYO::Engine::Ui::UiBindingValue{true}, "[pvp-i4u-binding-tree] no pack worn");
    CHECK_MESSAGE(*bindings.Find("inv_opened_shown") == GYO::Engine::Ui::UiBindingValue{false}, "[pvp-i4u-search-column] not searching");
    inventory.searching = PW::Searching{5, 130};
    inventory.searched = {PC::InventoryRegionSnapshot{5, Item(5, "バックパック", std::nullopt), {{5, 1, "pack_1", Item(6, "釘", 20)}}}};
    bindings = bindingsAt(115.0);
    CHECK_MESSAGE(*bindings.Find("inv_opened_shown") == GYO::Engine::Ui::UiBindingValue{true}, "[pvp-i4u-search-column]");
    CHECK_MESSAGE(*bindings.Find("inv_search_running") == GYO::Engine::Ui::UiBindingValue{true}, "[pvp-i4u-search-progress]");
    CHECK_MESSAGE(*bindings.Find("inv_search_percent") == GYO::Engine::Ui::UiBindingValue{std::int64_t{50}}, "[pvp-i4u-search-progress]");
    CHECK_MESSAGE(*bindings.Find("inv_page") == GYO::Engine::Ui::UiBindingValue{std::string("searched")}, "[pvp-invui-left-page]");
    CHECK_MESSAGE(*bindings.Find("inv_opened_title") == GYO::Engine::Ui::UiBindingValue{std::string("バックパック")}, "[pvp-invui-opened-title] the container searched");
    const std::array<float, 2> pocket = PlaceIn("pocket", present::InventoryLook::Searched);
    CHECK_MESSAGE(*bindings.Find("inv_at_pocket_x") == GYO::Engine::Ui::UiBindingValue{static_cast<double>(pocket[0])}, "[pvp-stash-elements]");
    CHECK_MESSAGE(*bindings.Find("inv_at_pocket_y") == GYO::Engine::Ui::UiBindingValue{static_cast<double>(pocket[1])}, "[pvp-stash-elements]");
    CHECK_MESSAGE(*bindings.Find("inv_worn_shown") == GYO::Engine::Ui::UiBindingValue{false}, "[pvp-invui-left-page]");
    CHECK_MESSAGE(*bindings.Find("inv_opened_paged") == GYO::Engine::Ui::UiBindingValue{false}, "[pvp-invui-pages]");
    CHECK_MESSAGE(*bindings.Find("inv_pack_paged") == GYO::Engine::Ui::UiBindingValue{false}, "[pvp-invui-pages]");
    CHECK_MESSAGE(*bindings.Find("inv_opened_page") == GYO::Engine::Ui::UiBindingValue{std::string("1 / 1")}, "[pvp-invui-pages]");
    CHECK_MESSAGE(*bindings.Find("inv_weapon_shown") == GYO::Engine::Ui::UiBindingValue{true}, "[pvp-stash-no-weapons] all that is carried while searching");
    inventory.stash = true;
    CHECK_MESSAGE(*bindingsAt(115.0).Find("inv_page") == GYO::Engine::Ui::UiBindingValue{std::string("stash")}, "[pvp-invui-left-page]");
    CHECK_MESSAGE(*bindingsAt(115.0).Find("inv_weapon_shown") == GYO::Engine::Ui::UiBindingValue{false}, "[pvp-stash-no-weapons]");
    CHECK_MESSAGE(*bindingsAt(115.0).Find("inv_placed") == GYO::Engine::Ui::UiBindingValue{true}, "[pvp-stash-pockets]");
    inventory.stash = false;
    // No layout (ui/inventory.json left out): what it would have placed does not show, rather than stand at the corner.
    const GYO::Engine::Ui::UiBindings bare = PC::InventoryBindings(inventory, PC::CellsOf(inventory, lines, std::nullopt, {}), lines, kStep, 0.5, 115.0);
    for (const char* shown : {"inv_weapon_shown", "inv_placed", "inv_no_pack"}) CHECK_MESSAGE(*bare.Find(shown) == GYO::Engine::Ui::UiBindingValue{false}, "[pvp-stash-elements] " << shown);
    inventory.searching.next = 0;
    bindings = bindingsAt(115.0);
    CHECK_MESSAGE(*bindings.Find("inv_search_running") == GYO::Engine::Ui::UiBindingValue{false}, "[pvp-i4u-search-progress] all revealed: no progress");
    CHECK_MESSAGE(*bindings.Find("inv_opened_shown") == GYO::Engine::Ui::UiBindingValue{true}, "[pvp-i4u-search-column] the column stays");
}

TEST_CASE("client: inventory: the shipped lines name every slot of the game; a slot not named is told") {
    CHECK_MESSAGE(PC::LeftOutSlotLines(*object_fps_pvp::test::ShippedContent(), ShippedLines()).empty(), "[pvp-i4u-slot-left-out] the shipped content");
    const std::vector<std::string> left = PC::LeftOutSlotLines(*object_fps_pvp::test::ShippedContent(), present::UiLines{});
    CHECK_MESSAGE(left.size() == 27U, "[pvp-i4u-slot-left-out] the character's 9 and the backpack's 18, each once: " << left.size());
    CHECK_MESSAGE(left.front() == "the line slot.primary (the slot's name does not show)", "[pvp-i4u-slot-left-out] " << left.front());
    // Of the places: the pockets that the grid has no cell for.
    present::InventoryLayout layout = ShippedLayout();
    layout.pocket.columns = 4;
    std::vector<std::string> unplaced = PC::SlotPlaceProblems(*object_fps_pvp::test::ShippedContent(), layout);
    REQUIRE_MESSAGE(unplaced.size() == 2U, "[pvp-invui-place-left-out] " << unplaced.size());
    CHECK_MESSAGE(unplaced.front() == "does not write a place for the slot pocket_5 (it does not show)", "[pvp-invui-place-left-out] " << unplaced.front());
    // A place misnamed: said by its name, though its slot still shows, among the pockets.
    layout = ShippedLayout();
    layout.pocket.columns = 7;
    layout.places.front().slot = "primry";
    unplaced = PC::SlotPlaceProblems(*object_fps_pvp::test::ShippedContent(), layout);
    REQUIRE_MESSAGE(unplaced.size() == 1U, "[pvp-invui-place-unknown] " << unplaced.size());
    CHECK_MESSAGE(unplaced.front() == "places primry, which is no slot of the character", "[pvp-invui-place-unknown] " << unplaced.front());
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
    CHECK_MESSAGE((PC::StashDropOf(box, stashed, PC::InventoryList::Opened, stash) == PC::StashDrop{PC::StashDropKind::PutAway, box, stashed}),
                  "[pvp-i4u-stash-drop] onto a stashed row");
    CHECK_MESSAGE(kind(box, std::nullopt, PC::InventoryList::Opened) == PC::StashDropKind::PutAway, "[pvp-i4u-stash-drop] between the stash's rows");
    CHECK_MESSAGE(kind(head, std::nullopt, PC::InventoryList::Opened) == PC::StashDropKind::Nothing, "[pvp-i4u-stash-drop] a head drags nothing");
    // A stashed item onto a carried slot (the character's, a container's, free or not: the save says): taken out into it.
    CHECK_MESSAGE((PC::StashDropOf(stashed, free, PC::InventoryList::Pocket, stash) == PC::StashDrop{PC::StashDropKind::TakeOut, stashed, free}),
                  "[pvp-i4u-stash-drop] a stashed item onto a free slot");
    CHECK_MESSAGE(kind(stashed, packSlot, PC::InventoryList::Pack) == PC::StashDropKind::TakeOut, "[pvp-i4u-stash-drop] into the pack");
    CHECK_MESSAGE(kind(stashed, box, PC::InventoryList::Pocket) == PC::StashDropKind::TakeOut, "[pvp-i4u-stash-drop] a taken slot: the save refuses it");
    CHECK_MESSAGE(kind(stashed, head, PC::InventoryList::Pack) == PC::StashDropKind::Nothing, "[pvp-i4u-stash-drop] a head is no slot");
    CHECK_MESSAGE(kind(stashed, stashed, PC::InventoryList::Opened) == PC::StashDropKind::Nothing, "[pvp-i4u-stash-drop] back onto the stash");
    CHECK_MESSAGE(kind(stashed, std::nullopt, PC::InventoryList::Pocket) == PC::StashDropKind::Nothing, "[pvp-i4u-stash-drop] between rows");
    // A carried item onto another carried slot: moved there; its own slot, a head, between rows or off the lists: nothing.
    CHECK_MESSAGE((PC::StashDropOf(box, packSlot, PC::InventoryList::Pack, stash) == PC::StashDrop{PC::StashDropKind::Move, box, packSlot}),
                  "[pvp-i4u-stash-drop] moved into the pack");
    CHECK_MESSAGE(kind(box, free, PC::InventoryList::Pocket) == PC::StashDropKind::Move, "[pvp-i4u-stash-drop] to a pocket");
    CHECK_MESSAGE(kind(box, box, PC::InventoryList::Pocket) == PC::StashDropKind::Nothing, "[pvp-i4u-stash-drop] its own slot");
    CHECK_MESSAGE(kind(box, head, PC::InventoryList::Pack) == PC::StashDropKind::Nothing, "[pvp-i4u-stash-drop] a head");
    CHECK_MESSAGE(kind(box, std::nullopt, PC::InventoryList::Pocket) == PC::StashDropKind::Nothing, "[pvp-i4u-stash-drop] between rows");
    CHECK_MESSAGE(kind(box, std::nullopt, std::nullopt) == PC::StashDropKind::Nothing, "[pvp-i4u-stash-drop] off the lists: no ground here");
    CHECK_MESSAGE(kind(free, packSlot, PC::InventoryList::Pack) == PC::StashDropKind::Nothing, "a free slot drags nothing");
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
    for (const PC::InventoryList list : {PC::InventoryList::Weapon, PC::InventoryList::Gear, PC::InventoryList::Pocket, PC::InventoryList::Pack, PC::InventoryList::Opened}) {
        CHECK(PC::InventoryListOf(PC::BindingOf(list)) == list);
    }
    CHECK(!PC::InventoryListOf("carried"));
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
