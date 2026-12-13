// The inventory's hover tooltip (present/InventoryTooltip.hpp; inventory-i4-ui declaration 4.5): it shows once the
// pointer has stayed over one item for the delay, the wait begun again by another item or a move past the re-arm
// distance; it goes right of and below the pointer, flipped past an edge, against the edge when neither side has room;
// it says the item's label and its description when it has one.
#include <doctest/doctest.h>

#include "object_fps_pvp/present/InventoryTooltip.hpp"

#include <array>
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

TEST_CASE("inventory settings: ui/inventory.json gives the tooltip's delay, re-arm and offset; without a tooltip none shows; a wrong file is an error") {
    std::string error;
    const auto read = ParseInventorySettings(R"({"version": 1, "tooltip": {"delay_seconds": 0.8, "rearm_pixels": 3, "offset_pixels": [10, 12]}})", error);
    REQUIRE_MESSAGE(read.has_value(), error);
    REQUIRE(read->tooltip.has_value());
    CHECK(read->tooltip->delaySeconds == doctest::Approx(0.8));
    CHECK(read->tooltip->rearmPixels == doctest::Approx(3.0));
    CHECK(read->tooltip->offsetPixels == std::array<float, 2>{10.0F, 12.0F});
    CHECK(LeftOut(*read).empty());
    const auto none = ParseInventorySettings(R"({"version": 1})", error);
    REQUIRE_MESSAGE(none.has_value(), error);
    CHECK_MESSAGE(LeftOut(*none) == std::vector<std::string>{"the tooltip (no tooltip shows)"}, "[pvp-i4u-tip-left-out]");
    CHECK(!ParseInventorySettings(R"({"version": 2})", error));
    CHECK(!ParseInventorySettings(R"({"version": 1, "tooltip": {"delay_seconds": -1, "rearm_pixels": 3, "offset_pixels": [10, 12]}})", error));
    CHECK(!ParseInventorySettings(R"({"version": 1, "tooltip": {"delay_seconds": 1, "rearm_pixels": 3, "offset_pixels": [10]}})", error));
    CHECK(!ParseInventorySettings(R"({"version": 1, "extra": 1})", error));
}
