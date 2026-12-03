// The interaction (interact-door declaration section 2), from outside: a lone Match registers the test's own scene kind
// ("tap": its System reads Interacted, as a kind of target does) in place of the shipped kinds, on arenas without a
// scene. A player looks along +Z at a test target (Interactable, a box collider) and presses E (kPressInteract). The
// mode tap_on reaches 2 m, core_pvp the shipped 1.5 m.
#include <doctest/doctest.h>

#include "WorldTestSupport.hpp"

#include "object_fps_pvp/world/Interaction.hpp"
#include "object_fps_pvp/world/SceneKinds.hpp"

#include "engine/authority/Consistency.hpp"
#include "engine/authority/Registrations.hpp"
#include "engine/physics_3d/Collider.hpp"
#include "engine/physics_3d/Shapes.hpp"
#include "engine/transform/Transform.hpp"

#include <vector>

using namespace object_fps_pvp::test;
namespace sim = object_fps_pvp::sim;

namespace {

namespace A = GYO::Engine::Authority;
namespace P = GYO::Engine::Physics3d;
namespace T = GYO::Engine::Transform;

// What the test's kind saw (the test's own bookkeeping).
struct Taps final {
    std::vector<PW::Interacted> seen;
};
void HashValue(K::Hasher&, const Taps&) {}

K::SystemResult CountTaps(K::MessageReader<PW::Interacted> interacted, K::ResMut<Taps> taps) {
    for (const PW::Interacted* one : interacted.Read()) taps->seen.push_back(*one);
    return {};
}

PW::SceneKind TapKind() {
    PW::SceneKind kind;
    kind.name = "tap";
    kind.build = [](O::WorldSetup& setup) {
        setup.Registrar().Resource<Taps>({.name = "Taps"});
        K::SystemOptions count;
        count.name = "CountTaps";
        K::Mount mount;
        mount.schedule = std::string(O::DefaultSchedules::fixed);
        mount.stage = std::string(O::DefaultSchedules::postUpdate);
        mount.after = {PW::kJudgeInteractions};
        count.mounts.push_back(std::move(mount));
        setup.Registrar().AddSystem<&CountTaps>(std::move(count));
        setup.Prepare([](K::World& world) -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
            world.SetResource(Taps{});
            return {};
        });
    };
    // A test kind places nothing of its own.
    kind.readScene = [](const GYO::Engine::Json::ObjectView&, const PW::ItemTables&, std::string&) { return std::optional<PW::SceneData>{PW::SceneData{}}; };
    return kind;
}

// The shipped content with the tap kind in place of the shipped kinds and no scene; modes core_pvp (the shipped rules)
// and tap_on (reach 2 m).
std::shared_ptr<const PW::GameContent> WithTap() {
    static const std::shared_ptr<const PW::GameContent> content = [] {
        auto copy = std::make_shared<PW::GameContent>(*ShippedContent());
        copy->kinds = {TapKind()};
        copy->scenes.assign(copy->arenas.size(), PW::SceneContent{});
        ModeFolder folder;
        folder.Write("rules/reach_2.json", R"({"version": 1, "reach": 2.0, "ground_item_reach": 2.0})");
        folder.Modes({{"core.json", ModeText("core_pvp")},
                      {"tap.json", ModeText("tap_on", R"({"movement": "rules/movement_rules.json", "death": "rules/death_rules.json", "interaction": "rules/reach_2.json"})")}});
        std::string error;
        auto modes = PW::LoadModes(folder.root.string(), copy->arenas, copy->weapons, copy->items, error);
        REQUIRE_MESSAGE(modes.has_value(), error);
        copy->modes = std::move(*modes);
        return copy;
    }();
    return content;
}

constexpr K::EntityId kTarget = 6'000'001;
constexpr K::EntityId kScreen = 6'000'002;

// A lone Match in a mode of WithTap(), with test targets.
struct Lone : PlayedMatch {
    explicit Lone(const std::size_t mode, std::shared_ptr<const PW::GameContent> content = WithTap()) : PlayedMatch(std::move(content), mode) {}
    // A box at the eye's height of a player standing at feet, `ahead` metres along +Z.
    void Box(const K::EntityId id, const Math::Vec3 feet, const float ahead, const bool interactable) {
        const PW::GameRules& rules = *World().Resource<PW::GameRules>();
        const float eye = sim::EyeHeight(rules.body, false);
        World().Insert(id, P::Collider{P::Shape{P::Cuboid{{0.3F, 0.3F, 0.05F}}}});
        World().Insert(id, T::Transform{Math::Vec3{feet.x, feet.y + eye, feet.z + ahead}});
        if (interactable) World().Insert(id, PW::Interactable{});
    }
    const std::vector<PW::Interacted>& Seen() { return World().Resource<Taps>()->seen; }
};

constexpr Math::Vec3 kFeet{5.0F, 0.0F, 5.0F};

} // namespace

TEST_CASE("world: interaction: E at a target within reach is one Interacted for that player and target") {
    Lone lone(1);
    const K::EntityId player = lone.AddPlayer(kFeet);
    lone.Box(kTarget, kFeet, 1.0F, true);
    lone.Run(2);
    REQUIRE(lone.Seen().empty());
    lone.Tap(player);
    REQUIRE_MESSAGE(!lone.Seen().empty(), "[pvp-interact-hit] looking at a target within reach, E interacts");
    CHECK_MESSAGE(lone.Seen().front().actor == player, "[pvp-interact-hit] the actor is the player");
    CHECK_MESSAGE(lone.Seen().front().target == kTarget, "[pvp-interact-hit] the target is the one looked at");
    CHECK(lone.Seen().front().tick > 0);
    REQUIRE(lone.World().Resource<PW::InteractionRules>() != nullptr);
    CHECK_MESSAGE(lone.World().Resource<PW::InteractionRules>()->reach == doctest::Approx(2.0F), "the mode's interaction rules are put");
}

TEST_CASE("world: interaction: a target beyond reach, behind a collider that is not Interactable, or not pressed, is not used") {
    SUBCASE("beyond reach") {
        Lone lone(1);
        const K::EntityId player = lone.AddPlayer(kFeet);
        lone.Box(kTarget, kFeet, 2.6F, true);
        lone.Tap(player);
        CHECK_MESSAGE(lone.Seen().empty(), "[pvp-interact-reach] a target beyond the rules' reach is not used");
    }
    SUBCASE("behind another collider") {
        Lone lone(1);
        const K::EntityId player = lone.AddPlayer(kFeet);
        lone.Box(kScreen, kFeet, 0.6F, false);
        lone.Box(kTarget, kFeet, 1.2F, true);
        lone.Tap(player);
        CHECK_MESSAGE(lone.Seen().empty(), "[pvp-interact-wall] the first collider the view meets is not Interactable: nothing");
    }
    SUBCASE("another key") {
        Lone lone(1);
        const K::EntityId player = lone.AddPlayer(kFeet);
        lone.Box(kTarget, kFeet, 1.0F, true);
        lone.Tap(player, PW::kPressReload);
        lone.Tap(player, PW::kPressFire);
        lone.Tap(player, PW::kPressJump);
        CHECK_MESSAGE(lone.Seen().empty(), "[pvp-interact-key] reload, fire and jump do not interact");
    }
}

TEST_CASE("world: interaction: a dead player does not interact") {
    Lone lone(1);
    const K::EntityId player = lone.AddPlayer(kFeet);
    lone.Box(kTarget, kFeet, 1.0F, true);
    lone.World().GetMut<PW::PlayerCombat>(player)->life = sim::LifeState::Dead;
    lone.World().GetMut<PW::PlayerCombat>(player)->respawnTick = ~std::uint64_t{0};
    lone.Tap(player);
    CHECK_MESSAGE(lone.Seen().empty(), "[pvp-interact-dead] a dead player does not interact");
}

TEST_CASE("world: interaction: before the start E does nothing") {
    // A Match that waits for user 1, who never comes: the match is not started.
    auto content = WithTap();
    std::pair<N::MemoryLink, N::MemoryLink> links = N::MemoryLink::Pair({});
    auto clock = std::make_shared<N::NetTime>(0);
    auto product = BuildMatch(content, std::make_shared<N::MemoryLink>(links.first), std::make_shared<PW::Seats>(),
                              [c = clock] { return *c; }, 0, {1}, 60, 1);
    K::World& world = GameWorld(*product);
    REQUIRE(world.Resource<PW::MatchInfo>()->phase != PW::MatchPhase::Playing);
    const K::EntityId player = 5'000'001;
    PW::PlayerBody body;
    body.feet = kFeet;
    world.Insert(player, body);
    PW::PlayerCombat combat;
    combat.hp = ShippedContent()->character->stats.maximumHp;
    world.Insert(player, combat);
    PW::PlayerInput input;
    input.present = 1;
    input.Press(PW::kPressInteract, true);
    world.Insert(player, input);
    const PW::GameRules& rules = *world.Resource<PW::GameRules>();
    world.Insert(kTarget, P::Collider{P::Shape{P::Cuboid{{0.3F, 0.3F, 0.05F}}}});
    world.Insert(kTarget, T::Transform{Math::Vec3{kFeet.x, sim::EyeHeight(rules.body, false), kFeet.z + 1.0F}});
    world.Insert(kTarget, PW::Interactable{});
    for (int i = 0; i < 12; ++i) {
        REQUIRE(static_cast<bool>(product->RunFrame()));
        *clock += Ms(16);
    }
    CHECK_MESSAGE(world.Resource<Taps>()->seen.empty(), "[pvp-interact-before-start] before the start E does nothing");
}

TEST_CASE("world: interaction: on an arena without an Interactable, E does nothing: the step is the same as without E") {
    // The same steps with E pressed and without, in core_pvp on an arena without a scene: every decision datum but the
    // input is the same (the interaction runs in every World; with nothing to meet it writes nothing).
    Lone pressed(0);
    Lone plain(0);
    const K::EntityId a = pressed.AddPlayer(kFeet);
    const K::EntityId b = plain.AddPlayer(kFeet);
    REQUIRE(a == b);
    const auto rest = [](K::World& world) {
        const auto digest = A::Digest(world);
        REQUIRE(static_cast<bool>(digest));
        std::uint64_t input = 0;
        for (const A::DataRecord& record : world.Resource<A::AuthorityRegistry>()->data) {
            if (record.key == K::KeyOf<PW::PlayerInput>()) input += record.ops->digest(world, record.seq);
        }
        return *digest - input;
    };
    pressed.Press(a, PW::kPressInteract);
    plain.Release(b);
    for (int i = 0; i < 30; ++i) {
        pressed.Run(1);
        plain.Run(1);
        CAPTURE(i);
        REQUIRE_MESSAGE(rest(pressed.World()) == rest(plain.World()), "[pvp-interact-off] E changes no decision datum but the input");
    }
    CHECK_MESSAGE(pressed.Seen().empty(), "[pvp-interact-off] nothing to meet: no Interacted");
    REQUIRE(pressed.World().Resource<PW::InteractionRules>() != nullptr);
    CHECK_MESSAGE(pressed.World().Resource<PW::InteractionRules>()->reach == doctest::Approx(1.5F), "the shipped interaction rules are put");
}
