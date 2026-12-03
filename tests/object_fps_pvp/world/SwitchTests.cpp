// Changing weapons (weapon-switch declaration 4.2, 5): ActiveItem's change from a step's select, the weapon put away
// and taken out over its own seconds, no shot and no reload meanwhile, the reload it stops, each weapon's own magazine,
// the respawn, the selects that change nothing, the automatic weapon, and what a Client predicts and sees. The rules
// read the equipment slots, not where the items came from or how many there are: each case runs in both shipped modes,
// with the lists it gives (0 to 3 weapons).
#include <doctest/doctest.h>

#include "WorldTestSupport.hpp"

#include "object_fps_pvp/character/CharacterRig.hpp"
#include "object_fps_pvp/world/FinalStats.hpp"
#include "object_fps_pvp/world/Sight.hpp"

#include "engine/physics_3d/Queries.hpp"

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

// A lone Match playing a mode (PlayedMatch), with what the cases read of a player's weapons.
struct SwitchMatch : PlayedMatch {
    explicit SwitchMatch(const std::size_t mode, std::shared_ptr<const PW::GameContent> content = ShippedContent())
        : PlayedMatch(std::move(content), mode) {}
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

// A shipped weapon's rules, by its item's id (a copy).
sim::WeaponRules RulesOf(const std::string& item) {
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

// The hit shapes the Match places on a player at a tick, with a clip set and a change of weapons: the functions
// JudgeShots poses its target with (AnimationInputOf, ResolveActions, ComposeBody), on the player's state in world.
std::vector<object_fps_pvp::character::HitShape> ShapesOf(K::World& world, const K::EntityId id, const std::uint64_t tick, const std::uint32_t holding,
                                                         const PW::HeldChange& change = {}) {
    namespace C = object_fps_pvp::character;
    const C::CharacterRig& rig = *ShippedContent()->character;
    const PW::PlayerBody& body = *world.Get<PW::PlayerBody>(id);
    const sim::AnimationInput input = PW::AnimationInputOf(body, *world.Get<PW::PlayerCombat>(id), *world.Get<PW::HitRecord>(id), {}, tick,
                                                           static_cast<std::uint64_t>(kStep), change, holding);
    const sim::Locomotion& locomotion = world.Get<PW::PlayerMotion>(id)->locomotion;
    std::vector<GYO::Engine::Model::LocalTransform> local;
    C::ComposeBody(rig, locomotion, sim::ResolveActions(locomotion, input, rig.rules), input.crouched, input.seconds - input.lifeSeconds, local);
    std::vector<Math::Matrix4> modelSpace;
    C::ModelSpace(rig, local, modelSpace);
    return C::PlaceHitShapes(rig, modelSpace, body.feet, body.yaw);
}

bool Meets(const Math::Ray& ray, const object_fps_pvp::character::HitShape& shape, const float radius) {
    namespace P = GYO::Engine::Physics3d;
    return P::CastRay(P::Shape{P::Capsule{shape.a, shape.b, radius}}, P::Pose{}, ray, 100.0F).has_value();
}

// The input of a player in world that looks along a ray through the head of the first shapes (shrunk by margin) and
// clear of every one of the second (grown by margin) and of the first's other shapes: searched over the head's face on a
// grid of 2 * steps + 1 points a side.
std::optional<PW::PlayerInput> AimBetween(K::World& world, const K::EntityId shooter,
                                          const std::vector<std::vector<object_fps_pvp::character::HitShape>>& hit,
                                          const std::vector<std::vector<object_fps_pvp::character::HitShape>>& clear,
                                          const float kMargin = 0.01F, const int steps = 8) {
    const PW::GameRules& rules = *world.Resource<PW::GameRules>();
    PW::PlayerBody body = *world.Get<PW::PlayerBody>(shooter);
    const Math::Vec3 eye = PW::ViewRay(rules, body).origin;
    const object_fps_pvp::character::HitShape& head = hit.front().front();
    const Math::Vec3 forward = Math::Normalize(head.a - eye);
    const Math::Vec3 side = Math::Normalize(Math::Cross(forward, Math::Vec3{0, 1, 0}));
    const Math::Vec3 up = Math::Cross(side, forward);
    const auto grid = static_cast<float>(steps);
    for (int i = -steps; i <= steps; ++i) {
        for (int j = -steps; j <= steps; ++j) {
            const Math::Vec3 to = head.a + side * (head.radius * static_cast<float>(i) / grid) + up * (head.radius * static_cast<float>(j) / grid) - eye;
            PW::PlayerInput input = Input(std::atan2(to.x, to.z));
            input.pitch = -std::atan2(to.y, std::sqrt(to.x * to.x + to.z * to.z));
            body.yaw = input.yaw;
            body.pitch = input.pitch;
            const Math::Ray ray = PW::ViewRay(rules, body);
            bool good = true;
            for (const auto& shapes : hit) {
                good = good && shapes.front().part == sim::HitPart::Head && Meets(ray, shapes.front(), shapes.front().radius - kMargin);
                for (std::size_t s = 1; s < shapes.size(); ++s) good = good && !Meets(ray, shapes[s], shapes[s].radius + kMargin);
            }
            for (const auto& shapes : clear) {
                for (const auto& shape : shapes) good = good && !Meets(ray, shape, shape.radius + kMargin);
            }
            if (good) return input;
        }
    }
    return std::nullopt;
}

// The final rules of the weapon in a player's hand (none: it holds none), as the Match and a Client make them.
std::optional<sim::WeaponRules> InHand(K::World& world, const K::EntityId player) {
    const K::EntityId item = PW::HeldWeapon(world, player);
    if (item == 0) return std::nullopt;
    const PW::GameRules& rules = *world.Resource<PW::GameRules>();
    const PW::StatView view{rules, [&world](const K::EntityId id) { return world.Get<PW::Item>(id); }};
    return PW::FinalWeaponRules(view, item, player);
}

} // namespace

TEST_CASE("world: the Match judges a shot on the pose of the set in the target's hand: the Nailer's head, where the empty hand has none") {
    for (const std::string& mode : kModes) {
        CAPTURE(mode);
        // Two Matches alike but for the target's hands: the Nailer and the AK, or nothing.
        SwitchMatch armed(ModeOf(mode));
        SwitchMatch empty(ModeOf(mode));
        const K::EntityId shooter = armed.AddPlayer({5, 0, 3}, 0.0F, Both());
        const K::EntityId target = armed.AddPlayer({5, 0, 6}, std::numbers::pi_v<float>, Both());
        REQUIRE(empty.AddPlayer({5, 0, 3}, 0.0F, Both()) == shooter);
        REQUIRE(empty.AddPlayer({5, 0, 6}, std::numbers::pi_v<float>, List{}) == target);
        armed.Run(8);
        empty.Run(8);
        REQUIRE(armed.Now() == empty.Now());
        REQUIRE(PW::HeldWeapon(empty.World(), target) == 0U);
        // The shapes the Match places this step or the next (the step the shot is judged at), with the Nailer's set
        // and with the character's own.
        std::vector<std::vector<object_fps_pvp::character::HitShape>> nailer, own;
        for (const std::uint64_t tick : {armed.Now(), armed.Now() + 1}) {
            nailer.push_back(ShapesOf(armed.World(), target, tick, PW::HoldingOf(0U)));
            own.push_back(ShapesOf(empty.World(), target, tick, PW::HoldingOf(std::nullopt)));
        }
        const std::optional<PW::PlayerInput> aim = AimBetween(armed.World(), shooter, nailer, own);
        REQUIRE_MESSAGE(aim.has_value(), "[tp-judge-set] a ray through the Nailer's head clear of the empty hand's shapes");
        PW::PlayerInput fire = *aim;
        fire.Press(PW::kPressFire, true);
        for (SwitchMatch* match : {&armed, &empty}) {
            match->Steer(shooter, fire);
            match->Run(1);
            match->Steer(shooter, *aim);
        }
        REQUIRE(armed.Combat(shooter).shots == 1U);
        REQUIRE(empty.Combat(shooter).shots == 1U);
        const PW::ShotRecord& onArmed = *armed.World().Get<PW::ShotRecord>(shooter);
        CHECK_MESSAGE(onArmed.kind == sim::ShotHitKind::Player, "[tp-judge-set] the Nailer's head is met");
        CHECK_MESSAGE(onArmed.part == sim::HitPart::Head, "[tp-judge-set]");
        CHECK_MESSAGE(empty.World().Get<PW::ShotRecord>(shooter)->kind != sim::ShotHitKind::Player,
                      "[tp-judge-set] the empty hand's pose has nothing there");
    }
}

TEST_CASE("world: the Match judges a shot on the lowered pose of a player putting its weapon away") {
    for (const std::string& mode : kModes) {
        CAPTURE(mode);
        SwitchMatch match(ModeOf(mode));
        const K::EntityId shooter = match.AddPlayer({5, 0, 3}, 0.0F, Both());
        const K::EntityId target = match.AddPlayer({5, 0, 6}, std::numbers::pi_v<float>, Both());
        match.Run(8);
        const std::uint64_t hide = Ticks(RulesOf("nailer_v2").hideSeconds);
        match.Steer(target, Selecting(2, std::numbers::pi_v<float>));
        match.Run(1);
        const std::uint64_t since = match.Now();
        REQUIRE(match.Active(target).target == 2U);
        match.Steer(target, Input(std::numbers::pi_v<float>));
        // Near the end of putting the Nailer away: the upper body most of the way to the lowered pose.
        match.RunTo(since + hide - 3);
        const PW::HeldChange change = PW::HeldChangeOf(match.Active(target), InHand(match.World(), target));
        std::vector<std::vector<object_fps_pvp::character::HitShape>> lowered, steady;
        for (const std::uint64_t tick : {match.Now(), match.Now() + 1}) {
            lowered.push_back(ShapesOf(match.World(), target, tick, PW::HoldingOf(0U), change));
            steady.push_back(ShapesOf(match.World(), target, tick, PW::HoldingOf(0U)));
        }
        // The head goes about 2 cm (the pistol's aim and the idle stand alike): a finer search, closer margins.
        INFO("heads apart " << Math::Length(lowered[0][0].a - steady[0][0].a));
        const std::optional<PW::PlayerInput> aim = AimBetween(match.World(), shooter, lowered, steady, 0.003F, 32);
        REQUIRE_MESSAGE(aim.has_value(), "[tp-judge-change] a ray through the lowered head clear of the steady Nailer's shapes");
        PW::PlayerInput fire = *aim;
        fire.Press(PW::kPressFire, true);
        match.Steer(shooter, fire);
        match.Run(1);
        REQUIRE(match.Combat(shooter).shots == 1U);
        const PW::ShotRecord& record = *match.World().Get<PW::ShotRecord>(shooter);
        CHECK_MESSAGE(record.kind == sim::ShotHitKind::Player, "[tp-judge-change] the lowered head is met");
        CHECK_MESSAGE(record.part == sim::HitPart::Head, "[tp-judge-change]");
    }
}

TEST_CASE("world: the shipped AK is an automatic weapon of its own rounds, with its put-away and take-out seconds") {
    const sim::WeaponRules nailer = RulesOf("nailer_v2");
    const sim::WeaponRules ak = RulesOf("patchwood_ak");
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

TEST_CASE("world: a select while the weapon in hand is put away changes nothing; one while the next is taken out changes again") {
    for (const std::string& mode : kModes) {
        CAPTURE(mode);
        SwitchMatch match(ModeOf(mode));
        const K::EntityId a = match.AddPlayer({5, 0, 3}, 0.0F, Both());
        match.Steer(a, Selecting(2));
        match.Run(1);
        const std::uint64_t began = match.Now();
        // Putting the Nailer away, the select of slot 2 still held every step: not heard (the change does not begin
        // again), so the Nailer is put away at its own time.
        match.RunTo(began + Ticks(RulesOf("nailer_v2").hideSeconds) - 1);
        CHECK_MESSAGE(match.Active(a).target == 2U, "[ws-busy] putting away: no other change");
        CHECK_MESSAGE(match.Active(a).since == began, "[ws-busy] putting away: the change not begun again");
        match.Steer(a, Input());
        match.Run(1);
        REQUIRE_MESSAGE(match.Active(a).slot == 2U, "[ws-busy] put away at its time");
        REQUIRE(match.Now() < match.Active(a).readyTick);
        // Taking the AK out: the select of slot 1 starts another change at once (the AK, half out, is put away).
        match.Steer(a, Selecting(1));
        match.Run(1);
        const std::uint64_t again = match.Now();
        CHECK_MESSAGE(match.Active(a).target == 1U, "[ws-draw-interrupt] taking out: the select changes again");
        CHECK_MESSAGE(match.Active(a).since == again, "[ws-draw-interrupt] from this step");
        CHECK(match.Active(a).slot == 2U);
        // No shot meanwhile; the Nailer back in hand after the AK's put-away and the Nailer's take-out.
        match.Steer(a, Pressing(PW::kPressFire));
        match.RunTo(again + Ticks(RulesOf("patchwood_ak").hideSeconds) + Ticks(RulesOf("nailer_v2").drawSeconds) - 1);
        CHECK_MESSAGE(match.Combat(a).shots == 0U, "[ws-draw-interrupt] no shot while changing");
        CHECK_MESSAGE(match.Active(a).slot == 1U, "[ws-draw-interrupt] the Nailer in hand");
        match.Run(1);
        CHECK_MESSAGE(match.Combat(a).shots == 1U, "[ws-draw-interrupt] ready at its tick");
    }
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

TEST_CASE("world: the other Client poses a player changing weapons on the Match's inputs: its set and its change, each phase") {
    // What the body's pose reads of the weapon in hand (sim::AnimationInput's holding and the change's four moments, both
    // ends through HeldChangeOf and HoldingOf), as a World knows it.
    struct Held {
        PW::HeldChange change;
        std::uint32_t holding = 0;
        bool operator==(const Held&) const = default;
    };
    const auto heldIn = [](K::World& world, const K::EntityId player) {
        Held held;
        const PW::GameRules& rules = *world.Resource<PW::GameRules>();
        const K::EntityId item = PW::HeldWeapon(world, player);
        if (item != 0) held.holding = PW::HoldingOf(rules.items[world.Get<PW::Item>(item)->definition].weapon);
        if (const PW::ActiveItem* active = world.Get<PW::ActiveItem>(player)) held.change = PW::HeldChangeOf(*active, InHand(world, player));
        return held;
    };
    for (const std::string& mode : kModes) {
        CAPTURE(mode);
        std::map<std::uint64_t, List> carried;
        for (std::uint64_t user = 1; user <= 2; ++user) carried[user] = Both();
        Session session(2, 4, 0, ShippedContent(), {}, 60, std::nullopt, nullptr, ModeOf(mode), {}, carried);
        session.Frames(90);
        K::World& match = session.Match();
        K::World& other = session.Client(1);
        const K::EntityId one = PlayerOf(match, 1);
        REQUIRE(one != 0);
        const float yaw = match.Get<PW::PlayerBody>(one)->yaw;
        const std::uint64_t hide = Ticks(RulesOf("nailer_v2").hideSeconds);
        const std::uint64_t draw = Ticks(RulesOf("patchwood_ak").drawSeconds);
        const auto same = [&](const char* phase) {
            CAPTURE(phase);
            const Held atMatch = heldIn(match, one);
            CHECK_MESSAGE(heldIn(other, one) == atMatch, "[tp-ends-same] the other Client's inputs are the Match's");
            return atMatch;
        };
        const Held before = same("before");
        CHECK(before.holding == 1U);
        CHECK(before.change.target == 0U);
        session.Frame({Selecting(2, yaw)});
        // The Match takes the select a few steps later (the input's way there): the change begins on its tick.
        for (int frame = 0; frame < 30 && match.Get<PW::ActiveItem>(one)->target == 0; ++frame) session.Frame({Input(yaw)});
        REQUIRE(match.Get<PW::ActiveItem>(one)->target == 2U);
        const std::uint64_t began = match.Get<PW::ActiveItem>(one)->since;
        // Halfway through putting the Nailer away, halfway through taking the AK out, and once it is out.
        session.Frames(static_cast<int>(began + hide / 2 - TickOf(match)), {Input(yaw)});
        const Held hiding = same("putting away");
        CHECK_MESSAGE(hiding.holding == 1U, "[tp-ends-same] the Nailer's set while it is put away");
        CHECK(hiding.change.target == 2U);
        session.Frames(static_cast<int>(began + hide + draw / 2 - TickOf(match)), {Input(yaw)});
        const Held drawing = same("taking out");
        CHECK_MESSAGE(drawing.holding == 2U, "[tp-ends-same] the AK's set while it is taken out");
        CHECK(drawing.change.readyTick == began + hide + draw);
        session.Frames(static_cast<int>(draw), {Input(yaw)});
        const Held after = same("after");
        CHECK(after.holding == 2U);
    }
}
