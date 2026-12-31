// The inventory page's data (client/InventoryView.hpp; inventory-i4-ui declaration 4.2, 4.4, 4.6): its columns read the
// tree, a slot by its slot.<name> line; the search's progress and the tick it is read at; what a result says. The page
// in a running Client: ClientTests.cpp.
#include <doctest/doctest.h>

#include "ShippedLines.hpp"
#include "WorldTestSupport.hpp"

#include "object_fps_pvp/client/InventoryView.hpp"

#include "engine/ui/UiDocumentCodec.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <functional>
#include <optional>
#include <span>
#include <sstream>
#include <string>
#include <vector>

namespace PC = object_fps_pvp::client;
namespace PW = object_fps_pvp::world;
namespace present = object_fps_pvp::present;
using object_fps_pvp::test::ShippedLines;

namespace {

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

// What a corpse of the players' kind and a chest say of themselves (world/Containers.hpp).
const PC::InventoryStandingSnapshot kCorpseStands{{PW::OwnName{"死体"}}, true};
const PC::InventoryStandingSnapshot kChestStands{{PW::NameId{"chest"}}, false};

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
    for (const auto& slot : object_fps_pvp::test::ShippedContent()->characters.Player().equipmentSlots) {
        own.slots.push_back({1, static_cast<std::uint32_t>(own.slots.size() + 1), slot.name, std::nullopt, slot});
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

// The page's inv_stage: its children are the panels and what stands on them.
const GYO::Engine::Ui::UiElement& StageOf(const GYO::Engine::Ui::UiDocument& page) {
    const auto& elements = page.canvases[0].children;
    const auto stage = std::ranges::find(elements, "inv_stage", &GYO::Engine::Ui::UiElement::id);
    REQUIRE(stage != elements.end());
    return *stage;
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
    for (const auto& list : PC::CellsOf(inventory, lines, std::nullopt, page).lists) CHECK(list.rows.empty());
    // More pockets than their grid has cells (the load warns of it): those past it have no cell.
    inventory.own = Filled(1, 7);
    CHECK_MESSAGE(PC::CellsOf(inventory, lines, ShippedLayout(), page).Of(PC::InventoryList::Pocket).rows.size() == 6U, "[pvp-invui-grid]");
}

TEST_CASE("client: inventory: a list of more slots than its page turns: each slot is on one page, a page past the last is the last") {
    const present::UiLines lines = ShippedLines();
    PC::InventorySnapshot inventory;
    inventory.own = ShippedOwn();
    // Two holders, 27 slots.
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

// The user's test of 2026-12-23 (pvp-pack-rules declaration 8): a corpse's weapons, pockets, pack and what is in it apart.
TEST_CASE("client: inventory: a corpse's slots stand in parts of their own: its weapons, what it wears, its pockets, and what is in the pack it wears, which alone turns") {
    const present::InventoryLayout layout = ShippedLayout();
    PC::InventorySnapshot inventory;
    inventory.own = ShippedOwn();
    inventory.searched = {ShippedOwn(), Filled(6, 20)};
    inventory.searched[0].standing = kCorpseStands;
    for (PC::InventorySlotSnapshot& slot : inventory.searched[0].slots) slot.holder = 5;
    const auto opened = [&](const std::uint32_t page) {
        return PC::CellsOf(inventory, ShippedLines(), layout, PC::InventoryPageState{0, page, std::nullopt}).Of(PC::InventoryList::Opened);
    };
    const PC::InventoryCells::List first = opened(0);
    REQUIRE_MESSAGE((first.pages == 2U && first.rows.size() == 10U + 18U), "[pvp-corpse-parts]");
    std::uint32_t pocket = 0;
    for (std::size_t i = 0; i < first.rows.size(); ++i) {
        CAPTURE(i);
        const std::array<double, 2> at{Number(first.list.items[i], "x"), Number(first.list.items[i], "y")};
        const auto is = [&](const std::array<float, 2> origin, const std::array<float, 2> in) { return at == std::array<double, 2>{origin[0] + in[0], origin[1] + in[1]}; };
        if (i >= 10U) {
            CHECK_MESSAGE((first.rows[i].holder == 6 && is(layout.corpse.pack, present::PlaceIn(layout.pack, static_cast<std::uint32_t>(i - 10)))), "[pvp-corpse-parts] in the pack");
        } else if (const present::SlotPlace* place = layout.PlaceOf(inventory.searched[0].slots[i].name)) {
            CHECK_MESSAGE(is({}, place->atCorpse), "[pvp-corpse-parts] a place of its own");
        } else {
            CHECK_MESSAGE(is(layout.corpse.pocket, present::PlaceIn(layout.pocket, pocket++)), "[pvp-corpse-parts] a pocket");
        }
    }
    CHECK_MESSAGE(pocket == 6U, "[pvp-corpse-parts]");
    CHECK_MESSAGE((opened(1).rows.size() == 10U + 2U && opened(1).rows[10].slot == 19U), "[pvp-corpse-parts] its own slots on every page");
}

// J5: the shipped canvas and settings together.
TEST_CASE("client: inventory: the shipped page: every slot of the character and a pack has a cell, inside its list and its panel, none over another") {
    namespace Ui = GYO::Engine::Ui;
    const auto parsed = Ui::UiDocumentCodec::Parse(ShippedText("ui/pvp_inventory.json"));
    REQUIRE(parsed.has_value());
    REQUIRE(parsed->canvases.size() == 1U);
    // The elements cover a window of any shape; were a part left bare, the backdrop covers it: no game shows through.
    const auto backdrop = parsed->colors.find(parsed->canvases[0].backdropColor);
    REQUIRE(backdrop != parsed->colors.end());
    CHECK_MESSAGE(backdrop->second.alpha == 1.0F, "[pvp-invui-whole-screen]");
    CHECK_MESSAGE(PC::SlotPlaceProblems(*object_fps_pvp::test::ContentAsShipped(), ShippedLayout()).empty(), "[pvp-invui-place-left-out]");
    struct Box {
        double x, y, w, h;
        [[nodiscard]] bool In(const Box& o) const { return x >= o.x && y >= o.y && x + w <= o.x + o.w && y + h <= o.y + o.h; }
        [[nodiscard]] bool Over(const Box& o) const { return x < o.x + o.w && o.x < x + w && y < o.y + o.h && o.y < y + h; }
    };
    // In what it stands in, the canvas at the design's own shape; of what stands on the stage only the panels stretch.
    const Ui::UiElement& page = StageOf(*parsed);
    const double stageHeight = parsed->designCanvas.size.y * (page.rect.anchorMax.y - page.rect.anchorMin.y) + page.rect.sizeDelta.y;
    const auto boxOf = [stageHeight](const Ui::UiElement& e) {
        const double stretched = (e.rect.anchorMax.y - e.rect.anchorMin.y) * stageHeight;
        return Box{e.rect.position.x, e.rect.position.y, e.rect.sizeDelta.x, e.rect.sizeDelta.y + stretched};
    };
    const auto& stage = page.children;
    const auto bar = std::ranges::find(stage, "inv_search_bar_list", &Ui::UiElement::id);
    REQUIRE((bar != stage.end() && bar->itemTemplate.size() == 1U && bar->maxItems == 100U));
    CHECK_MESSAGE((bar->itemStep.x == bar->itemTemplate[0].rect.sizeDelta.x && 100.0F * bar->itemStep.x == bar->rect.sizeDelta.x),
                  "[pvp-open-bar] a hundred parts side by side fill it");
    std::vector<Box> panels;
    std::vector<const Ui::UiElement*> lists;
    std::vector<const Ui::UiElement*> carried;  // of the lists, those of the carried part
    // What stands still beside the cells: that of the carried part (from its top left), and a corpse's titles.
    std::vector<Box> still;
    std::vector<Box> titles;
    for (const Ui::UiElement& element : stage) {
        if (element.id == "inv_left" || element.id == "inv_right") panels.push_back(boxOf(element));
        // The lists of cells (the search's bar is one of parts).
        if (element.type == Ui::UiElementType::FixedStepList && PC::InventoryListOf(element.binding)) lists.push_back(&element);
        for (const Ui::UiElement& child : element.children) {
            if (element.id == "inv_corpse") titles.push_back({boxOf(element).x + boxOf(child).x, boxOf(element).y + boxOf(child).y, boxOf(child).w, boxOf(child).h});
        }
        if (element.id != "inv_carried") continue;
        for (const Ui::UiElement& child : element.children) {
            if (child.id == "inv_wear_label" || child.id == "inv_detail_edge" || child.id == "inv_pack_rule" || child.id == "inv_pack_label" ||
                child.id == "inv_quick_title") {
                still.push_back(boxOf(child));
            }
            if (child.type == Ui::UiElementType::FixedStepList) carried.push_back(&child);
        }
    }
    lists.insert(lists.end(), carried.begin(), carried.end());
    CHECK_MESSAGE(std::ranges::none_of(parsed->canvases[0].children, [](const Ui::UiElement& e) { return PC::InventoryListOf(e.binding).has_value(); }),
                  "[pvp-invui-canvas] no list of cells off the stage");
    // The window's list stands in the window (its own case, below).
    REQUIRE((panels.size() == 2U && lists.size() == PC::kInventoryLists - 1));
    REQUIRE((still.size() == 5U && titles.size() == 7U));
    PC::InventorySnapshot inventory;
    inventory.own = ShippedOwn();
    inventory.worn = {Filled(12, 18)};
    enum class On : std::uint8_t { Nothing, Ground, Corpse, Stash };
    std::optional<std::array<double, 2>> wearAt;
    for (const On on : {On::Nothing, On::Ground, On::Corpse, On::Stash}) {
        CAPTURE(static_cast<int>(on));
        const bool opened = on != On::Nothing;
        if (opened) inventory.searched = {Filled(5, 30)};
        const bool corpse = on == On::Corpse;
        if (corpse) {
            inventory.searched = {ShippedOwn(), Filled(6, 18)};
            inventory.searched[0].standing = kCorpseStands;
            for (PC::InventorySlotSnapshot& slot : inventory.searched[0].slots) slot.holder = 5;
        }
        inventory.stash = on == On::Stash;
        const PC::InventoryCells cells = PC::CellsOf(inventory, ShippedLines(), ShippedLayout(), {});
        std::vector<Box> all;
        for (const Ui::UiElement* list : lists) {
            CAPTURE(list->id);
            const auto which = PC::InventoryListOf(list->binding);
            REQUIRE(which.has_value());
            // Something opened, the page shows neither the weapons' nor the worn pack's (the user's 2026-12-23), nor the quick
            // slot's own.
            const bool equipment = list->visible && list->visible->id == "inv_worn_shown";
            CHECK_MESSAGE(equipment == (*which == PC::InventoryList::Weapon || *which == PC::InventoryList::Gear || *which == PC::InventoryList::Quick),
                          "[pvp-pack-stash-page]");
            if (equipment && opened) continue;
            REQUIRE(list->itemTemplate.size() == 1U);
            CHECK_MESSAGE(cells.Of(*which).rows.size() <= list->maxItems, "[pvp-invui-canvas] the canvas shows them all");
            const present::InventoryLayout layout = ShippedLayout();
            if (*which == PC::InventoryList::Pocket) CHECK_MESSAGE(present::PageSize(layout.pocket) <= list->maxItems, "[pvp-invui-canvas] a full page");
            if (*which == PC::InventoryList::Pack) CHECK_MESSAGE(present::PageSize(layout.pack) <= list->maxItems, "[pvp-invui-canvas] a full page");
            if (*which == PC::InventoryList::Opened) CHECK_MESSAGE(present::PageSize(layout.opened) <= list->maxItems, "[pvp-invui-canvas] a full page");
            const bool inPart = std::ranges::find(carried, list) != carried.end();
            CHECK_MESSAGE(inPart == (*which == PC::InventoryList::Pocket || *which == PC::InventoryList::Pack), "[pvp-pack-still]");
            Box area = boxOf(*list);
            if (inPart) {
                area.x += cells.carried->at(0);
                area.y += cells.carried->at(1);
            }
            const Box cell = boxOf(list->itemTemplate[0]);
            for (const Ui::UiListItem& item : cells.Of(*which).list.items) {
                const Box box{area.x + Number(item, "x"), area.y + Number(item, "y"), cell.w, cell.h};
                CHECK_MESSAGE(box.In(area), "[pvp-invui-canvas] in its list");
                // What the page is about on the left: the equipment, or, something opened, what is carried (the user's 2026-12-23).
                const bool right = opened ? *which == PC::InventoryList::Opened : inPart;
                CHECK_MESSAGE(box.In(panels[right ? 1 : 0]), "[pvp-stash-sides] in its panel");
                for (const Box& other : all) CHECK_MESSAGE(!box.Over(other), "[pvp-invui-canvas] over none");
                for (const Box& each : still) {
                    CHECK_MESSAGE(!box.Over({each.x + cells.carried->at(0), each.y + cells.carried->at(1), each.w, each.h}), "[pvp-wear-cell] over no title, nor what the page says");
                }
                for (const Box& each : titles) CHECK_MESSAGE((!corpse || !box.Over(each)), "[pvp-corpse-parts] over no title");
                all.push_back(box);
            }
        }
        // Of the equipment only the quick slot's cell, and the worn pack's only while a holder is searched.
        const std::size_t hidden = on == On::Nothing ? 0U : on == On::Stash ? 3U : 2U;
        CHECK_MESSAGE(all.size() == inventory.own->slots.size() - hidden + 18U + (!opened ? 0U : corpse ? 28U : 30U), "[pvp-wear-cell] " << all.size());
        CHECK_MESSAGE(cells.wear == (on == On::Ground || on == On::Corpse), "[pvp-wear-cell]");
        if (cells.wear) {
            // (The quick slot's is among them too: the worn pack's by its slot.)
            const PC::InventoryCells::List& among = cells.Of(PC::InventoryList::Pocket);
            const auto worn = std::ranges::find(inventory.own->slots, "backpack", &PC::InventorySlotSnapshot::name);
            REQUIRE(worn != inventory.own->slots.end());
            const auto row = std::ranges::find(among.rows, worn->slot, &PC::InventoryRow::slot);
            REQUIRE_MESSAGE(row != among.rows.end(), "[pvp-pack-still] the worn pack's cell");
            const GYO::Engine::Ui::UiListItem& cell = among.list.items[static_cast<std::size_t>(row - among.rows.begin())];
            const std::array<double, 2> at{Number(cell, "x"), Number(cell, "y")};
            CHECK_MESSAGE(wearAt.value_or(at) == at, "[pvp-pack-still] the worn pack's cell");
            wearAt = at;
        }
    }
}

namespace {
// One of the shipped rules' items in an inventory (id 0: a stashed one).
PC::InventoryItemSnapshot Shipped(const PW::GameRules& rules, const GYO::Kernel::EntityId id, const std::string& item,
                                  const std::optional<std::uint32_t> count = std::nullopt) {
    PC::InventoryItemSnapshot made = Item(id, rules.items[*PW::FindItem(rules, item)].name.text, count);
    made.item = item;
    return made;
}
// The shipped character with a pack (kSpare) in the third pocket, a box of nails in that one's second slot, its window open.
constexpr GYO::Kernel::EntityId kSpare = 51;
PC::InventorySnapshot SpareOpened(const PW::GameRules& rules) {
    PC::InventorySnapshot inventory;
    inventory.own = ShippedOwn();
    const auto pocket = std::ranges::find(inventory.own->slots, "pocket_3", &PC::InventorySlotSnapshot::name);
    REQUIRE(pocket != inventory.own->slots.end());
    pocket->item = Shipped(rules, kSpare, "pack_basic");
    PC::InventoryRegionSnapshot region{kSpare, pocket->item, {}};
    for (const auto& slot : rules.items[*PW::FindItem(rules, "pack_basic")].container) {
        region.slots.push_back({kSpare, static_cast<std::uint32_t>(region.slots.size() + 1), slot.name, std::nullopt, slot});
    }
    region.slots[1].item = Shipped(rules, 52, "nail_ammo", 20U);
    inventory.shut = {{region, false}};
    inventory.window = kSpare;
    return inventory;
}
} // namespace

TEST_CASE("client: inventory: the window of a pack that is not worn shows its slots; the pack is marked, its place in the title; free slots are not known only in what is searched") {
    const PW::GameRules rules = ShippedRules();
    const present::UiLines lines = ShippedLines();
    PC::InventorySnapshot inventory = SpareOpened(rules);
    const auto cells = [&] { return PC::CellsOf(inventory, lines, ShippedLayout(), {}); };
    const auto title = [&] {
        const auto bindings = PC::InventoryBindings(inventory, cells(), lines, 1'000'000'000ULL / 60, 0.5, 0.0);
        CHECK_MESSAGE(std::get<bool>(*bindings.Find("inv_window_shown")) == (inventory.window != 0), "[pvp-window-title] shown with a window only");
        return std::get<std::string>(*bindings.Find("inv_window_title"));
    };
    const auto marked = [](const PC::InventoryCells::List& list, const GYO::Kernel::EntityId id) {
        const auto row = std::ranges::find_if(list.rows, [&](const PC::InventoryRow& each) { return each.item && each.item->id == id; });
        REQUIRE(row != list.rows.end());
        return Flag(list.list.items[static_cast<std::size_t>(row - list.rows.begin())], "selected");
    };
    const PC::InventoryCells own = cells();
    const PC::InventoryCells::List& window = own.Of(PC::InventoryList::Window);
    REQUIRE_MESSAGE(window.rows.size() == 18U, "[pvp-window-cells]");
    CHECK_MESSAGE((window.rows[1].holder == kSpare && window.rows[1].slot == 2U && Field(window.list.items[1], "count") == "20"), "[pvp-window-cells]");
    CHECK_MESSAGE((Number(window.list.items[7], "x") == 128.0 && Number(window.list.items[7], "y") == 128.0), "[pvp-window-cells] as the pack's");
    CHECK_MESSAGE(marked(own.Of(PC::InventoryList::Pocket), kSpare), "[pvp-window-marked]");
    CHECK_MESSAGE(!marked(window, 52), "[pvp-window-marked] the pack alone");
    CHECK_MESSAGE(own.window == ShippedLayout().window.at, "[pvp-window-place] nothing opened");
    CHECK_MESSAGE(title() == "バックパック（所持品 3）", "[pvp-window-title] " << title());
    const auto unplaced = PC::InventoryBindings(inventory, PC::CellsOf(inventory, lines, std::nullopt, {}), lines, 1'000'000'000ULL / 60, 0.5, 0.0);
    CHECK_MESSAGE(!std::get<bool>(*unplaced.Find("inv_window_shown")), "[pvp-window-place] not before its place is known");
    // What the window shows is found as any slot; what a pack shut without one holds is not on the page.
    CHECK_MESSAGE((PC::FindSlotOf(inventory, 52) != nullptr && PC::FindSlot(inventory, kSpare, 2) != nullptr), "[pvp-window-cells]");
    inventory.window = 0;
    CHECK_MESSAGE((PC::FindSlotOf(inventory, 52) == nullptr && cells().Of(PC::InventoryList::Window).rows.empty()), "[pvp-window-cells] shut");
    CHECK_MESSAGE((!cells().window && title().empty() && !marked(cells().Of(PC::InventoryList::Pocket), kSpare)), "[pvp-window-marked] shut");
    // With a corpse searched, one's own pack: beside what is searched, its free slots free.
    inventory.window = kSpare;
    inventory.searched = {ShippedOwn()};
    inventory.searched[0].holder = 5;
    inventory.searched[0].standing = kCorpseStands;
    inventory.searching = {.holder = 5, .next = 100, .found = 1, .left = 3};
    CHECK_MESSAGE(cells().window == ShippedLayout().window.atOpened, "[pvp-window-place] something opened");
    CHECK_MESSAGE(!Flag(cells().Of(PC::InventoryList::Window).list.items[0], "unknown"), "[pvp-window-unknown] one's own");
    // The corpse's: its free slots are not known to be free until all is found.
    for (PC::InventorySlotSnapshot& slot : inventory.searched[0].slots) {
        slot.holder = 5;
        if (slot.name == "pocket_3") slot.item = inventory.shut[0].region.item;
    }
    std::ranges::find(inventory.own->slots, "pocket_3", &PC::InventorySlotSnapshot::name)->item.reset();
    inventory.shut[0].searched = true;
    CHECK_MESSAGE((Flag(cells().Of(PC::InventoryList::Window).list.items[0], "unknown") && !Flag(cells().Of(PC::InventoryList::Window).list.items[1], "unknown")),
                  "[pvp-window-unknown] the corpse's");
    CHECK_MESSAGE(title() == "バックパック（死体の所持品 3）", "[pvp-window-title] " << title());
    inventory.searching.left = 0;
    CHECK_MESSAGE(!Flag(cells().Of(PC::InventoryList::Window).list.items[0], "unknown"), "[pvp-window-unknown] all found");
    // A chest's slots have no lines: the chest alone.
    inventory.searched = {Filled(6, 3)};
    inventory.searched[0].standing = kChestStands;
    inventory.searched[0].slots[2].item = inventory.shut[0].region.item;
    CHECK_MESSAGE(title() == "バックパック（宝箱）", "[pvp-window-title] " << title());
}

TEST_CASE("client: inventory: the shipped page: the window stands over the column across from the carried, in its panel, its cells in it, over all else of the stage") {
    namespace Ui = GYO::Engine::Ui;
    const auto parsed = Ui::UiDocumentCodec::Parse(ShippedText("ui/pvp_inventory.json"));
    REQUIRE(parsed.has_value());
    const auto& stage = StageOf(*parsed).children;
    CHECK_MESSAGE(stage.back().id == "inv_window", "[pvp-window-top] the last drawn of the stage");
    const auto on = std::ranges::find(parsed->canvases[0].children, "inv_stage", &Ui::UiElement::id);
    for (const char* over : {"inv_split", "inv_drag", "inv_tip"}) {
        CHECK_MESSAGE(std::ranges::find(on, parsed->canvases[0].children.end(), over, &Ui::UiElement::id) != parsed->canvases[0].children.end(), "[pvp-window-top] " << over);
    }
    const Ui::UiElement& window = stage.back();
    const auto part = [&](const std::string& id) -> const Ui::UiElement& {
        const auto found = std::ranges::find(window.children, id, &Ui::UiElement::id);
        REQUIRE(found != window.children.end());
        return *found;
    };
    const Ui::UiElement& list = part("inv_window_list");
    CHECK_MESSAGE((PC::InventoryListOf(list.binding) == PC::InventoryList::Window && list.maxItems >= present::PageSize(ShippedLayout().pack)), "[pvp-window-top]");
    // Its edge takes all the pointer finds there: nothing under it is hit.
    const Ui::UiElement& edge = part("inv_window_edge");
    CHECK_MESSAGE((edge.pickable.value_or(true) && edge.rect.sizeDelta.x == window.rect.sizeDelta.x && edge.rect.sizeDelta.y == window.rect.sizeDelta.y), "[pvp-window-top]");
    PC::InventorySnapshot inventory = SpareOpened(ShippedRules());
    for (const bool opened : {false, true}) {
        CAPTURE(opened);
        if (opened) inventory.searched = {Filled(5, 30)};
        const PC::InventoryCells cells = PC::CellsOf(inventory, ShippedLines(), ShippedLayout(), {});
        REQUIRE((cells.window && cells.carried));
        const auto side = std::ranges::find(stage, opened ? "inv_right" : "inv_left", &Ui::UiElement::id);
        REQUIRE(side != stage.end());
        const float left = cells.window->at(0) - side->rect.position.x;
        CHECK_MESSAGE((left >= 0.0F && left + window.rect.sizeDelta.x <= side->rect.sizeDelta.x), "[pvp-window-place] in the panel across");
        CHECK_MESSAGE(std::abs(cells.window->at(0) - cells.carried->at(0)) >= window.rect.sizeDelta.x, "[pvp-window-place] none of the carried under it");
        CHECK_MESSAGE(cells.window->at(1) + window.rect.sizeDelta.y <= 1000.0F, "[pvp-window-place] above the bar");
        const auto& items = cells.Of(PC::InventoryList::Window).list.items;
        const Ui::UiElement& cell = list.itemTemplate[0];
        for (const Ui::UiListItem& item : items) {
            CHECK_MESSAGE((Number(item, "x") + cell.rect.sizeDelta.x <= list.rect.sizeDelta.x && Number(item, "y") + cell.rect.sizeDelta.y <= list.rect.sizeDelta.y),
                          "[pvp-window-place] its cells in its list");
            const auto over = std::ranges::count_if(items, [&](const Ui::UiListItem& other) {
                return std::abs(Number(item, "x") - Number(other, "x")) < cell.rect.sizeDelta.x && std::abs(Number(item, "y") - Number(other, "y")) < cell.rect.sizeDelta.y;
            });
            CHECK_MESSAGE(over == 1, "[pvp-window-place] none over another");
        }
    }
    CHECK_MESSAGE((list.rect.position.x + list.rect.sizeDelta.x <= window.rect.sizeDelta.x && list.rect.position.y + list.rect.sizeDelta.y <= window.rect.sizeDelta.y),
                  "[pvp-window-place] its list in it");
}

TEST_CASE("client: inventory: an item let go on a pack goes into it, worn or not, with Shift the count asked first; what is in it already, nothing; a pack on a pack is moved") {
    const PW::GameRules rules = ShippedRules();
    const PC::InventoryRow nails{1, 3, Shipped(rules, 41, "nail_ammo", 60U)};
    const PC::InventoryRow gun{1, 1, Shipped(rules, 42, "nailer_v2")};
    const PC::InventoryRow pack{1, 5, Shipped(rules, kSpare, "pack_basic")};
    const PC::InventoryRow other{5, 9, Shipped(rules, 60, "pack_basic")};
    const PC::InventoryRow inside{kSpare, 2, Shipped(rules, 52, "nail_ammo", 20U)};
    const PW::ItemOp into{.kind = PW::ItemOpKind::Stow, .item = 41, .holder = kSpare};
    CHECK_MESSAGE((PC::DropOf(rules, nails, pack, true, false) == PC::InventoryDrop{PC::InventoryDropKind::Send, into}), "[pvp-stow-drop]");
    CHECK_MESSAGE((PC::DropOf(rules, nails, pack, true, true) == PC::InventoryDrop{PC::InventoryDropKind::AskCount, into}), "[pvp-stow-drop] its count first");
    CHECK_MESSAGE((PC::DropOf(rules, gun, pack, true, true).kind == PC::InventoryDropKind::Send && PC::DropOf(rules, gun, pack, true, true).op.kind == PW::ItemOpKind::Stow),
                  "[pvp-stow-drop] no stack");
    CHECK_MESSAGE(PC::DropOf(rules, inside, pack, true, false).kind == PC::InventoryDropKind::Nothing, "[pvp-stow-drop] in it already");
    CHECK_MESSAGE((PC::DropOf(rules, other, pack, true, false).op == PW::ItemOp{.kind = PW::ItemOpKind::Move, .item = 60, .holder = 1, .slot = 5}), "[pvp-stow-drop] a pack on a pack");
    CHECK_MESSAGE((PC::DropOf(rules, gun, nails, true, false).op.kind == PW::ItemOpKind::Move), "[pvp-stow-drop] on what holds nothing");
    // Over the pack worn nothing is said of a gun, which goes into it; over a box in a weapon's slot, that it does not go there.
    PC::InventorySnapshot inventory;
    inventory.own = ShippedOwn();
    for (PC::InventorySlotSnapshot& slot : inventory.own->slots) {
        if (slot.takes->wear) slot.item = pack.item;
    }
    const auto worn = std::ranges::find_if(inventory.own->slots, [](const PC::InventorySlotSnapshot& slot) { return slot.item.has_value(); });
    REQUIRE(worn != inventory.own->slots.end());
    CHECK_MESSAGE(!PC::OverWrongKind(rules, inventory, gun, PC::InventoryRow{1, worn->slot, worn->item}), "[pvp-stow-said]");
    CHECK_MESSAGE(PC::OverWrongKind(rules, inventory, gun, PC::InventoryRow{1, worn->slot, std::nullopt}), "[pvp-stow-said] none worn");
    // On the save's page alike.
    constexpr GYO::Kernel::EntityId stash = 999;
    const PC::InventoryRow stashed{stash, 2, Shipped(rules, 0, "nail_ammo", 30U)};
    CHECK_MESSAGE((PC::StashDropOf(rules, nails, pack, PC::InventoryList::Pocket, stash) == PC::StashDrop{PC::StashDropKind::Move, nails, pack, true}), "[pvp-stow-drop] the save's");
    CHECK_MESSAGE((PC::StashDropOf(rules, stashed, pack, PC::InventoryList::Pocket, stash) == PC::StashDrop{PC::StashDropKind::TakeOut, stashed, pack, true}), "[pvp-stow-drop] the stash's");
    CHECK_MESSAGE(PC::StashDropOf(rules, inside, pack, PC::InventoryList::Pocket, stash).kind == PC::StashDropKind::Nothing, "[pvp-stow-drop] in it already");
    CHECK_MESSAGE((PC::StashDropOf(rules, other, pack, PC::InventoryList::Pocket, stash) == PC::StashDrop{PC::StashDropKind::Move, other, pack}), "[pvp-stow-drop] a pack on a pack");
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
    // A chest, a corpse or a pack on the ground opened: neither what is in it nor what one carries.
    inventory.searched = {Filled(5, 1)};
    inventory.searched[0].slots[0].item = gun(44);
    CHECK_MESSAGE(PC::EquipOf(rules, inventory, PC::InventoryRow{5, 1, gun(44)}) == PC::InventoryEquip{}, "[pvp-open-no-equip] in it");
    CHECK_MESSAGE(PC::EquipOf(rules, inventory, pocketed) == PC::InventoryEquip{}, "[pvp-open-no-equip] in a pocket");
    inventory.searched.clear();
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

TEST_CASE("client: inventory: the search's progress goes through all of the holder's items; nothing left, none; the Match's tick less half the round trip") {
    // A search of 30 steps an item, the next at 130.
    const PW::Searching searching{5, 130, 0, 1};
    CHECK_MESSAGE(PC::SearchProgress(searching, 30, 100.0) == std::optional<double>{0.0}, "[pvp-i4u-search-progress] at its start");
    CHECK_MESSAGE(PC::SearchProgress(searching, 30, 115.0) == std::optional<double>{0.5}, "[pvp-i4u-search-progress] halfway");
    CHECK_MESSAGE(PC::SearchProgress(searching, 30, 90.0) == std::optional<double>{0.0}, "[pvp-i4u-search-progress] before (the first item's too): 0");
    CHECK_MESSAGE(PC::SearchProgress(searching, 30, 140.0) == std::optional<double>{1.0}, "[pvp-i4u-search-progress] past: 1");
    CHECK_MESSAGE(!PC::SearchProgress(PW::Searching{5, 0}, 30, 115.0), "[pvp-i4u-search-progress] nothing left to reveal");
    // Of a whole holder: three found, two left, the next halfway.
    CHECK_MESSAGE(PC::SearchProgress(PW::Searching{5, 130, 3, 2}, 30, 115.0) == std::optional<double>{0.7}, "[pvp-open-progress] of all there are");
    CHECK_MESSAGE(PC::SearchProgress(PW::Searching{5, 130, 3, 2}, 30, 130.0) == PC::SearchProgress(PW::Searching{5, 160, 4, 1}, 30, 130.0),
                  "[pvp-open-progress] found as its time is up: no jump");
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
        {PW::ItemRefusal::WornFromSave, "refusal.item.worn_from_save"}, {PW::ItemRefusal::NotEmpty, "refusal.item.not_empty"},
        {PW::ItemRefusal::NotAllowedHere, "refusal.item.not_allowed_here"}, {PW::ItemRefusal::HandsBusy, "refusal.item.hands_busy"},
        {PW::ItemRefusal::UseDoesNothing, "refusal.item.use_does_nothing"}, {PW::ItemRefusal::OtherLeg, "refusal.item.other_leg"},
        {PW::ItemRefusal::BadItem, "refusal.item.bad_item"},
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

// The user's principle of 2026-12-23 (pvp-pack-rules declaration 7): what the page is about stands on the left.
TEST_CASE("client: inventory: the shipped page: the pockets and the pack are one part: at one place on the left whatever is opened, on the right with nothing opened") {
    namespace Ui = GYO::Engine::Ui;
    const auto parsed = Ui::UiDocumentCodec::Parse(ShippedText("ui/pvp_inventory.json"));
    REQUIRE(parsed.has_value());
    const auto& elements = StageOf(*parsed).children;
    const auto part = std::ranges::find(elements, "inv_carried", &Ui::UiElement::id);
    REQUIRE(part != elements.end());
    CHECK_MESSAGE((part->visible && part->visible->id == "inv_placed"), "[pvp-stash-no-layout] without a layout nothing of it shows");
    for (const char* id : {"inv_pockets_label", "inv_pocket_list", "inv_pack_rule", "inv_pack_label", "inv_pack_pager", "inv_pack_list", "inv_no_pack", "inv_wear_label", "inv_detail_edge", "inv_refused"}) {
        CHECK_MESSAGE(std::ranges::find(part->children, id, &Ui::UiElement::id) != part->children.end(), "[pvp-pack-still] in the part: " << id);
    }
    for (const Ui::UiElement& element : part->children) {
        CAPTURE(element.id);
        CHECK_MESSAGE((!element.rect.positionSources[0] && !element.rect.positionSources[1]), "[pvp-pack-still] moved with its part only");
    }
    PC::InventorySnapshot inventory;
    inventory.own = ShippedOwn();
    // Where the part stands, then each cell of the pockets and of the pack in it.
    const auto carried = [&] {
        const PC::InventoryCells all = PC::CellsOf(inventory, ShippedLines(), ShippedLayout(), {});
        REQUIRE(all.carried.has_value());
        std::vector<std::array<double, 2>> at{{all.carried->at(0), all.carried->at(1)}};
        for (const PC::InventoryList list : {PC::InventoryList::Pocket, PC::InventoryList::Pack}) {
            for (std::size_t i = 0; i < all.Of(list).rows.size(); ++i) {
                // The worn pack's cell comes and goes (after the pockets').
                if (list == PC::InventoryList::Pocket && i == 6U) break;
                at.push_back({Number(all.Of(list).list.items[i], "x"), Number(all.Of(list).list.items[i], "y")});
            }
        }
        return at;
    };
    const auto noPack = carried();
    inventory.worn = {Filled(12, 18)};
    const auto alone = carried();
    REQUIRE((noPack.size() == 7U && alone.size() == 25U));
    CHECK_MESSAGE(std::ranges::equal(noPack, std::span(alone).first(7)), "[pvp-pack-still] the pockets, a pack worn or not");
    // A pack on the ground, a corpse with one, the stash.
    std::optional<std::vector<std::array<double, 2>>> first;
    for (const auto& [searched, stash] : std::vector<std::pair<std::vector<PC::InventoryRegionSnapshot>, bool>>{
             {{Filled(5, 18)}, false}, {{Filled(5, 9), Filled(6, 18)}, false}, {{Filled(5, 34)}, true}}) {
        CAPTURE(stash);
        inventory.searched = searched;
        inventory.stash = stash;
        if (searched.size() == 2U) inventory.searched[0].standing = kCorpseStands;
        const auto now = carried();
        if (!first) first = now;
        CHECK_MESSAGE(now == *first, "[pvp-pack-still] the same whatever is opened");
        CHECK_MESSAGE(now[0][0] < alone[0][0], "[pvp-pack-still] left of where it stands with nothing opened");
        CHECK_MESSAGE(std::ranges::equal(std::span(now).subspan(1), std::span(alone).subspan(1)), "[pvp-pack-still] the same cells in it");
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
    // Its two numbers differ here (opened, the shipped ones are the same): x is not given as y.
    REQUIRE(ShippedLayout().carried.at[0] != ShippedLayout().carried.at[1]);
    CHECK_MESSAGE(*bindings.Find("inv_carried_x") == GYO::Engine::Ui::UiBindingValue{static_cast<double>(ShippedLayout().carried.at[0])}, "[pvp-carried-place] nothing opened");
    CHECK_MESSAGE(*bindings.Find("inv_carried_y") == GYO::Engine::Ui::UiBindingValue{static_cast<double>(ShippedLayout().carried.at[1])}, "[pvp-carried-place] nothing opened");
    CHECK_MESSAGE(*bindings.Find("inv_opened_title") == GYO::Engine::Ui::UiBindingValue{std::string()}, "[pvp-invui-opened-title] nothing opened");
    CHECK_MESSAGE(*bindings.Find("inv_worn_shown") == GYO::Engine::Ui::UiBindingValue{true}, "[pvp-invui-left-page]");
    CHECK_MESSAGE(*bindings.Find("inv_no_pack") == GYO::Engine::Ui::UiBindingValue{true}, "[pvp-i4u-binding-tree] no pack worn");
    CHECK_MESSAGE(*bindings.Find("inv_pack_shown") == GYO::Engine::Ui::UiBindingValue{true}, "[pvp-open-no-pack] nothing opened: the pack's part, to say so");
    CHECK_MESSAGE(*bindings.Find("inv_opened_shown") == GYO::Engine::Ui::UiBindingValue{false}, "[pvp-i4u-search-column] not searching");
    inventory.searching = PW::Searching{5, 130, 0, 1};
    inventory.searched = {PC::InventoryRegionSnapshot{5, Item(5, "バックパック", std::nullopt), {{5, 1, "pack_1", Item(6, "釘", 20)}}}};
    bindings = bindingsAt(115.0);
    CHECK_MESSAGE(*bindings.Find("inv_opened_shown") == GYO::Engine::Ui::UiBindingValue{true}, "[pvp-i4u-search-column]");
    CHECK_MESSAGE(*bindings.Find("inv_search_running") == GYO::Engine::Ui::UiBindingValue{true}, "[pvp-i4u-search-progress]");
    CHECK_MESSAGE(*bindings.Find("inv_search_percent") == GYO::Engine::Ui::UiBindingValue{std::int64_t{50}}, "[pvp-i4u-search-progress]");
    const auto parts = [](const GYO::Engine::Ui::UiBindings& of) { return std::get<GYO::Engine::Ui::UiList>(*of.Find("inv_search_bar")).items; };
    REQUIRE_MESSAGE(parts(bindings).size() == 50U, "[pvp-open-bar] a part for each percent");
    CHECK_MESSAGE(*bindings.Find("inv_page") == GYO::Engine::Ui::UiBindingValue{std::string("ground")}, "[pvp-corpse-parts] a container on the ground");
    CHECK_MESSAGE(*bindings.Find("inv_wear_shown") == GYO::Engine::Ui::UiBindingValue{false}, "[pvp-wear-cell] the player has no such slot here");
    CHECK_MESSAGE(*bindings.Find("inv_standing_name") == GYO::Engine::Ui::UiBindingValue{std::string()}, "[pvp-holder-title] a container on the ground: its own title");
    inventory.searched.front().standing = kCorpseStands;
    for (const bool pack : {false, true}) {
        if (pack) inventory.searched.push_back(Filled(6, 18));
        CHECK_MESSAGE(*bindingsAt(115.0).Find("inv_page") == GYO::Engine::Ui::UiBindingValue{std::string("standing")}, "[pvp-corpse-parts]");
        CHECK_MESSAGE(*bindingsAt(115.0).Find("inv_standing_name") == GYO::Engine::Ui::UiBindingValue{std::string("死体")}, "[pvp-corpse-parts]");
        CHECK_MESSAGE(*bindingsAt(115.0).Find("inv_corpse_shown") == GYO::Engine::Ui::UiBindingValue{true}, "[pvp-corpse-parts]");
        CHECK_MESSAGE(*bindingsAt(115.0).Find("inv_corpse_pack_shown") == GYO::Engine::Ui::UiBindingValue{pack}, "[pvp-corpse-parts] the pack's titles");
    }
    inventory.searched.pop_back();
    inventory.searched.front().standing = kChestStands;
    CHECK_MESSAGE(*bindingsAt(115.0).Find("inv_page") == GYO::Engine::Ui::UiBindingValue{std::string("standing")}, "[pvp-chest-title]");
    CHECK_MESSAGE(*bindingsAt(115.0).Find("inv_standing_name") == GYO::Engine::Ui::UiBindingValue{std::string("宝箱")}, "[pvp-chest-title]");
    CHECK_MESSAGE(*bindingsAt(115.0).Find("inv_corpse_shown") == GYO::Engine::Ui::UiBindingValue{false}, "[pvp-chest-title] none of a corpse's parts");
    // A name the lines do not write: no title, rather than its id.
    inventory.searched.front().standing = PC::InventoryStandingSnapshot{{PW::NameId{"no_such"}}, false};
    CHECK_MESSAGE(*bindingsAt(115.0).Find("inv_standing_name") == GYO::Engine::Ui::UiBindingValue{std::string()}, "[pvp-holder-title] not written");
    inventory.searched.front().standing.reset();
    CHECK_MESSAGE(*bindings.Find("inv_corpse_shown") == GYO::Engine::Ui::UiBindingValue{false}, "[pvp-corpse-parts] none on the ground");
    CHECK_MESSAGE(*bindings.Find("inv_opened_title") == GYO::Engine::Ui::UiBindingValue{std::string("バックパック")}, "[pvp-invui-opened-title] the container searched");
    CHECK_MESSAGE(*bindings.Find("inv_worn_shown") == GYO::Engine::Ui::UiBindingValue{false}, "[pvp-invui-left-page]");
    CHECK_MESSAGE(*bindings.Find("inv_opened_paged") == GYO::Engine::Ui::UiBindingValue{false}, "[pvp-invui-pages]");
    CHECK_MESSAGE(*bindings.Find("inv_pack_paged") == GYO::Engine::Ui::UiBindingValue{false}, "[pvp-invui-pages]");
    CHECK_MESSAGE(*bindings.Find("inv_opened_page") == GYO::Engine::Ui::UiBindingValue{std::string("1 / 1")}, "[pvp-invui-pages]");
    CHECK_MESSAGE(*bindings.Find("inv_carried_x") == GYO::Engine::Ui::UiBindingValue{static_cast<double>(ShippedLayout().carried.atOpened[0])}, "[pvp-carried-place]");
    CHECK_MESSAGE(*bindings.Find("inv_carried_y") == GYO::Engine::Ui::UiBindingValue{static_cast<double>(ShippedLayout().carried.atOpened[1])}, "[pvp-carried-place]");
    // Something opened, no pack worn: nothing of a pack; one worn: its part.
    for (const char* hidden : {"inv_no_pack", "inv_pack_shown"}) CHECK_MESSAGE(*bindings.Find(hidden) == GYO::Engine::Ui::UiBindingValue{false}, "[pvp-open-no-pack] " << hidden);
    inventory.worn = {Filled(12, 2)};
    CHECK_MESSAGE(*bindingsAt(115.0).Find("inv_pack_shown") == GYO::Engine::Ui::UiBindingValue{true}, "[pvp-open-no-pack] one worn");
    inventory.worn.clear();
    inventory.stash = true;
    CHECK_MESSAGE(*bindingsAt(115.0).Find("inv_page") == GYO::Engine::Ui::UiBindingValue{std::string("stash")}, "[pvp-invui-left-page]");
    CHECK_MESSAGE(*bindingsAt(115.0).Find("inv_worn_shown") == GYO::Engine::Ui::UiBindingValue{false}, "[pvp-open-no-equipment]");
    CHECK_MESSAGE(*bindingsAt(115.0).Find("inv_pack_shown") == GYO::Engine::Ui::UiBindingValue{false}, "[pvp-open-no-pack] at the stash");
    CHECK_MESSAGE(*bindingsAt(115.0).Find("inv_placed") == GYO::Engine::Ui::UiBindingValue{true}, "[pvp-stash-pockets]");
    inventory.stash = false;
    inventory.searched.clear();
    // No layout (ui/inventory.json left out): the carried part does not show, rather than stand at the corner.
    const GYO::Engine::Ui::UiBindings bare = PC::InventoryBindings(inventory, PC::CellsOf(inventory, lines, std::nullopt, {}), lines, kStep, 0.5, 115.0);
    CHECK_MESSAGE(*bare.Find("inv_placed") == GYO::Engine::Ui::UiBindingValue{false}, "[pvp-stash-no-layout]");
    inventory.searched = {Filled(5, 1)};
    // While something is left, a slot that shows nothing may hold it: not told from a free one but marked; then free.
    const auto unknown = [&](const std::size_t cell) {
        const GYO::Engine::Ui::UiList list = PC::CellsOf(inventory, lines, ShippedLayout(), {}).Of(PC::InventoryList::Opened).list;
        REQUIRE(cell < list.items.size());
        return list.items[cell].fields.at("unknown") == GYO::Engine::Ui::UiScalarValue{true};
    };
    inventory.searched = {PC::InventoryRegionSnapshot{5, std::nullopt, {{5, 1, "pack_1", Item(6, "釘", 20)}, {5, 2, "pack_2", std::nullopt}}}};
    CHECK_MESSAGE(!unknown(0), "[pvp-open-unknown] what is found is shown");
    CHECK_MESSAGE(unknown(1), "[pvp-open-unknown] not searched yet");
    inventory.stash = true;
    CHECK_MESSAGE(!unknown(1), "[pvp-open-unknown] nothing of the stash is hidden");
    inventory.stash = false;
    inventory.searching = PW::Searching{5, 0, 1, 0};
    CHECK_MESSAGE(!unknown(1), "[pvp-open-unknown] all found: it is free");
    inventory.searched = {Filled(5, 1)};
    bindings = bindingsAt(115.0);
    CHECK_MESSAGE(parts(bindings).empty(), "[pvp-open-bar] no part");
    CHECK_MESSAGE(*bindings.Find("inv_search_running") == GYO::Engine::Ui::UiBindingValue{false}, "[pvp-i4u-search-progress] all revealed: no progress");
    CHECK_MESSAGE(*bindings.Find("inv_opened_shown") == GYO::Engine::Ui::UiBindingValue{true}, "[pvp-i4u-search-column] the column stays");
}

TEST_CASE("client: inventory: the shipped lines name every slot of the game; a slot not named is told") {
    CHECK_MESSAGE(PC::LeftOutSlotLines(*object_fps_pvp::test::ContentAsShipped(), ShippedLines()).empty(), "[pvp-i4u-slot-left-out] the shipped content");
    // Of the containers the backpack alone: the shipped list may have others.
    PW::GameContent one = *object_fps_pvp::test::ShippedContent();
    std::erase_if(one.items, [](const auto& item) { return item.id != "pack_basic"; });
    const std::vector<std::string> left = PC::LeftOutSlotLines(one, present::UiLines{});
    CHECK_MESSAGE(left.size() == 28U, "[pvp-i4u-slot-left-out] the character's 10 and the backpack's 18, each once: " << left.size());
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

TEST_CASE("client: inventory: the shipped lines name every holder of the game's scenes; one not named is told") {
    CHECK_MESSAGE(PC::LeftOutHolderLines(*object_fps_pvp::test::ShippedContent(), ShippedLines()).empty(), "[pvp-holder-left-out] the shipped content");
    PW::GameContent content = *object_fps_pvp::test::ShippedContent();
    // Two objects of one name. A corpse's name is its kind's own: the lines are not asked for it.
    content.scenes[0].objects.clear();
    PW::SceneData fridge;
    fridge.names = {"fridge"};
    for (const std::uint32_t id : {1U, 2U}) content.scenes[0].objects.push_back({id, "chests", fridge});
    content.scenes.resize(1);
    for (const present::UiLines& lines : {ShippedLines(), present::UiLines{}}) {
        CHECK_MESSAGE(PC::LeftOutHolderLines(content, lines) == std::vector<std::string>{"the line holder.fridge (the holder's name does not show)"}, "[pvp-holder-left-out] once");
    }
}

TEST_CASE("client: inventory: a drag released asks what DropOf says: another slot a Move to it, Shift on a stack its count first, off the lists a Drop, else nothing") {
    const PW::GameRules rules = ShippedRules();
    const PC::InventoryRow box{1, 3, Item(41, "釘", 60U)};
    const PC::InventoryRow free{1, 4, std::nullopt};
    const PC::InventoryRow packSlot{77, 2, std::nullopt};
    const PC::InventoryRow head{77, 0, Item(77, "バックパック", std::nullopt)};
    // Onto another slot, the player's or a container's: a Move to that holder's slot.
    CHECK_MESSAGE((PC::DropOf(rules, box, free, true, false) ==
                   PC::InventoryDrop{PC::InventoryDropKind::Send, PW::ItemOp{.kind = PW::ItemOpKind::Move, .item = 41, .holder = 1, .slot = 4}}),
                  "[pvp-i4u-move] the slot released on");
    CHECK_MESSAGE((PC::DropOf(rules, box, packSlot, true, false).op == PW::ItemOp{.kind = PW::ItemOpKind::Move, .item = 41, .holder = 77, .slot = 2}),
                  "[pvp-i4u-move] a container's slot");
    // With Shift a stack asks its count first; one that does not split moves whole.
    CHECK_MESSAGE((PC::DropOf(rules, box, free, true, true) ==
                   PC::InventoryDrop{PC::InventoryDropKind::AskCount, PW::ItemOp{.kind = PW::ItemOpKind::Split, .item = 41, .holder = 1, .slot = 4}}),
                  "[pvp-i4u-split] Shift on a stack");
    const PC::InventoryRow weapon{1, 1, Item(40, "ネイラー", std::nullopt, 12)};
    CHECK_MESSAGE(PC::DropOf(rules, weapon, free, true, true).kind == PC::InventoryDropKind::Send, "[pvp-i4u-split] no stack: moved whole");
    const PC::InventoryRow single{1, 3, Item(41, "釘", 1U)};
    CHECK_MESSAGE(PC::DropOf(rules, single, free, true, true).op.kind == PW::ItemOpKind::Move, "[pvp-i4u-split] a stack of one: moved whole");
    // Off every list: a Drop of it (a container with what is in it: the authority's).
    CHECK_MESSAGE((PC::DropOf(rules, box, std::nullopt, false, false) ==
                   PC::InventoryDrop{PC::InventoryDropKind::Send, PW::ItemOp{.kind = PW::ItemOpKind::Drop, .item = 41}}),
                  "[pvp-i4u-drop] off the lists");
    // On a list but no slot (between rows, a region's head), back onto its own slot, or from no item: nothing.
    CHECK_MESSAGE(PC::DropOf(rules, box, std::nullopt, true, false).kind == PC::InventoryDropKind::Nothing, "[pvp-i4u-drop-inside] between rows");
    CHECK_MESSAGE(PC::DropOf(rules, box, head, true, false).kind == PC::InventoryDropKind::Nothing, "[pvp-i4u-drop-inside] a region's head");
    CHECK_MESSAGE(PC::DropOf(rules, box, box, true, false).kind == PC::InventoryDropKind::Nothing, "[pvp-i4u-same-slot]");
    CHECK_MESSAGE(PC::DropOf(rules, free, box, true, false).kind == PC::InventoryDropKind::Nothing, "a free slot drags nothing");
}

TEST_CASE("client: inventory: an item dragged onto one's own slot that wears it is worn when none is; another holder's is not when one is; elsewhere, or what is not worn, nothing of it") {
    const PW::GameRules rules = ShippedRules();
    const auto slot = static_cast<std::uint32_t>(std::ranges::find_if(rules.characters.Player().equipmentSlots, &object_fps_pvp::sim::EquipmentSlot::wear) - rules.characters.Player().equipmentSlots.begin()) + 1;
    PC::InventorySnapshot inventory;
    inventory.own = ShippedOwn();
    PC::InventoryItemSnapshot pack = Item(51, "バックパック", std::nullopt);
    pack.item = "pack_basic";
    PC::InventoryItemSnapshot nails = Item(52, "釘", 20U);
    nails.item = "nail_ammo";
    inventory.searched = {Filled(5, 9)};
    const PC::InventoryRow theirs{5, slot, pack};
    const PC::InventoryRow mine{1, 3, pack};
    const PC::InventoryRow wear{1, slot, std::nullopt};
    const auto drop = [&](const PC::InventoryRow& from, const std::optional<PC::InventoryRow>& to) { return PC::WearDropOf(rules, inventory, from, to); };
    CHECK_MESSAGE((drop(theirs, wear) == PC::WearDrop::Wears && drop(mine, wear) == PC::WearDrop::Wears), "[pvp-wear-said] none worn");
    CHECK_MESSAGE(drop(PC::InventoryRow{5, 1, nails}, wear) == PC::WearDrop::Nothing, "[pvp-wear-said] nails are not worn");
    CHECK_MESSAGE((drop(theirs, PC::InventoryRow{1, 3, std::nullopt}) == PC::WearDrop::Nothing && drop(theirs, std::nullopt) == PC::WearDrop::Nothing), "[pvp-wear-said] a pocket; no slot");
    CHECK_MESSAGE(drop(mine, PC::InventoryRow{5, slot, std::nullopt}) == PC::WearDrop::Nothing, "[pvp-wear-said] another's back");
    inventory.own->slots[slot - 1].item = pack;
    CHECK_MESSAGE(drop(theirs, wear) == PC::WearDrop::Taken, "[pvp-worn-first] one worn: another holder's");
    CHECK_MESSAGE(drop(mine, wear) == PC::WearDrop::Nothing, "[pvp-worn-first] one's own spare changes places with it");
    CHECK_MESSAGE(drop(PC::InventoryRow{1, slot, pack}, wear) == PC::WearDrop::Nothing, "[pvp-worn-first] onto itself");
    inventory.own->slots[slot - 1].item->waiting = true;
    CHECK_MESSAGE(drop(theirs, wear) == PC::WearDrop::Wears, "[pvp-worn-first] one's own on its way to the ground");
    inventory.own->slots[slot - 1].item->waiting = false;
    inventory.stash = true;
    CHECK_MESSAGE(drop(theirs, wear) == PC::WearDrop::Nothing, "[pvp-worn-first] the stash's changes places with it");
}

TEST_CASE("client: inventory: over a slot its item does not go in, a drag says so: a pack over any pack's, nails over a weapon's; over its own, the stash's, or none, not") {
    const PW::GameRules rules = ShippedRules();
    const auto item = [](const GYO::Kernel::EntityId id, const char* name) {
        PC::InventoryItemSnapshot made = Item(id, name, std::nullopt);
        made.item = name;
        return made;
    };
    PC::InventorySnapshot inventory;
    inventory.own = ShippedOwn();
    inventory.worn = {Filled(5, 18)};
    inventory.searched = {Filled(6, 34)};
    for (PC::InventorySlotSnapshot& slot : inventory.worn[0].slots) slot.takes = rules.items[*PW::FindItem(rules, "pack_basic")].container.front();
    const PC::InventoryRow pack{1, 3, item(51, "pack_basic")};
    const PC::InventoryRow nails{1, 4, item(52, "nail_ammo")};
    const auto wrong = [&](const PC::InventoryRow& from, const GYO::Kernel::EntityId holder, const std::uint32_t slot) {
        return PC::OverWrongKind(rules, inventory, from, PC::InventoryRow{holder, slot, std::nullopt});
    };
    CHECK_MESSAGE((wrong(pack, 5, 1) && wrong(nails, 1, 1)), "[pvp-not-here-said] a pack over a pack's, nails over a weapon's");
    CHECK_MESSAGE((!wrong(pack, 1, 4) && !wrong(nails, 5, 1)), "[pvp-not-here-said] where they go");
    CHECK_MESSAGE(!wrong(PC::InventoryRow{5, 2, item(53, "pack_basic")}, 5, 2), "[pvp-not-here-said] over its own slot");
    CHECK_MESSAGE((!PC::OverWrongKind(rules, inventory, pack, std::nullopt) && !wrong(pack, 5, 0) && !wrong(pack, 5, 19)), "[pvp-not-here-said] over none");
    CHECK_MESSAGE(!wrong(nails, 6, 1), "[pvp-not-here-said] the stash's");
}

TEST_CASE("client: stash page: a drag released asks what StashDropOf says: onto the stash put away, a stashed item onto a carried slot taken out, a carried one moved") {
    const PW::GameRules rules = ShippedRules();
    constexpr GYO::Kernel::EntityId stash = 999;
    const PC::InventoryRow box{1, 3, Item(4, "釘", 60U)};
    const PC::InventoryRow free{1, 4, std::nullopt};
    const PC::InventoryRow packSlot{7, 2, std::nullopt};
    const PC::InventoryRow head{7, 0, Item(7, "バックパック", std::nullopt)};
    const PC::InventoryRow stashed{stash, 2, Item(0, "ネイラー", std::nullopt, 12)};
    const auto kind = [&](const PC::InventoryRow& from, const std::optional<PC::InventoryRow>& to, const std::optional<PC::InventoryList> list) {
        return PC::StashDropOf(rules, from, to, list, stash).kind;
    };
    // A carried item onto the stash list, a row of it or between them: put away.
    CHECK_MESSAGE((PC::StashDropOf(rules, box, stashed, PC::InventoryList::Opened, stash) == PC::StashDrop{PC::StashDropKind::PutAway, box, stashed}),
                  "[pvp-i4u-stash-drop] onto a stashed row");
    CHECK_MESSAGE(kind(box, std::nullopt, PC::InventoryList::Opened) == PC::StashDropKind::PutAway, "[pvp-i4u-stash-drop] between the stash's rows");
    CHECK_MESSAGE(kind(head, std::nullopt, PC::InventoryList::Opened) == PC::StashDropKind::Nothing, "[pvp-i4u-stash-drop] a head drags nothing");
    // A stashed item onto a carried slot (the character's, a container's, free or not: the save says): taken out into it.
    CHECK_MESSAGE((PC::StashDropOf(rules, stashed, free, PC::InventoryList::Pocket, stash) == PC::StashDrop{PC::StashDropKind::TakeOut, stashed, free}),
                  "[pvp-i4u-stash-drop] a stashed item onto a free slot");
    CHECK_MESSAGE(kind(stashed, packSlot, PC::InventoryList::Pack) == PC::StashDropKind::TakeOut, "[pvp-i4u-stash-drop] into the pack");
    CHECK_MESSAGE(kind(stashed, box, PC::InventoryList::Pocket) == PC::StashDropKind::TakeOut, "[pvp-i4u-stash-drop] a taken slot: the save refuses it");
    CHECK_MESSAGE(kind(stashed, head, PC::InventoryList::Pack) == PC::StashDropKind::Nothing, "[pvp-i4u-stash-drop] a head is no slot");
    CHECK_MESSAGE(kind(stashed, stashed, PC::InventoryList::Opened) == PC::StashDropKind::Nothing, "[pvp-i4u-stash-drop] back onto the stash");
    CHECK_MESSAGE(kind(stashed, std::nullopt, PC::InventoryList::Pocket) == PC::StashDropKind::Nothing, "[pvp-i4u-stash-drop] between rows");
    // A carried item onto another carried slot: moved there; its own slot, a head, between rows or off the lists: nothing.
    CHECK_MESSAGE((PC::StashDropOf(rules, box, packSlot, PC::InventoryList::Pack, stash) == PC::StashDrop{PC::StashDropKind::Move, box, packSlot}),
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

TEST_CASE("client: inventory: the page's lists by their binding") {
    for (const PC::InventoryList list : {PC::InventoryList::Weapon, PC::InventoryList::Gear, PC::InventoryList::Pocket, PC::InventoryList::Pack, PC::InventoryList::Opened,
                                       PC::InventoryList::Window}) {
        CHECK(PC::InventoryListOf(PC::BindingOf(list)) == list);
    }
    CHECK(!PC::InventoryListOf("carried"));
}

// pvp-effects-screen declaration 3.2, 3.3.
TEST_CASE("client: inventory: the quick slot: beside the weapons, and among what is carried whatever is opened, where the layout has a place for it") {
    const present::UiLines lines = ShippedLines();
    const PW::GameRules rules = ShippedRules();
    const std::vector<object_fps_pvp::sim::ItemLook> looks{{.id = "nail_ammo", .icon = "a.picture"}};
    PC::InventorySnapshot inventory;
    inventory.own = ShippedOwn();
    const auto slot = std::ranges::find(inventory.own->slots, "quick", &PC::InventorySlotSnapshot::name);
    REQUIRE(slot != inventory.own->slots.end());
    slot->item = Shipped(rules, 41, "nail_ammo", 20U);
    present::InventoryLayout layout = ShippedLayout();
    const auto place = std::ranges::find(layout.places, "quick", &present::SlotPlace::slot);
    REQUIRE((place != layout.places.end() && place->atSearched && place->atStash));
    const auto cells = [&] { return PC::CellsOf(inventory, lines, layout, {}, looks); };
    const auto among = [&] {
        const PC::InventoryCells now = cells();
        return std::ranges::count(now.Of(PC::InventoryList::Pocket).rows, slot->slot, &PC::InventoryRow::slot);
    };
    const PC::InventoryCells::List own = cells().Of(PC::InventoryList::Quick);
    REQUIRE(own.rows.size() == 1U);
    CHECK_MESSAGE((own.rows[0].slot == slot->slot && Field(own.list.items[0], "label") == "クイック" && Field(own.list.items[0], "key") == "Q"), "[pvp-invui-quick]");
    CHECK_MESSAGE((Field(own.list.items[0], "picture") == "a.picture" && Flag(own.list.items[0], "pictured") && !Flag(own.list.items[0], "plain")), "[pvp-invui-picture]");
    slot->item = Shipped(rules, 41, "pack_basic");
    const PC::InventoryCells::List unpictured = cells().Of(PC::InventoryList::Quick);
    CHECK_MESSAGE((!Flag(unpictured.list.items[0], "pictured") && Flag(unpictured.list.items[0], "plain")), "[pvp-invui-picture] of no picture: its name");
    CHECK_MESSAGE((among() == 0 && !cells().quick), "[pvp-invui-quick] nothing opened: in its own place alone");
    inventory.searched = {Filled(5, 3)};
    CHECK_MESSAGE((among() == 1 && cells().quick), "[pvp-invui-quick-opened]");
    place->atSearched.reset();
    CHECK_MESSAGE((among() == 0 && !cells().quick), "[pvp-invui-quick-opened] no place: none");
    inventory.stash = true;
    CHECK_MESSAGE((among() == 1 && cells().quick && !cells().wear), "[pvp-invui-quick-stash] without the pack's");
    place->atStash.reset();
    CHECK_MESSAGE((among() == 0 && !cells().quick), "[pvp-invui-quick-stash] no place: none");
}

TEST_CASE("client: inventory: 使う is offered for one's own item that is used, where the rules let it be: not of what is searched, nor at the stash") {
    PW::GameRules rules = ShippedRules();
    rules.items[*PW::FindItem(rules, "nail_ammo")].take = object_fps_pvp::sim::ItemTake{.seconds = 1.0, .walk = 1000, .hp = 5, .gives = {}, .cures = {}};
    PC::InventorySnapshot inventory;
    inventory.own = ShippedOwn();
    const PC::InventoryRow nails{1, 3, Shipped(rules, 41, "nail_ammo", 20U)};
    const auto offered = [&](const std::optional<PC::InventoryRow>& row, const bool playing = true) { return PC::UseOffered(rules, inventory, row, playing); };
    CHECK_MESSAGE(offered(nails), "[pvp-invui-use]");
    CHECK_MESSAGE(!offered(std::nullopt), "[pvp-invui-use] none selected");
    CHECK_MESSAGE(!offered(PC::InventoryRow{1, 1, Shipped(rules, 42, "nailer_v2")}), "[pvp-invui-use] one that is not used");
    CHECK_MESSAGE(!offered(nails, false), "[pvp-invui-use] before the game begins");
    inventory.searched = {Filled(5, 3)};
    CHECK_MESSAGE(offered(nails), "[pvp-invui-use] one's own, something opened");
    CHECK_MESSAGE(!offered(PC::InventoryRow{5, 1, nails.item}), "[pvp-invui-use-where] what is searched");
    inventory.searched.clear();
    inventory.stash = true;
    CHECK_MESSAGE(!offered(nails), "[pvp-invui-use-where] at the stash");
    inventory.stash = false;
    rules.tables.playerActions.useItems = false;
    CHECK_MESSAGE(!offered(nails), "[pvp-invui-use-where] where nothing is used");
}

TEST_CASE("client: inventory: what an item that is used says is its own numbers: they change, it changes; one that is not used says none") {
    namespace sim = object_fps_pvp::sim;
    const present::UiLines lines = ShippedLines();
    const auto game = object_fps_pvp::test::ContentAsShipped();
    const auto item = [&](const std::string& id) { return *std::ranges::find(game->items, id, &sim::ItemDefinition::id); };
    const auto says = [&](const sim::ItemDefinition& of) { return present::TooltipOf(lines, of, 0, 1, {}, game->effects).use.value_or("(none)"); };
    sim::ItemDefinition bandage = item("bandage");
    REQUIRE((bandage.take && bandage.take->cures.size() == 1U));
    bandage.take->hp = 35;
    bandage.take->seconds = 1.5;
    CHECK_MESSAGE(says(bandage) == "体力 +35、出血を治す\n使うのに 1.5 秒", "[pvp-use-text] " << says(bandage));
    CHECK_MESSAGE(!present::TooltipOf(present::UiLines{}, bandage, 0, 1, {}, game->effects).use, "[pvp-use-text] no line of it written: none, not an empty one");
    sim::ItemDefinition tonic = item("swift_tonic");
    REQUIRE((tonic.take && tonic.take->gives.size() == 1U));
    tonic.take->seconds = 4.0;
    tonic.take->gives[0].seconds = 12.0;
    CHECK_MESSAGE(says(tonic) == "移動が速い（12 秒）\n使うのに 4 秒", "[pvp-use-text] " << says(tonic));
    CHECK_MESSAGE(says(item("nail_ammo")) == "(none)", "[pvp-use-text] " << says(item("nail_ammo")));
}
