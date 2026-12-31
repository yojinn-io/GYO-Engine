// The quests (world/Quests.hpp, client/Quests.hpp; quest-core declaration 2, 5.1): a file that may not be read is not, naming where; what
// counts for an objective and what goes into the basket for it (quest-board declaration 4.5); a delivery is done whole or not at
// all, and makes and loses nothing. And what the board's page shows of them (client/QuestView.hpp; quest-board declaration 4.7),
// the page in a running Client: ClientTests.cpp.
#include <doctest/doctest.h>

#include "ShippedLines.hpp"
#include "WorldTestSupport.hpp"

#include "object_fps_pvp/client/Basket.hpp"
#include "object_fps_pvp/client/QuestView.hpp"
#include "object_fps_pvp/client/Quests.hpp"
#include "object_fps_pvp/world/Carried.hpp"
#include "object_fps_pvp/world/Merchants.hpp"
#include "object_fps_pvp/world/PvpWorld.hpp"
#include "object_fps_pvp/world/Quests.hpp"

#include "engine/ui/UiDocumentCodec.hpp"

#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <random>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

using namespace object_fps_pvp::test;
namespace PC = object_fps_pvp::client;
namespace sim = object_fps_pvp::sim;

namespace {

// The shipped items: the Nailer (its magazine 12), nails and rifle rounds (60 to a stack), the backpack (a container).
PW::ItemTables ShippedTables() {
    const auto game = ShippedContent();
    return PW::ItemTables{game->weapons, game->items};
}

PW::CarriedItem Carried(const std::string& item, const std::string& slot, const std::uint32_t rounds = 0, const std::uint32_t count = 0,
                        std::vector<PW::CarriedItem> contents = {}) {
    return PW::CarriedItem{item, slot, rounds, count, std::move(contents)};
}

constexpr const char* kNails = R"({"id": "nails", "deliver": {"item": "nail_ammo", "count": 50}})";
constexpr const char* kReward = R"([{"item": "patchwood_ak", "rounds": 30}, {"item": "rifle_ammo", "count": 60}])";

// A quest's file with parts replaced.
struct QuestText final {
    std::string version = "1";
    std::string id = "supplies";
    std::string name = R"({"line": "quest.supplies.name", "text": "Supplies"})";
    std::string after = "[]";
    std::string objectives = std::string("[") + kNails + "]";
    std::string reward = kReward;
    std::string extra;
    [[nodiscard]] std::string Text() const {
        return R"({"version": )" + version + R"(, "id": ")" + id + R"(", "name": )" + name + R"(, "text": {"line": "quest.supplies.text", "text": "Bring nails."}, "after": )" +
               after + R"(, "objectives": )" + objectives + R"(, "reward": {"items": )" + reward + "}" + extra + "}";
    }
};

PC::Quest Read(const QuestText& text) {
    std::string error;
    const auto quest = PW::ParseQuest(text.Text(), ShippedTables(), error);
    REQUIRE_MESSAGE(quest.has_value(), error);
    return *quest;
}

// A quest for count of each item, its reward kReward's.
PC::Quest QuestFor(const std::vector<std::pair<std::string, std::uint32_t>>& wanted) {
    QuestText text;
    text.objectives = "[";
    for (const auto& [item, count] : wanted) {
        text.objectives += (text.objectives.size() > 1 ? ", " : "") + std::string(R"({"id": ")") + item + R"(", "deliver": {"item": ")" + item +
                           R"(", "count": )" + std::to_string(count) + "}}";
    }
    text.objectives += "]";
    return Read(text);
}

const std::vector<PC::StashedItem> kRewardStashed{{"patchwood_ak", 30, 0}, {"rifle_ammo", 0, 60}};

PC::PlayerSave SaveOf(std::vector<PW::CarriedItem> carried, std::vector<PC::StashedItem> stash) {
    PC::PlayerSave save;
    save.body.items = std::move(carried);
    save.stash = std::move(stash);
    save.record = {3, 2};
    return save;
}

// The carried items as the World and the picture have them: each with an id, by the list's order, from 1; a container in a
// slot named backpack is worn.
struct InTree final {
    K::EntityId id = 0;
    K::EntityId in = 0;
    const PW::CarriedItem* item = nullptr;
};
void Flatten(const std::vector<PW::CarriedItem>& items, const K::EntityId in, std::vector<InTree>& into) {
    for (const PW::CarriedItem& item : items) {
        const K::EntityId id = into.size() + 1;
        into.push_back({id, in, &item});
        Flatten(item.contents, id, into);
    }
}
PC::InventorySnapshot PictureOf(const std::vector<PW::CarriedItem>& items) {
    std::vector<InTree> all;
    Flatten(items, 0, all);
    const auto region = [&](const K::EntityId holder) {
        PC::InventoryRegionSnapshot made{.holder = holder, .item = {}, .slots = {}};
        for (const InTree& each : all) {
            if (each.in != holder) continue;
            const PW::CarriedItem& item = *each.item;
            PC::InventorySlotSnapshot slot{.holder = holder, .slot = static_cast<std::uint32_t>(made.slots.size() + 1), .name = item.slot, .item = {}};
            slot.item = PC::InventoryItemSnapshot{.id = each.id, .item = item.item, .name = {}, .count = {}, .rounds = item.rounds, .holds = !item.contents.empty()};
            if (item.count != 0) slot.item->count = item.count;
            made.slots.push_back(std::move(slot));
        }
        return made;
    };
    PC::InventorySnapshot picture;
    picture.own = region(0);
    for (const InTree& each : all) {
        if (each.item->item != "pack_basic") continue;
        if (each.item->slot == "backpack") picture.worn.push_back(region(each.id));
        else picture.shut.push_back({region(each.id), false});
    }
    return picture;
}
PC::QuestStatus StatusFor(const PC::Quest& quest, const PC::PlayerSave& save) {
    const PW::ItemTables tables = ShippedTables();
    return PC::StatusOf(quest, save, PC::CarriedPiecesOf(PictureOf(save.body.items), tables), tables);
}
// All the player has, carried (by its id, as PictureOf's) and stashed (by its place).
std::vector<PC::QuestPiece> There(const PC::PlayerSave& save) {
    const PW::ItemTables tables = ShippedTables();
    std::vector<PC::QuestPiece> there = PC::CarriedPiecesOf(PictureOf(save.body.items), tables);
    for (const PC::QuestPiece& piece : PC::StashedPiecesOf(save.stash, tables)) there.push_back(piece);
    return there;
}
constexpr std::uint32_t kAll = 1000;
void PutInAll(PC::Basket& basket, const PC::Quest& quest, const std::vector<PC::QuestPiece>& there) {
    for (const PC::QuestPiece& piece : there) PC::PutIn(basket, quest, there, piece, kAll);
}
// What the player puts in, one after another: as many of each as still go in.
struct Pick final {
    PC::PieceFrom from = PC::PieceFrom::Carried;
    std::uint64_t at = 0;
};
constexpr PC::PieceFrom kCarried = PC::PieceFrom::Carried;
constexpr PC::PieceFrom kStash = PC::PieceFrom::Stash;
PC::Basket Picked(const PC::Quest& quest, const PC::PlayerSave& save, const std::vector<Pick>& picks) {
    PC::Basket basket;
    const std::vector<PC::QuestPiece> there = There(save);
    for (const Pick& pick : picks) {
        const auto piece = std::ranges::find_if(there, [&](const PC::QuestPiece& each) { return each.from == pick.from && each.at == pick.at; });
        REQUIRE_MESSAGE(piece != there.end(), "nothing that counts at " << pick.at);
        REQUIRE_MESSAGE(PC::PutIn(basket, quest, there, *piece, kAll) != 0, "[qb-basket] goes in: " << pick.at);
    }
    return basket;
}

// As the World's put-away: the parts leave the carried items and are what comes back.
std::vector<PW::CarriedItem> Without(const std::vector<PW::CarriedItem>& items, const std::vector<PW::ItemPart>& parts, K::EntityId& id) {
    std::vector<PW::CarriedItem> kept;
    for (const PW::CarriedItem& item : items) {
        const auto part = std::ranges::find(parts, ++id, &PW::ItemPart::item);
        PW::CarriedItem left = item;
        left.contents = Without(item.contents, parts, id);
        if (part != parts.end()) {
            if (part->count == 0 || part->count == item.count) continue;
            left.count -= part->count;
        }
        kept.push_back(std::move(left));
    }
    return kept;
}
std::vector<PW::CarriedItem> PutAway(std::vector<PW::CarriedItem>& items, const std::vector<PW::ItemPart>& parts) {
    std::vector<InTree> all;
    Flatten(items, 0, all);
    std::vector<PW::CarriedItem> back;
    for (const PW::ItemPart& part : parts) {
        REQUIRE_MESSAGE(std::ranges::count(parts, part.item, &PW::ItemPart::item) == 1, "[qb-basket] named once");
        back.push_back(*all.at(part.item - 1).item);
        // A stack always by its count: it may have grown since.
        REQUIRE_MESSAGE((part.count == 0) == (back.back().count == 0), "[qb-basket] a stack's part says how many");
        REQUIRE_MESSAGE(part.count <= back.back().count, "[qb-basket] no more than there is");
        back.back().count = part.count;
    }
    K::EntityId id = 0;
    items = Without(items, parts, id);
    return back;
}
// The basket delivered as the Client does it: its carried items out of them, then the save. Refused: the save as it was.
std::optional<PC::QuestRefusal> Deliver(PC::PlayerSave& save, const PC::Quest& quest, const PC::Basket& basket) {
    PC::PlayerSave after = save;
    const PC::BasketParts parts = PC::PartsOf(basket);
    const std::vector<PW::CarriedItem> brought = PutAway(after.body.items, parts.carried);
    const auto refused = PC::DeliverQuest(after, ShippedTables(), quest, brought, parts.stashed);
    if (!refused) save = std::move(after);
    return refused;
}
// All that goes in put in, in the order it is there.
std::optional<PC::QuestRefusal> Deliver(PC::PlayerSave& save, const PC::Quest& quest) {
    PC::Basket basket;
    PutInAll(basket, quest, There(save));
    return Deliver(save, quest, basket);
}

// The save after the quest's delivery, accepted first; the reward taken off the stash's end again. picks: what was put in
// (none: all that goes in, in the order it is there).
PC::PlayerSave Delivered(PC::PlayerSave save, const PC::Quest& quest, const std::vector<Pick>& picks = {}) {
    save.quests = {{quest.id, false}};
    const auto refused = picks.empty() ? Deliver(save, quest) : Deliver(save, quest, Picked(quest, save, picks));
    REQUIRE_FALSE_MESSAGE(refused.has_value(), "[qc-deliver] refused: " << (refused ? static_cast<int>(*refused) : 0));
    REQUIRE(save.stash.size() >= 2);
    const std::vector<PC::StashedItem> last(save.stash.end() - 2, save.stash.end());
    CHECK_MESSAGE(last == kRewardStashed, "[qc-reward] at the stash's end, with its rounds and its count");
    CHECK_MESSAGE((save.quests == std::vector<PC::SaveQuest>{{quest.id, true}}), "[qc-deliver] done");
    save.stash.resize(save.stash.size() - 2);
    save.quests.clear();
    return save;
}

// A content root of the test's own, removed after it.
struct QuestFolder final {
    std::filesystem::path root;
    QuestFolder() {
        std::random_device random;
        root = std::filesystem::temp_directory_path() / ("gyo_pvp_quests_" + std::to_string(random()) + "_" + std::to_string(random()));
        std::filesystem::create_directories(root / "quests");
    }
    ~QuestFolder() {
        std::error_code ignored;
        std::filesystem::remove_all(root, ignored);
    }
    QuestFolder(const QuestFolder&) = delete;
    QuestFolder& operator=(const QuestFolder&) = delete;
    void Write(const std::string& name, const std::string& text) const {
        std::ofstream out(root / "quests" / name, std::ios::binary);
        out << text;
    }
    // The quests a, b, ... written, each with what it comes after, and listed.
    void WriteAfter(const std::vector<std::pair<std::string, std::string>>& quests) const {
        std::string list;
        for (const auto& [id, after] : quests) {
            QuestText text;
            text.id = id;
            text.after = after;
            Write(id + ".json", text.Text());
            list += (list.empty() ? "\"" : ", \"") + id + ".json\"";
        }
        Write("quests.json", R"({"version": 1, "quests": [)" + list + "]}");
    }
    // As the Client loads them: beside the shipped content and its merchants.
    [[nodiscard]] std::optional<PW::QuestContent> Load(std::string& error) const {
        static const PW::MerchantContent merchants = [] {
            std::string why;
            return PW::LoadMerchants(PVP_CONTENT_ROOT, *ShippedContent(), why).value();
        }();
        return PW::LoadQuests(root.string(), *ShippedContent(), merchants, error);
    }
    void Refused(const std::string& file, const std::string& expected) const {
        std::string error;
        CHECK_FALSE_MESSAGE(Load(error).has_value(), "[qc-load-errors] " << expected);
        CHECK_MESSAGE(error.find(file) != std::string::npos, "[qc-load-errors] names " << file << ": " << error);
        CHECK_MESSAGE(error.find(expected) != std::string::npos, "[qc-load-errors] " << error);
    }
};

using Totals = std::map<std::string, std::pair<std::int64_t, std::int64_t>>;  // by item: the pieces, the rounds

template <class Item>
void AddTo(Totals& totals, const std::vector<Item>& items) {
    for (const Item& item : items) {
        totals[item.item].first += item.count != 0 ? item.count : 1;
        totals[item.item].second += item.rounds;
        AddTo(totals, item.contents);
    }
}
Totals TotalsOf(const PC::PlayerSave& save) {
    Totals totals;
    AddTo(totals, save.body.items);
    AddTo(totals, save.stash);
    return totals;
}

// A list's items one after another, each before what is inside it: a stack's count, any other item 1.
struct Flat final {
    std::string item;
    std::uint32_t rounds = 0;
    std::uint32_t pieces = 0;
    friend bool operator==(const Flat&, const Flat&) = default;
};
template <class Item>
void FlatInto(std::vector<Flat>& flat, const std::vector<Item>& items) {
    for (const Item& item : items) {
        flat.push_back({item.item, item.rounds, item.count != 0 ? item.count : 1});
        FlatInto(flat, item.contents);
    }
}
template <class Item>
std::vector<Flat> FlatOf(const std::vector<Item>& items) {
    std::vector<Flat> flat;
    FlatInto(flat, items);
    return flat;
}

} // namespace

TEST_CASE("client: quests: a quest's file reads: its words, what it comes after, what it asks for and gives") {
    QuestText text;
    text.after = R"(["first", "second"])";
    const PC::Quest quest = Read(text);
    CHECK_MESSAGE(quest.id == "supplies", "[qc-load]");
    CHECK_MESSAGE(quest.name == (sim::ItemLine{"quest.supplies.name", "Supplies"}), "[qc-load]");
    CHECK_MESSAGE(quest.text == (sim::ItemLine{"quest.supplies.text", "Bring nails."}), "[qc-load]");
    CHECK_MESSAGE((quest.after == std::vector<std::string>{"first", "second"}), "[qc-load]");
    CHECK_MESSAGE((quest.objectives == std::vector<PC::QuestObjective>{{"nails", "nail_ammo", 50}}), "[qc-load]");
    CHECK_MESSAGE((quest.reward == std::vector<PW::QuestReward>{{"patchwood_ak", 30, 0}, {"rifle_ammo", 0, 60}}), "[qc-load]");
    // The set, in the list's order; a quest may come after one listed later.
    QuestFolder folder;
    folder.WriteAfter({{"b", R"(["a"])"}, {"a", "[]"}, {"c", R"(["a", "b"])"}});
    std::string error;
    const auto quests = folder.Load(error);
    REQUIRE_MESSAGE(quests.has_value(), "[qc-load] " << error);
    REQUIRE(quests->quests.size() == 3);
    CHECK_MESSAGE(quests->quests[0].id == "b", "[qc-load]");
    REQUIRE(quests->Find("c") != nullptr);
    CHECK(quests->Find("c")->after.size() == 2);
    CHECK(quests->Find("d") == nullptr);
}

TEST_CASE("client: quests: a file that may not be read is not, its error naming the file and where in it") {
    QuestFolder folder;
    SUBCASE("no list") { folder.Refused("quests.json", ""); }
    SUBCASE("a quest's file the list names is not there") {
        folder.Write("quests.json", R"({"version": 1, "quests": ["a.json"]})");
        folder.Refused("a.json", "");
    }
    SUBCASE("the list") {
        folder.Write("quests.json", R"({"version": 2, "quests": ["a.json"]})");
        folder.Refused("quests.json", "version");
        folder.Write("quests.json", R"({"version": 1, "quests": []})");
        folder.Refused("quests.json", "no quest");
        folder.Write("quests.json", R"({"version": 1, "quests": ["a.json"], "more": 1})");
        folder.Refused("quests.json", "more");
    }
    SUBCASE("a quest's file") {
        folder.Write("quests.json", R"({"version": 1, "quests": ["a.json"]})");
        const auto refused = [&](const std::string& expected, const auto& change) {
            QuestText text;
            change(text);
            folder.Write("a.json", text.Text());
            folder.Refused("a.json", expected);
        };
        // As written here it reads (each case below differs from it in one thing).
        folder.Write("a.json", QuestText{}.Text());
        std::string error;
        REQUIRE_MESSAGE(folder.Load(error).has_value(), error);

        folder.Write("a.json", "{");
        folder.Refused("a.json", "");
        refused("version", [](QuestText& text) { text.version = "2"; });
        std::string missing = QuestText{}.Text();
        missing.replace(missing.find(R"("after": [], )"), 13, "");
        folder.Write("a.json", missing);
        folder.Refused("a.json", "after");
        refused("price", [](QuestText& text) { text.extra = R"(, "price": 1)"; });
        refused("id is 1 to 64 bytes", [](QuestText& text) { text.id.clear(); });
        refused("id is 1 to 64 bytes", [](QuestText& text) { text.id = std::string(65, 'a'); });
        refused("id 'Lost-Papers' is not only a to z", [](QuestText& text) { text.id = "Lost-Papers"; });
        refused("name.text is empty", [](QuestText& text) { text.name = R"({"line": "a", "text": ""})"; });
        refused("after is not an array", [](QuestText& text) { text.after = "\"first\""; });
        refused("objectives is empty", [](QuestText& text) { text.objectives = "[]"; });
        refused("objectives[0].deliver.item 'no_such'",
                [](QuestText& text) { text.objectives = R"([{"id": "a", "deliver": {"item": "no_such", "count": 1}}])"; });
        refused("objectives[0].deliver.count is not a whole number from 1",
                [](QuestText& text) { text.objectives = R"([{"id": "a", "deliver": {"item": "nail_ammo", "count": 0}}])"; });
        refused("kill", [](QuestText& text) { text.objectives = R"([{"id": "a", "kill": {"count": 1}}])"; });
        refused("objectives: two are named 'nails'", [](QuestText& text) {
            text.objectives = std::string("[") + kNails + R"(, {"id": "nails", "deliver": {"item": "rifle_ammo", "count": 1}}])";
        });
        refused("the objectives ask for 'nail_ammo' twice", [](QuestText& text) {
            text.objectives = std::string("[") + kNails + R"(, {"id": "more", "deliver": {"item": "nail_ammo", "count": 1}}])";
        });
        refused("reward.items is empty", [](QuestText& text) { text.reward = "[]"; });
        refused("reward.items[0].item 'no_such'", [](QuestText& text) { text.reward = R"([{"item": "no_such", "count": 1}])"; });
        refused("reward.items[1]", [](QuestText& text) { text.reward = R"([{"item": "nail_ammo", "count": 1}, {"item": "nail_ammo", "count": 61}])"; });
        refused("reward.items[0]", [](QuestText& text) { text.reward = R"([{"item": "nailer_v2", "rounds": 13}])"; });
    }
    SUBCASE("the set") {
        folder.WriteAfter({{"a", "[]"}, {"b", R"(["a", "gone"])"}});
        folder.Refused("b.json", "'gone'");
        folder.WriteAfter({{"a", R"(["a"])"}});
        folder.Refused("a.json", "goes round");
        // Three round, and one that only comes after them: the error names one of the three.
        folder.WriteAfter({{"d", R"(["a"])"}, {"a", R"(["c"])"}, {"b", R"(["a"])"}, {"c", R"(["b"])"}});
        folder.Refused("a.json", "goes round");
        folder.WriteAfter({{"a", "[]"}});
        folder.Write("quests.json", R"({"version": 1, "quests": ["a.json", "again.json"]})");
        QuestText again;
        again.id = "a";
        folder.Write("again.json", again.Text());
        folder.Refused("again.json", "another quest has the id 'a'");
    }
    SUBCASE("a line id with another text: in an item, in a merchant, in a character, in the quest itself, in another") {
        folder.Write("quests.json", R"({"version": 1, "quests": ["a.json"]})");
        for (const char* taken : {"item.nail_ammo.name", "outfitter.greeting", "character.player.corpse_name", "character.inn_keeper.name", "quest.supplies.text"}) {
            QuestText text;
            text.name = std::string(R"({"line": ")") + taken + R"(", "text": "Supplies"})";
            folder.Write("a.json", text.Text());
            folder.Refused("a.json", taken);
        }
        folder.WriteAfter({{"a", "[]"}, {"b", "[]"}});
        QuestText other;
        other.id = "b";
        other.name = R"({"line": "quest.supplies.name", "text": "Others"})";
        folder.Write("b.json", other.Text());
        folder.Refused("b.json", "quest.supplies.name");
    }
}

TEST_CASE("client: quests: a quest is locked until every one it comes after is done, then open, accepted, ready and done") {
    const PW::ItemTables tables = ShippedTables();
    QuestText text;
    text.after = R"(["first", "second"])";
    const PC::Quest quest = Read(text);
    PC::PlayerSave save = SaveOf({Carried("nail_ammo", "pocket_1", 0, 30)}, {});
    const auto state = [&] { return StatusFor(quest, save).state; };
    CHECK_MESSAGE(state() == PC::QuestState::Locked, "[qc-state]");
    save.quests = {{"first", true}, {"second", false}};
    CHECK_MESSAGE(state() == PC::QuestState::Locked, "[qc-state] one of the two accepted, not done");
    PC::PlayerSave before = save;
    CHECK_MESSAGE(PC::AcceptQuest(save, quest) == PC::QuestRefusal::Locked, "[qc-accept-refused] locked");
    CHECK_MESSAGE(save == before, "[qc-accept-refused] locked");
    save.quests[1].done = true;
    CHECK_MESSAGE(state() == PC::QuestState::Open, "[qc-state]");
    CHECK_MESSAGE(PC::DeliverQuest(save, tables, quest, {}, {}) == PC::QuestRefusal::NotAccepted, "[qc-deliver-refused] not accepted");

    REQUIRE_FALSE_MESSAGE(PC::AcceptQuest(save, quest).has_value(), "[qc-accept]");
    before.quests = {{"first", true}, {"second", true}, {"supplies", false}};
    CHECK_MESSAGE(save == before, "[qc-accept] one more quest, nothing else");
    CHECK_MESSAGE(state() == PC::QuestState::Accepted, "[qc-state]");
    CHECK_MESSAGE((StatusFor(quest, save).have == std::vector<PC::QuestCount>{{30, 0}}), "[qc-state] how many there are");
    CHECK_MESSAGE(PC::AcceptQuest(save, quest) == PC::QuestRefusal::Accepted, "[qc-accept-refused] accepted already");
    before = save;
    CHECK_MESSAGE(Deliver(save, quest) == PC::QuestRefusal::Unfit, "[qc-deliver-refused] short");
    CHECK_MESSAGE(save == before, "[qc-deliver-refused] short: nothing taken, nothing given");

    save.stash = {{"nail_ammo", 0, 20}};
    CHECK_MESSAGE(state() == PC::QuestState::Ready, "[qc-state] with the stash's, just enough");
    CHECK_MESSAGE((StatusFor(quest, save).have == std::vector<PC::QuestCount>{{30, 20}}), "[qc-state] how many of them where");
    // Just what it asks for of what was put in, none of the stash's taken for what is missing.
    before = save;
    CHECK_MESSAGE(PC::DeliverQuest(save, tables, quest, {Carried("nail_ammo", "", 0, 30)}, {}) == PC::QuestRefusal::Unfit, "[qb-judged-anew] less");
    CHECK_MESSAGE(PC::DeliverQuest(save, tables, quest, {Carried("nail_ammo", "", 0, 51)}, {}) == PC::QuestRefusal::Unfit, "[qb-judged-anew] more");
    CHECK_MESSAGE(PC::DeliverQuest(save, tables, quest, {Carried("nail_ammo", "", 0, 50), Carried("rifle_ammo", "", 0, 1)}, {}) == PC::QuestRefusal::Unfit,
                  "[qb-judged-anew] something else as well");
    CHECK_MESSAGE(PC::DeliverQuest(save, tables, quest, {Carried("nail_ammo", "", 0, 29)}, std::vector<PC::QuestPiece>{{kStash, 0, "nail_ammo", 0, 21, true}}) ==
                      PC::QuestRefusal::Unfit,
                  "[qb-judged-anew] the stash has fewer by now");
    CHECK_MESSAGE(save == before, "[qb-judged-anew] as it was");
    REQUIRE_FALSE(Deliver(save, quest).has_value());
    CHECK_MESSAGE(state() == PC::QuestState::Done, "[qc-state]");
    save.stash.push_back({"nail_ammo", 0, 60});
    before = save;
    CHECK_MESSAGE(Deliver(save, quest) == PC::QuestRefusal::Done, "[qc-deliver-refused] done");
    CHECK_MESSAGE(PC::AcceptQuest(save, quest) == PC::QuestRefusal::Done, "[qc-accept-refused] done");
    CHECK_MESSAGE(save == before, "[qc-deliver-refused] done: one reward only");
}

TEST_CASE("client: quests: a delivery takes what was put in and nothing else, wherever it is; what is left of a stack stays") {
    const PC::Quest nails = QuestFor({{"nail_ammo", 100}});
    const PW::CarriedItem gun = Carried("nailer_v2", "primary", 7);
    // 40 in the pocket, 30 in the pack, 30 of the stash's 50; its 60 is not touched.
    CHECK_MESSAGE(Delivered(SaveOf({gun, Carried("nail_ammo", "pocket_1", 0, 40), Carried("pack_basic", "backpack", 0, 0, {Carried("nail_ammo", "pack_2", 0, 30)})},
                                   {{"nail_ammo", 0, 60}, {"nail_ammo", 0, 50}}),
                            nails, {{kCarried, 2}, {kCarried, 4}, {kStash, 1}}) == SaveOf({gun, Carried("pack_basic", "backpack")}, {{"nail_ammo", 0, 60}, {"nail_ammo", 0, 20}}),
                  "[qb-given]");
    // The stash's first, though there is enough carried.
    CHECK_MESSAGE(Delivered(SaveOf({Carried("nail_ammo", "pocket_1", 0, 60), Carried("nail_ammo", "pocket_2", 0, 60)}, {{"nail_ammo", 0, 50}}), nails, {{kStash, 0}, {kCarried, 2}}) ==
                      SaveOf({Carried("nail_ammo", "pocket_1", 0, 60), Carried("nail_ammo", "pocket_2", 0, 10)}, {}),
                  "[qb-given] the stash's first");
    // Out of a container shut away, and out of a stashed one, which stay.
    const PC::Quest some = QuestFor({{"nail_ammo", 60}});
    CHECK_MESSAGE(Delivered(SaveOf({Carried("pack_basic", "pocket_1", 0, 0, {Carried("nail_ammo", "pack_1", 0, 60)}),
                                    Carried("pack_basic", "backpack", 0, 0, {Carried("nail_ammo", "pack_1", 0, 60)})}, {}),
                            some, {{kCarried, 2}}) ==
                      SaveOf({Carried("pack_basic", "pocket_1"), Carried("pack_basic", "backpack", 0, 0, {Carried("nail_ammo", "pack_1", 0, 60)})}, {}),
                  "[qb-given] shut away");
    CHECK_MESSAGE(Delivered(SaveOf({}, {{"pack_basic", 0, 0, {Carried("nail_ammo", "pack_1", 0, 60)}}, {"nail_ammo", 0, 40}}), nails, {{kStash, 1}, {kStash, 2}}) ==
                      SaveOf({}, {{"pack_basic", 0, 0}}),
                  "[qb-given] in a stashed one");
    // Not a stack: each is one, a weapon with the rounds in it. Of three alike but for their rounds, the one put in.
    const PC::Quest one = QuestFor({{"nailer_v2", 1}});
    const PC::PlayerSave guns = SaveOf({gun}, {{"nailer_v2", 12, 0}, {"nailer_v2", 0, 0}});
    CHECK_MESSAGE(Delivered(guns, one, {{kCarried, 1}}) == SaveOf({}, {{"nailer_v2", 12, 0}, {"nailer_v2", 0, 0}}), "[qb-given-weapon]");
    CHECK_MESSAGE(Delivered(guns, one, {{kStash, 0}}) == SaveOf({gun}, {{"nailer_v2", 0, 0}}), "[qb-given-weapon]");
    CHECK_MESSAGE(Delivered(guns, one, {{kStash, 1}}) == SaveOf({gun}, {{"nailer_v2", 12, 0}}), "[qb-given-weapon]");
    // What the player searches is another's, a container shut in it too.
    PC::InventorySnapshot searching = PictureOf({Carried("nail_ammo", "pocket_1", 0, 5)});
    const PC::InventorySnapshot others = PictureOf({Carried("pack_basic", "pocket_1", 0, 0, {Carried("nail_ammo", "pack_1", 0, 60)})});
    searching.searched = {*others.own};
    searching.shut = {{others.shut.front().region, true}};
    CHECK_MESSAGE((PC::CarriedPiecesOf(searching, ShippedTables()) == std::vector<PC::QuestPiece>{{kCarried, 1, "nail_ammo", 0, 5, true}}), "[qb-searched]");
}

TEST_CASE("client: quests: into the basket goes what was wanted, no more than is left of the item and than the quest asks for, each item once") {
    const PC::Quest quest = QuestFor({{"nail_ammo", 100}, {"nailer_v2", 1}});
    const std::vector<PC::QuestPiece> there = There(SaveOf({Carried("nail_ammo", "pocket_1", 0, 60), Carried("nailer_v2", "primary", 7), Carried("rifle_ammo", "pocket_2", 0, 9)},
                                                           {{"nail_ammo", 0, 60}, {"nailer_v2", 12, 0}}));
    REQUIRE(there.size() == 5);
    PC::Basket basket;
    const auto put = [&](const std::size_t piece, const std::uint32_t wanted) { return PC::PutIn(basket, quest, there, there[piece], wanted); };
    CHECK_MESSAGE((PC::Missing(quest, basket) == std::vector<std::uint32_t>{100, 1}), "[qb-basket] empty");
    CHECK_MESSAGE(put(0, 45) == 45, "[qb-basket] as many as wanted");
    CHECK_MESSAGE(put(0, 45) == 15, "[qb-basket] what is left of it");
    CHECK_MESSAGE((basket == PC::Basket{{kCarried, 1, "nail_ammo", 0, 60, true}}), "[qb-basket] one entry");
    CHECK_MESSAGE(put(0, 1) == 0, "[qb-basket] none left of it");
    CHECK_MESSAGE(put(2, 1) == 0, "[qb-basket] not asked for");
    CHECK_MESSAGE(put(3, 60) == 40, "[qb-basket] what the quest still asks for");
    CHECK_MESSAGE(put(3, 1) == 0, "[qb-basket] all of it is in");
    CHECK_MESSAGE(put(1, 0) == 0, "[qb-basket] none wanted");
    CHECK_MESSAGE((PC::Missing(quest, basket) == std::vector<std::uint32_t>{0, 1}), "[qb-basket] one short");
    CHECK_FALSE(PC::JustFills(quest, basket));
    CHECK_MESSAGE(put(4, 5) == 1, "[qb-basket] a weapon is one");
    CHECK_MESSAGE(put(1, 1) == 0, "[qb-basket] another is not asked for");
    CHECK_MESSAGE(basket.size() == 3, "[qb-basket] two stacks are two entries");
    CHECK(PC::JustFills(quest, basket));
    // Out again, and in: another now.
    basket.erase(basket.begin() + 2);
    CHECK_MESSAGE(put(1, 1) == 1, "[qb-basket] again");
    // Chosen before the stash changed: what is in its place now is not what was chosen.
    basket.clear();
    PC::QuestPiece shown = there[4];
    shown.rounds = 3;
    CHECK_MESSAGE(PC::PutIn(basket, quest, there, shown, 1) == 0, "[qb-basket] another in its place");
    shown = there[4];
    shown.at = 9;
    CHECK_MESSAGE((PC::PutIn(basket, quest, there, shown, 1) == 0 && basket.empty()), "[qb-basket] nothing there");
}

TEST_CASE("client: quests: what is not there any more as it was put in goes out of the basket, and only that") {
    const PC::PlayerSave start = SaveOf({Carried("nail_ammo", "pocket_1", 0, 40), Carried("nailer_v2", "primary", 7)},
                                        {{"nailer_v2", 12, 0}, {"nail_ammo", 0, 50}, {"pack_basic", 0, 0}, {"nailer_v2", 0, 0}});
    const PC::Basket whole = There(start);
    REQUIRE(whole.size() == 6);
    // The entries left after the change, by their order in the basket.
    const auto left = [&](const auto& change) {
        PC::PlayerSave save = start;
        change(save);
        PC::Basket basket = whole;
        const bool changed = PC::Refresh(basket, There(save));
        CHECK_MESSAGE(changed == (basket.size() != whole.size()), "[qb-refresh] says so");
        std::vector<std::size_t> kept;
        for (std::size_t i = 0; i < whole.size(); ++i) {
            for (const PC::QuestPiece& entry : basket) {
                if (entry.from == whole[i].from && entry.at == whole[i].at && entry.pieces == whole[i].pieces) kept.push_back(i);
            }
        }
        CHECK_MESSAGE(kept.size() == basket.size(), "[qb-refresh] with as many as were put in");
        return kept;
    };
    using Left = std::vector<std::size_t>;
    CHECK_MESSAGE((left([](PC::PlayerSave&) {}) == Left{0, 1, 2, 3, 4, 5}), "[qb-refresh] nothing changed");
    CHECK_MESSAGE((left([](PC::PlayerSave& save) { save.body.items[0].count = 39; }) == Left{1, 2, 3, 4, 5}), "[qb-refresh] fewer carried");
    CHECK_MESSAGE((left([](PC::PlayerSave& save) { save.body.items[0].count = 60; }) == Left{0, 1, 2, 3, 4, 5}), "[qb-refresh] more carried");
    CHECK_MESSAGE((left([](PC::PlayerSave& save) { save.body.items.pop_back(); }) == Left{0, 2, 3, 4, 5}), "[qb-refresh] not carried any more");
    CHECK_MESSAGE((left([](PC::PlayerSave& save) { save.stash[0].rounds = 11; }) == Left{0, 1, 3, 4, 5}), "[qb-refresh] another gun in its place");
    CHECK_MESSAGE((left([](PC::PlayerSave& save) { save.stash[1] = {"rifle_ammo", 0, 50}; }) == Left{0, 1, 2, 4, 5}), "[qb-refresh] another item");
    CHECK_MESSAGE((left([](PC::PlayerSave& save) { save.stash[1].count = 49; }) == Left{0, 1, 2, 4, 5}), "[qb-refresh] fewer stashed");
    CHECK_MESSAGE((left([](PC::PlayerSave& save) { save.stash[1].count = 60; }) == Left{0, 1, 2, 3, 4, 5}), "[qb-refresh] more stashed");
    // What is in it now also moves the one behind it.
    CHECK_MESSAGE((left([](PC::PlayerSave& save) { save.stash[2].contents = {Carried("rifle_ammo", "pack_1", 0, 1)}; }) == Left{0, 1, 2, 3}), "[qb-refresh] a container holds something");
    CHECK_MESSAGE((left([](PC::PlayerSave& save) { save.stash.pop_back(); }) == Left{0, 1, 2, 3, 4}), "[qb-refresh] the last one gone");
    CHECK_MESSAGE((left([](PC::PlayerSave& save) { save.stash.erase(save.stash.begin()); }) == Left{0, 1}), "[qb-refresh] one before the others gone");
    CHECK_MESSAGE((left([](PC::PlayerSave& save) { save.stash.insert(save.stash.begin(), {"rifle_ammo", 0, 5}); }) == Left{0, 1}), "[qb-refresh] one more before the others");
    // The same gun with other rounds in it: as it is now.
    PC::PlayerSave reloaded = start;
    reloaded.body.items[1].rounds = 12;
    PC::Basket basket = whole;
    CHECK_FALSE_MESSAGE(PC::Refresh(basket, There(reloaded)), "[qb-refresh] reloaded");
    CHECK_MESSAGE((basket.size() == 6 && basket[1].rounds == 12), "[qb-refresh] reloaded");
}

TEST_CASE("client: quests: a container with something in it does not count and is not taken, nor an item in a state it cannot have") {
    const PW::ItemTables tables = ShippedTables();
    const auto have = [&](const PC::Quest& quest, const PC::PlayerSave& save) {
        const PC::QuestCount count = StatusFor(quest, save).have[0];
        return count.carried + count.stashed;
    };
    const PC::Quest pack = QuestFor({{"pack_basic", 1}});
    const PW::CarriedItem full = Carried("pack_basic", "backpack", 0, 0, {Carried("nail_ammo", "pack_1", 0, 5)});
    PC::PlayerSave save = SaveOf({full}, {});
    CHECK_MESSAGE(have(pack, save) == 0, "[qc-full-container]");
    save.quests = {{pack.id, false}};
    CHECK_MESSAGE(PC::DeliverQuest(save, tables, pack, {}, {}) == PC::QuestRefusal::Unfit, "[qc-full-container]");
    CHECK_MESSAGE(PC::DeliverQuest(save, tables, pack, {full}, {}) == PC::QuestRefusal::Unfit, "[qc-full-container] nor brought");
    CHECK_MESSAGE(Delivered(SaveOf({full}, {{"pack_basic", 0, 0}}), pack) == SaveOf({full}, {}), "[qc-full-container] the empty one goes in");
    // Named all the same: with what is in it, it would be lost.
    const auto refuses = [&](const PC::Quest& quest, const std::vector<PC::StashedItem>& stash, const std::vector<PC::QuestPiece>& stashed) {
        PC::PlayerSave named = SaveOf({}, stash);
        named.quests = {{quest.id, false}};
        const PC::PlayerSave before = named;
        return PC::DeliverQuest(named, tables, quest, {}, stashed) == PC::QuestRefusal::Unfit && named == before;
    };
    CHECK_MESSAGE(refuses(pack, {{"pack_basic", 0, 0, {Carried("nail_ammo", "pack_1", 0, 5)}}}, {{kStash, 0, "pack_basic", 0, 1, false}}), "[qc-full-container] nor out of the stash");
    CHECK_MESSAGE(have(QuestFor({{"nail_ammo", 1}}), SaveOf({full}, {})) == 5, "[qc-full-container] what is in it counts");

    // A stack of none or above 60, a count for what does not stack, rounds above the magazine, things in what holds none.
    const PC::Quest nails = QuestFor({{"nail_ammo", 1}});
    const PC::Quest gun = QuestFor({{"nailer_v2", 1}});
    const std::vector<PC::StashedItem> bad{{"nail_ammo", 0, 0}, {"nail_ammo", 0, 61}, {"nail_ammo", 0, 9, {Carried("rifle_ammo", "pack_1", 0, 1)}},
                                           {"nailer_v2", 0, 4}, {"nailer_v2", 13, 0}};
    CHECK_MESSAGE(have(nails, SaveOf({}, bad)) == 0, "[qc-bad-state]");
    CHECK_MESSAGE(have(gun, SaveOf({Carried("nailer_v2", "primary", 13)}, {})) == 0, "[qc-bad-state] carried");
    CHECK_MESSAGE(have(gun, SaveOf({}, bad)) == 0, "[qc-bad-state]");
    std::vector<PC::StashedItem> one = bad;
    one.push_back({"nail_ammo", 0, 1});
    CHECK_MESSAGE(Delivered(SaveOf({}, one), nails) == SaveOf({}, bad), "[qc-bad-state] left where they are");
    CHECK_MESSAGE(refuses(gun, bad, {{kStash, 5, "nailer_v2", 13, 1, false}}), "[qc-bad-state] named all the same");
    // Named twice, more of it than there is.
    CHECK_MESSAGE(refuses(QuestFor({{"nail_ammo", 60}}), {{"nail_ammo", 0, 40}}, {{kStash, 0, "nail_ammo", 0, 30, true}, {kStash, 0, "nail_ammo", 0, 30, true}}), "[qb-judged-anew] twice");
}

TEST_CASE("client: quests: a container is not handed over for what the same delivery takes out of it, whatever the objectives' order") {
    const PC::PlayerSave start = SaveOf({Carried("pack_basic", "backpack", 0, 0, {Carried("nail_ammo", "pack_1", 0, 5)})}, {{"pack_basic", 0, 0}});
    const PC::PlayerSave expected = SaveOf({Carried("pack_basic", "backpack")}, {});
    CHECK_MESSAGE(Delivered(start, QuestFor({{"nail_ammo", 5}, {"pack_basic", 1}})) == expected, "[qc-emptied-container]");
    CHECK_MESSAGE(Delivered(start, QuestFor({{"pack_basic", 1}, {"nail_ammo", 5}})) == expected, "[qc-emptied-container]");
    // Nor a stack that could not hold what was in it.
    const std::vector<PC::StashedItem> stash{{"nail_ammo", 0, 9, {Carried("rifle_ammo", "pack_1", 0, 1)}}, {"nail_ammo", 0, 4}};
    CHECK_MESSAGE(Delivered(SaveOf({}, stash), QuestFor({{"rifle_ammo", 1}, {"nail_ammo", 4}})) == SaveOf({}, {{"nail_ammo", 0, 9}}), "[qc-emptied-container]");
    // It does not go in, though all that is in it did; named all the same, the delivery is refused whole.
    const PC::Quest both = QuestFor({{"nail_ammo", 5}, {"pack_basic", 1}});
    PC::PlayerSave save = SaveOf({}, {{"pack_basic", 0, 0, {Carried("nail_ammo", "pack_1", 0, 5)}}});
    save.quests = {{both.id, false}};
    PC::Basket basket;
    const std::vector<PC::QuestPiece> there = There(save);
    PutInAll(basket, both, there);
    const PC::QuestPiece pack{kStash, 0, "pack_basic", 0, 1, false};
    CHECK_MESSAGE((basket.size() == 1 && PC::PutIn(basket, both, there, pack, 1) == 0), "[qc-emptied-container] not into the basket");
    basket.push_back(pack);
    const PC::PlayerSave before = save;
    CHECK_MESSAGE((Deliver(save, both, basket) == PC::QuestRefusal::Unfit && save == before), "[qc-emptied-container] named all the same");
}

TEST_CASE("client: quests: over a thousand deliveries what leaves is what was put in and what the quest asks for, what comes is its reward, and the rest stays") {
    std::mt19937 random(20261226);
    const auto below = [&](const std::uint32_t n) { return static_cast<std::uint32_t>(random() % n); };
    const auto anyItem = [&](const std::string& slot, const bool pack) {
        switch (below(pack ? 4 : 3)) {
        case 0: return Carried("nail_ammo", slot, 0, 1 + below(60));
        case 1: return Carried("rifle_ammo", slot, 0, 1 + below(60));
        case 2: return Carried("nailer_v2", slot, below(13));
        default: return Carried("pack_basic", slot);
        }
    };
    const auto anyTree = [&](const std::string& slot) {
        PW::CarriedItem item = anyItem(slot, true);
        if (item.item != "pack_basic") return item;
        for (std::uint32_t i = below(4); i > 0; --i) item.contents.push_back(anyItem("pack_" + std::to_string(i), true));
        return item;
    };
    std::size_t delivered = 0;
    std::size_t refused = 0;
    while (delivered < 1000) {
        PC::PlayerSave save = SaveOf({}, {});
        for (std::uint32_t i = below(8); i > 0; --i) save.body.items.push_back(anyTree(i == 1 ? "backpack" : "pocket_" + std::to_string(i)));
        for (std::uint32_t i = below(8); i > 0; --i) PC::AddToStash(save, anyTree(""));
        const std::uint32_t nails = 1 + below(150);
        const std::uint32_t guns = 1 + below(3);
        const PC::Quest quest = QuestFor({{"nail_ammo", nails}, {"nailer_v2", guns}});
        save.quests = {{quest.id, false}};
        const PC::PlayerSave before = save;
        const std::vector<PC::QuestPiece> there = There(save);
        // Some of any put in, and out again, in any order; then what is still missing.
        PC::Basket basket;
        for (std::uint32_t i = there.empty() ? 0 : below(20); i > 0; --i) {
            if (!basket.empty() && below(4) == 0) basket.erase(basket.begin() + below(static_cast<std::uint32_t>(basket.size())));
            else PC::PutIn(basket, quest, there, there[below(static_cast<std::uint32_t>(there.size()))], 1 + below(60));
        }
        PutInAll(basket, quest, there);
        Totals expected = TotalsOf(save);
        const PC::QuestState state = StatusFor(quest, save).state;
        REQUIRE_MESSAGE(PC::JustFills(quest, basket) == (state == PC::QuestState::Ready), "[qb-basket] full when there is enough");
        if (const auto why = Deliver(save, quest, basket)) {
            REQUIRE_MESSAGE(*why == PC::QuestRefusal::Unfit, "[qc-conserved]");
            REQUIRE_MESSAGE((expected["nail_ammo"].first < nails || expected["nailer_v2"].first < guns), "[qc-conserved] refused with enough");
            REQUIRE_MESSAGE(save == before, "[qc-conserved] refused: as it was");
            REQUIRE(++refused < 100000);
            continue;
        }
        ++delivered;
        // What was put in, and as many of it, is what is gone, each from its place: carried, and in the stash.
        Totals given;
        std::vector<Flat> carriedLeft = FlatOf(before.body.items);
        std::vector<Flat> stashLeft = FlatOf(before.stash);
        for (const PC::QuestPiece& piece : basket) {
            Flat& from = piece.from == kCarried ? carriedLeft.at(piece.at - 1) : stashLeft.at(piece.at);
            REQUIRE_MESSAGE(from.item == piece.item, "[qb-given] the one put in");
            from.pieces -= piece.pieces;
            given[piece.item].first += piece.pieces;
            given[piece.item].second += from.rounds;
        }
        for (std::vector<Flat>* list : {&carriedLeft, &stashLeft}) std::erase_if(*list, [](const Flat& each) { return each.pieces == 0; });
        REQUIRE_MESSAGE(FlatOf(save.body.items) == carriedLeft, "[qb-given] the rest of what is carried");
        const std::vector<PC::StashedItem> rest(save.stash.begin(), save.stash.end() - 2);
        REQUIRE_MESSAGE(FlatOf(rest) == stashLeft, "[qb-given] the rest of the stash");
        REQUIRE_MESSAGE((given["nail_ammo"].first == nails && given["nailer_v2"].first == guns && given.size() == 2), "[qb-given] as many as asked for");
        Totals after = TotalsOf(save);
        for (const auto& [item, gone] : given) {
            expected[item].first -= gone.first;
            expected[item].second -= gone.second;
        }
        expected["patchwood_ak"].first += 1;
        expected["patchwood_ak"].second += 30;
        expected["rifle_ammo"].first += 60;
        for (auto& [item, total] : expected) REQUIRE_MESSAGE(after[item] == total, "[qc-conserved] " << item << ": " << after[item].first << ", expected " << total.first);
        REQUIRE_MESSAGE(after.size() == expected.size(), "[qc-conserved] no other item");
        REQUIRE(save.record == before.record);
    }
    CHECK_MESSAGE(refused > 0, "[qc-conserved] some were short");
}

// The board's page as data.
namespace {

namespace present = object_fps_pvp::present;
namespace Ui = GYO::Engine::Ui;
using present::UiLine;

std::string ShippedText(const std::string& path) {
    std::ifstream file(std::string(PVP_CONTENT_ROOT) + "/" + path, std::ios::binary);
    REQUIRE(file);
    std::stringstream text;
    text << file.rdbuf();
    return text.str();
}
present::QuestPageSettings ShippedSettings() {
    std::string error;
    auto settings = present::ParseQuestPageSettings(ShippedText("ui/quests.json"), error);
    REQUIRE_MESSAGE(settings.has_value(), error);
    return *settings;
}
std::string Told(const UiLine line, const std::initializer_list<present::Filled> values = {}) { return present::Tell(ShippedLines(), line, values); }

PC::Quest Named(PC::Quest quest, const std::string& id, std::vector<std::string> after = {}) {
    quest.id = id;
    quest.name.text = "Q " + id;
    quest.after = std::move(after);
    return quest;
}

struct Board final {
    PC::QuestContent quests;
    PC::PlayerSave save;
    std::uint32_t hand = 0;
    std::string unread{};
    std::string held{};
    bool busy = false;
    std::optional<PC::QuestOnItsWay> onItsWay{};
    [[nodiscard]] PC::QuestPage Page(const PC::QuestPageState& state = {}) const {
        const PW::ItemTables tables = ShippedTables();
        const PC::InventorySnapshot inventory = PictureOf(save.body.items);
        return PC::QuestPageOf({.quests = quests, .save = save, .tables = tables, .inventory = inventory, .handSlot = hand, .unread = unread, .held = held,
                                .busy = busy, .onItsWay = onItsWay},
                               ShippedLines(), ShippedSettings(), state);
    }
};
PC::QuestPageState Picking(const std::string& id, const bool done = false) {
    PC::QuestPageState state;
    state.done = done;
    state.selected = id;
    return state;
}

template <class T>
T Shown(const PC::QuestPage& page, const std::string& id) {
    const Ui::UiBindingValue* value = page.bindings.Find(id);
    REQUIRE_MESSAGE(value != nullptr, id);
    return std::get<T>(*value);
}
std::string Words(const PC::QuestPage& page, const std::string& id) { return Shown<std::string>(page, id); }
bool Is(const PC::QuestPage& page, const std::string& id) { return Shown<bool>(page, id); }
template <class T>
T Of(const Ui::UiListItem& item, const std::string& field) {
    const auto found = item.fields.find(field);
    REQUIRE_MESSAGE(found != item.fields.end(), field);
    return std::get<T>(found->second);
}
std::vector<Ui::UiListItem> Rows(const PC::QuestPage& page, const std::string& id) { return Shown<Ui::UiList>(page, id).items; }
// A list's rows, a field of each.
std::vector<std::string> Column(const PC::QuestPage& page, const std::string& id, const std::string& field) {
    std::vector<std::string> column;
    for (const Ui::UiListItem& item : Rows(page, id)) column.push_back(Of<std::string>(item, field));
    return column;
}
// The slots marked as handed over: the item's id by its list, and what is left of it.
std::vector<std::string> Handed(const PC::QuestPage& page) {
    std::vector<std::string> handed;
    for (const std::string list : {"weapons", "gear", "pockets", "pack"}) {
        const std::vector<Ui::UiListItem> cells = Rows(page, list);
        for (std::size_t i = 0; i < cells.size(); ++i) {
            if (Of<bool>(cells[i], "handed")) handed.push_back(list + " " + std::to_string(i + 1) + Of<std::string>(cells[i], "left"));
            CHECK_MESSAGE(Of<bool>(cells[i], "part") != Of<bool>(cells[i], "whole"), "[qv-slots] one of the two");
        }
    }
    return handed;
}

using Texts = std::vector<std::string>;

// Of each state one: done, ready (30 nails), accepted (3 case files), open, locked (after the accepted and the open one).
Board FiveStates() {
    Board board;
    board.quests.quests = {Named(QuestFor({{"rifle_ammo", 1}}), "done"), Named(QuestFor({{"nail_ammo", 30}}), "ready"),
                           Named(QuestFor({{"case_file", 3}}), "going"), Named(QuestFor({{"rifle_ammo", 5}, {"nail_ammo", 5}, {"case_file", 1}}), "open"),
                           Named(QuestFor({{"nail_ammo", 2}}), "locked", {"done", "open", "going"})};
    board.save = SaveOf({Carried("nail_ammo", "pocket_1", 0, 40), Carried("case_file", "pocket_2")}, {{"case_file", 0, 0}});
    board.save.quests = {{"done", true}, {"ready", false}, {"going", false}};
    return board;
}

} // namespace

TEST_CASE("client: quest page: a row for each quest where it stands, those done apart, and how many are under way and can be delivered") {
    const Board board = FiveStates();
    const PC::QuestPage page = board.Page(Picking("going"));
    CHECK_MESSAGE((page.list == Texts{"ready", "going", "open", "locked"}), "[qv-rows] in the file's order");
    CHECK_MESSAGE((Column(page, "rows", "name") == Texts{"Q ready", "Q going", "Q open", "Q locked"}), "[qv-rows]");
    CHECK_MESSAGE((Column(page, "rows", "state") ==
                      Texts{Told(UiLine::QuestReady), Told(UiLine::QuestAccepted), Told(UiLine::QuestOpen), Told(UiLine::QuestLocked)}), "[qv-rows]");
    const PW::ItemTables tables = ShippedTables();
    const std::string rounds = tables.items[*PW::FindItem(tables, "rifle_ammo")].name.text;
    CHECK_MESSAGE((Column(page, "rows", "note") ==
                      Texts{Told(UiLine::QuestHave, {{"have", "40"}, {"count", "30"}}), Told(UiLine::QuestHave, {{"have", "2"}, {"count", "3"}}),
                            Told(UiLine::QuestAndMore, {{"first", Told(UiLine::QuestTimes, {{"item", rounds}, {"count", "5"}})}, {"count", "2"}}), ""}), "[qv-rows]");
    // The one selected is marked; what can be done nothing with is quiet.
    const std::vector<Ui::UiListItem> rows = Rows(page, "rows");
    for (std::size_t i = 0; i < rows.size(); ++i) {
        CHECK_MESSAGE(Of<bool>(rows[i], "picked") == (i == 1), "[qv-rows] picked " << i);
        CHECK_MESSAGE(Of<bool>(rows[i], "quiet") == (i == 3), "[qv-rows] quiet " << i);
        CHECK_MESSAGE(Of<bool>(rows[i], "loud") == (i != 3), "[qv-rows] loud " << i);
        CHECK_MESSAGE(Of<bool>(rows[i], "ready") == (i == 0), "[qv-rows] ready " << i);
        CHECK_MESSAGE(Is(page, "row_" + std::to_string(i)), "[qv-rows] its button " << i);
    }
    CHECK_MESSAGE(!Is(page, "row_4"), "[qv-rows] no button past the last");
    CHECK_MESSAGE(Words(page, "tally") == Told(UiLine::QuestTally, {{"going", "1"}, {"ready", "1"}}), "[qv-tally]");

    const PC::QuestPage done = board.Page(Picking("going", true));
    CHECK_MESSAGE((done.list == Texts{"done"} && done.selected == 0U), "[qv-done] the tab's first, the one selected not being in it");
    CHECK_MESSAGE(Words(done, "tally") == Words(page, "tally"), "[qv-tally] the same on either tab");
    CHECK_MESSAGE((Column(done, "goals", "where") == Texts{Told(UiLine::QuestHandedOver)} &&
                   Column(done, "goals", "count") == Texts{Told(UiLine::QuestHave, {{"have", "1"}, {"count", "1"}})}), "[qv-done]");
    CHECK_MESSAGE((Words(done, "reward_where") == Told(UiLine::QuestRewardWent) && !Is(done, "button_shown") && Words(done, "said").empty()), "[qv-done]");
    // One delivered since the tab came stays where it was, and is not among those done yet.
    PC::QuestPageState just = Picking("done");
    just.delivered = {"done"};
    const PC::QuestPage stays = board.Page(just);
    CHECK_MESSAGE((stays.list.size() == 5U && stays.list.front() == "done" && Column(stays, "rows", "note").front() == Told(UiLine::QuestGiven)), "[qv-delivered-stays]");
    CHECK_MESSAGE((stays.button == PC::QuestButton::Nothing && Is(stays, "button_shown")), "[qv-delivered-stays]");
}

TEST_CASE("client: quest page: what the selected one's button does and the sentence over it, by its state") {
    Board board = FiveStates();
    const auto said = [&](const std::string& id) { return Words(board.Page(Picking(id)), "said"); };
    PC::QuestPage page = board.Page(Picking("ready"));
    CHECK_MESSAGE((page.button == PC::QuestButton::Deliver && Is(page, "button_on") && Words(page, "button") == "deliver"), "[qv-button]");
    CHECK_MESSAGE(Words(page, "said") == Told(UiLine::QuestGivesCarried, {{"carried", "30"}}), "[qv-said] " << Words(page, "said"));
    CHECK_MESSAGE(Handed(page) == Texts{"pockets 1" + Told(UiLine::QuestLeft, {{"count", "10"}})}, "[qv-slots] a part of the stack, and what stays");
    page = board.Page(Picking("going"));
    CHECK_MESSAGE((page.button == PC::QuestButton::Nothing && !Is(page, "button_on") && Words(page, "button") == "deliver"), "[qv-button]");
    CHECK_MESSAGE(Words(page, "said") == Told(UiLine::QuestShort, {{"count", "1"}}), "[qv-said] " << Words(page, "said"));
    CHECK_MESSAGE(Handed(page).empty(), "[qv-slots] none while it cannot be delivered");
    CHECK_MESSAGE(Column(page, "goals", "where") == Texts{Told(UiLine::QuestWhere, {{"carried", "1"}, {"stashed", "1"}})}, "[qv-goals]");
    page = board.Page(Picking("open"));
    CHECK_MESSAGE((page.button == PC::QuestButton::Accept && Words(page, "button") == "accept" && Words(page, "said").empty()), "[qv-button]");
    page = board.Page(Picking("locked"));
    CHECK_MESSAGE((page.button == PC::QuestButton::Nothing && Words(page, "button") == "accept"), "[qv-button]");
    CHECK_MESSAGE(Words(page, "said") == Told(UiLine::QuestAfter, {{"quest", "Q going"}}), "[qv-after] the first of the list not done, not of its own: " << Words(page, "said"));
    CHECK_MESSAGE((Column(page, "goals", "count") == Texts{Told(UiLine::QuestAsked, {{"count", "2"}})} && Column(page, "goals", "where") == Texts{""}), "[qv-goals]");

    // From both places, and from the stash alone.
    board.save.stash = {{"nail_ammo", 0, 60}, {"case_file", 0, 0}, {"case_file", 0, 0}};
    CHECK_MESSAGE(said("going") == Told(UiLine::QuestGivesBoth, {{"carried", "1"}, {"stashed", "2"}}), "[qv-said] " << said("going"));
    board.save.body.items.clear();
    CHECK_MESSAGE(said("ready") == Told(UiLine::QuestGivesStashed, {{"stashed", "30"}}), "[qv-said] " << said("ready"));

    // What holds every delivery up is said of those accepted alone, over what the last press came to, but under "accepted".
    board.held = "held";
    CHECK_MESSAGE((said("ready") == "held" && said("open").empty() && board.Page(Picking("ready")).button == PC::QuestButton::Nothing), "[qv-held]");
    CHECK_MESSAGE(board.Page(Picking("open")).button == PC::QuestButton::Accept, "[qv-held] a quest can be accepted all the same");
    PC::QuestPageState state = Picking("ready");
    state.result = PC::QuestResult{.quest = "ready", .text = "result"};
    CHECK_MESSAGE(Words(board.Page(state), "said") == "held", "[qv-result]");
    state.result->accepted = true;
    CHECK_MESSAGE(Words(board.Page(state), "said") == "result", "[qv-result]");
    board.held.clear();
    state.result->accepted = false;
    CHECK_MESSAGE((Words(board.Page(state), "said") == "result" && Words(board.Page(state), "said_tone") == "bad"), "[qv-result] over what a delivery takes");
    state.selected = "going";
    CHECK_MESSAGE(Words(board.Page(state), "said") != "result", "[qv-result] of its own quest alone");
    board.unread = "unread";
    for (const std::string id : {"ready", "open", "going"}) {
        const PC::QuestPage none = board.Page(Picking(id));
        CHECK_MESSAGE((Words(none, "said") == "unread" && none.button == PC::QuestButton::Nothing && Handed(none).empty()), "[qv-unread] " << id);
    }

    // A name longer than the settings let a sentence have is cut, by letters.
    Board named = FiveStates();
    named.quests.quests[2].name.text.clear();
    for (int i = 0; i < 27; ++i) named.quests.quests[2].name.text += "書";
    std::string cut;
    for (int i = 0; i < 26; ++i) cut += "書";
    CHECK_MESSAGE(Words(named.Page(Picking("locked")), "said") == Told(UiLine::QuestAfter, {{"quest", cut + "…"}}), "[qv-after-long]");
    named.quests.quests[2].name.text = cut;
    CHECK_MESSAGE(Words(named.Page(Picking("locked")), "said") == Told(UiLine::QuestAfter, {{"quest", cut}}), "[qv-after-long] as many: whole");
}

TEST_CASE("client: quest page: a delivery on its way shows what there was and what it takes, and nothing else is delivered meanwhile") {
    Board board = FiveStates();
    board.onItsWay = PC::QuestOnItsWay{"ready", {{40, 0}}, {{1, 30}}};
    board.busy = true;
    const PC::QuestPage page = board.Page(Picking("ready"));
    CHECK_MESSAGE((page.button == PC::QuestButton::Nothing && !Is(page, "button_on")), "[qv-on-its-way]");
    CHECK_MESSAGE(Handed(page) == Texts{"pockets 1" + Told(UiLine::QuestLeft, {{"count", "10"}})}, "[qv-on-its-way]");
    // The World has let go of the nails already.
    board.save.body.items.erase(board.save.body.items.begin());
    const PC::QuestPage gone = board.Page(Picking("ready"));
    CHECK_MESSAGE((Column(gone, "rows", "state").front() == Told(UiLine::QuestReady) && Words(gone, "said") == Words(page, "said") &&
                   Column(gone, "goals", "count") == Column(page, "goals", "count")), "[qv-on-its-way] as it was asked");
    // Another ready one waits its turn, unmarked.
    board.save.stash = {{"case_file", 0, 0}, {"case_file", 0, 0}, {"case_file", 0, 0}};
    const PC::QuestPage other = board.Page(Picking("going"));
    CHECK_MESSAGE((Column(other, "rows", "state")[1] == Told(UiLine::QuestReady) && other.button == PC::QuestButton::Nothing && Handed(other).empty()), "[qv-busy]");
}

TEST_CASE("client: quest page: a pack worn with something in it does not count, and its objective says so") {
    Board board;
    board.quests.quests = {Named(QuestFor({{"pack_basic", 1}}), "pack")};
    board.save = SaveOf({Carried("pack_basic", "backpack", 0, 0, {Carried("nail_ammo", "pack_1", 0, 5)})}, {});
    board.save.quests = {{"pack", false}};
    PC::QuestPage page = board.Page();
    CHECK_MESSAGE(Column(page, "goals", "where") == Texts{Told(UiLine::QuestWornFull)}, "[qv-worn-full]");
    CHECK_MESSAGE((!Is(page, "pack_none") && Of<bool>(Rows(page, "goals").front(), "unmet")), "[qv-worn-full]");
    board.save.body.items.front().contents.clear();
    page = board.Page();
    CHECK_MESSAGE((page.button == PC::QuestButton::Deliver && Handed(page) == Texts{"gear 1"}), "[qv-worn-full] emptied, it is what is handed over");
    // Another in the stash is enough: nothing to say of the one worn.
    board.save.body.items.front().contents = {Carried("nail_ammo", "pack_1", 0, 5)};
    board.save.stash = {{"pack_basic", 0, 0}};
    CHECK_MESSAGE(Column(board.Page(), "goals", "where") == Texts{Told(UiLine::QuestWhere, {{"carried", "0"}, {"stashed", "1"}})}, "[qv-worn-full]");
}

TEST_CASE("client: quest page: seven quests, three objectives and three lines of reward a page; what is over is on the next, or counted") {
    Board board;
    for (int i = 0; i < 15; ++i) board.quests.quests.push_back(Named(QuestFor({{"nail_ammo", 1}}), "q" + std::to_string(i)));
    board.quests.quests[9] = Named(QuestFor({{"nail_ammo", 1}, {"rifle_ammo", 2}, {"case_file", 3}, {"pack_basic", 4}}), "q9");
    for (int i = 0; i < 2; ++i) board.quests.quests[9].reward.push_back({"nail_ammo", 0, 7});
    PC::QuestPage page = board.Page();
    CHECK_MESSAGE((page.list.size() == 15U && page.first == 0U && Rows(page, "rows").size() == 7U && Is(page, "list_paged") && Words(page, "list_page") == "1 / 3"), "[qv-pages]");
    CHECK_MESSAGE((Is(page, "two") && !Is(page, "three") && !Is(page, "goals_paged") && Rows(page, "reward").size() == 2U), "[qv-pages]");
    PC::QuestPageState state = Picking("q9");
    page = board.Page(state);
    CHECK_MESSAGE((page.first == 7U && page.selected == 9U && Words(page, "list_page") == "2 / 3" && Column(page, "rows", "name").front() == "Q q7"), "[qv-pages] the page of the selected one");
    CHECK_MESSAGE((Rows(page, "goals").size() == 3U && page.goalPages == 2U && Words(page, "goals_page") == "1 / 2" && Is(page, "three")), "[qv-pages]");
    const Texts reward = Column(page, "reward", "text");
    REQUIRE(reward.size() == 3U);
    CHECK_MESSAGE(reward.back() == Told(UiLine::QuestMore, {{"count", "2"}}), "[qv-pages] four in three lines: " << reward.back());
    state.goalPage = 1;
    page = board.Page(state);
    CHECK_MESSAGE((Column(page, "goals", "count") == Texts{Told(UiLine::QuestHave, {{"have", "0"}, {"count", "4"}})} && Is(page, "three")), "[qv-pages] the reward does not move");
    page = board.Page(Picking("q14"));
    CHECK_MESSAGE((page.first == 14U && Rows(page, "rows").size() == 1U && Is(page, "row_0") && !Is(page, "row_1")), "[qv-pages] the last");
    board.quests.quests.resize(7);
    CHECK_MESSAGE(!Is(board.Page(), "list_paged"), "[qv-pages] seven are one page");
}

TEST_CASE("client: quest page: nothing in the tab says which nothing it is") {
    Board board;
    const auto empty = [&](const bool done) {
        const PC::QuestPage page = board.Page(Picking("", done));
        CHECK_MESSAGE((Is(page, "empty") && !Is(page, "picked") && !Is(page, "button_shown") && page.button == PC::QuestButton::Nothing && !page.selected), "[qv-empty]");
        return Words(page, "empty_text");
    };
    CHECK_MESSAGE((empty(false) == Told(UiLine::QuestNone) && Words(board.Page(), "tally").empty() && !Is(board.Page(), "any")), "[qv-empty] no quest at all");
    board.quests.quests = {Named(QuestFor({{"nail_ammo", 1}}), "one")};
    CHECK_MESSAGE(empty(true) == Told(UiLine::QuestNoneDone), "[qv-empty]");
    board.save.quests = {{"one", true}};
    CHECK_MESSAGE((empty(false) == Told(UiLine::QuestAllDone) && Is(board.Page(), "any")), "[qv-empty]");
}

// What the page writes is what its canvas declares, in every state: a list's fields one short, and the list is not drawn.
TEST_CASE("client: quest page: the shipped canvas declares what the page writes, each with its fields; the player's slots stand in it, none over another") {
    const auto parsed = Ui::UiDocumentCodec::Parse(ShippedText("ui/pvp_quests.json"));
    REQUIRE(parsed.has_value());
    Board board = FiveStates();
    board.save.body.items.push_back(Carried("pack_basic", "backpack", 0, 0, {Carried("nail_ammo", "pack_1", 0, 5)}));
    for (const std::string id : {"ready", "going", "open", "locked", "done"}) {
        const PC::QuestPage page = board.Page(Picking(id, id == "done"));
        CHECK_MESSAGE(page.bindings.values.size() == parsed->bindings.size(), "[qv-canvas] " << page.bindings.values.size());
        for (const Ui::UiBindingDeclaration& declared : parsed->bindings) {
            const Ui::UiBindingValue* value = page.bindings.Find(declared.id);
            REQUIRE_MESSAGE(value != nullptr, "[qv-canvas] " << declared.id);
            if (declared.type == Ui::UiBindingType::Enum) {
                CHECK_MESSAGE(std::ranges::count(declared.enumValues, std::get<std::string>(*value)) == 1, "[qv-canvas] " << declared.id << ": " << std::get<std::string>(*value));
            }
            if (declared.type != Ui::UiBindingType::List) continue;
            for (const Ui::UiListItem& item : std::get<Ui::UiList>(*value).items) {
                CHECK_MESSAGE(item.fields.size() == declared.itemFields.size(), "[qv-canvas] " << declared.id);
                for (const auto& [name, type] : declared.itemFields) CHECK_MESSAGE(item.fields.contains(name), "[qv-canvas] " << declared.id << "." << name);
            }
        }
    }

    const present::QuestPageSettings settings = ShippedSettings();
    REQUIRE(settings.layout.has_value());
    CHECK_MESSAGE(PC::SlotPlaceProblems(*ContentAsShipped(), *settings.layout, false).empty(), "[qv-places]");
    // Each list's cells, by its place on the stage and its template's size.
    const auto find = [](const auto& self, const std::vector<Ui::UiElement>& in, const std::string& id) -> const Ui::UiElement* {
        for (const Ui::UiElement& element : in) {
            if (element.id == id) return &element;
            if (const Ui::UiElement* below = self(self, element.children, id)) return below;
        }
        return nullptr;
    };
    struct Box final {
        double x, y, w, h;
    };
    const auto boxOf = [](const Ui::UiElement& e) { return Box{e.rect.position.x, e.rect.position.y, e.rect.sizeDelta.x, e.rect.sizeDelta.y}; };
    const Ui::UiElement* panel = find(find, parsed->canvases.front().children, "own_panel");
    REQUIRE(panel != nullptr);
    const Box in = boxOf(*panel);
    PC::InventorySnapshot all;
    all.own = PC::InventoryRegionSnapshot{.holder = 1, .item = {}, .slots = {}};
    const auto content = ContentAsShipped();
    const auto& slots = content->rules.characters.Player().equipmentSlots;
    for (std::uint32_t i = 0; i < slots.size(); ++i) all.own->slots.push_back({.holder = 1, .slot = i + 1, .name = slots[i].name, .item = {}});
    all.worn.push_back({.holder = 2, .item = {}, .slots = {}});
    for (std::uint32_t i = 0; i < 18; ++i) all.worn.front().slots.push_back({.holder = 2, .slot = i + 1, .name = "pack_" + std::to_string(i + 1), .item = {}});
    const PC::InventoryCells cells = PC::CellsOf(all, ShippedLines(), settings.layout, {});
    std::vector<Box> boxes;
    for (const auto& [list, id] : {std::pair{PC::InventoryList::Weapon, "weapons_list"}, std::pair{PC::InventoryList::Gear, "gear_list"},
                                   std::pair{PC::InventoryList::Pocket, "pockets_list"}, std::pair{PC::InventoryList::Pack, "pack_list"}}) {
        const Ui::UiElement* element = find(find, parsed->canvases.front().children, id);
        REQUIRE_MESSAGE(element != nullptr, id);
        REQUIRE(element->itemTemplate.size() == 1U);
        CHECK_MESSAGE(cells.Of(list).rows.size() <= element->maxItems, "[qv-places] " << id);
        const Box at = boxOf(*element);
        const Box one = boxOf(element->itemTemplate.front());
        for (const Ui::UiListItem& item : cells.Of(list).list.items) boxes.push_back({at.x + Of<double>(item, "x"), at.y + Of<double>(item, "y"), one.w, one.h});
    }
    CHECK_MESSAGE(boxes.size() == slots.size() + 18U, "[qv-places] every slot: " << boxes.size());
    for (std::size_t i = 0; i < boxes.size(); ++i) {
        const Box& a = boxes[i];
        CHECK_MESSAGE((a.x >= in.x && a.y >= in.y && a.x + a.w <= in.x + in.w && a.y + a.h <= in.y + in.h), "[qv-places] in the panel: " << i);
        for (std::size_t j = 0; j < i; ++j) {
            const Box& b = boxes[j];
            CHECK_MESSAGE(!(a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h), "[qv-places] over another: " << i << ", " << j);
        }
    }
}

TEST_CASE("client: quest page: its settings read; one that is wrong is refused, naming where") {
    const std::string shipped = ShippedText("ui/quests.json");
    const auto refused = [&](const std::string& from, const std::string& to, const std::string& named) {
        std::string text = shipped;
        const std::size_t at = text.find(from);
        REQUIRE_MESSAGE(at != std::string::npos, from);
        text.replace(at, from.size(), to);
        std::string error;
        CHECK_FALSE_MESSAGE(present::ParseQuestPageSettings(text, error).has_value(), "[qv-settings] " << to);
        CHECK_MESSAGE(error.find(named) != std::string::npos, "[qv-settings] " << error << " names " << named);
    };
    CHECK_MESSAGE(ShippedSettings().nameLetters == 26U, "[qv-settings]");
    refused("\"version\": 1", "\"version\": 2", "version");
    refused("\"name_letters\": 26", "\"name_letters\": 0", "name_letters");
    refused("\"weapon\"", "\"wepon\"", "list");
    refused("\"columns\": 6", "\"columns\": 0", "columns");
    refused("\"places\"", "\"placed\"", "place");
}
