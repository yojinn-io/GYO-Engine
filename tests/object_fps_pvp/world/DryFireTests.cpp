// The trigger pulled on an empty magazine (sound-fill declaration 2.1): UseWeapons writes PlayerCombat::lastDryTick
// when a press would have fired but the magazine is empty -- once a press, an automatic weapon held too -- and moves
// nothing else; not while reloading, changing weapons, dead or before the cooldown; a respawn keeps it; a Client
// predicts its own and the other Client sees it.
#include <doctest/doctest.h>

#include "WorldTestSupport.hpp"

#include <map>
#include <optional>
#include <vector>

using namespace object_fps_pvp::test;
namespace sim = object_fps_pvp::sim;

namespace {

using List = std::vector<PW::CarriedItem>;

// The Nailer in slot 1 (in hand) with the rounds given, the AK in slot 2 with its own, a stack of each one's rounds.
List Loaded(const std::uint32_t nailer, const std::uint32_t ak) {
    return {{"nailer_v2", "primary", nailer, 0}, {"patchwood_ak", "secondary", ak, 0}, {"nail_ammo", "pocket_1", 0, 60}, {"rifle_ammo", "pocket_2", 0, 60}};
}

std::uint64_t Ticks(const double seconds) { return sim::TicksFor(seconds, static_cast<std::uint64_t>(kStep)); }

sim::WeaponRules RulesOf(const std::string& item) {
    const PW::GameContent& content = *ShippedContent();
    for (const sim::ItemDefinition& definition : content.items) {
        if (definition.id == item) return content.weapons.at(*definition.weapon).rules;
    }
    FAIL("no item " << item);
    return content.weapons.front().rules;
}

PW::PlayerInput Input() {
    PW::PlayerInput input;
    input.present = 1;
    return input;
}
PW::PlayerInput Pressing(const PW::PressKey key) {
    PW::PlayerInput input = Input();
    input.Press(key, true);
    return input;
}

struct DryMatch : PlayedMatch {
    DryMatch() : PlayedMatch(ShippedContent(), Survival()) {}
    std::uint64_t Now() { return TickOf(World()); }
    void RunTo(const std::uint64_t tick) {
        while (Now() < tick) Run(1);
    }
    const PW::PlayerCombat& Combat(const K::EntityId id) { return *World().Get<PW::PlayerCombat>(id); }
    std::uint32_t Rounds(const K::EntityId id, const std::uint32_t slot) {
        const K::EntityId item = PW::ItemInSlot(World(), id, slot);
        REQUIRE(item != 0);
        return World().Get<PW::Magazine>(item)->rounds;
    }
    const PW::WeaponTiming& Timing(const K::EntityId id, const std::uint32_t slot) {
        return *World().Get<PW::WeaponTiming>(PW::ItemInSlot(World(), id, slot));
    }
    // One step with this input, then nothing pressed.
    void Once(const K::EntityId id, const PW::PlayerInput& input) {
        Steer(id, input);
        Run(1);
        Steer(id, Input());
    }
};

} // namespace

TEST_CASE("world: dry fire: a press on an empty magazine clicks at its step and moves nothing else; a loaded one fires") {
    DryMatch match;
    const K::EntityId a = match.AddPlayer({5, 0, 3}, 0.0F, Loaded(0, 30));
    match.Run(2);
    const PW::PlayerCombat before = match.Combat(a);
    const PW::ShotRecord shot = *match.World().Get<PW::ShotRecord>(a);
    const PW::WeaponTiming timing = match.Timing(a, 1);
    match.Once(a, Pressing(PW::kPressFire));
    const std::uint64_t pulled = match.Now();
    CHECK_MESSAGE(match.Combat(a).lastDryTick == pulled, "[dry-click] the step of the press");
    CHECK_MESSAGE(match.Combat(a).shots == before.shots, "[dry-no-shot]");
    CHECK_MESSAGE(match.Combat(a).lastShotTick == before.lastShotTick, "[dry-no-shot]");
    CHECK_MESSAGE(*match.World().Get<PW::ShotRecord>(a) == shot, "[dry-no-shot] no judgement");
    CHECK_MESSAGE(match.Rounds(a, 1) == 0U, "[dry-no-shot] the magazine stays empty");
    CHECK_MESSAGE(match.Timing(a, 1) == timing, "[dry-no-cooldown] the cooldown does not start");
    // Nothing pressed: no more clicks.
    match.Run(10);
    CHECK(match.Combat(a).lastDryTick == pulled);
    // A second press clicks again.
    match.Once(a, Pressing(PW::kPressFire));
    CHECK(match.Combat(a).lastDryTick == match.Now());
    // A loaded weapon fires and does not click: the AK, once it is out.
    const std::uint64_t clicked = match.Combat(a).lastDryTick;
    PW::PlayerInput select = Input();
    select.select = 2;
    match.Once(a, select);
    match.RunTo(match.World().Get<PW::ActiveItem>(a)->since + Ticks(RulesOf("nailer_v2").hideSeconds) + Ticks(RulesOf("patchwood_ak").drawSeconds));
    REQUIRE(match.World().Get<PW::ActiveItem>(a)->slot == 2U);
    match.Once(a, Pressing(PW::kPressFire));
    CHECK_MESSAGE(match.Combat(a).shots == before.shots + 1, "[dry-loaded-fires]");
    CHECK_MESSAGE(match.Combat(a).lastDryTick == clicked, "[dry-loaded-fires] no click");
}

TEST_CASE("world: dry fire: an automatic weapon held on an empty magazine clicks once for the press") {
    DryMatch match;
    const K::EntityId a = match.AddPlayer({5, 0, 3}, 0.0F, Loaded(12, 0));
    match.Run(2);
    PW::PlayerInput select = Input();
    select.select = 2;
    match.Once(a, select);
    match.RunTo(match.World().Get<PW::ActiveItem>(a)->since + Ticks(RulesOf("nailer_v2").hideSeconds) + Ticks(RulesOf("patchwood_ak").drawSeconds));
    REQUIRE(match.World().Get<PW::ActiveItem>(a)->slot == 2U);
    REQUIRE(RulesOf("patchwood_ak").automatic);
    PW::PlayerInput press = Pressing(PW::kPressFire);
    press.Hold(PW::kHoldFire, true);
    match.Steer(a, press);
    match.Run(1);
    const std::uint64_t pulled = match.Now();
    CHECK(match.Combat(a).lastDryTick == pulled);
    PW::PlayerInput held = Input();
    held.Hold(PW::kHoldFire, true);
    match.Steer(a, held);
    match.Run(static_cast<int>(Ticks(1.0)));
    CHECK_MESSAGE(match.Combat(a).lastDryTick == pulled, "[dry-auto-once] held, no more clicks");
    CHECK(match.Combat(a).shots == 0U);
}

TEST_CASE("world: dry fire: no click while reloading, changing weapons, dead, or before the cooldown; a respawn keeps the last") {
    SUBCASE("reloading") {
        DryMatch match;
        const K::EntityId a = match.AddPlayer({5, 0, 3}, 0.0F, Loaded(0, 30));
        match.Run(2);
        match.Once(a, Pressing(PW::kPressReload));
        REQUIRE(match.Timing(a, 1).reloadEndTick != 0U);
        match.Once(a, Pressing(PW::kPressFire));
        CHECK_MESSAGE(match.Combat(a).lastDryTick == 0U, "[dry-not-reloading]");
    }
    SUBCASE("changing weapons") {
        DryMatch match;
        const K::EntityId a = match.AddPlayer({5, 0, 3}, 0.0F, Loaded(0, 0));
        match.Run(2);
        PW::PlayerInput select = Input();
        select.select = 2;
        match.Once(a, select);
        REQUIRE(match.World().Get<PW::ActiveItem>(a)->target == 2U);
        match.Once(a, Pressing(PW::kPressFire));
        CHECK_MESSAGE(match.Combat(a).lastDryTick == 0U, "[dry-not-changing] putting away");
        match.RunTo(match.World().Get<PW::ActiveItem>(a)->since + Ticks(RulesOf("nailer_v2").hideSeconds) + 1);
        REQUIRE(match.World().Get<PW::ActiveItem>(a)->slot == 2U);
        REQUIRE_FALSE(match.World().Get<PW::ActiveItem>(a)->Ready(match.Now() + 1));
        match.Once(a, Pressing(PW::kPressFire));
        CHECK_MESSAGE(match.Combat(a).lastDryTick == 0U, "[dry-not-changing] taking out");
    }
    SUBCASE("dead, and the respawn") {
        DryMatch match;
        const K::EntityId a = match.AddPlayer({5, 0, 3}, 0.0F, Loaded(0, 30));
        match.Run(2);
        match.Once(a, Pressing(PW::kPressFire));
        const std::uint64_t pulled = match.Now();
        REQUIRE(match.Combat(a).lastDryTick == pulled);
        PW::PlayerCombat& combat = *match.World().GetMut<PW::PlayerCombat>(a);
        combat.hp = 0;
        combat.life = sim::LifeState::Dead;
        combat.respawnTick = match.Now() + 6;
        match.Once(a, Pressing(PW::kPressFire));
        CHECK_MESSAGE(match.Combat(a).lastDryTick == pulled, "[dry-not-dead]");
        match.Run(10);
        REQUIRE(match.Combat(a).life == sim::LifeState::Alive);
        REQUIRE(match.Combat(a).lives == 2U);
        CHECK_MESSAGE(match.Combat(a).lastDryTick == pulled, "[dry-respawn-keeps]");
    }
    SUBCASE("before the cooldown") {
        DryMatch match;
        const K::EntityId a = match.AddPlayer({5, 0, 3}, 0.0F, Loaded(1, 30));
        match.Run(2);
        match.Once(a, Pressing(PW::kPressFire));
        REQUIRE(match.Rounds(a, 1) == 0U);
        const std::uint64_t next = match.Timing(a, 1).nextShotTick;
        REQUIRE(next > match.Now() + 1);
        match.Once(a, Pressing(PW::kPressFire));
        CHECK_MESSAGE(match.Combat(a).lastDryTick == 0U, "[dry-after-cooldown] the last round's cooldown");
        match.RunTo(next);
        match.Once(a, Pressing(PW::kPressFire));
        CHECK_MESSAGE(match.Combat(a).lastDryTick == match.Now(), "[dry-after-cooldown] then a click");
    }
}

TEST_CASE("world: dry fire: a Client predicts its own click before the Match has it, as the Match has it; the other Client sees it") {
    std::map<std::uint64_t, List> carried;
    for (std::uint64_t user = 1; user <= 2; ++user) carried[user] = Loaded(0, 0);
    Session session(2, 4, 0, ShippedContent(), {}, 60, std::nullopt, nullptr, Survival(), {}, carried);
    session.Frames(90);
    K::World& match = session.Match();
    const K::EntityId one = PlayerOf(match, 1);
    REQUIRE(one != 0);
    const float yaw = match.Get<PW::PlayerBody>(one)->yaw;
    PW::PlayerInput press = Pressing(PW::kPressFire);
    press.yaw = yaw;
    PW::PlayerInput still = Input();
    still.yaw = yaw;
    session.Frame({press});
    // Before the Match has the press (the Match runs first in a frame, and the press reaches it over the link
    // later), the own Client has predicted its click.
    REQUIRE(match.Get<PW::PlayerCombat>(one)->lastDryTick == 0U);
    CHECK_MESSAGE(session.Client(0).Get<PW::PlayerCombat>(one)->lastDryTick != 0U, "[dry-predict] heard at the press");
    session.Frames(40, {still});
    const std::uint64_t clicked = match.Get<PW::PlayerCombat>(one)->lastDryTick;
    REQUIRE_MESSAGE(clicked != 0U, "the Match has the click");
    CHECK_MESSAGE(session.Client(0).Get<PW::PlayerCombat>(one)->lastDryTick == clicked, "[dry-predict]");
    CHECK_MESSAGE(session.Client(1).Get<PW::PlayerCombat>(one)->lastDryTick == clicked, "[dry-public]");
}
