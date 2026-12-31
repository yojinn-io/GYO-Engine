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
#include <stdexcept>
#include <utility>

namespace object_fps_pvp::world {

namespace {

struct MerchantFileTables final {
    ItemTables items;
};
template <typename Fields>
using Table = data::FieldTable<Fields, MerchantFileTables>;

const Table<Merchant>& MerchantFields() {
    static const Table<Merchant> table = [] {
        const auto offer = Table<MerchantOffer>()
                               .Id("id", &MerchantOffer::id, {"ID", "Id"}, sim::kMaxContentIdBytes, "offer_1")
                               .Text("name", &MerchantOffer::name, {"名前", "Name"}, {.notEmpty = true, .initial = "新しい品物"})
                               .Help({"選ぶ画面に出る名前", "Its name where one is chosen"})
                               .List("items", &MerchantOffer::items, {"中身", "Items"},
                                     data::GroupElement({"アイテム", "Item"}, ItemContentFields<PickupContent, MerchantFileTables>()), {.min = 1})
                               .Help({"選ぶと、全部いっしょに受け取ります", "Whoever chooses it is given all of these"});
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
            .Rule("no_room", {"あいさつと同じ台詞IDです", "The same line id as the greeting"}, [](const Merchant& read, const MerchantFileTables&) {
                return read.greeting.line == read.noRoom.line ? std::optional<std::string>("greeting and no_room have one line id") : std::nullopt;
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
    return wrong ? wrong : after;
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
