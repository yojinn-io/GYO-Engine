// Changing weapons (weapon-switch declaration 4.2, 5): ActiveItem's change from a step's select, the weapon put away
// and taken out over its own seconds, no shot and no reload meanwhile, the reload it stops, each weapon's own magazine,
// the respawn, the selects that change nothing, the automatic weapon, and what a Client predicts and sees. The rules
// read the equipment slots, not where the items came from or how many there are: each case runs in both shipped modes,
// with the lists it gives (0 to 3 weapons).
#include <doctest/doctest.h>

#include "WorldTestSupport.hpp"

#include "object_fps_pvp/character/CharacterRig.hpp"

#include <algorithm>
#include <map>
#include <numbers>
#include <set>
#include <string>
#include <vector>

using namespace object_fps_pvp::test;
namespace sim = object_fps_pvp::sim;

namespace {

using List = std::vector<PW::CarriedItem>;

// A Nailer in slot 1, the AK in slot 2, a stack of each one's rounds in the pockets.
List Both() {
    return {{"nailer_v2", "primary", 12, 0}, {"patchwood_ak", "secondary", 30, 0}, {"nail_ammo", "pocket_1", 0, 60}, {"rifle_ammo", "pocket_2", 0, 60}};
}

std::size_t ModeOf(const std::string& id) {
    const auto found = ShippedContent()->FindMode(id);
    REQUIRE_MESSAGE(found.has_value(), id);
    return *found;
}

// The two shipped modes: the rules are the same in both (weapon-switch declaration 3.5 L2).
const std::vector<std::string> kModes = {"core_pvp", "sandbox"};

std::uint64_t Ticks(const double seconds) { return sim::TicksFor(seconds, static_cast<std::uint64_t>(kStep)); }

// A lone Match playing a mode: players put in by the test with the lists it gives, their input written directly (it
// stays until the test writes another).
struct SwitchMatch {
    std::pair<N::MemoryLink, N::MemoryLink> links = N::MemoryLink::Pair({});
    std::shared_ptr<N::NetTime> clock = std::make_shared<N::NetTime>(0);
    std::unique_ptr<O::Product> product;
    K::EntityId next = 5'000'001;
    K::EntityId nextItem = 6'000'001;

    explicit SwitchMatch(const std::size_t mode, std::shared_ptr<const PW::GameContent> content = ShippedContent()) {
        product = BuildMatch(std::move(content), std::make_shared<N::MemoryLink>(links.first), std::make_shared<PW::Seats>(),
                             [c = clock] { return *c; }, 0, {}, 60, mode);
        Run(1);
    }
    K::World& World() { return GameWorld(*product); }
    K::EntityId AddPlayer(const Math::Vec3 feet, const float yaw, const List& list) {
        const K::EntityId id = next++;
        PW::PlayerBody body;
        body.feet = feet;
        body.yaw = yaw;
        PW::PlayerCombat combat;
        combat.hp = World().Resource<PW::GameRules>()->stats.maximumHp;
        World().Insert(id, body);
        World().Insert(id, combat);
        World().Insert(id, PW::ShotRecord{});
        World().Insert(id, PW::HitRecord{});
        World().Insert(id, PW::Owner{id});
        World().Insert(id, PW::PlayerInput{});
        World().Insert(id, PW::PlayerMotion{});
        Equip(World(), id, nextItem, list);
        return id;
    }
    void Steer(const K::EntityId id, const PW::PlayerInput& input) { *World().GetMut<PW::PlayerInput>(id) = input; }
    void Run(const int frames) {
        for (int i = 0; i < frames; ++i) {
            REQUIRE(static_cast<bool>(product->RunFrame()));
            *clock += Ms(16);
        }
    }
    void RunTo(const std::uint64_t tick) {
        while (TickOf(World()) < tick) Run(1);
    }
    std::uint64_t Now() { return TickOf(World()); }
    const PW::ActiveItem& Active(const K::EntityId id) { return *World().Get<PW::ActiveItem>(id); }
    const PW::PlayerCombat& Combat(const K::EntityId id) { return *World().Get<PW::PlayerCombat>(id); }
    K::EntityId InSlot(const K::EntityId id, const std::uint32_t slot) { return PW::ItemInSlot(World(), id, slot); }
    std::uint32_t RoundsIn(const K::EntityId id, const std::uint32_t slot) {
        const K::EntityId item = InSlot(id, slot);
        REQUIRE(item != 0);
        REQUIRE(World().Get<PW::Magazine>(item) != nullptr);
        return World().Get<PW::Magazine>(item)->rounds;
    }
    std::optional<std::uint32_t> StackIn(const K::EntityId id, const std::uint32_t slot) {
        const K::EntityId item = InSlot(id, slot);
        const PW::Stack* stack = item != 0 ? World().Get<PW::Stack>(item) : nullptr;
        if (stack == nullptr) return std::nullopt;
        return stack->count;
    }
    // Kills a player now: it respawns after a few steps.
    void Kill(const K::EntityId id) {
        PW::PlayerCombat& combat = *World().GetMut<PW::PlayerCombat>(id);
        combat.hp = 0;
        combat.life = sim::LifeState::Dead;
        combat.respawnTick = Now() + 4;
    }
};

PW::PlayerInput Input(const float yaw = 0.0F) {
    PW::PlayerInput input;
    input.present = 1;
    input.yaw = yaw;
    return input;
}
PW::PlayerInput Selecting(const std::uint8_t slot, const float yaw = 0.0F) {
    PW::PlayerInput input = Input(yaw);
    input.select = slot;
    return input;
}
PW::PlayerInput Pressing(const PW::PressKey key, const float yaw = 0.0F) {
    PW::PlayerInput input = Input(yaw);
    input.Press(key, true);
    return input;
}
PW::PlayerInput Holding(const PW::HoldKey key, const float yaw = 0.0F) {
    PW::PlayerInput input = Input(yaw);
    input.Hold(key, true);
    return input;
}

const sim::WeaponRules& RulesOf(const std::string& item) {
    const PW::GameContent& content = *ShippedContent();
    for (const sim::ItemDefinition& definition : content.items) {
        if (definition.id == item) return content.weapons.at(*definition.weapon).rules;
    }
    FAIL("no item " << item);
    return content.weapons.front().rules;
}

// The held items of a player and each one's ItemIn (the items' place, which changing weapons does not touch).
std::map<K::EntityId, PW::ItemIn> Places(K::World& world, const K::EntityId player) {
    std::map<K::EntityId, PW::ItemIn> places;
    for (const K::EntityId item : world.Keys<PW::ItemIn>()) {
        const PW::ItemIn& in = *world.Get<PW::ItemIn>(item);
        if (in.holder == player) places.emplace(item, in);
    }
    return places;
}

} // namespace

TEST_CASE("world: the shipped AK is an automatic weapon of its own rounds, with its put-away and take-out seconds") {
    const sim::WeaponRules& nailer = RulesOf("nailer_v2");
    const sim::WeaponRules& ak = RulesOf("patchwood_ak");
    CHECK_MESSAGE(nailer.hideSeconds == 0.367, "[ws-content]");
    CHECK_MESSAGE(nailer.drawSeconds == 0.833, "[ws-content]");
    CHECK_MESSAGE(!nailer.automatic, "[ws-content]");
    CHECK_MESSAGE(ak.automatic, "[ws-content]");
    CHECK(ak.hideSeconds == 0.4);
    CHECK(ak.drawSeconds == 0.6);
    CHECK(ak.shotDamage == 20'000U);
    CHECK(ak.maximumShotDamage == 40'000U);
    CHECK(ak.cooldownSeconds == 0.1);
    REQUIRE(ak.magazine.has_value());
    CHECK(ak.magazine->capacity == 30U);
    CHECK(ak.magazine->reloadSeconds == 2.0);
    CHECK_MESSAGE(ak.magazine->caliber == "rifle", "[ws-content] the AK takes rifle rounds, not nails");
}

TEST_CASE("world: a change of weapons puts the one in hand away, then takes the other out; no shot and no reload until it is ready") {
    for (const std::string& mode : kModes) {
        CAPTURE(mode);
        SwitchMatch match(ModeOf(mode));
        List list = Both();
        list[0].rounds = 5;
        const K::EntityId a = match.AddPlayer({5, 0, 3}, 0.0F, list);
        REQUIRE(match.Active(a).slot == 1U);
        const std::uint64_t hide = Ticks(RulesOf("nailer_v2").hideSeconds);
        const std::uint64_t draw = Ticks(RulesOf("patchwood_ak").drawSeconds);
        match.Steer(a, Selecting(2));
        match.Run(1);
        const std::uint64_t began = match.Now();
        CHECK_MESSAGE(match.Active(a) == (PW::ActiveItem{1, 2, began, 0}), "[ws-start] the Nailer still in hand, going to slot 2");
        // Putting the Nailer away (5 of 12 rounds, nails carried): neither reload nor shot, whatever is pressed.
        match.Steer(a, Pressing(PW::kPressReload));
        match.Run(1);
        CHECK_MESSAGE(match.World().Get<PW::WeaponTiming>(match.InSlot(a, 1))->reloadEndTick == 0U, "[ws-hide-no-reload]");
        match.Steer(a, Pressing(PW::kPressFire));
        match.RunTo(began + hide - 1);
        CHECK_MESSAGE(match.Combat(a).shots == 0U, "[ws-hide-no-fire]");
        CHECK_MESSAGE(match.Active(a).slot == 1U, "[ws-hide-keeps-slot] the slot changes when it is put away");
        match.Run(1);
        // Put away at began + hide: the AK in hand, taken out until its draw seconds have passed.
        REQUIRE(match.Now() == began + hide);
        CHECK_MESSAGE(match.Active(a) == (PW::ActiveItem{2, 0, began, began + hide + draw}), "[ws-put-away]");
        CHECK_MESSAGE(PW::HeldWeapon(match.World(), a) == match.InSlot(a, 2), "[ws-put-away] the weapon in hand is slot 2's");
        match.Steer(a, Pressing(PW::kPressFire));
        match.RunTo(began + hide + draw - 1);
        CHECK_MESSAGE(match.Combat(a).shots == 0U, "[ws-draw-no-fire]");
        match.Run(1);
        CHECK_MESSAGE(match.Combat(a).shots == 1U, "[ws-ready-fires] ready at its tick");
        CHECK_MESSAGE(match.RoundsIn(a, 2) == 29U, "[ws-own-magazine] the AK's magazine");
        CHECK_MESSAGE(match.RoundsIn(a, 1) == 5U, "[ws-own-magazine] the Nailer's untouched");
        // Back to the Nailer: its own magazine again.
        match.Steer(a, Selecting(1));
        match.Run(1);
        const std::uint64_t back = match.Now();
        match.Steer(a, Pressing(PW::kPressFire));
        match.RunTo(back + Ticks(RulesOf("patchwood_ak").hideSeconds) + Ticks(RulesOf("nailer_v2").drawSeconds));
        CHECK(match.Active(a).slot == 1U);
        CHECK_MESSAGE(match.RoundsIn(a, 1) == 4U, "[ws-own-magazine] the Nailer's");
        CHECK_MESSAGE(match.RoundsIn(a, 2) == 29U, "[ws-own-magazine] the AK's kept");
    }
}

TEST_CASE("world: a change of weapons stops the reload of the one in hand: its magazine and the carried rounds untouched") {
    for (const std::string& mode : kModes) {
        CAPTURE(mode);
        SwitchMatch match(ModeOf(mode));
        List list = Both();
        list[0].rounds = 5;
        const K::EntityId a = match.AddPlayer({5, 0, 3}, 0.0F, list);
        match.Steer(a, Pressing(PW::kPressReload));
        match.Run(1);
        const K::EntityId nailer = match.InSlot(a, 1);
        REQUIRE(match.World().Get<PW::WeaponTiming>(nailer)->reloadEndTick != 0U);
        const std::uint64_t reloadEnd = match.World().Get<PW::WeaponTiming>(nailer)->reloadEndTick;
        match.Steer(a, Selecting(2));
        match.Run(1);
        CHECK_MESSAGE(match.World().Get<PW::WeaponTiming>(nailer)->reloadEndTick == 0U, "[ws-stops-reload]");
        match.Steer(a, Input());
        match.RunTo(reloadEnd + 4);
        CHECK_MESSAGE(match.RoundsIn(a, 1) == 5U, "[ws-stops-reload] nothing loaded");
        CHECK_MESSAGE(match.StackIn(a, 3) == std::optional<std::uint32_t>{60}, "[ws-stops-reload] no nail taken");
        CHECK(match.StackIn(a, 4) == std::optional<std::uint32_t>{60});
    }
}

TEST_CASE("world: a respawn puts the first weapon slot in hand, the change under way or done forgotten") {
    for (const std::string& mode : kModes) {
        CAPTURE(mode);
        SwitchMatch match(ModeOf(mode));
        const K::EntityId a = match.AddPlayer({5, 0, 3}, 0.0F, Both());
        // Done: the AK in hand, then dead.
        match.Steer(a, Selecting(2));
        match.Run(1);
        match.Steer(a, Input());
        match.Run(static_cast<int>(Ticks(0.367) + Ticks(0.6)) + 2);
        REQUIRE(match.Active(a).slot == 2U);
        match.Kill(a);
        match.Run(8);
        REQUIRE(match.Combat(a).life == sim::LifeState::Alive);
        CHECK_MESSAGE(match.Active(a) == (PW::ActiveItem{1, 0, 0, 0}), "[ws-respawn-first]");
        // Under way: dead while putting the Nailer away.
        match.Steer(a, Selecting(2));
        match.Run(1);
        match.Steer(a, Input());
        REQUIRE(match.Active(a).target == 2U);
        match.Kill(a);
        match.Run(8);
        REQUIRE(match.Combat(a).life == sim::LifeState::Alive);
        CHECK_MESSAGE(match.Active(a) == (PW::ActiveItem{1, 0, 0, 0}), "[ws-respawn-first] the change forgotten");
    }
}

TEST_CASE("world: a select of the slot in hand, an empty slot, a slot of no weapon or one the character lacks changes nothing") {
    for (const std::string& mode : kModes) {
        CAPTURE(mode);
        SwitchMatch match(ModeOf(mode));
        // One weapon: only the Nailer (slot 1) and nails (slot 3).
        const K::EntityId one = match.AddPlayer({5, 0, 3}, 0.0F, {{"nailer_v2", "primary", 12, 0}, {"nail_ammo", "pocket_1", 0, 60}});
        // None: nails only.
        const K::EntityId none = match.AddPlayer({3, 0, 3}, 0.0F, {{"nail_ammo", "pocket_1", 0, 60}});
        // The other's weapon in hand, AK, so the select of slot 2 meets the change rules too.
        const K::EntityId two = match.AddPlayer({7, 0, 3}, 0.0F, Both());
        REQUIRE(match.Active(one) == (PW::ActiveItem{1, 0, 0, 0}));
        REQUIRE(match.Active(none) == (PW::ActiveItem{0, 0, 0, 0}));
        for (const std::uint8_t slot : {std::uint8_t{1}, std::uint8_t{2}, std::uint8_t{3}, std::uint8_t{7}, std::uint8_t{255}}) {
            CAPTURE(static_cast<int>(slot));
            match.Steer(one, Selecting(slot));
            match.Steer(none, Selecting(slot));
            match.Run(2);
            CHECK_MESSAGE(match.Active(one) == (PW::ActiveItem{1, 0, 0, 0}), "[ws-one-weapon] one weapon: no change");
            CHECK_MESSAGE(match.Active(none) == (PW::ActiveItem{0, 0, 0, 0}), "[ws-empty-hand] no weapon: no change");
        }
        // Two weapons: the slot in hand, the pockets, past the character's slots.
        for (const std::uint8_t slot : {std::uint8_t{1}, std::uint8_t{3}, std::uint8_t{4}, std::uint8_t{5}, std::uint8_t{7}, std::uint8_t{255}}) {
            CAPTURE(static_cast<int>(slot));
            match.Steer(two, Selecting(slot));
            match.Run(2);
            CHECK_MESSAGE(match.Active(two) == (PW::ActiveItem{1, 0, 0, 0}), "[ws-ignore]");
        }
        // The empty-handed player neither fires nor reloads.
        match.Steer(none, Pressing(PW::kPressFire));
        match.Run(3);
        CHECK_MESSAGE(match.Combat(none).shots == 0U, "[ws-empty-hand]");
    }
}

TEST_CASE("world: a select during a change, or before the weapon taken out is ready, changes nothing") {
    SwitchMatch match(ModeOf("core_pvp"));
    const K::EntityId a = match.AddPlayer({5, 0, 3}, 0.0F, Both());
    match.Steer(a, Selecting(2));
    match.Run(1);
    const std::uint64_t began = match.Now();
    match.Steer(a, Selecting(1));
    match.Run(3);
    CHECK_MESSAGE(match.Active(a).target == 2U, "[ws-busy] putting away");
    match.RunTo(began + Ticks(0.367) + 2);
    CHECK_MESSAGE(match.Active(a).slot == 2U, "[ws-busy] taking out");
    CHECK(match.Active(a).target == 0U);
    match.RunTo(match.Active(a).readyTick - 1);
    CHECK_MESSAGE(match.Active(a).slot == 2U, "[ws-busy] still the AK");
    CHECK(match.Active(a).target == 0U);
    // Ready: the held select now changes.
    match.Run(1);
    CHECK_MESSAGE(match.Active(a).target == 1U, "[ws-busy] ready: the select acts");
}

TEST_CASE("world: an automatic weapon fires on its cooldown while Fire is held; the Nailer fires once for a press, held or not") {
    for (const std::string& mode : kModes) {
        CAPTURE(mode);
        SwitchMatch match(ModeOf(mode));
        const K::EntityId a = match.AddPlayer({5, 0, 3}, 0.0F, Both());
        // The Nailer: a press with Fire held, then Fire held alone.
        PW::PlayerInput first = Holding(PW::kHoldFire);
        first.Press(PW::kPressFire, true);
        match.Steer(a, first);
        match.Run(1);
        match.Steer(a, Holding(PW::kHoldFire));
        match.Run(static_cast<int>(Ticks(1.0)));
        CHECK_MESSAGE(match.Combat(a).shots == 1U, "[ws-semi-held] the Nailer: one shot for the press");
        // The AK, ready; Fire held alone: a shot every cooldown.
        match.Steer(a, Selecting(2));
        match.Run(1);
        match.Steer(a, Input());
        match.RunTo(match.Active(a).since + Ticks(RulesOf("nailer_v2").hideSeconds) + Ticks(RulesOf("patchwood_ak").drawSeconds));
        REQUIRE(match.Active(a).slot == 2U);
        match.Steer(a, Holding(PW::kHoldFire));
        match.Run(1);
        const std::uint64_t firstShot = match.Now();
        CHECK_MESSAGE(match.Combat(a).shots == 2U, "[ws-auto-held] the first shot");
        const std::uint64_t cooldown = Ticks(RulesOf("patchwood_ak").cooldownSeconds);
        match.RunTo(firstShot + 3 * cooldown);
        CHECK_MESSAGE(match.Combat(a).shots == 5U, "[ws-auto-held] one each cooldown");
        CHECK_MESSAGE(match.RoundsIn(a, 2) == 26U, "[ws-auto-held] four rounds");
        // Let go: no more.
        match.Steer(a, Input());
        match.Run(static_cast<int>(3 * cooldown));
        CHECK(match.Combat(a).shots == 5U);
    }
}

TEST_CASE("world: three weapons: each slot that holds one can be changed to; the rules know no count of weapons") {
    auto content = std::make_shared<PW::GameContent>(*ShippedContent());
    auto rig = std::make_shared<object_fps_pvp::character::CharacterRig>(*content->character);
    rig->equipmentSlots.push_back({"sidearm", "sidearm"});
    content->character = rig;
    sim::ItemDefinition pistol = content->items.front();
    pistol.id = "pistol";
    pistol.slots = {"sidearm"};
    content->items.push_back(pistol);
    SwitchMatch match(ModeOf("core_pvp"), content);
    List list = Both();
    list.push_back({"pistol", "sidearm", 12, 0});
    const K::EntityId a = match.AddPlayer({5, 0, 3}, 0.0F, list);
    const std::uint32_t sidearm = static_cast<std::uint32_t>(rig->equipmentSlots.size());
    REQUIRE(sidearm == 7U);
    REQUIRE(match.InSlot(a, sidearm) != 0);
    for (const std::uint32_t slot : {sidearm, 2U, 1U}) {
        CAPTURE(slot);
        match.Steer(a, Selecting(static_cast<std::uint8_t>(slot)));
        match.Run(1);
        match.Steer(a, Input());
        match.RunTo(match.Now() + Ticks(1.5));
        CHECK_MESSAGE(match.Active(a).slot == slot, "[ws-any-count]");
        CHECK(match.Active(a).target == 0U);
    }
}

TEST_CASE("world: changing weapons over and over, dying and respawning, moves no item and makes or removes none") {
    for (const std::string& mode : kModes) {
        CAPTURE(mode);
        SwitchMatch match(ModeOf(mode));
        const K::EntityId a = match.AddPlayer({5, 0, 3}, 0.0F, Both());
        const auto places = Places(match.World(), a);
        const std::size_t items = match.World().Keys<PW::Item>().size();
        for (int round = 0; round < 6; ++round) {
            match.Steer(a, Selecting(static_cast<std::uint8_t>(round % 2 == 0 ? 2 : 1)));
            match.Run(round == 3 ? 3 : 1);
            if (round == 3) match.Kill(a);
            match.Steer(a, Input());
            match.Run(static_cast<int>(Ticks(1.2)));
        }
        CHECK_MESSAGE(Places(match.World(), a) == places, "[ws-conservation] each item where it was");
        CHECK_MESSAGE(match.World().Keys<PW::Item>().size() == items, "[ws-conservation] as many items");
    }
}

// ---- What a Client predicts and sees

TEST_CASE("world: a Client predicts its own change of weapons and the AK's shots as the Match judges them; the other Client sees the change") {
    for (const std::string& mode : kModes) {
        CAPTURE(mode);
        std::map<std::uint64_t, List> carried;
        for (std::uint64_t user = 1; user <= 2; ++user) carried[user] = Both();
        Session session(2, 4, 0, ShippedContent(), {}, 60, std::nullopt, nullptr, ModeOf(mode), {}, carried);
        session.Frames(90);
        K::World& match = session.Match();
        const K::EntityId one = PlayerOf(match, 1);
        REQUIRE(one != 0);
        const float yaw = match.Get<PW::PlayerBody>(one)->yaw;
        PW::PlayerInput select = Selecting(2, yaw);
        select.pitch = -0.3F;
        session.Frame({select});
        PW::PlayerInput hold = Holding(PW::kHoldFire, yaw);
        hold.pitch = -0.3F;
        // Fire held from the start: no shot until the AK is ready, then one each cooldown.
        session.Frames(120, {hold});
        PW::PlayerInput still = Input(yaw);
        still.pitch = -0.3F;
        session.Frames(40, {still});
        REQUIRE_MESSAGE(match.Get<PW::ActiveItem>(one)->slot == 2U, "the Match changed");
        const K::EntityId ak = PW::ItemInSlot(match, one, 2);
        REQUIRE(ak != 0);
        const std::uint32_t rounds = match.Get<PW::Magazine>(ak)->rounds;
        CHECK_MESSAGE(rounds < 30U, "the AK fired");
        CHECK_MESSAGE(rounds > 0U, "within the magazine");
        K::World& own = session.Client(0);
        REQUIRE(own.Get<PW::ActiveItem>(one) != nullptr);
        CHECK_MESSAGE(*own.Get<PW::ActiveItem>(one) == *match.Get<PW::ActiveItem>(one), "[ws-predict-active]");
        REQUIRE(own.Get<PW::Magazine>(ak) != nullptr);
        CHECK_MESSAGE(own.Get<PW::Magazine>(ak)->rounds == rounds, "[ws-predict-magazine]");
        CHECK_MESSAGE(own.Get<PW::PlayerCombat>(one)->shots == match.Get<PW::PlayerCombat>(one)->shots, "[ws-predict-shots]");
        CHECK_MESSAGE(HeldMagazine(own, one).rounds == rounds, "[ws-predict-held] the Client holds the AK too");
        // The other Client: the change (public), not the magazine (private).
        K::World& other = session.Client(1);
        REQUIRE(other.Get<PW::ActiveItem>(one) != nullptr);
        CHECK_MESSAGE(other.Get<PW::ActiveItem>(one)->slot == 2U, "[ws-public-active]");
        CHECK_MESSAGE(PW::HeldWeapon(other, one) == ak, "[ws-public-active] the other Client sees the AK in hand");
        CHECK_MESSAGE(other.Get<PW::Magazine>(ak) == nullptr, "[ws-private-magazine]");
    }
}
