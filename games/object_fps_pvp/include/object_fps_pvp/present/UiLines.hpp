#pragma once

#include "object_fps_pvp/sim/ItemDefinition.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace object_fps_pvp::present {

// The texts of the game's interface (ui/lines.json; focus-card declaration 3.3): each a line id and its text, the text
// with placeholders ({name}) the game fills. Presentation only: no rule reads them, the rules digest does not take them.
// A line's id says what it is by its first part: prompt.* what the card under the crosshair says a key does now (the key
// itself beside it), or why it does nothing, item.* how an item reads,
// refusal.* why a request did nothing (refusal.item.<ItemRefusal's name in snake_case>: what happened, not what to do),
// slot.<slot's name> how a slot reads (inventory-i4-ui declaration 4.4: the slot's name as its holder's data writes it,
// the character's equipment slots and the containers' slots; no placeholder), holder.<name> what a holder standing in the
// World is called (container-on-object declaration 2.3: the name's id as its data writes it, world::DisplayName; no
// placeholder), monster.<character's name> what a monster whose health shows on the screen is called there (pvp-boss
// declaration 6.1; no placeholder), console.* what the developer console says of the game (its answers to what was typed are its own:
// client/Console.cpp), settings.* what the settings page says.
//
//   { "version": 1, "lines": [ { "line": "prompt.pickup", "text": "拾う" },
//                              { "line": "item.count", "text": "{name} ×{count}" },
//                              { "line": "slot.pocket_1", "text": "所持品 1" } ] }

// The lines the game knows. Another line: a value here and its row in the table (UiLines.cpp).
enum class UiLine : std::uint8_t {
    DoorOpen,        // prompt.door.open
    DoorClose,       // prompt.door.close
    SwitchOn,        // prompt.switch.on (turns it on)
    SwitchOff,       // prompt.switch.off
    Pickup,          // prompt.pickup
    PickupFull,      // prompt.pickup.full
    PickupHold,      // prompt.pickup.hold (where a tap searches it)
    Search,          // prompt.search
    HoldStopped,     // prompt.hold.stopped (a pickup's hold ended before its time)
    HoldFailed,      // prompt.hold.failed (asked for, and it did not come)
    Reload,          // prompt.reload
    NoRounds,        // prompt.no_rounds (in the weapon nor on the player)
    Merchant,        // prompt.merchant
    Stash,           // prompt.stash
    Deploy,          // prompt.deploy
    DeployTogether,  // prompt.deploy.together: {ready}, {needed}
    DeployAlone,     // prompt.deploy.alone (a single player come from a multiplayer game)
    Extract,         // prompt.extract
    ItemCount,       // item.count: {name}, {count}
    ItemRounds,      // item.rounds: {name}, {rounds}
    ItemLeft,        // item.left: {count} (what of a stack stayed where it was)
    ItemMissed,      // item.missed (a drag released on no slot)
    ItemDrop,        // item.drop: what X does with the item selected (to the ground)
    ItemWear,        // item.wear: {item} (dragged where letting it go wears it)
    ItemWearTaken,   // item.wear.taken: {item} (dragged there, one's own worn already)
    ItemNotHere,     // item.not_here: {item} (dragged over a slot it does not go in)
    ItemWornFirst,   // item.worn_first: {item} (one's own worn, which is put down first)
    ItemHolds,       // item.holds (others are in the item)
    ItemWindow,      // item.window: {item}, {place} (the title of the window of what is in it)
    ItemPlaceOf,     // item.place_of: {holder}, {slot} (a place there in another's)
    ItemPutAway,     // item.put_away: ... on a page of the save (into the stash)
    // refusal.item.*: one for each world::ItemRefusal, in its order (RefusalLine).
    RefusalNoPlayer,
    RefusalNotPlaying,
    RefusalNotAlive,
    RefusalGone,
    RefusalOutOfReach,
    RefusalNoSuchSlot,
    RefusalWrongKind,
    RefusalCycle,
    RefusalTooDeep,
    RefusalSlotTaken,
    RefusalBadCount,
    RefusalNotRevealed,
    RefusalWornFromSave,
    RefusalNotEmpty,
    RefusalNotAllowedHere,
    // refusal.stash.*: why the stash page moved nothing, where no item's refusal says it.
    StashNoEntry,       // refusal.stash.no_entry
    StashUnknownItem,   // refusal.stash.unknown_item: {item}
    StashBadState,      // refusal.stash.bad_state: {item}, {reason}
    StashNoSlot,        // refusal.stash.no_slot
    StashNoRoom,        // refusal.stash.no_room
    StashCarriedStage,  // refusal.stash.carried_stage (a stage that takes the carried items)
    StashUnsettled,     // refusal.stash.unsettled (the carried items are in a Match still open)
    // stash.*: what a move of the stash page says, and how many items the stash has.
    StashPutAway,  // stash.put_away: {item}
    StashMoved,    // stash.moved: {item}, {slot}
    StashCount,    // stash.count: {count}
    TeamWait,      // team.wait: {settled}, {connected} (the others' rounds waited for)
    TeamLeave,     // team.leave: what leaving them means
    // console.*: a check turned on with nothing in the game to outline now: what it outlines, once there is one.
    ConsoleNoHitShapes,  // console.no_hit_shapes
    ConsoleNoUsables,    // console.no_usables
    SettingsDeveloperOn,  // settings.developer.on: {folder} (the developer mode turned on: what it does, and where)
    Count,         // not a line: how many there are
};
inline constexpr std::size_t kUiLines = static_cast<std::size_t>(UiLine::Count);

// A line's id (what the file names it by).
[[nodiscard]] std::string_view LineId(UiLine line) noexcept;

// What the file writes: each line's text (none: the file does not write it, and what it says does not show), and each
// slot's, holder's and monster's (slot.<name>, holder.<name>, monster.<name>: by the name; one not there does not show its
// name).
struct UiLines final {
    std::array<std::optional<std::string>, kUiLines> texts{};
    std::map<std::string, std::string, std::less<>> slots;
    std::map<std::string, std::string, std::less<>> holders;
    std::map<std::string, std::string, std::less<>> monsters;
};

// The longest text, in bytes.
inline constexpr std::size_t kMaxUiTextBytes = 256;

// Parses ui/lines.json (version 1); nullopt with an error naming the line otherwise: a line the game does not know (a
// slot.<name>, holder.<name> or monster.<name> whose name is not of a to z, 0 to 9 and _), a line twice, a member other than line and text, a text not
// of 1 to 256 bytes, or a placeholder the line does not have (or a brace that opens or closes none).
[[nodiscard]] std::optional<UiLines> ParseUiLines(const std::string& text, std::string& error);

// What the file does not write, one line each: the line and so what does not show.
[[nodiscard]] std::vector<std::string> LeftOut(const UiLines& lines);

// Of the slots given (the game's: the character's and the containers'), those whose slot.<name> the file does not write,
// one line each.
[[nodiscard]] std::vector<std::string> LeftOutSlots(const UiLines& lines, std::span<const std::string> slots);

// ... of the holders' names given, those whose holder.<name> the file does not write.
[[nodiscard]] std::vector<std::string> LeftOutHolders(const UiLines& lines, std::span<const std::string> names);

// ... of the characters' names given, those whose monster.<name> the file does not write.
[[nodiscard]] std::vector<std::string> LeftOutMonsters(const UiLines& lines, std::span<const std::string> names);

// How a slot reads (its slot.<name>); nullopt: the file does not write it.
[[nodiscard]] std::optional<std::string> SlotLabel(const UiLines& lines, std::string_view slot);
// How a holder reads (its holder.<name>); nullopt: the file does not write it.
[[nodiscard]] std::optional<std::string> HolderLabel(const UiLines& lines, std::string_view name);
// How a monster of a character reads (its monster.<name>); nullopt: the file does not write it.
[[nodiscard]] std::optional<std::string> MonsterLabel(const UiLines& lines, std::string_view character);

// A placeholder's value.
struct Filled final {
    std::string_view placeholder;
    std::string value;
};

// The line's text with each of its placeholders replaced by its value (every placeholder the line has is given: the
// program's error otherwise); nullopt: the file does not write the line.
[[nodiscard]] std::optional<std::string> Say(const UiLines& lines, UiLine line, std::span<const Filled> values);
[[nodiscard]] std::optional<std::string> Say(const UiLines& lines, UiLine line, std::initializer_list<Filled> values);

// How an item reads with its count (a stack's) or its rounds (a weapon's; 0: neither, as a save writes them): item.count
// or item.rounds with its name, or the name alone (neither, or the file does not write that line).
[[nodiscard]] std::string ItemLabel(const UiLines& lines, std::string_view name, std::uint32_t rounds, std::uint32_t count);

// The name an item of the table reads as (its name's text); an id not in the table, the id itself (a save's item the
// game no longer has).
[[nodiscard]] std::string ItemName(const std::vector<sim::ItemDefinition>& items, std::string_view id);

} // namespace object_fps_pvp::present
