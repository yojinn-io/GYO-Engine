// How a round ends (pvp-extraction-loop declaration 2.1, 2.2; world/RoundEnd.hpp), from outside: the extraction points a
// scene places (read, and reached from every spawn of the shipped map, as its loot chests are), a player that uses one is out with what it
// carries while the others play on, and the two ways to fail: a death where the death rules end the round, and the
// leg's time limit.
#include <doctest/doctest.h>

#include "GateSupport.hpp"
#include "WorldTestSupport.hpp"

#include "object_fps_pvp/sim/CombatRules.hpp"
#include "object_fps_pvp/sim/TimeLimitRules.hpp"
#include "object_fps_pvp/world/CarriedWire.hpp"
#include "object_fps_pvp/world/Fixtures.hpp"
#include "object_fps_pvp/world/GameSystems.hpp"
#include "object_fps_pvp/world/Interaction.hpp"
#include "object_fps_pvp/world/RoundEnd.hpp"
#include "object_fps_pvp/world/RoundReport.hpp"
#include "object_fps_pvp/world/Scene.hpp"
#include "object_fps_pvp/world/Sight.hpp"

#include "engine/physics_3d/Collider.hpp"
#include "engine/physics_3d/Queries.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <deque>
#include <map>
#include <numbers>
#include <optional>
#include <set>
#include <string>
#include <tuple>
#include <variant>
#include <vector>

using namespace object_fps_pvp::test;
namespace sim = object_fps_pvp::sim;

namespace {

namespace P = GYO::Engine::Physics3d;

std::uint64_t Ticks(const double seconds) { return sim::TicksFor(seconds, static_cast<std::uint64_t>(kStep)); }

// The safehouse arena furnished with one extraction point, where GateContent's gate stands, on the shipped raid stage.
// takesCarried: whether the raid takes the carried items (a session of the tests' that hands nothing in needs a stage
// that seats a connection without). limit: the raid's time limit (nullopt: none).
std::shared_ptr<const PW::GameContent> PointContent(const std::optional<double> limit = std::nullopt, const bool takesCarried = false) {
    auto copy = std::make_shared<PW::GameContent>(*ShippedContent());
    std::string error;
    auto scene = ReadScene(SceneOf("extracts", R"({"at": [9.0, 0.0, 7.0], "yaw": 0.0, "size": [0.2, 2.2, 1.4], "color": [0.2, 0.8, 0.9]})"), error);
    REQUIRE_MESSAGE(scene.has_value(), error);
    copy->scenes[SafehouseArena()] = std::move(*scene);
    PW::RuleTables& raid = copy->rules.stages[Stage("raid")].layer.tables;
    raid.entry.carried = takesCarried ? sim::CarriedEntry::Taken : sim::CarriedEntry::None;
    raid.timeLimit.seconds = limit;
    return copy;
}

// The rounds EndLeg ended (each user's first EndRound) and the settlements sent, as the Match wrote them.
struct SeenRounds final {
    std::map<std::uint64_t, PW::RoundResult> ended;
    std::vector<PW::CarriedOut> outs;
};
K::SystemResult SeeRounds(K::MessageReader<PW::EndRound> ends, K::MessageReader<PW::CarriedOut> outs, K::ResMut<SeenRounds> seen) {
    for (const PW::EndRound* end : ends.Read()) {
        if (!seen.Read().ended.contains(end->userId)) seen->ended[end->userId] = end->result;
    }
    for (const PW::CarriedOut* out : outs.Read()) seen->outs.push_back(*out);
    return {};
}
O::WorldDescription WithSeenRounds(O::WorldDescription world) {
    world.build = [inner = std::move(world.build)](O::WorldSetup& setup) {
        inner(setup);
        setup.Registrar().Resource<SeenRounds>({.name = "test.SeenRounds"});
        setup.Registrar().AddSystem<&SeeRounds>(PW::FrameSystem("test.SeeRounds", std::string(O::DefaultSchedules::postUpdate)));
        setup.Prepare([](K::World& w) -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
            w.SetResource(SeenRounds{});
            return {};
        });
    };
    return world;
}

// A lone Match on the raid stage, two players (no connection: an EndRound settles neither, so what is on them stays)
// before the point, looking at it.
struct PointMatch : PlayedMatch {
    K::EntityId a = 0;
    K::EntityId b = 0;
    explicit PointMatch(std::shared_ptr<const PW::GameContent> content = PointContent())
        : PlayedMatch(std::move(content), Survival(), SafehouseArena(), &WithSeenRounds, Stage("raid")) {
        a = AddPlayer(kBeforeGate - Math::Vec3{0.0F, 0.0F, 0.4F}, kAlongX);
        b = AddPlayer(kBeforeGate + Math::Vec3{0.0F, 0.0F, 0.4F}, kAlongX);
        Steer(a, Look(kAlongX));
        Steer(b, Look(kAlongX));
        Run(4);
    }
    void Use(const K::EntityId id) {
        Steer(id, Pressed(Look(kAlongX), PW::kPressInteract));
        Run(1);
        Steer(id, Look(kAlongX));
    }
    void RunTo(const std::uint64_t tick) {
        while (TickOf(World()) < tick) Run(1);
    }
    void FallOut(const K::EntityId id) { World().GetMut<PW::PlayerBody>(id)->feet.y = World().Resource<PW::GameRules>()->arena.killHeight - 1.0F; }
    const PW::RoundOver* Over(const K::EntityId id) { return World().Get<PW::RoundOver>(id); }
    const SeenRounds& Seen() { return *World().Resource<SeenRounds>(); }
};

std::size_t HeldCount(K::World& world, const K::EntityId holder) {
    const PW::HeldItems* held = world.Get<PW::HeldItems>(holder);
    return held != nullptr ? held->size() : 0;
}

// Where a standing body can walk on an arena's walls past its extraction points and loot chests: steps of half a metre
// (the maps' voxel), from one place to a side neighbour at most half a metre higher or lower (a jump). The places are the
// voxels' corners, not their middles: an opening one voxel wide is exactly as wide as the body, and no player gets
// through it.
struct WalkGrid final {
    using Cell = std::tuple<int, int, int>;
    static constexpr float kCell = 0.5F;
    const P::BoxSet& walls;
    const PW::GameRules& rules;
    std::vector<PW::FixtureShape> fixtures{};
    std::map<Cell, bool> known{};

    static int At(const float metres) { return static_cast<int>(std::lround(metres / kCell)); }
    [[nodiscard]] static Cell CellOf(const Math::Vec3& feet) { return {At(feet.x), At(feet.y), At(feet.z)}; }
    [[nodiscard]] static Math::Vec3 FeetOf(const Cell& cell) {
        const auto& [x, y, z] = cell;
        return {static_cast<float>(x) * kCell, static_cast<float>(y) * kCell, static_cast<float>(z) * kCell};
    }
    // Whether a player standing there, looking at the middle of the fixture's box, uses it (FindInteraction's rule): the
    // box within reach of the eye, no wall before it.
    [[nodiscard]] bool Uses(const Cell& cell, const PW::FixtureShape& fixture, const float reach) const {
        PW::PlayerBody body;
        body.feet = FeetOf(cell);
        const auto stands = PW::FixturePose(fixture);
        P::Pose at;
        at.translation = stands.translation;
        at.rotation = stands.rotation;
        Math::Ray ray = PW::ViewRay(rules.characters.Player().bodySize, body);
        ray.direction = Math::Normalize(at.translation - ray.origin);
        const auto met = P::CastRay(P::Shape{PW::FixtureBox(fixture)}, at, ray, reach);
        return met.has_value() && !P::CastRay(P::Shape{walls}, P::Pose{}, ray, met->t).has_value();
    }
    // Whether the body, its feet there, overlaps a wall or a fixture deeper than a touch.
    [[nodiscard]] bool Blocked(const Math::Vec3& feet) const {
        const float radius = rules.characters.Player().bodySize.radius;
        const float half = rules.characters.Player().bodySize.height * 0.5F;
        P::Pose pose;
        pose.translation = feet + Math::Vec3{0.0F, half, 0.0F};
        const auto contact = P::FindDeepestBoxContact(P::Shape{P::CapsuleY(half - radius, radius)}, pose, walls, P::Pose{}, 0.0F);
        REQUIRE(static_cast<bool>(contact));
        if (contact->has_value() && (*contact)->contact.distance < -1.0e-3F) return true;
        return std::any_of(fixtures.begin(), fixtures.end(), [&](const PW::FixtureShape& fixture) {
            if (std::hypot(feet.x - fixture.at.x, feet.z - fixture.at.z) > std::hypot(fixture.size.x, fixture.size.z) * 0.5F + radius) return false;
            const Math::Vec3 size = PW::FixtureBox(fixture).halfExtents;
            const auto box = P::BoxSet::Build(std::array{Math::Aabb{-size, size}});
            REQUIRE(static_cast<bool>(box));
            const auto stands = PW::FixturePose(fixture);
            P::Pose at;
            at.translation = stands.translation;
            at.rotation = stands.rotation;
            const auto touch = P::FindDeepestBoxContact(P::Shape{P::CapsuleY(half - radius, radius)}, pose, box.value(), at, 0.0F);
            REQUIRE(static_cast<bool>(touch));
            return touch->has_value() && (*touch)->contact.distance < -1.0e-3F;
        });
    }
    [[nodiscard]] bool Stands(const Cell& cell) {
        const auto found = known.find(cell);
        if (found != known.end()) return found->second;
        const Math::Vec3 feet = FeetOf(cell);
        const bool inside = feet.x > 0.0F && feet.z > 0.0F && feet.x < rules.arena.width && feet.z < rules.arena.depth;
        const bool stands = inside && !Blocked(feet) && Blocked(feet - Math::Vec3{0.0F, 0.1F, 0.0F});
        known.emplace(cell, stands);
        return stands;
    }
};

} // namespace

// ---- The points in a scene.

TEST_CASE("world: extraction: a scene's points read strictly; the scene digest has their box and reach, not their color") {
    const auto data = [](const std::string& color, const std::string& size, const std::string& more = "") {
        return SceneOf("extracts", R"({"at": [9.0, 0.0, 7.0], "yaw": 0.0, "size": )" + size + R"(, "color": )" + color + more + "}");
    };
    const auto digest = [](const std::string& text) {
        std::string error;
        const auto scene = ReadScene(text, error);
        REQUIRE_MESSAGE(scene.has_value(), error);
        return PW::SceneDigest(*scene);
    };
    const auto refused = [](const std::string& text, const std::string& what) {
        std::string error;
        CHECK_FALSE_MESSAGE(ReadScene(text, error).has_value(), "[pvp-extract-read] " << text);
        CHECK_MESSAGE(error.find(what) != std::string::npos, "[pvp-extract-read] expected '" << what << "', read: " << error);
    };
    const std::uint64_t base = digest(data("[0.2, 0.8, 0.9]", "[1, 2, 1]"));
    CHECK_MESSAGE(digest(data("[0.9, 0.1, 0.1]", "[1, 2, 1]")) == base, "[pvp-extract-digest] the color is the picture's");
    CHECK_MESSAGE(digest(data("[0.2, 0.8, 0.9]", "[1, 3, 1]")) != base, "[pvp-extract-digest] the box");
    CHECK_MESSAGE(digest(data("[0.2, 0.8, 0.9]", "[1, 2, 1]", R"(, "reach": 2.0)")) != base, "[pvp-extract-digest] the reach");
    CHECK_MESSAGE(digest(SceneOf("stash", R"({"at": [9.0, 0.0, 7.0], "yaw": 0.0, "size": [1, 2, 1], "color": [0, 0, 0]})")) != base,
                  "[pvp-extract-digest] the kind");
    refused(data("[0.2, 0.8, 0.9]", "[1, 2, 1]", R"(, "seconds": 3)"), "an extraction point takes no 'seconds'");
    refused(data("[0.2, 0.8, 0.9]", "[1, 0, 1]"), "size is not three positive numbers");
    refused(SceneOf("extracts", R"({"yaw": 0.0, "size": [1, 1, 1], "color": [0, 0, 0]})"), "at");
}

TEST_CASE("world: extraction: the shipped raid's map has extraction points and loot chests, each walked to and used from every spawn, all of them standing in the way") {
    const PW::GameContent& content = *ShippedContent();
    const std::size_t raid = Stage("raid");
    std::set<std::size_t> arenas;
    for (const PW::ExpeditionContent& expedition : content.expeditions) {
        for (const auto& leg : expedition.legs) {
            if (leg.stage == raid) arenas.insert(leg.arena);
        }
    }
    REQUIRE_MESSAGE(!arenas.empty(), "[pvp-extract-walk] a shipped expedition plays the raid");
    for (const std::size_t arena : arenas) {
        CAPTURE(content.arenas[arena].id);
        PlayedMatch match(ShippedContent(), Survival(), arena, {}, raid);
        const auto* collider = match.World().Get<P::Collider>(PW::kArenaEntity);
        REQUIRE(collider != nullptr);
        WalkGrid grid{std::get<P::BoxSet>(collider->shape), *match.World().Resource<PW::GameRules>()};
        const std::vector<K::EntityId> points = match.World().Keys<PW::ExtractPoint>();
        REQUIRE_MESSAGE(!points.empty(), "[pvp-extract-walk] the raid's map has a point");
        // What a player walks to and uses, and what stands in the way: each point, each chest.
        std::map<K::EntityId, PW::FixtureShape> places;
        for (const K::EntityId point : points) places[point] = *match.World().Get<PW::FixtureShape>(point);
        const std::vector<K::EntityId> chests = match.World().Keys<PW::LootChest>();
        REQUIRE_MESSAGE(!chests.empty(), "[pvp-chest-walk] the raid's map has a chest");
        for (const K::EntityId chest : chests) places[chest] = *match.World().Get<PW::FixtureShape>(chest);
        for (const auto& [place, shape] : places) grid.fixtures.push_back(shape);
        const auto& spawns = grid.rules.arena.spawns;
        for (std::size_t spawn = 0; spawn < spawns.size(); ++spawn) {
            CAPTURE(spawn);
            const WalkGrid::Cell from = WalkGrid::CellOf(spawns[spawn].position);
            REQUIRE_MESSAGE(grid.Stands(from), "[pvp-extract-walk] the spawn's own cell");
            std::set<WalkGrid::Cell> reached{from};
            std::deque<WalkGrid::Cell> next{from};
            while (!next.empty()) {
                const auto [x, y, z] = next.front();
                next.pop_front();
                for (const auto& [dx, dz] : {std::pair{1, 0}, std::pair{-1, 0}, std::pair{0, 1}, std::pair{0, -1}}) {
                    for (const int dy : {0, 1, -1}) {
                        const WalkGrid::Cell to{x + dx, y + dy, z + dz};
                        if (reached.contains(to) || !grid.Stands(to)) continue;
                        reached.insert(to);
                        next.push_back(to);
                    }
                }
            }
            for (const auto& [place, shape] : places) {
                const auto* own = match.World().Get<PW::InteractionReach>(place);
                const float reach = own != nullptr ? own->metres : grid.rules.tables.interaction.reach;
                const bool there = std::any_of(reached.begin(), reached.end(), [&](const WalkGrid::Cell& cell) { return grid.Uses(cell, shape, reach); });
                CHECK_MESSAGE(there, "[pvp-extract-walk] [pvp-chest-walk] the place " << place << " from spawn " << spawn);
            }
        }
    }
}

// ---- The rules of the raid.

TEST_CASE("world: extraction: of the shipped fields only the extraction map's has extraction points; the training ground and the safehouse have none") {
    const PW::GameContent& content = *ShippedContent();
    std::size_t fields = 0;
    for (const PW::ExpeditionContent& expedition : content.expeditions) {
        CAPTURE(expedition.id);
        const PW::ExpeditionContent::Leg& leg = expedition.legs.front();
        if (leg.stage == Stage("field")) ++fields;
        const auto& objects = content.scenes[leg.arena].objects;
        const bool has = std::any_of(objects.begin(), objects.end(), [](const PW::SceneObject& object) { return object.kind == PW::kExtractsKind; });
        CHECK_MESSAGE(has == (expedition.id == "kiriyu_extraction_250m"), "[pvp-extract-fields-same]");
    }
    CHECK_MESSAGE(fields == 6, "[pvp-extract-fields-same] the fields looked at: " << fields);
}

TEST_CASE("world: extraction: the time limit rules read strictly; unsaid, a leg has none; the value is in the rules digest") {
    std::string error;
    const auto read = sim::ParseTimeLimitRules(R"({"version": 1, "seconds": 900})", error);
    REQUIRE_MESSAGE(read.has_value(), error);
    CHECK_MESSAGE(read->seconds == std::optional<double>{900.0}, "[pvp-extract-limit-read]");
    const auto refused = [&](const std::string& text, const std::string& what) {
        CHECK_FALSE_MESSAGE(sim::ParseTimeLimitRules(text, error).has_value(), "[pvp-extract-limit-read] " << text);
        CHECK_MESSAGE(error.find(what) != std::string::npos, "[pvp-extract-limit-read] expected '" << what << "', read: " << error);
    };
    refused(R"({"version": 2, "seconds": 900})", "version");
    refused(R"({"version": 1})", "seconds");
    refused(R"({"version": 1, "seconds": 0})", "seconds is not a finite positive number");
    refused(R"({"version": 1, "seconds": -1})", "seconds is not a finite positive number");
    refused(R"({"version": 1, "seconds": 900, "warn": 60})", "'warn'");

    const auto digest = [](const std::optional<double> limit) {
        return PointContent(limit)->RulesOf(PW::WorldEnd::Match, Survival(), Stage("raid")).digest;
    };
    CHECK_MESSAGE(digest(std::nullopt) != digest(900.0), "[pvp-extract-limit-digest] whether there is one");
    CHECK_MESSAGE(digest(600.0) != digest(900.0), "[pvp-extract-limit-digest] how long");
}

TEST_CASE("world: extraction: the shipped raid ends a round at a death and after fifteen minutes; the other stages respawn and have no limit") {
    const PW::GameContent& content = *ShippedContent();
    for (const PW::WorldEnd end : {PW::WorldEnd::Match, PW::WorldEnd::Local}) {
        const PW::RuleTables raid = content.RulesOf(end, Survival(), Stage("raid")).tables;
        CHECK_MESSAGE(raid.death.after == sim::AfterDeath::End, "[pvp-extract-raid-shipped]");
        CHECK_MESSAGE(raid.death.afterSeconds == 3.0, "[pvp-extract-raid-shipped]");
        CHECK_MESSAGE(raid.death.onDeath == sim::ItemsOnDeath::Corpse, "[pvp-extract-raid-shipped]");
        CHECK_MESSAGE(raid.timeLimit.seconds == std::optional<double>{900.0}, "[pvp-extract-raid-shipped]");
        CHECK_MESSAGE(raid.entry.Takes(), "[pvp-extract-raid-shipped] it takes what the save carries");
        CHECK_MESSAGE(raid.harm.playersTakeDamage, "[pvp-extract-raid-shipped]");
        for (const char* other : {"training", "field", "safehouse"}) {
            CAPTURE(other);
            const PW::RuleTables tables = content.RulesOf(end, Survival(), Stage(other)).tables;
            CHECK_MESSAGE(tables.death.after == sim::AfterDeath::Respawn, "[pvp-extract-others-same]");
            CHECK_MESSAGE(tables.death.afterSeconds == 3.0, "[pvp-extract-others-same]");
            CHECK_MESSAGE(!tables.timeLimit.seconds.has_value(), "[pvp-extract-others-same]");
        }
    }
}

TEST_CASE("world: extraction: the limit counts from the start of the match on the leg; none before it, none without the rule") {
    PW::GameRules rules = MatchRules(*ShippedContent());
    constexpr std::uint64_t kNanos = 1'000'000'000 / 64;
    PW::MatchInfo info;
    info.phase = PW::MatchPhase::Playing;
    info.startTick = 100;
    CHECK_MESSAGE(!PW::LimitTick(rules, info, kNanos).has_value(), "[pvp-extract-limit-tick] no rule: no limit");
    rules.tables.timeLimit.seconds = 2.0;
    CHECK_MESSAGE(PW::LimitTick(rules, info, kNanos) == std::optional<std::uint64_t>{100 + sim::TicksFor(2.0, kNanos)},
                  "[pvp-extract-limit-tick] from the start");
    info.phase = PW::MatchPhase::Waiting;
    CHECK_MESSAGE(!PW::LimitTick(rules, info, kNanos).has_value(), "[pvp-extract-limit-tick] not while the match waits to start");
}

// ---- Extracting.

TEST_CASE("world: extraction: E at a point: that player is out in that step, once, with what it carries on it; the other plays on") {
    PointMatch match;
    REQUIRE(match.Over(match.a) == nullptr);
    const std::size_t carried = HeldCount(match.World(), match.a);
    REQUIRE(carried > 0);
    match.Use(match.a);
    const PW::RoundOver* over = match.Over(match.a);
    REQUIRE_MESSAGE(over != nullptr, "[pvp-extract-use] at once: no channel");
    const PW::RoundOver first = *over;
    CHECK_MESSAGE(first.result == PW::RoundResult::Extracted, "[pvp-extract-use]");
    CHECK_MESSAGE(HeldCount(match.World(), match.a) == carried, "[pvp-extract-use] what it carries stays on it");
    CHECK_MESSAGE(match.Over(match.b) == nullptr, "[pvp-extract-one] the other's round goes on");
    match.Run(2);
    REQUIRE_MESSAGE(match.Seen().ended.contains(match.a), "[pvp-extract-ends] the Match ends its game");
    CHECK_MESSAGE(match.Seen().ended.at(match.a) == PW::RoundResult::Extracted, "[pvp-extract-ends] with its result");
    CHECK_MESSAGE(!match.Seen().ended.contains(match.b), "[pvp-extract-one]");
    match.Use(match.a);
    match.Run(2);
    CHECK_MESSAGE(*match.Over(match.a) == first, "[pvp-extract-once] the first use is the one that counts");
}

TEST_CASE("world: extraction: a player whose round is over leaves no corpse if it dies before the frame settles it") {
    PointMatch match;
    match.Use(match.a);
    REQUIRE(match.Over(match.a) != nullptr);
    const std::size_t carried = HeldCount(match.World(), match.a);
    match.FallOut(match.a);
    match.Run(2);
    REQUIRE(match.Combat(match.a).life == sim::LifeState::Dead);
    CHECK_MESSAGE(match.World().Keys<PW::Corpse>().empty(), "[pvp-extract-over-no-corpse]");
    CHECK_MESSAGE(HeldCount(match.World(), match.a) == carried, "[pvp-extract-over-no-corpse] it takes out what it carried");
}

TEST_CASE("world: extraction: in a session: the one who extracts is settled with exactly what it carried and gone; the other plays on, controlled") {
    const auto content = PointContent();
    const auto onRaid = [](PW::WorldOptions& options) { options.stage = Stage("raid"); };
    Session session(2, 4, SafehouseArena(), content, {}, 60, std::nullopt, content, Survival(), {}, LoadoutForUsers(), &WithSeenRounds, onRaid);
    session.Frames(60);
    K::World& match = session.Match();
    const K::EntityId one = PlayerOf(match, 1);
    const K::EntityId two = PlayerOf(match, 2);
    REQUIRE((one != 0 && two != 0));
    match.GetMut<PW::PlayerBody>(one)->feet = kBeforeGate - Math::Vec3{0.0F, 0.0F, 0.4F};
    match.GetMut<PW::PlayerBody>(two)->feet = kBeforeGate + Math::Vec3{0.0F, 0.0F, 0.4F};
    session.Frames(30, {Look(kAlongX), Look(kAlongX)});
    REQUIRE(match.Alive(one));
    session.Frame({Pressed(Look(kAlongX), PW::kPressInteract), Look(kAlongX)});
    for (int i = 0; i < 40 && match.Alive(one); ++i) session.Frame({Look(kAlongX), Look(kAlongX)});
    CHECK_MESSAGE(!match.Alive(one), "[pvp-extract-settle] settled and gone, no wait for its Client's loading");
    const SeenRounds& seen = *match.Resource<SeenRounds>();
    REQUIRE_MESSAGE(seen.outs.size() == 1, "[pvp-extract-settle] one settlement");
    CHECK_MESSAGE(seen.outs.front().result == PW::RoundResult::Extracted, "[pvp-extract-settle]");
    CHECK_MESSAGE(seen.outs.front().items == PlayerLoadout(), "[pvp-extract-settle] what it carried");
    CHECK_MESSAGE(match.Alive(two), "[pvp-extract-one]");
    CHECK_MESSAGE(match.Keys<PW::Corpse>().empty(), "[pvp-extract-settle] its items are nowhere in the World");
    CHECK(OrphanItems(match).empty());
    const Math::Vec3 before = match.Get<PW::PlayerBody>(two)->feet;
    PW::PlayerInput walk = Look(kAlongX + std::numbers::pi_v<float>);
    walk.forward = 1.0F;
    session.Frames(40, {std::nullopt, walk});
    const Math::Vec3 after = match.Get<PW::PlayerBody>(two)->feet;
    CHECK_MESSAGE(std::hypot(after.x - before.x, after.z - before.z) > 0.5F, "[pvp-extract-one] its Client still controls it");
}

TEST_CASE("world: extraction: what a player has in its quick slot is taken out with it") {
    const auto content = PointContent();
    std::map<std::uint64_t, std::vector<PW::CarriedItem>> carried = LoadoutForUsers();
    carried[1].push_back(PW::CarriedItem{"bandage", "quick", 0, 2});
    Session session(1, 4, SafehouseArena(), content, {}, 60, std::nullopt, content, Survival(), {}, carried, &WithSeenRounds,
                    [](PW::WorldOptions& options) { options.stage = Stage("raid"); });
    session.Frames(60);
    K::World& match = session.Match();
    const K::EntityId one = PlayerOf(match, 1);
    REQUIRE(one != 0);
    match.GetMut<PW::PlayerBody>(one)->feet = kBeforeGate;
    session.Frames(30, {Look(kAlongX)});
    session.Frame({Pressed(Look(kAlongX), PW::kPressInteract)});
    for (int i = 0; i < 40 && match.Alive(one); ++i) session.Frame({Look(kAlongX)});
    const SeenRounds& seen = *match.Resource<SeenRounds>();
    REQUIRE(seen.outs.size() == 1U);
    CHECK_MESSAGE(seen.outs.front().result == PW::RoundResult::Extracted, "the premise: out");
    CHECK_MESSAGE(seen.outs.front().items == carried[1], "[pvp-quick-extract]");
}

// ---- What a round came to (pvp-result-page declaration 2.1).

TEST_CASE("world: extraction: the report: how the round ended and how long it was played, from the start of the match on the leg") {
    const std::uint64_t second = Ticks(1.0);
    PW::MatchInfo info;
    info.phase = PW::MatchPhase::Playing;
    info.startTick = 100;
    PW::PlayerCombat combat;
    const PW::RoundTally tally{3, {{"nail_ammo", "pocket_1", 0, 60}}};
    const std::vector<PW::CarriedItem> now = {{"nailer_v2", "primary", 5, 0}};
    const auto report = [&](const PW::RoundResult result, const std::uint64_t over) {
        const PW::RoundOver ended{result, over};
        return PW::ReportRound(result, &ended, combat, tally, now, info, over + 5 * second, static_cast<std::uint64_t>(kStep));
    };
    const PW::RoundReport out = report(PW::RoundResult::Extracted, 100 + 90 * second);
    CHECK_MESSAGE(out == (PW::RoundReport{PW::RoundCause::Extracted, 90, 3, {}}), "[pvp-result-report] out: nothing lost, " << out.seconds);
    const PW::RoundReport late = report(PW::RoundResult::Failed, 100 + 90 * second);
    CHECK_MESSAGE(late == (PW::RoundReport{PW::RoundCause::TimeUp, 90, 3, now}), "[pvp-result-report] too late, with what it has on it");
    // It died two seconds before its round was over: whatever ended it, it died, and what it had then is lost.
    combat.life = sim::LifeState::Dead;
    combat.lifeTick = 100 + 88 * second;
    const PW::RoundReport died = report(PW::RoundResult::Failed, 100 + 90 * second);
    CHECK_MESSAGE(died == (PW::RoundReport{PW::RoundCause::Died, 88, 3, tally.carriedAtDeath}), "[pvp-result-report-died] " << died.seconds);
    // Dead in the step after its round was over, before the frame settled it: too late, not dead.
    combat.lifeTick = 100 + 90 * second + 1;
    CHECK_MESSAGE(report(PW::RoundResult::Failed, 100 + 90 * second) == late, "[pvp-result-report] a death after the end is not the round's");
    // Before the match starts nothing is played.
    info.phase = PW::MatchPhase::Waiting;
    CHECK_MESSAGE(report(PW::RoundResult::Extracted, 100 + 90 * second).seconds == 0U, "[pvp-result-report]");
}

// ---- Failing.

TEST_CASE("world: extraction: where a death ends the round, the dead does not respawn: it has failed once the rules' seconds are over") {
    PointMatch match;
    match.FallOut(match.a);
    match.Run(1);
    REQUIRE(match.Combat(match.a).life == sim::LifeState::Dead);
    const std::uint64_t died = match.Combat(match.a).lifeTick;
    CHECK_MESSAGE(match.World().Keys<PW::Corpse>().size() == 1, "[pvp-extract-death-corpse] its items stay on its corpse");
    match.RunTo(died + Ticks(3.0) - 1);
    CHECK_MESSAGE(match.Over(match.a) == nullptr, "[pvp-extract-death-seconds] not before");
    match.RunTo(died + Ticks(3.0) + 1);
    const PW::RoundOver* over = match.Over(match.a);
    REQUIRE_MESSAGE(over != nullptr, "[pvp-extract-death-end]");
    CHECK_MESSAGE(over->result == PW::RoundResult::Failed, "[pvp-extract-death-end]");
    CHECK_MESSAGE(over->tick == died + Ticks(3.0), "[pvp-extract-death-seconds] at that step");
    match.Run(64);
    CHECK_MESSAGE(match.Combat(match.a).life == sim::LifeState::Dead, "[pvp-extract-no-respawn]");
    CHECK_MESSAGE(match.Combat(match.a).lives == 1U, "[pvp-extract-no-respawn]");
    CHECK_MESSAGE(match.Seen().ended.at(match.a) == PW::RoundResult::Failed, "[pvp-extract-death-end] its game ends, failed");
    CHECK_MESSAGE(match.Over(match.b) == nullptr, "[pvp-extract-one] the other's round goes on");
}

TEST_CASE("world: extraction: at the time limit whoever is still there has failed; one who uses a point in that very step is out") {
    PointMatch match(PointContent(1.0));
    const auto limit = PW::LimitTick(*match.World().Resource<PW::GameRules>(), *match.World().Resource<PW::MatchInfo>(),
                                     static_cast<std::uint64_t>(kStep));
    REQUIRE(limit.has_value());
    match.RunTo(*limit - 1);
    CHECK_MESSAGE((match.Over(match.a) == nullptr && match.Over(match.b) == nullptr), "[pvp-extract-limit] not before");
    match.Steer(match.a, Pressed(Look(kAlongX), PW::kPressInteract));
    match.RunTo(*limit);
    REQUIRE_MESSAGE((match.Over(match.a) != nullptr && match.Over(match.b) != nullptr), "[pvp-extract-limit] both rounds are over");
    CHECK_MESSAGE(match.Over(match.b)->result == PW::RoundResult::Failed, "[pvp-extract-limit]");
    CHECK_MESSAGE(match.Over(match.b)->tick == *limit, "[pvp-extract-limit] at that step");
    CHECK_MESSAGE(match.Over(match.a)->result == PW::RoundResult::Extracted, "[pvp-extract-limit-last-step]");
}

TEST_CASE("world: extraction: one that has set off at a gate before the time limit is not late; the other has failed") {
    PointMatch match(PointContent(1.0));
    const auto limit = PW::LimitTick(*match.World().Resource<PW::GameRules>(), *match.World().Resource<PW::MatchInfo>(),
                                     static_cast<std::uint64_t>(kStep));
    REQUIRE(limit.has_value());
    match.World().Insert(match.a, PW::DepartureRecord{});
    match.RunTo(*limit + 1);
    CHECK_MESSAGE(match.Over(match.a) == nullptr, "[pvp-extract-limit-departed]");
    REQUIRE(match.Over(match.b) != nullptr);
    CHECK(match.Over(match.b)->result == PW::RoundResult::Failed);
}

TEST_CASE("world: extraction: a player without a departure once the leg has ended has failed") {
    PointMatch match;
    match.World().ResourceMut<PW::LegEnd>()->ended = true;
    match.Run(1);
    REQUIRE((match.Seen().ended.contains(match.a) && match.Seen().ended.contains(match.b)));
    CHECK_MESSAGE(match.Seen().ended.at(match.a) == PW::RoundResult::Failed, "[pvp-extract-late-seated] it takes nothing out");
}

TEST_CASE("world: extraction: the next leg does not wait for one whose round ends in the frame the leg moves on") {
    PointMatch match;
    match.World().ResourceMut<PW::LegEnd>()->ended = true;
    match.World().ResourceMut<PW::NextLeg>()->exists = true;
    match.Use(match.b);
    REQUIRE(match.Seen().ended.contains(match.b));
    REQUIRE(match.World().Resource<PW::NextLeg>()->due);
    CHECK_MESSAGE(match.World().Resource<PW::NextLeg>()->expect == std::vector<std::uint64_t>{match.a}, "[pvp-extract-next-expects]");
}
