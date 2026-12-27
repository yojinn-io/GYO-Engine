#include "object_fps_pvp/world/Merchants.hpp"

#include "data/FieldTable.hpp"
#include "data/JsonFields.hpp"
#include "object_fps_pvp/sim/Arena.hpp"
#include "object_fps_pvp/world/Fixtures.hpp"
#include "world/ContentLists.hpp"
#include "world/ContentText.hpp"
#include "world/ItemContentFields.hpp"
#include "world/Records.hpp"

#include "engine/io/fs/NativeFileSystem.hpp"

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

data::RecordNote MerchantRecord() { return {.files = MerchantList(), .id = "id", .title = "name", .fields = MerchantFields().Notes()}; }

const Merchant* MerchantContent::Find(const std::string_view id) const {
    const auto found = std::find_if(merchants.begin(), merchants.end(), [&](const Merchant& merchant) { return merchant.id == id; });
    return found == merchants.end() ? nullptr : &*found;
}

std::optional<Merchant> ParseMerchant(const std::string_view text, const ItemTables& tables, std::string& error) {
    error.clear();
    try {
        const auto document = data::ParseDocument(text);
        return MerchantFields().Read(data::AsObject(document.Root(), "the merchant"), {tables}, "the merchant");
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

std::optional<MerchantContent> LoadMerchants(const std::string& root, const ItemTables& tables, std::string& error) {
    error.clear();
    GYO::Engine::IO::FS::NativeFileSystem fs;
    const std::string folder = root + "/merchants/";
    auto listText = ReadContentText(fs, folder + "merchants.json", error);
    if (!listText) return std::nullopt;
    std::vector<std::string> list;
    try {
        const auto document = data::ParseDocument(*listText);
        const auto json = data::AsObject(document.Root(), "the merchant list");
        data::OnlyMembers(json, {"version", "merchants"}, "the merchant list");
        if (data::Integer(data::Member(json, "version"), "version") != 1) throw std::runtime_error("unsupported version");
        const auto files = data::Member(json, "merchants").AsArray();
        if (!files) throw std::runtime_error("merchants is not an array");
        for (const auto file : *files) list.push_back(data::ContentPath(file, "a merchant file"));
        if (list.empty()) throw std::runtime_error("the list names no merchant");
    } catch (const std::exception& exception) {
        error = folder + "merchants.json: " + exception.what();
        return std::nullopt;
    }
    MerchantContent content;
    for (const std::string& name : list) {
        const std::string path = folder + name;
        auto text = ReadContentText(fs, path, error);
        if (!text) return std::nullopt;
        auto merchant = ParseMerchant(*text, tables, error);
        if (!merchant) {
            error = path + ": " + error;
            return std::nullopt;
        }
        if (content.Find(merchant->id) != nullptr) {
            error = path + ": another merchant has the id '" + merchant->id + "'";
            return std::nullopt;
        }
        content.merchants.push_back(std::move(*merchant));
    }
    return content;
}

} // namespace object_fps_pvp::world
