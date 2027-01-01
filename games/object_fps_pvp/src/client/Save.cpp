#include "object_fps_pvp/client/Save.hpp"

#include "object_fps_pvp/client/LocalFiles.hpp"
#include "object_fps_pvp/world/ItemPlans.hpp"

#include "data/JsonFields.hpp"
#include "gyo/GameConfig.hpp"

#include "engine/base/Log.hpp"
#include "engine/json/Writer.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <utility>

namespace object_fps_pvp::client {

namespace Base = GYO::Engine::Base;
namespace J = GYO::Engine::Json;

const char* ToString(const SaveFailureCode code) noexcept {
    switch (code) {
    case SaveFailureCode::NoDirectory: return "NoDirectory";
    case SaveFailureCode::ReadFailed: return "ReadFailed";
    case SaveFailureCode::BadSave: return "BadSave";
    case SaveFailureCode::WriteFailed: return "WriteFailed";
    }
    return "Unknown";
}

namespace {

std::string Hex(const std::uint64_t value) {
    constexpr char kDigits[] = "0123456789abcdef";
    std::string text(16, '0');
    for (std::size_t i = 0; i < 16; ++i) text[15 - i] = kDigits[(value >> (4 * i)) & 0xF];
    return text;
}

std::uint64_t FromHex(const J::Value& value, const std::string_view what) {
    const std::string text = data::String(value, what);
    if (text.empty() || text.size() > 16) throw std::runtime_error(std::string(what) + " is not 1 to 16 hexadecimal digits");
    std::uint64_t number = 0;
    for (const char c : text) {
        std::uint64_t digit = 0;
        if (c >= '0' && c <= '9') digit = static_cast<std::uint64_t>(c - '0');
        else if (c >= 'a' && c <= 'f') digit = static_cast<std::uint64_t>(c - 'a' + 10);
        else if (c >= 'A' && c <= 'F') digit = static_cast<std::uint64_t>(c - 'A' + 10);
        else throw std::runtime_error(std::string(what) + " is not 1 to 16 hexadecimal digits");
        number = (number << 4) | digit;
    }
    return number;
}

std::uint32_t Count(const J::ObjectView& object, const std::string_view key) {
    if (!data::HasMember(object, key)) return 0;
    const std::uint64_t value = data::Unsigned(data::Member(object, key), key);
    if (value > std::numeric_limits<std::uint32_t>::max()) throw std::runtime_error(std::string(key) + " is above 2^32 - 1");
    return static_cast<std::uint32_t>(value);
}

J::ArrayView List(const J::ObjectView& object, const std::string_view key) {
    const auto array = data::Member(object, key).AsArray();
    if (!array) throw std::runtime_error(std::string(key) + " is not an array");
    return array.value();
}

// The save's version that brought contents (an earlier save's items hold nothing).
constexpr std::uint32_t kContainersSince = 2;
// ... the one that brought quests,
constexpr std::uint32_t kQuestsSince = 3;
// ... the one that brought the entry's leg,
constexpr std::uint32_t kLegSince = 4;
// ... and the one that brought the merchants' offers taken.
constexpr std::uint32_t kMerchantsSince = 5;
static_assert(kMerchantsSince <= kSaveVersion.Current(), "a save with all of it is written as a version this build reads");

SaveEntry ReadEntry(const J::ObjectView& json, const std::uint64_t version) {
    SaveEntry entry;
    entry.request = FromHex(data::Member(json, "request"), "entry.request");
    entry.match = FromHex(data::Member(json, "match"), "entry.match");
    entry.user = FromHex(data::Member(json, "user"), "entry.user");
    const J::ObjectView where = data::AsObject(data::Member(json, "where"), "entry.where");
    if (data::HasMember(where, "address")) {
        data::OnlyMembers(where, {"address"}, "entry.where");
        entry.where = EntryAddress{data::String(data::Member(where, "address"), "entry.where.address")};
    } else {
        data::OnlyMembers(where, {"room", "gateway"}, "entry.where");
        entry.where = EntryRoom{data::Unsigned(data::Member(where, "room"), "entry.where.room"),
                                data::String(data::Member(where, "gateway"), "entry.where.gateway")};
    }
    if (data::HasMember(json, "hold_seconds")) {
        const double seconds = data::Number(data::Member(json, "hold_seconds"), "entry.hold_seconds");
        if (!std::isfinite(seconds) || seconds < 0) throw std::runtime_error("entry.hold_seconds is not a finite number of 0 or more");
        entry.holdSeconds = seconds;
    }
    entry.received = data::Boolean(data::Member(json, "received"), "entry.received");
    if (data::HasMember(json, "leg")) {
        if (version < kLegSince) throw std::runtime_error("entry.leg in a version " + std::to_string(version) + " save: it came with version " + std::to_string(kLegSince));
        const J::ObjectView leg = data::AsObject(data::Member(json, "leg"), "entry.leg");
        const std::uint64_t world = data::Unsigned(data::Member(leg, "world"), "entry.leg.world");
        if (world > std::numeric_limits<std::uint32_t>::max()) throw std::runtime_error("entry.leg.world is above 2^32 - 1");
        entry.leg = EntryLeg{static_cast<std::uint32_t>(world), data::Boolean(data::Member(leg, "counted"), "entry.leg.counted")};
    }
    return entry;
}

// The items inside a container (contents; absent: none), each as carried's, the container at depth (the top 1).
std::vector<world::CarriedItem> ReadContents(const J::ObjectView& item, std::uint64_t version, std::uint32_t depth);

// An item of carried (or inside a container) at depth.
world::CarriedItem ReadCarried(const J::Value& value, const std::uint64_t version, const std::uint32_t depth) {
    const J::ObjectView item = data::AsObject(value, "an item of carried");
    return world::CarriedItem{data::String(data::Member(item, "item"), "carried's item"), data::String(data::Member(item, "slot"), "carried's slot"),
                              Count(item, "rounds"), Count(item, "count"), ReadContents(item, version, depth)};
}

std::vector<world::CarriedItem> ReadContents(const J::ObjectView& item, const std::uint64_t version, const std::uint32_t depth) {
    std::vector<world::CarriedItem> contents;
    if (!data::HasMember(item, "contents")) return contents;
    if (version < kContainersSince) throw std::runtime_error("contents in a version 1 save: containers came with version 2");
    const J::ArrayView list = List(item, "contents");
    if (list.Size() > 0 && depth >= world::kMaxCarriedDepth) throw std::runtime_error("the items go deeper than " + std::to_string(world::kMaxCarriedDepth));
    for (const auto value : list) contents.push_back(ReadCarried(value, version, depth + 1));
    return contents;
}

std::vector<SaveQuest> ReadQuests(const J::ObjectView& root, const std::uint64_t version) {
    std::vector<SaveQuest> quests;
    if (!data::HasMember(root, "quests")) return quests;
    if (version < kQuestsSince) throw std::runtime_error("quests in a version " + std::to_string(version) + " save: they came with version " + std::to_string(kQuestsSince));
    for (const auto value : List(root, "quests")) {
        const J::ObjectView item = data::AsObject(value, "an item of quests");
        SaveQuest quest{data::String(data::Member(item, "id"), "quests' id"), data::Boolean(data::Member(item, "done"), "quests' done")};
        const bool twice = std::any_of(quests.begin(), quests.end(), [&](const SaveQuest& other) { return other.id == quest.id; });
        if (twice) throw std::runtime_error("quests has '" + quest.id + "' twice");
        quests.push_back(std::move(quest));
    }
    return quests;
}

SaveMerchants ReadMerchants(const J::ObjectView& root, const std::uint64_t version) {
    SaveMerchants merchants;
    if (!data::HasMember(root, "merchants")) return merchants;
    if (version < kMerchantsSince) {
        throw std::runtime_error("merchants in a version " + std::to_string(version) + " save: they came with version " + std::to_string(kMerchantsSince));
    }
    const J::ObjectView json = data::AsObject(data::Member(root, "merchants"), "merchants");
    merchants.games = data::Unsigned(data::Member(json, "games"), "merchants.games");
    for (const auto value : List(json, "taken")) {
        const J::ObjectView item = data::AsObject(value, "an item of merchants.taken");
        TakenOffer taken{data::String(data::Member(item, "merchant"), "taken's merchant"), data::String(data::Member(item, "offer"), "taken's offer"), Count(item, "count")};
        if (taken.count == 0) throw std::runtime_error("merchants.taken has '" + taken.offer + "' taken 0 times");
        const bool twice = std::ranges::any_of(merchants.taken, [&](const TakenOffer& other) { return other.merchant == taken.merchant && other.offer == taken.offer; });
        if (twice) throw std::runtime_error("merchants.taken has '" + taken.offer + "' of '" + taken.merchant + "' twice");
        merchants.taken.push_back(std::move(taken));
    }
    return merchants;
}

PlayerSave DecodeSave(const std::string_view text) {
    const J::Document document = data::ParseDocument(text);
    const J::ObjectView root = data::AsObject(document.Root(), "the save");
    const std::uint64_t version = data::Unsigned(data::Member(root, "version"), "version");
    if (version > std::numeric_limits<std::uint32_t>::max()) throw std::runtime_error("the save's version is " + std::to_string(version) + ", not a version");
    if (auto taken = kSaveVersion.Check(static_cast<std::uint32_t>(version)); !taken) {
        // Policy's own words: which end (too old, too new) and the versions taken.
        throw std::runtime_error("the save's version is " + std::to_string(version) + " (" + taken.error().reporterCode + "; " + taken.error().detail + ")");
    }
    PlayerSave save;
    for (const auto value : List(root, "carried")) save.body.items.push_back(ReadCarried(value, version, 1));
    for (const auto value : List(root, "stash")) {
        const J::ObjectView item = data::AsObject(value, "an item of stash");
        save.stash.push_back(StashedItem{data::String(data::Member(item, "item"), "stash's item"), Count(item, "rounds"), Count(item, "count"),
                                         ReadContents(item, version, 1)});
    }
    const J::ObjectView record = data::AsObject(data::Member(root, "record"), "record");
    save.record.games = data::Unsigned(data::Member(record, "games"), "record.games");
    save.record.deaths = data::Unsigned(data::Member(record, "deaths"), "record.deaths");
    if (data::HasMember(root, "entry")) save.body.match = ReadEntry(data::AsObject(data::Member(root, "entry"), "entry"), version);
    save.quests = ReadQuests(root, version);
    save.merchants = ReadMerchants(root, version);
    return save;
}

void WriteState(J::Writer& writer, const std::uint32_t rounds, const std::uint32_t count) {
    if (rounds != 0) {
        writer.Key("rounds");
        writer.Uint(rounds);
    }
    if (count != 0) {
        writer.Key("count");
        writer.Uint(count);
    }
}

void WriteCarried(J::Writer& writer, const world::CarriedItem& item);

// The items inside a container, when there are any.
void WriteContents(J::Writer& writer, const std::vector<world::CarriedItem>& contents) {
    if (contents.empty()) return;
    writer.Key("contents");
    writer.BeginArray();
    for (const world::CarriedItem& item : contents) WriteCarried(writer, item);
    writer.EndArray();
}

void WriteCarried(J::Writer& writer, const world::CarriedItem& item) {
    writer.BeginObject();
    writer.Key("item");
    writer.String(item.item);
    writer.Key("slot");
    writer.String(item.slot);
    WriteState(writer, item.rounds, item.count);
    WriteContents(writer, item.contents);
    writer.EndObject();
}

// The oldest version that has what is in the save.
std::uint32_t VersionOf(const PlayerSave& save) {
    if (!save.merchants.taken.empty()) return kMerchantsSince;
    if (save.body.match && save.body.match->leg) return kLegSince;
    return save.quests.empty() ? kContainersSince : kQuestsSince;
}

// The save as the file's text. A failed Finish leaves out empty: it is an error, never a text to write.
J::JsonResult<std::string> EncodeSave(const PlayerSave& save) {
    std::string out;
    J::Writer writer(out);
    writer.BeginObject();
    writer.Key("version");
    writer.Uint(VersionOf(save));
    writer.Key("carried");
    writer.BeginArray();
    for (const world::CarriedItem& item : save.body.items) WriteCarried(writer, item);
    writer.EndArray();
    writer.Key("stash");
    writer.BeginArray();
    for (const StashedItem& item : save.stash) {
        writer.BeginObject();
        writer.Key("item");
        writer.String(item.item);
        WriteState(writer, item.rounds, item.count);
        WriteContents(writer, item.contents);
        writer.EndObject();
    }
    writer.EndArray();
    writer.Key("record");
    writer.BeginObject();
    writer.Key("games");
    writer.Uint(save.record.games);
    writer.Key("deaths");
    writer.Uint(save.record.deaths);
    writer.EndObject();
    if (save.body.match) {
        const SaveEntry& entry = *save.body.match;
        writer.Key("entry");
        writer.BeginObject();
        writer.Key("request");
        writer.String(Hex(entry.request));
        writer.Key("match");
        writer.String(Hex(entry.match));
        writer.Key("user");
        writer.String(Hex(entry.user));
        writer.Key("where");
        writer.BeginObject();
        if (const auto* room = std::get_if<EntryRoom>(&entry.where)) {
            writer.Key("room");
            writer.Uint(room->room);
            writer.Key("gateway");
            writer.String(room->gateway);
        } else {
            writer.Key("address");
            writer.String(std::get<EntryAddress>(entry.where).address);
        }
        writer.EndObject();
        if (entry.holdSeconds) {
            writer.Key("hold_seconds");
            writer.Double(*entry.holdSeconds);
        }
        writer.Key("received");
        writer.Bool(entry.received);
        if (entry.leg) {
            writer.Key("leg");
            writer.BeginObject();
            writer.Key("world");
            writer.Uint(entry.leg->world);
            writer.Key("counted");
            writer.Bool(entry.leg->counted);
            writer.EndObject();
        }
        writer.EndObject();
    }
    if (!save.quests.empty()) {
        writer.Key("quests");
        writer.BeginArray();
        for (const SaveQuest& quest : save.quests) {
            writer.BeginObject();
            writer.Key("id");
            writer.String(quest.id);
            writer.Key("done");
            writer.Bool(quest.done);
            writer.EndObject();
        }
        writer.EndArray();
    }
    if (!save.merchants.taken.empty()) {
        writer.Key("merchants");
        writer.BeginObject();
        writer.Key("games");
        writer.Uint(save.merchants.games);
        writer.Key("taken");
        writer.BeginArray();
        for (const TakenOffer& taken : save.merchants.taken) {
            writer.BeginObject();
            writer.Key("merchant");
            writer.String(taken.merchant);
            writer.Key("offer");
            writer.String(taken.offer);
            writer.Key("count");
            writer.Uint(taken.count);
            writer.EndObject();
        }
        writer.EndArray();
        writer.EndObject();
    }
    writer.EndObject();
    if (auto finished = writer.Finish(); !finished) return Base::Err(std::move(finished).error());
    return out;
}

} // namespace

Base::Result<PlayerSave, SaveFailure> ReadSave(const std::string& path) {
    if (path.empty()) return Base::Err(SaveFailure::Make(SaveFailureCode::NoDirectory, "no directory for the save"));
    auto text = ReadLocalText(path);
    if (!text) return Base::Err(SaveFailure::Make(SaveFailureCode::ReadFailed, path, Base::Describe(text.error())));
    if (!*text) return PlayerSave{};
    try {
        return DecodeSave(**text);
    } catch (const std::runtime_error& failure) {
        return Base::Err(SaveFailure::Make(SaveFailureCode::BadSave, path, failure.what()));
    }
}

Base::Result<void, SaveFailure> WriteSave(const std::string& path, const PlayerSave& save) {
    if (path.empty()) return Base::Err(SaveFailure::Make(SaveFailureCode::NoDirectory, "no directory for the save"));
    const auto text = EncodeSave(save);
    if (!text) return Base::Err(SaveFailure::Make(SaveFailureCode::WriteFailed, path, Base::Describe(text.error())));
    auto written = WriteLocalText(path, *text);
    if (!written) return Base::Err(SaveFailure::Make(SaveFailureCode::WriteFailed, path, Base::Describe(written.error())));
    return {};
}

Base::Result<PlayerSave, SaveFailure> RewriteSaveIf(const std::string& path, const std::function<bool(PlayerSave&)>& change) {
    auto read = ReadSave(path);
    if (!read) return Base::Err(std::move(read).error());
    PlayerSave save = std::move(*read);
    if (!change(save)) return save;
    auto written = WriteSave(path, save);
    if (!written) return Base::Err(std::move(written).error());
    return save;
}

Base::Result<PlayerSave, SaveFailure> RewriteSave(const std::string& path, const std::function<void(PlayerSave&)>& change) {
    return RewriteSaveIf(path, [&change](PlayerSave& save) {
        change(save);
        return true;
    });
}

bool Unsettled(const PlayerSave& save) noexcept { return save.body.match && !save.body.match->received; }

namespace {

// What the item is a stack of; null: not one that joins another (AddToStash).
const sim::ItemDefinition* StackKind(const world::ItemTables& tables, const StashedItem& item) {
    const std::optional<std::uint32_t> definition = world::FindItem(tables, item.item);
    std::string reason;
    if (!definition || !tables.items[*definition].stack || !item.contents.empty() ||
        !world::PlanInstance(tables, *definition, item.rounds, item.count, reason)) {
        return nullptr;
    }
    return &tables.items[*definition];
}

} // namespace

void AddToStash(PlayerSave& save, const world::ItemTables& tables, const world::CarriedItem& item) {
    StashedItem added{item.item, item.rounds, item.count, item.contents};
    if (const sim::ItemDefinition* kind = StackKind(tables, added)) {
        for (StashedItem& there : save.stash) {
            if (StackKind(tables, there) != kind) continue;
            const std::uint32_t joins = world::StackTakes(*kind, there.count, added.count);
            there.count += joins;
            added.count -= joins;
        }
        if (added.count == 0) return;
    }
    save.stash.push_back(std::move(added));
}

namespace {

// Which items of entered were refused, by their place in pre-order (world::CarriedRefusal::index; an index outside
// entered names none): the one reading of a refusal for the World's refusals (world::CarriedRefusal, single player) and
// the wire's (world::RefusedEntry).
template <class Refusal>
std::vector<bool> RefusedOf(const std::span<const world::CarriedItem> entered, const std::span<const Refusal> refused) {
    std::vector<bool> isRefused(world::CarriedCount(entered), false);
    for (const Refusal& refusal : refused) {
        if (refusal.index < isRefused.size()) isRefused[refusal.index] = true;
    }
    return isRefused;
}

// entered split by its refusals: what is kept (each kept container with what is kept of its contents) and the refused
// items (each whole, with what is inside it), in pre-order.
struct SplitItems final {
    std::vector<world::CarriedItem> kept;
    std::vector<world::CarriedItem> refused;
};

// Walks entered in pre-order from at (advanced past it): a refused item goes to split.refused whole; each kept
// container keeps what is kept of its contents.
std::vector<world::CarriedItem> KeptOf(const std::span<const world::CarriedItem> entered, const std::vector<bool>& isRefused, std::size_t& at,
                                       std::vector<world::CarriedItem>& refused) {
    std::vector<world::CarriedItem> kept;
    for (const world::CarriedItem& item : entered) {
        if (isRefused[at]) {
            refused.push_back(item);
            at += world::CarriedCount(std::span(&item, 1));
            continue;
        }
        at += 1;
        world::CarriedItem keep{item.item, item.slot, item.rounds, item.count, {}};
        keep.contents = KeptOf(item.contents, isRefused, at, refused);
        kept.push_back(std::move(keep));
    }
    return kept;
}

SplitItems SplitRefused(const std::span<const world::CarriedItem> entered, const std::vector<bool>& isRefused) {
    SplitItems split;
    std::size_t at = 0;
    split.kept = KeptOf(entered, isRefused, at, split.refused);
    return split;
}

void StashAll(PlayerSave& save, const world::ItemTables& tables, const std::span<const world::CarriedItem> items) {
    for (const world::CarriedItem& item : items) AddToStash(save, tables, item);
}

void AddToRecord(PlayerSave& save, const PlayerRecord& game) {
    save.record.games += game.games;
    save.record.deaths += game.deaths;
}

} // namespace

void StashRefused(PlayerSave& save, const world::ItemTables& tables, const std::span<const world::CarriedItem> entered,
                  const std::span<const world::CarriedRefusal> refused) {
    const std::vector<bool> isRefused = RefusedOf(entered, refused);
    if (std::find(isRefused.begin(), isRefused.end(), true) == isRefused.end()) return;
    SplitItems split = SplitRefused(entered, isRefused);
    StashAll(save, tables, split.refused);
    save.body.items = std::move(split.kept);
}

void SettleSoloGame(PlayerSave& save, const std::span<const world::CarriedItem> now, const PlayerRecord& game) {
    AddToRecord(save, game);
    save.body.items.assign(now.begin(), now.end());
}

void FailSoloGame(PlayerSave& save, const PlayerRecord& game) { AddToRecord(save, game); }

void TakeReceipt(PlayerSave& save, const world::ItemTables& tables, const std::uint64_t request, const std::span<const world::CarriedItem> entered,
                 const std::span<const world::RefusedEntry> refused, const EntryLeg& leg) {
    StashAll(save, tables, SplitRefused(entered, RefusedOf(entered, refused)).refused);
    save.body.items.clear();
    ReachLeg(save, request, leg);
    if (save.body.match && save.body.match->request == request) save.body.match->received = true;
}

void ReachLeg(PlayerSave& save, const std::uint64_t request, const EntryLeg& leg) {
    if (!save.body.match || save.body.match->request != request) return;
    std::optional<EntryLeg>& last = save.body.match->leg;
    if (last && last->world == leg.world) return;
    last = leg;
    if (leg.counted) ++save.record.games;
}

void SettleMultiGame(PlayerSave& save, const world::ItemTables& tables, const bool receiptTaken, const std::span<const world::CarriedItem> entered,
                     const world::CarriedOut& out, const std::uint64_t deaths) {
    if (!receiptTaken) {
        StashAll(save, tables, SplitRefused(entered, RefusedOf(entered, std::span(out.refused))).refused);
    } else {
        StashAll(save, tables, save.body.items);
    }
    ReachLeg(save, out.request, EntryLeg{out.world, out.counted});
    save.body.items = out.items;
    save.record.deaths += deaths;
    save.body.match.reset();
}

void AbandonEntry(PlayerSave& save, const std::uint64_t request, const std::uint64_t deaths) {
    if (!save.body.match || save.body.match->request != request) {
        save.record.deaths += deaths;
        return;
    }
    // Not received: the game was never counted and the carried items never left the save, so the record does not change.
    if (save.body.match->received) save.record.deaths += deaths + (save.body.match->leg.value_or(EntryLeg{}).counted ? 1 : 0);
    save.body.match.reset();
}

void AbandonLastMatch(PlayerSave& save) {
    if (save.body.match) AbandonEntry(save, save.body.match->request, 0);
}

Base::Result<PlayerSave, SaveFailure> AbandonLastMatchInSave(const std::string& path) {
    return RewriteSaveIf(path, [](PlayerSave& save) {
        const bool named = save.body.match.has_value();
        AbandonLastMatch(save);
        return named;
    });
}

std::string SaveText(const present::UiLines& lines, const SaveFailure& failure) {
    using present::UiLine;
    switch (failure.code) {
    case SaveFailureCode::NoDirectory: return present::Tell(lines, UiLine::SaveNoDirectory);
    case SaveFailureCode::ReadFailed: return present::Tell(lines, UiLine::SaveUnreadable, {{"detail", failure.detail}});
    case SaveFailureCode::BadSave: return present::Tell(lines, UiLine::SaveBad, {{"detail", failure.detail}});
    case SaveFailureCode::WriteFailed: return present::Tell(lines, UiLine::SaveUnwritable, {{"detail", failure.detail}});
    }
    return failure.message;
}

void LogSaveFailure(const std::string_view what, const SaveFailure& failure) {
    GYO::Engine::Base::Log(GYO::Engine::Base::LogLevel::Warning, GYO_GAME_ID,
                           "the save was not written (" + std::string(what) + "): " + GYO::Engine::Base::Describe(failure));
}

} // namespace object_fps_pvp::client
