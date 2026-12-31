// The quests (world/Quests.hpp, client/Quests.hpp; quest-core declaration 2, 5.1): a file that may not be read is not, naming where; what
// counts for an objective and which of it is taken; a delivery is done whole or not at all, and makes and loses nothing.
#include <doctest/doctest.h>

#include "SaveFolder.hpp"
#include "WorldTestSupport.hpp"

#include "object_fps_pvp/client/Quests.hpp"
#include "object_fps_pvp/world/Carried.hpp"
#include "object_fps_pvp/world/Merchants.hpp"
#include "object_fps_pvp/world/PvpWorld.hpp"
#include "object_fps_pvp/world/Quests.hpp"

#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <random>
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

// The save after the quest's delivery, accepted first, the reward taken off the stash's end again (the save has no rifle
// rounds in the stash it would join).
PC::PlayerSave Delivered(PC::PlayerSave save, const PC::Quest& quest) {
    save.quests = {{quest.id, false}};
    const auto refused = PC::DeliverQuest(save, ShippedTables(), quest);
    REQUIRE_FALSE_MESSAGE(refused.has_value(), "[qc-deliver] refused: " << (refused ? static_cast<int>(*refused) : 0));
    REQUIRE(save.stash.size() >= 2);
    const std::vector<PC::StashedItem> last(save.stash.end() - 2, save.stash.end());
    CHECK_MESSAGE(last == kRewardStashed, "[qc-reward] at the stash's end, with its rounds and its count");
    CHECK_MESSAGE((save.quests == std::vector<PC::SaveQuest>{{quest.id, true}}), "[qc-deliver] done");
    save.stash.resize(save.stash.size() - 2);
    save.quests.clear();
    return save;
}

PC::PlayerSave SaveOf(std::vector<PW::CarriedItem> carried, std::vector<PC::StashedItem> stash) {
    PC::PlayerSave save;
    save.body.items = std::move(carried);
    save.stash = std::move(stash);
    save.record = {3, 2};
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
// The rounds in the first left weapons of a kind, in the order a delivery takes them.
template <class Item>
std::int64_t RoundsOfFirst(const std::vector<Item>& items, const std::string& weapon, std::uint32_t& left) {
    std::int64_t rounds = 0;
    for (const Item& item : items) {
        if (item.item == weapon && left != 0) {
            rounds += item.rounds;
            --left;
        }
        rounds += RoundsOfFirst(item.contents, weapon, left);
    }
    return rounds;
}
Totals TotalsOf(const PC::PlayerSave& save) {
    Totals totals;
    AddTo(totals, save.body.items);
    AddTo(totals, save.stash);
    return totals;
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
    const auto state = [&] { return PC::StatusOf(quest, save, tables).state; };
    CHECK_MESSAGE(state() == PC::QuestState::Locked, "[qc-state]");
    save.quests = {{"first", true}, {"second", false}};
    CHECK_MESSAGE(state() == PC::QuestState::Locked, "[qc-state] one of the two accepted, not done");
    PC::PlayerSave before = save;
    CHECK_MESSAGE(PC::AcceptQuest(save, quest) == PC::QuestRefusal::Locked, "[qc-accept-refused] locked");
    CHECK_MESSAGE(save == before, "[qc-accept-refused] locked");
    save.quests[1].done = true;
    CHECK_MESSAGE(state() == PC::QuestState::Open, "[qc-state]");
    CHECK_MESSAGE(PC::DeliverQuest(save, tables, quest) == PC::QuestRefusal::NotAccepted, "[qc-deliver-refused] not accepted");

    REQUIRE_FALSE_MESSAGE(PC::AcceptQuest(save, quest).has_value(), "[qc-accept]");
    before.quests = {{"first", true}, {"second", true}, {"supplies", false}};
    CHECK_MESSAGE(save == before, "[qc-accept] one more quest, nothing else");
    CHECK_MESSAGE(state() == PC::QuestState::Accepted, "[qc-state]");
    CHECK_MESSAGE(PC::StatusOf(quest, save, tables).have == std::vector<std::uint64_t>{30}, "[qc-state] how many there are");
    CHECK_MESSAGE(PC::AcceptQuest(save, quest) == PC::QuestRefusal::Accepted, "[qc-accept-refused] accepted already");
    before = save;
    CHECK_MESSAGE(PC::DeliverQuest(save, tables, quest) == PC::QuestRefusal::Short, "[qc-deliver-refused] short");
    CHECK_MESSAGE(save == before, "[qc-deliver-refused] short: nothing taken, nothing given");

    save.stash = {{"nail_ammo", 0, 20}};
    CHECK_MESSAGE(state() == PC::QuestState::Ready, "[qc-state] with the stash's, just enough");
    REQUIRE_FALSE(PC::DeliverQuest(save, tables, quest).has_value());
    CHECK_MESSAGE(state() == PC::QuestState::Done, "[qc-state]");
    save.stash.push_back({"nail_ammo", 0, 60});
    before = save;
    CHECK_MESSAGE(PC::DeliverQuest(save, tables, quest) == PC::QuestRefusal::Done, "[qc-deliver-refused] done");
    CHECK_MESSAGE(PC::AcceptQuest(save, quest) == PC::QuestRefusal::Done, "[qc-accept-refused] done");
    CHECK_MESSAGE(save == before, "[qc-deliver-refused] done: one reward only");
}

TEST_CASE("client: quests: a delivery takes the carried items first, in their order and inside a container too, then the stash's; what is left of a stack stays") {
    const PC::Quest nails = QuestFor({{"nail_ammo", 100}});
    const PW::CarriedItem gun = Carried("nailer_v2", "primary", 7);
    // 40 in the pocket, 30 in the pack, 30 of the stash's first 50; the last stack is not reached.
    CHECK_MESSAGE(Delivered(SaveOf({gun, Carried("nail_ammo", "pocket_1", 0, 40), Carried("pack_basic", "backpack", 0, 0, {Carried("nail_ammo", "pack_2", 0, 30)})},
                                   {{"nail_ammo", 0, 50}, {"nail_ammo", 0, 60}}),
                            nails) == SaveOf({gun, Carried("pack_basic", "backpack")}, {{"nail_ammo", 0, 20}, {"nail_ammo", 0, 60}}),
                  "[qc-take-order]");
    // Enough carried: the stash is as it was; the pack before the pocket, as the list has them.
    CHECK_MESSAGE(Delivered(SaveOf({Carried("pack_basic", "backpack", 0, 0, {Carried("nail_ammo", "pack_2", 0, 60)}), Carried("nail_ammo", "pocket_1", 0, 60)},
                                   {{"nail_ammo", 0, 50}}),
                            nails) == SaveOf({Carried("pack_basic", "backpack"), Carried("nail_ammo", "pocket_1", 0, 20)}, {{"nail_ammo", 0, 50}}),
                  "[qc-take-order] the list's order");
    // Inside a stashed container.
    CHECK_MESSAGE(Delivered(SaveOf({}, {{"pack_basic", 0, 0, {Carried("nail_ammo", "pack_1", 0, 60)}}, {"nail_ammo", 0, 40}}), nails) ==
                      SaveOf({}, {{"pack_basic", 0, 0}}),
                  "[qc-take-order] all of it");
    // Not a stack: each is one, a weapon with the rounds in it.
    const PC::Quest guns = QuestFor({{"nailer_v2", 2}, {"nail_ammo", 5}});
    CHECK_MESSAGE(Delivered(SaveOf({gun, Carried("nail_ammo", "pocket_1", 0, 5)}, {{"nailer_v2", 12, 0}, {"nailer_v2", 0, 0}}), guns) ==
                      SaveOf({}, {{"nailer_v2", 0, 0}}),
                  "[qc-take-weapon] the carried one and the stash's first, their rounds gone with them");
}

TEST_CASE("client: quests: a reward that stacks fills the stash's stacks of it; the gun is one of its own, with its rounds") {
    const PC::Quest quest = QuestFor({{"nail_ammo", 5}});
    PC::PlayerSave save = SaveOf({Carried("nail_ammo", "pocket_1", 0, 5)}, {{"rifle_ammo", 0, 20}, {"patchwood_ak", 30, 0}});
    save.quests = {{quest.id, false}};
    REQUIRE_FALSE(PC::DeliverQuest(save, ShippedTables(), quest).has_value());
    CHECK_MESSAGE((save.stash == std::vector<PC::StashedItem>{{"rifle_ammo", 0, 60}, {"patchwood_ak", 30, 0}, {"patchwood_ak", 30, 0}, {"rifle_ammo", 0, 20}}),
                  "[pvp-stash-every-way] a quest's reward");
}

TEST_CASE("client: quests: a container with something in it does not count and is not taken, nor an item in a state it cannot have") {
    const PW::ItemTables tables = ShippedTables();
    const auto have = [&](const PC::Quest& quest, const PC::PlayerSave& save) { return PC::StatusOf(quest, save, tables).have[0]; };
    const PC::Quest pack = QuestFor({{"pack_basic", 1}});
    const PW::CarriedItem full = Carried("pack_basic", "backpack", 0, 0, {Carried("nail_ammo", "pack_1", 0, 5)});
    PC::PlayerSave save = SaveOf({full}, {});
    CHECK_MESSAGE(have(pack, save) == 0, "[qc-full-container]");
    save.quests = {{pack.id, false}};
    CHECK_MESSAGE(PC::DeliverQuest(save, tables, pack) == PC::QuestRefusal::Short, "[qc-full-container]");
    CHECK_MESSAGE(Delivered(SaveOf({full}, {{"pack_basic", 0, 0}}), pack) == SaveOf({full}, {}), "[qc-full-container] the empty one is taken");
    CHECK_MESSAGE(have(QuestFor({{"nail_ammo", 1}}), SaveOf({full}, {})) == 5, "[qc-full-container] what is in it counts");

    // A stack of none or above 60, a count for what does not stack, rounds above the magazine, things in what holds none.
    const PC::Quest nails = QuestFor({{"nail_ammo", 1}});
    const PC::Quest gun = QuestFor({{"nailer_v2", 1}});
    const std::vector<PC::StashedItem> bad{{"nail_ammo", 0, 0}, {"nail_ammo", 0, 61}, {"nail_ammo", 0, 9, {Carried("rifle_ammo", "pack_1", 0, 1)}},
                                           {"nailer_v2", 0, 4}, {"nailer_v2", 13, 0}};
    CHECK_MESSAGE(have(nails, SaveOf({}, bad)) == 0, "[qc-bad-state]");
    CHECK_MESSAGE(have(gun, SaveOf({}, bad)) == 0, "[qc-bad-state]");
    std::vector<PC::StashedItem> one = bad;
    one.push_back({"nail_ammo", 0, 1});
    CHECK_MESSAGE(Delivered(SaveOf({}, one), nails) == SaveOf({}, bad), "[qc-bad-state] left where they are");
}

TEST_CASE("client: quests: a container is not handed over for what the same delivery takes out of it, whatever the objectives' order") {
    const PC::PlayerSave start = SaveOf({Carried("pack_basic", "backpack", 0, 0, {Carried("nail_ammo", "pack_1", 0, 5)})}, {{"pack_basic", 0, 0}});
    const PC::PlayerSave expected = SaveOf({Carried("pack_basic", "backpack")}, {});
    CHECK_MESSAGE(Delivered(start, QuestFor({{"nail_ammo", 5}, {"pack_basic", 1}})) == expected, "[qc-emptied-container]");
    CHECK_MESSAGE(Delivered(start, QuestFor({{"pack_basic", 1}, {"nail_ammo", 5}})) == expected, "[qc-emptied-container]");
    // Nor a stack that could not hold what was in it.
    const std::vector<PC::StashedItem> stash{{"nail_ammo", 0, 9, {Carried("rifle_ammo", "pack_1", 0, 1)}}, {"nail_ammo", 0, 4}};
    CHECK_MESSAGE(Delivered(SaveOf({}, stash), QuestFor({{"rifle_ammo", 1}, {"nail_ammo", 4}})) == SaveOf({}, {{"nail_ammo", 0, 9}}), "[qc-emptied-container]");
}

TEST_CASE("client: quests: over a thousand deliveries what leaves a save is what the quest asks for, what comes is its reward, and the rest stays") {
    const PW::ItemTables tables = ShippedTables();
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
        for (std::uint32_t i = below(8); i > 0; --i) save.body.items.push_back(anyTree("pocket_" + std::to_string(i)));
        for (std::uint32_t i = below(8); i > 0; --i) PC::AddToStash(save, tables, anyTree(""));
        const std::uint32_t nails = 1 + below(150);
        const std::uint32_t guns = 1 + below(3);
        const PC::Quest quest = QuestFor({{"nail_ammo", nails}, {"nailer_v2", guns}});
        save.quests = {{quest.id, false}};
        const PC::PlayerSave before = save;
        Totals expected = TotalsOf(save);
        if (const auto why = PC::DeliverQuest(save, tables, quest)) {
            REQUIRE_MESSAGE(*why == PC::QuestRefusal::Short, "[qc-conserved]");
            REQUIRE_MESSAGE((expected["nail_ammo"].first < nails || expected["nailer_v2"].first < guns), "[qc-conserved] refused with enough");
            REQUIRE_MESSAGE(save == before, "[qc-conserved] refused: as it was");
            REQUIRE(++refused < 100000);
            continue;
        }
        ++delivered;
        Totals after = TotalsOf(save);
        expected["nail_ammo"].first -= nails;
        expected["nailer_v2"].first -= guns;
        expected["patchwood_ak"].first += 1;
        expected["patchwood_ak"].second += 30;
        expected["rifle_ammo"].first += 60;
        // The rounds in the weapons delivered go with them.
        std::uint32_t left = guns;
        expected["nailer_v2"].second -= RoundsOfFirst(before.body.items, "nailer_v2", left);
        expected["nailer_v2"].second -= RoundsOfFirst(before.stash, "nailer_v2", left);
        for (auto& [item, total] : expected) REQUIRE_MESSAGE(after[item] == total, "[qc-conserved] " << item << ": " << after[item].first << ", expected " << total.first);
        REQUIRE_MESSAGE(after.size() == expected.size(), "[qc-conserved] no other item");
        REQUIRE(save.record == before.record);
    }
    CHECK_MESSAGE(refused > 0, "[qc-conserved] some were short");
}

TEST_CASE("client: quests: done to the save, each act is judged by the file and written once; refused, the file's bytes stay; a quest the game has none of is kept") {
    const PW::ItemTables tables = ShippedTables();
    const PC::Quest quest = QuestFor({{"nail_ammo", 50}});
    SaveFolder folder;
    PC::PlayerSave start = SaveOf({Carried("nail_ammo", "pocket_1", 0, 60)}, {});
    start.quests = {{"gone_from_the_game", false}};
    start.body.match = PC::SaveEntry{10, 11, 12, PC::EntryAddress{"127.0.0.1:1"}, std::nullopt, false};
    REQUIRE(PC::WriteSave(folder.Path(), start).has_value());

    // Accepting touches no item: it may be done while the carried list is not settled; a delivery may not.
    auto acted = PC::AcceptQuestInSave(folder.Path(), quest);
    REQUIRE_MESSAGE((acted.has_value() && !acted->has_value()), "[qc-in-save] accepted");
    start.quests.push_back({quest.id, false});
    CHECK_MESSAGE(PC::ReadSave(folder.Path()).value() == start, "[qc-in-save] accepted, the rest as it was");
    std::string bytes = folder.Bytes();
    acted = PC::AcceptQuestInSave(folder.Path(), quest);
    CHECK_MESSAGE((acted.has_value() && *acted == PC::QuestRefusal::Accepted), "[qc-in-save] twice");
    acted = PC::DeliverQuestInSave(folder.Path(), tables, quest);
    CHECK_MESSAGE((acted.has_value() && *acted == PC::QuestRefusal::Unsettled), "[qc-unsettled-deliver]");
    CHECK_MESSAGE(folder.Bytes() == bytes, "[qc-unsettled-deliver] not written");

    start.body.match->received = true;
    REQUIRE(PC::WriteSave(folder.Path(), start).has_value());
    acted = PC::DeliverQuestInSave(folder.Path(), tables, quest);
    REQUIRE_MESSAGE((acted.has_value() && !acted->has_value()), "[qc-in-save] delivered");
    start.body.items = {Carried("nail_ammo", "pocket_1", 0, 10)};
    start.stash = kRewardStashed;
    start.quests[1].done = true;
    CHECK_MESSAGE(PC::ReadSave(folder.Path()).value() == start, "[qc-in-save] delivered, the rest as it was");
    bytes = folder.Bytes();
    acted = PC::DeliverQuestInSave(folder.Path(), tables, quest);
    CHECK_MESSAGE((acted.has_value() && *acted == PC::QuestRefusal::Done), "[qc-in-save] twice: one reward");
    CHECK_MESSAGE(folder.Bytes() == bytes, "[qc-in-save] twice: not written");

    folder.Put("{ not a save");
    CHECK_FALSE_MESSAGE(PC::AcceptQuestInSave(folder.Path(), quest).has_value(), "[qc-in-save] a save that does not read");
    CHECK_FALSE_MESSAGE(PC::DeliverQuestInSave(folder.Path(), tables, quest).has_value(), "[qc-in-save] a save that does not read");
    CHECK_MESSAGE(folder.Bytes() == "{ not a save", "[qc-in-save] a save that does not read is not written");
}
