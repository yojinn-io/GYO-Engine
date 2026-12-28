#include "object_fps_pvp/client/Merchants.hpp"

#include "data/JsonFields.hpp"
#include "object_fps_pvp/client/CarriedPlacer.hpp"
#include "object_fps_pvp/sim/Arena.hpp"
#include "object_fps_pvp/world/Fixtures.hpp"
#include "world/ContentText.hpp"

#include "engine/io/fs/NativeFileSystem.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace object_fps_pvp::client {

namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;
namespace PW = object_fps_pvp::world;

namespace {

// An id of the merchants' data: 1 to limit bytes (a merchant's: as a scene's merchant names it, world::kMaxMerchantIdBytes).
std::string ReadId(const Json::ObjectView& object, const std::string_view key, const std::string& what, const std::size_t limit) {
    std::string id = data::String(data::Member(object, key), what);
    if (id.empty() || id.size() > limit) throw std::runtime_error(what + " is not 1 to " + std::to_string(limit) + " bytes");
    return id;
}

std::string ReadWords(const Json::ObjectView& object, const std::string_view key, const std::string& what) {
    std::string words = data::String(data::Member(object, key), what);
    if (words.empty()) throw std::runtime_error(what + " is empty");
    return words;
}

MerchantLine ReadLine(const Json::ObjectView& merchant, const std::string_view key) {
    const std::string name(key);
    const auto object = data::AsObject(data::Member(merchant, key), name);
    data::OnlyMembers(object, {"line", "text"}, name);
    return MerchantLine{ReadWords(object, "line", name + ".line"), ReadWords(object, "text", name + ".text")};
}

MerchantOffer ReadOffer(const Json::Value& value, const PW::ItemTables& tables, const std::size_t index) {
    const std::string at = "offers[" + std::to_string(index) + "]";
    const auto object = data::AsObject(value, at);
    data::OnlyMembers(object, {"id", "name", "items"}, at);
    MerchantOffer offer;
    offer.id = ReadId(object, "id", at + ".id", sim::kMaxContentIdBytes);
    offer.name = ReadWords(object, "name", at + ".name");
    const auto items = data::Member(object, "items").AsArray();
    if (!items) throw std::runtime_error(at + ".items is not an array");
    for (const auto item : *items) {
        const std::string where = at + ".items[" + std::to_string(offer.items.size()) + "]";
        offer.items.push_back(PW::ReadItemContent(data::AsObject(item, where), tables, where));
    }
    if (offer.items.empty()) throw std::runtime_error(at + ".items is empty");
    return offer;
}

} // namespace

const Merchant* MerchantContent::Find(const std::string_view id) const {
    const auto found = std::find_if(merchants.begin(), merchants.end(), [&](const Merchant& merchant) { return merchant.id == id; });
    return found == merchants.end() ? nullptr : &*found;
}

std::optional<Merchant> ParseMerchant(const std::string_view text, const PW::ItemTables& tables, std::string& error) {
    error.clear();
    try {
        const auto document = data::ParseDocument(text);
        const auto json = data::AsObject(document.Root(), "the merchant");
        data::OnlyMembers(json, {"version", "id", "name", "greeting", "no_room", "offers"}, "the merchant");
        if (data::Integer(data::Member(json, "version"), "version") != 1) throw std::runtime_error("unsupported version");
        Merchant merchant;
        merchant.id = ReadId(json, "id", "id", PW::kMaxMerchantIdBytes);
        merchant.name = ReadWords(json, "name", "name");
        merchant.greeting = ReadLine(json, "greeting");
        merchant.noRoom = ReadLine(json, "no_room");
        if (merchant.greeting.line == merchant.noRoom.line) throw std::runtime_error("greeting and no_room have one line id");
        const auto offers = data::Member(json, "offers").AsArray();
        if (!offers) throw std::runtime_error("offers is not an array");
        for (const auto offer : *offers) {
            MerchantOffer read = ReadOffer(offer, tables, merchant.offers.size());
            const bool taken = std::any_of(merchant.offers.begin(), merchant.offers.end(), [&](const MerchantOffer& other) { return other.id == read.id; });
            if (taken) throw std::runtime_error("two offers have the id '" + read.id + "'");
            merchant.offers.push_back(std::move(read));
        }
        if (merchant.offers.empty()) throw std::runtime_error("offers is empty");
        return merchant;
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

std::optional<MerchantContent> LoadMerchants(const std::string& root, const PW::ItemTables& tables, std::string& error) {
    error.clear();
    GYO::Engine::IO::FS::NativeFileSystem fs;
    const std::string folder = root + "/merchants/";
    auto listText = PW::ReadContentText(fs, folder + "merchants.json", error);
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
        auto text = PW::ReadContentText(fs, path, error);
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

GiveResult GiveOffer(const PW::GameRules& rules, const std::span<const PW::CarriedItem> carried, const MerchantOffer& offer) {
    CarriedPlacer placer(rules, carried);
    GiveResult result;
    for (std::size_t index = 0; index < offer.items.size(); ++index) {
        PlacedItem placed = placer.Place(offer.items[index]);
        if (placed.refused || placed.left != 0) return GiveResult{GiveRefusal{index, placed.refused}, {}, {}};
        result.given.push_back(GivenItem{std::move(placed.slots)});
    }
    result.carried = placer.Carried();
    return result;
}

Base::Result<GiveResult, SaveFailure> GiveOfferToSave(const std::string& path, const PW::GameRules& rules, const MerchantOffer& offer) {
    GiveResult given;
    bool unsettled = false;
    auto written = RewriteSaveIf(path, [&](PlayerSave& save) {
        unsettled = Unsettled(save);
        if (unsettled) return false;
        given = GiveOffer(rules, save.body.items, offer);
        if (given.refused) return false;
        save.body.items = given.carried;
        return true;
    });
    if (!written) return Base::Err(std::move(written).error());
    if (unsettled) return Base::Err(SaveFailure::Make(SaveFailureCode::Unsettled, path));
    return given;
}

} // namespace object_fps_pvp::client
