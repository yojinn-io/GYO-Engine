// The safehouse's base (safehouse phase 1 declaration, S1), from outside: the harm and teammate rules (whether a stage
// hurts the players, whether a team rule's players hurt each other), the shipped safehouse (its stage, its team rule,
// its expedition), the three scene kinds that stand in it (merchants, stash, deploy: world/Fixtures.hpp) and the deploy
// gate's count, which ends the leg once every connected player has set off.
#include <doctest/doctest.h>

#include "WorldTestSupport.hpp"

#include "object_fps_pvp/sim/CombatRules.hpp"
#include "object_fps_pvp/sim/DepartureRules.hpp"
#include "object_fps_pvp/sim/HarmRules.hpp"
#include "object_fps_pvp/sim/TeammateRules.hpp"
#include "object_fps_pvp/world/CarriedWire.hpp"
#include "object_fps_pvp/world/Fixtures.hpp"
#include "object_fps_pvp/world/Interaction.hpp"
#include "object_fps_pvp/world/Rules.hpp"
#include "object_fps_pvp/world/Scene.hpp"

#include "engine/physics_3d/Collider.hpp"
#include "engine/transform/Transform.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <string>

using namespace object_fps_pvp::test;
namespace sim = object_fps_pvp::sim;

namespace {

namespace P = GYO::Engine::Physics3d;
namespace T = GYO::Engine::Transform;

constexpr K::EntityId kMerchant = PW::SceneEntity(301);
constexpr K::EntityId kStash = PW::SceneEntity(401);
constexpr K::EntityId kGate = PW::SceneEntity(501);
// Looking along +X (sim::ViewDirection: yaw 0 looks along +Z).
constexpr float kAlongX = std::numbers::pi_v<float> / 2;

std::size_t Stage(const std::string& id) {
    const auto stage = ShippedContent()->FindStage(id);
    REQUIRE_MESSAGE(stage.has_value(), id);
    return *stage;
}

std::uint32_t MaximumHp() { return ShippedContent()->character->stats.maximumHp; }

PW::PlayerInput Look(const float yaw, const float pitch = 0.0F) {
    PW::PlayerInput input;
    input.present = 1;
    input.yaw = yaw;
    input.pitch = pitch;
    return input;
}

PW::PlayerInput Pressed(PW::PlayerInput input, const PW::PressKey key) {
    input.Press(key, true);
    return input;
}

// The rules a Match plays with a content's survival on a stage.
PW::PlayedRules Multi(const PW::GameContent& content, const std::size_t stage = 0) {
    return content.RulesOf(PW::WorldEnd::Match, Survival(), stage);
}

// ---- What a fall and a shot do (S1-c, S1-d): a lone Match on an arena, one player dropped from ten metres, another
// shot in the chest from five metres.

// The HP a player has left after a drop of ten metres on the safehouse arena's open floor.
std::uint32_t AfterFall(std::shared_ptr<const PW::GameContent> content, const std::size_t stage) {
    PlayedMatch match(std::move(content), Survival(), SafehouseArena(), {}, stage);
    const K::EntityId id = match.AddPlayer({9.0F, 10.0F, 4.0F});
    match.World().GetMut<PW::PlayerBody>(id)->grounded = 0;
    match.Steer(id, Look(0.0F));
    match.Run(64 * 3);
    REQUIRE(match.Body(id).grounded == 1);
    REQUIRE(match.Body(id).feet.y == doctest::Approx(0.0F).epsilon(0.02));
    return match.World().Get<PW::PlayerCombat>(id)->hp;
}

// One shot of A at B's chest, five metres along +Z on the safehouse arena's open floor: B's HP after it, A's record of
// it and B's.
struct Shot final {
    std::uint32_t hp = 0;
    PW::ShotRecord shot;
    std::uint32_t hits = 0;
};
Shot ShootOnce(std::shared_ptr<const PW::GameContent> content, const std::size_t stage) {
    PlayedMatch match(std::move(content), Survival(), SafehouseArena(), {}, stage);
    const K::EntityId a = match.AddPlayer({9.0F, 0.0F, 3.0F}, 0.0F);
    const K::EntityId b = match.AddPlayer({9.0F, 0.0F, 8.0F}, std::numbers::pi_v<float>);
    const float chest = -std::atan2(1.2F - 1.6F, 5.0F);
    match.Steer(a, Pressed(Look(0.0F, chest), PW::kPressFire));
    match.Run(1);
    match.Steer(a, Look(0.0F, chest));
    match.Run(2);
    REQUIRE(match.World().Get<PW::ShotRecord>(a)->target == b);
    return Shot{match.World().Get<PW::PlayerCombat>(b)->hp, *match.World().Get<PW::ShotRecord>(a), match.World().Get<PW::HitRecord>(b)->hits};
}

// The shipped content with the survival team rule's teammates rules said.
std::shared_ptr<const PW::GameContent> WithFriendlyFire(const bool friendlyFire) {
    auto copy = std::make_shared<PW::GameContent>(*ShippedContent());
    copy->rules.teamRules[Survival()].layer.tables.teammates.friendlyFire = friendlyFire;
    return copy;
}

// ---- The scene kinds (S1-e).

std::string FixtureData(const std::string& extra = "", const std::string& color = "[0.2, 0.6, 0.3]", const std::string& size = "[0.2, 2.2, 1.4]") {
    return R"({"at": [16.8, 0.0, 7.0], "yaw": 0.0, "size": )" + size + R"(, "color": )" + color + extra + "}";
}

std::string SceneOf(const std::string& kind, const std::string& data) {
    return R"({"version": 1, "id": "room", "objects": [{"id": 501, "set": ")" + kind + R"(", "data": )" + data + "}]}";
}

// Read against the shipped content's timelines (a gate's cutscene names one).
std::optional<PW::SceneContent> ReadScene(const std::string& text, std::string& error) {
    return PW::ParseScene(text, ShippedContent()->kinds, PW::SceneTables{{}, PW::KnownTimelines(ShippedContent()->timelines)}, error);
}

std::uint64_t DigestOf(const std::string& text) {
    std::string error;
    const auto scene = ReadScene(text, error);
    REQUIRE_MESSAGE(scene.has_value(), error);
    return PW::SceneDigest(*scene);
}

// ---- The deploy gate (S1-f): the shipped content with the safehouse arena furnished by a scene of the test's own, one
// gate (it stands at x 8.9 to 9.1, z 6.3 to 7.7, on the open floor), and players stood before it looking at it.

std::shared_ptr<const PW::GameContent> GateContent() {
    static const std::shared_ptr<const PW::GameContent> content = [] {
        auto copy = std::make_shared<PW::GameContent>(*ShippedContent());
        std::string error;
        auto scene = ReadScene(SceneOf("deploy", R"({"at": [9.0, 0.0, 7.0], "yaw": 0.0, "size": [0.2, 2.2, 1.4], "color": [0.2, 0.6, 0.3]})"), error);
        REQUIRE_MESSAGE(scene.has_value(), error);
        copy->scenes[SafehouseArena()] = std::move(*scene);
        return std::shared_ptr<const PW::GameContent>(std::move(copy));
    }();
    return content;
}
constexpr Math::Vec3 kBeforeGate{8.0F, 0.0F, 7.0F};

// A Local World of a content on the safehouse arena and stage, for user 9, its first frame run.
struct SafehouseLocal {
    std::unique_ptr<O::Product> product;
    K::EntityId player = 0;
    explicit SafehouseLocal(std::shared_ptr<const PW::GameContent> content) {
        O::ProductDescription description;
        description.name = "pvp-solo";
        ReadShippedMaps(description);
        description.worlds.push_back(Stepped(PW::LocalWorld(
            {.content = std::move(content), .arena = SafehouseArena(), .stage = Stage("safehouse"), .localUser = 9, .carried = {{9, {}}}})));
        auto built = O::Product::Build(std::move(description), O::MakeRegisteredUnits());
        REQUIRE_MESSAGE(static_cast<bool>(built), Reported(built));
        product = std::move(built).value();
        Generate(*product);
        REQUIRE(static_cast<bool>(product->RunFrame()));
        player = PlayerOf(World(), 9);
        REQUIRE(player != 0);
    }
    K::World& World() { return GameWorld(*product); }
    // One frame with the player's input (ready: the Local World plays it), looking along yaw.
    void Step(const float yaw, const bool interact = false) {
        PW::PlayerInput input = Look(yaw);
        input.Hold(PW::kHoldReady, true);
        if (interact) input.Press(PW::kPressInteract, true);
        World().Insert(player, input);
        REQUIRE(static_cast<bool>(product->RunFrame()));
    }
};

const PW::DeployState& Count(K::World& world) {
    const PW::DeployState* state = world.Get<PW::DeployState>(kGate);
    REQUIRE(state != nullptr);
    return *state;
}

bool SameCount(const PW::DeployState& state, const int ready, const int needed) { return state.ready == ready && state.needed == needed; }

// Two players before the gate of a content (the S1 cases: survival setting off together).
struct GateSession {
    Session session;
    K::EntityId one = 0;
    K::EntityId two = 0;

    explicit GateSession(const std::shared_ptr<const PW::GameContent>& content = Together(GateContent()))
        : session{2, 4, SafehouseArena(), content, {}, 60, std::nullopt, content, Survival(), {}, {}} {
        session.Frames(60);
        one = PlayerOf(session.Match(), 1);
        two = PlayerOf(session.Match(), 2);
        REQUIRE((one != 0 && two != 0));
        session.Match().GetMut<PW::PlayerBody>(one)->feet = kBeforeGate - Math::Vec3{0.0F, 0.0F, 0.4F};
        session.Match().GetMut<PW::PlayerBody>(two)->feet = kBeforeGate + Math::Vec3{0.0F, 0.0F, 0.4F};
        session.Frames(30, {Look(kAlongX), Look(kAlongX)});
    }
    // Client i presses E in one step; both look on for frames.
    void Deploy(const std::size_t i, const int frames = 40) {
        std::vector<std::optional<PW::PlayerInput>> inputs{Look(kAlongX), Look(kAlongX)};
        inputs[i] = Pressed(Look(kAlongX), PW::kPressInteract);
        session.Frame(inputs);
        session.Frames(frames, {Look(kAlongX), Look(kAlongX)});
    }
    K::World& Match() { return session.Match(); }
    // The connection that controls a player (0: none).
    K::EntityId ControllerOf(const K::EntityId player) {
        for (const auto& [peer, controlled] : Match().Resource<PW::SeatedPlayers>()->byPeer) {
            if (controlled == player) return peer;
        }
        return 0;
    }
};

// Who has set off, as the step after the gates' count sees it (Main/Update before EndLeg, which settles them): each
// user's first DepartureRecord tick, and the tick each actor first used something.
struct SeenDepartures final {
    std::map<std::uint64_t, std::uint64_t> records;
    std::map<K::EntityId, std::uint64_t> used;
};
K::SystemResult SeeDepartures(K::Query<K::Read<PW::Owner>, K::Read<PW::DepartureRecord>> records, K::ResMut<SeenDepartures> seen) {
    records.ForEach([&](K::EntityId, const PW::Owner& owner, const PW::DepartureRecord& record) {
        if (!seen.Read().records.contains(owner.userId)) seen->records[owner.userId] = record.tick;
    });
    return {};
}
K::SystemResult SeeUses(K::MessageReader<PW::Interacted> interacted, K::ResMut<SeenDepartures> seen) {
    for (const PW::Interacted* used : interacted.Read()) {
        if (!seen.Read().used.contains(used->actor)) seen->used[used->actor] = used->tick;
    }
    return {};
}
O::WorldDescription WithSeenDepartures(O::WorldDescription world) {
    world.build = [inner = std::move(world.build)](O::WorldSetup& setup) {
        inner(setup);
        setup.Registrar().Resource<SeenDepartures>({.name = "test.SeenDepartures"});
        setup.Registrar().AddSystem<&SeeUses>(PW::FixedSystem("test.SeeUses", std::string(O::DefaultSchedules::postUpdate), {PW::JudgeInteractionsSystem{}}));
        K::SystemOptions see;
        see.name = "test.SeeDepartures";
        K::Mount mount;
        mount.schedule = std::string(O::DefaultSchedules::frame);
        mount.stage = std::string(O::DefaultSchedules::update);
        mount.before = {PW::EndLegSystem{}};
        see.mounts.push_back(std::move(mount));
        setup.Registrar().AddSystem<&SeeDepartures>(std::move(see));
        setup.Prepare([](K::World& w) -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
            w.SetResource(SeenDepartures{});
            return {};
        });
    };
    return world;
}

// A lone Match of a content on the safehouse arena and stage, two players (no connection: EndLeg's EndRound settles
// neither, so their records stay) before the gate looking at it, and what the step before EndLeg sees.
struct GateMatch : PlayedMatch {
    K::EntityId a = 0;
    K::EntityId b = 0;
    explicit GateMatch(std::shared_ptr<const PW::GameContent> content)
        : PlayedMatch(std::move(content), Survival(), SafehouseArena(), &WithSeenDepartures, Stage("safehouse")) {
        a = AddPlayer(kBeforeGate - Math::Vec3{0.0F, 0.0F, 0.4F}, kAlongX, {});
        b = AddPlayer(kBeforeGate + Math::Vec3{0.0F, 0.0F, 0.4F}, kAlongX, {});
        Release(a, kAlongX);
        Release(b, kAlongX);
        Run(10);
    }
    const SeenDepartures& Seen() { return *World().Resource<SeenDepartures>(); }
    bool Ended() { return World().Resource<PW::LegEnd>()->ended; }
};

// ---- The departure's cutscene (cutscene product-deploy-shot J3, J4, J19): GateContent with a timeline of the given
// length in the content's and the gate naming it, the departure rule's players together or each.
constexpr const char* kTestCutscene = "test.timeline.cutscene";

std::shared_ptr<const PW::GameContent> CutsceneContent(const float seconds, const bool together) {
    auto copy = std::make_shared<PW::GameContent>(*GateContent());
    copy->timelines = {PW::TimelineLength{kTestCutscene, seconds}};
    std::string error;
    auto scene = PW::ParseScene(SceneOf("deploy", R"({"at": [9.0, 0.0, 7.0], "yaw": 0.0, "size": [0.2, 2.2, 1.4], "color": [0.2, 0.6, 0.3], "cutscene": ")" +
                                                      std::string(kTestCutscene) + "\"}"),
                                copy->kinds, PW::SceneTables{{}, PW::KnownTimelines(copy->timelines)}, error);
    REQUIRE_MESSAGE(scene.has_value(), error);
    copy->scenes[SafehouseArena()] = std::move(*scene);
    copy->rules.teamRules[Survival()].layer.tables.departure.together = together;
    return copy;
}

// A length in a World's steps (sim::TicksFor, as the authority counts the wait).
std::uint64_t TicksOf(K::World& world, const float seconds) {
    return sim::TicksFor(seconds, static_cast<std::uint64_t>(world.Resource<WT::FixedTime>()->accumulator.Step()));
}

// Frames (looking on) until the player is gone from the Match: the Match's tick then (0: not within limit frames).
std::uint64_t GoneAt(GateSession& gate, const K::EntityId player, const int limit) {
    for (int i = 0; i < limit; ++i) {
        if (!gate.Match().Alive(player)) return TickOf(gate.Match());
        gate.session.Frame({Look(kAlongX), Look(kAlongX)});
    }
    return gate.Match().Alive(player) ? 0 : TickOf(gate.Match());
}

} // namespace

// ---- S1-a: the harm and teammate rules.

TEST_CASE("world: harm and teammates: the rule files read strictly, saying what was wrong") {
    std::string error;
    const auto harm = [&](const std::string& text) { return sim::ParseHarmRules(text, error); };
    REQUIRE(harm(R"({"version": 1, "players_take_damage": false})").has_value());
    CHECK_FALSE(harm(R"({"version": 1, "players_take_damage": false})")->playersTakeDamage);
    CHECK(harm(R"({"version": 1, "players_take_damage": true})")->playersTakeDamage);
    const auto harmRefused = [&](const std::string& text, const std::string& what) {
        CHECK_FALSE_MESSAGE(harm(text).has_value(), "[pvp-safe-rules-read] " << text);
        CHECK_MESSAGE(error.find(what) != std::string::npos, "[pvp-safe-rules-read] expected '" << what << "', read: " << error);
    };
    harmRefused(R"({"version": 2, "players_take_damage": true})", "version");
    harmRefused(R"({"version": 1})", "players_take_damage");
    harmRefused(R"({"version": 1, "players_take_damage": "no"})", "players_take_damage");
    harmRefused(R"({"version": 1, "players_take_damage": true, "fall": false})", "'fall'");

    const auto teammates = [&](const std::string& text) { return sim::ParseTeammateRules(text, error); };
    REQUIRE(teammates(R"({"version": 1, "friendly_fire": false})").has_value());
    CHECK_FALSE(teammates(R"({"version": 1, "friendly_fire": false})")->friendlyFire);
    CHECK(teammates(R"({"version": 1, "friendly_fire": true})")->friendlyFire);
    const auto teammatesRefused = [&](const std::string& text, const std::string& what) {
        CHECK_FALSE_MESSAGE(teammates(text).has_value(), "[pvp-safe-rules-read] " << text);
        CHECK_MESSAGE(error.find(what) != std::string::npos, "[pvp-safe-rules-read] expected '" << what << "', read: " << error);
    };
    teammatesRefused(R"({"version": 2, "friendly_fire": true})", "version");
    teammatesRefused(R"({"version": 1})", "friendly_fire");
    teammatesRefused(R"({"version": 1, "friendly_fire": 1})", "friendly_fire");
    teammatesRefused(R"({"version": 1, "friendly_fire": true, "teams": 2})", "'teams'");
}

TEST_CASE("world: harm and teammates: unsaid, the players are hurt and hurt each other; the values are in the rules digest, not whether a layer said them") {
    // A stage and a team rule of their own, saying neither kind.
    const auto played = [](const std::string& stageRules, const std::string& teamRules) {
        RulesFolder folder;
        folder.Write("rules/harm_off.json", R"({"version": 1, "players_take_damage": false})");
        folder.Write("rules/no_friendly_fire.json", R"({"version": 1, "friendly_fire": false})");
        folder.Stages({{"s.json", StageText("s", stageRules)}});
        folder.TeamRules({{"t.json", TeamRulesFileText("t", teamRules)}});
        return WithTeamRules(folder)->RulesOf(PW::WorldEnd::Match, 0, 0);
    };
    const std::string stage = RuleFilesJson(kShippedStageFiles);
    const auto withKind = [](const std::string& rules, const std::string& kind, const std::string& file) {
        return rules.substr(0, rules.size() - 1) + (rules.size() > 2 ? ", " : "") + "\"" + kind + "\": \"" + file + "\"}";
    };
    const PW::PlayedRules unsaid = played(stage, "{}");
    CHECK_MESSAGE(unsaid.tables.harm.playersTakeDamage, "[pvp-safe-harm-default] a stage that says no harm rules hurts the players");
    CHECK_MESSAGE(unsaid.tables.teammates.friendlyFire, "[pvp-safe-teammates-default] a team rule that says no teammate rules has friendly fire");
    // The same values said: the same digest.
    const PW::PlayedRules said = played(withKind(stage, "harm", "rules/harm_players.json"),
                                        withKind("{}", "teammates", "rules/teammates_friendly_fire.json"));
    CHECK(said.tables.harm == unsaid.tables.harm);
    CHECK_MESSAGE(said.digest == unsaid.digest, "[pvp-safe-default-digest] the values make the digest, not the layer that says them");
    // Other values: another digest.
    const PW::PlayedRules unhurt = played(withKind(stage, "harm", "rules/harm_off.json"), "{}");
    CHECK_FALSE(unhurt.tables.harm.playersTakeDamage);
    CHECK_MESSAGE(unhurt.digest != unsaid.digest, "[pvp-safe-harm-digest] rulesDigest: whether the players are hurt");
    const PW::PlayedRules friendly = played(stage, withKind("{}", "teammates", "rules/no_friendly_fire.json"));
    CHECK_FALSE(friendly.tables.teammates.friendlyFire);
    CHECK_MESSAGE(friendly.digest != unsaid.digest, "[pvp-safe-teammates-digest] rulesDigest: friendly fire");
}

// ---- S1-b: the shipped safehouse.

TEST_CASE("world: safehouse: the shipped stage, team rule and expedition") {
    const PW::GameContent& content = *ShippedContent();
    for (const char* hurt : {"training", "field"}) {
        CAPTURE(hurt);
        CHECK_MESSAGE(Multi(content, Stage(hurt)).tables.harm.playersTakeDamage, "[pvp-safe-shipped] the players are hurt there");
    }
    const PW::PlayedRules safehouse = Multi(content, Stage("safehouse"));
    CHECK_MESSAGE(!safehouse.tables.harm.playersTakeDamage, "[pvp-safe-shipped] nobody is hurt in the safehouse");
    CHECK_MESSAGE(!safehouse.tables.entry.carried, "[pvp-safe-shipped] the safehouse takes nothing from the save");
    CHECK(!content.RulesOf(PW::WorldEnd::Local, 0, Stage("safehouse")).tables.harm.playersTakeDamage);
    CHECK_MESSAGE(safehouse.tables.teammates.friendlyFire, "[pvp-safe-shipped] survival: a player's shot hurts another");
    const auto expedition = content.FindExpedition("safehouse_team");
    REQUIRE(expedition.has_value());
    const PW::ExpeditionContent& trip = content.expeditions[*expedition];
    CHECK(trip.name == "セーフハウス");
    REQUIRE(trip.legs.size() == 1);
    CHECK(trip.legs[0].arena == SafehouseArena());
    CHECK(trip.legs[0].stage == Stage("safehouse"));
    CHECK(trip.afterLast == PW::AfterLast::Leave);
    // Its scene: one merchant, one stash chest, one gate.
    const PW::SceneContent& scene = content.scenes[SafehouseArena()];
    REQUIRE(scene.objects.size() == 3);
    CHECK(scene.objects[0].kind == PW::kMerchantsKind);
    CHECK(scene.objects[1].kind == PW::kStashKind);
    CHECK(scene.objects[2].kind == PW::kDeployKind);
}

// ---- S1-c, S1-d: a stage where nobody is hurt; a team rule without friendly fire.

TEST_CASE("world: safehouse: a stage where players take no damage: a landing and a shot take no HP; on a field they do") {
    const std::uint32_t full = MaximumHp();
    CHECK_MESSAGE(AfterFall(ShippedContent(), Stage("field")) < full, "a ten metre fall hurts on the field");
    CHECK_MESSAGE(AfterFall(ShippedContent(), Stage("safehouse")) == full, "[pvp-safe-no-fall-damage] in the safehouse it does not");
    const Shot field = ShootOnce(ShippedContent(), Stage("field"));
    CHECK(field.hp == full - 25'000);
    CHECK(field.hits == 1);
    const Shot safe = ShootOnce(ShippedContent(), Stage("safehouse"));
    CHECK_MESSAGE(safe.hp == full, "[pvp-safe-no-shot-damage] a shot takes no HP in the safehouse");
    CHECK_MESSAGE(safe.shot.kind == sim::ShotHitKind::Player, "[pvp-safe-no-shot-damage] the shot still meets the player");
    CHECK(safe.shot.damage == 0);
    CHECK_MESSAGE(safe.hits == 0, "[pvp-safe-no-shot-damage] nobody was hit");
}

TEST_CASE("world: teammates: without friendly fire a player's shot takes no HP from another; with it, it does") {
    const std::uint32_t full = MaximumHp();
    const Shot hurt = ShootOnce(WithFriendlyFire(true), Stage("field"));
    CHECK(hurt.hp == full - 25'000);
    const Shot spared = ShootOnce(WithFriendlyFire(false), Stage("field"));
    CHECK_MESSAGE(spared.hp == full, "[pvp-safe-no-friendly-fire] a teammate's shot takes no HP");
    CHECK(spared.shot.kind == sim::ShotHitKind::Player);
    CHECK(spared.shot.damage == 0);
    CHECK(spared.hits == 0);
}

TEST_CASE("world: safehouse: a Local World on the safehouse stage: a fall takes no HP") {
    SafehouseLocal local(ShippedContent());
    local.World().GetMut<PW::PlayerBody>(local.player)->feet = {9.0F, 10.0F, 4.0F};
    local.World().GetMut<PW::PlayerBody>(local.player)->grounded = 0;
    for (int i = 0; i < 64 * 3; ++i) local.Step(0.0F);
    REQUIRE(local.World().Get<PW::PlayerBody>(local.player)->grounded == 1);
    CHECK_MESSAGE(local.World().Get<PW::PlayerCombat>(local.player)->hp == MaximumHp(), "[pvp-safe-no-fall-damage] the Local World reads the same stage");
}

TEST_CASE("world: safehouse: where nobody is hurt, a body below the kill height still dies (the map's outside)") {
    PlayedMatch match(ShippedContent(), Survival(), SafehouseArena(), {}, Stage("safehouse"));
    const K::EntityId id = match.AddPlayer({9.0F, -20.0F, 4.0F});
    match.Steer(id, Look(0.0F));
    match.Run(2);
    CHECK_MESSAGE(match.World().Get<PW::PlayerCombat>(id)->life == sim::LifeState::Dead, "[pvp-safe-kill-height] the kill height is not a hurt");
}

TEST_CASE("world: teammates: without friendly fire a landing still hurts, where the stage hurts the players") {
    CHECK_MESSAGE(AfterFall(WithFriendlyFire(false), Stage("field")) < MaximumHp(), "[pvp-safe-friendly-fire-shots-only] friendly fire is about shots");
}

// ---- S1-e: the scene kinds.

TEST_CASE("world: scene: merchants, stash and deploy read their data strictly, naming the object and what was wrong") {
    const auto refused = [](const std::string& text, const std::string& what) {
        std::string error;
        CHECK_FALSE_MESSAGE(ReadScene(text, error).has_value(), "[pvp-safe-fixture-read] " << text);
        CHECK_MESSAGE(error.find(what) != std::string::npos, "[pvp-safe-fixture-read] expected '" << what << "', read: " << error);
    };
    std::string error;
    REQUIRE_MESSAGE(ReadScene(SceneOf("merchants", FixtureData(R"(, "merchant": "outfitter")")), error).has_value(), error);
    REQUIRE_MESSAGE(ReadScene(SceneOf("stash", FixtureData()), error).has_value(), error);
    REQUIRE_MESSAGE(ReadScene(SceneOf("deploy", FixtureData(R"(, "reach": 2.0)")), error).has_value(), error);
    refused(SceneOf("merchants", FixtureData()), "merchant");
    refused(SceneOf("merchants", FixtureData(R"(, "merchant": "")")), "merchant is not 1 to 64 bytes");
    refused(SceneOf("merchants", FixtureData(R"(, "merchant": ")" + std::string(65, 'm') + "\"")), "merchant is not 1 to 64 bytes");
    refused(SceneOf("stash", FixtureData(R"(, "merchant": "outfitter")")), "a stash chest takes no 'merchant'");
    refused(SceneOf("deploy", FixtureData(R"(, "door": 1)")), "a deploy gate takes no 'door'");
    refused(SceneOf("deploy", FixtureData("", "[0.2, 0.6, 0.3]", "[0.2, 0.0, 1.4]")), "size is not three positive numbers");
    refused(SceneOf("stash", FixtureData("", "[0.2, 1.6, 0.3]")), "a color channel is not 0 to 1");
    refused(SceneOf("deploy", R"({"yaw": 0.0, "size": [1, 1, 1], "color": [0, 0, 0]})"), "at");
    refused(SceneOf("stash", FixtureData(R"(, "reach": 0)")), "reach");
}

TEST_CASE("world: scene: merchants, stash and deploy are in the scene digest by their box and what they are, not their color") {
    const auto deploy = [](const std::string& color, const std::string& size) { return DigestOf(SceneOf("deploy", FixtureData("", color, size))); };
    const std::uint64_t base = deploy("[0.2, 0.6, 0.3]", "[0.2, 2.2, 1.4]");
    CHECK_MESSAGE(deploy("[0.9, 0.1, 0.1]", "[0.2, 2.2, 1.4]") == base, "[pvp-safe-fixture-digest] the color is the picture's");
    CHECK_MESSAGE(deploy("[0.2, 0.6, 0.3]", "[0.2, 2.0, 1.4]") != base, "[pvp-safe-fixture-digest] the box");
    CHECK_MESSAGE(DigestOf(SceneOf("stash", FixtureData())) != base, "[pvp-safe-fixture-digest] the kind");
    const auto merchant = [](const std::string& id) { return DigestOf(SceneOf("merchants", FixtureData(R"(, "merchant": ")" + id + "\""))); };
    CHECK_MESSAGE(merchant("outfitter") != merchant("fence"), "[pvp-safe-fixture-digest] which merchant");
    CHECK_MESSAGE(DigestOf(SceneOf("deploy", FixtureData(R"(, "reach": 2.0)"))) != base, "[pvp-safe-fixture-digest] the reach");
}

TEST_CASE("world: scene: the safehouse's merchant, stash chest and gate stand at both ends, each a box the view meets") {
    Session session(1, 4, SafehouseArena(), ShippedContent(), {}, 60, std::nullopt, nullptr, Survival(), {}, {});
    session.Frames(30);
    for (K::World* world : {&session.Match(), &session.Client(0)}) {
        CAPTURE((world == &session.Match() ? "match" : "client"));
        const PW::MerchantStand* merchant = world->Get<PW::MerchantStand>(kMerchant);
        REQUIRE_MESSAGE(merchant != nullptr, "[pvp-safe-fixture-put] the merchant at its id's entity");
        CHECK_MESSAGE(merchant->merchant == "outfitter", "[pvp-safe-fixture-put] which merchant it is");
        REQUIRE(world->Get<PW::StashChest>(kStash) != nullptr);
        const PW::DeployGate* gate = world->Get<PW::DeployGate>(kGate);
        REQUIRE(gate != nullptr);
        for (const K::EntityId id : {kMerchant, kStash, kGate}) {
            CAPTURE(id);
            CHECK_MESSAGE(world->Get<PW::Interactable>(id) != nullptr, "[pvp-safe-fixture-put] E uses it");
            CHECK_MESSAGE(world->Get<P::Collider>(id) != nullptr, "[pvp-safe-fixture-put] the view meets it");
        }
        CHECK(*world->Get<T::Transform>(kGate) == PW::FixturePose(gate->shape));
        CHECK(world->Get<T::Transform>(kGate)->translation.y == doctest::Approx(1.1F));
        CHECK(world->Get<PW::DeployState>(kGate) != nullptr);
    }
}

// ---- S1-f: the deploy gate.

TEST_CASE("world: deploy: one of two players sets off: 1/2 at both ends and the leg goes on; again changes nothing; both: the leg ends for both") {
    GateSession gate;
    CHECK(SameCount(Count(gate.Match()), 0, 2));
    gate.Deploy(0);
    CHECK_MESSAGE(SameCount(Count(gate.Match()), 1, 2), "[pvp-safe-deploy-count] one of two has set off");
    for (std::size_t i = 0; i < 2; ++i) {
        CAPTURE(i);
        CHECK_MESSAGE(SameCount(Count(gate.session.Client(i)), 1, 2), "[pvp-safe-deploy-sent] every Client sees the count");
    }
    CHECK_MESSAGE(!gate.Match().Resource<PW::LegEnd>()->ended, "[pvp-safe-deploy-all] one is not every one");
    CHECK(gate.Match().Alive(gate.one));
    CHECK(gate.Match().Alive(gate.two));
    gate.Deploy(0);
    CHECK_MESSAGE(SameCount(Count(gate.Match()), 1, 2), "[pvp-safe-deploy-once] E again does not take it back");
    gate.Deploy(1, 4);
    CHECK_MESSAGE(gate.Match().Resource<PW::LegEnd>()->ended, "[pvp-safe-deploy-all] every player has set off: the leg ends");
    CHECK_MESSAGE(!gate.Match().Alive(gate.one), "[pvp-safe-deploy-ends] each player's game ends (EndRound): settled, gone");
    CHECK(!gate.Match().Alive(gate.two));
    CHECK(gate.Match().Resource<PW::SeatedPlayers>()->byPeer.empty());
}

TEST_CASE("world: deploy: a player in a vacant seat does not hold the others; one who left the match is not counted") {
    SUBCASE("vacant") {
        GateSession gate;
        gate.session.Close(1);
        for (int i = 0; i < 60 && !gate.Match().Resource<PW::SeatedPlayers>()->vacant.contains(2); ++i) gate.session.Frame({Look(kAlongX)});
        REQUIRE(gate.Match().Resource<PW::SeatedPlayers>()->vacant.contains(2));
        REQUIRE(gate.Match().Alive(gate.two));
        gate.session.Frames(4, {Look(kAlongX)});
        CHECK_MESSAGE(SameCount(Count(gate.Match()), 0, 1), "[pvp-safe-deploy-vacant] the away player is not counted");
        gate.session.Frame({Pressed(Look(kAlongX), PW::kPressInteract)});
        gate.session.Frames(10, {Look(kAlongX)});
        CHECK_MESSAGE(gate.Match().Resource<PW::LegEnd>()->ended, "[pvp-safe-deploy-vacant] the connected one alone ends the leg");
        CHECK(!gate.Match().Alive(gate.one));
        CHECK_MESSAGE(!gate.Match().Alive(gate.two), "[pvp-safe-deploy-vacant] the away player's game ends too: it departs");
        // Its held seat given back; the connected one's stays its connection's until that ends.
        CHECK(gate.session.seats->Taken() == 1);
    }
    SUBCASE("one set off, the other goes away") {
        GateSession gate;
        gate.Deploy(0, 10);
        REQUIRE(SameCount(Count(gate.Match()), 1, 2));
        gate.session.Close(1);
        for (int i = 0; i < 60 && !gate.Match().Resource<PW::LegEnd>()->ended; ++i) gate.session.Frame({Look(kAlongX)});
        CHECK_MESSAGE(gate.Match().Resource<PW::LegEnd>()->ended, "[pvp-safe-deploy-vacant] the one away no longer holds the one who set off");
    }
    SUBCASE("left") {
        GateSession gate;
        const K::EntityId peer = [&] {
            for (const auto& [peer, player] : gate.Match().Resource<PW::SeatedPlayers>()->byPeer) {
                if (player == gate.two) return peer;
            }
            return K::EntityId{0};
        }();
        REQUIRE(peer != 0);
        gate.Match().ResourceMut<Leaves>()->sent.push_back(N::FromPeer<PW::LeaveMatch>{peer, 2, {}});
        gate.session.Frames(4, {Look(kAlongX), Look(kAlongX)});
        REQUIRE(!gate.Match().Alive(gate.two));
        CHECK(SameCount(Count(gate.Match()), 0, 1));
        gate.Deploy(0, 10);
        CHECK_MESSAGE(gate.Match().Resource<PW::LegEnd>()->ended, "[pvp-safe-deploy-left] one who left does not hold the leg");
    }
}

TEST_CASE("world: deploy: in a Local World the single player's E at the gate ends the leg") {
    SafehouseLocal local(GateContent());
    K::World& world = local.World();
    world.GetMut<PW::PlayerBody>(local.player)->feet = kBeforeGate;
    for (int i = 0; i < 10; ++i) local.Step(kAlongX);
    CHECK(SameCount(Count(world), 0, 1));
    CHECK(!world.Resource<PW::LegEnd>()->ended);
    local.Step(kAlongX, true);
    for (int i = 0; i < 4; ++i) local.Step(kAlongX);
    CHECK_MESSAGE(SameCount(Count(world), 1, 1), "[pvp-safe-deploy-local] the Local World counts as the Match does");
    CHECK_MESSAGE(world.Resource<PW::LegEnd>()->ended, "[pvp-safe-deploy-local] the leg ends: the Client reads it");
    CHECK_MESSAGE(world.Alive(local.player), "the Local World ends nothing itself: its Client does");
}

// ---- The departure rule (cutscene product-deploy-shot J21-J24, U5 B): who sets off, and when.

TEST_CASE("world: departure: the rule file reads strictly, saying what was wrong") {
    std::string error;
    const auto read = [&](const std::string& text) { return sim::ParseDepartureRules(text, error); };
    REQUIRE_MESSAGE(read(R"({"version": 1, "together": false})").has_value(), error);
    CHECK_FALSE(read(R"({"version": 1, "together": false})")->together);
    CHECK(read(R"({"version": 1, "together": true})")->together);
    const auto refused = [&](const std::string& text, const std::string& what) {
        CHECK_FALSE_MESSAGE(read(text).has_value(), "[pvp-depart-departure-read] " << text);
        CHECK_MESSAGE(error.find(what) != std::string::npos, "[pvp-depart-departure-read] expected '" << what << "', read: " << error);
    };
    refused(R"({"version": 2, "together": true})", "version");
    refused(R"({"version": 1})", "together");
    refused(R"({"version": 1, "together": 1})", "together");
    refused(R"({"version": 1, "together": true, "each": false})", "'each'");
}

TEST_CASE("world: departure: unsaid, the players set off together; the value is in the rules digest, not whether a layer said it") {
    const auto played = [](const std::string& teamRules) {
        RulesFolder folder;
        folder.Write("rules/departure_together.json", R"({"version": 1, "together": true})");
        folder.TeamRules({{"t.json", TeamRulesFileText("t", teamRules)}});
        return WithTeamRules(folder)->RulesOf(PW::WorldEnd::Match, 0, 0);
    };
    const PW::PlayedRules unsaid = played("{}");
    CHECK_MESSAGE(unsaid.tables.departure.together, "[pvp-depart-departure-default] a team rule that says no departure rules sets off together");
    const PW::PlayedRules said = played(R"({"departure": "rules/departure_together.json"})");
    CHECK(said.tables.departure == unsaid.tables.departure);
    CHECK_MESSAGE(said.digest == unsaid.digest, "[pvp-depart-departure-default] the value makes the digest, not the layer that says it");
    const PW::PlayedRules each = played(R"({"departure": "rules/departure_each.json"})");
    CHECK_FALSE(each.tables.departure.together);
    CHECK_MESSAGE(each.digest != unsaid.digest, "[pvp-depart-departure-digest] rulesDigest: whether the players set off together");
}

TEST_CASE("world: departure: the shipped survival sets each player off alone, at both ends") {
    const PW::GameContent& content = *ShippedContent();
    CHECK_MESSAGE(!Multi(content, Stage("safehouse")).tables.departure.together, "[pvp-depart-shipped-each] survival, multiplayer");
    CHECK_MESSAGE(!content.RulesOf(PW::WorldEnd::Local, content.rules.solo, Stage("safehouse")).tables.departure.together,
                  "[pvp-depart-shipped-each] survival, the single player");
}

TEST_CASE("world: departure: each: the player who used the gate has set off at that step, the other has not; the other's own step later") {
    GateMatch gate(GateContent());
    gate.Tap(gate.a, PW::kPressInteract, kAlongX);
    REQUIRE(gate.Seen().used.contains(gate.a));
    REQUIRE_MESSAGE(gate.Seen().records.contains(gate.a), "[pvp-depart-each-record] the one who used the gate has set off");
    CHECK_MESSAGE(gate.Seen().records.at(gate.a) == gate.Seen().used.at(gate.a), "[pvp-depart-each-record] at the step he used it");
    CHECK_MESSAGE(!gate.Seen().records.contains(gate.b), "[pvp-depart-each-alone] the other has not");
    CHECK_MESSAGE(!gate.Ended(), "[pvp-depart-each-alone] the leg goes on");
    CHECK(SameCount(Count(gate.World()), 1, 2));
    gate.Run(20);
    gate.Tap(gate.b, PW::kPressInteract, kAlongX);
    REQUIRE(gate.Seen().used.contains(gate.b));
    REQUIRE_MESSAGE(gate.Seen().records.contains(gate.b), "[pvp-depart-each-own-tick] the second one sets off too");
    CHECK_MESSAGE(gate.Seen().records.at(gate.b) == gate.Seen().used.at(gate.b), "[pvp-depart-each-own-tick] at his own step");
    CHECK(gate.Seen().records.at(gate.b) != gate.Seen().records.at(gate.a));
    CHECK_MESSAGE(gate.Ended(), "[pvp-depart-each-own-tick] both have: the leg ends");
}

TEST_CASE("world: departure: together: nobody has set off until every player has used the gate; then every one, at the same step") {
    GateMatch gate(Together(GateContent()));
    gate.Tap(gate.a, PW::kPressInteract, kAlongX);
    REQUIRE(gate.Seen().used.contains(gate.a));
    CHECK_MESSAGE(gate.Seen().records.empty(), "[pvp-depart-together-wait] one of two: nobody has set off");
    CHECK(!gate.Ended());
    gate.Run(20);
    gate.Tap(gate.b, PW::kPressInteract, kAlongX);
    REQUIRE(gate.Ended());
    REQUIRE_MESSAGE((gate.Seen().records.contains(gate.a) && gate.Seen().records.contains(gate.b)), "[pvp-depart-together-record] every player");
    CHECK_MESSAGE(gate.Seen().records.at(gate.a) == gate.Seen().used.at(gate.b), "[pvp-depart-together-record] at the step the leg ended");
    CHECK(gate.Seen().records.at(gate.b) == gate.Seen().used.at(gate.b));
}

TEST_CASE("world: departure: a player in a vacant seat: together, it sets off with the others; each, it does not, and departs when the leg ends") {
    for (const bool together : {true, false}) {
        CAPTURE(together);
        GateMatch gate(together ? Together(GateContent()) : GateContent());
        gate.World().ResourceMut<PW::SeatedPlayers>()->vacant[gate.b] = PW::VacantSeat{gate.b, TickOf(gate.World())};
        gate.Run(2);
        REQUIRE(SameCount(Count(gate.World()), 0, 1));
        gate.Tap(gate.a, PW::kPressInteract, kAlongX);
        REQUIRE_MESSAGE(gate.Ended(), "the connected one alone ends the leg");
        CHECK(gate.Seen().records.contains(gate.a));
        if (together) {
            CHECK_MESSAGE(gate.Seen().records.contains(gate.b), "[pvp-depart-record-vacant] together: the one away sets off with the others");
        } else {
            CHECK_MESSAGE(!gate.Seen().records.contains(gate.b), "[pvp-depart-each-vacant] each: the one away has not set off");
        }
        CHECK_MESSAGE(!gate.World().Alive(gate.b), "[pvp-depart-each-vacant] the leg's end makes the one away depart (S1)");
    }
}

TEST_CASE("world: departure: each: the one who uses the gate is settled, the other plays on; then the other, and the leg ends") {
    GateSession gate(GateContent());
    gate.Deploy(0, 10);
    CHECK_MESSAGE(!gate.Match().Alive(gate.one), "[pvp-depart-each-alone] the one who used the gate is settled, gone");
    CHECK_MESSAGE(gate.Match().Alive(gate.two), "[pvp-depart-each-alone] the other is not taken with him");
    CHECK(gate.ControllerOf(gate.two) != 0);
    CHECK(!gate.Match().Resource<PW::LegEnd>()->ended);
    CHECK_MESSAGE(SameCount(Count(gate.Match()), 0, 1), "[pvp-depart-each-alone] the one gone is not counted");
    CHECK(PlayerOf(gate.session.Client(1), 2) != 0);
    gate.Deploy(1, 10);
    CHECK_MESSAGE(!gate.Match().Alive(gate.two), "[pvp-depart-each-second] the other sets off in his turn");
    CHECK(gate.Match().Resource<PW::LegEnd>()->ended);
    CHECK(gate.Match().Resource<PW::SeatedPlayers>()->byPeer.empty());
}

// The first thing the declaration's step 0 (h) asks: one of two settled, the other plays on (EndRound is a user's).
TEST_CASE("world: departure: one of two settled by its EndRound: the other, its connection's control and its items stay; it walks and uses the gate") {
    SUBCASE("items and walking") {
        Session session(2, 4);
        session.Frames(60);
        K::World& match = session.Match();
        const K::EntityId one = PlayerOf(match, 1);
        const K::EntityId two = PlayerOf(match, 2);
        REQUIRE((one != 0 && two != 0));
        const PW::HeldItems* held = match.Get<PW::HeldItems>(two);
        REQUIRE_MESSAGE((held != nullptr && held->size() > 0), "the other holds items");
        const std::vector<K::EntityId> items(held->begin(), held->end());
        match.ResourceMut<EndRounds>()->users.push_back(1);
        session.Frames(4);
        REQUIRE_MESSAGE(!match.Alive(one), "[pvp-depart-settle-one] the settled one is gone");
        CHECK_MESSAGE(match.Alive(two), "[pvp-depart-settle-one] the other stays");
        bool controlled = false;
        for (const auto& [peer, player] : match.Resource<PW::SeatedPlayers>()->byPeer) {
            if (player == two) controlled = match.Get<N::PeerControls>(peer) != nullptr;
        }
        CHECK_MESSAGE(controlled, "[pvp-depart-settle-one] its connection still controls it");
        REQUIRE(match.Get<PW::HeldItems>(two) != nullptr);
        CHECK_MESSAGE(std::vector<K::EntityId>(match.Get<PW::HeldItems>(two)->begin(), match.Get<PW::HeldItems>(two)->end()) == items,
                      "[pvp-depart-settle-one] its items stay");
        for (const K::EntityId item : items) CHECK(match.Alive(item));
        const Math::Vec3 before = match.Get<PW::PlayerBody>(two)->feet;
        PW::PlayerInput walk;
        walk.present = 1;
        walk.yaw = match.Get<PW::PlayerBody>(two)->yaw;
        walk.forward = 1.0F;
        session.Frames(40, {std::nullopt, walk});
        const Math::Vec3 after = match.Get<PW::PlayerBody>(two)->feet;
        CHECK_MESSAGE(std::hypot(after.x - before.x, after.z - before.z) > 0.5F, "[pvp-depart-settle-one] it walks");
    }
    SUBCASE("the gate") {
        GateSession gate;
        gate.Match().ResourceMut<EndRounds>()->users.push_back(1);
        gate.session.Frames(4, {Look(kAlongX), Look(kAlongX)});
        REQUIRE(!gate.Match().Alive(gate.one));
        REQUIRE(gate.Match().Alive(gate.two));
        CHECK(gate.ControllerOf(gate.two) != 0);
        CHECK(SameCount(Count(gate.Match()), 0, 1));
        gate.Deploy(1, 10);
        CHECK_MESSAGE(gate.Match().Resource<PW::LegEnd>()->ended, "[pvp-depart-settle-one] the other uses the gate: counted, the leg ends");
    }
}

// The second (step 0 (h)): a user each set off and settled comes again with a new connection (the safehouse takes
// nothing from the save: a user who comes again is seated as before). He has not set off: he counts as not ready and
// sets off anew.
TEST_CASE("world: departure: each: a user settled after setting off who comes again has not set off; he sets off anew") {
    GateSession gate(GateContent());
    gate.Deploy(0, 10);
    REQUIRE(!gate.Match().Alive(gate.one));
    gate.session.Close(0);
    gate.session.Frames(10, {std::nullopt, Look(kAlongX)});
    gate.session.clients[0] = BuildClient(GateContent(), std::make_shared<N::MemoryLink>(gate.session.links[0].second), 1,
                                          [c = gate.session.clock] { return *c; }, SafehouseArena(), Survival());
    for (int i = 0; i < 120 && PlayerOf(gate.Match(), 1) == 0; ++i) gate.session.Frame({Look(kAlongX), Look(kAlongX)});
    const K::EntityId again = PlayerOf(gate.Match(), 1);
    REQUIRE_MESSAGE(again != 0, "the user who came again is seated");
    gate.Match().GetMut<PW::PlayerBody>(again)->feet = kBeforeGate - Math::Vec3{0.0F, 0.0F, 0.4F};
    gate.session.Frames(30, {Look(kAlongX), Look(kAlongX)});
    CHECK_MESSAGE(!gate.Match().Resource<PW::Departures>()->users.contains(1), "[pvp-depart-each-again] he has not set off");
    CHECK_MESSAGE(SameCount(Count(gate.Match()), 0, 2), "[pvp-depart-each-again] he is counted as not set off");
    CHECK(gate.Match().Alive(again));
    gate.Deploy(0, 10);
    CHECK_MESSAGE(!gate.Match().Alive(again), "[pvp-depart-each-again] he sets off anew");
    CHECK(gate.Match().Alive(gate.two));
}

// ---- The departure's cutscene (cutscene product-deploy-cutscene J3, J4, J19): the Match waits for it.

TEST_CASE("world: departure cutscene: a gate's cutscene names a timeline of the content, read strictly; its id and length are in the scene digest") {
    std::string error;
    const auto refused = [&](const std::string& text, const std::string& what) {
        CHECK_FALSE_MESSAGE(ReadScene(text, error).has_value(), "[pvp-depart-shot-read] " << text);
        CHECK_MESSAGE(error.find(what) != std::string::npos, "[pvp-depart-shot-read] expected '" << what << "', read: " << error);
    };
    const std::string shipped = R"(, "cutscene": "object_fps_pvp.timeline.safehouse_team_deploy")";
    REQUIRE_MESSAGE(ReadScene(SceneOf("deploy", FixtureData(shipped)), error).has_value(), error);
    refused(SceneOf("deploy", FixtureData(R"(, "cutscene": "object_fps_pvp.timeline.none")")), "cutscene: the content has no timeline");
    refused(SceneOf("deploy", FixtureData(R"(, "cutscene": 1)")), "cutscene");
    refused(SceneOf("stash", FixtureData(shipped)), "a stash chest takes no 'cutscene'");
    const std::uint64_t none = DigestOf(SceneOf("deploy", FixtureData()));
    CHECK_MESSAGE(DigestOf(SceneOf("deploy", FixtureData(shipped))) != none, "[pvp-depart-shot-digest] the cutscene");
    const auto lasting = [](const float seconds) {
        const std::vector<PW::TimelineLength> timelines{{kTestCutscene, seconds}};
        std::string error;
        const auto scene = PW::ParseScene(SceneOf("deploy", FixtureData(R"(, "cutscene": ")" + std::string(kTestCutscene) + "\"")),
                                          ShippedContent()->kinds, PW::SceneTables{{}, PW::KnownTimelines(timelines)}, error);
        REQUIRE_MESSAGE(scene.has_value(), error);
        return PW::SceneDigest(*scene);
    };
    CHECK_MESSAGE(lasting(2.0F) != lasting(3.0F), "[pvp-depart-shot-digest] the cutscene's length");
}

TEST_CASE("world: departure cutscene: the shipped gate names the shipped cutscene, its length the timeline's") {
    const auto timeline = std::find_if(ShippedContent()->timelines.begin(), ShippedContent()->timelines.end(),
                                       [](const PW::TimelineLength& t) { return t.id == "object_fps_pvp.timeline.safehouse_team_deploy"; });
    REQUIRE_MESSAGE(timeline != ShippedContent()->timelines.end(), "the content reads its timelines (the catalog's)");
    CHECK(timeline->seconds == doctest::Approx(3.5F));
    SafehouseLocal local(ShippedContent());
    const PW::DeployGate* gate = local.World().Get<PW::DeployGate>(kGate);
    REQUIRE(gate != nullptr);
    CHECK(gate->cutscene == timeline->id);
    CHECK(gate->cutsceneSeconds == doctest::Approx(3.5F));
}

// The content reads only the timelines its scenes name, each found in its catalogs as the asset store finds it
// (content.json's): one no scene names is not read, a broken one too; an id that is not a timeline's is refused.
TEST_CASE("world: departure cutscene: the content reads the timelines its scenes name, found in its catalogs; no other") {
    ContentFolder folder;
    const std::filesystem::path shipped(PVP_CONTENT_ROOT);
    const std::string scene = ContentFolder::ReadText(shipped / "scenes" / "safehouse_team.json");
    const std::string named = "object_fps_pvp.timeline.safehouse_team_deploy";
    REQUIRE(scene.find(named) != std::string::npos);
    folder.Arenas({{"safehouse_team.json", ContentFolder::ReadText(shipped / "maps" / "safehouse_team.json")}});
    std::string catalog = ContentFolder::ReadText(shipped / "asset_catalog.json");
    const std::size_t entries = catalog.find("\"assets\": [");
    REQUIRE(entries != std::string::npos);
    catalog.insert(entries + std::string("\"assets\": [").size(),
                   R"({"id": "test.timeline.unnamed", "type": "timeline", "path": "timelines/unnamed.json"}, )");
    folder.Write("asset_catalog.json", catalog);
    folder.Write("timelines/unnamed.json", "not a timeline");
    std::string error;
    const auto content = PW::LoadGameContent(folder.root.string(), error);
    REQUIRE_MESSAGE(content.has_value(), "[pvp-depart-cutscene-named-only] a timeline no scene names is not read: " << error);
    REQUIRE(content->timelines.size() == 1);
    CHECK(content->timelines[0].id == named);
    CHECK(content->timelines[0].seconds == doctest::Approx(3.5F));
    const auto naming = [&](const std::string& id) {
        std::string text = scene;
        text.replace(text.find(named), named.size(), id);
        folder.Write("scenes/safehouse_team.json", text);
        return PW::LoadGameContent(folder.root.string(), error);
    };
    CHECK_FALSE(naming("test.timeline.unnamed").has_value());
    CHECK_MESSAGE(error.find("unnamed.json") != std::string::npos, "the one named is read: " << error);
    CHECK_FALSE(naming("object_fps_pvp.audio.door_open").has_value());
    CHECK_MESSAGE(error.find("the content has no timeline 'object_fps_pvp.audio.door_open'") != std::string::npos,
                  "[pvp-depart-cutscene-named-type] an asset that is not a timeline: " << error);
}

TEST_CASE("world: departure cutscene: together: every player stays for the cutscene's length after the leg ends, then is settled; each Client has its record") {
    const float seconds = 2.0F;
    GateSession gate(CutsceneContent(seconds, true));
    gate.Deploy(0, 4);
    gate.Deploy(1, 4);
    REQUIRE(gate.Match().Resource<PW::LegEnd>()->ended);
    const std::uint64_t wait = TicksOf(gate.Match(), seconds);
    const PW::DepartureRecord* first = gate.Match().Get<PW::DepartureRecord>(gate.one);
    const PW::DepartureRecord* second = gate.Match().Get<PW::DepartureRecord>(gate.two);
    REQUIRE_MESSAGE((first != nullptr && second != nullptr), "[pvp-depart-shot-wait] both are there with their records when the leg ends");
    const PW::DepartureRecord record = *first;
    CHECK(second->tick == record.tick);
    CHECK(record.gate == kGate);
    CHECK_MESSAGE(record.cutsceneTicks == wait, "[pvp-depart-shot-length] the wait is the cutscene's length in steps");
    CHECK_MESSAGE((gate.Match().Alive(gate.one) && gate.Match().Alive(gate.two)), "[pvp-depart-shot-wait] nobody is settled while the cutscene plays");
    gate.session.Frames(10, {Look(kAlongX), Look(kAlongX)});
    for (std::size_t i = 0; i < 2; ++i) {
        CAPTURE(i);
        K::World& client = gate.session.Client(i);
        const PW::DepartureRecord* seen = client.Get<PW::DepartureRecord>(PlayerOf(client, i + 1));
        REQUIRE_MESSAGE(seen != nullptr, "[pvp-depart-record-sent] the Client's own player has its record");
        CHECK(seen->tick == record.tick);
        CHECK(seen->cutsceneTicks == record.cutsceneTicks);
        CHECK(seen->gate == kGate);
    }
    const std::uint64_t gone = GoneAt(gate, gate.one, static_cast<int>(wait) * 2);
    REQUIRE_MESSAGE(gone != 0, "[pvp-depart-shot-wait] settled once the cutscene has played");
    CHECK_MESSAGE(gone - record.tick >= wait, "[pvp-depart-shot-wait] not before the cutscene's length from the departure");
    CHECK_MESSAGE(gone - record.tick <= wait + 2, "[pvp-depart-shot-wait] at the step the length is full");
    CHECK_MESSAGE(!gate.Match().Alive(gate.two), "[pvp-depart-shot-wait] together: the other at the same step");
}

TEST_CASE("world: departure cutscene: each: the one who used the gate stays for his cutscene's length, then is settled; the other plays on") {
    const float seconds = 2.0F;
    GateSession gate(CutsceneContent(seconds, false));
    gate.Deploy(0, 4);
    const PW::DepartureRecord* first = gate.Match().Get<PW::DepartureRecord>(gate.one);
    REQUIRE_MESSAGE(first != nullptr, "[pvp-depart-shot-wait] the one who used the gate is there with his record");
    const PW::DepartureRecord record = *first;
    CHECK_MESSAGE(record.cutsceneTicks == TicksOf(gate.Match(), seconds), "[pvp-depart-shot-length] the wait is the cutscene's length in steps");
    CHECK_MESSAGE(gate.Match().Alive(gate.one), "[pvp-depart-shot-wait] not settled while the cutscene plays");
    CHECK(gate.Match().Get<PW::DepartureRecord>(gate.two) == nullptr);
    const std::uint64_t gone = GoneAt(gate, gate.one, static_cast<int>(record.cutsceneTicks) * 2);
    REQUIRE_MESSAGE(gone != 0, "[pvp-depart-shot-wait] settled once his cutscene has played");
    CHECK_MESSAGE(gone - record.tick >= record.cutsceneTicks, "[pvp-depart-shot-wait] not before his cutscene's length");
    CHECK_MESSAGE(gone - record.tick <= record.cutsceneTicks + 2, "[pvp-depart-shot-wait] at the step it is full");
    CHECK_MESSAGE(gate.Match().Alive(gate.two), "[pvp-depart-each-alone] the other plays on");
    CHECK(!gate.Match().Resource<PW::LegEnd>()->ended);
}

// J19: together, the one in a vacant seat when the leg ends has set off with the others and waits as they do; come
// again in the wait, he is settled at its end as the others; not come again, he departs then (S1).
TEST_CASE("world: departure cutscene: together: one in a vacant seat waits the cutscene as the others; he may come again in it") {
    const float seconds = 6.0F;
    for (const bool again : {false, true}) {
        CAPTURE(again);
        const auto content = CutsceneContent(seconds, true);
        GateSession gate(content);
        gate.session.Close(1);
        for (int i = 0; i < 60 && !gate.Match().Resource<PW::SeatedPlayers>()->vacant.contains(2); ++i) gate.session.Frame({Look(kAlongX)});
        REQUIRE(gate.Match().Resource<PW::SeatedPlayers>()->vacant.contains(2));
        gate.Deploy(0, 4);
        REQUIRE(gate.Match().Resource<PW::LegEnd>()->ended);
        const PW::DepartureRecord* away = gate.Match().Get<PW::DepartureRecord>(gate.two);
        REQUIRE_MESSAGE(away != nullptr, "[pvp-depart-vacant-wait] the one away has set off with the others and is there with his record");
        const PW::DepartureRecord record = *away;
        gate.session.Frames(10, {Look(kAlongX)});
        CHECK_MESSAGE(gate.Match().Alive(gate.two), "[pvp-depart-vacant-wait] the one away is not ended at once: he waits the cutscene");
        if (again) {
            gate.session.clients[1] = BuildClient(content, std::make_shared<N::MemoryLink>(gate.session.links[1].second), 2,
                                                  [c = gate.session.clock] { return *c; }, SafehouseArena(), Survival());
            for (int i = 0; i < 200 && gate.ControllerOf(gate.two) == 0; ++i) gate.session.Frame({Look(kAlongX), Look(kAlongX)});
            REQUIRE_MESSAGE(gate.ControllerOf(gate.two) != 0, "he came again within the cutscene");
            REQUIRE(TickOf(gate.Match()) - record.tick < record.cutsceneTicks);
            gate.session.Frames(10, {Look(kAlongX), Look(kAlongX)});
            K::World& client = gate.session.Client(1);
            const PW::DepartureRecord* seen = client.Get<PW::DepartureRecord>(PlayerOf(client, 2));
            REQUIRE_MESSAGE(seen != nullptr, "[pvp-depart-vacant-wait] the one who came again has his record: his Client plays from it");
            CHECK(seen->tick == record.tick);
        }
        const std::uint64_t gone = GoneAt(gate, gate.two, static_cast<int>(record.cutsceneTicks) * 2);
        REQUIRE(gone != 0);
        CHECK_MESSAGE(gone - record.tick >= record.cutsceneTicks, "[pvp-depart-vacant-wait] not before the cutscene's length");
        CHECK(gone - record.tick <= record.cutsceneTicks + 2);
        CHECK(!gate.Match().Resource<PW::SeatedPlayers>()->vacant.contains(2));
    }
}
