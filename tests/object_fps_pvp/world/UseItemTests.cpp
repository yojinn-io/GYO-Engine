// Using an item (pvp-effects-round1 declaration 4.5, 8.1 J6 to J12): when a use begins and why it does not, what the
// player can do meanwhile, what it leaves at its end, what ends it for nothing, and that both ends agree.
#include <doctest/doctest.h>

#include "GateSupport.hpp"
#include "ItemTestSupport.hpp"

#include "object_fps_pvp/world/Effects.hpp"
#include "object_fps_pvp/world/Monsters.hpp"
#include "object_fps_pvp/world/Scene.hpp"
#include "object_fps_pvp/world/UseItems.hpp"

#include <algorithm>
#include <functional>
#include <map>
#include <memory>
#include <numbers>
#include <optional>
#include <string>
#include <vector>

using namespace object_fps_pvp::test;
namespace sim = object_fps_pvp::sim;
using PW::ItemRefusal;

namespace {

constexpr auto kStepNanos = static_cast<std::uint64_t>(kStep);
constexpr std::uint32_t kSecondary = kPrimary + 1;
constexpr std::uint32_t kNailPocket = kPocket1;
constexpr std::uint32_t kBandagePocket = kPocket1 + 1;
constexpr std::uint32_t kSyrupPocket = kPocket1 + 2;
constexpr std::uint32_t kFreePocket = kPocket1 + 3;

std::uint64_t Ticks(const double seconds) { return sim::TicksFor(seconds, kStepNanos); }

enum : std::uint16_t { kBleeding, kPoison, kSlow };

// The shipped content and two items: the bandage gives 20 HP back and cures bleeding; the syrup cures the slowness and
// then gives it.
std::shared_ptr<PW::GameContent> Content() {
    auto content = std::make_shared<PW::GameContent>(*ShippedContent());
    content->effects = {{.id = "bleeding", .name = {"effect.bleeding.name", "b"}, .every = sim::EffectBeat{2.0, -1, 1U}, .changes = {}},
                        {.id = "poison", .name = {"effect.poison.name", "p"}, .every = sim::EffectBeat{2.0, -30, std::nullopt}, .changes = {}},
                        {.id = "slow", .name = {"effect.slow.name", "s"}, .every = {}, .changes = sim::EffectChanges{-200}}};
    // The content has a bandage of its own: this one stands in its place.
    const auto put = [&](const sim::ItemDefinition& item) {
        const auto same = std::ranges::find(content->items, item.id, &sim::ItemDefinition::id);
        if (same != content->items.end()) *same = item;
        else content->items.push_back(item);
    };
    sim::ItemDefinition item = content->items[*PW::FindItem(MatchRules(*content), "nail_ammo")];
    item.ammoCaliber.reset();
    item.stack = 5;
    item.id = "bandage";
    item.name = {"item.bandage.name", "bandage"};
    item.take = sim::ItemTake{.seconds = 3.0, .walk = 500, .hp = 20, .gives = {}, .cures = {{"bleeding", kBleeding}}};
    put(item);
    item.id = "syrup";
    item.name = {"item.syrup.name", "syrup"};
    item.take = sim::ItemTake{.seconds = 1.0, .walk = 1000, .hp = std::nullopt, .gives = {{{"slow", kSlow}, 5.0}}, .cures = {{"slow", kSlow}}};
    put(item);
    return content;
}

// What the player of these tests carries: the Nailer in hand with 5 rounds, an AK, nails, two bandages, a syrup, a pack.
const std::vector<PW::CarriedItem>& Kit() {
    static const std::vector<PW::CarriedItem> list = {Entry("nailer_v2", "primary", 5, 0),  Entry("patchwood_ak", "secondary", 30, 0),
                                                      Entry("nail_ammo", "pocket_1", 0, 60), Entry("bandage", "pocket_2", 0, 2),
                                                      Entry("syrup", "pocket_3", 0, 1),      Entry("pack_basic", "backpack", 0, 0)};
    return list;
}

PW::ItemOp UseOf(const K::EntityId item) { return {PW::ItemOpKind::Use, item, 0, 0, 0}; }

struct UseMatch : ItemMatch {
    explicit UseMatch(const std::vector<PW::CarriedItem>& list = Kit(), std::shared_ptr<const PW::GameContent> content = Content(), const std::size_t stage = Stage("training"))
        : ItemMatch(std::move(content), 0, stage) {
        player = Carrying(list);
        Hand() = PW::ActiveItem::Holding(kPrimary);
        bandage = InSlot(player, kBandagePocket);
        syrup = InSlot(player, kSyrupPocket);
        SetHp(50'000);
        Run(2);
    }
    std::uint64_t Now() { return TickOf(World()); }
    void RunTo(const std::uint64_t tick) {
        REQUIRE(Now() <= tick);
        while (Now() < tick) Run(1);
    }
    PW::ActiveItem& Hand() { return *World().GetMut<PW::ActiveItem>(player); }
    const PW::ItemUse& Using() { return *World().Get<PW::ItemUse>(player); }
    void SetHp(const std::uint32_t hp) { World().GetMut<PW::PlayerCombat>(player)->hp = hp; }
    std::uint32_t Hp() { return Combat(player).hp; }
    const std::vector<PW::BodyEffect>& On() { return World().Get<PW::BodyEffects>(player)->list; }
    void Give(const std::uint16_t effect, const std::uint64_t start) { PW::GiveEffect(*World().GetMut<PW::BodyEffects>(player), Combat(player), effect, start, 0); }
    sim::WeaponRules RulesIn(const std::uint32_t slot) {
        const PW::GameRules& rules = *World().Resource<PW::GameRules>();
        return rules.weapons.at(*rules.items[World().Get<PW::Item>(InSlot(player, slot))->definition].weapon).rules;
    }
    PW::ItemUse Begin(const K::EntityId item) {
        const PW::ItemRequestResult result = Ask(player, UseOf(item));
        REQUIRE_MESSAGE(!result.refused, "the premise: it begins, not refused with " << static_cast<int>(*result.refused));
        REQUIRE(Using().Using());
        return Using();
    }
    void Press(const PW::PressKey key) { PlayedMatch::Press(player, key); }

    K::EntityId player = 0;
    K::EntityId bandage = 0;
    K::EntityId syrup = 0;
};

} // namespace

TEST_CASE("world: use: a bandage over its seconds: the weapon down, no shot, no reload; then one used, HP and the cure; then the weapon out") {
    UseMatch match;
    match.Press(PW::kPressReload);
    match.Run(2);
    match.Release(match.player);
    REQUIRE_MESSAGE(match.Timing(match.player).reloadEndTick != 0U, "the premise: it reloads");
    const PW::ItemUse use = match.Begin(match.bandage);
    CHECK_MESSAGE((use.item == match.bandage && use.definition == match.World().Get<PW::Item>(match.bandage)->definition), "[pvp-use-begin]");
    CHECK_MESSAGE(use.endTick == use.startTick + Ticks(3.0), "[pvp-use-begin] over the item's seconds");
    CHECK_MESSAGE(match.Timing(match.player).reloadEndTick == 0U, "[pvp-use-stops-reload]");
    match.Give(kBleeding, use.endTick - 1);
    // Whatever is pressed, and struck in the middle of it.
    match.Press(PW::kPressReload);
    match.Run(2);
    CHECK_MESSAGE(match.Timing(match.player).reloadEndTick == 0U, "[pvp-use-hands] no reload");
    match.Press(PW::kPressFire);
    match.Run(4);
    PW::StruckTo(*match.World().GetMut<PW::PlayerCombat>(match.player), 40'000, match.Now());
    match.RunTo(use.endTick - 1);
    CHECK_MESSAGE(match.Using() == use, "[pvp-use-struck] a blow does not end it");
    CHECK_MESSAGE((match.Combat(match.player).shots == 0U && match.Combat(match.player).lastDryTick == 0U && match.Rounds(match.player) == 5U), "[pvp-use-hands] no shot");
    CHECK_MESSAGE((match.CountOf(match.bandage) == 2U && match.Hp() == 40'000U && match.On().size() == 1U), "[pvp-use-end] nothing before its end");
    match.Run(1);
    CHECK_MESSAGE(match.CountOf(match.bandage) == 1U, "[pvp-use-end] one used");
    CHECK_MESSAGE(match.Hp() == 60'000U, "[pvp-use-end] 20 HP");
    CHECK_MESSAGE(match.On().empty(), "[pvp-use-end] cured");
    CHECK_MESSAGE(match.Using() == PW::ItemUse{}, "[pvp-use-end] over");
    // The weapon is taken out from there: the fire held all along comes once it is out.
    const std::uint64_t out = use.endTick + Ticks(match.RulesIn(kPrimary).drawSeconds);
    CHECK_MESSAGE((match.Hand().slot == kPrimary && match.Hand().target == kPrimary && match.Hand().readyTick == out), "[pvp-use-draw]");
    match.RunTo(out - 1);
    CHECK_MESSAGE(match.Combat(match.player).shots == 0U, "[pvp-use-draw] not before it is out");
    match.Run(1);
    CHECK_MESSAGE(match.Combat(match.player).shots == 1U, "[pvp-use-draw] then");
}

TEST_CASE("world: use: its end: HP no more than the most; HP before a beat of that step; a cure before what is given; the last of a stack goes") {
    {
        UseMatch match;
        match.SetHp(95'000);
        match.RunTo(match.Begin(match.bandage).endTick);
        CHECK_MESSAGE(match.Hp() == 100'000U, "[pvp-use-full]");
    }
    {
        // More than the most (it can come to be less than one has): the HP it would give takes none of it away.
        UseMatch match;
        match.SetHp(105'000);
        match.Give(kBleeding, match.Now());
        const PW::ItemUse use = match.Begin(match.bandage);
        match.RunTo(use.endTick - 1);
        const std::uint32_t before = match.Hp();
        REQUIRE_MESSAGE(before > 100'000U, "the premise: it still has more");
        match.Run(1);
        CHECK_MESSAGE((match.Hp() == before && match.On().empty()), "[pvp-use-full] more than the most stays");
    }
    {
        // 20 left, 30 taken in the very step 20 come back.
        UseMatch match;
        match.SetHp(20'000);
        const PW::ItemUse use = match.Begin(match.bandage);
        match.RunTo(use.endTick - Ticks(2.0));
        match.Give(kPoison, match.Now());
        match.RunTo(use.endTick);
        CHECK_MESSAGE((match.Combat(match.player).life == sim::LifeState::Alive && match.Hp() == 10'000U), "[pvp-use-before-beat]");
    }
    {
        UseMatch match;
        match.Give(kSlow, match.Now());
        const PW::ItemUse use = match.Begin(match.syrup);
        match.RunTo(use.endTick);
        CHECK_MESSAGE((match.On() == std::vector<PW::BodyEffect>{{kSlow, use.endTick, use.endTick + Ticks(5.0)}}), "[pvp-use-cure-first] the new one");
        CHECK_MESSAGE(match.Hp() == 50'000U, "[pvp-use-cure-first] no HP of its own");
        match.Run(3);
        CHECK_MESSAGE((match.InSlot(match.player, kSyrupPocket) == 0U && match.World().Get<PW::Item>(match.syrup) == nullptr), "[pvp-use-last] the stack is gone");
    }
}

TEST_CASE("world: use: the walk meanwhile is the item's share of what the effects leave of it") {
    const auto walked = [](const bool slow, const bool uses) {
        UseMatch match;
        if (slow) match.Give(kSlow, match.Now());
        if (uses) match.Begin(match.bandage);
        else match.Run(3);
        const float from = match.Body(match.player).feet.z;
        PW::PlayerInput input;
        input.present = 1;
        input.forward = 1.0F;
        match.Steer(match.player, input);
        match.Run(32);
        return match.Body(match.player).feet.z - from;
    };
    const float plain = walked(false, false);
    REQUIRE(plain != 0.0F);
    CHECK_MESSAGE(walked(false, true) / plain == doctest::Approx(0.5).epsilon(0.01), "[pvp-use-walk]");
    CHECK_MESSAGE(walked(true, true) / plain == doctest::Approx(0.4).epsilon(0.01), "[pvp-use-walk] 0.8 of it, then half");

    // An item this end does not know changes nothing.
    UseMatch match;
    const PW::StatView view{.rules = *match.World().Resource<PW::GameRules>(), .item = [](K::EntityId) -> const PW::Item* { return nullptr; }};
    const PW::ItemUse unknown{1, 9'999, 1, 2};
    CHECK_MESSAGE(PW::FinalMovement(view, match.player, {}, nullptr, &unknown).movementSpeed == PW::FinalMovement(view, match.player, {}, nullptr, nullptr).movementSpeed,
                  "[pvp-use-unknown]");
}

TEST_CASE("world: use: what ends it early uses up nothing") {
    UseMatch match;
    const PW::ItemUse use = match.Begin(match.bandage);
    const std::uint64_t hide = Ticks(match.RulesIn(kPrimary).hideSeconds);
    const std::uint64_t akDraw = Ticks(match.RulesIn(kSecondary).drawSeconds);
    const std::uint64_t nailerDraw = Ticks(match.RulesIn(kPrimary).drawSeconds);
    match.RunTo(use.startTick + hide + 6);
    // Ended, with nothing done, now and once it would have been over.
    const auto nothing = [&] {
        CHECK_MESSAGE(!match.Using().Using(), "[pvp-use-cancel] over at once");
        match.RunTo(use.endTick + 4);
        CHECK_MESSAGE(match.CountOf(match.bandage) == 2U, "[pvp-use-cancel] none used");
        CHECK_MESSAGE(match.Hp() == 50'000U, "[pvp-use-cancel] no HP");
    };
    // Its hand's weapon was put away already: what comes next is out over its draw from that step.
    const auto select = [&](const std::uint8_t slot) {
        PW::PlayerInput input;
        input.present = 1;
        input.select = slot;
        match.Steer(match.player, input);
        match.Run(1);
        match.Release(match.player);
    };
    SUBCASE("another weapon chosen") {
        select(2);
        CHECK_MESSAGE((match.Hand().slot == kSecondary && match.Hand().readyTick == match.Now() + akDraw), "[pvp-use-cancel-switch] put away since the use began");
        nothing();
    }
    SUBCASE("another weapon chosen in the step it would have been over") {
        match.RunTo(use.endTick - 1);
        select(2);
        REQUIRE(match.Now() == use.endTick);
        nothing();
    }
    SUBCASE("the weapon in hand put in a pocket") {
        REQUIRE(!match.Ask(match.player, Move(match.InSlot(match.player, kPrimary), match.player, kFreePocket)).refused);
        CHECK_MESSAGE(match.Hand().slot == 0U, "[pvp-use-cancel-moved] the fists");
        nothing();
    }
    SUBCASE("another weapon put in the place of the one in hand") {
        // The Nailer goes to a pocket of the pack, the spare one takes its place in one move.
        const K::EntityId pack = match.InSlot(match.player, kBackpack);
        const K::EntityId spare = match.Put(match.World().Get<PW::Item>(match.InSlot(match.player, kPrimary))->definition, pack, 1);
        match.World().Insert(spare, PW::Magazine{3});
        match.World().Insert(spare, PW::WeaponTiming{});
        match.Run(1);
        const std::uint64_t asked = match.Now();
        REQUIRE(!match.Ask(match.player, Move(spare, match.player, kPrimary)).refused);
        REQUIRE(match.InSlot(match.player, kPrimary) == spare);
        CHECK_MESSAGE((match.Hand().slot == kPrimary && match.Hand().readyTick > asked + nailerDraw), "[pvp-use-cancel-replaced] taken out");
        nothing();
    }
    SUBCASE("the bandages dropped") {
        REQUIRE(!match.Ask(match.player, Drop(match.bandage)).refused);
        CHECK_MESSAGE((match.Hand().slot == kPrimary && match.Hand().readyTick > match.Now()), "[pvp-use-cancel-gone] the weapon taken out");
        nothing();
    }
    SUBCASE("the bandages put on others") {
        const K::EntityId pack = match.InSlot(match.player, kBackpack);
        const K::EntityId others = match.Put(use.definition, pack, 1, 1);
        match.Run(1);
        REQUIRE(!match.Ask(match.player, Move(match.bandage, pack, 1)).refused);
        REQUIRE(match.World().Get<PW::Item>(match.bandage) == nullptr);
        CHECK_MESSAGE(!match.Using().Using(), "[pvp-use-cancel-gone] joined to others");
        match.RunTo(use.endTick + 4);
        CHECK_MESSAGE((match.CountOf(others) == 3U && match.Hp() == 50'000U), "[pvp-use-cancel-gone] none used");
    }
    SUBCASE("dead") {
        auto combat = match.World().GetMut<PW::PlayerCombat>(match.player);
        combat->life = sim::LifeState::Dead;
        combat->respawnTick = match.Now() + 6;
        match.Run(1);
        CHECK_MESSAGE(!match.Using().Using(), "[pvp-use-cancel-dead]");
        match.Run(10);
        REQUIRE(match.Combat(match.player).life == sim::LifeState::Alive);
        CHECK_MESSAGE(!match.Using().Using(), "[pvp-use-cancel-dead] respawned");
    }
}

TEST_CASE("world: use: a weapon come into an empty hand ends it, and is taken out at once") {
    UseMatch match({Entry("nailer_v2", "pocket_1", 5, 0), Entry("bandage", "pocket_2", 0, 2)});
    match.Hand() = PW::ActiveItem::Holding(0);
    match.Run(1);
    REQUIRE_MESSAGE(match.Hand() == PW::ActiveItem::Holding(0), "the premise: the fists");
    const PW::ItemUse use = match.Begin(match.bandage);
    match.Run(4);
    const K::EntityId nailer = match.InSlot(match.player, kNailPocket);
    REQUIRE(!match.Ask(match.player, Move(nailer, match.player, kPrimary)).refused);
    CHECK_MESSAGE(!match.Using().Using(), "[pvp-use-cancel-armed]");
    match.RunTo(use.endTick + 4);
    CHECK_MESSAGE((match.Hand().slot == kPrimary && match.CountOf(match.bandage) == 2U && match.Hp() == 50'000U), "[pvp-use-cancel-armed] none used");
}

TEST_CASE("world: use: a shot that meets its player takes HP and does not end it") {
    UseMatch match;
    const float back = std::numbers::pi_v<float>;
    const K::EntityId shooter = match.AddPlayer(match.Body(match.player).feet + Math::Vec3{0.0F, 0.0F, 4.0F}, back);
    match.Run(2);
    // More than the most one shot takes.
    match.SetHp(80'000);
    const PW::ItemUse use = match.Begin(match.bandage);
    match.Tap(shooter, PW::kPressFire, back);
    REQUIRE_MESSAGE((match.World().Get<PW::ShotRecord>(shooter)->target == match.player && match.Hp() < 80'000U && match.Hp() != 0U), "the premise: the shot met the player");
    CHECK_MESSAGE(match.Using() == use, "[pvp-use-struck] by a shot");
    const std::uint32_t left = match.Hp();
    match.RunTo(use.endTick);
    CHECK_MESSAGE((match.Hp() == left + 20'000U && match.CountOf(match.bandage) == 1U), "[pvp-use-struck] used all the same");
}

TEST_CASE("world: use: moving the item in what it carries, or pressing its hand's own number, does not end it") {
    UseMatch match;
    const PW::ItemUse use = match.Begin(match.bandage);
    REQUIRE(!match.Ask(match.player, Move(match.bandage, match.InSlot(match.player, kBackpack), 1)).refused);
    PW::PlayerInput input;
    input.present = 1;
    input.select = 1;
    match.Steer(match.player, input);
    match.Run(3);
    CHECK_MESSAGE(match.Using() == use, "[pvp-use-goes-on]");
    match.RunTo(use.endTick);
    CHECK_MESSAGE((match.CountOf(match.bandage) == 1U && match.Hp() == 70'000U), "[pvp-use-goes-on] used");
}

TEST_CASE("world: use: each reason it does not begin; then no use, and the reload goes on") {
    UseMatch match;
    const K::EntityId player = match.player;
    const auto refused = [&](const K::EntityId item, const ItemRefusal why, const std::string& what) {
        const PW::ItemUse before = match.Using();
        const auto result = match.Ask(player, UseOf(item));
        CHECK_MESSAGE(result.refused == why, "[pvp-use-refused] " << what);
        CHECK_MESSAGE(match.Using() == before, "[pvp-use-refused] none begins: " << what);
    };
    match.World().GetMut<PW::Magazine>(match.InSlot(player, kPrimary))->rounds = 1;
    match.Press(PW::kPressReload);
    match.Run(2);
    match.Release(player);
    const std::uint64_t reload = match.Timing(player).reloadEndTick;
    REQUIRE(reload != 0U);
    refused(match.InSlot(player, kNailPocket), ItemRefusal::UseDoesNothing, "an item not used");
    refused(99'999'999, ItemRefusal::Gone, "no such item");
    refused(match.Lay(match.World().Get<PW::Item>(match.bandage)->definition, match.Body(player).feet), ItemRefusal::OutOfReach, "one on the ground");
    match.SetHp(100'000);
    refused(match.bandage, ItemRefusal::UseDoesNothing, "HP full, and no bleeding");
    REQUIRE(match.Now() < reload);
    CHECK_MESSAGE(match.Timing(player).reloadEndTick == reload, "[pvp-use-refused-reload] it goes on");
    // One it cures is enough, and one that gives is always of use.
    match.Give(kBleeding, match.Now());
    PW::ItemUse use = match.Begin(match.bandage);
    refused(match.syrup, ItemRefusal::HandsBusy, "another in use");
    refused(match.InSlot(player, kNailPocket), ItemRefusal::UseDoesNothing, "an item not used, the hands busy");
    match.RunTo(use.endTick);
    refused(match.syrup, ItemRefusal::HandsBusy, "the weapon being taken out");
    match.RunTo(match.Hand().readyTick);
    match.SetHp(50'000);
    match.Hand() = PW::ActiveItem{kPrimary, kSecondary, match.Now(), 0};
    refused(match.bandage, ItemRefusal::HandsBusy, "the weapon being put away");
    match.Run(static_cast<int>(Ticks(3.0)));
    REQUIRE(match.Hand().Ready(match.Now()));

    // One in a pack lying open before it is not its own.
    const std::uint32_t bandage = match.World().Get<PW::Item>(match.bandage)->definition;
    const PW::GameRules& rules = *match.World().Resource<PW::GameRules>();
    const K::EntityId pack = match.Lay(*PW::FindItem(rules, "pack_basic"), match.Body(player).feet + Math::Vec3{0.0F, 0.0F, 1.0F});
    refused(match.Put(bandage, pack, 1, 1), ItemRefusal::OutOfReach, "one in a pack on the ground");

    match.World().ResourceMut<PW::GameRules>()->tables.playerActions.useItems = false;
    refused(match.bandage, ItemRefusal::NotAllowedHere, "[pvp-use-stage] the stage's rule");
    match.World().ResourceMut<PW::GameRules>()->tables.playerActions.useItems = true;
    const std::uint64_t start = match.World().Resource<PW::MatchInfo>()->startTick;
    match.World().ResourceMut<PW::MatchInfo>()->startTick = match.Now() + 1000;
    refused(match.bandage, ItemRefusal::NotPlaying, "before the start");
    match.World().ResourceMut<PW::MatchInfo>()->startTick = start;
    match.World().GetMut<PW::PlayerCombat>(player)->life = sim::LifeState::Dead;
    match.World().GetMut<PW::PlayerCombat>(player)->respawnTick = match.Now() + 1000;
    refused(match.bandage, ItemRefusal::NotAlive, "dead");

    // A stack another change of this step has emptied.
    const PW::PlayerCombat combat{};
    const PW::ActiveItem hand{};
    const PW::Item item{bandage};
    CHECK_MESSAGE(PW::JudgeUse({.rules = rules, .playing = true, .combat = combat, .maximumHp = 100'000, .effects = {}, .hand = hand, .use = {}, .item = &item, .count = 0}) ==
                      ItemRefusal::Gone,
                  "[pvp-use-refused] none left");
}

TEST_CASE("world: use: where the players wear a copy of the save nothing is used, whatever the stage's rule says") {
    UseMatch match(Kit(), SafehouseEntering(sim::CarriedEntry::Worn, Content()), Stage("safehouse"));
    CHECK_MESSAGE(match.Ask(match.player, UseOf(match.bandage)).refused == ItemRefusal::WornFromSave, "[pvp-use-worn]");
    match.World().ResourceMut<PW::GameRules>()->tables.playerActions.useItems = true;
    CHECK_MESSAGE(match.Ask(match.player, UseOf(match.bandage)).refused == ItemRefusal::WornFromSave, "[pvp-use-worn]");
    CHECK(!match.Using().Using());
}

// J6, J11: a round trip of about 100 ms, one datagram in 20 lost.
TEST_CASE("world: use: a Client's own use, and what it leaves, is the Match's in the end; the other Client poses it as the Match does") {
    std::map<std::uint64_t, std::vector<PW::CarriedItem>> carried;
    for (std::uint64_t user = 1; user <= 2; ++user) carried[user] = Kit();
    Session session(2, 4, 0, Content(), {}, 60, std::nullopt, Content(), Survival(), {}, carried, &WithItemDriver, {},
                    {.lossPer10000 = 500, .fixedDelaySteps = 3});
    session.Frames(150);
    K::World& match = session.Match();
    const K::EntityId one = PlayerOf(match, 1);
    REQUIRE(one != 0);
    REQUIRE(match.Get<PW::ActiveItem>(one)->slot == kPrimary);
    match.GetMut<PW::PlayerCombat>(one)->hp = 50'000;
    const K::EntityId bandage = PW::ItemInSlot(match, one, kBandagePocket);
    REQUIRE(bandage != 0);
    match.ResourceMut<PW::ItemInbox>()->Put(PW::ItemAsked{1, 0, 1, UseOf(bandage)});
    for (int frame = 0; frame < 10 && !match.Get<PW::ItemUse>(one)->Using(); ++frame) session.Frame();
    const PW::ItemUse use = *match.Get<PW::ItemUse>(one);
    REQUIRE(use.Using());
    // It bleeds meanwhile: one beat before the end, which cures it.
    PW::GiveEffect(*match.GetMut<PW::BodyEffects>(one), *match.Get<PW::PlayerCombat>(one), kBleeding, use.startTick, 0);
    // Each end's pose of its weapon in hand, in the middle of it: put away and kept so.
    session.Frames(static_cast<int>(use.startTick + Ticks(1.5) - TickOf(match)));
    const HeldPose there = HeldPoseOf(match, one);
    CHECK_MESSAGE((there.change.usingSince == use.startTick && !there.change.changing), "[pvp-use-pose]");
    for (const std::size_t client : {std::size_t{0}, std::size_t{1}}) {
        CAPTURE(client);
        const HeldPose shown = HeldPoseOf(session.Client(client), one);
        CHECK_MESSAGE((shown.change == there.change && shown.holding == there.holding), "[pvp-use-pose] as the Match's");
        CHECK_MESSAGE(*session.Client(client).Get<PW::ItemUse>(one) == use, "[pvp-use-net]");
    }
    // It ends its own before the Match does: it is ahead.
    bool ahead = false;
    while (TickOf(match) < use.endTick + 90) {
        session.Frame();
        ahead = ahead || (!session.Client(0).Get<PW::ItemUse>(one)->Using() && match.Get<PW::ItemUse>(one)->Using());
    }
    CHECK_MESSAGE(ahead, "[pvp-use-net] and predicts it");
    CHECK_MESSAGE((match.Get<PW::PlayerCombat>(one)->hp == 69'000U && match.Get<PW::Stack>(bandage)->count == 1U), "[pvp-use-net] used");
    K::World& own = session.Client(0);
    CHECK_MESSAGE((*own.Get<PW::ItemUse>(one) == PW::ItemUse{} && own.Get<PW::PlayerCombat>(one)->hp == 69'000U && own.Get<PW::Stack>(bandage)->count == 1U), "[pvp-use-net]");
    CHECK_MESSAGE(*own.Get<PW::ActiveItem>(one) == *match.Get<PW::ActiveItem>(one), "[pvp-use-net] the weapon out");
    CHECK_MESSAGE(*session.Client(1).Get<PW::ItemUse>(one) == PW::ItemUse{}, "[pvp-use-net] the other one too");
    CHECK_MESSAGE((match.Get<PW::BodyEffects>(one)->list.empty() && own.Get<PW::BodyEffects>(one)->list.empty()), "[pvp-use-net] cured");
    // One that gives an effect: the same from the same step.
    const K::EntityId syrup = PW::ItemInSlot(match, one, kSyrupPocket);
    REQUIRE(syrup != 0);
    match.ResourceMut<PW::ItemInbox>()->Put(PW::ItemAsked{1, 0, 2, UseOf(syrup)});
    for (int frame = 0; frame < 10 && !match.Get<PW::ItemUse>(one)->Using(); ++frame) session.Frame();
    REQUIRE(match.Get<PW::ItemUse>(one)->Using());
    session.Frames(static_cast<int>(Ticks(1.0)) + 60);
    REQUIRE(match.Get<PW::BodyEffects>(one)->list.size() == 1U);
    CHECK_MESSAGE(*own.Get<PW::BodyEffects>(one) == *match.Get<PW::BodyEffects>(one), "[pvp-use-net] given");
}

// ---- Q (pvp-effects-round1 declaration 4.6)

namespace {

// After the backpack are two more pockets.
constexpr std::uint32_t kQuick = kBackpack + 3;

// Content's, the player with a second slot of the kind quick after its own; what is used goes in them, in the pockets and in packs.
std::shared_ptr<PW::GameContent> QuickContent() {
    auto content = Content();
    std::vector<sim::EquipmentSlot>& slots = content->characters.kinds[content->characters.player].equipmentSlots;
    REQUIRE((slots.size() == kQuick && slots.back() == sim::EquipmentSlot{"quick", "quick"}));
    slots.push_back({"quick_2", "quick"});
    for (sim::ItemDefinition& item : content->items) {
        if (item.take) item.slots = {"quick", "pocket", "pack"};
    }
    return content;
}

struct QuickMatch : UseMatch {
    explicit QuickMatch(const std::vector<PW::CarriedItem>& list, std::shared_ptr<const PW::GameContent> content = QuickContent()) : UseMatch(list, std::move(content)) {
        bandage = InSlot(player, kQuick);
    }
    // Q for one step.
    void Quick() {
        Press(PW::kPressQuickUse);
        Run(1);
        Release(player);
    }
    // How many of an item the player carries, wherever.
    std::uint32_t Carried(const std::string& id) { return CarriedOf(World(), player, id); }
    static std::uint32_t CarriedOf(K::World& world, const K::EntityId of, const std::string& id) {
        const PW::GameRules& rules = *world.Resource<PW::GameRules>();
        const PW::ItemTree tree = PW::ItemTree::OfPlayer(rules, world, world, world, of);
        std::uint32_t count = 0;
        for (const PW::HeldEntry& entry : tree.Entries()) {
            if (entry.item.definition == *PW::FindItem(rules, id)) count += *entry.count;
        }
        return count;
    }
};

} // namespace

TEST_CASE("world: quick: Q uses the item in the first quick slot; Q again ends it for nothing") {
    QuickMatch match({Entry("nailer_v2", "primary", 1, 0), Entry("nail_ammo", "pocket_1", 0, 60), Entry("bandage", "quick", 0, 2), Entry("syrup", "quick_2", 0, 1)});
    match.Press(PW::kPressReload);
    match.Run(2);
    match.Release(match.player);
    REQUIRE_MESSAGE(match.Timing(match.player).reloadEndTick != 0U, "the premise: it reloads");
    match.Quick();
    const PW::ItemUse use = match.Using();
    CHECK_MESSAGE((use.item == match.bandage && use.startTick == match.Now() && use.endTick == use.startTick + Ticks(3.0)), "[pvp-quick-first]");
    CHECK_MESSAGE(match.Timing(match.player).reloadEndTick == 0U, "[pvp-quick-first] the reload stops");
    match.Run(6);
    CHECK_MESSAGE(match.Using() == use, "[pvp-quick-first] one press");
    match.Quick();
    CHECK_MESSAGE(!match.Using().Using(), "[pvp-quick-again] ends it");
    CHECK_MESSAGE(match.Hand().readyTick == match.Now() + Ticks(match.RulesIn(kPrimary).drawSeconds), "[pvp-quick-again] the weapon taken out");
    match.Quick();
    CHECK_MESSAGE(!match.Using().Using(), "[pvp-quick-busy] not while it is taken out");
    match.RunTo(use.endTick + 4);
    CHECK_MESSAGE((match.CountOf(match.bandage) == 2U && match.Hp() == 50'000U), "[pvp-quick-again] none used");

    // One begun by a request ends the same.
    match.Begin(match.InSlot(match.player, kQuick + 1));
    match.Quick();
    CHECK_MESSAGE((!match.Using().Using() && match.Carried("syrup") == 1U), "[pvp-quick-again] whichever it is");
    match.RunTo(match.Hand().readyTick);
    // In the very step it is over: over, and no other begun.
    match.Quick();
    const std::uint64_t end = match.Using().endTick;
    match.RunTo(end - 1);
    match.Quick();
    CHECK_MESSAGE((match.Now() == end && match.CountOf(match.bandage) == 1U && match.Hp() == 70'000U && !match.Using().Using()), "[pvp-quick-over]");
}

TEST_CASE("world: quick: Q does nothing with no quick slot, nothing in it, or an item of no use now") {
    const auto nothing = [](UseMatch& match, const std::string& what) {
        const PW::ActiveItem hand = match.Hand();
        match.Press(PW::kPressQuickUse);
        match.Run(1);
        match.Release(match.player);
        CHECK_MESSAGE((!match.Using().Using() && match.Hand() == hand), "[pvp-quick-none] " << what);
    };
    UseMatch without;
    nothing(without, "no such slot");
    // The second quick slot is not Q's.
    QuickMatch empty({Entry("nailer_v2", "primary", 5, 0), Entry("bandage", "quick_2", 0, 2)});
    nothing(empty, "nothing in it");
    QuickMatch full({Entry("nailer_v2", "primary", 5, 0), Entry("bandage", "quick", 0, 2)});
    full.SetHp(100'000);
    nothing(full, "HP full");
}

TEST_CASE("world: quick: without Q nothing is begun, not even with the item of the very first id") {
    QuickMatch match({Entry("nailer_v2", "primary", 5, 0), Entry("bandage", "quick", 0, 2)});
    // A Match counts its ids from 1, so an item can have that one: "no press" must be no item at all, not some id. It
    // is in another's pocket: a System reads only the items that are in something.
    const K::EntityId other = match.Carrying({}, {6.5F, 0.0F, 8.0F});
    const std::uint32_t bandage = match.World().Get<PW::Item>(match.bandage)->definition;
    match.World().Insert(1, PW::Item{bandage});
    match.World().Insert(1, PW::ItemIn{other, kPocket1});
    match.World().Insert(1, PW::Stack{2});
    const PW::ActiveItem hand = match.Hand();
    // Each step is looked at: a use of what the player does not carry would be over by the next one.
    for (int step = 0; step < 3; ++step) {
        match.Run(1);
        CHECK_MESSAGE((!match.Using().Using() && match.Hand() == hand), "[pvp-quick-unpressed] step " << step);
    }
    REQUIRE_MESSAGE((match.InSlot(other, kPocket1) == 1U && match.CountOf(1) == 2U), "the premise: it is there");
    match.Quick();
    CHECK_MESSAGE(match.Using().item == match.bandage, "[pvp-quick-unpressed] the premise: it could have been begun");
}

TEST_CASE("world: quick: the last of the stack used up, the next of the same comes: the pockets', then the pack's, in slot order; no more, none") {
    QuickMatch match({Entry("nailer_v2", "primary", 5, 0), Entry("pack_basic", "backpack", 0, 0), Entry("bandage", "quick", 0, 1), Entry("syrup", "pocket_1", 0, 1),
                      Entry("bandage", "pocket_3", 0, 1), Entry("bandage", "pocket_4", 0, 1)});
    const K::EntityId pack = match.InSlot(match.player, kBackpack);
    const std::uint32_t bandages = match.World().Get<PW::Item>(match.bandage)->definition;
    const K::EntityId packed = match.Put(bandages, pack, 1, 1);
    const std::vector<K::EntityId> next{match.InSlot(match.player, kPocket1 + 2), match.InSlot(match.player, kPocket1 + 3), packed};
    match.Run(1);
    std::uint32_t carried = match.Carried("bandage");
    REQUIRE(carried == 4U);
    const auto useUp = [&] {
        match.SetHp(10'000);
        match.RunTo(std::max(match.Now(), match.Hand().readyTick));
        match.Quick();
        REQUIRE(match.Using().Using());
        match.RunTo(match.Using().endTick);
        CHECK_MESSAGE(match.Carried("bandage") == --carried, "[pvp-quick-refill] one less");
    };
    for (const K::EntityId stack : next) {
        useUp();
        CHECK_MESSAGE(match.InSlot(match.player, kQuick) == stack, "[pvp-quick-refill] in the order, in that step");
    }
    useUp();
    match.Run(3);
    CHECK_MESSAGE((match.InSlot(match.player, kQuick) == 0U && match.Carried("bandage") == 0U), "[pvp-quick-refill] none left");
    CHECK_MESSAGE(match.InSlot(match.player, kPocket1) != 0U, "[pvp-quick-refill] another item is no next");
}

TEST_CASE("world: quick: only the quick slot's own stack used up is followed, and what the player puts there itself stays") {
    const std::vector<PW::CarriedItem> list{Entry("nailer_v2", "primary", 5, 0), Entry("bandage", "quick", 0, 1), Entry("bandage", "pocket_1", 0, 2), Entry("syrup", "pocket_2", 0, 1),
                                            Entry("syrup", "pocket_3", 0, 1)};
    const auto put = [](QuickMatch& match, const PW::ItemOp& op) { match.World().ResourceMut<PW::ItemInbox>()->Put(PW::ItemAsked{match.World().Get<PW::Owner>(match.player)->userId, 0, ++match.number, op}); };
    SUBCASE("moved away") {
        QuickMatch match(list);
        REQUIRE(!match.Ask(match.player, Move(match.bandage, match.player, kFreePocket)).refused);
        CHECK_MESSAGE((match.InSlot(match.player, kQuick) == 0U && match.Carried("bandage") == 3U), "[pvp-quick-kept]");
    }
    SUBCASE("dropped") {
        QuickMatch match(list);
        REQUIRE(!match.Ask(match.player, Drop(match.bandage)).refused);
        CHECK_MESSAGE((match.InSlot(match.player, kQuick) == 0U && match.Carried("bandage") == 2U), "[pvp-quick-kept]");
    }
    SUBCASE("joined to others") {
        QuickMatch match(list);
        REQUIRE(!match.Ask(match.player, Move(match.bandage, match.player, kPocket1)).refused);
        CHECK_MESSAGE((match.InSlot(match.player, kQuick) == 0U && match.Carried("bandage") == 3U), "[pvp-quick-kept]");
    }
    SUBCASE("a stack elsewhere used up") {
        QuickMatch match(list);
        REQUIRE(!match.Ask(match.player, Move(match.bandage, match.player, kFreePocket)).refused);
        const K::EntityId other = match.InSlot(match.player, kPocket1 + 2);
        match.RunTo(match.Begin(match.InSlot(match.player, kPocket1 + 1)).endTick);
        match.Run(3);
        REQUIRE(match.Carried("syrup") == 1U);
        CHECK_MESSAGE(match.InSlot(match.player, kQuick) == 0U, "[pvp-quick-kept]");
        CHECK_MESSAGE((match.InSlot(match.player, kPocket1 + 1) == 0U && match.InSlot(match.player, kPocket1 + 2) == other), "[pvp-quick-kept] a pocket is not filled");
    }
    SUBCASE("another put there in the same step") {
        QuickMatch match(list);
        match.Quick();
        match.RunTo(match.Using().endTick - 1);
        const K::EntityId syrup = match.InSlot(match.player, kPocket1 + 1);
        const K::EntityId next = match.InSlot(match.player, kPocket1);
        put(match, Move(syrup, match.player, kQuick));
        match.Run(1);
        REQUIRE(match.Carried("bandage") == 2U);
        CHECK_MESSAGE(match.InSlot(match.player, kQuick) == syrup, "[pvp-quick-kept]");
        // Filled before the player's own move, the slot would end the same, but the next stack would have been moved.
        CHECK_MESSAGE(match.InSlot(match.player, kPocket1) == next, "[pvp-quick-kept] the next stays where it was");
    }
}

TEST_CASE("world: quick: a player that dies as its last is used up gets no other: what it carried is its corpse's") {
    QuickMatch match({Entry("nailer_v2", "primary", 5, 0), Entry("bandage", "quick", 0, 1), Entry("bandage", "pocket_1", 0, 2)});
    const K::EntityId next = match.InSlot(match.player, kPocket1);
    match.SetHp(5'000);
    match.Quick();
    const std::uint64_t end = match.Using().endTick;
    // 20 HP come back, 30 go in the same step.
    match.RunTo(end - Ticks(2.0));
    match.Give(kPoison, match.Now());
    match.RunTo(end);
    REQUIRE_MESSAGE((match.Combat(match.player).life != sim::LifeState::Alive && match.World().Get<PW::Item>(match.bandage) == nullptr), "the premise: used up, and dead");
    CHECK_MESSAGE(match.InSlot(match.player, kQuick) == 0U, "[pvp-quick-dead]");
    const PW::ItemIn* in = match.World().Get<PW::ItemIn>(next);
    CHECK_MESSAGE((in != nullptr && in->slot == kPocket1), "[pvp-quick-dead] where it was, the corpse's or its own");
}

// J15: a press the Match never has in time.
TEST_CASE("world: quick: a Q the Match does not get begins nothing there; the Client's own use goes back, the item kept") {
    Session session(1, 4, 0, QuickContent(), {}, 60, std::nullopt, QuickContent(), Survival(), {},
                    {{1, {Entry("nailer_v2", "primary", 5, 0), Entry("bandage", "quick", 0, 2)}}}, &WithItemDriver, {}, {.fixedDelaySteps = 3});
    PW::PlayerInput input;
    input.present = 1;
    session.Frames(150, {input});
    K::World& match = session.Match();
    K::World& own = session.Client(0);
    const K::EntityId one = PlayerOf(match, 1);
    match.GetMut<PW::PlayerCombat>(one)->hp = 50'000;
    session.Frames(30, {input});
    // The link stands still from the press on, for longer than the Client is ahead.
    PW::PlayerInput press = input;
    press.Press(PW::kPressQuickUse, true);
    bool began = false;
    for (int frame = 0; frame < 25; ++frame) {
        const auto target = static_cast<std::uint32_t>(TickOf(own) + 1);
        N::LocalInput<PW::PlayerInput>(own)->Set(target, frame == 0 ? press : input, N::ViewTime{target, 0});
        REQUIRE(static_cast<bool>(session.match->RunFrame()));
        REQUIRE(static_cast<bool>(session.clients[0]->RunFrame()));
        *session.clock += Ms(16);
        began = began || own.Get<PW::ItemUse>(one)->Using();
        CHECK_FALSE_MESSAGE(match.Get<PW::ItemUse>(one)->Using(), "[pvp-quick-lost]");
    }
    REQUIRE_MESSAGE(began, "the premise: the Client begins it at once");
    for (int frame = 0; frame < 120; ++frame) {
        session.Frame({input});
        CHECK_FALSE_MESSAGE(match.Get<PW::ItemUse>(one)->Using(), "[pvp-quick-lost]");
    }
    CHECK_MESSAGE(!own.Get<PW::ItemUse>(one)->Using(), "[pvp-quick-lost] goes back");
    CHECK_MESSAGE((QuickMatch::CarriedOf(own, one, "bandage") == 2U && own.Get<PW::PlayerCombat>(one)->hp == 50'000U), "[pvp-quick-lost] the item kept");
    CHECK_MESSAGE(*own.Get<PW::ActiveItem>(one) == *match.Get<PW::ActiveItem>(one), "[pvp-quick-lost] the weapon as the Match's");
}

// J15: the fists are out in 0.1 s, sooner than the next stack comes over 160 ms there and back.
TEST_CASE("world: quick: empty-handed, Q again right after the last was used up: both ends agree in the end, one used a time") {
    Session session(1, 4, 0, QuickContent(), {}, 60, std::nullopt, QuickContent(), Survival(), {},
                    {{1, {Entry("bandage", "quick", 0, 1), Entry("bandage", "pocket_2", 0, 3)}}}, &WithItemDriver, {}, {.fixedDelaySteps = 5});
    PW::PlayerInput input;
    input.present = 1;
    session.Frames(150, {input});
    K::World& match = session.Match();
    K::World& own = session.Client(0);
    const K::EntityId one = PlayerOf(match, 1);
    match.GetMut<PW::PlayerCombat>(one)->hp = 20'000;
    session.Frames(30, {input});
    PW::PlayerInput press = input;
    press.Press(PW::kPressQuickUse, true);
    session.Frame({press});
    REQUIRE(own.Get<PW::ItemUse>(one)->Using());
    const K::EntityId next = PW::ItemInSlot(match, one, kPocket1 + 1);
    const auto until = [&](const auto& done) {
        for (int frame = 0; frame < 300 && !done(); ++frame) session.Frame({input});
        REQUIRE(done());
    };
    until([&] { return !own.Get<PW::ItemUse>(one)->Using(); });
    until([&] { return own.Get<PW::ActiveItem>(one)->Ready(TickOf(own) + 1); });
    session.Frame({press});
    const std::uint64_t pressed = TickOf(own);
    CHECK_MESSAGE(!own.Get<PW::ItemUse>(one)->Using(), "[pvp-quick-early] its own stack is at 0 still");
    // The Match had the next already: it begins at the press, and the Client, told of it, from there too.
    until([&] { return match.Get<PW::ItemUse>(one)->Using() && own.Get<PW::ItemUse>(one)->Using(); });
    session.Frames(30, {input});
    for (K::World* end : {&match, &own}) {
        CHECK_MESSAGE((end->Get<PW::ItemUse>(one)->startTick == pressed && end->Get<PW::ItemUse>(one)->item == next), "[pvp-quick-early] of the next stack");
    }
    session.Frames(static_cast<int>(Ticks(3.0)) + 60, {input});
    for (K::World* end : {&match, &own}) {
        CHECK_MESSAGE(!end->Get<PW::ItemUse>(one)->Using(), "[pvp-quick-early]");
        CHECK_MESSAGE((QuickMatch::CarriedOf(*end, one, "bandage") == 2U && end->Get<PW::PlayerCombat>(one)->hp == 60'000U), "[pvp-quick-early] two used, for 40 HP");
        CHECK_MESSAGE(PW::ItemInSlot(*end, one, kQuick) != 0U, "[pvp-quick-early] the next in the slot");
    }
    CHECK_MESSAGE(*own.Get<PW::ActiveItem>(one) == *match.Get<PW::ActiveItem>(one), "[pvp-quick-early]");
}

// What the HUD's picture of the item reads (pvp-effects-screen declaration 3.1): the same answer JudgeUse gives.
TEST_CASE("world: use: what it would do now: HP back while some is gone, a cure while there is one to cure, what it gives always") {
    const auto content = Content();
    const sim::ItemTake& bandage = *content->items[*PW::FindItem(MatchRules(*content), "bandage")].take;
    const sim::ItemTake& syrup = *content->items[*PW::FindItem(MatchRules(*content), "syrup")].take;
    PW::BodyEffects bleeding;
    PW::GiveEffect(bleeding, PW::PlayerCombat{.life = sim::LifeState::Alive}, kBleeding, 1, 0);
    REQUIRE(bleeding.list.size() == 1U);
    CHECK_MESSAGE(PW::WhatTakeDoes(bandage, 100'000, 100'000, {}) == PW::TakeDoes{}, "[pvp-take-does]");
    CHECK_FALSE(PW::TakeDoes{}.Any());
    CHECK_MESSAGE(PW::WhatTakeDoes(bandage, 99'999, 100'000, {}) == PW::TakeDoes{.heals = true}, "[pvp-take-does]");
    CHECK_MESSAGE(PW::WhatTakeDoes(bandage, 100'000, 100'000, bleeding) == PW::TakeDoes{.cures = true}, "[pvp-take-does] whole, and bleeding");
    CHECK_MESSAGE(PW::WhatTakeDoes(syrup, 100'000, 100'000, {}) == PW::TakeDoes{.gives = true}, "[pvp-take-does]");
}

// The game as it ships, no name of an attack or a distance here: what the monster gives, what the item does and how much
// are the files'.
TEST_CASE("world: use: the shipped game: the training ground's monster strikes, one bleeds; Q stops it and gives HP back, for one bandage") {
    PlayedMatch match(ContentAsShipped(), Survival());
    K::World& world = match.World();
    const PW::GameRules& rules = *world.Resource<PW::GameRules>();
    const K::EntityId player = match.AddPlayer({13.0F, 0.0F, 10.0F}, 0.0F, {Entry("bandage", "quick", 0, 2)});
    const auto bleeds = [&] {
        return std::ranges::any_of(world.Get<PW::BodyEffects>(player)->list, [&](const PW::BodyEffect& on) { return rules.effects[on.effect].id == "bleeding"; });
    };
    for (std::uint64_t step = 0; step < Ticks(10.0) && !bleeds(); ++step) match.Run(1);
    REQUIRE_MESSAGE(bleeds(), "[pvp-shipped-bleeds] struck: " << match.Combat(player).hp);
    // No second blow: with its point, which would bring another at once.
    const K::EntityId point = PW::SceneEntity(701);
    world.Despawn(world.Get<PW::MonsterSlot>(point)->monster);
    world.Despawn(point);
    const std::uint32_t struck = match.Combat(player).hp;
    match.Run(static_cast<int>(Ticks(2.5)));
    CHECK_MESSAGE(match.Combat(player).hp < struck, "[pvp-shipped-bleeds] it costs HP: " << match.Combat(player).hp);
    const sim::ItemTake& take = *rules.items[*PW::FindItem(rules, "bandage")].take;
    REQUIRE(take.hp.has_value());
    // Low, so that what the file gives back (its author's to say) is seen up to the most HP there is.
    world.GetMut<PW::PlayerCombat>(player)->hp = 10'000;
    match.Press(player, PW::kPressQuickUse);
    match.Run(1);
    match.Release(player);
    const PW::ItemUse use = *world.Get<PW::ItemUse>(player);
    REQUIRE_MESSAGE(use.Using(), "[pvp-shipped-bandage] Q begins it");
    CHECK_MESSAGE(use.endTick - use.startTick == Ticks(take.seconds), "[pvp-shipped-bandage]");
    while (TickOf(world) + 1 < use.endTick) match.Run(1);
    const std::uint32_t before = match.Combat(player).hp;
    CHECK_MESSAGE(bleeds(), "[pvp-shipped-bandage] until its end");
    match.Run(2);
    CHECK_MESSAGE(!bleeds(), "[pvp-shipped-bandage] cured");
    // A last beat of the bleeding may come in those steps.
    const std::uint32_t gained = match.Combat(player).hp - before;
    const std::uint32_t given = std::min(*take.hp * 1000, rules.characters.Player().stats.maximumHp - before);
    CHECK_MESSAGE((gained <= given && gained + 1000 >= given), "[pvp-shipped-bandage] HP back: " << gained);
    const K::EntityId left = PW::ItemInSlot(world, player, PW::QuickSlot(rules));
    REQUIRE(left != 0U);
    CHECK_MESSAGE(world.Get<PW::Stack>(left)->count == 1U, "[pvp-shipped-bandage] one used");
}
