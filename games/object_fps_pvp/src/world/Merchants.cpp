#include "object_fps_pvp/world/Merchants.hpp"

#include "data/FieldTable.hpp"
#include "data/JsonFields.hpp"
#include "object_fps_pvp/sim/Arena.hpp"
#include "object_fps_pvp/world/Fixtures.hpp"
#include "object_fps_pvp/world/PvpWorld.hpp"
#include "world/ContentLists.hpp"
#include "world/ContentReading.hpp"
#include "world/ItemContentFields.hpp"
#include "world/Records.hpp"

#include <algorithm>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>

namespace object_fps_pvp::world {

namespace {

struct MerchantFileTables final {
    ItemTables items;
};
template <typename Fields>
using Table = data::FieldTable<Fields, MerchantFileTables>;

// The first item two of them name (none: each names another).
template <typename Named>
std::optional<std::string> NamedTwice(const std::optional<std::vector<Named>>& list, const std::string& name, const MerchantFileTables& tables) {
    std::set<std::uint32_t> before;
    for (const Named& each : list.value_or(std::vector<Named>{})) {
        if (!before.insert(each.definition).second) return name + " names '" + tables.items.items[each.definition].id + "' twice";
    }
    return std::nullopt;
}

const Table<Merchant>& MerchantFields() {
    static const Table<Merchant> table = [] {
        const data::Words item{"アイテム", "Item"};
        const auto price = Table<ItemPrice>()
                               .Reference("item", &ItemPrice::definition, item, sim::ItemFiles(), ItemNamed<MerchantFileTables>())
                               .Help({"渡すアイテム", "The item handed over"})
                               .Integer("count", &ItemPrice::count, {"個数", "Count"}, 1, {.min = 1.0, .max = data::kMostUnsigned32})
                               .Help({"いくつ渡すか。いくつかの束に分かれていてもかまいません", "How many, from as many stacks as it takes"});
        const auto rate = Table<ItemRate>()
                              .Reference("item", &ItemRate::definition, item, sim::ItemFiles(), ItemNamed<MerchantFileTables>())
                              .Help({"割合を別に決めるアイテム", "The item with a rate of its own"})
                              .Integer("rate", &ItemRate::rate, {"買い取る割合（%）", "Pays (%)"}, 50, {.min = 0.0, .max = kWholePercent})
                              .Help({"0 なら買い取りません", "0: does not buy it"});
        const auto buys = Table<MerchantBuys>()
                              .Integer("rate", &MerchantBuys::rate, {"買い取る割合（%）", "Pays (%)"}, 50, {.min = 1.0, .max = kWholePercent})
                              .Help({"「価値」の何 % で買い取るか。「別に決める物」にない物すべて", "What it pays, in percent of the item's Value, for all but Other rates"})
                              .Reference("gives", &MerchantBuys::gives, {"買い取りで渡す物", "Gives for them"}, sim::ItemFiles(), ItemNamed<MerchantFileTables>())
                              .Help({"重ねられて、価値のある物だけ", "An item that stacks and has a value"})
                              .Line("line", &MerchantBuys::line, {"売るときの台詞", "Line when buying"}, {.line = "{id}.buys"})
                              .Help({"プレイヤーが物を売るときの言葉", "What they say as a player sells"})
                              .List("other", &MerchantBuys::other, {"別に決める物", "Other rates"}, data::GroupElement(item, rate), {.min = 1})
                              .Help({"割合がほかと違うアイテム。買い取らない物もここに入れます", "Items bought at another rate, or not at all"})
                              .Rule("gives", {"重ねられて、価値のある物を選んでください", "It has to stack and to have a value"},
                                    [](const MerchantBuys& read, const MerchantFileTables& tables) {
                                        const sim::ItemDefinition& given = tables.items.items[read.gives];
                                        return given.stack && given.value ? std::nullopt : std::optional("gives '" + given.id + "', which does not stack or has no value");
                                    })
                              .Rule("other", {"同じアイテムが二つあります", "One item twice"},
                                    [](const MerchantBuys& read, const MerchantFileTables& tables) { return NamedTwice(read.other, "other", tables); });
        const auto offer = Table<MerchantOffer>()
                               .Id("id", &MerchantOffer::id, {"ID", "Id"}, sim::kMaxContentIdBytes, "offer_1")
                               .Text("name", &MerchantOffer::name, {"名前", "Name"}, {.notEmpty = true, .initial = "新しい品物"})
                               .Help({"選ぶ画面に出る名前", "Its name where one is chosen"})
                               .Integer("chance", &MerchantOffer::chance, {"1 局に出る確率（%）", "Chance per game (%)"}, 100, {.min = 1.0, .max = kWholePercent})
                               .Help({"空なら必ず出ます", "Empty: always there"})
                               .Integer("limit", &MerchantOffer::limit, {"1 人が受け取れる回数", "Times per player"}, 1, {.min = 1.0, .max = data::kMostUnsigned32})
                               .Help({"空なら制限なし", "Empty: any number"})
                               .List("items", &MerchantOffer::items, {"中身", "Items"},
                                     data::GroupElement(item, ItemContentFields<PickupContent, MerchantFileTables>()), {.min = 1})
                               .Help({"選ぶと、全部いっしょに受け取ります", "Whoever chooses it is given all of these"})
                               .List("cost", &MerchantOffer::cost, {"値段", "Price"}, data::GroupElement({"渡すもの", "Hands over"}, price), {.min = 1})
                               .Help({"空なら無料", "Empty: free"})
                               .Rule("cost", {"同じアイテムが二つあります", "One item twice"},
                                     [](const MerchantOffer& read, const MerchantFileTables& tables) { return NamedTwice(read.cost, "cost", tables); });
        return Table<Merchant>()
            .Version(1)
            .Id("id", &Merchant::id, {"ID", "Id"}, kMaxMerchantIdBytes)
            .Text("name", &Merchant::name, {"名前", "Name"}, {.notEmpty = true})
            .Help({"話しかけたときに出る名前", "The name shown as someone talks to them"})
            .Line("greeting", &Merchant::greeting, {"あいさつ", "Greeting"}, {.line = "{id}.greeting"})
            .Help({"話しかけたとき、最初に出る言葉", "What they say first"})
            .Line("no_room", &Merchant::noRoom, {"持ちきれないとき", "When it does not fit"}, {.line = "{id}.no_room"})
            .Help({"品物が持ち物に入りきらないときの言葉", "What they say when what was chosen does not fit"})
            .List("offers", &Merchant::offers, {"品物", "Offers"}, data::GroupElement({"品物", "Offer"}, offer), {.min = 1, .unique = "id"})
            .Help({"この商人から受け取れる品物。上から順に並びます", "What can be had from them, listed in this order"})
            .Group("buys", &Merchant::buys, {"買い取り", "Buying"}, buys)
            .Help({"空なら、この商人は何も買い取りません", "Empty: they buy nothing"})
            .Rule("no_room", {"あいさつと同じ台詞IDです", "The same line id as the greeting"}, [](const Merchant& read, const MerchantFileTables&) {
                return read.greeting.line == read.noRoom.line ? std::optional<std::string>("greeting and no_room have one line id") : std::nullopt;
            })
            .Rule("buys", {"ほかの台詞と同じ台詞IDです", "The line id of another line"}, [](const Merchant& read, const MerchantFileTables&) {
                return read.buys && (read.buys->line.line == read.greeting.line || read.buys->line.line == read.noRoom.line)
                           ? std::optional<std::string>("buys.line has the line id of greeting or no_room")
                           : std::nullopt;
            });
    }();
    return table;
}

} // namespace

data::RecordNote MerchantRecord() {
    return {.files = MerchantList(),
            .added = data::RecordNote::New{.file = "merchants/{id}/merchant.json", .type = "text", .id = "object_fps_pvp.merchant.{id}"},
            .id = "id",
            .title = "name",
            .fields = MerchantFields().Notes()};
}

const Merchant* MerchantContent::Find(const std::string_view id) const {
    const auto found = std::find_if(merchants.begin(), merchants.end(), [&](const Merchant& merchant) { return merchant.id == id; });
    return found == merchants.end() ? nullptr : &*found;
}

namespace {

std::optional<Merchant> ReadMerchant(const std::string_view text, const ItemTables& tables, data::Refusal& refusal) {
    return data::ReadOrRefuse(refusal, [&] {
        const auto document = data::ParseDocument(text);
        return MerchantFields().Read(data::AsObject(document.Root(), "the merchant"), {tables}, "the merchant");
    });
}

} // namespace

std::optional<Merchant> ParseMerchant(const std::string_view text, const ItemTables& tables, std::string& error) {
    data::Refusal refusal;
    auto merchant = ReadMerchant(text, tables, refusal);
    error = std::move(refusal.detail);
    return merchant;
}

std::optional<data::Refusal> AddLines(sim::LineTexts& lines, const Merchant& merchant) {
    auto wrong = lines.Add(merchant.greeting.line, merchant.greeting.text, "greeting");
    auto after = lines.Add(merchant.noRoom.line, merchant.noRoom.text, "no_room");
    if (!wrong) wrong = std::move(after);
    if (merchant.buys) {
        auto buying = lines.Add(merchant.buys->line.line, merchant.buys->line.text, "buys.line");
        if (!wrong) wrong = std::move(buying);
    }
    return wrong;
}

MerchantContent ReadMerchants(ContentReading& reading, const ItemTables& tables, sim::LineTexts& lines) {
    MerchantContent content;
    const auto files = reading.List(
        MerchantList(), [](const std::string_view text, std::string& error) { return ParseFolders(text, "merchants", "merchant", error); });
    for (const ContentReading::File& file : files.value_or(std::vector<ContentReading::File>{})) {
        if (!file.text) continue;
        data::Refusal refusal;
        auto merchant = ReadMerchant(*file.text, tables, refusal);
        if (!merchant) {
            reading.Refuse(file.path, std::move(refusal));
            continue;
        }
        auto wrong = AddLines(lines, *merchant);
        if (content.Find(merchant->id) != nullptr) {
            wrong = data::Refusal{.member = "id",
                                  .message = data::Words{"同じIDの商人がいます", "Another merchant has this id"},
                                  .detail = "another merchant has the id '" + merchant->id + "'"};
        }
        if (wrong) {
            reading.Refuse(file.path, std::move(*wrong));
        } else {
            reading.Read(file.path);
        }
        content.merchants.push_back(std::move(*merchant));
    }
    return content;
}

std::optional<MerchantContent> LoadMerchants(const std::string& root, const GameContent& game, std::string& error) {
    ContentReading reading(root);
    sim::LineTexts lines = LinesOf(game);
    MerchantContent content = ReadMerchants(reading, ItemTables{game.weapons, game.items}, lines);
    const std::vector<ContentProblem>& problems = reading.Result().problems;
    error = problems.empty() ? std::string() : problems.front().error;
    if (!problems.empty()) return std::nullopt;
    return content;
}

} // namespace object_fps_pvp::world
