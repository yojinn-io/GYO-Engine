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
                               .List("items", &MerchantOffer::items, {"中身", "Items"},
                                     data::GroupElement({"アイテム", "Item"}, ItemContentFields<PickupContent, MerchantFileTables>()), {.min = 1});
        return Table<Merchant>()
            .Version(1)
            .Id("id", &Merchant::id, {"ID", "Id"}, kMaxMerchantIdBytes)
            .Text("name", &Merchant::name, {"名前", "Name"}, {.notEmpty = true})
            .Line("greeting", &Merchant::greeting, {"あいさつ", "Greeting"}, {.line = "{id}.greeting"})
            .Line("no_room", &Merchant::noRoom, {"持ちきれないとき", "When it does not fit"}, {.line = "{id}.no_room"})
            .List("offers", &Merchant::offers, {"品物", "Offers"}, data::GroupElement({"品物", "Offer"}, offer), {.min = 1, .unique = "id"})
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

std::optional<std::vector<std::string>> ParseMerchantList(const std::string_view text, std::string& error) {
    data::Refusal refusal;
    auto list = data::ReadOrRefuse(refusal, [&] {
        const auto document = data::ParseDocument(text);
        const auto json = data::AsObject(document.Root(), "the merchant list");
        data::OnlyMembers(json, {"version", "merchants"}, "the merchant list");
        if (data::Integer(data::Member(json, "version"), "version") != 1) throw std::runtime_error("unsupported version");
        const auto files = data::Member(json, "merchants").AsArray();
        if (!files) throw std::runtime_error("merchants is not an array");
        std::vector<std::string> names;
        for (const auto file : *files) names.push_back(data::ContentPath(file, "a merchant file"));
        if (names.empty()) throw std::runtime_error("the list names no merchant");
        return names;
    });
    error = std::move(refusal.detail);
    return list;
}

} // namespace

std::optional<Merchant> ParseMerchant(const std::string_view text, const ItemTables& tables, std::string& error) {
    data::Refusal refusal;
    auto merchant = ReadMerchant(text, tables, refusal);
    error = std::move(refusal.detail);
    return merchant;
}

MerchantContent ReadMerchants(ContentReading& reading, const ItemTables& tables, sim::LineTexts& lines) {
    MerchantContent content;
    const auto files = reading.List(MerchantList(), ParseMerchantList);
    for (const ContentReading::File& file : files.value_or(std::vector<ContentReading::File>{})) {
        if (!file.text) continue;
        data::Refusal refusal;
        auto merchant = ReadMerchant(*file.text, tables, refusal);
        if (!merchant) {
            reading.Refuse(file.path, std::move(refusal));
            continue;
        }
        auto wrong = lines.Add(merchant->greeting.line, merchant->greeting.text, "greeting");
        const auto after = lines.Add(merchant->noRoom.line, merchant->noRoom.text, "no_room");
        if (!wrong) wrong = after;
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
    sim::LineTexts lines;
    // The game's own were found right among themselves when they were read.
    for (const character::CharacterDefinition& kind : game.characters.kinds) {
        if (kind.corpseName) (void)lines.Add(kind.corpseName->line, kind.corpseName->text, "corpse_name");
    }
    for (const sim::EffectDefinition& effect : game.effects) (void)lines.Add(effect.name.line, effect.name.text, "name");
    for (const sim::ItemDefinition& item : game.items) (void)lines.Add(item);
    MerchantContent content = ReadMerchants(reading, ItemTables{game.weapons, game.items}, lines);
    const std::vector<ContentProblem>& problems = reading.Result().problems;
    error = problems.empty() ? std::string() : problems.front().error;
    if (!problems.empty()) return std::nullopt;
    return content;
}

} // namespace object_fps_pvp::world
