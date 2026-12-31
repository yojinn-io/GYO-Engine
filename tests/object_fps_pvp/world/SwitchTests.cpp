// Changing weapons (weapon-switch declaration 4.2, 5): ActiveItem's change from a step's select, the weapon put away
// and taken out over its own seconds, no shot and no reload meanwhile, the reload it stops, each weapon's own magazine,
// the respawn, the selects that change nothing, the automatic weapon, and what a Client predicts and sees. The rules
// read the equipment slots, not where the items came from or how many there are: each case runs with the shipped survival,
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

std::uint64_t Ticks(const double seconds) { return sim::TicksFor(seconds, static_cast<std::uint64_t>(kStep)); }

// A lone Match playing the shipped survival (PlayedMatch: the multiplayer end), with what the cases read of a player's
// weapons.
struct SwitchMatch : PlayedMatch {
    explicit SwitchMatch(std::shared_ptr<const PW::GameContent> content = ShippedContent()) : PlayedMatch(std::move(content), Survival()) {}
    void RunTo(const std::uint64_t tick) {
        while (TickOf(World()) < tick) Run(1);
    }
    std::uint64_t Now() { return TickOf(World()); }
    const PW::ActiveItem& Active(const K::EntityId id) { return *World().Get<PW::ActiveItem>(id); }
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

bool Meets(const Math::Ray& ray, const object_fps_pvp::character::HitShape& shape, const float radius) {
    namespace P = GYO::Engine::Physics3d;
    return P::CastRay(P::Shape{P::Capsule{shape.a, shape.b, radius}}, P::Pose{}, ray, 100.0F).has_value();
}

// The input of a player in world that looks along a ray through the head of the first shapes (shrunk by margin) and
// clear of every one of the second (grown by margin) and of the first's shapes of other parts: searched over the head's face on a
// grid of 2 * steps + 1 points a side.
std::optional<PW::PlayerInput> AimBetween(K::World& world, const K::EntityId shooter,
                                          const std::vector<std::vector<object_fps_pvp::character::HitShape>>& hit,
                                          const std::vector<std::vector<object_fps_pvp::character::HitShape>>& clear,
                                          const float margin = 0.01F, const int steps = 8) {
    const PW::GameRules& rules = *world.Resource<PW::GameRules>();
    PW::PlayerBody body = *world.Get<PW::PlayerBody>(shooter);
    const Math::Vec3 eye = PW::ViewRay(rules.characters.Player().bodySize, body).origin;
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
            const Math::Ray ray = PW::ViewRay(rules.characters.Player().bodySize, body);
            bool good = true;
            for (const auto& shapes : hit) {
                good = good && shapes.front().part == PartNamed("head") && Meets(ray, shapes.front(), shapes.front().radius - margin);
                for (const auto& shape : shapes) good = good && (shape.part == PartNamed("head") || !Meets(ray, shape, shape.radius + margin));
            }
            for (const auto& shapes : clear) {
                for (const auto& shape : shapes) good = good && !Meets(ray, shape, shape.radius + margin);
            }
            if (good) return input;
        }
    }
    return std::nullopt;
}

// The shipped content with every layer and rule switching at once: a pose follows the input of its own step alone.
std::shared_ptr<const PW::GameContent> Unfaded() {
    auto content = std::make_shared<PW::GameContent>(*ShippedContent());
    auto& rig = OwnRigOf(*content);
    for (GYO::Engine::Animation::CompiledLayer& layer : rig.profile.layers) layer.fadeSeconds = 0.0F;
    for (GYO::Engine::Animation::CompiledRule& rule : rig.profile.rules) rule.fadeSeconds = 0.0F;
    return content;
}

} // namespace

TEST_CASE("world: the Match judges a shot on the pose of the set in the target's hand: the Nailer's head, where the empty hand has none") {
    // With the shipped fades, and without: from the fades AnimatePlayers keeps, a holding judged wrongly would only
    // begin to fade in; without them, the holding the shot is judged with is the pose.
    for (const auto& content : {ShippedContent(), Unfaded()}) {
        CAPTURE(content == ShippedContent());
        // Two Matches alike but for the target's hands: the Nailer and the AK, or nothing.
        SwitchMatch armed(content);
        SwitchMatch empty(content);
        const K::EntityId shooter = armed.AddPlayer({5, 0, 3}, 0.0F, Both());
        const K::EntityId target = armed.AddPlayer({5, 0, 6}, std::numbers::pi_v<float>, Both());
        REQUIRE(empty.AddPlayer({5, 0, 3}, 0.0F, Both()) == shooter);
        REQUIRE(empty.AddPlayer({5, 0, 6}, std::numbers::pi_v<float>, List{}) == target);
        armed.Run(8);
        empty.Run(8);
        REQUIRE(armed.Now() == empty.Now());
        REQUIRE(PW::HeldWeapon(empty.World(), target) == 0U);
        // The shapes on the target this step or the next (the step the shot is judged at) as if it had held the Nailer
        // all along, and nothing: the holding as sim::AnimationInput counts it (0 none, the weapon table's index + 1;
        // the Nailer is the first), not as the World computes it.
        constexpr std::uint32_t kNailer = 1;
        constexpr std::uint32_t kNothing = 0;
        std::vector<std::vector<object_fps_pvp::character::HitShape>> nailer, own;
        for (const std::uint64_t tick : {armed.Now(), armed.Now() + 1}) {
            nailer.push_back(ShapesHeldAlong(armed.World(), target, tick, kNailer));
            own.push_back(ShapesHeldAlong(empty.World(), target, tick, kNothing));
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
        CHECK_MESSAGE(onArmed.kind == sim::ShotHitKind::Body, "[tp-judge-set] the Nailer's head is met");
        CHECK_MESSAGE(onArmed.part == PartNamed("head"), "[tp-judge-set]");
        CHECK_MESSAGE(empty.World().Get<PW::ShotRecord>(shooter)->kind != sim::ShotHitKind::Body,
                      "[tp-judge-set] the empty hand's pose has nothing there");
    }
}

TEST_CASE("world: the Match judges a shot on the pose of a player punching: its head where the punch's clip has put it") {
    // Two Matches alike but for the target's punch (empty-handed: its fists), thrown at nobody (3 m: past their reach).
    SwitchMatch punching;
    SwitchMatch standing;
    const K::EntityId shooter = punching.AddPlayer({5, 0, 3}, 0.0F, Both());
    const K::EntityId target = punching.AddPlayer({5, 0, 6}, std::numbers::pi_v<float>, List{});
    REQUIRE(standing.AddPlayer({5, 0, 3}, 0.0F, Both()) == shooter);
    REQUIRE(standing.AddPlayer({5, 0, 6}, std::numbers::pi_v<float>, List{}) == target);
    punching.Run(8);
    standing.Run(8);
    punching.Steer(target, Pressing(PW::kPressFire, std::numbers::pi_v<float>));
    punching.Run(1);
    punching.Steer(target, Input(std::numbers::pi_v<float>));
    standing.Run(1);
    REQUIRE(punching.Combat(target).shots == 1U);
    REQUIRE(standing.Combat(target).shots == 0U);
    REQUIRE(punching.Combat(shooter).hp == standing.Combat(shooter).hp);
    const PW::GameRules& rules = *punching.World().Resource<PW::GameRules>();
    const std::uint32_t fists = PW::HoldingOf(rules.defaultWeapon);
    // Within the punch's span: the first step whose head a ray meets clear of the standing pose's shapes.
    std::optional<PW::PlayerInput> aim;
    for (int step = 0; step < 24 && !aim; ++step) {
        REQUIRE(punching.Now() == standing.Now());
        std::vector<std::vector<object_fps_pvp::character::HitShape>> punch, stand;
        for (const std::uint64_t tick : {punching.Now(), punching.Now() + 1}) {
            punch.push_back(ShapesOf(punching.World(), target, tick, fists));
            stand.push_back(ShapesOf(standing.World(), target, tick, fists));
        }
        aim = AimBetween(punching.World(), shooter, punch, stand);
        if (!aim) {
            punching.Run(1);
            standing.Run(1);
        }
    }
    REQUIRE_MESSAGE(aim.has_value(), "[pvp-punch-pose-judged] a ray through the punching head clear of the standing pose");
    PW::PlayerInput fire = *aim;
    fire.Press(PW::kPressFire, true);
    for (SwitchMatch* match : {&punching, &standing}) {
        match->Steer(shooter, fire);
        match->Run(1);
        match->Steer(shooter, *aim);
    }
    REQUIRE(punching.Combat(shooter).shots == 1U);
    REQUIRE(standing.Combat(shooter).shots == 1U);
    const PW::ShotRecord& onPunching = *punching.World().Get<PW::ShotRecord>(shooter);
    CHECK_MESSAGE(onPunching.kind == sim::ShotHitKind::Body, "[pvp-punch-pose-judged] the punching head is met");
    CHECK_MESSAGE(onPunching.part == PartNamed("head"), "[pvp-punch-pose-judged]");
    CHECK_MESSAGE(standing.World().Get<PW::ShotRecord>(shooter)->kind != sim::ShotHitKind::Body,
                  "[pvp-punch-pose-judged] the standing pose has nothing there");
}

TEST_CASE("world: the Match judges a shot on the lowered pose of a player putting its weapon away, or keeping it down as it uses an item") {
    auto content = std::make_shared<PW::GameContent>(*ShippedContent());
    for (sim::ItemDefinition& item : content->items) {
        if (item.id == "nail_ammo") item.take = sim::ItemTake{.seconds = 60.0, .walk = 1000, .hp = 1, .gives = {}, .cures = {}};
    }
    bool uses = false;
    SUBCASE("a change of weapons") {}
    SUBCASE("a use") { uses = true; }
    SwitchMatch match(content);
    const K::EntityId shooter = match.AddPlayer({5, 0, 3}, 0.0F, Both());
    const K::EntityId target = match.AddPlayer({5, 0, 6}, std::numbers::pi_v<float>, Both());
    match.Run(8);
    const std::uint64_t hide = Ticks(RulesOf("nailer_v2").hideSeconds);
    if (uses) {
        const K::EntityId nails = match.InSlot(target, 3);
        *match.World().GetMut<PW::ItemUse>(target) = PW::ItemUse{nails, match.World().Get<PW::Item>(nails)->definition, match.Now(), match.Now() + Ticks(60.0)};
        // Long since put away.
        match.RunTo(match.Now() + hide + 30);
    } else {
        match.Steer(target, Selecting(2, std::numbers::pi_v<float>));
        match.Run(1);
        const std::uint64_t since = match.Now();
        REQUIRE(match.Active(target).target == 2U);
        match.Steer(target, Input(std::numbers::pi_v<float>));
        // Near the end of putting the Nailer away: the upper body most of the way to the lowered pose.
        match.RunTo(since + hide - 3);
    }
    const PW::HeldChange change = HeldPoseOf(match.World(), target).change;
    REQUIRE(change.changing != uses);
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
    CHECK_MESSAGE(record.kind == sim::ShotHitKind::Body, "[tp-judge-change] the lowered head is met");
    CHECK_MESSAGE(record.part == PartNamed("head"), "[tp-judge-change]");
}

TEST_CASE("world: a change of weapons puts the one in hand away, then takes the other out; no shot and no reload until it is ready") {
    SwitchMatch match;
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
    CHECK_MESSAGE(match.Active(a) == (PW::ActiveItem{2, 2, began, began + hide + draw}), "[ws-put-away]");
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

TEST_CASE("world: a change of weapons stops the reload of the one in hand: its magazine and the carried rounds untouched") {
    SwitchMatch match;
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

TEST_CASE("world: a respawn puts the first weapon slot in hand, the change under way or done forgotten") {
    SwitchMatch match;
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
    CHECK_MESSAGE(match.Active(a) == (PW::ActiveItem{1, 1, 0, 0}), "[ws-respawn-first]");
    // Under way: dead while putting the Nailer away.
    match.Steer(a, Selecting(2));
    match.Run(1);
    match.Steer(a, Input());
    REQUIRE(match.Active(a).target == 2U);
    match.Kill(a);
    match.Run(8);
    REQUIRE(match.Combat(a).life == sim::LifeState::Alive);
    CHECK_MESSAGE(match.Active(a) == (PW::ActiveItem{1, 1, 0, 0}), "[ws-respawn-first] the change forgotten");
}

TEST_CASE("world: a change whose slot no longer holds a weapon when the one in hand is put away ends where it began") {
    SwitchMatch match;
    const K::EntityId a = match.AddPlayer({5, 0, 3}, 0.0F, Both());
    match.Steer(a, Selecting(2));
    match.Run(1);
    const std::uint64_t began = match.Now();
    REQUIRE(match.Active(a).target == 2U);
    match.Steer(a, Input());
    match.World().Despawn(match.InSlot(a, 2));
    match.RunTo(began + Ticks(RulesOf("nailer_v2").hideSeconds));
    CHECK_MESSAGE(match.Active(a) == (PW::ActiveItem{1, 1, began, 0}), "[ws-target-gone] the Nailer still in hand, no change under way");
    match.Steer(a, Pressing(PW::kPressFire));
    match.Run(1);
    CHECK_MESSAGE(match.Combat(a).shots == 1U, "[ws-target-gone] ready again");
}

// As net gives a Client a weapon new to it: its timing first, what it is and where it is after.
TEST_CASE("world: a weapon known by its timing alone: an empty slot is not judged until it is known, and then as it is, wherever it went") {
    SwitchMatch match;
    const K::EntityId a = match.AddPlayer({5, 0, 3}, 0.0F, Both());
    constexpr K::EntityId kComing = 7'400'001;
    const auto known = [&](const auto& where) {
        match.World().Insert(kComing, PW::Item{*PW::FindItem(*match.World().Resource<PW::GameRules>(), "patchwood_ak")});
        match.World().Insert(kComing, PW::Magazine{9});
        match.World().Insert(kComing, where);
    };
    // slot: the one the hand waits for; without: the hand's slot when no weapon comes into that one.
    const auto ends = [&](const std::uint32_t slot, const std::uint32_t without) {
        REQUIRE(match.InSlot(a, slot) == 0U);
        SUBCASE("it is that slot's") {
            known(PW::ItemIn{a, slot});
            match.Run(2);
            CHECK_MESSAGE((match.Active(a).slot == slot && !match.Active(a).Changing() && PW::HeldWeapon(match.World(), a) == kComing), "[pvp-hand-coming] in hand");
        }
        SUBCASE("it lies on the ground") {
            known(PW::OnGround{{9.0F, 0.0F, 9.0F}, 0.0F});
            match.Run(2);
            CHECK_MESSAGE((match.Active(a).slot == without && !match.Active(a).Changing()), "[pvp-hand-coming] on the ground: " << match.Active(a).slot);
        }
        SUBCASE("it is gone before it was known") {
            match.World().Despawn(kComing);
            match.Run(2);
            CHECK_MESSAGE((match.Active(a).slot == without && !match.Active(a).Changing()), "[pvp-hand-coming] gone: " << match.Active(a).slot);
        }
    };
    SUBCASE("the slot in hand") {
        match.World().Insert(kComing, PW::WeaponTiming{});
        match.World().Despawn(match.InSlot(a, 1));
        match.Run(5);
        CHECK_MESSAGE(match.Active(a) == PW::ActiveItem::Holding(1), "[pvp-hand-coming] not judged empty");
        ends(1, 0);
    }
    SUBCASE("the slot it changes to") {
        match.Steer(a, Selecting(2));
        match.Run(1);
        match.Steer(a, Input());
        match.World().Insert(kComing, PW::WeaponTiming{});
        match.World().Despawn(match.InSlot(a, 2));
        match.Run(static_cast<int>(Ticks(RulesOf("nailer_v2").hideSeconds)) + 5);
        CHECK_MESSAGE((match.Active(a).slot == 1U && match.Active(a).target == 2U), "[pvp-hand-coming] the change waits");
        ends(2, 1);
    }
}

TEST_CASE("world: a select of the slot in hand, an empty slot, a slot of no weapon or one the character lacks changes nothing") {
    SwitchMatch match;
    // One weapon: only the Nailer (slot 1) and nails (slot 3).
    const K::EntityId one = match.AddPlayer({5, 0, 3}, 0.0F, {{"nailer_v2", "primary", 12, 0}, {"nail_ammo", "pocket_1", 0, 60}});
    // None: nails only.
    const K::EntityId none = match.AddPlayer({3, 0, 3}, 0.0F, {{"nail_ammo", "pocket_1", 0, 60}});
    // The other's weapon in hand, AK, so the select of slot 2 meets the change rules too.
    const K::EntityId two = match.AddPlayer({7, 0, 3}, 0.0F, Both());
    REQUIRE(match.Active(one) == (PW::ActiveItem{1, 1, 0, 0}));
    REQUIRE(match.Active(none) == (PW::ActiveItem{0, 0, 0, 0}));
    for (const std::uint8_t slot : {std::uint8_t{1}, std::uint8_t{2}, std::uint8_t{3}, std::uint8_t{7}}) {
        CAPTURE(static_cast<int>(slot));
        match.Steer(one, Selecting(slot));
        match.Steer(none, Selecting(slot));
        match.Run(2);
        CHECK_MESSAGE(match.Active(one) == (PW::ActiveItem{1, 1, 0, 0}), "[ws-one-weapon] one weapon: no change");
        CHECK_MESSAGE(match.Active(none) == (PW::ActiveItem{0, 0, 0, 0}), "[ws-empty-hand] no weapon: no change");
    }
    // The default weapon already in hand: its select changes nothing either.
    match.Steer(none, Selecting(PW::kSelectDefaultWeapon));
    match.Run(2);
    CHECK_MESSAGE(match.Active(none) == (PW::ActiveItem{0, 0, 0, 0}), "[ws-holster-in-hand] the default weapon in hand: no change");
    // Two weapons: the slot in hand, the pockets, past the character's slots.
    for (const std::uint8_t slot : {std::uint8_t{1}, std::uint8_t{3}, std::uint8_t{4}, std::uint8_t{5}, std::uint8_t{7}}) {
        CAPTURE(static_cast<int>(slot));
        match.Steer(two, Selecting(slot));
        match.Run(2);
        CHECK_MESSAGE(match.Active(two) == (PW::ActiveItem{1, 1, 0, 0}), "[ws-ignore]");
    }
    // The empty-handed player fires its default weapon (the fists, no rounds) and does not reload: the nails stay.
    match.Steer(none, Pressing(PW::kPressFire));
    match.Run(3);
    CHECK_MESSAGE(match.Combat(none).shots == 1U, "[ws-empty-hand] the default weapon fires");
    CHECK_MESSAGE(match.Active(none) == (PW::ActiveItem{0, 0, 0, 0}), "[ws-empty-hand]");
    CHECK_MESSAGE(match.StackIn(none, 3) == std::optional<std::uint32_t>{60}, "[ws-empty-hand] no rounds taken");
}

namespace {

// The default weapon's rules (the fists, GameRules::defaultWeapon).
sim::WeaponRules DefaultRules() {
    const PW::GameContent& content = *ShippedContent();
    return content.weapons.at(content.defaultWeapon).rules;
}

} // namespace

TEST_CASE("world: the holster puts the weapon in hand away, then takes the default weapon out; no shot meanwhile, then it punches") {
    // One weapon and two (P5): the rules read the slot in hand, not how many weapons there are.
    for (const auto& [name, list] : std::vector<std::pair<std::string, List>>{
             {"one", {{"nailer_v2", "primary", 12, 0}, {"nail_ammo", "pocket_1", 0, 60}}}, {"two", Both()}}) {
        CAPTURE(name);
        SwitchMatch match;
        const K::EntityId a = match.AddPlayer({5, 0, 3}, 0.0F, list);
        REQUIRE_MESSAGE(match.Active(a) == PW::ActiveItem::Holding(1), "[ws-entry-holding] the first weapon in hand, no change under way");
        const std::uint64_t hide = Ticks(RulesOf("nailer_v2").hideSeconds);
        const std::uint64_t draw = Ticks(DefaultRules().drawSeconds);
        match.Steer(a, Selecting(PW::kSelectDefaultWeapon));
        match.Run(1);
        const std::uint64_t began = match.Now();
        CHECK_MESSAGE(match.Active(a) == (PW::ActiveItem{1, 0, began, 0}), "[ws-holster-start] the Nailer in hand, going to the default weapon");
        CHECK_MESSAGE(!match.Active(a).Ready(match.Now()), "[ws-holster-start] not ready while changing");
        const HeldPose hiding = HeldPoseOf(match.World(), a);
        CHECK_MESSAGE(hiding.change.changing, "[ws-holster-changing] changing to slot 0 is changing");
        const sim::AnimationInput posed = PW::AnimationInputOf(*match.World().Get<PW::Owner>(a), *match.World().Get<PW::PlayerBody>(a),
                                                               match.Combat(a), *match.World().Get<PW::HitLog>(a), {}, match.Now(),
                                                               static_cast<std::uint64_t>(kStep), hiding.change, hiding.holding);
        CHECK_MESSAGE(posed.hideStart.has_value(), "[ws-holster-changing] the clips put the Nailer away");
        // Putting the Nailer away: no shot.
        match.Steer(a, Pressing(PW::kPressFire));
        match.RunTo(began + hide - 1);
        CHECK_MESSAGE(match.Combat(a).shots == 0U, "[ws-holster-hide-no-fire]");
        CHECK(match.Active(a).slot == 1U);
        match.Run(1);
        CHECK_MESSAGE(match.Active(a) == (PW::ActiveItem{0, 0, began, began + hide + draw}), "[ws-holster-put-away] the default weapon in hand");
        // Taking the fists out: no punch; then one, on the fists' rules, with no round taken.
        match.RunTo(began + hide + draw - 1);
        CHECK_MESSAGE(match.Combat(a).shots == 0U, "[ws-holster-draw-no-fire]");
        match.Run(1);
        CHECK_MESSAGE(match.Combat(a).shots == 1U, "[ws-holster-punch] ready at its tick");
        CHECK_MESSAGE(match.RoundsIn(a, 1) == 12U, "[ws-holster-punch] the Nailer's magazine untouched");
        // Back to the Nailer: the fists put away over their own hide seconds.
        match.Steer(a, Selecting(1));
        match.Run(1);
        const std::uint64_t back = match.Now();
        match.Steer(a, Input());
        match.RunTo(back + Ticks(DefaultRules().hideSeconds) - 1);
        CHECK_MESSAGE(match.Active(a).slot == 0U, "[ws-holster-back] the fists put away over their hide seconds");
        match.Run(1);
        CHECK_MESSAGE(match.Active(a) == (PW::ActiveItem{1, 1, back, match.Now() + Ticks(RulesOf("nailer_v2").drawSeconds)}),
                      "[ws-holster-back] the Nailer taken out");
    }
}

TEST_CASE("world: the holster stops the reload of the weapon in hand; a respawn puts the first weapon in hand again") {
    SwitchMatch match;
    List list = Both();
    list[0].rounds = 5;
    const K::EntityId a = match.AddPlayer({5, 0, 3}, 0.0F, list);
    match.Steer(a, Pressing(PW::kPressReload));
    match.Run(1);
    const K::EntityId nailer = match.InSlot(a, 1);
    const std::uint64_t reloadEnd = match.World().Get<PW::WeaponTiming>(nailer)->reloadEndTick;
    REQUIRE(reloadEnd != 0U);
    match.Steer(a, Selecting(PW::kSelectDefaultWeapon));
    match.Run(1);
    CHECK_MESSAGE(match.World().Get<PW::WeaponTiming>(nailer)->reloadEndTick == 0U, "[ws-holster-stops-reload]");
    match.Steer(a, Input());
    match.RunTo(reloadEnd + 4);
    CHECK_MESSAGE(match.RoundsIn(a, 1) == 5U, "[ws-holster-stops-reload] nothing loaded");
    CHECK_MESSAGE(match.StackIn(a, 3) == std::optional<std::uint32_t>{60}, "[ws-holster-stops-reload] no nail taken");
    REQUIRE(match.Active(a).slot == 0U);
    // Holstered, then dead: the respawn is not where it was left.
    match.Kill(a);
    match.Run(8);
    REQUIRE(match.Combat(a).life == sim::LifeState::Alive);
    CHECK_MESSAGE(match.Active(a) == PW::ActiveItem::Holding(1), "[ws-holster-respawn] the first weapon again");
}

TEST_CASE("world: a select while the weapon in hand is put away changes nothing; one while the next is taken out changes again") {
    SwitchMatch match;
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

TEST_CASE("world: an automatic weapon fires on its cooldown while Fire is held; the Nailer fires once for a press, held or not") {
    SwitchMatch match;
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

TEST_CASE("world: three weapons: each slot that holds one can be changed to; the rules know no count of weapons") {
    auto content = std::make_shared<PW::GameContent>(*ShippedContent());
    auto& slots = PlayerKindOf(*content).equipmentSlots;
    const std::size_t shipped = slots.size();
    slots.push_back({"sidearm", "sidearm", true});
    sim::ItemDefinition pistol = content->items.front();
    pistol.id = "pistol";
    pistol.slots = {"sidearm"};
    content->items.push_back(pistol);
    SwitchMatch match(content);
    List list = Both();
    list.push_back({"pistol", "sidearm", 12, 0});
    const K::EntityId a = match.AddPlayer({5, 0, 3}, 0.0F, list);
    const std::uint32_t sidearm = static_cast<std::uint32_t>(slots.size());
    REQUIRE(sidearm == shipped + 1);  // after the shipped slots
    REQUIRE(match.InSlot(a, sidearm) != 0);
    for (const std::uint32_t slot : {sidearm, 2U, 1U}) {
        CAPTURE(slot);
        match.Steer(a, Selecting(static_cast<std::uint8_t>(slot)));
        match.Run(1);
        match.Steer(a, Input());
        match.RunTo(match.Now() + Ticks(1.5));
        CHECK_MESSAGE(match.Active(a).slot == slot, "[ws-any-count]");
        CHECK(match.Active(a).target == slot);
    }
}

// The user's decision of 2026-12-22: the weapon slots are alike, only the key that takes the weapon out differs.
TEST_CASE("world: weapon slots: any weapon in either, the same one in both; a select goes by the slot; each its own rounds") {
    SwitchMatch match;
    const K::EntityId swapped = match.AddPlayer({5, 0, 3}, 0.0F, {{"patchwood_ak", "primary", 30, 0}, {"nailer_v2", "secondary", 12, 0}});
    const K::EntityId twins = match.AddPlayer({8, 0, 3}, 0.0F, {{"nailer_v2", "primary", 5, 0}, {"nailer_v2", "secondary", 9, 0}});
    REQUIRE_MESSAGE((match.InSlot(swapped, 1) != 0 && match.InSlot(swapped, 2) != 0), "[pvp-weapon-slots-alike] each in the other's slot");
    REQUIRE_MESSAGE((match.InSlot(twins, 1) != 0 && match.InSlot(twins, 2) != 0), "[pvp-weapon-slots-alike] the same in both");
    CHECK_MESSAGE((match.Active(swapped).slot == 1U && match.Active(twins).slot == 1U), "[pvp-weapon-slots-alike] the first slot's at the entry");
    for (const std::uint32_t slot : {2U, 1U, 2U}) {
        CAPTURE(slot);
        for (const K::EntityId player : {swapped, twins}) match.Steer(player, Selecting(static_cast<std::uint8_t>(slot)));
        match.Run(1);
        for (const K::EntityId player : {swapped, twins}) match.Steer(player, Input());
        match.RunTo(match.Now() + Ticks(1.5));
        CHECK_MESSAGE((match.Active(swapped).slot == slot && match.Active(twins).slot == slot), "[pvp-weapon-slots-alike] by the slot");
    }
    // The second slot's in hand: it alone fires.
    match.Steer(twins, Pressing(PW::kPressFire));
    match.Run(2);
    match.Steer(twins, Input());
    match.Run(2);
    CHECK_MESSAGE((match.RoundsIn(twins, 1) == 5U && match.RoundsIn(twins, 2) == 8U), "[pvp-weapon-slots-alike] its own rounds");
}

TEST_CASE("world: a weapon in a pocket is carried, not held: not at the entry, by a select or at a respawn, until it is moved to a weapon slot") {
    SwitchMatch match;
    const K::EntityId a = match.AddPlayer({5, 0, 3}, 0.0F, {{"nailer_v2", "pocket_1", 7, 0}, {"nail_ammo", "pocket_2", 0, 60}});
    const K::EntityId gun = match.InSlot(a, 3);
    REQUIRE(gun != 0);
    CHECK_MESSAGE(match.Active(a) == PW::ActiveItem::Holding(0), "[pvp-invui-wield-entry] the default weapon in hand");
    match.Steer(a, Selecting(3));
    match.Run(2);
    CHECK_MESSAGE(match.Active(a) == PW::ActiveItem::Holding(0), "[pvp-invui-wield-select] its slot selected: no change");
    CHECK_MESSAGE(match.RoundsIn(a, 3) == 7U, "[pvp-invui-wield-entry] its rounds as they were");
    match.Steer(a, Input());
    match.Kill(a);
    match.Run(8);
    REQUIRE(match.Combat(a).life == sim::LifeState::Alive);
    CHECK_MESSAGE(match.Active(a).slot == 0U, "[pvp-invui-wield-respawn] the default weapon in hand");
    // The same gun in a weapon slot: selected, it is taken out.
    match.World().Insert(gun, PW::ItemIn{a, 1});
    match.Steer(a, Selecting(1));
    match.Run(1);
    match.Steer(a, Input());
    match.RunTo(match.Now() + Ticks(1.5));
    CHECK_MESSAGE(match.Active(a).slot == 1U, "[pvp-invui-wield-select] in primary it is held");
}

TEST_CASE("world: changing weapons over and over, dying and respawning, moves no item and makes or removes none") {
    SwitchMatch match;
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

// ---- What a Client predicts and sees

TEST_CASE("world: a Client predicts its own change of weapons and the AK's shots as the Match judges them; the other Client sees the change") {
    std::map<std::uint64_t, List> carried;
    for (std::uint64_t user = 1; user <= 2; ++user) carried[user] = Both();
    Session session(2, 4, 0, ShippedContent(), {}, 60, std::nullopt, nullptr, Survival(), {}, carried);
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

TEST_CASE("world: the other Client poses a player changing weapons on the Match's inputs: its set and its change, each phase") {
    std::map<std::uint64_t, List> carried;
    for (std::uint64_t user = 1; user <= 2; ++user) carried[user] = Both();
    Session session(2, 4, 0, ShippedContent(), {}, 60, std::nullopt, nullptr, Survival(), {}, carried);
    session.Frames(90);
    K::World& match = session.Match();
    K::World& other = session.Client(1);
    const K::EntityId one = PlayerOf(match, 1);
    REQUIRE(one != 0);
    const float yaw = match.Get<PW::PlayerBody>(one)->yaw;
    const std::uint64_t hide = Ticks(RulesOf("nailer_v2").hideSeconds);
    const std::uint64_t draw = Ticks(RulesOf("patchwood_ak").drawSeconds);
    // What the body's pose reads of the weapon in hand (its set and the change's moments), each end from its own
    // state: the same. The pose the other Client shows from them: ClientTests' [tp-client-lowered].
    const auto same = [&](const std::string& phase) {
        CAPTURE(phase);
        const HeldPose atMatch = HeldPoseOf(match, one);
        const HeldPose atOther = HeldPoseOf(other, one);
        CHECK_MESSAGE(atOther.holding == atMatch.holding, "[tp-ends-same] the set");
        CHECK_MESSAGE(atOther.change == atMatch.change, "[tp-ends-same] the change of weapons");
        return atMatch;
    };
    const HeldPose before = same("before");
    CHECK(before.holding == 1U);
    CHECK(!before.change.changing);
    session.Frame({Selecting(2, yaw)});
    // The Match takes the select a few steps later (the input's way there): the change begins on its tick.
    for (int frame = 0; frame < 30 && !match.Get<PW::ActiveItem>(one)->Changing(); ++frame) session.Frame({Input(yaw)});
    REQUIRE(match.Get<PW::ActiveItem>(one)->target == 2U);
    const std::uint64_t began = match.Get<PW::ActiveItem>(one)->since;
    // Halfway through putting the Nailer away, halfway through taking the AK out, and once it is out.
    session.Frames(static_cast<int>(began + hide / 2 - TickOf(match)), {Input(yaw)});
    const HeldPose hiding = same("putting away");
    CHECK_MESSAGE(hiding.holding == 1U, "[tp-ends-same] the Nailer's set while it is put away");
    CHECK(hiding.change.changing);
    session.Frames(static_cast<int>(began + hide + draw / 2 - TickOf(match)), {Input(yaw)});
    const HeldPose drawing = same("taking out");
    CHECK_MESSAGE(drawing.holding == 2U, "[tp-ends-same] the AK's set while it is taken out");
    CHECK(drawing.change.readyTick == began + hide + draw);
    session.Frames(static_cast<int>(draw), {Input(yaw)});
    const HeldPose after = same("after");
    CHECK(after.holding == 2U);
}
