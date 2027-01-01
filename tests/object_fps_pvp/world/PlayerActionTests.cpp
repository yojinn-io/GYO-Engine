// What a player may do, as one chain of rules (world/PlayerActions.hpp; pvp-stage-item-rules declaration 2): the answers
// of the shipped rules, the chain itself, and in a Match and a Client a rule only the test has, no line of the game changed.
#include <doctest/doctest.h>

#include "GateSupport.hpp"
#include "ItemTestSupport.hpp"

#include "object_fps_pvp/world/PlayerActions.hpp"
#include "object_fps_pvp/world/Search.hpp"

#include <algorithm>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

using namespace object_fps_pvp::test;
namespace sim = object_fps_pvp::sim;
using PW::ItemRefusal;
using PW::PlayerAction;

namespace {

constexpr PlayerAction kActions[] = {PlayerAction::Drop, PlayerAction::PickUp, PlayerAction::Search,
                                     PlayerAction::Move, PlayerAction::Fire,   PlayerAction::Reload, PlayerAction::Use,
                                     PlayerAction::Stash};
constexpr std::uint32_t kSecondary = kPrimary + 1;

// The two reasons the tests' own rules give: no rule of the game gives them here.
constexpr ItemRefusal kFirstReason = ItemRefusal::NotEmpty;
constexpr ItemRefusal kSecondReason = ItemRefusal::TooDeep;

PW::GameRules RulesOn(const std::string& stage, const std::shared_ptr<const PW::GameContent>& content = ShippedContent()) {
    PW::GameRules rules = MatchRules(*content);
    rules.tables = MatchTables(*content, Survival(), Stage(stage));
    return rules;
}

// A weapon with a magazine.
sim::WeaponRules Gun() {
    sim::WeaponRules rules;
    rules.magazine.emplace();
    return rules;
}

bool Is(const PW::ActionAsked& asked, const std::string& id) { return asked.item != nullptr && asked.rules.items[asked.item->definition].id == id; }

// The two guns, the first in hand, and what they fire.
std::vector<PW::CarriedItem> TwoGuns() {
    return {Entry("nailer_v2", "primary", 12, 0), Entry("patchwood_ak", "secondary", 30, 0), Entry("nail_ammo", "pocket_1", 0, 50),
            Entry("rifle_ammo", "pocket_2", 0, 30)};
}

// The test's rule: nails are not dropped, and the nailer is not fired.
const PW::ActionRule kNoNails{PW::ActionSet({PlayerAction::Drop, PlayerAction::Fire}), [](const PW::ActionAsked& asked) {
                                  const char* const refused = asked.action == PlayerAction::Drop ? "nail_ammo" : "nailer_v2";
                                  return Is(asked, refused) ? std::optional(kFirstReason) : std::nullopt;
                              }};

void Add(K::World& world, const PW::ActionRule& rule) { world.ResourceMut<PW::GameRules>()->actionRules.push_back(rule); }

} // namespace

TEST_CASE("world: player actions: the shipped rules answer each action on every kind of stage") {
    const sim::WeaponRules gun = Gun();
    const sim::WeaponRules fists;
    REQUIRE(!fists.magazine);
    // training takes nothing of the save, field and the safehouse take the carried items.
    for (const std::string stage : {"training", "field", "safehouse"}) {
        CAPTURE(stage);
        const PW::GameRules rules = RulesOn(stage);
        for (const PlayerAction action : kActions) {
            CAPTURE(static_cast<int>(action));
            const auto judge = [&](const bool playing, const bool alive, const sim::WeaponRules& weapon) {
                return PW::JudgeAction({.action = action, .rules = rules, .playing = playing, .alive = alive, .weapon = &weapon});
            };
            CHECK_MESSAGE(judge(false, true, gun) == ItemRefusal::NotPlaying, "[pvp-act-table] before the start");
            CHECK_MESSAGE(judge(true, false, gun) == ItemRefusal::NotAlive, "[pvp-act-table] dead");
            CHECK_MESSAGE(judge(false, false, gun) == ItemRefusal::NotPlaying, "[pvp-act-table] both: the start is told");
            // In the shipped safehouse no gun fires and nothing is used. A player that came with nothing has nothing of its own to put away.
            const bool safehouses = stage == "safehouse" && (action == PlayerAction::Fire || action == PlayerAction::Use);
            const bool refused = safehouses || (action == PlayerAction::Stash && !rules.tables.entry.Takes());
            const std::optional<ItemRefusal> alive = !refused ? std::nullopt : std::optional(ItemRefusal::NotAllowedHere);
            CHECK_MESSAGE(judge(true, true, gun) == alive, "[pvp-act-table] playing");
            // A weapon without a magazine spends nothing: it fires there too.
            CHECK_MESSAGE(judge(true, true, fists) == (action == PlayerAction::Fire ? std::nullopt : alive), "[pvp-act-table-fists]");
        }
    }
}

TEST_CASE("world: player actions: the rules are asked in order and the first refusal ends the asking; a rule is asked of its own actions only") {
    static int firstAsked = 0;
    static int secondAsked = 0;
    firstAsked = secondAsked = 0;
    PW::GameRules rules = RulesOn("field");
    rules.actionRules = {{PW::ActionSet({PlayerAction::Drop}), [](const PW::ActionAsked&) { ++firstAsked; return std::optional(kFirstReason); }},
                         {PW::ActionSet({PlayerAction::Drop, PlayerAction::Search}), [](const PW::ActionAsked&) { ++secondAsked; return std::optional(kSecondReason); }}};
    const sim::WeaponRules gun = Gun();
    const auto judge = [&](const PlayerAction action) {
        return PW::JudgeAction({.action = action, .rules = rules, .playing = true, .alive = true, .weapon = &gun});
    };
    CHECK_MESSAGE(judge(PlayerAction::Drop) == kFirstReason, "[pvp-act-first] the first one's reason");
    CHECK_MESSAGE((firstAsked == 1 && secondAsked == 0), "[pvp-act-first] the second is not asked");
    CHECK_MESSAGE(judge(PlayerAction::Search) == kSecondReason, "[pvp-act-own] the first is no rule of a search");
    CHECK_MESSAGE((firstAsked == 1 && secondAsked == 1), "[pvp-act-own] nor asked");
    for (const PlayerAction action : {PlayerAction::PickUp, PlayerAction::Move, PlayerAction::Fire, PlayerAction::Reload, PlayerAction::Use}) {
        CAPTURE(static_cast<int>(action));
        CHECK_MESSAGE(judge(action) == std::nullopt, "[pvp-act-own] neither's");
    }
    CHECK_MESSAGE((firstAsked == 1 && secondAsked == 1), "[pvp-act-own] neither asked");
    CHECK_MESSAGE(PW::JudgeAction({.action = PlayerAction::Drop, .rules = rules, .playing = true, .alive = false}) == ItemRefusal::NotAlive,
                  "[pvp-act-always] what holds in every game before the stage's");
    CHECK_MESSAGE(firstAsked == 1, "[pvp-act-always] which is not asked then");
}

TEST_CASE("world: player actions: with no rule of the stage's what holds in every game still refuses: the start, the dead, and the stash where nothing was taken from the save") {
    PW::GameRules rules = RulesOn("training");
    rules.actionRules.clear();
    const sim::WeaponRules gun = Gun();
    const auto judge = [&](const PlayerAction action, const bool playing, const bool alive) {
        return PW::JudgeAction({.action = action, .rules = rules, .playing = playing, .alive = alive, .weapon = &gun});
    };
    for (const PlayerAction action : kActions) {
        CAPTURE(static_cast<int>(action));
        CHECK_MESSAGE(judge(action, false, true) == ItemRefusal::NotPlaying, "[pvp-act-always]");
        CHECK_MESSAGE(judge(action, true, false) == ItemRefusal::NotAlive, "[pvp-act-always]");
        CHECK_MESSAGE(judge(action, true, true) == (action == PlayerAction::Stash ? std::optional(ItemRefusal::NotAllowedHere) : std::nullopt), "[pvp-act-always]");
    }
}

// ---- What a stage's player_actions say (pvp-stage-item-rules declaration 6.3, J4, J5).

TEST_CASE("world: player actions: a stage that lets nothing be dropped or taken: no drop, no pickup, no search; what is carried moves as ever, and the guns fire") {
    // Allowed too: what is asked here is what a stage that lets them does.
    for (const bool allowed : {false, true}) {
        CAPTURE(allowed);
        ItemMatch match(WithPlayerActions(ShippedContent(), "field", {allowed, true}), 0, Stage("field"));
        const K::EntityId player = match.Carrying({Entry("nailer_v2", "primary", 5, 0), Entry("nail_ammo", "pocket_1", 0, 40)});
        *match.World().GetMut<PW::ActiveItem>(player) = PW::ActiveItem::Holding(kPrimary);
        const PW::GameRules& rules = *match.World().Resource<PW::GameRules>();
        const Math::Vec3 before = match.Body(player).feet + Math::Vec3{0.0F, 0.0F, 1.0F};
        const K::EntityId box = match.Lay(*PW::FindItem(rules, "rifle_ammo"), before);
        match.World().Insert(box, PW::Stack{10});
        match.Run(3);
        match.Use(player, box);
        CHECK_MESSAGE((match.World().Get<PW::OnGround>(box) == nullptr) == allowed, "[pvp-act-no-pickup]");
        match.World().Despawn(box);
        const K::EntityId pack = match.Lay(*PW::FindItem(rules, "pack_basic"), before);
        match.Put(*PW::FindItem(rules, "nail_ammo"), pack, 1, 10);
        match.Run(3);
        match.Use(player, pack);
        CHECK_MESSAGE((match.World().Get<PW::Searching>(player)->holder == pack) == allowed, "[pvp-act-no-search]");
        match.PickUp(player, pack);
        CHECK_MESSAGE((match.World().Get<PW::OnGround>(pack) == nullptr) == allowed, "[pvp-act-no-pickup] held");
        const K::EntityId nails = match.InSlot(player, kPocket1);
        CHECK_MESSAGE(!match.Ask(player, Move(nails, player, kPocket1 + 3)).refused, "[pvp-act-no-drop] another slot of the player's");
        const auto dropped = match.Ask(player, Drop(nails)).refused;
        CHECK_MESSAGE(dropped == (allowed ? std::nullopt : std::optional(PW::ItemRefusal::NotAllowedHere)), "[pvp-act-no-drop]");
        CHECK_MESSAGE((match.World().Get<PW::OnGround>(nails) != nullptr) == allowed, "[pvp-act-no-drop] or still in the pocket");
        match.Tap(player, PW::kPressFire);
        CHECK_MESSAGE(match.Rounds(player) == 4U, "[pvp-act-no-drop] the other word is its own");
    }
}

TEST_CASE("world: player actions: a stage that lets no gun fire: no shot and no click, the fists punch, a reload as ever, and an item is dropped") {
    ItemMatch match(WithPlayerActions(ShippedContent(), "field", {true, false}), 0, Stage("field"));
    const K::EntityId player = match.Carrying({Entry("nailer_v2", "primary", 5, 0), Entry("nail_ammo", "pocket_1", 0, 40)});
    *match.World().GetMut<PW::ActiveItem>(player) = PW::ActiveItem::Holding(kPrimary);
    match.Tap(player, PW::kPressFire);
    CHECK_MESSAGE((match.Combat(player).shots == 0U && match.Rounds(player) == 5U), "[pvp-act-no-fire]");
    match.World().GetMut<PW::Magazine>(match.InSlot(player, kPrimary))->rounds = 0;
    match.Tap(player, PW::kPressFire);
    CHECK_MESSAGE(match.Combat(player).lastDryTick == 0U, "[pvp-act-no-fire] nor a click");
    match.Tap(player, PW::kPressReload);
    CHECK_MESSAGE(match.Timing(player).reloadEndTick != 0U, "[pvp-act-no-fire-reloads]");
    CHECK_MESSAGE(!match.Ask(player, Drop(match.InSlot(player, kPrimary))).refused, "[pvp-act-no-fire] the other word is its own");
    match.Run(130);
    match.Tap(player, PW::kPressFire);
    CHECK_MESSAGE(match.Combat(player).shots == 1U, "[pvp-act-no-fire-fists]");
}

// The declaration's J11: a new rule is a row, whoever does the asking stays as it is.
TEST_CASE("world: player actions: in a Match a rule only the test has keeps one item from being dropped and one gun from firing, and nothing else") {
    ItemMatch match;
    Add(match.World(), kNoNails);
    const K::EntityId player = match.Carrying(TwoGuns());
    *match.World().GetMut<PW::ActiveItem>(player) = PW::ActiveItem::Holding(kPrimary);
    const K::EntityId nails = match.InSlot(player, kPocket1);
    const K::EntityId rifle = match.InSlot(player, kPocket1 + 1);
    REQUIRE((nails != 0 && rifle != 0));
    CHECK_MESSAGE(match.Ask(player, Drop(nails)).refused == kFirstReason, "[pvp-act-added-drop] the nails, with the rule's reason");
    CHECK_MESSAGE(match.InSlot(player, kPocket1) == nails, "[pvp-act-added-drop] still in the pocket");
    CHECK_MESSAGE(!match.Ask(player, Move(nails, player, kPocket1 + 2)).refused, "[pvp-act-added-drop] moved they may be");
    CHECK_MESSAGE(!match.Ask(player, Drop(rifle)).refused, "[pvp-act-added-drop] the other rounds");
    CHECK_MESSAGE(match.World().Get<PW::OnGround>(rifle) != nullptr, "[pvp-act-added-drop] on the ground");
    match.Tap(player, PW::kPressFire);
    CHECK_MESSAGE((match.Combat(player).shots == 0U && match.Rounds(player) == 12U), "[pvp-act-added-fire] the nailer does not fire");
    match.World().GetMut<PW::Magazine>(match.InSlot(player, kPrimary))->rounds = 0;
    match.Tap(player, PW::kPressFire);
    CHECK_MESSAGE(match.Combat(player).lastDryTick == 0U, "[pvp-act-added-fire] nor clicks");
    match.Tap(player, PW::kPressReload);
    CHECK_MESSAGE(match.Timing(player).reloadEndTick != 0U, "[pvp-act-added-fire] it reloads");
    *match.World().GetMut<PW::ActiveItem>(player) = PW::ActiveItem::Holding(kSecondary);
    match.Tap(player, PW::kPressFire);
    CHECK_MESSAGE((match.Combat(player).shots > 0U && match.Rounds(player) < 30U), "[pvp-act-added-fire] the other gun fires");
}

// What the players of the shipped safehouse carry is their own there (pvp-save-safehouse-taken declaration, L2).
TEST_CASE("world: player actions: in the shipped safehouse a reload takes its rounds from what is carried, a teammate picks up what is dropped, no gun fires, and a respawn fills none") {
    ItemMatch match(ShippedContent(), SafehouseArena(), Stage("safehouse"));
    const K::EntityId player = match.Carrying({Entry("nailer_v2", "primary", 5, 0), Entry("nail_ammo", "pocket_1", 0, 40)});
    const K::EntityId mate = match.Carrying({}, {6.5F, 0.0F, 5.5F});
    *match.World().GetMut<PW::ActiveItem>(player) = PW::ActiveItem::Holding(kPrimary);
    match.Run(130);
    match.Tap(player, PW::kPressFire);
    CHECK_MESSAGE((match.Combat(player).shots == 0U && match.Rounds(player) == 5U), "[pvp-safe-own] no shot");
    match.Tap(player, PW::kPressReload);
    match.Run(300);
    const std::uint32_t loaded = match.Rounds(player);
    CHECK_MESSAGE(loaded > 5U, "[pvp-safe-own] reloaded: " << loaded);
    const K::EntityId nails = match.InSlot(player, kPocket1);
    REQUIRE(nails != 0);
    CHECK_MESSAGE(match.CountOf(nails) == 45U - loaded, "[pvp-safe-own] as many fewer in the pocket: " << match.CountOf(nails));
    CHECK_MESSAGE(!match.Ask(player, Drop(nails)).refused, "[pvp-safe-own] dropped");
    match.Run(60);
    match.Use(mate, nails);
    CHECK_MESSAGE((match.InSlot(player, kPocket1) == 0 && match.World().Get<PW::ItemIn>(nails) != nullptr && match.World().Get<PW::ItemIn>(nails)->holder == mate),
                  "[pvp-safe-own] the teammate's");
    match.World().GetMut<PW::Magazine>(match.InSlot(player, kPrimary))->rounds = 5;
    const std::uint32_t lives = match.Combat(player).lives;
    match.World().GetMut<PW::PlayerBody>(player)->feet.y = -1000.0F;
    for (int i = 0; i < 1000 && match.Combat(player).lives == lives; ++i) match.Run(1);
    REQUIRE(match.Combat(player).lives == lives + 1);
    CHECK_MESSAGE(match.Rounds(player) == 5U, "[pvp-safe-own] back with what it had: " << match.Rounds(player));
}

TEST_CASE("world: player actions: the fists ask too: before the start, or where a rule keeps every weapon still, no punch") {
    ItemMatch match;
    const K::EntityId player = match.Carrying({});
    const std::uint64_t start = match.World().Resource<PW::MatchInfo>()->startTick;
    match.World().ResourceMut<PW::MatchInfo>()->startTick = TickOf(match.World()) + 1000;
    match.Tap(player, PW::kPressFire);
    CHECK_MESSAGE(match.Combat(player).shots == 0U, "[pvp-act-fists] before the start");
    match.World().ResourceMut<PW::MatchInfo>()->startTick = start;
    match.Tap(player, PW::kPressFire);
    CHECK_MESSAGE(match.Combat(player).shots == 1U, "[pvp-act-fists] then a punch");
    Add(match.World(), {PW::ActionSet({PlayerAction::Fire}), [](const PW::ActionAsked&) { return std::optional(kFirstReason); }});
    match.Run(130);
    match.Tap(player, PW::kPressFire);
    CHECK_MESSAGE(match.Combat(player).shots == 1U, "[pvp-act-fists] a rule");
}

TEST_CASE("world: player actions: out of the pack searched a rule keeps an item once it is revealed; before, no rule's reason tells what it is") {
    ItemMatch match;
    Add(match.World(), kNoNails);
    const K::EntityId player = match.Carrying({});
    const PW::GameRules& rules = *match.World().Resource<PW::GameRules>();
    const K::EntityId pack = match.Lay(*PW::FindItem(rules, "pack_basic"), match.Body(player).feet + Math::Vec3{0.0F, 0.0F, 1.0F});
    const K::EntityId nails = match.Put(*PW::FindItem(rules, "nail_ammo"), pack, 1, 10);
    match.Run(3);
    match.Use(player, pack);
    const auto revealed = [&] { return match.World().Get<PW::Revealed>(player)->Has(pack, nails); };
    REQUIRE(!revealed());
    CHECK_MESSAGE(match.Ask(player, Drop(nails)).refused == ItemRefusal::NotRevealed, "[pvp-act-hidden]");
    for (int i = 0; i < 400 && !revealed(); ++i) match.Run(1);
    REQUIRE(revealed());
    CHECK_MESSAGE(match.Ask(player, Drop(nails)).refused == kFirstReason, "[pvp-act-searched] the rule's reason");
}

TEST_CASE("world: player actions: at a pack on the ground a rule of the search leaves the pickup, and a rule of the pickup the search") {
    static PlayerAction refused = PlayerAction::Search;
    for (const PlayerAction action : {PlayerAction::Search, PlayerAction::PickUp}) {
        CAPTURE(static_cast<int>(action));
        refused = action;
        ItemMatch match;
        Add(match.World(), {PW::kEveryAction, [](const PW::ActionAsked& asked) {
                                return asked.action == refused && Is(asked, "pack_basic") ? std::optional(kFirstReason) : std::nullopt;
                            }});
        const K::EntityId player = match.Carrying({});
        const PW::GameRules& rules = *match.World().Resource<PW::GameRules>();
        const Math::Vec3 before = match.Body(player).feet + Math::Vec3{0.0F, 0.0F, 1.0F};
        const K::EntityId pack = match.Lay(*PW::FindItem(rules, "pack_basic"), before);
        match.Run(3);
        match.Use(player, pack);
        CHECK_MESSAGE((match.World().Get<PW::Searching>(player)->holder == pack) == (action != PlayerAction::Search), "[pvp-act-search] E");
        match.PickUp(player, pack);
        CHECK_MESSAGE((match.World().Get<PW::OnGround>(pack) == nullptr) == (action != PlayerAction::PickUp), "[pvp-act-pickup] E held");
    }
}

TEST_CASE("world: player actions: E at an item on the ground a rule keeps there takes nothing; another item it takes") {
    ItemMatch match;
    Add(match.World(), {PW::ActionSet({PlayerAction::PickUp}),
                        [](const PW::ActionAsked& asked) { return Is(asked, "nail_ammo") ? std::optional(kFirstReason) : std::nullopt; }});
    for (const char* id : {"nail_ammo", "rifle_ammo"}) {
        CAPTURE(id);
        const K::EntityId player = match.Carrying({}, {6.5F, 0.0F, std::string(id) == "nail_ammo" ? 4.0F : 8.0F});
        const K::EntityId box = match.Lay(*PW::FindItem(*match.World().Resource<PW::GameRules>(), id), match.Body(player).feet + Math::Vec3{0.0F, 0.0F, 1.0F});
        match.World().Insert(box, PW::Stack{10});
        match.Run(3);
        match.Use(player, box);
        CHECK_MESSAGE((match.World().Get<PW::OnGround>(box) != nullptr) == (std::string(id) == "nail_ammo"), "[pvp-act-pickup-item]");
    }
}

TEST_CASE("world: player actions: a Client that has the rule too predicts what the Match judges: no round spent and given back, no shot; the other gun as ever") {
    Session session(1, 4, 0, ShippedContent(), {}, 60, std::nullopt, nullptr, Survival(), {}, {{1, TwoGuns()}});
    Add(session.Match(), kNoNails);
    Add(session.Client(0), kNoNails);
    session.Frames(150);
    K::World& match = session.Match();
    const K::EntityId one = PlayerOf(match, 1);
    REQUIRE((one != 0 && PlayerOf(session.Client(0), 1) == one));
    REQUIRE(match.Get<PW::ActiveItem>(one)->slot == kPrimary);
    PW::PlayerInput still = Look(match.Get<PW::PlayerBody>(one)->yaw, -0.3F);
    PW::PlayerInput press = still;
    press.Press(PW::kPressFire, true);
    std::uint32_t fewest = 12;
    std::uint32_t most = 0;
    for (int frame = 0; frame < 90; ++frame) {
        session.Frame({frame % 30 == 0 ? press : still});
        fewest = std::min(fewest, HeldMagazine(session.Client(0), one).rounds);
        most = std::max(most, session.Client(0).Get<PW::PlayerCombat>(one)->shots);
    }
    CHECK_MESSAGE((fewest == 12U && most == 0U), "[pvp-act-predict] the Client never shows a round less nor a shot");
    CHECK_MESSAGE(HeldMagazine(match, one).rounds == 12U, "[pvp-act-predict] nor does the Match");
    PW::PlayerInput select = still;
    select.select = kSecondary;
    session.Frame({select});
    session.Frames(120, {still});
    session.Frame({press});
    session.Frames(60, {still});
    REQUIRE(match.Get<PW::ActiveItem>(one)->slot == kSecondary);
    CHECK_MESSAGE(HeldMagazine(match, one).rounds == 29U, "[pvp-act-predict-other] the other gun fires");
    CHECK_MESSAGE(HeldMagazine(session.Client(0), one).rounds == 29U, "[pvp-act-predict-other] at the Client too");
}
