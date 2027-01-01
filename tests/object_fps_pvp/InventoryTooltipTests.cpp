// The inventory's hover tooltip (present/InventoryTooltip.hpp; inventory-i4-ui declaration 4.5): it shows once the
// pointer has stayed over one item for the delay, the wait begun again by another item or a move past the re-arm
// distance; it goes right of and below the pointer, flipped past an edge, against the edge when neither side has room;
// it says the item's label and its description when it has one.
#include <doctest/doctest.h>

#include "object_fps_pvp/present/InventoryTooltip.hpp"

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

using namespace object_fps_pvp::present;
namespace sim = object_fps_pvp::sim;

namespace {

TooltipHover Over(const std::uint64_t holder, const std::uint32_t slot, const float x, const float y) { return TooltipHover{holder, slot, x, y}; }

} // namespace

TEST_CASE("inventory tooltip: shown once the pointer stays over one item for the delay; another item or a move past 5 px waits again") {
    const TooltipSettings settings;
    TooltipWait wait = FollowHover({}, Over(7, 1, 100.0F, 100.0F), 10.0, settings);
    CHECK_MESSAGE(!TooltipShows(wait, 10.49, settings), "[pvp-i4u-tip-delay] not before the delay");
    CHECK_MESSAGE(TooltipShows(wait, 10.5, settings), "[pvp-i4u-tip-delay] at the delay");
    // A move within 5 px: the wait goes on.
    wait = FollowHover(wait, Over(7, 1, 103.0F, 104.0F), 10.3, settings);
    CHECK_MESSAGE(TooltipShows(wait, 10.5, settings), "[pvp-i4u-tip-rearm] 5 px or less keeps the wait");
    // Past 5 px: it begins again.
    wait = FollowHover(wait, Over(7, 1, 106.0F, 100.0F), 10.6, settings);
    CHECK_MESSAGE(!TooltipShows(wait, 10.6, settings), "[pvp-i4u-tip-rearm] past 5 px waits again");
    CHECK_MESSAGE(TooltipShows(wait, 11.1, settings), "[pvp-i4u-tip-rearm] the delay from the move");
    // Another slot of the same holder, at the same point: it begins again.
    wait = FollowHover(wait, Over(7, 2, 106.0F, 100.0F), 11.2, settings);
    CHECK_MESSAGE(!TooltipShows(wait, 11.5, settings), "[pvp-i4u-tip-rearm] another slot waits again");
    // Over no item (or dragging): none.
    wait = FollowHover(wait, std::nullopt, 12.0, settings);
    CHECK_MESSAGE(!TooltipShows(wait, 20.0, settings), "[pvp-i4u-tip-none] over no item");
    // The delay is the settings'.
    TooltipSettings slow;
    slow.delaySeconds = 2.0;
    wait = FollowHover({}, Over(1, 1, 0.0F, 0.0F), 0.0, slow);
    CHECK(!TooltipShows(wait, 1.9, slow));
    CHECK(TooltipShows(wait, 2.0, slow));
}

TEST_CASE("inventory tooltip: right of and below the pointer; flipped past the right or bottom edge; against the edge when neither side has room") {
    const TooltipSettings settings;
    const std::array<float, 2> page{1280.0F, 720.0F};
    const std::array<float, 2> size{200.0F, 100.0F};
    CHECK_MESSAGE((PlaceTooltip({100.0F, 100.0F}, size, page, settings) == std::array<float, 2>{116.0F, 116.0F}), "[pvp-i4u-tip-place] by the offset");
    CHECK_MESSAGE((PlaceTooltip({1200.0F, 100.0F}, size, page, settings) == std::array<float, 2>{984.0F, 116.0F}), "[pvp-i4u-tip-flip] past the right edge");
    CHECK_MESSAGE((PlaceTooltip({100.0F, 650.0F}, size, page, settings) == std::array<float, 2>{116.0F, 534.0F}), "[pvp-i4u-tip-flip] past the bottom");
    // Too wide for either side of the pointer: against the right edge; wider than the page: against the left.
    CHECK_MESSAGE((PlaceTooltip({300.0F, 100.0F}, {1000.0F, 100.0F}, page, settings) == std::array<float, 2>{280.0F, 116.0F}),
                  "[pvp-i4u-tip-edge] against the right edge");
    CHECK_MESSAGE((PlaceTooltip({300.0F, 100.0F}, {1400.0F, 100.0F}, page, settings) == std::array<float, 2>{0.0F, 116.0F}),
                  "[pvp-i4u-tip-edge] against the left edge");
}

TEST_CASE("inventory tooltip: the item's label and description, the swatch its look's colour; no description, no line") {
    UiLines lines;
    lines.texts[static_cast<std::size_t>(UiLine::ItemCount)] = "{name} ×{count}";
    lines.texts[static_cast<std::size_t>(UiLine::ItemRounds)] = "{name}（{rounds}）";
    sim::ItemDefinition nail;
    nail.id = "nail_ammo";
    nail.name = {"item.nail_ammo.name", "釘"};
    nail.description = sim::ItemLine{"item.nail_ammo.description", "ネイラーの弾"};
    const std::vector<sim::ItemLook> looks{{"nail_ammo", {0.1F, 0.2F, 0.3F}}};
    const TooltipContent stack = TooltipOf(lines, nail, 0, 40, looks);
    CHECK_MESSAGE(stack.label == "釘 ×40", "[pvp-i4u-tip-content] " << stack.label);
    CHECK_MESSAGE(stack.description == std::optional<std::string>{"ネイラーの弾"}, "[pvp-i4u-tip-content]");
    CHECK_MESSAGE((stack.swatch == std::array<float, 3>{0.1F, 0.2F, 0.3F}), "[pvp-i4u-tip-content] the look's colour");
    sim::ItemDefinition nailer;
    nailer.id = "nailer_v2";
    nailer.name = {"item.nailer_v2.name", "ネイラー"};
    const TooltipContent weapon = TooltipOf(lines, nailer, 12, 0, looks);
    CHECK_MESSAGE(weapon.label == "ネイラー（12）", "[pvp-i4u-tip-content] " << weapon.label);
    CHECK_MESSAGE(!weapon.description.has_value(), "[pvp-i4u-tip-content] no description, no line");
    const sim::ItemLook fallback;
    CHECK_MESSAGE((weapon.swatch == std::array<float, 3>{fallback.color.x, fallback.color.y, fallback.color.z}), "[pvp-i4u-tip-content] no look: the default");
}

TEST_CASE("inventory tooltip: what using the item does, part by part, and how long it takes; an item that is not used, or no words for it: nothing") {
    UiLines lines;
    const auto words = [&](const UiLine line, const char* text) { lines.texts[static_cast<std::size_t>(line)] = text; };
    words(UiLine::ItemUseHp, "HP +{points}");
    words(UiLine::ItemUseCures, "cures {effect}");
    words(UiLine::ItemUseFor, "{effect} ({seconds} s)");
    words(UiLine::ItemUseAnd, "{before}, {then}");
    words(UiLine::ItemUseSeconds, "takes {seconds} s");
    const std::vector<sim::EffectDefinition> effects{{.id = "bleeds", .name = {"effect.bleeds.name", "Bleeding"}, .every = {}, .changes = {}},
                                                     {.id = "swift", .name = {"effect.swift.name", "Swift"}, .every = {}, .changes = {}}};
    sim::ItemTake take{.seconds = 1.5, .walk = 500, .hp = 20, .gives = {{{"swift", 1}, 5.0}}, .cures = {{"bleeds", 0}}};
    CHECK_MESSAGE(UseText(lines, take, effects) == "HP +20, cures Bleeding, Swift (5 s)\ntakes 1.5 s", "[pvp-use-words] " << UseText(lines, take, effects));
    // An effect the content has none of reads as its id; one that lasts until it is cured says no time.
    take = {.seconds = 3.0, .walk = 500, .hp = std::nullopt, .gives = {{{"swift", 1}, std::nullopt}}, .cures = {{"not_an_effect", std::nullopt}}};
    CHECK_MESSAGE(UseText(lines, take, effects) == "cures not_an_effect, Swift\ntakes 3 s", "[pvp-use-words] " << UseText(lines, take, effects));
    // Nothing but how long, and nothing but what.
    take = {.seconds = 3.0, .walk = 500, .hp = std::nullopt, .gives = {}, .cures = {}};
    CHECK_MESSAGE(UseText(lines, take, effects) == "takes 3 s", "[pvp-use-words] " << UseText(lines, take, effects));
    lines.texts[static_cast<std::size_t>(UiLine::ItemUseSeconds)].reset();
    take.hp = 20;
    CHECK_MESSAGE(UseText(lines, take, effects) == "HP +20", "[pvp-use-words] no line of how long: " << UseText(lines, take, effects));
    // In the tooltip: of an item that is used alone, and no empty line of it.
    sim::ItemDefinition item;
    item.id = "bandage";
    item.name = {"item.bandage.name", "Bandage"};
    CHECK_MESSAGE(!TooltipOf(lines, item, 0, 1, {}, effects).use.has_value(), "[pvp-use-words] not used");
    item.take = take;
    CHECK_MESSAGE(TooltipOf(lines, item, 0, 1, {}, effects).use == std::optional<std::string>{"HP +20"}, "[pvp-use-words]");
    CHECK_MESSAGE(!TooltipOf(UiLines{}, item, 0, 1, {}, effects).use.has_value(), "[pvp-use-words] no words");
}

TEST_CASE("inventory settings: ui/inventory.json gives the tooltip's delay, re-arm and offset; without a tooltip none shows; a wrong file is an error") {
    std::string error;
    const auto read = ParseInventorySettings(R"({"version": 6, "double_click_seconds": 0.4, "tooltip": {"delay_seconds": 0.8, "rearm_pixels": 3, "offset_pixels": [10, 12]}})", error);
    REQUIRE_MESSAGE(read.has_value(), error);
    REQUIRE(read->tooltip.has_value());
    CHECK(read->tooltip->delaySeconds == doctest::Approx(0.8));
    CHECK(read->tooltip->rearmPixels == doctest::Approx(3.0));
    REQUIRE_MESSAGE(read->doubleClickSeconds.has_value(), "[pvp-window-double]");
    CHECK_MESSAGE(*read->doubleClickSeconds == doctest::Approx(0.4), "[pvp-window-double]");
    CHECK(read->tooltip->offsetPixels == std::array<float, 2>{10.0F, 12.0F});
    CHECK_MESSAGE(LeftOut(*read) == std::vector<std::string>{"the places and grids (the inventory shows no slot)"}, "[pvp-invui-layout-left-out]");
    const auto none = ParseInventorySettings(R"({"version": 6})", error);
    REQUIRE_MESSAGE(none.has_value(), error);
    CHECK_MESSAGE((LeftOut(*none) == std::vector<std::string>{"the tooltip (no tooltip shows)", "double_click_seconds (no double click opens a pack's window)", "the places and grids (the inventory shows no slot)"}),
                  "[pvp-i4u-tip-left-out]");
    CHECK(!ParseInventorySettings(R"({"version": 5})", error));
    CHECK(!ParseInventorySettings(R"({"version": 6, "tooltip": {"delay_seconds": -1, "rearm_pixels": 3, "offset_pixels": [10, 12]}})", error));
    CHECK(!ParseInventorySettings(R"({"version": 6, "tooltip": {"delay_seconds": 1, "rearm_pixels": 3, "offset_pixels": [10]}})", error));
    CHECK(!ParseInventorySettings(R"({"version": 6, "extra": 1})", error));
    CHECK_MESSAGE(!ParseInventorySettings(R"({"version": 6, "double_click_seconds": -1})", error), "[pvp-window-double]");
}

TEST_CASE("inventory settings: where the slots stand: a slot's list and places, the grids' columns, rows and step; a wrong one is an error") {
    const auto text = [&](const std::string& places, const std::string& pocket) {
        const std::string grid = R"({"columns": 6, "rows": 3, "step": [128, 100]})";
        return R"({"version": 6, "places": {)" + places + R"(}, "carried": {"at": [7, 8], "at_opened": [9, 10]}, "window": {"at": [21, 22], "at_opened": [23, 24]}, "corpse": {"pocket": [11, 12], "pack": [13, 14]}, "grids": {"pocket": )" + pocket + R"(, "pack": )" +
               grid + R"(, "opened": )" + grid + "}}";
    };
    const std::string pocket = R"({"columns": 6, "rows": 1, "step": [128, 128]})";
    std::string error;
    const auto read = ParseInventorySettings(text(R"("primary": {"list": "weapon", "at": [1, 2], "at_corpse": [5, 6]}, "backpack": {"list": "gear", "at": [3, 4], "at_corpse": [7, 8], "at_searched": [9, 1]})", pocket), error);
    REQUIRE_MESSAGE(read.has_value(), error);
    REQUIRE(read->layout.has_value());
    const InventoryLayout& layout = *read->layout;
    REQUIRE((layout.PlaceOf("primary") != nullptr && layout.PlaceOf("backpack") != nullptr));
    CHECK((*layout.PlaceOf("primary") == SlotPlace{"primary", SlotList::Weapon, {1, 2}, {5, 6}, std::nullopt}));
    CHECK_MESSAGE((*layout.PlaceOf("backpack") == SlotPlace{"backpack", SlotList::Gear, {3, 4}, {7, 8}, std::array<float, 2>{9, 1}}), "[pvp-corpse-parts] a corpse's place, and one while searching");
    CHECK_MESSAGE((layout.corpse == CorpsePlace{{11, 12}, {13, 14}}), "[pvp-corpse-parts]");
    CHECK(layout.PlaceOf("pocket_1") == nullptr);
    CHECK_MESSAGE((layout.carried == CarriedPlace{{7, 8}, {9, 10}}), "[pvp-carried-place]");
    CHECK_MESSAGE((layout.window == WindowPlace{{21, 22}, {23, 24}}), "[pvp-window-place]");
    CHECK((layout.pocket == SlotGrid{6, 1, {128, 128}}));
    CHECK(PageSize(layout.pack) == 18U);
    CHECK_MESSAGE((PlaceIn(layout.pack, 8) == std::array<float, 2>{256.0F, 100.0F}), "[pvp-invui-grid] the third of the second row");
    const auto wrong = [&](const std::string& json) { return !ParseInventorySettings(json, error).has_value(); };
    CHECK(wrong(text(R"("primary": {"list": "pocket", "at": [1, 2], "at_corpse": [1, 2]})", pocket)));
    CHECK(wrong(text(R"("primary": {"list": "weapon", "at_corpse": [1, 2]})", pocket)));
    CHECK_MESSAGE(wrong(text(R"("primary": {"list": "weapon", "at": [1, 2]})", pocket)), "[pvp-corpse-parts] a slot of no place on a corpse");
    CHECK_MESSAGE(wrong(R"({"version": 6, "corpse": {"pocket": [11, 12], "pack": [13, 14]}})"), "[pvp-corpse-parts] without the rest");
    CHECK(wrong(text(R"("primary": {"list": "weapon", "at": [-1, 2], "at_corpse": [1, 2]})", pocket)));
    CHECK(wrong(text("", R"({"columns": 0, "rows": 1, "step": [128, 128]})")));
    CHECK(wrong(text("", R"({"columns": 65, "rows": 1, "step": [128, 128]})")));
    CHECK_MESSAGE(wrong(R"({"version": 6, "places": {}})"), "places without the rest");
    CHECK_MESSAGE(wrong(R"({"version": 6, "carried": {"at": [7, 8], "at_opened": [9, 10]}})"), "[pvp-carried-place] the carried without the rest");
    CHECK_MESSAGE(wrong(R"({"version": 6, "window": {"at": [7, 8], "at_opened": [9, 10]}})"), "[pvp-window-place] the window without the rest");
    CHECK_MESSAGE(wrong(text(R"("primary": {"list": "weapon", "at": [1, 2], "at_corpse": [1, 2], "at_opened": [3, 4]})", pocket)), "[pvp-carried-place] no place at the stash");
    for (const char* carried : {R"({"at": [7, 8]})", R"({"at": [7, 8], "at_opened": [9, 10], "at_stash": [1, 2]})"}) {
        std::string json = text("", pocket);
        const std::string good = R"({"at": [7, 8], "at_opened": [9, 10]})";
        CHECK_MESSAGE(wrong(json.replace(json.find(good), good.size(), carried)), "[pvp-carried-place] " << carried);
    }
    {
        std::string json = text("", pocket);
        const std::string good = R"("pack": [13, 14]})";
        CHECK_MESSAGE(wrong(json.replace(json.find(good), good.size(), R"("pack": [13, 14], "weapon": [1, 2]})")), "[pvp-corpse-parts] a part a corpse's place has none of");
    }
    CHECK(!wrong(text("", pocket)));
}
