// The merchants (client/Merchants.hpp; merchant declaration 4.2, 4.3, 10.1): the shipped data reads and every merchant a
// scene stands is in it; a file that may not be read is not, naming where; an offer goes to a carried list all at once
// or not at all, by the pickup's rule.
#include <doctest/doctest.h>

#include "MerchantTestSupport.hpp"
#include "WorldTestSupport.hpp"

#include "object_fps_pvp/client/Merchants.hpp"
#include "object_fps_pvp/client/Screens.hpp"
#include "object_fps_pvp/world/Fixtures.hpp"
#include "object_fps_pvp/world/ItemPlans.hpp"
#include "object_fps_pvp/world/PvpWorld.hpp"

#include "engine/json/Document.hpp"

#include <filesystem>
#include <fstream>
#include <random>
#include <string>
#include <vector>

using namespace object_fps_pvp::test;
namespace PC = object_fps_pvp::client;

namespace {

PW::ItemTables ShippedTables() {
    const auto game = ShippedContent();
    return PW::ItemTables{game->weapons, game->items};
}

PC::MerchantContent ShippedMerchantContent() {
    std::string error;
    const auto game = ContentAsShipped();
    auto merchants = PW::LoadMerchants(PVP_SHIPPED_ROOT, *game, error);
    REQUIRE_MESSAGE(merchants.has_value(), error);
    return std::move(*merchants);
}

// The rules a World plays the shipped content with (only the items and the character's slots matter here).
PW::GameRules ShippedRules() { return PW::GameRulesOf(*ShippedContent(), PW::RuleTables{}, 0); }

const PC::MerchantOffer& NailerKit(const PC::MerchantContent& merchants) {
    const PC::Merchant* outfitter = merchants.Find("outfitter");
    REQUIRE(outfitter != nullptr);
    REQUIRE(!outfitter->offers.empty());
    return outfitter->offers[0];
}

// A content root of the test's own, removed after it: merchants/merchants.json names each file written.
struct MerchantFolder final {
    std::filesystem::path root;
    MerchantFolder() {
        std::random_device random;
        root = std::filesystem::temp_directory_path() / ("gyo_pvp_merchants_" + std::to_string(random()) + "_" + std::to_string(random()));
        std::filesystem::create_directories(root / "merchants");
    }
    ~MerchantFolder() {
        std::error_code ignored;
        std::filesystem::remove_all(root, ignored);
    }
    MerchantFolder(const MerchantFolder&) = delete;
    MerchantFolder& operator=(const MerchantFolder&) = delete;
    void Write(const std::string& name, const std::string& text) const {
        const std::filesystem::path path = root / "merchants" / name;
        std::filesystem::create_directories(path.parent_path());
        std::ofstream out(path, std::ios::binary);
        out << text;
    }
    std::string Load(const std::string& expected) const {
        std::string error;
        CHECK_FALSE(PW::LoadMerchants(root.string(), *ShippedContent(), error).has_value());
        CHECK_MESSAGE(error.find(expected) != std::string::npos, error);
        return error;
    }
};

// A merchant's file: the shipped one's shape with parts replaced.
std::string MerchantText(const std::string& id = "outfitter", const std::string& greeting = R"({"line": "a.greeting", "text": "hello"})",
                         const std::string& noRoom = R"({"line": "a.no_room", "text": "no room"})",
                         const std::string& offers = R"([{"id": "kit", "name": "Kit", "items": [{"item": "nailer_v2", "rounds": 12}]}])",
                         const std::string& extra = "") {
    return R"({"version": 1, "id": ")" + id + R"(", "name": "Merchant", "greeting": )" + greeting + R"(, "no_room": )" + noRoom +
           R"(, "offers": )" + offers + extra + "}";
}

PW::CarriedItem Carried(const std::string& item, const std::string& slot, const std::uint32_t rounds = 0, const std::uint32_t count = 0) {
    return PW::CarriedItem{item, slot, rounds, count};
}

} // namespace

TEST_CASE("client: merchants: every shipped merchant reads; a merchant file reads to what it says, its items in order") {
    CHECK_MESSAGE(!ShippedMerchantContent().merchants.empty(), "[mc-load-shipped]");
    // The values are the test's own merchant's: a shipped one's are its author's to change.
    const PC::MerchantContent merchants = OwnMerchants(ShippedTables());
    const PC::Merchant& merchant = merchants.merchants.front();
    CHECK_MESSAGE(merchant.id == "outfitter", "[mc-load-read]");
    CHECK_MESSAGE(merchant.name == "店の人", "[mc-load-read]");
    CHECK_MESSAGE(merchant.greeting == (object_fps_pvp::sim::ItemLine{"own.greeting", "いらっしゃい。"}), "[mc-load-read] the greeting");
    CHECK_MESSAGE(merchant.noRoom == (object_fps_pvp::sim::ItemLine{"own.no_room", "もう持てません。"}), "[mc-load-read] no_room");
    REQUIRE_MESSAGE(merchant.offers.size() == 2, "[mc-load-read]");
    const PC::MerchantOffer& kit = merchant.offers[0];
    CHECK_MESSAGE((kit.id == "kit" && kit.name == "Kit"), "[mc-load-read]");
    REQUIRE_MESSAGE(kit.items.size() == 3, "[mc-load-read]");
    const PW::GameRules rules = ShippedRules();
    CHECK_MESSAGE(rules.items[kit.items[0].definition].id == "nailer_v2", "[mc-load-read]");
    CHECK_MESSAGE(kit.items[0].rounds == 12, "[mc-load-read]");
    for (const std::size_t i : {std::size_t{1}, std::size_t{2}}) {
        CHECK_MESSAGE(rules.items[kit.items[i].definition].id == "nail_ammo", "[mc-load-read]");
        CHECK_MESSAGE(kit.items[i].count == 60, "[mc-load-read]");
    }
    CHECK_MESSAGE(merchant.offers[1].id == "backpack", "[mc-load-read]");
}

TEST_CASE("client: merchants: a file that may not be read is not, its error naming the file and where in it") {
    MerchantFolder folder;
    SUBCASE("no list") { folder.Load("merchants.json"); }
    SUBCASE("a merchant file the list names is not there") {
        folder.Write("merchants.json", R"({"version": 1, "merchants": ["a/merchant.json"]})");
        folder.Load("a/merchant.json");
    }
    SUBCASE("the list of another version") {
        folder.Write("merchants.json", R"({"version": 2, "merchants": ["a/merchant.json"]})");
        folder.Load("version");
    }
    SUBCASE("the list names no merchant") {
        folder.Write("merchants.json", R"({"version": 1, "merchants": []})");
        folder.Load("merchants.json");
    }
    SUBCASE("a merchant's file") {
        folder.Write("merchants.json", R"({"version": 1, "merchants": ["a/merchant.json"]})");
        const auto fails = [&](const std::string& text, const std::string& expected, const std::string& tag) {
            CAPTURE(tag);
            folder.Write("a/merchant.json", text);
            const std::string error = folder.Load(expected);
            CHECK_MESSAGE(error.find("a/merchant.json") != std::string::npos, tag, " names the file: ", error);
        };
        // The file as written here reads (the cases below differ from it in one thing).
        folder.Write("a/merchant.json", MerchantText());
        std::string error;
        REQUIRE_MESSAGE(PW::LoadMerchants(folder.root.string(), *ShippedContent(), error).has_value(), error);

        fails(MerchantText("outfitter", R"({"line": "a.greeting", "text": "hello"})", R"({"line": "a.no_room", "text": "no room"})",
                           R"([{"id": "kit", "name": "Kit", "items": [{"item": "nailer_v2", "rounds": 12}, {"item": "no_such", "count": 1}]}])"),
              "offers[0].items[1].item 'no_such'", "[mc-load-errors] an item no item table has");
        const auto nameless = [](const std::string& name) {
            std::string text = MerchantText();
            return text.replace(text.find(name), name.size(), R"("name": "")");
        };
        fails(nameless(R"("name": "Merchant")"), ": name is empty", "[mc-load-errors] a merchant without a name");
        fails(nameless(R"("name": "Kit")"), "offers[0].name is empty", "[mc-load-errors] an offer without a name");
        fails(MerchantText("outfitter", R"({"line": "a.greeting", "text": "hello"})", R"({"line": "a.no_room", "text": "no room"})",
                           R"([{"id": "kit", "name": "Kit", "items": [{"item": "nailer_v2", "rounds": 13}]}])"),
              "offers[0].items[0]", "[mc-load-errors] more rounds than the magazine (PlanInstance)");
        fails(MerchantText("outfitter", R"({"line": "a.greeting", "text": "hello"})", R"({"line": "a.no_room", "text": "no room"})",
                           R"([{"id": "kit", "name": "Kit", "items": [{"item": "nail_ammo", "count": 61}]}])"),
              "offers[0].items[0]", "[mc-load-errors] more than a stack (PlanInstance)");
        fails(MerchantText("outfitter", R"({"line": "a.greeting", "text": "hello"})", R"({"line": "a.no_room", "text": "no room"})",
                           R"([{"id": "kit", "name": "Kit", "items": [{"item": "nailer_v2", "rounds": 12}]}])", R"(, "price": 0)"),
              "price", "[mc-load-errors] a key the file does not have");
        fails(MerchantText("outfitter", R"({"line": "a.greeting", "text": "hello"})", R"({"line": "a.no_room", "text": "no room"})",
                           R"([{"id": "kit", "name": "Kit", "items": [{"item": "nailer_v2", "rounds": 12}]},)"
                           R"( {"id": "kit", "name": "Kit 2", "items": [{"item": "nail_ammo", "count": 1}]}])"),
              "kit", "[mc-load-errors] two offers of one id");
        fails(MerchantText("outfitter", R"({"line": "", "text": "hello"})"), "greeting.line", "[mc-load-errors] an empty greeting line");
        fails(MerchantText("outfitter", R"({"line": "a.greeting", "text": "hello"})", R"({"line": "a.no_room", "text": ""})"), "no_room.text",
              "[mc-load-errors] an empty no_room text");
        fails(MerchantText("outfitter", R"({"line": "a.greeting", "text": "hello"})", R"({"line": "a.greeting", "text": "no room"})"),
              "one line id", "[mc-load-errors] greeting and no_room of one line");
        fails(MerchantText("outfitter", R"({"line": "a.greeting", "text": "hello"})", R"({"line": "a.no_room", "text": "no room"})", "[]"),
              "offers is empty", "[mc-load-errors] no offer");
        fails(MerchantText("outfitter", R"({"line": "a.greeting", "text": "hello"})", R"({"line": "a.no_room", "text": "no room"})",
                           R"([{"id": "kit", "name": "Kit", "items": []}])"),
              "offers[0].items is empty", "[mc-load-errors] an offer of nothing");
        fails(MerchantText(""), "id", "[mc-load-errors] an empty id");
        fails(MerchantText(std::string(PW::kMaxMerchantIdBytes + 1, 'm')), "id is 1 to 64 bytes", "[mc-load-errors] an id too long for a scene to name");
        fails("{ not json", "a/merchant.json", "[mc-load-errors] not JSON");
        fails(R"({"version": 2, "id": "a", "name": "A", "greeting": {"line": "a.g", "text": "g"}, "no_room": {"line": "a.n", "text": "n"},)"
              R"( "offers": [{"id": "kit", "name": "Kit", "items": [{"item": "nailer_v2", "rounds": 12}]}]})",
              "version", "[mc-load-errors] another version");
        fails(R"({"version": 1, "id": "a", "name": "A", "greeting": {"line": "a.g", "text": "g"},)"
              R"( "offers": [{"id": "kit", "name": "Kit", "items": [{"item": "nailer_v2", "rounds": 12}]}]})",
              "no_room", "[mc-load-errors] no no_room");
        fails(MerchantText("outfitter", R"({"line": "a.greeting", "text": "hello"})", R"({"line": "a.no_room", "text": "no room"})", R"({"id": "kit"})"),
              "offers is not an array", "[mc-load-errors] offers not a list");
        fails(MerchantText("outfitter", R"("hello")"), "greeting", "[mc-load-errors] a greeting that is not an object");
        fails(MerchantText("outfitter", R"({"line": "a.greeting", "text": "hello"})", R"({"line": "a.no_room", "text": "no room"})",
                           R"([{"id": "kit", "name": "Kit", "items": [{"item": "nailer_v2", "rounds": "twelve"}]}])"),
              "offers[0].items[0].rounds", "[mc-load-errors] rounds that are not a number, named where");
    }
    SUBCASE("a line id with another text in an item") {
        folder.Write("merchants.json", R"({"version": 1, "merchants": ["a/merchant.json"]})");
        folder.Write("a/merchant.json", MerchantText("outfitter", R"({"line": "item.nail_ammo.name", "text": "hello"})"));
        const std::string error = folder.Load("a/merchant.json: the line 'item.nail_ammo.name' has another text");
        CHECK_MESSAGE(error.find("merchants.json: ") == std::string::npos, "[mc-load-errors] ", error);
    }
    SUBCASE("a line id with another text in a character's corpse_name, or in its name") {
        folder.Write("merchants.json", R"({"version": 1, "merchants": ["a/merchant.json"]})");
        for (const std::string line : {"character.player.corpse_name", "character.inn_keeper.name"}) {
            CAPTURE(line);
            folder.Write("a/merchant.json", MerchantText("outfitter", R"({"line": ")" + line + R"(", "text": "hello"})"));
            CHECK_MESSAGE(!folder.Load("a/merchant.json: the line '" + line + "' has another text").empty(), "[ml-corpse-name-line] a merchant's");
        }
    }
    SUBCASE("two merchants of one id") {
        folder.Write("merchants.json", R"({"version": 1, "merchants": ["a/merchant.json", "b/merchant.json"]})");
        folder.Write("a/merchant.json", MerchantText());
        folder.Write("b/merchant.json", MerchantText());
        const std::string error = folder.Load("outfitter");
        CHECK_MESSAGE(error.find("b/merchant.json") != std::string::npos, "[mc-load-errors] the second file: ", error);
    }
}

TEST_CASE("client: merchants: what an offer asks and how often it is there, and what the merchant buys: read as written; what may not be is refused") {
    const PW::ItemTables tables = ShippedTables();
    const auto item = [&](const std::string& id) { return PW::FindItem(tables, id).value(); };
    std::string error;
    const auto offered = [](const std::string& has) {
        return MerchantText("outfitter", R"({"line": "a.greeting", "text": "hello"})", R"({"line": "a.no_room", "text": "no room"})",
                            R"([{"id": "kit", "name": "Kit", "items": [{"item": "nailer_v2", "rounds": 12}])" + has + "}]");
    };
    const auto buying = [](const std::string& has) {
        return MerchantText("outfitter", R"({"line": "a.greeting", "text": "hello"})", R"({"line": "a.no_room", "text": "no room"})",
                            R"([{"id": "kit", "name": "Kit", "items": [{"item": "nailer_v2", "rounds": 12}]}])", has);
    };
    const std::string line = R"("line": {"line": "a.buys", "text": "sell"})";

    const auto plain = PW::ParseMerchant(MerchantText(), tables, error);
    REQUIRE_MESSAGE(plain.has_value(), error);
    const PC::MerchantOffer& free = plain->offers.front();
    CHECK_MESSAGE((!free.chance && !free.limit && !free.cost && !plain->buys), "[pvp-merchant-fields] a file as it was says none of them");

    // More of an item than a stack of it holds, and of one that does not stack.
    const auto asked = PW::ParseMerchant(offered(R"(, "chance": 30, "limit": 2, "cost": [{"item": "nail_ammo", "count": 4294967295}, {"item": "patchwood_ak", "count": 2}])"), tables, error);
    REQUIRE_MESSAGE(asked.has_value(), error);
    const PC::MerchantOffer& kit = asked->offers.front();
    CHECK_MESSAGE((kit.chance == 30U && kit.limit == 2U), "[pvp-merchant-fields]");
    CHECK_MESSAGE((kit.cost == std::vector<PW::ItemPrice>{{item("nail_ammo"), 4294967295U}, {item("patchwood_ak"), 2}}), "[pvp-merchant-fields] the price, in its order");

    const auto buys = PW::ParseMerchant(buying(R"(, "buys": {"rate": 50, "gives": "cash", )" + line + R"(, "other": [{"item": "nailer_v2", "rate": 20}, {"item": "pack_basic", "rate": 0}, {"item": "patchwood_ak", "rate": 100}]})"), tables, error);
    REQUIRE_MESSAGE(buys.has_value(), error);
    CHECK_MESSAGE((buys->buys == PW::MerchantBuys{50, item("cash"), {"a.buys", "sell"}, std::vector<PW::ItemRate>{{item("nailer_v2"), 20}, {item("pack_basic"), 0}, {item("patchwood_ak"), 100}}}), "[pvp-merchant-fields] what it buys for");

    // Of the shipped items: one that stacks and has no value, whatever theirs are.
    PW::ItemTables worthless = tables;
    std::vector<object_fps_pvp::sim::ItemDefinition> without(tables.items.begin(), tables.items.end());
    without[item("cash")].value.reset();
    worthless.items = without;
    CHECK_MESSAGE(!PW::ParseMerchant(buying(R"(, "buys": {"rate": 50, "gives": "cash", )" + line + "}"), worthless, error).has_value(), "[pvp-merchant-fields-refused] no value");
    CHECK_MESSAGE(error.find("gives 'cash', which does not stack or has no value") != std::string::npos, "[pvp-merchant-fields-refused] " << error);

    const std::string rate = R"(, "buys": {"rate": 50, "gives": "cash", )";
    const std::vector<std::pair<std::string, std::string>> refused = {
        {offered(R"(, "chance": 0)"), "offers[0].chance"},
        {offered(R"(, "chance": 101)"), "offers[0].chance"},
        {offered(R"(, "chance": 30.5)"), "offers[0].chance"},
        {offered(R"(, "limit": 0)"), "offers[0].limit"},
        {offered(R"(, "limit": 1.5)"), "offers[0].limit"},
        {offered(R"(, "cost": [])"), "offers[0].cost"},
        {offered(R"(, "cost": [{"item": "nail_ammo", "count": 0}])"), "offers[0].cost[0].count"},
        {offered(R"(, "cost": [{"item": "nail_ammo", "count": 1.5}])"), "offers[0].cost[0].count"},
        {offered(R"(, "cost": [{"item": "nail_ammo", "count": 4294967296}])"), "offers[0].cost[0].count"},
        {offered(R"(, "cost": [{"item": "patchwood_ak"}])"), "count"},
        {offered(R"(, "cost": [{"item": "no_such", "count": 1}])"), "offers[0].cost[0].item 'no_such'"},
        {offered(R"(, "cost": [{"item": "nail_ammo", "count": 1}, {"item": "nail_ammo", "count": 2}])"), "cost names 'nail_ammo' twice"},
        {buying(R"(, "buys": {"rate": 50, "gives": "no_such", )" + line + "}"), "buys.gives 'no_such'"},
        {buying(R"(, "buys": {"rate": 50, )" + line + "}"), "gives"},
        {buying(R"(, "buys": {"rate": 50, "gives": "nailer_v2", )" + line + "}"), "gives 'nailer_v2', which does not stack or has no value"},
        {buying(R"(, "buys": {"rate": 0, "gives": "cash", )" + line + "}"), "buys.rate"},
        {buying(R"(, "buys": {"rate": 101, "gives": "cash", )" + line + "}"), "buys.rate"},
        {buying(R"(, "buys": {"rate": 50.5, "gives": "cash", )" + line + "}"), "buys.rate"},
        {buying(R"(, "buys": {"gives": "cash", )" + line + "}"), "rate"},
        {buying(R"(, "buys": {"rate": 50, "gives": "cash"})"), "line"},
        {buying(rate + line + R"(, "other": [{"item": "nailer_v2", "rate": 101}]})"), "buys.other[0].rate"},
        {buying(rate + line + R"(, "other": [{"item": "nailer_v2", "rate": -1}]})"), "buys.other[0].rate"},
        {buying(rate + line + R"(, "other": [{"item": "nailer_v2", "rate": 20.5}]})"), "buys.other[0].rate"},
        {buying(rate + line + R"(, "other": [{"item": "nailer_v2", "rate": 1}, {"item": "nailer_v2", "rate": 2}]})"), "other names 'nailer_v2' twice"},
        {buying(rate + R"("line": {"line": "a.no_room", "text": "no room"}})"), "buys.line has the line id"},
    };
    for (const auto& [text, what] : refused) {
        CHECK_MESSAGE(!PW::ParseMerchant(text, tables, error).has_value(), "[pvp-merchant-fields-refused] " << text);
        CHECK_MESSAGE(error.find(what) != std::string::npos, "[pvp-merchant-fields-refused] " << what << ": " << error);
    }

    MerchantFolder folder;
    folder.Write("merchants.json", R"({"version": 1, "merchants": ["a/merchant.json"]})");
    folder.Write("a/merchant.json", buying(rate + R"("line": {"line": "item.nail_ammo.name", "text": "sell"}})"));
    folder.Load("a/merchant.json: the line 'item.nail_ammo.name' has another text");
}

TEST_CASE("client: merchants: every merchant a shipped scene stands is a shipped merchant") {
    namespace Json = GYO::Engine::Json;
    const PC::MerchantContent merchants = ShippedMerchantContent();
    // A member of an object, as the text or the object it is.
    const auto member = [](const Json::ObjectView& object, const std::string_view key) {
        const auto found = object.Find(key);
        REQUIRE_MESSAGE(found, key);
        return *found;
    };
    std::size_t stood = 0;
    for (const auto& file : std::filesystem::directory_iterator(std::filesystem::path(PVP_SHIPPED_ROOT) / "scenes")) {
        if (file.path().extension() != ".json") continue;
        CAPTURE(file.path().string());
        std::ifstream in(file.path(), std::ios::binary);
        const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        auto document = Json::Parse(text);
        REQUIRE(document);
        const auto scene = document->Root().AsObject();
        REQUIRE(scene);
        const auto objects = member(*scene, "objects").AsArray();
        REQUIRE(objects);
        for (const Json::Value entry : *objects) {
            const auto object = entry.AsObject();
            REQUIRE(object);
            const auto set = member(*object, "set").AsString();
            REQUIRE(set);
            if (*set != PW::kMerchantsKind) continue;
            const auto data = member(*object, "data").AsObject();
            REQUIRE(data);
            const auto id = member(*data, "merchant").AsString();
            REQUIRE(id);
            CHECK_MESSAGE(merchants.Find(*id) != nullptr, "[mc-scene-merchants] ", std::string(*id));
            ++stood;
        }
    }
    CHECK_MESSAGE(stood > 0, "[mc-scene-merchants] a shipped scene stands a merchant");
}

namespace {

// The six pockets full of boxes.
std::vector<PW::CarriedItem> FullPockets() {
    std::vector<PW::CarriedItem> full;
    for (int n = 1; n <= 6; ++n) full.push_back(Carried("nail_ammo", "pocket_" + std::to_string(n), 0, 60));
    return full;
}

} // namespace

TEST_CASE("client: merchants: an offer to an empty list: the Nailer in primary, the two boxes in the first two pockets") {
    const PC::MerchantContent merchants = OwnMerchants(ShippedTables());
    const PC::GiveResult given = PC::GiveOffer(ShippedRules(), {}, NailerKit(merchants));
    REQUIRE_MESSAGE(!given.refused, "[mc-give-empty]");
    const std::vector<PW::CarriedItem> expected{Carried("nailer_v2", "primary", 12), Carried("nail_ammo", "pocket_1", 0, 60),
                                                Carried("nail_ammo", "pocket_2", 0, 60)};
    CHECK_MESSAGE(given.carried == expected, "[mc-give-empty]");
    const std::vector<PC::GivenItem> where{{{"primary"}}, {{"pocket_1"}}, {{"pocket_2"}}};
    CHECK_MESSAGE(given.given == where, "[mc-give-empty]");
}

TEST_CASE("client: merchants: asked again, an offer that does not fit is not given at all; with room again it is") {
    const PC::MerchantContent merchants = OwnMerchants(ShippedTables());
    const PW::GameRules rules = ShippedRules();
    const PC::MerchantOffer& kit = NailerKit(merchants);
    const PC::GiveResult first = PC::GiveOffer(rules, {}, kit);
    REQUIRE_MESSAGE(!first.refused, "[mc-give-repeat] the first");
    // Asked again with the weapon slots taken and the pockets full (the Nailer goes nowhere else): nothing is given.
    std::vector<PW::CarriedItem> filled = FullPockets();
    filled.insert(filled.begin(), first.carried.front());
    filled.push_back(Carried("patchwood_ak", "secondary", 30));
    const PC::GiveResult second = PC::GiveOffer(rules, filled, kit);
    REQUIRE_MESSAGE(second.refused.has_value(), "[mc-give-repeat] the second does not fit");
    CHECK_MESSAGE(second.refused->item == 0, "[mc-give-repeat] the Nailer is what does not fit");
    CHECK_MESSAGE(second.refused->refusal == PW::PickupRefusal::NoSlot, "[mc-give-repeat]");
    CHECK_MESSAGE(second.carried.empty(), "[mc-give-repeat] nothing given");
    CHECK_MESSAGE(second.given.empty(), "[mc-give-repeat] nothing given");
    // The player takes the Nailer off (to the stash, the player's own doing): the third gives again, the boxes to the
    // next pockets (the two before are full).
    std::vector<PW::CarriedItem> without(first.carried.begin() + 1, first.carried.end());
    const PC::GiveResult third = PC::GiveOffer(rules, without, kit);
    REQUIRE_MESSAGE(!third.refused, "[mc-give-repeat] the third");
    const std::vector<PW::CarriedItem> expected{Carried("nail_ammo", "pocket_1", 0, 60), Carried("nail_ammo", "pocket_2", 0, 60),
                                                Carried("nailer_v2", "primary", 12), Carried("nail_ammo", "pocket_3", 0, 60),
                                                Carried("nail_ammo", "pocket_4", 0, 60)};
    CHECK_MESSAGE(third.carried == expected, "[mc-give-repeat]");
    const std::vector<PC::GivenItem> where{{{"primary"}}, {{"pocket_3"}}, {{"pocket_4"}}};
    CHECK_MESSAGE(third.given == where, "[mc-give-repeat]");
}

TEST_CASE("client: merchants: a box fills the stacks carried first (the box before it too), the rest goes to the next free pocket") {
    const PC::MerchantContent merchants = OwnMerchants(ShippedTables());
    const std::vector<PW::CarriedItem> carried{Carried("nail_ammo", "pocket_1", 0, 30)};
    const PC::GiveResult given = PC::GiveOffer(ShippedRules(), carried, NailerKit(merchants));
    REQUIRE_MESSAGE(!given.refused, "[mc-give-merge]");
    // The first box: 30 to pocket_1's stack, 30 to pocket_2; the second: 30 to pocket_2's (the first box's), 30 to pocket_3.
    const std::vector<PW::CarriedItem> expected{Carried("nail_ammo", "pocket_1", 0, 60), Carried("nailer_v2", "primary", 12),
                                                Carried("nail_ammo", "pocket_2", 0, 60), Carried("nail_ammo", "pocket_3", 0, 30)};
    CHECK_MESSAGE(given.carried == expected, "[mc-give-merge]");
    const std::vector<PC::GivenItem> where{{{"primary"}}, {{"pocket_1", "pocket_2"}}, {{"pocket_2", "pocket_3"}}};
    CHECK_MESSAGE(given.given == where, "[mc-give-merge]");
}

TEST_CASE("client: merchants: a weapon goes in the free weapon slot, then in a pocket; a box in no weapon slot, a weapon in no other") {
    const PC::MerchantContent merchants = OwnMerchants(ShippedTables());
    const PW::GameRules rules = ShippedRules();
    const PC::MerchantOffer& kit = NailerKit(merchants);
    // One weapon slot taken: the other. Both taken, the pockets free: the first pocket.
    const PC::GiveResult beside = PC::GiveOffer(rules, std::vector<PW::CarriedItem>{Carried("patchwood_ak", "primary", 3)}, kit);
    REQUIRE_MESSAGE(!beside.refused, "[pvp-weapon-slots-alike]");
    CHECK_MESSAGE(beside.given.front() == PC::GivenItem{{"secondary"}}, "[pvp-weapon-slots-alike] beside the AK");
    const std::vector<PW::CarriedItem> armed{Carried("nailer_v2", "primary", 3), Carried("patchwood_ak", "secondary", 3)};
    const PC::GiveResult pocketed = PC::GiveOffer(rules, armed, kit);
    REQUIRE_MESSAGE(!pocketed.refused, "[mc-give-slot-kind] the weapon into a pocket");
    CHECK_MESSAGE(pocketed.given.front() == PC::GivenItem{{"pocket_1"}}, "[mc-give-slot-kind]");
    // The pockets full too: not into the backpack's slot, though it is free.
    std::vector<PW::CarriedItem> crowded = FullPockets();
    crowded.insert(crowded.end(), armed.begin(), armed.end());
    const PC::GiveResult weapon = PC::GiveOffer(rules, crowded, kit);
    REQUIRE_MESSAGE(weapon.refused.has_value(), "[mc-give-slot-kind] the weapon");
    CHECK_MESSAGE(weapon.refused->item == 0, "[mc-give-slot-kind]");
    CHECK_MESSAGE(weapon.refused->refusal == PW::PickupRefusal::NoSlot, "[mc-give-slot-kind]");
    // primary and secondary free, the pockets full: the boxes go to neither.
    const PC::GiveResult boxes = PC::GiveOffer(rules, FullPockets(), kit);
    REQUIRE_MESSAGE(boxes.refused.has_value(), "[mc-give-slot-kind] the boxes");
    CHECK_MESSAGE(boxes.refused->item == 1, "[mc-give-slot-kind]");
    CHECK_MESSAGE(boxes.refused->refusal == PW::PickupRefusal::NoRoom, "[mc-give-slot-kind]");
}

TEST_CASE("client: merchants: an offer that does not fit -- the weapon slots taken, the pockets full, one box left over -- gives nothing") {
    const PC::MerchantContent merchants = OwnMerchants(ShippedTables());
    const PW::GameRules rules = ShippedRules();
    const PC::MerchantOffer& kit = NailerKit(merchants);
    const auto refused = [&](const std::vector<PW::CarriedItem>& carried, const std::size_t item, const std::optional<PW::PickupRefusal> why,
                             const std::string& tag) {
        CAPTURE(tag);
        const PC::GiveResult given = PC::GiveOffer(rules, carried, kit);
        REQUIRE_MESSAGE(given.refused.has_value(), "[mc-give-no-room]");
        CHECK_MESSAGE(given.refused->item == item, "[mc-give-no-room]");
        CHECK_MESSAGE(given.refused->refusal == why, "[mc-give-no-room]");
        CHECK_MESSAGE(given.carried.empty(), "[mc-give-no-room] nothing given");
        CHECK_MESSAGE(given.given.empty(), "[mc-give-no-room] nothing given");
    };
    std::vector<PW::CarriedItem> armed = FullPockets();
    armed.push_back(Carried("nailer_v2", "primary", 0));
    armed.push_back(Carried("patchwood_ak", "secondary", 0));
    refused(armed, 0, PW::PickupRefusal::NoSlot, "the weapon slots");
    refused(FullPockets(), 1, PW::PickupRefusal::NoRoom, "the pockets");
    // Five pockets full and one holding 30: the first box adds 30 there and has no free pocket for the other 30.
    std::vector<PW::CarriedItem> part = FullPockets();
    part.back().count = 30;
    refused(part, 1, std::nullopt, "part of a box left over");
    // One pocket free: the first box goes there, the second has no room.
    std::vector<PW::CarriedItem> one = FullPockets();
    one.pop_back();
    refused(one, 2, PW::PickupRefusal::NoRoom, "one box only");
}

TEST_CASE("client: merchants: what the save carries that the game does not know stays, taking its slot when the slot is known") {
    const PC::MerchantContent merchants = OwnMerchants(ShippedTables());
    const PW::GameRules rules = ShippedRules();
    // An unknown item in pocket_1 takes it (and is no stack of nail_ammo); an item in a slot the character does not have
    // takes none.
    const std::vector<PW::CarriedItem> carried{Carried("old_thing", "pocket_1", 0, 30), Carried("nail_ammo", "belt", 0, 30)};
    const PC::GiveResult given = PC::GiveOffer(rules, carried, NailerKit(merchants));
    REQUIRE_MESSAGE(!given.refused, "[mc-give-unknown]");
    const std::vector<PW::CarriedItem> expected{carried[0], carried[1], Carried("nailer_v2", "primary", 12), Carried("nail_ammo", "pocket_2", 0, 60),
                                                Carried("nail_ammo", "pocket_3", 0, 60)};
    CHECK_MESSAGE(given.carried == expected, "[mc-give-unknown]");
}

TEST_CASE("client: merchants: an item the save carries keeps what is inside it when an offer is given") {
    const PC::MerchantContent merchants = OwnMerchants(ShippedTables());
    PW::CarriedItem pack = Carried("pack_basic", "backpack");
    pack.contents = {Carried("nail_ammo", "pack_1", 0, 30), Carried("patchwood_ak", "pack_2", 30)};
    const std::vector<PW::CarriedItem> carried{pack};
    const PC::GiveResult given = PC::GiveOffer(ShippedRules(), carried, NailerKit(merchants));
    REQUIRE_MESSAGE(!given.refused, "[mc-give-keeps-contents]");
    REQUIRE(given.carried.size() == 4U);
    CHECK_MESSAGE(given.carried[0] == pack, "[mc-give-keeps-contents] the backpack and its contents as they were");
}

TEST_CASE("client: merchants: the pockets and the weapon slots full, an offer goes into the worn backpack by the pickup's order") {
    const PC::MerchantContent merchants = OwnMerchants(ShippedTables());
    PW::CarriedItem pack = Carried("pack_basic", "backpack");
    pack.contents = {Carried("rifle_ammo", "pack_1", 0, 10)};
    std::vector<PW::CarriedItem> carried = FullPockets();
    carried.push_back(Carried("nailer_v2", "primary", 3));
    carried.push_back(Carried("patchwood_ak", "secondary", 3));
    carried.push_back(pack);
    const PC::GiveResult given = PC::GiveOffer(ShippedRules(), carried, NailerKit(merchants));
    REQUIRE_MESSAGE(!given.refused, "[i4m-merchant-pack] the backpack has room");
    PW::CarriedItem filled = pack;
    filled.contents.push_back(Carried("nailer_v2", "pack_2", 12));
    filled.contents.push_back(Carried("nail_ammo", "pack_3", 0, 60));
    filled.contents.push_back(Carried("nail_ammo", "pack_4", 0, 60));
    std::vector<PW::CarriedItem> expected = carried;
    expected.back() = filled;
    CHECK_MESSAGE(given.carried == expected, "[i4m-merchant-pack] the Nailer and the two boxes into the pack's free slots, in order");
    // The backpack full too: nothing is given.
    PW::CarriedItem brim = pack;
    for (int n = 2; n <= 18; ++n) brim.contents.push_back(Carried("rifle_ammo", "pack_" + std::to_string(n), 0, 60));
    std::vector<PW::CarriedItem> full = carried;
    full.back() = brim;
    const PC::GiveResult none = PC::GiveOffer(ShippedRules(), full, NailerKit(merchants));
    CHECK_MESSAGE(none.refused.has_value(), "[i4m-merchant-pack] the backpack full: nothing given");
}

TEST_CASE("client: merchants: the backpack given is worn when none is, else it goes empty into a pocket") {
    const PC::MerchantContent merchants = OwnMerchants(ShippedTables());
    REQUIRE(merchants.Find("outfitter") != nullptr);
    const std::vector<PC::MerchantOffer>& offers = merchants.Find("outfitter")->offers;
    const auto offer = std::find_if(offers.begin(), offers.end(), [](const PC::MerchantOffer& each) { return each.id == "backpack"; });
    REQUIRE(offer != offers.end());
    const PC::GiveResult first = PC::GiveOffer(ShippedRules(), {}, *offer);
    CHECK_MESSAGE(first.carried == std::vector<PW::CarriedItem>{Carried("pack_basic", "backpack")}, "[pvp-pack-worn-first] worn");
    const PC::GiveResult second = PC::GiveOffer(ShippedRules(), first.carried, *offer);
    CHECK_MESSAGE((second.carried == std::vector<PW::CarriedItem>{Carried("pack_basic", "backpack"), Carried("pack_basic", "pocket_1")}), "[pvp-pack-worn-first] one worn");
}

TEST_CASE("client: merchant: how often an offer was taken is of one trip; the trip is another once a game of the record was played, at a Match as for a single player") {
    PC::PlayerSave save;
    save.record = {4, 0};
    const auto kit = [&](const std::uint64_t trip) { return PC::LimitedTake{"outfitter", "kit", trip}; };
    const PC::LimitedTake now = kit(PC::TripOf(save, std::nullopt));
    CHECK_MESSAGE((now.trip == 4 && PC::TimesTaken(save, now) == 0), "[pvp-merchant-limit]");
    PC::CountTake(save, now);
    PC::CountTake(save, now);
    PC::CountTake(save, {"outfitter", "other", now.trip});
    PC::CountTake(save, {"another", "kit", now.trip});
    CHECK_MESSAGE((save.merchants == PC::SaveMerchants{4, {{"outfitter", "kit", 2}, {"outfitter", "other", 1}, {"another", "kit", 1}}}), "[pvp-merchant-limit] each its own");
    CHECK_MESSAGE((PC::TimesTaken(save, now) == 2 && PC::TimesTaken(save, kit(5)) == 0), "[pvp-merchant-limit] another trip: none yet");
    PC::UncountTake(save, now);
    CHECK_MESSAGE(PC::TimesTaken(save, now) == 1, "[pvp-merchant-limit] not given: once less");

    // The first one taken on the next trip is all the save says then; what comes back late of the one before changes nothing.
    PC::PlayerSave next = save;
    next.record.games = 5;
    PC::CountTake(next, kit(PC::TripOf(next, std::nullopt)));
    CHECK_MESSAGE((next.merchants == PC::SaveMerchants{5, {{"outfitter", "kit", 1}}}), "[pvp-merchant-limit] the next trip");
    PC::UncountTake(next, now);
    CHECK_MESSAGE(PC::TimesTaken(next, kit(5)) == 1, "[pvp-merchant-limit] late, of the trip before");
    PC::UncountTake(next, {"outfitter", "never", 5});
    CHECK(PC::TimesTaken(next, kit(5)) == 1);
    PC::UncountTake(next, kit(5));
    CHECK_MESSAGE(next.merchants == PC::SaveMerchants{}, "[pvp-merchant-limit] none left: as if none had been taken");

    // A Match counts the raid as it is reached: out there the trip is still the one that began at home, as a single player's.
    PC::PlayerSave match;
    match.record = {4, 0};
    match.body.match = PC::SaveEntry{7, 8, 1, PC::EntryRoom{}, std::nullopt, true, std::nullopt};
    PC::ReachLeg(match, 7, {1, false});
    CHECK_MESSAGE(PC::TripOf(match, 1) == 4, "[pvp-merchant-limit] the safehouse");
    CHECK_MESSAGE(PC::TripOf(match, 2) == 4, "[pvp-merchant-limit] on the way");
    PC::ReachLeg(match, 7, {2, true});
    CHECK_MESSAGE((match.record.games == 5 && PC::TripOf(match, 2) == 4), "[pvp-merchant-limit] the raid");
    CHECK_MESSAGE(PC::TripOf(match, 3) == 5, "[pvp-merchant-limit] home again, before its receipt");
    PC::ReachLeg(match, 7, {3, false});
    CHECK_MESSAGE(PC::TripOf(match, 3) == 5, "[pvp-merchant-limit] home again");
}
