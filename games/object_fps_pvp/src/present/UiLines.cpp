#include "object_fps_pvp/present/UiLines.hpp"

#include "data/JsonFields.hpp"

#include "engine/base/Assert.hpp"

#include <algorithm>
#include <stdexcept>

namespace object_fps_pvp::present {

namespace {

// A line the game knows: its id and the placeholders its text may use (and the game gives each time it says it; the rest
// are empty).
struct LineKind final {
    UiLine line = UiLine::Count;
    std::string_view id;
    std::array<std::string_view, 3> placeholders{};

    [[nodiscard]] constexpr std::size_t PlaceholderCount() const {
        return static_cast<std::size_t>(std::ranges::count_if(placeholders, [](const std::string_view name) { return !name.empty(); }));
    }
    [[nodiscard]] constexpr bool Has(const std::string_view name) const { return !name.empty() && std::ranges::find(placeholders, name) != placeholders.end(); }
};

// In UiLine's order.
constexpr std::array<LineKind, kUiLines> kKinds{{
    {UiLine::DoorOpen, "prompt.door.open"},
    {UiLine::DoorClose, "prompt.door.close"},
    {UiLine::SwitchOn, "prompt.switch.on"},
    {UiLine::SwitchOff, "prompt.switch.off"},
    {UiLine::Pickup, "prompt.pickup"},
    {UiLine::PickupFull, "prompt.pickup.full"},
    {UiLine::PickupHold, "prompt.pickup.hold"},
    {UiLine::Search, "prompt.search"},
    {UiLine::HoldStopped, "prompt.hold.stopped"},
    {UiLine::HoldFailed, "prompt.hold.failed"},
    {UiLine::Reload, "prompt.reload"},
    {UiLine::NoRounds, "prompt.no_rounds"},
    {UiLine::Merchant, "prompt.merchant"},
    {UiLine::Stash, "prompt.stash"},
    {UiLine::QuestBoard, "prompt.quest_board"},
    {UiLine::Deploy, "prompt.deploy"},
    {UiLine::DeployTogether, "prompt.deploy.together", {"ready", "needed"}},
    {UiLine::DeployAlone, "prompt.deploy.alone"},
    {UiLine::Extract, "prompt.extract"},
    {UiLine::ItemCount, "item.count", {"name", "count"}},
    {UiLine::ItemRounds, "item.rounds", {"name", "rounds"}},
    {UiLine::ItemCounted, "item.counted", {"count", "counter"}},
    {UiLine::ItemLeft, "item.left", {"count"}},
    {UiLine::ItemMissed, "item.missed"},
    {UiLine::ItemDrop, "item.drop"},
    {UiLine::ItemWear, "item.wear", {"item"}},
    {UiLine::ItemWearTaken, "item.wear.taken", {"item"}},
    {UiLine::ItemNotHere, "item.not_here", {"item"}},
    {UiLine::ItemWornFirst, "item.worn_first", {"item"}},
    {UiLine::ItemHolds, "item.holds"},
    {UiLine::ItemWindow, "item.window", {"item", "place"}},
    {UiLine::ItemPlaceOf, "item.place_of", {"holder", "slot"}},
    {UiLine::ItemPutAway, "item.put_away"},
    {UiLine::RefusalNoPlayer, "refusal.item.no_player"},
    {UiLine::RefusalNotPlaying, "refusal.item.not_playing"},
    {UiLine::RefusalNotAlive, "refusal.item.not_alive"},
    {UiLine::RefusalGone, "refusal.item.gone"},
    {UiLine::RefusalOutOfReach, "refusal.item.out_of_reach"},
    {UiLine::RefusalNoSuchSlot, "refusal.item.no_such_slot"},
    {UiLine::RefusalWrongKind, "refusal.item.wrong_kind"},
    {UiLine::RefusalCycle, "refusal.item.cycle"},
    {UiLine::RefusalTooDeep, "refusal.item.too_deep"},
    {UiLine::RefusalSlotTaken, "refusal.item.slot_taken"},
    {UiLine::RefusalBadCount, "refusal.item.bad_count"},
    {UiLine::RefusalNotRevealed, "refusal.item.not_revealed"},
    {UiLine::RefusalNotEmpty, "refusal.item.not_empty"},
    {UiLine::RefusalNotAllowedHere, "refusal.item.not_allowed_here"},
    {UiLine::RefusalHandsBusy, "refusal.item.hands_busy"},
    {UiLine::RefusalUseDoesNothing, "refusal.item.use_does_nothing"},
    {UiLine::RefusalOtherLeg, "refusal.item.other_leg"},
    {UiLine::RefusalBadItem, "refusal.item.bad_item"},
    {UiLine::StashNoEntry, "refusal.stash.no_entry"},
    {UiLine::StashCarriedStage, "refusal.stash.carried_stage"},
    {UiLine::StashUnsettled, "refusal.stash.unsettled"},
    {UiLine::StashUnread, "refusal.stash.unread"},
    {UiLine::StashPutAway, "stash.put_away", {"item"}},
    {UiLine::StashMoved, "stash.moved", {"item", "slot"}},
    {UiLine::StashCount, "stash.count", {"count"}},
    {UiLine::TeamWait, "team.wait", {"settled", "connected"}},
    {UiLine::TeamLeave, "team.leave"},
    {UiLine::ConsoleNoHitShapes, "console.no_hit_shapes"},
    {UiLine::ConsoleNoUsables, "console.no_usables"},
    {UiLine::SettingsDeveloperOn, "settings.developer.on", {"folder"}},
    {UiLine::EndRefused, "end.refused"},
    {UiLine::EndRefusedWhy, "end.refused.why", {"detail"}},
    {UiLine::EndNoAnswer, "end.no_answer"},
    {UiLine::EndNoAnswerRoom, "end.no_answer.room"},
    {UiLine::EndTimeout, "end.timeout"},
    {UiLine::EndClosedByMatch, "end.closed_by_match"},
    {UiLine::EndClosed, "end.closed"},
    {UiLine::EndOther, "end.other", {"reason"}},
    {UiLine::EndOtherWhy, "end.other.why", {"reason", "detail"}},
    {UiLine::EndContentRules, "end.content.rules", {"rules"}},
    {UiLine::EndContentCharacter, "end.content.character"},
    {UiLine::EndContentArena, "end.content.arena", {"arena"}},
    {UiLine::EndContentScene, "end.content.scene", {"arena"}},
    {UiLine::EndContentWalls, "end.content.walls", {"arena"}},
    {UiLine::EndMap, "end.map", {"why"}},
    {UiLine::EndNextMap, "end.next_map", {"arena", "stage"}},
    {UiLine::MatchNotEntered, "match.not_entered", {"why"}},
    {UiLine::MatchAnother, "match.another"},
    {UiLine::MatchAnotherOver, "match.another.over"},
    {UiLine::MatchOver, "match.over"},
    {UiLine::MatchNoReceipt, "match.no_receipt"},
    {UiLine::MatchReceiptNotWritten, "match.receipt_not_written", {"why"}},
    {UiLine::MatchNotLeft, "match.not_left", {"why"}},
    {UiLine::MatchLeft, "match.left"},
    {UiLine::MatchGivenUp, "match.given_up"},
    {UiLine::MatchDeathsNotWritten, "match.deaths_not_written", {"why"}},
    {UiLine::MatchWithdrawn, "match.withdrawn"},
    {UiLine::RoundExtracted, "round.extracted"},
    {UiLine::RoundFailed, "round.failed"},
    {UiLine::RoundBack, "round.back"},
    {UiLine::RoundGaveUp, "round.gave_up"},
    {UiLine::RoundDeparted, "round.departed"},
    {UiLine::RoundAborted, "round.aborted"},
    {UiLine::RoundRecorded, "round.recorded"},
    {UiLine::RoundNotRecorded, "round.not_recorded"},
    {UiLine::RoundRecordFailed, "round.record_failed", {"why"}},
    {UiLine::RoundRecordLater, "round.record_later"},
    {UiLine::RoundStatus, "round.status", {"title", "deaths", "record"}},
    {UiLine::RoundEndedRecorded, "round.ended.recorded"},
    {UiLine::RoundEndedNotRecorded, "round.ended.not_recorded"},
    {UiLine::RoundFailedRecorded, "round.failed.recorded"},
    {UiLine::RoundFailedNotRecorded, "round.failed.not_recorded"},
    {UiLine::RoundFailedRecordFailed, "round.failed.record_failed", {"why"}},
    {UiLine::RoundItemsLost, "round.items_lost"},
    {UiLine::StatusNote, "status.note", {"status", "note"}},
    {UiLine::SaveNoDirectory, "save.no_directory"},
    {UiLine::SaveUnreadable, "save.unreadable", {"detail"}},
    {UiLine::SaveBad, "save.bad", {"detail"}},
    {UiLine::SaveUnwritable, "save.unwritable", {"detail"}},
    {UiLine::GatewayNoDevice, "gateway.no_device"},
    {UiLine::GatewayNoDeviceWhy, "gateway.no_device.why", {"detail"}},
    {UiLine::GatewayUnreachable, "gateway.unreachable", {"gateway"}},
    {UiLine::GatewayTimeout, "gateway.timeout", {"gateway"}},
    {UiLine::GatewayRoomFull, "gateway.room_full"},
    {UiLine::GatewayRoomStarted, "gateway.room_started"},
    {UiLine::GatewayRoomNotFound, "gateway.room_not_found"},
    {UiLine::GatewayNotMember, "gateway.not_member"},
    {UiLine::GatewayMatchEnded, "gateway.match_ended"},
    {UiLine::GatewayNotOwner, "gateway.not_owner"},
    {UiLine::GatewayNotAllReady, "gateway.not_all_ready"},
    {UiLine::GatewayNoMatch, "gateway.no_match"},
    {UiLine::GatewayUnknownChoice, "gateway.unknown_choice"},
    {UiLine::GatewayHttp, "gateway.http", {"status"}},
    {UiLine::GatewayHttpWhy, "gateway.http.why", {"status", "detail"}},
    {UiLine::GatewayOther, "gateway.other", {"code"}},
    {UiLine::GatewayOtherWhy, "gateway.other.why", {"code", "detail"}},
    {UiLine::GatewayUnreadable, "gateway.unreadable", {"why"}},
    {UiLine::GatewayConnectUnreadable, "gateway.connect_unreadable", {"address"}},
    {UiLine::MenuPick, "menu.pick"},
    {UiLine::SoloPick, "solo.pick"},
    {UiLine::LobbyPick, "lobby.pick"},
    {UiLine::LobbyAsking, "lobby.asking"},
    {UiLine::LobbyRoomGone, "lobby.room_gone"},
    {UiLine::LobbyGateway, "lobby.gateway", {"gateway"}},
    {UiLine::ResumeAttempts, "resume.attempts", {"attempts"}},
    {UiLine::ResumeNotMember, "resume.not_member"},
    {UiLine::ResumeAnotherUser, "resume.another_user"},
    {UiLine::ResumeEntryUnreadable, "resume.entry_unreadable"},
    {UiLine::ResumeGatewayUnreadable, "resume.gateway_unreadable", {"gateway"}},
    {UiLine::ResumeNotJoined, "resume.not_joined", {"why"}},
    {UiLine::ResumeAbandoned, "resume.abandoned"},
    {UiLine::ResumeRecordNotWritten, "resume.record_not_written", {"status", "why"}},
    {UiLine::RoomNoServer, "room.no_server"},
    {UiLine::RoomServerFailed, "room.server_failed"},
    {UiLine::RoomStartFailedOwner, "room.start_failed.owner", {"why"}},
    {UiLine::RoomStartFailedMember, "room.start_failed.member", {"why"}},
    {UiLine::RoomRetrying, "room.retrying", {"problem"}},
    {UiLine::RoomStarting, "room.starting"},
    {UiLine::RoomServerStarting, "room.server_starting", {"seconds"}},
    {UiLine::RoomTagOwner, "room.tag.owner"},
    {UiLine::RoomTagOwn, "room.tag.own"},
    {UiLine::RoomTagBoth, "room.tag.both"},
    {UiLine::RoomReading, "room.reading"},
    {UiLine::RoomPressReady, "room.press_ready"},
    {UiLine::RoomWaitOwner, "room.wait_owner"},
    {UiLine::RoomAllReady, "room.all_ready"},
    {UiLine::RoomWaitOthers, "room.wait_others"},
    {UiLine::RoomNumberCopied, "room.number_copied"},
    {UiLine::RoomRules, "room.rules", {"rules"}},
    {UiLine::MapAimExtract, "map.aim.extract"},
    {UiLine::MapAimExtractIn, "map.aim.extract_in", {"minutes"}},
    {UiLine::MapAimUntimed, "map.aim.untimed"},
    {UiLine::MapAimTimed, "map.aim.timed", {"minutes"}},
    {UiLine::MapUnnamed, "map.unnamed", {"at", "count"}},
    {UiLine::MapModeSolo, "map.mode.solo"},
    {UiLine::MapModeMulti, "map.mode.multi"},
    {UiLine::MapModeTimed, "map.mode.timed", {"mode", "minutes"}},
    {UiLine::GearNone, "gear.none"},
    {UiLine::GearAnd, "gear.and", {"before", "item"}},
    {UiLine::GearPack, "gear.pack", {"held", "room"}},
    {UiLine::GearNotTaken, "gear.not_taken"},
    {UiLine::RecordNone, "record.none"},
    {UiLine::RecordGames, "record.games", {"games", "deaths"}},
    {UiLine::ValueUnknown, "value.unknown"},
    {UiLine::PlayerUnnamed, "player.unnamed", {"id"}},
    {UiLine::MerchantUnknown, "merchant.unknown", {"merchant"}},
    {UiLine::MerchantGiven, "merchant.given", {"item", "slots"}},
    {UiLine::MerchantGivenAnd, "merchant.given.and", {"before", "given"}},
    {UiLine::MerchantGivenSlot, "merchant.given.slot", {"before", "slot"}},
    {UiLine::MerchantNothing, "merchant.nothing"},
    {UiLine::QuestTally, "quest.tally", {"going", "ready"}},
    {UiLine::QuestOpen, "quest.state.open"},
    {UiLine::QuestAccepted, "quest.state.accepted"},
    {UiLine::QuestReady, "quest.state.ready"},
    {UiLine::QuestLocked, "quest.state.locked"},
    {UiLine::QuestDone, "quest.state.done"},
    {UiLine::QuestTimes, "quest.times", {"item", "count"}},
    {UiLine::QuestAndMore, "quest.and_more", {"first", "count"}},
    {UiLine::QuestHave, "quest.have", {"have", "count"}},
    {UiLine::QuestParts, "quest.parts", {"all", "met"}},
    {UiLine::QuestWhere, "quest.where", {"carried", "stashed"}},
    {UiLine::QuestAsked, "quest.asked", {"count"}},
    {UiLine::QuestWornFull, "quest.worn_full"},
    {UiLine::QuestHandedOver, "quest.handed_over"},
    {UiLine::QuestGiven, "quest.given"},
    {UiLine::QuestRounds, "quest.rounds", {"item", "rounds"}},
    {UiLine::QuestMore, "quest.more", {"count"}},
    {UiLine::QuestRewardGoes, "quest.reward.goes"},
    {UiLine::QuestRewardWent, "quest.reward.went"},
    {UiLine::QuestTaken, "quest.said.accepted"},
    {UiLine::QuestDelivered, "quest.said.delivered"},
    {UiLine::QuestPutAway, "quest.said.put_away"},
    {UiLine::QuestAfter, "quest.said.after", {"quest"}},
    {UiLine::QuestShort, "quest.said.short", {"counted"}},
    {UiLine::QuestShortMany, "quest.said.short_many", {"count"}},
    {UiLine::QuestNotHere, "quest.said.not_here"},
    {UiLine::QuestHanding, "quest.said.handing"},
    {UiLine::QuestLeft, "quest.left", {"count"}},
    {UiLine::QuestNone, "quest.empty.none"},
    {UiLine::QuestAllDone, "quest.empty.all_done"},
    {UiLine::QuestNoneDone, "quest.empty.none_done"},
    {UiLine::BasketTitle, "basket.title", {"quest"}},
    {UiLine::BasketCarried, "basket.carried", {"count"}},
    {UiLine::BasketStash, "basket.stash", {"count"}},
    {UiLine::BasketPieces, "basket.pieces", {"count"}},
    {UiLine::BasketHave, "basket.have", {"have", "counted"}},
    {UiLine::BasketRounds, "basket.rounds", {"rounds"}},
    {UiLine::BasketFromCarried, "basket.from.carried"},
    {UiLine::BasketFromStash, "basket.from.stash"},
    {UiLine::BasketAnd, "basket.and", {"before", "next"}},
    {UiLine::BasketFull, "basket.said.full", {"item"}},
    {UiLine::BasketChanged, "basket.said.changed"},
    {UiLine::BasketEmpty, "basket.said.empty"},
    {UiLine::BasketGives, "basket.said.gives"},
    {UiLine::BasketGivesRounds, "basket.said.gives_rounds"},
    {UiLine::SettingsPick, "settings.pick"},
    {UiLine::SettingsOn, "settings.on"},
    {UiLine::SettingsOff, "settings.off"},
    {UiLine::SettingsDisplayMode, "settings.display_mode"},
    {UiLine::SettingsDisplayModeBorderless, "settings.display_mode.borderless"},
    {UiLine::SettingsDisplayModeWindowed, "settings.display_mode.windowed"},
    {UiLine::SettingsResolution, "settings.resolution"},
    {UiLine::SettingsResolutionWindowed, "settings.resolution.windowed", {"resolution"}},
    {UiLine::SettingsAntiAliasing, "settings.anti_aliasing"},
    {UiLine::SettingsAntiAliasingSamples, "settings.anti_aliasing.samples", {"samples"}},
    {UiLine::SettingsVsync, "settings.vsync"},
    {UiLine::SettingsBrightness, "settings.brightness"},
    {UiLine::SettingsVolume, "settings.volume"},
    {UiLine::SettingsMouse, "settings.mouse"},
    {UiLine::SettingsMouseVertical, "settings.mouse_vertical"},
    {UiLine::SettingsMouseInvert, "settings.mouse_invert"},
    {UiLine::SettingsDeveloper, "settings.developer"},
    {UiLine::SettingsDeveloperIsOn, "settings.developer.is_on"},
    {UiLine::SettingsDeveloperIsOff, "settings.developer.is_off"},
    {UiLine::SettingsTabKeys, "settings.tab_keys", {"previous", "next"}},
    {UiLine::SettingsNotShown, "settings.not_shown"},
    {UiLine::SettingsAppliedSaved, "settings.applied.saved"},
    {UiLine::SettingsAppliedNotSaved, "settings.applied.not_saved", {"why"}},
    {UiLine::SettingsAppliedNowhere, "settings.applied.nowhere"},
    {UiLine::LoadingMap, "loading.map", {"done", "total"}},
    {UiLine::LoadingMapBuilding, "loading.map_building"},
    {UiLine::LoadingData, "loading.data"},
    {UiLine::LoadingDrawing, "loading.drawing"},
    {UiLine::LoadingPreparing, "loading.preparing"},
    {UiLine::LoadingReconnecting, "loading.reconnecting"},
    {UiLine::LoadingConnecting, "loading.connecting"},
    {UiLine::LoadingFirstPicture, "loading.first_picture"},
    {UiLine::LoadingOthers, "loading.others"},
    {UiLine::LoadingDeparting, "loading.departing"},
    {UiLine::PauseGoesOn, "pause.goes_on"},
    {UiLine::LeaveItemsLost, "leave.items_lost"},
    {UiLine::LeaveGoesOn, "leave.goes_on"},
}};

// The lines named by the game's data: <prefix><name>, the name data::IsLineName, no placeholder.
struct NamedLines final {
    std::string_view prefix;
    // What the name is of, as an error says it.
    std::string_view of;
    std::map<std::string, std::string, std::less<>> UiLines::*texts;
};
constexpr NamedLines kSlots{"slot.", "slot", &UiLines::slots};
constexpr NamedLines kHolders{"holder.", "holder", &UiLines::holders};
constexpr std::array kNamed{kSlots, kHolders};

// Each line is found by its place: a row out of it would say another's words.
constexpr bool EveryLineInItsPlace() {
    for (std::size_t i = 0; i < kKinds.size(); ++i) {
        if (kKinds[i].line != static_cast<UiLine>(i)) return false;
    }
    return true;
}
static_assert(EveryLineInItsPlace(), "each UiLine has its row in kKinds, in the order of UiLine");

constexpr bool NoLineReadsAsNamed() {
    for (const LineKind& kind : kKinds) {
        for (const NamedLines& named : kNamed) {
            if (kind.id.starts_with(named.prefix)) return false;
        }
    }
    return true;
}
static_assert(NoLineReadsAsNamed(), "a line named slot.* or holder.* would be read as a slot's or a holder's");

const std::array<LineKind, kUiLines>& Kinds() { return kKinds; }

const LineKind& KindOf(const UiLine line) { return kKinds[static_cast<std::size_t>(line)]; }

// Each placeholder of a text in order ({name}: name), calling each for it; an unmatched brace is an error.
template <typename Each>
void ForEachPlaceholder(const std::string_view text, const std::string& what, Each each) {
    std::size_t at = 0;
    while (at < text.size()) {
        const std::size_t open = text.find_first_of("{}", at);
        if (open == std::string_view::npos) return;
        if (text[open] == '}') throw std::runtime_error(what + " has a } that closes no placeholder");
        const std::size_t close = text.find_first_of("{}", open + 1);
        if (close == std::string_view::npos || text[close] == '{') throw std::runtime_error(what + " has a { that opens no placeholder");
        each(open, close, text.substr(open + 1, close - open - 1));
        at = close + 1;
    }
}

std::vector<std::string> LeftOutNamed(const UiLines& lines, const NamedLines& named, const std::span<const std::string> names) {
    std::vector<std::string> left;
    for (const std::string& name : names) {
        if ((lines.*named.texts).contains(name)) continue;
        left.push_back("the line " + std::string(named.prefix) + name + " (the " + std::string(named.of) + "'s name does not show)");
    }
    return left;
}

std::optional<std::string> LabelOf(const UiLines& lines, const NamedLines& named, const std::string_view name) {
    const auto found = (lines.*named.texts).find(name);
    if (found == (lines.*named.texts).end()) return std::nullopt;
    return found->second;
}

} // namespace

std::string_view LineId(const UiLine line) noexcept { return KindOf(line).id; }

std::optional<UiLines> ParseUiLines(const std::string& text, std::string& error) {
    error.clear();
    try {
        const auto document = data::ParseDocument(text);
        const auto json = data::AsObject(document.Root(), "the lines");
        if (data::Integer(data::Member(json, "version"), "version") != 1) throw std::runtime_error("unsupported version");
        const auto lines = data::Member(json, "lines").AsArray();
        if (!lines) throw std::runtime_error("lines is not an array");
        UiLines read;
        std::size_t index = 0;
        for (const auto entry : *lines) {
            const std::string at = "lines[" + std::to_string(index++) + "]";
            const auto object = data::AsObject(entry, at);
            data::OnlyMembers(object, {"line", "text"}, at);
            const std::string id = data::String(data::Member(object, "line"), at + ".line");
            std::string words = data::String(data::Member(object, "text"), at + ".text");
            if (words.empty() || words.size() > kMaxUiTextBytes) throw std::runtime_error(at + ".text is 1 to 256 bytes");
            const auto named = std::find_if(kNamed.begin(), kNamed.end(), [&](const NamedLines& lines) { return id.starts_with(lines.prefix); });
            if (named != kNamed.end()) {
                const std::string name = id.substr(named->prefix.size());
                if (!data::IsLineName(name)) throw std::runtime_error(at + ": the line '" + id + "' names no " + std::string(named->of) + " (a to z, 0 to 9 and _)");
                ForEachPlaceholder(words, at + ".text", [&](std::size_t, std::size_t, const std::string_view placeholder) {
                    throw std::runtime_error(at + ".text: the line '" + id + "' has no placeholder {" + std::string(placeholder) + "}");
                });
                if (!(read.*named->texts).emplace(name, std::move(words)).second) throw std::runtime_error(at + ": the line '" + id + "' is written twice");
                continue;
            }
            const auto known = std::find_if(Kinds().begin(), Kinds().end(), [&](const LineKind& kind) { return kind.id == id; });
            if (known == Kinds().end()) throw std::runtime_error(at + ": the line '" + id + "' is not one the game knows");
            std::optional<std::string>& slot = read.texts[static_cast<std::size_t>(known - Kinds().begin())];
            if (slot) throw std::runtime_error(at + ": the line '" + id + "' is written twice");
            ForEachPlaceholder(words, at + ".text", [&](std::size_t, std::size_t, const std::string_view name) {
                if (!known->Has(name)) {
                    throw std::runtime_error(at + ".text: the line '" + id + "' has no placeholder {" + std::string(name) + "}");
                }
            });
            slot = std::move(words);
        }
        return read;
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

std::vector<std::string> LeftOut(const UiLines& lines) {
    std::vector<std::string> left;
    for (std::size_t i = 0; i < kUiLines; ++i) {
        if (!lines.texts[i]) left.push_back("the line " + std::string(Kinds()[i].id));
    }
    return left;
}

std::vector<std::string> LeftOutSlots(const UiLines& lines, const std::span<const std::string> slots) { return LeftOutNamed(lines, kSlots, slots); }

std::vector<std::string> LeftOutHolders(const UiLines& lines, const std::span<const std::string> names) { return LeftOutNamed(lines, kHolders, names); }

std::optional<std::string> SlotLabel(const UiLines& lines, const std::string_view slot) { return LabelOf(lines, kSlots, slot); }

std::optional<std::string> HolderLabel(const UiLines& lines, const std::string_view name) { return LabelOf(lines, kHolders, name); }

std::optional<std::string> Say(const UiLines& lines, const UiLine line, const std::span<const Filled> values) {
    // The game gives what the line has, whatever the file's text uses (a program's error otherwise).
    GYO_ASSERT(values.size() == KindOf(line).PlaceholderCount() && "every placeholder of the line is given, once");
    for (const Filled& filled : values) GYO_ASSERT(KindOf(line).Has(filled.placeholder) && "only placeholders the line has are given");
    const std::optional<std::string>& text = lines.texts[static_cast<std::size_t>(line)];
    if (!text) return std::nullopt;
    std::string said;
    std::size_t copied = 0;
    ForEachPlaceholder(*text, std::string(LineId(line)), [&](const std::size_t open, const std::size_t close, const std::string_view name) {
        const auto value = std::find_if(values.begin(), values.end(), [&](const Filled& filled) { return filled.placeholder == name; });
        GYO_ASSERT(value != values.end() && "the file's placeholders are the line's (ParseUiLines)");
        said.append(*text, copied, open - copied);
        said += value->value;
        copied = close + 1;
    });
    said.append(*text, copied);
    return said;
}

std::optional<std::string> Say(const UiLines& lines, const UiLine line, const std::initializer_list<Filled> values) {
    return Say(lines, line, std::span<const Filled>(values.begin(), values.size()));
}

std::string Tell(const UiLines& lines, const UiLine line, const std::initializer_list<Filled> values) {
    return Say(lines, line, values).value_or(std::string(LineId(line)));
}

std::string ItemLabel(const UiLines& lines, const std::string_view name, const std::uint32_t rounds, const std::uint32_t count) {
    std::optional<std::string> said;
    if (count != 0) {
        said = Say(lines, UiLine::ItemCount, {{"name", std::string(name)}, {"count", std::to_string(count)}});
    } else if (rounds != 0) {
        said = Say(lines, UiLine::ItemRounds, {{"name", std::string(name)}, {"rounds", std::to_string(rounds)}});
    }
    return said ? std::move(*said) : std::string(name);
}

std::string ItemName(const std::vector<sim::ItemDefinition>& items, const std::string_view id) {
    const auto found = std::ranges::find(items, id, &sim::ItemDefinition::id);
    return found != items.end() ? found->name.text : std::string(id);
}

std::string ItemCounted(const UiLines& lines, const std::span<const sim::ItemDefinition> items, const std::string_view id, const std::uint64_t count) {
    const std::string number = std::to_string(count);
    const auto found = std::ranges::find(items, id, &sim::ItemDefinition::id);
    if (found == items.end()) return number;
    return Say(lines, UiLine::ItemCounted, {{"count", number}, {"counter", found->counter.text}}).value_or(number);
}

} // namespace object_fps_pvp::present
