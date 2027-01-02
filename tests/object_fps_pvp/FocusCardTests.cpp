#include <doctest/doctest.h>

#include "object_fps_pvp/present/FocusCard.hpp"
#include "object_fps_pvp/present/UiLines.hpp"
#include "object_fps_pvp/sim/ItemDefinition.hpp"

#include <array>
#include <fstream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace {
using namespace object_fps_pvp::present;

std::string Shipped(const std::string& path) {
    std::ifstream file(std::string(PVP_CONTENT_ROOT) + "/" + path, std::ios::binary);
    REQUIRE(file);
    std::stringstream text;
    text << file.rdbuf();
    return text.str();
}

// A lines file of the entries given ({line, text} each).
std::string LinesText(const std::vector<std::pair<std::string, std::string>>& entries) {
    std::string text = R"({"version": 1, "lines": [)";
    for (std::size_t i = 0; i < entries.size(); ++i) {
        text += (i == 0 ? "" : ", ") + std::string(R"({"line": ")") + entries[i].first + R"(", "text": ")" + entries[i].second + R"("})";
    }
    return text + "]}";
}

UiLines Read(const std::string& text) {
    std::string error;
    auto lines = ParseUiLines(text, error);
    REQUIRE_MESSAGE(lines.has_value(), error);
    return *lines;
}
} // namespace

TEST_CASE("UI lines: the shipped file says every line the game knows; a line's placeholders are filled in place") {
    const UiLines lines = Read(Shipped("ui/lines.json"));
    CHECK_MESSAGE(LeftOut(lines).empty(), "[pvp-ui-lines-shipped]");
    CHECK_MESSAGE(Say(lines, UiLine::DoorOpen, {}) == std::optional<std::string>{"開ける"}, "[pvp-ui-lines-say]");
    CHECK_MESSAGE(Say(lines, UiLine::PickupFull, {}) == std::optional<std::string>{"持ちきれない"}, "[pvp-ui-lines-say] no placeholder");
    CHECK_MESSAGE(Say(lines, UiLine::DeployTogether, {{"ready", "1"}, {"needed", "2"}}) ==
                      std::optional<std::string>{"出発する（1/2 人）"},
                  "[pvp-ui-lines-say] several, each in its place");
    // Each id is its line's.
    CHECK(LineId(UiLine::DoorOpen) == "prompt.door.open");
    CHECK(LineId(UiLine::ItemRounds) == "item.rounds");
}

// What the player is told either way (an end, a failure): a line left out says its id rather than nothing.
TEST_CASE("UI lines: a line told is filled as one said; left out, it is its id") {
    const UiLines lines = Read(LinesText({{"end.timeout", "切れました"}, {"end.refused.why", "断られました（{detail}）"}}));
    CHECK_MESSAGE(Tell(lines, UiLine::EndTimeout) == "切れました", "[pvp-ui-lines-tell]");
    CHECK_MESSAGE(Tell(lines, UiLine::EndRefusedWhy, {{"detail", "満員"}}) == "断られました（満員）", "[pvp-ui-lines-tell]");
    CHECK_MESSAGE(Tell(lines, UiLine::EndRefused) == "end.refused", "[pvp-ui-lines-tell-left-out]");
    CHECK_MESSAGE(Tell(lines, UiLine::EndMap, {{"why", "x"}}) == "end.map", "[pvp-ui-lines-tell-left-out] its values are not shown");
}

// Why the stash page moved nothing: these lines have nothing to fill (one said to have a placeholder is a program's error).
TEST_CASE("UI lines: the stash's refusals without a placeholder are said as the file writes them") {
    const UiLines lines = Read(Shipped("ui/lines.json"));
    CHECK_MESSAGE(Say(lines, UiLine::StashNoEntry, {}) == std::optional<std::string>{"選んだ物がありません"}, "[pvp-stash-refusal-lines]");
    CHECK_MESSAGE(Say(lines, UiLine::StashCarriedStage, {}) == std::optional<std::string>{"ここでは使えません"}, "[pvp-stash-refusal-lines]");
    CHECK_MESSAGE(Say(lines, UiLine::StashUnsettled, {}) == std::optional<std::string>{"前の対戦の持ち物がまだ確定していません。ゲームを起動し直してください"},
                  "[pvp-stash-refusal-lines]");
}

TEST_CASE("UI lines: a line left out does not show and is named; a placeholder twice or at the ends is filled each time") {
    const UiLines lines = Read(LinesText({{"item.left", "{count}{count}"}, {"item.count", "{count} {name}"}}));
    CHECK_MESSAGE(!Say(lines, UiLine::DoorOpen, {}).has_value(), "[pvp-ui-lines-left-out] not shown");
    const auto left = LeftOut(lines);
    CHECK_MESSAGE(left.size() == kUiLines - 2, "[pvp-ui-lines-left-out] each missing line once");
    CHECK_MESSAGE(left.front() == "the line prompt.door.open", "[pvp-ui-lines-left-out] " << left.front());
    CHECK_MESSAGE(Say(lines, UiLine::ItemLeft, {{"count", "7"}}) == std::optional<std::string>{"77"}, "[pvp-ui-lines-say] twice, at both ends");
    CHECK_MESSAGE(Say(lines, UiLine::ItemCount, {{"name", "釘"}, {"count", "3"}}) == std::optional<std::string>{"3 釘"}, "[pvp-ui-lines-say] in its order");
    // An item's label: the count's line, the rounds' line, or the name alone (and the name alone without the line).
    CHECK_MESSAGE(ItemLabel(lines, "釘", 0, 3) == "3 釘", "[pvp-item-label] a stack");
    CHECK_MESSAGE(ItemLabel(lines, "AK", 30, 0) == "AK", "[pvp-item-label] without the rounds' line, the name");
    CHECK_MESSAGE(ItemLabel(lines, "AK", 0, 0) == "AK", "[pvp-item-label] neither");
    const UiLines shipped = Read(Shipped("ui/lines.json"));
    CHECK_MESSAGE(ItemLabel(shipped, "AK", 30, 0) == "AK（30）", "[pvp-item-label] rounds");
    CHECK_MESSAGE(ItemLabel(shipped, "釘", 30, 60) == "釘 ×60", "[pvp-item-label] a stack's count first");
}

TEST_CASE("UI lines: what a lines file may not say is refused, naming it") {
    const std::vector<std::pair<std::string, std::string>> refused = {
        {R"({"version": 2, "lines": []})", "unsupported version"},
        {R"({"version": 1, "lines": {}})", "lines is not an array"},
        {R"({"version": 1})", "lines"},
        {R"({"version": 1, "lines": ["prompt.pickup"]})", "lines[0]"},
        {LinesText({{"prompt.unknown", "x"}}), "lines[0]: the line 'prompt.unknown' is not one the game knows"},
        {LinesText({{"prompt.pickup", "a"}, {"prompt.pickup", "b"}}), "lines[1]: the line 'prompt.pickup' is written twice"},
        {LinesText({{"prompt.pickup", ""}}), "lines[0].text is 1 to 256 bytes"},
        {LinesText({{"prompt.pickup", std::string(257, 't')}}), "lines[0].text is 1 to 256 bytes"},
        {LinesText({{"prompt.pickup.full", "[{key}] 拾えない"}}), "lines[0].text: the line 'prompt.pickup.full' has no placeholder {key}"},
        {LinesText({{"item.count", "{name} ×{rounds}"}}), "has no placeholder {rounds}"},
        {LinesText({{"item.left", "{count"}}), "lines[0].text has a { that opens no placeholder"},
        {LinesText({{"item.left", "{{count}"}}), "has a { that opens no placeholder"},
        {LinesText({{"prompt.pickup", "key}"}}), "lines[0].text has a } that closes no placeholder"},
        {R"({"version": 1, "lines": [{"line": "prompt.pickup", "text": "x", "color": [1, 1, 1]}]})", "color"},
    };
    for (const auto& [text, named] : refused) {
        CAPTURE(text);
        std::string error;
        CHECK_FALSE_MESSAGE(ParseUiLines(text, error).has_value(), "[pvp-ui-lines-refused] " << text);
        CHECK_MESSAGE(error.find(named) != std::string::npos, "[pvp-ui-lines-refused] " << error << " names " << named);
    }
    std::string error;
    // {} names no placeholder: no line has it, whatever others it has.
    for (std::size_t line = 0; line < kUiLines; ++line) {
        const std::string id(LineId(static_cast<UiLine>(line)));
        CHECK_FALSE_MESSAGE(ParseUiLines(LinesText({{id, "{}"}}), error).has_value(), "[pvp-ui-lines-refused] {} in " << id);
    }
    CHECK_MESSAGE(ParseUiLines(LinesText({{"prompt.pickup", std::string(256, 't')}}), error).has_value(), "[pvp-ui-lines-longest] " << error);
    CHECK_MESSAGE(ParseUiLines(LinesText({}), error).has_value(), "[pvp-ui-lines-left-out] no line is a file too: " << error);
}

TEST_CASE("UI lines: a holder's line is holder.<its name>, apart from the slots'; no placeholder") {
    const UiLines lines = Read(LinesText({{"holder.fridge", "冷蔵庫"}, {"slot.fridge", "枠"}}));
    CHECK_MESSAGE(HolderLabel(lines, "fridge") == std::optional<std::string>{"冷蔵庫"}, "[pvp-holder-line]");
    CHECK_MESSAGE(SlotLabel(lines, "fridge") == std::optional<std::string>{"枠"}, "[pvp-holder-line] a slot of the same name is another line");
    CHECK_MESSAGE(!HolderLabel(lines, "chest").has_value(), "[pvp-holder-line] not written: none");
    const std::vector<std::pair<std::string, std::string>> refused = {
        {LinesText({{"holder.Fridge", "x"}}), "lines[0]: the line 'holder.Fridge' names no holder"},
        {LinesText({{"holder.fridge", "{key}"}}), "has no placeholder {key}"},
        {LinesText({{"holder.fridge", "a"}, {"holder.fridge", "b"}}), "lines[1]: the line 'holder.fridge' is written twice"},
    };
    for (const auto& [text, named] : refused) {
        std::string error;
        CHECK_FALSE_MESSAGE(ParseUiLines(text, error).has_value(), "[pvp-holder-line] " << text);
        CHECK_MESSAGE(error.find(named) != std::string::npos, "[pvp-holder-line] " << error);
    }
}

TEST_CASE("UI lines: a slot's line is slot.<its name>, of any slot; the shipped file names the character's and the backpack's slots") {
    const UiLines lines = Read(LinesText({{"slot.pocket_1", "所持品 1"}, {"slot.armor_2", "鎧 2"}}));
    CHECK_MESSAGE(SlotLabel(lines, "pocket_1") == std::optional<std::string>{"所持品 1"}, "[pvp-i4u-slot-line]");
    CHECK_MESSAGE(SlotLabel(lines, "armor_2") == std::optional<std::string>{"鎧 2"}, "[pvp-i4u-slot-line] a slot the game has no list of");
    CHECK_MESSAGE(!SlotLabel(lines, "pocket_2").has_value(), "[pvp-i4u-slot-line] not written: none");
    const std::vector<std::string> slots{"pocket_1", "pocket_2", "armor_2"};
    CHECK_MESSAGE(LeftOutSlots(lines, slots) == std::vector<std::string>{"the line slot.pocket_2 (the slot's name does not show)"}, "[pvp-i4u-slot-left-out]");
    const UiLines shipped = Read(Shipped("ui/lines.json"));
    std::vector<std::string> shippedSlots{"primary",  "secondary", "pocket_1", "pocket_2", "pocket_3",
                                          "pocket_4", "pocket_5",  "pocket_6", "backpack"};
    for (int n = 1; n <= 18; ++n) shippedSlots.push_back("pack_" + std::to_string(n));
    CHECK_MESSAGE(LeftOutSlots(shipped, shippedSlots).empty(), "[pvp-i4u-slot-line] the shipped slots");
    CHECK(SlotLabel(shipped, "pack_18") == std::optional<std::string>{"バッグ 18"});
    const std::vector<std::pair<std::string, std::string>> refused = {
        {LinesText({{"slot.", "x"}}), "lines[0]: the line 'slot.' names no slot"},
        {LinesText({{"slot.Pocket", "x"}}), "lines[0]: the line 'slot.Pocket' names no slot"},
        {LinesText({{"slot.pocket_1", "{n}"}}), "lines[0].text: the line 'slot.pocket_1' has no placeholder {n}"},
        {LinesText({{"slot.pocket_1", "a"}, {"slot.pocket_1", "b"}}), "lines[1]: the line 'slot.pocket_1' is written twice"},
        {LinesText({{"slot.pocket_1", ""}}), "lines[0].text is 1 to 256 bytes"},
    };
    for (const auto& [text, named] : refused) {
        CAPTURE(text);
        std::string error;
        CHECK_FALSE_MESSAGE(ParseUiLines(text, error).has_value(), "[pvp-i4u-slot-refused] " << text);
        CHECK_MESSAGE(error.find(named) != std::string::npos, "[pvp-i4u-slot-refused] " << error << " names " << named);
    }
}

TEST_CASE("UI lines: an item's name is its definition's text, or its id when no item has it") {
    object_fps_pvp::sim::ItemDefinition nail;
    nail.id = "nail_ammo";
    nail.name = {"item.nail_ammo.name", "釘"};
    nail.counter = {"item.nail_ammo.counter", "本"};
    CHECK_MESSAGE(ItemName({nail}, "nail_ammo") == "釘", "[pvp-item-name-shown]");
    CHECK_MESSAGE(ItemName({nail}, "old_item") == "old_item", "[pvp-item-name-shown] an id no item has (an old save's)");
    const UiLines lines = Read(Shipped("ui/lines.json"));
    CHECK_MESSAGE(ItemCounted(lines, {nail}, "nail_ammo", 12) == "12 本", "[pvp-item-counted]");
    CHECK_MESSAGE(ItemCounted(lines, {nail}, "old_item", 3) == "3", "[pvp-item-counted] an id no item has: the number");
    CHECK_MESSAGE(ItemCounted(Read(LinesText({{"item.left", "{count}"}})), {nail}, "nail_ammo", 3) == "3", "[pvp-item-counted] without its line, the number");
}

TEST_CASE("Focus card settings: the shipped file; without one, no ring; each thing it may not say is refused") {
    std::string error;
    const std::string text = Shipped("ui/focus_card.json");
    const auto shipped = ParseFocusCardSettings(text, error);
    REQUIRE_MESSAGE(shipped.has_value(), error);
    REQUIRE(shipped->ring.has_value());
    const FocusCardSettings::Ring& ring = *shipped->ring;
    CHECK_MESSAGE((ring.radiusPixels == 42.0F && ring.widthPixels == 6.0F && ring.edgePixels == 2.5F && ring.restAlpha == 0.3F && ring.edgeAlpha == 0.7F), "[pvp-focus-card-read]");
    CHECK_MESSAGE((ring.holdColor != ring.reloadColor && ring.useColor != ring.holdColor && ring.useColor != ring.reloadColor), "[pvp-focus-card-read]");
    CHECK_MESSAGE(LeftOut(*shipped).empty(), "[pvp-focus-card-left-out] read: nothing left out");
    CHECK_MESSAGE(LeftOut(FocusCardSettings{}).size() == 1, "[pvp-focus-card-left-out]");
    const std::vector<std::array<std::string, 3>> refused = {
        {R"("version": 4)", R"("version": 3)", "unsupported version"},
        {R"("radius_pixels": 42)", R"("radius_pixels": 0)", "ring.radius_pixels"},
        {R"("width_pixels": 6, )", "", "width_pixels"},
        {R"("rest_alpha": 0.3)", R"("rest_alpha": 1.5)", "ring.rest_alpha"},
        {R"("hold_color": [1.0, 1.0, 1.0])", R"("hold_color": [1.0, 1.0])", "hold_color"},
        {R"("version": 4,)", R"("version": 4, "width": 3,)", "width"},
        {R"("use_color")", R"("used_color")", "use"},
        {R"("edge_alpha": 0.7)", R"("edge_alpha": 0.7, "font": "a")", "font"},
    };
    for (const auto& [replaced, with, named] : refused) {
        std::string changed = text;
        const auto at = changed.find(replaced);
        REQUIRE_MESSAGE(at != std::string::npos, replaced);
        changed.replace(at, replaced.size(), with);
        CHECK_FALSE_MESSAGE(ParseFocusCardSettings(changed, error).has_value(), "[pvp-focus-card-refused] " << with);
        CHECK_MESSAGE(error.find(named) != std::string::npos, "[pvp-focus-card-refused] " << error << " names " << named);
    }
}

TEST_CASE("Focus card: the one thing it says, the first of what there is: a pickup that failed, the thing looked at, another outcome of a hold, a bad effect just got, no round left, a reload") {
    const auto says = [](const auto& change) {
        // Everything at once; the rounds are none here, so that no round left and a reload exclude each other by carried.
        CardMoment moment{.thing = true, .notice = true, .effect = true, .magazine = true, .dry = true, .mayFire = true, .mayReload = true};
        change(moment);
        return CardSaysOf(moment);
    };
    CHECK_MESSAGE(says([](CardMoment& m) { m.failed = true; }) == CardSays::Notice, "[pvp-hud-card-failed]");
    CHECK_MESSAGE(CardSaysOf({}) == CardSays::Nothing, "[pvp-hud-card-nothing] a moment nothing is said of");
    CHECK_MESSAGE(says([](CardMoment&) {}) == CardSays::Thing, "[pvp-hud-card-order] [pvp-hud-card-stopped]");
    CHECK_MESSAGE(says([](CardMoment& m) { m.thing = false; }) == CardSays::Notice, "[pvp-hud-card-order]");
    CHECK_MESSAGE(says([](CardMoment& m) { m.thing = m.notice = false; }) == CardSays::Effect, "[pvp-hud-card-effect]");
    const auto weapon = [&](const auto& change) {
        return says([&](CardMoment& m) {
            m.thing = m.notice = m.effect = false;
            change(m);
        });
    };
    CHECK_MESSAGE(weapon([](CardMoment&) {}) == CardSays::NoRounds, "[pvp-hud-card-order]");
    CHECK_MESSAGE(weapon([](CardMoment& m) { m.dry = false; }) == CardSays::Nothing, "[pvp-hud-card-no-rounds] only when the trigger was pulled");
    CHECK_MESSAGE(weapon([](CardMoment& m) { m.mayFire = false; }) == CardSays::Nothing, "[pvp-hud-card-stage] nothing is fired here");
    CHECK_MESSAGE(weapon([](CardMoment& m) { m.carried = 1; }) == CardSays::Reload, "[pvp-hud-card-reload]");
    CHECK_MESSAGE(weapon([](CardMoment& m) { m.carried = 1, m.dry = m.mayFire = false; }) == CardSays::Reload, "[pvp-hud-card-reload] without a shot");
    CHECK_MESSAGE(weapon([](CardMoment& m) { m.carried = 1, m.reloading = true; }) == CardSays::Nothing, "[pvp-hud-card-reload] under way");
    CHECK_MESSAGE(weapon([](CardMoment& m) { m.carried = 1, m.mayReload = false; }) == CardSays::Nothing, "[pvp-hud-card-stage] nothing is reloaded here");
    CHECK_MESSAGE(weapon([](CardMoment& m) { m.carried = 1, m.rounds = 1; }) == CardSays::Nothing, "[pvp-hud-card-reload] a round left");
    CHECK_MESSAGE(weapon([](CardMoment& m) { m.magazine = false; }) == CardSays::Nothing, "[pvp-hud-card-reload] nothing to load");
}
