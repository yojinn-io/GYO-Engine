// The game in a World (world/PvpWorld.hpp), from outside: a lone Match whose players the test puts in and steers
// (movement against the shipped arena's walls, the jump, the stance, the weapon, the judgement, death and respawn),
// and a Match with Clients over memory links (connect, seat, control, prediction, the Match's judgement reaching
// both Clients, the full room). Port declaration, section 3.
#include <doctest/doctest.h>

#include <map>
#include <set>

#include "WorldTestSupport.hpp"

#include "engine/math/scalar/Constants.hpp"
#include "engine/physics_3d/Collider.hpp"
#include "engine/net/NetService.hpp"
#include "engine/net/Replication.hpp"
#include "engine/physics_3d/Shapes.hpp"
#include "object_fps_pvp/character/CharacterRig.hpp"
#include "object_fps_pvp/world/BodyHits.hpp"
#include "object_fps_pvp/world/Sight.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>

using namespace object_fps_pvp::test;
namespace sim = object_fps_pvp::sim;

namespace {

// The shipped weapon's magazine and the shipped character's most HP (what the tests' players carry and have).
std::uint32_t Capacity() { return ShippedContent()->weapons.front().rules.magazine->capacity; }
std::uint32_t MaximumHp() { return ShippedContent()->characters.Player().stats.maximumHp; }

// A lone Match of a content, playing its first team rule: players are put in by the test outside every allotter range,
// their input written directly.
struct LoneMatch : PlayedMatch {
    explicit LoneMatch(std::shared_ptr<const PW::GameContent> content = ShippedContent()) : PlayedMatch(std::move(content), 0) {}
    // Other walls than the map's (a test's own geometry).
    void SetWalls(const std::vector<Math::Aabb>& boxes) {
        auto built = GYO::Engine::Physics3d::BoxSet::Build(boxes);
        REQUIRE(static_cast<bool>(built));
        World().Insert(PW::kArenaEntity, GYO::Engine::Physics3d::Collider{GYO::Engine::Physics3d::Shape{std::move(*built)}});
    }
};

PW::PlayerInput Input(const float forward, const float right, const float yaw, const float pitch = 0.0F) {
    PW::PlayerInput input;
    input.present = 1;
    input.forward = forward;
    input.right = right;
    input.yaw = yaw;
    input.pitch = pitch;
    return input;
}

constexpr float kHalfPi = std::numbers::pi_v<float> / 2;

} // namespace

TEST_CASE("world: a player walks at the rules' speed and stops at the wall, at its radius and skin") {
    LoneMatch match;
    const K::EntityId walker = match.AddPlayer({5, 0, 5});
    match.Steer(walker, Input(1, 0, 0));
    match.Run(64);
    // One second at the shipped speed along +Z.
    const float speed = ShippedContent()->characters.Player().movementAbility->movementSpeed;
    CHECK(match.Body(walker).feet.z == doctest::Approx(5.0F + speed).epsilon(1e-3));
    CHECK(match.Body(walker).feet.x == doctest::Approx(5.0));
    CHECK(match.Body(walker).feet.y == 0.0F);
    CHECK(match.Body(walker).grounded == 1);
    match.Run(64 * 6);
    // The +Z wall starts at z = 20: the capsule stops at its radius (0.25) and the skin (0.01).
    CHECK(match.Body(walker).feet.z == doctest::Approx(20.0 - 0.25 - 0.01).epsilon(1e-4));
    // Sideways into the pillar (x in [9, 11], z in [9, 11]).
    const K::EntityId side = match.AddPlayer({5, 0, 10});
    match.Steer(side, Input(0, 1, 0));
    match.Run(64 * 3);
    CHECK(match.Body(side).feet.x == doctest::Approx(9.0 - 0.25 - 0.01).epsilon(1e-4));
    CHECK(match.Body(side).feet.z == doctest::Approx(10.0));
}

TEST_CASE("world: a held input keeps the holds and drops every press; the input's codec reads back what it wrote") {
    LoneMatch match;
    const N::NetWorldLink* link = match.World().Resource<N::NetWorldLink>();
    REQUIRE(link != nullptr);
    const std::shared_ptr<const N::NetRegistry> registry = link->registry;
    REQUIRE(registry != nullptr);
    const N::InputOptions<PW::PlayerInput>* options = nullptr;
    for (const auto& entry : registry->inputs) {
        if (entry->key == K::KeyOf<PW::PlayerInput>()) options = static_cast<const N::InputOptions<PW::PlayerInput>*>(entry->options.get());
    }
    REQUIRE(options != nullptr);
    PW::PlayerInput every = Input(0.5F, -0.25F, 1.0F, 0.125F);
    for (const PW::PressKey key : {PW::kPressJump, PW::kPressFire, PW::kPressReload, PW::kPressInteract, PW::kPressPickUp, PW::kPressStopSearch, PW::kPressQuickUse}) every.Press(key, true);
    for (const PW::HoldKey key : {PW::kHoldCrouch, PW::kHoldReady, PW::kHoldFire}) every.Hold(key, true);
    every.select = 2;
    PW::PlayerInput held = every;
    REQUIRE(options->held);
    options->held(held);
    CHECK_MESSAGE(held.presses == 0, "[pvp-input-held] a held input has no press (interact too): " << int{held.presses});
    CHECK_MESSAGE(held.holds == every.holds, "[pvp-input-held] a held input keeps its holds: " << int{held.holds});
    CHECK_MESSAGE(held.select == 0, "[ws-input-held-select] a held input asks for no change of weapons");
    CHECK(held.present == every.present);
    CHECK(held.forward == every.forward);
    std::vector<std::byte> bytes;
    N::NetWriter writer(bytes);
    options->codec.encode(writer, every);
    N::NetReader reader(bytes);
    PW::PlayerInput read;
    REQUIRE(options->codec.decode(reader, read));
    CHECK_MESSAGE(read == every, "[pvp-input-codec] the codec reads back every key");
    CHECK(options->codec.version == 6);
}

namespace {

// A Client the game did not make: what it sends of its inputs goes through `change` first. Its own World plays them as
// they were given, so what comes of the change is the Match's alone.
void SendChanged(K::World& client, const std::function<void(PW::PlayerInput&)>& change) {
    int changed = 0;
    for (const auto& entry : client.Resource<N::NetWorldLink>()->registry->inputs) {
        if (entry->key != K::KeyOf<PW::PlayerInput>()) continue;
        ++changed;
        auto& codec = static_cast<N::InputOptions<PW::PlayerInput>*>(const_cast<void*>(entry->options.get()))->codec;
        codec.encode = [encode = codec.encode, change](N::NetWriter& writer, PW::PlayerInput input) {
            change(input);
            encode(writer, input);
        };
    }
    REQUIRE(changed == 1);
}

} // namespace

TEST_CASE("world: an input with a number that is not finite is dropped at the Match, which goes on for everyone") {
    struct Bad final {
        float PW::PlayerInput::* field = nullptr;
        float value = 0.0F;
        bool acts = true;  // the bad inputs fire too; else they only turn the body the other player shoots at
    } bad;
    constexpr float kNaN = std::numeric_limits<float>::quiet_NaN(), kInfinity = std::numeric_limits<float>::infinity();
    for (const auto& [name, field] : {std::pair{"forward", &PW::PlayerInput::forward}, std::pair{"right", &PW::PlayerInput::right},
                                      std::pair{"yaw", &PW::PlayerInput::yaw}, std::pair{"pitch", &PW::PlayerInput::pitch}}) {
        for (const float value : {kNaN, kInfinity, -kInfinity}) {
            SUBCASE((std::string(name) + " " + std::to_string(value)).c_str()) { bad = {field, value}; }
        }
    }
    SUBCASE("yaw nan, of a body shot at") { bad = {&PW::PlayerInput::yaw, kNaN, false}; }

    Session session(2, 4);
    session.Frames(90);
    K::World& match = session.Match();
    const K::EntityId sender = PlayerOf(match, 1), other = PlayerOf(match, 2);
    REQUIRE((sender != 0 && other != 0));
    match.GetMut<PW::PlayerBody>(sender)->feet = {5, 0, 8};
    match.GetMut<PW::PlayerBody>(other)->feet = {5, 0, 3};
    // They look at each other; the other's shot goes at the sender's chest.
    const PW::PlayerInput looks = Input(0, 0, std::numbers::pi_v<float>);
    const PW::PlayerInput aims = Input(0, 0, 0, std::atan2(0.4F, 5.0F));
    const auto firing = [](PW::PlayerInput input) {
        input.Press(PW::kPressFire, true);
        return input;
    };
    // The bad inputs are marked by a key nothing else here holds.
    SendChanged(session.Client(0), [bad](PW::PlayerInput& input) {
        if (input.Held(PW::kHoldReadyToGo)) input.*bad.field = bad.value;
    });
    PW::PlayerInput sent = bad.acts ? firing(looks) : looks;
    sent.Hold(PW::kHoldReadyToGo, true);
    session.Frames(30, {looks, aims});

    const auto shots = [&](const K::EntityId player) { return match.Get<PW::PlayerCombat>(player)->shots; };
    const auto unread = [&] {
        std::uint64_t count = 0;
        for (const K::EntityId id : match.Keys<N::PeerLedger>()) count += match.Get<N::PeerLedger>(id)->drops[static_cast<std::size_t>(N::ReplicaDrop::Malformed)];
        return count;
    };
    REQUIRE(unread() == 0);
    const std::uint32_t senderShots = shots(sender), otherShots = shots(other);
    bool reached = false, turned = false;
    for (int i = 0; i < 30; ++i) {
        session.Frame({i < 10 ? sent : looks, i == 5 ? firing(aims) : aims});
        reached = reached || match.Get<PW::PlayerInput>(sender)->Held(PW::kHoldReadyToGo);
        const PW::PlayerBody& body = *match.Get<PW::PlayerBody>(sender);
        turned = turned || !std::isfinite(body.yaw) || !std::isfinite(body.pitch);
    }
    CHECK_MESSAGE(!reached, "[pvp-input-finite] none of the bad inputs is played");
    CHECK_MESSAGE(!turned, "[pvp-input-finite] the body's view stays a direction");
    CHECK_MESSAGE(shots(sender) == senderShots, "[pvp-input-finite] nor what they press");
    CHECK_MESSAGE(unread() > 0, "[pvp-input-finite] they are counted as unreadable");
    CHECK_MESSAGE(shots(other) == otherShots + 1, "[pvp-input-finite-other] the other player plays on");
    CHECK_MESSAGE(match.Get<PW::ShotRecord>(other)->target == sender, "[pvp-input-finite-other] and hits the sender's body");
    // The sender is not put out: its next good input is played.
    session.Frame({firing(looks), aims});
    session.Frames(20, {looks, aims});
    CHECK_MESSAGE(shots(sender) == senderShots + 1, "[pvp-input-finite] the good inputs after them are played");
}

TEST_CASE("world: a HitLog operation the game does not know is refused and leaves the HitLog as it was") {
    // The operations go by the codec the net Module makes from their fields, which reads any op byte: the game's
    // ApplyDiff is what refuses one it does not know (a client then asks for the HitLog whole: net's own tests).
    PW::HitLog log;
    log.hits = {PW::Hit{40, 7, PartNamed("head")}};
    const PW::HitLog before = log;
    const PW::HitLog::Diff unknown{static_cast<PW::HitLog::Diff::Op>(7), PW::Hit{41, 8, PartNamed("body")}};
    CHECK_MESSAGE(!PW::HitLog::ApplyDiff(log, unknown), "[pvp-hitlog-unknown-op] an unknown op is refused");
    CHECK(log == before);
    CHECK(PW::HitLog::ApplyDiff(log, PW::HitLog::Diff{PW::HitLog::Diff::Op::Add, PW::Hit{41, 8, PartNamed("body")}}));
    CHECK(log.Count() == 2);
}

TEST_CASE("world: a player without input neither moves nor turns") {
    LoneMatch match;
    const K::EntityId idle = match.AddPlayer({5, 0, 5}, 1.0F);
    PW::PlayerInput absent = Input(1, 1, 2.0F);
    absent.present = 0;
    match.Steer(idle, absent);
    match.Run(32);
    CHECK(match.Body(idle).feet.x == 5.0F);
    CHECK(match.Body(idle).feet.z == 5.0F);
    CHECK(match.Body(idle).yaw == 1.0F);
}

TEST_CASE("world: a jump rises to the rules' height and lands") {
    LoneMatch match;
    const K::EntityId jumper = match.AddPlayer({5, 0, 5});
    PW::PlayerInput jump = Input(0, 0, 0);
    jump.Press(PW::kPressJump, true);
    match.Steer(jumper, jump);
    match.Run(1);
    match.Steer(jumper, Input(0, 0, 0));
    float peak = 0;
    bool left = false;
    for (int i = 0; i < 64; ++i) {
        match.Run(1);
        peak = std::max(peak, match.Body(jumper).feet.y);
        left = left || match.Body(jumper).grounded == 0;
    }
    CHECK(left);
    CHECK(peak <= 0.6F + 1e-4F);
    CHECK(peak > 0.59F);
    CHECK(match.Body(jumper).feet.y == 0.0F);
    CHECK(match.Body(jumper).grounded == 1);
}

TEST_CASE("world: a crouched player under a low roof cannot stand up until it leaves it") {
    // The shipped content with a roof from y 1.5 to 3 over x in [8, 12] for walls (no pillar).
    LoneMatch match;
    match.SetWalls({{{8.0F, 1.5F, 0.0F}, {12.0F, 3.0F, 20.0F}}});
    const K::EntityId player = match.AddPlayer({6, 0, 5});
    PW::PlayerInput crouch = Input(0, 1, 0);
    crouch.Hold(PW::kHoldCrouch, true);
    match.Steer(player, crouch);
    match.Run(64);  // 1.89 units a second: from x 6 to 7.9
    match.Run(64);  // under the roof: x 9.8
    REQUIRE(match.Body(player).crouched == 1);
    REQUIRE(match.Body(player).feet.x > 8.5F);
    // Let go of crouch under the roof: still crouched, still at the crouched speed.
    match.Steer(player, Input(0, 1, 0));
    match.Run(16);
    CHECK(match.Body(player).crouched == 1);
    // Out from under the roof (x > 12 + radius): it stands.
    match.Run(64 * 3);
    CHECK(match.Body(player).feet.x > 12.3F);
    CHECK(match.Body(player).crouched == 0);
}

TEST_CASE("world: a shot hits the player in front, the cooldown holds the next, four body hits kill, the respawn is the farthest spawn") {
    LoneMatch match;
    // A at (5, 0, 3) looking +Z at B at (5, 0, 8); nothing between them (the pillar is at x 9 to 11).
    const K::EntityId a = match.AddPlayer({5, 0, 3}, 0.0F);
    const K::EntityId b = match.AddPlayer({5, 0, 8}, std::numbers::pi_v<float>);
    // From the eye (1.6) at B's chest (1.2): the bones' body shape.
    const float chest = -std::atan2(1.2F - 1.6F, 5.0F);
    PW::PlayerInput fire = Input(0, 0, 0, chest);
    fire.Press(PW::kPressFire, true);
    match.Steer(a, fire);
    match.Run(1);
    const std::uint64_t firstShot = TickOf(match.World());
    CHECK(match.Rounds(a) == Capacity() - 1);
    CHECK(match.Combat(a).lastShotTick == firstShot);
    const PW::ShotRecord& shot = *match.World().Get<PW::ShotRecord>(a);
    CHECK(shot.kind == sim::ShotHitKind::Body);
    CHECK(shot.target == b);
    CHECK(shot.part == PartNamed("body"));
    CHECK(shot.damage == 25'000);
    // On B's front: its feet are 5 ahead, and its chest is about over them (it leans back a little as it stands).
    CHECK(shot.distance > 4.5F);
    CHECK(shot.distance < 5.1F);
    CHECK(match.Combat(b).hp == MaximumHp() - 25'000);
    const PW::HitLog& hits = *match.World().Get<PW::HitLog>(b);
    CHECK(hits.Count() == 1);
    REQUIRE(hits.Last() != nullptr);
    CHECK(hits.Last()->attacker == a);
    CHECK(hits.Last()->tick == firstShot);
    // A press in the cooldown (11 steps at 64 Hz) fires nothing.
    match.Run(1);
    CHECK(match.Rounds(a) == Capacity() - 1);
    match.Steer(a, Input(0, 0, 0, chest));
    match.Run(12);
    for (int shotIndex = 0; shotIndex < 3; ++shotIndex) {
        match.Steer(a, fire);
        match.Run(1);
        match.Steer(a, Input(0, 0, 0, chest));
        match.Run(11);
    }
    CHECK(match.Rounds(a) == Capacity() - 4);
    CHECK(match.Combat(b).hp == 0);
    CHECK(match.Combat(b).life == sim::LifeState::Dead);
    const std::uint64_t respawnTick = match.Combat(b).respawnTick;
    // Three seconds after the fourth hit (192 steps).
    REQUIRE(match.World().Get<PW::HitLog>(b)->Last() != nullptr);
    CHECK(respawnTick == match.World().Get<PW::HitLog>(b)->Last()->tick + 192);
    // A dead player is not hit.
    match.Steer(a, fire);
    match.Run(1);
    CHECK(match.World().Get<PW::ShotRecord>(a)->kind != sim::ShotHitKind::Body);
    match.Steer(a, Input(0, 0, 0, chest));
    while (TickOf(match.World()) < respawnTick) match.Run(1);
    CHECK(match.Combat(b).life == sim::LifeState::Alive);
    CHECK(match.Combat(b).hp == MaximumHp());
    CHECK(match.Combat(b).lives == 2);
    CHECK(match.World().Get<PW::HitLog>(b)->Count() == 0);
    // The spawn farthest from A (at (5, 0, 3)): (5, 0, 12).
    CHECK(match.Body(b).feet.z == 12.0F);
    CHECK(match.Body(b).feet.x == 5.0F);
}

TEST_CASE("world: the pillar stops a shot") {
    LoneMatch match;
    // A at (7, 0, 10) looking +X at B at (13, 0, 10): the pillar (x 9 to 11) is between them.
    const K::EntityId a = match.AddPlayer({7, 0, 10}, kHalfPi);
    const K::EntityId b = match.AddPlayer({13, 0, 10});
    PW::PlayerInput fire = Input(0, 0, kHalfPi);
    fire.Press(PW::kPressFire, true);
    match.Steer(a, fire);
    match.Run(1);
    const PW::ShotRecord& shot = *match.World().Get<PW::ShotRecord>(a);
    CHECK(shot.kind == sim::ShotHitKind::World);
    CHECK(shot.distance == doctest::Approx(2.0).epsilon(1e-3));
    CHECK(match.Combat(b).hp == MaximumHp());
}

TEST_CASE("world: an empty magazine fires nothing; a reload fills it after the reload time") {
    LoneMatch match;
    const K::EntityId a = match.AddPlayer({5, 0, 3});
    PW::PlayerInput fire = Input(0, 0, kHalfPi);
    fire.Press(PW::kPressFire, true);
    for (std::uint32_t i = 0; i < Capacity(); ++i) {
        match.Steer(a, fire);
        match.Run(1);
        match.Steer(a, Input(0, 0, kHalfPi));
        match.Run(11);
    }
    REQUIRE(match.Rounds(a) == 0);
    const std::uint32_t shots = match.Combat(a).shots;
    match.Steer(a, fire);
    match.Run(1);
    CHECK(match.Combat(a).shots == shots);
    PW::PlayerInput reload = Input(0, 0, kHalfPi);
    reload.Press(PW::kPressReload, true);
    match.Steer(a, reload);
    match.Run(1);
    const std::uint64_t started = TickOf(match.World());
    CHECK(match.Timing(a).reloadEndTick == started + 96);
    match.Steer(a, fire);
    match.Run(1);
    CHECK(match.Combat(a).shots == shots);  // no shot while reloading
    match.Steer(a, Input(0, 0, kHalfPi));
    while (TickOf(match.World()) < started + 96) match.Run(1);
    CHECK(match.Rounds(a) == Capacity());
    CHECK(match.Timing(a).reloadEndTick == 0);
}

// ---- The Match with Clients

namespace {

std::size_t PeerCount(K::World& world) {
    std::size_t count = 0;
    for (const K::EntityId id : world.Entities()) count += world.Get<N::Peer>(id) != nullptr ? 1 : 0;
    return count;
}

} // namespace

TEST_CASE("world: two Clients connect, each gets a player, controls its own and sees the other") {
    Session session(2, 4);
    session.Frames(90);
    REQUIRE(PeerCount(session.Match()) == 2);
    const K::EntityId one = PlayerOf(session.Match(), 1);
    const K::EntityId two = PlayerOf(session.Match(), 2);
    REQUIRE(one != 0);
    REQUIRE(two != 0);
    // Seated at two different spawns.
    CHECK(session.Match().Get<PW::PlayerBody>(one)->feet.z != session.Match().Get<PW::PlayerBody>(two)->feet.z);
    for (std::size_t i = 0; i < 2; ++i) {
        CAPTURE(i);
        K::World& client = session.Client(i);
        CHECK(PlayerOf(client, 1) == one);
        CHECK(PlayerOf(client, 2) == two);
        CHECK(PW::OwnPlayer(client) == (i == 0 ? one : two));
        CHECK(client.Resource<PW::ThisLeg>()->leg.arenaId == "pvp_training_v1");
        CHECK(client.Resource<PW::MatchInfo>()->wallsDigest == session.Match().Resource<PW::MatchInfo>()->wallsDigest);
        CHECK(client.Resource<PW::MatchInfo>()->wallsDigest != 0);
        CHECK(client.Resource<PW::ContentMismatch>()->reason.empty());
    }
}

TEST_CASE("world: a Client walks; the Match moves its player and both Clients end at the Match's value") {
    Session session(2, 4);
    session.Frames(90);
    const K::EntityId one = PlayerOf(session.Match(), 1);
    REQUIRE(one != 0);
    REQUIRE(PW::OwnPlayer(session.Client(0)) == one);
    const Math::Vec3 start = session.Match().Get<PW::PlayerBody>(one)->feet;
    const float yaw = session.Match().Get<PW::PlayerBody>(one)->yaw;
    // Forward for 40 steps, then nothing (input present, no movement) until everything has arrived.
    session.Frames(20, {Input(1, 0, yaw)});
    // Mid-walk the Client's own player is ahead of the Match's (it predicts; it does not wait for the Match).
    const float predicted = Math::Length(session.Client(0).Get<PW::PlayerBody>(one)->feet - start);
    const float atMatchNow = Math::Length(session.Match().Get<PW::PlayerBody>(one)->feet - start);
    CHECK_MESSAGE(predicted > atMatchNow + 0.05F, "the Client predicts its own player: " << predicted << " vs the Match's " << atMatchNow);
    session.Frames(20, {Input(1, 0, yaw)});
    session.Frames(60, {Input(0, 0, yaw)});
    const PW::PlayerBody& atMatch = *session.Match().Get<PW::PlayerBody>(one);
    CHECK(Math::Length(atMatch.feet - start) > 1.5F);
    for (std::size_t i = 0; i < 2; ++i) {
        CAPTURE(i);
        const PW::PlayerBody* atClient = session.Client(i).Get<PW::PlayerBody>(one);
        REQUIRE(atClient != nullptr);
        CHECK(atClient->feet.x == atMatch.feet.x);
        CHECK(atClient->feet.z == atMatch.feet.z);
    }
}

TEST_CASE("world: a Client shoots the other; the Match judges and both Clients see the hit") {
    Session session(2, 4);
    session.Frames(90);
    const K::EntityId one = PlayerOf(session.Match(), 1);
    const K::EntityId two = PlayerOf(session.Match(), 2);
    REQUIRE(one != 0);
    REQUIRE(two != 0);
    const Math::Vec3 from = session.Match().Get<PW::PlayerBody>(one)->feet;
    const Math::Vec3 to = session.Match().Get<PW::PlayerBody>(two)->feet;
    // Aim at the other's chest height from the eye.
    const Math::Vec3 aim = to + Math::Vec3{0, 1.2F, 0} - (from + Math::Vec3{0, 1.6F, 0});
    const float yaw = std::atan2(aim.x, aim.z);
    const float pitch = -std::atan2(aim.y, std::sqrt(aim.x * aim.x + aim.z * aim.z));
    session.Frames(10, {Input(0, 0, yaw, pitch)});
    PW::PlayerInput fire = Input(0, 0, yaw, pitch);
    fire.Press(PW::kPressFire, true);
    session.Frame({fire});
    session.Frames(30, {Input(0, 0, yaw, pitch)});
    CHECK(session.Match().Get<PW::PlayerCombat>(two)->hp == MaximumHp() - 25'000);
    CHECK(HeldMagazine(session.Match(), one).rounds == Capacity() - 1);
    for (std::size_t i = 0; i < 2; ++i) {
        CAPTURE(i);
        K::World& client = session.Client(i);
        CHECK(client.Get<PW::PlayerCombat>(two)->hp == MaximumHp() - 25'000);
        CHECK(client.Get<PW::HitLog>(two)->Count() == 1);
        REQUIRE(client.Get<PW::HitLog>(two)->Last() != nullptr);
        CHECK(client.Get<PW::HitLog>(two)->Last()->attacker == one);
        CHECK(client.Get<PW::ShotRecord>(one)->kind == sim::ShotHitKind::Body);
        // One's magazine is private: its own Client has it, the other sees the weapon without it (inventory-i1 3.3).
        if (i == 0) {
            CHECK(HeldMagazine(client, one).rounds == Capacity() - 1);
        } else {
            const K::EntityId weapon = PW::HeldWeapon(client, one);
            REQUIRE(weapon != 0);
            CHECK(client.Get<PW::Magazine>(weapon) == nullptr);
        }
    }
}

namespace {

// The input that aims shooter's eye at target's chest, from the Match's bodies (pressing fire when fire).
PW::PlayerInput AimAt(Session& session, const K::EntityId shooter, const K::EntityId target, const bool fire = false) {
    const Math::Vec3 from = session.Match().Get<PW::PlayerBody>(shooter)->feet;
    const Math::Vec3 to = session.Match().Get<PW::PlayerBody>(target)->feet;
    const Math::Vec3 aim = to + Math::Vec3{0, 1.2F, 0} - (from + Math::Vec3{0, 1.6F, 0});
    PW::PlayerInput input = Input(0, 0, std::atan2(aim.x, aim.z), -std::atan2(aim.y, std::sqrt(aim.x * aim.x + aim.z * aim.z)));
    if (fire) input.Press(PW::kPressFire, true);
    return input;
}

} // namespace

TEST_CASE("world: each hit of a life is added to the HitLog through Net::ApplyDiff, the respawn empties it; the Clients follow") {
    Session session(2, 4);
    session.Frames(90);
    const K::EntityId one = PlayerOf(session.Match(), 1);
    const K::EntityId two = PlayerOf(session.Match(), 2);
    REQUIRE(one != 0);
    REQUIRE(two != 0);
    const PW::PlayerInput aim = AimAt(session, one, two);
    session.Frames(10, {aim});
    // Four body hits, past the cooldown each: the fourth kills.
    for (int shot = 0; shot < 4; ++shot) {
        session.Frame({AimAt(session, one, two, true)});
        session.Frames(14, {aim});
    }
    REQUIRE(session.Match().Get<PW::PlayerCombat>(two)->life == sim::LifeState::Dead);
    const PW::HitLog& log = *session.Match().Get<PW::HitLog>(two);
    REQUIRE_MESSAGE(log.Count() == 4, "[pvp-hitlog-add] one entry a hit");
    for (std::size_t i = 0; i < log.hits.size(); ++i) {
        CAPTURE(i);
        CHECK(log.hits[i].attacker == one);
        CHECK(log.hits[i].part != sim::HitPart::None);
        if (i > 0) CHECK(log.hits[i].tick > log.hits[i - 1].tick);
    }
    // Written through the entry only: the history saw no direct write.
    const auto* history = session.Match().Get<N::DiffHistory<PW::HitLog>>(two);
    REQUIRE(history != nullptr);
    CHECK_MESSAGE(history->directWrites == 0, "[pvp-hitlog-entry] JudgeShots writes through Net::ApplyDiff");
    session.Frames(20, {aim});
    for (std::size_t i = 0; i < 2; ++i) {
        CAPTURE(i);
        CHECK_MESSAGE(*session.Client(i).Get<PW::HitLog>(two) == log, "[pvp-hitlog-client] each Client has the Match's list");
    }
    // The respawn, three seconds on: a new life with no hits, at the Match and at each Client.
    session.Frames(64 * 3 + 40, {Input(0, 0, 0)});
    REQUIRE(session.Match().Get<PW::PlayerCombat>(two)->lives == 2);
    CHECK_MESSAGE(session.Match().Get<PW::HitLog>(two)->Count() == 0, "[pvp-hitlog-clear] the respawn empties it");
    CHECK_MESSAGE(session.Match().Get<N::DiffHistory<PW::HitLog>>(two)->directWrites == 0, "RespawnPlayers writes through the entry");
    for (std::size_t i = 0; i < 2; ++i) CHECK(session.Client(i).Get<PW::HitLog>(two)->Count() == 0);
}

TEST_CASE("world: two shooters hit one player in the same step: its HitLog has both, at the Match and at each Client") {
    Session session(3, 4);
    session.Frames(90);
    std::vector<K::EntityId> players;
    for (std::uint64_t user = 1; user <= 3; ++user) {
        players.push_back(PlayerOf(session.Match(), user));
        REQUIRE(players.back() != 0);
    }
    // The target is the player nearest the other two (between them when they stand in a line): neither shot passes
    // through the other shooter.
    auto feet = [&](const K::EntityId id) { return session.Match().Get<PW::PlayerBody>(id)->feet; };
    std::size_t target = 0;
    float nearest = 0;
    for (std::size_t i = 0; i < 3; ++i) {
        float sum = 0;
        for (std::size_t j = 0; j < 3; ++j) sum += Math::Length(feet(players[j]) - feet(players[i]));
        if (i == 0 || sum < nearest) {
            nearest = sum;
            target = i;
        }
    }
    const K::EntityId struck = players[target];
    auto inputs = [&](const bool fire) {
        std::vector<std::optional<PW::PlayerInput>> each(3);
        for (std::size_t i = 0; i < 3; ++i) each[i] = i == target ? Input(0, 0, 0) : AimAt(session, players[i], struck, fire);
        return each;
    };
    session.Frames(10, inputs(false));
    session.Frame(inputs(true));
    session.Frames(30, inputs(false));
    const PW::HitLog& log = *session.Match().Get<PW::HitLog>(struck);
    REQUIRE_MESSAGE(log.Count() == 2, "[pvp-hitlog-two] both shots hit");
    CHECK(log.hits[0].tick == log.hits[1].tick);
    std::set<K::EntityId> attackers{log.hits[0].attacker, log.hits[1].attacker};
    std::set<K::EntityId> shooters;
    for (std::size_t i = 0; i < 3; ++i) {
        if (i != target) shooters.insert(players[i]);
    }
    CHECK(attackers == shooters);
    for (std::size_t i = 0; i < 3; ++i) {
        CAPTURE(i);
        CHECK_MESSAGE(*session.Client(i).Get<PW::HitLog>(struck) == log, "[pvp-hitlog-two-client] each Client has both hits");
    }
}

TEST_CASE("world: a Client past the seats is refused and gets no player") {
    Session session(3, 2);
    session.Frames(120);
    CHECK(PeerCount(session.Match()) == 2);
    CHECK(PlayerOf(session.Match(), 3) == 0);
    CHECK(PeerCount(session.Client(2)) == 0);
    CHECK(session.seats->Taken() == 2);
}

TEST_CASE("world: a Client that leaves takes its player with it and gives its seat back") {
    // Seat rules that keep no seat (the shipped ones keep it until the game ends).
    const auto content = HoldContent(0.0);
    Session session(2, 2, 0, content, {}, 60, std::nullopt, content);
    session.Frames(90);
    REQUIRE(PlayerOf(session.Match(), 2) != 0);
    REQUIRE(session.seats->Taken() == 2);
    auto* net = session.clients[1]->Buffer().Find<N::NetService>();
    REQUIRE(net != nullptr);
    net->Close();
    session.Frames(30);
    CHECK(PlayerOf(session.Match(), 2) == 0);
    CHECK(PlayerOf(session.Match(), 1) != 0);
    CHECK(session.seats->Taken() == 1);
    CHECK(PlayerOf(session.Client(0), 2) == 0);
}

TEST_CASE("world: a Client plays the arena it was built with; the Match playing another one is not joined, the Client is told its leg") {
    {
        // Both play the second installed arena (pvp_corners): the same walls, read by each from the map.
        Session session(1, 4, 1);
        session.Frames(90);
        K::World& client = session.Client(0);
        CHECK(client.Resource<PW::GameRules>()->arena.id == "pvp_corners_v1");
        const std::uint64_t matchWalls = session.Match().Resource<PW::GameRules>()->wallsDigest;
        CHECK(matchWalls != 0);
        CHECK(session.Match().Resource<PW::MatchInfo>()->wallsDigest == matchWalls);
        CHECK(client.Resource<PW::GameRules>()->wallsDigest == matchWalls);
        const auto* walls = client.Get<GYO::Engine::Physics3d::Collider>(PW::kArenaEntity);
        REQUIRE(walls != nullptr);
        const auto* boxes = std::get_if<GYO::Engine::Physics3d::BoxSet>(&walls->shape);
        REQUIRE(boxes != nullptr);
        CHECK(boxes->Digest() == matchWalls);
        CHECK(client.Resource<PW::ContentMismatch>()->reason.empty());
    }
    {
        // The Client plays the first; the Match the second (world-generation-gate declaration revision 2, 3): the Client
        // World does not join the Match World of another leg; it says which one the Match plays (the Client's program
        // builds the game again on it), and stays.
        Session session(1, 4, 1, ShippedContent(), {}, 60, 0);
        session.Frames(90);
        const PW::LegFollow& follow = *session.Client(0).Resource<PW::LegFollow>();
        REQUIRE_MESSAGE(follow.moveTo.has_value(), "[pvp-legs-other-leg] the Client is told the Match's leg");
        CHECK(follow.moveTo->arenaId == "pvp_corners_v1");
        CHECK_MESSAGE(!session.Client(0).Resource<N::NetReplicaState>()->generation.has_value(), "[pvp-legs-other-leg] not joined");
        CHECK(session.Client(0).Resource<PW::GameRules>()->arena.id == "pvp_training_v1");
    }
}

TEST_CASE("world: the Match says its team rule and rules digest; a Client of the same team rule with other rules, or of another character, is a content mismatch; of another team rule, told the Match's leg") {
    {
        Session session(1, 4);
        session.Frames(90);
        CHECK(session.Match().Resource<PW::ThisLeg>()->leg.teamRulesId == "survival");
        CHECK(session.Match().Resource<PW::MatchInfo>()->rulesDigest == ShippedContent()->RulesOf(PW::WorldEnd::Match, 0, 0).digest);
        // The Match World tells the Client its leg (WorldLeg), its team rule with it.
        const std::optional<std::uint32_t> mirrored = session.Client(0).Resource<N::NetReplicaState>()->generation;
        const auto& known = session.Client(0).Resource<PW::KnownLegs>()->byGeneration;
        const auto told = mirrored ? known.find(*mirrored) : known.end();
        CHECK_MESSAGE((told != known.end() && told->second.teamRulesId == "survival"), "[pvp-team-rules-told] the Client is told the Match's team rule");
        CHECK(session.Client(0).Resource<PW::ContentMismatch>()->reason.empty());
    }
    {
        auto other = std::make_shared<PW::GameContent>(*ShippedContent());
        other->rules.teamRules.front().id = "other";
        Session session(1, 4, 0, other);
        session.Frames(90);
        // Another leg (revision 2, 3): not joined; told the Match's leg.
        const PW::LegFollow& follow = *session.Client(0).Resource<PW::LegFollow>();
        REQUIRE_MESSAGE(follow.moveTo.has_value(), "[pvp-legs-other-leg] team rule 'survival'");
        CHECK(follow.moveTo->teamRulesId == "survival");
        CHECK(follow.moveTo->arenaId == "pvp_training_v1");
        CHECK_MESSAGE(!session.Client(0).Resource<N::NetReplicaState>()->generation.has_value(), "[pvp-legs-other-leg] not joined");
    }
    {
        Session session(1, 4, 0, OtherRules());
        session.Frames(90);
        const PW::ContentMismatch& mismatch = *session.Client(0).Resource<PW::ContentMismatch>();
        CHECK_MESSAGE(mismatch.kind == PW::MismatchKind::Rules, "[pvp-team-rules-mismatch] rules digest: " << mismatch.reason);
        CHECK(mismatch.matchTeamRules == "survival");
    }
    {
        // The user's decision U1 (mode-config declaration 11.7): another character (skeleton, clips, hit shapes).
        auto other = std::make_shared<PW::GameContent>(*ShippedContent());
        other->characterDigest ^= 1;
        Session session(1, 4, 0, other);
        session.Frames(90);
        CHECK(session.Match().Resource<PW::MatchInfo>()->characterDigest == ShippedContent()->characterDigest);
        const PW::ContentMismatch& mismatch = *session.Client(0).Resource<PW::ContentMismatch>();
        CHECK_MESSAGE(mismatch.kind == PW::MismatchKind::Character, "[pvp-character-mismatch] " << mismatch.reason);
        CHECK_MESSAGE(mismatch.reason.find("character digest") != std::string::npos, "[pvp-character-reason] " << mismatch.reason);
        CHECK_MESSAGE(mismatch.reason.ends_with("this end has no private animations"), "[pvp-private-reason] " << mismatch.reason);
    }
    // A Client that carries private animations: not a reason by itself, and named when the characters differ.
    for (const bool differs : {false, true}) {
        CAPTURE(differs);
        auto other = std::make_shared<PW::GameContent>(*ShippedContent());
        other->privateAssets = object_fps_pvp::character::PrivateAssets{"3f9a1c27"};
        if (differs) other->characterDigest ^= 1;
        Session session(1, 4, 0, other);
        session.Frames(90);
        const PW::ContentMismatch& mismatch = *session.Client(0).Resource<PW::ContentMismatch>();
        CHECK_MESSAGE((mismatch.kind == PW::MismatchKind::None) == !differs, "[pvp-private-alone] " << mismatch.reason);
        CHECK_MESSAGE(mismatch.reason.ends_with("this end has private animations 3f9a1c27") == differs, "[pvp-private-reason] " << mismatch.reason);
    }
    {
        // A Client whose character walks faster than the Match's: the character's digest, not the rules' (movement-split
        // declaration 4.2; before it this was a rules mismatch).
        auto other = std::make_shared<PW::GameContent>(*ShippedContent());
        PlayerKindOf(*other).movementAbility->movementSpeed += 1.0F;
        other->characterDigest = PW::CharacterDigest(other->characters);
        Session session(1, 4, 0, other);
        session.Frames(90);
        const PW::ContentMismatch& mismatch = *session.Client(0).Resource<PW::ContentMismatch>();
        CHECK_MESSAGE(mismatch.kind == PW::MismatchKind::Character, "[pvp-character-mismatch] the character's movement: " << mismatch.reason);
    }
    // A Client with one end of one capsule of hitbox.json beside where the Match has it, read from its files.
    for (const auto& [end, was] : {std::pair<std::string, std::string>{"offset", R"("offset": [)"}, {"offset_to", R"("offset_to": [)"}}) {
        CAPTURE(end);
        ContentFolder folder;
        std::string shapes = ContentFolder::ReadText(folder.root / "characters" / "player" / "hitbox.json");
        const std::size_t at = shapes.rfind(was);
        REQUIRE(at != std::string::npos);
        const std::size_t first = at + was.size();
        shapes.replace(first, shapes.find(',', first) - first, "0.05");
        folder.Write("characters/player/hitbox.json", shapes);
        std::string error;
        const auto other = PW::LoadGameContent(folder.root.string(), error);
        REQUIRE_MESSAGE(other.has_value(), error);
        Session session(1, 4, 0, std::make_shared<const PW::GameContent>(*other));
        session.Frames(90);
        const PW::ContentMismatch& mismatch = *session.Client(0).Resource<PW::ContentMismatch>();
        CHECK_MESSAGE(mismatch.kind == PW::MismatchKind::Character, "[pvp-hitbox-offset-mismatch] " << mismatch.reason);
    }
}

TEST_CASE("world: with the bones' hit shapes a head shot, a body shot and a leg shot each deal their part's damage") {
    LoneMatch match;
    REQUIRE(ShippedContent()->characters.Player().rig != nullptr);
    // B stands at (5, 0, 8) facing A; A at (5, 0, 3) aims from its eye (1.6) at a height on B.
    const K::EntityId b = match.AddPlayer({5, 0, 8}, std::numbers::pi_v<float>);
    const auto shootAt = [&](const float height, const float side = 0.0F) {
        const K::EntityId a = match.AddPlayer({5, 0, 3}, 0.0F);
        const float pitch = -std::atan2(height - 1.6F, 5.0F);
        PW::PlayerInput aim = Input(0, 0, std::atan2(side, 5.0F), pitch);
        match.Steer(a, aim);
        match.Run(2);
        PW::PlayerInput fire = aim;
        fire.Press(PW::kPressFire, true);
        match.Steer(a, fire);
        match.Run(1);
        const PW::ShotRecord shot = *match.World().Get<PW::ShotRecord>(a);
        match.World().Despawn(a);
        return shot;
    };
    match.Run(4);
    const PW::ShotRecord head = shootAt(1.68F);
    CHECK(head.kind == sim::ShotHitKind::Body);
    CHECK(head.part == PartNamed("head"));
    CHECK(head.damage == 50'000);
    const PW::ShotRecord body = shootAt(1.2F);
    CHECK(body.part == PartNamed("body"));
    CHECK(body.damage == 25'000);
    const PW::ShotRecord leg = shootAt(0.7F, 0.18F);  // a thigh (the legs stand apart: the middle passes between them)
    CHECK(leg.part == PartNamed("leg"));
    CHECK(leg.damage == 18'750);
    CHECK(match.Combat(b).hp == MaximumHp() - 50'000 - 25'000 - 18'750);
    // Over the head: no part of the body.
    CHECK(shootAt(2.3F).kind != sim::ShotHitKind::Body);
    // Beside the head, over the shoulder, and beside a thigh, each 3 to 4 cm off the model: what is seen to pass does not
    // hurt (the shapes before pvp-hitbox-fit reached both).
    CHECK_MESSAGE(shootAt(1.5F, 0.10F).kind != sim::ShotHitKind::Body, "[pvp-hitbox-beside] the head");
    CHECK_MESSAGE(shootAt(0.7F, 0.29F).kind != sim::ShotHitKind::Body, "[pvp-hitbox-beside] a thigh");
    CHECK(match.Combat(b).hp == MaximumHp() - 50'000 - 25'000 - 18'750);
}

TEST_CASE("world: a shot at an arm strikes the arm, for a body shot's damage (pvp-hitbox-fit)") {
    LoneMatch match;
    const K::EntityId a = match.AddPlayer({5, 0, 3}, 0.0F);
    const K::EntityId b = match.AddPlayer({5, 0, 8}, std::numbers::pi_v<float>);
    match.Run(4);
    const sim::BodySize& size = match.World().Resource<PW::GameRules>()->characters.Player().bodySize;
    const HeldPose held = HeldPoseOf(match.World(), b);
    const auto shapes = ShapesOf(match.World(), b, TickOf(match.World()) + 1, held.holding, held.change);
    // The input at the middle of an arm's shape with nothing of another part before it.
    std::optional<PW::PlayerInput> aim;
    for (const auto& arm : shapes) {
        if (arm.part != PartNamed("arm") || aim) continue;
        PW::PlayerBody body = *match.World().Get<PW::PlayerBody>(a);
        const Math::Vec3 to = (arm.a + arm.b) * 0.5F - PW::ViewRay(size, body).origin;
        body.yaw = std::atan2(to.x, to.z);
        body.pitch = -std::atan2(to.y, std::sqrt(to.x * to.x + to.z * to.z));
        const Math::Ray ray = PW::ViewRay(size, body);
        const auto struck = PW::StrikeBody(shapes, match.World().Resource<PW::GameRules>()->characters.Player().parts, ray, 100.0F, std::nullopt);
        if (struck && struck->part == arm.part) aim = Input(0, 0, body.yaw, body.pitch);
    }
    REQUIRE_MESSAGE(aim.has_value(), "an arm seen from the front");
    PW::PlayerInput fire = *aim;
    fire.Press(PW::kPressFire, true);
    match.Steer(a, fire);
    match.Run(1);
    const PW::ShotRecord& shot = *match.World().Get<PW::ShotRecord>(a);
    CHECK(shot.kind == sim::ShotHitKind::Body);
    CHECK_MESSAGE(shot.part == PartNamed("arm"), "[pvp-hitbox-arm]");
    CHECK_MESSAGE(shot.damage == 25'000U, "[pvp-hitbox-arm] as much as the body");
    CHECK(match.Combat(b).hp == MaximumHp() - 25'000);
}

TEST_CASE("world: a shot a stride ahead of a walking player meets its front leg in some step of the gait") {
    LoneMatch match;
    // B walks across A's view (facing +X, from x 2); A keeps aiming 0.35 ahead of B's feet at 0.65 high and fires
    // every cooldown: the standing pose has nothing there, the front leg of the gait swings through it. The Match
    // judges on the pose of the step (AnimatePlayers).
    const K::EntityId a = match.AddPlayer({5, 0, 3}, 0.0F);
    const K::EntityId b = match.AddPlayer({2, 0, 8}, kHalfPi);
    std::map<sim::HitPart, int> parts;
    int misses = 0;
    for (int frame = 0; frame < 120; ++frame) {
        match.Steer(b, Input(1, 0, kHalfPi));
        const Math::Vec3 to = match.Body(b).feet + Math::Vec3{0.35F, 0.0F, 0.0F} - match.Body(a).feet;
        const float distance = std::sqrt(to.x * to.x + to.z * to.z);
        PW::PlayerInput aim = Input(0, 0, std::atan2(to.x, to.z), -std::atan2(0.65F - 1.6F, distance));
        aim.Press(PW::kPressFire, frame % 12 == 11);
        match.Steer(a, aim);
        match.Run(1);
        if (!aim.Pressed(PW::kPressFire)) continue;
        const PW::ShotRecord& shot = *match.World().Get<PW::ShotRecord>(a);
        if (shot.kind == sim::ShotHitKind::Body) {
            ++parts[shot.part];
        } else {
            ++misses;
        }
    }
    INFO("legs " << parts[PartNamed("leg")] << ", body " << parts[PartNamed("body")] << ", misses " << misses);
    CHECK(parts[PartNamed("leg")] > 0);
}

TEST_CASE("world: the character loads with its skeleton, its clips, eighteen hit shapes and the arenas' body height") {
    const auto& rig = *ShippedContent()->characters.Player().rig;
    CHECK(rig.body->nodes.size() == 79);
    for (const auto& clip : rig.clips) CHECK(clip.duration > 0.0F);
    CHECK(ShippedContent()->characters.Player().hitShapes.size() == 18);
    CHECK_MESSAGE(rig.modelHeight == doctest::Approx(1.8F), "[rs-size] " << rig.modelHeight);
    // As tall off the ground as on it.
    auto lifted = *rig.body;
    for (auto& node : lifted.nodes) {
        if (node.parent == GYO::Engine::Model::kNoParent) node.rest.translation.y += 0.5F;
    }
    CHECK_MESSAGE(object_fps_pvp::character::RestHeight(lifted) == doctest::Approx(1.8F), "[pvp-model-height-lifted]");
    // The idle pose's head above the hips, both within the body.
    sim::AnimationInput input;
    const auto shapes = PosedShapes(sim::Locomotion{}, input);
    REQUIRE(shapes.size() == 18);
    CHECK(shapes[0].part == PartNamed("head"));
    CHECK(shapes[0].a.y > 1.4F);
    CHECK(shapes[0].a.y < 1.9F);
    // Crouched (the clip lowers the hips a long way).
    input.crouched = true;
    const auto crouched = PosedShapes(sim::Locomotion{}, input);
    CHECK(crouched[0].a.y < shapes[0].a.y - 0.2F);
    CHECK(crouched[0].a.y > 0.7F);
    for (const auto& shape : crouched) {
        if (shape.part == PartNamed("body")) CHECK(shape.a.y > 0.2F);
    }
    for (const auto& shape : shapes) {
        CHECK(shape.a.y >= -0.1F);
        CHECK(std::abs(shape.a.x) < 0.5F);
    }
}

TEST_CASE("world: the upper body follows the aim and the lower body the gait") {
    const auto& rig = *ShippedContent()->characters.Player().rig;
    const auto headAt = [](const sim::AnimationInput& input, const sim::Locomotion& locomotion) { return PosedShapes(locomotion, input); };
    // The far ends of the legs' shapes.
    const auto legsOf = [](const std::vector<object_fps_pvp::character::HitShape>& shapes) {
        std::vector<Math::Vec3> ends;
        for (const auto& shape : shapes) {
            if (shape.part == PartNamed("leg")) ends.push_back(shape.b);
        }
        REQUIRE(!ends.empty());
        return ends;
    };
    // The least and the most any of them moved between two poses.
    const auto moved = [](const std::vector<Math::Vec3>& a, const std::vector<Math::Vec3>& b) {
        std::vector<float> by;
        for (std::size_t i = 0; i < a.size(); ++i) by.push_back(Math::Length(a[i] - b[i]));
        return std::ranges::minmax(by);
    };
    // Looking fully up and fully down, at 10 s of a life.
    sim::AnimationInput up;
    up.seconds = 10.0;
    up.pitch = -rig.rules.aimUpRadians;
    sim::AnimationInput down = up;
    down.pitch = rig.rules.aimDownRadians;
    const auto lookingUp = headAt(up, sim::Locomotion{});
    const auto lookingDown = headAt(down, sim::Locomotion{});
    // The head moves with the aim; the legs (the lower body) do not.
    CHECK_MESSAGE(Math::Length(lookingUp[0].a - lookingDown[0].a) > 0.05F, "[pvp-aim-upper] the head follows the aim");
    CHECK(moved(legsOf(lookingUp), legsOf(lookingDown)).max < 1e-4F);
    // Shooting the Nailer (held fire keeps the Shoot clip on): the action adds to the aim, the head still follows it.
    up.holding = 1;
    down.holding = 1;
    up.shotSeconds = up.seconds - 0.5 * rig.rules.shotSecondsByHolding[1];
    down.shotSeconds = up.shotSeconds;
    CHECK_MESSAGE(Math::Length(headAt(up, sim::Locomotion{})[0].a - headAt(down, sim::Locomotion{})[0].a) > 0.05F,
                  "[pvp-aim-shooting] the head follows the aim while shooting");
    // Half a gait cycle on: the legs have moved.
    sim::Locomotion walking;
    walking.moveWeight = 1.0;
    walking.cycles = 0.25;
    sim::Locomotion later = walking;
    later.cycles = 0.75;
    CHECK(moved(legsOf(headAt({}, walking)), legsOf(headAt({}, later))).min > 0.05F);
}


namespace {

PW::PlayerInput Ready(PW::PlayerInput input) {
    input.Hold(PW::kHoldReady, true);
    return input;
}

} // namespace

TEST_CASE("world: before the start each Client sees only its own player and nobody moves; ready together, the match starts") {
    Session session(2, 4, 0, ShippedContent(), {1, 2});
    // Never sent, not once: each frame of the wait.
    bool everSeen = false;
    for (int i = 0; i < 90; ++i) {
        session.Frame();
        everSeen = everSeen || PlayerOf(session.Client(0), 2) != 0 || PlayerOf(session.Client(1), 1) != 0;
    }
    CHECK_MESSAGE(!everSeen, "[pvp-start-hidden] the other player's place is not sent before the start, in no frame");
    const K::EntityId one = PlayerOf(session.Match(), 1);
    const K::EntityId two = PlayerOf(session.Match(), 2);
    REQUIRE(one != 0);
    REQUIRE(two != 0);
    CHECK(session.Match().Resource<PW::MatchInfo>()->phase == PW::MatchPhase::Waiting);
    for (std::size_t i = 0; i < 2; ++i) {
        CAPTURE(i);
        CHECK(PW::OwnPlayer(session.Client(i)) == (i == 0 ? one : two));
        CHECK_MESSAGE(PlayerOf(session.Client(i), i == 0 ? 2 : 1) == 0, "[pvp-start-hidden] the other player's place is not sent before the start");
    }
    // One ready Client walking: nothing moves yet (the other is not ready).
    const Math::Vec3 start = session.Match().Get<PW::PlayerBody>(one)->feet;
    const float yaw = session.Match().Get<PW::PlayerBody>(one)->yaw;
    PW::PlayerInput fire = Ready(Input(1, 0, yaw + 0.5F));
    fire.Press(PW::kPressFire, true);
    session.Frames(40, {fire});
    CHECK_MESSAGE(Math::Length(session.Match().Get<PW::PlayerBody>(one)->feet - start) < 1e-4F, "[pvp-start-frozen] nobody moves before the start");
    CHECK_MESSAGE(Math::Length(session.Client(0).Get<PW::PlayerBody>(one)->feet - start) < 1e-4F, "[pvp-start-frozen] ... not in the Client's prediction either");
    CHECK(session.Match().Get<PW::PlayerBody>(one)->yaw == yaw);
    CHECK_MESSAGE(session.Match().Get<PW::PlayerCombat>(one)->shots == 0, "[pvp-start-no-shot] nobody fires before the start");
    CHECK(session.Match().Resource<PW::MatchInfo>()->phase == PW::MatchPhase::Waiting);
    // Both ready: the match starts; everybody sees everybody, and the walk moves.
    session.Frames(30, {Ready(Input(0, 0, yaw)), Ready(Input(0, 0, 0))});
    CHECK_MESSAGE(session.Match().Resource<PW::MatchInfo>()->phase == PW::MatchPhase::Playing, "[pvp-start-ready] every expected player ready: started");
    for (std::size_t i = 0; i < 2; ++i) {
        CAPTURE(i);
        CHECK(session.Client(i).Resource<PW::MatchInfo>()->phase == PW::MatchPhase::Playing);
        CHECK_MESSAGE(PlayerOf(session.Client(i), i == 0 ? 2 : 1) != 0, "[pvp-start-shown] after the start the other player is sent");
    }
    session.Frames(40, {Ready(Input(1, 0, yaw)), Ready(Input(0, 0, 0))});
    CHECK(Math::Length(session.Match().Get<PW::PlayerBody>(one)->feet - start) > 0.5F);
}

TEST_CASE("world: an expected player who never comes does not hold the start past its deadline") {
    Session session(1, 4, 0, ShippedContent(), {1, 2}, 1);
    session.Frames(30, {Ready(Input(0, 0, 0))});
    CHECK(session.Match().Resource<PW::MatchInfo>()->phase == PW::MatchPhase::Waiting);
    // A second (64 steps) after the first player came.
    session.Frames(80, {Ready(Input(0, 0, 0))});
    CHECK_MESSAGE(session.Match().Resource<PW::MatchInfo>()->phase == PW::MatchPhase::Playing, "[pvp-start-deadline]");
}

TEST_CASE("world: the arena stands between two points when its walls cut the segment (the sounds' occlusion)") {
    // The shipped training arena's pillar: x and z in [9, 11], up to y 2.
    auto built = GYO::Engine::Physics3d::BoxSet::Build(std::vector<GYO::Engine::Math::Aabb>{{{9.0F, 0.0F, 9.0F}, {11.0F, 2.0F, 11.0F}}});
    REQUIRE(static_cast<bool>(built));
    const GYO::Engine::Physics3d::BoxSet& arena = *built;
    CHECK(PW::Blocked(arena, {8, 1, 10}, {12, 1, 10}));
    CHECK(PW::Blocked(arena, {12, 1, 10}, {8, 1, 10}));
    // Over it, beside it, or stopping before it: nothing between.
    CHECK_FALSE(PW::Blocked(arena, {8, 2.5F, 10}, {12, 2.5F, 10}));
    CHECK_FALSE(PW::Blocked(arena, {8, 1, 12}, {12, 1, 12}));
    CHECK_FALSE(PW::Blocked(arena, {5, 1, 10}, {8.5F, 1, 10}));
    // A source touching the pillar's face is not behind it; the same point is not apart from itself.
    CHECK_FALSE(PW::Blocked(arena, {5, 1, 10}, {9, 1, 10}));
    CHECK_FALSE(PW::Blocked(arena, {5, 1, 5}, {5, 1, 5}));
}

namespace {
// The shipped content with its arena's floor plane at floor (none: nothing holds the bodies up but the walls).
std::shared_ptr<PW::GameContent> WithFloor(const std::optional<float> floor) {
    auto content = std::make_shared<PW::GameContent>(*ShippedContent());
    content->arenas.front().floor = floor;
    return content;
}
// Walls for LoneMatch::SetWalls: none in the arena but one small box far outside it (a BoxSet is built from boxes), so
// the bounds alone hold the bodies; ground: a slab of map under the whole arena (its top at y = 0).
std::vector<GYO::Engine::Math::Aabb> OpenWalls(const bool ground = false) {
    std::vector<GYO::Engine::Math::Aabb> walls{{{100.0F, 0.0F, 100.0F}, {101.0F, 1.0F, 101.0F}}};
    if (ground) walls.push_back({{0.0F, -1.0F, 0.0F}, {20.0F, 0.0F, 20.0F}});
    return walls;
}
} // namespace

TEST_CASE("world: a World plays its team rule's movement and damage rules and its character's body and movement, whatever the arena") {
    // The shipped content with other values in the common rule tables and the character's body and movement (the arena
    // unchanged).
    const auto played = [](const auto& change) {
        auto content = std::make_shared<PW::GameContent>(*ShippedContent());
        auto& kind = PlayerKindOf(*content);
        change(content->rules.common.tables.movement, content->rules.common.tables.damage, kind.bodySize, *kind.movementAbility);
        return content;
    };
    {
        LoneMatch match(played([](sim::MovementRules&, sim::DamageRules&, sim::BodySize&, sim::MovementAbility& ability) { ability.movementSpeed = 6.0F; }));
        const K::EntityId walker = match.AddPlayer({5, 0, 2});
        match.Steer(walker, Input(1, 0, 0));
        match.Run(64);
        CHECK_MESSAGE(match.Body(walker).feet.z == doctest::Approx(8.0).epsilon(1e-3),
                      "[pvp-final-movement] one second at the character's 6 units a second");
    }
    // The highest a body reaches after one jump.
    const auto peakOf = [](LoneMatch& match) {
        const K::EntityId jumper = match.AddPlayer({5, 0, 5});
        PW::PlayerInput jump = Input(0, 0, 0);
        jump.Press(PW::kPressJump, true);
        match.Steer(jumper, jump);
        match.Run(1);
        match.Steer(jumper, Input(0, 0, 0));
        float peak = 0;
        for (int i = 0; i < 64 * 2; ++i) {
            match.Run(1);
            peak = std::max(peak, match.Body(jumper).feet.y);
        }
        return peak;
    };
    // The character's legs (a jump speed of 4) under the world's gravity: 8 reaches 1 m, 16 half of it.
    for (const auto& [gravity, height] : {std::pair{8.0F, 1.0F}, std::pair{16.0F, 0.5F}}) {
        CAPTURE(gravity);
        LoneMatch match(played([gravity](sim::MovementRules& movement, sim::DamageRules&, sim::BodySize&, sim::MovementAbility& ability) {
            ability.jumpSpeed = 4.0F;
            movement.gravity = gravity;
        }));
        const float peak = peakOf(match);
        CHECK_MESSAGE(peak <= height + 1e-4F, "[pvp-final-movement] the jump height is the world's gravity's: " << peak);
        CHECK_MESSAGE(peak > height - 0.01F, "[pvp-final-movement] the jump height is the world's gravity's: " << peak);
    }
    {
        // The shipped character under the shipped world: 0.6 m (the table in assets.zh-Hant.md 3.2).
        LoneMatch match(ShippedContent());
        const float peak = peakOf(match);
        CHECK_MESSAGE(peak <= 0.6F + 1e-4F, "[pvp-final-movement] the shipped jump: " << peak);
        CHECK_MESSAGE(peak > 0.59F, "[pvp-final-movement] the shipped jump: " << peak);
    }
    {
        LoneMatch match(played([](sim::MovementRules&, sim::DamageRules&, sim::BodySize& body, sim::MovementAbility&) { body.radius = 0.4F; }));
        const K::EntityId walker = match.AddPlayer({5, 0, 5});
        match.Steer(walker, Input(1, 0, 0));
        match.Run(64 * 7);
        // The +Z wall starts at z = 20: the capsule stops at the character's radius and the skin (0.01).
        CHECK_MESSAGE(match.Body(walker).feet.z == doctest::Approx(20.0 - 0.4 - 0.01).epsilon(1e-4), "[pvp-world-body] the character's radius");
    }
    {
        LoneMatch match(played([](sim::MovementRules&, sim::DamageRules& damage, sim::BodySize&, sim::MovementAbility&) { damage.fall.reset(); }));
        match.SetWalls(OpenWalls());
        const K::EntityId id = match.AddPlayer({5, 10, 5});
        match.World().GetMut<PW::PlayerBody>(id)->grounded = 0;
        match.Steer(id, Input(0, 0, 0));
        match.Run(64 * 3);
        REQUIRE(match.Body(id).grounded == 1);
        CHECK_MESSAGE(match.Combat(id).hp == MaximumHp(), "[pvp-world-damage] rules without fall damage: ten metres hurt nothing");
    }
    {
        // Ten metres under the world's gravity of 9 (not the default 18): the landing's height is read with the gravity the
        // body fell with: (10 - 4) m beyond the shipped safe height, at 15 points (15,000 milli-points) a metre, is 90,000
        // (the landing step adds a little). Read under 18, the same speed falls (10 x 9 / 18) = 5 m: 1 m beyond, 15,000.
        LoneMatch match(played([](sim::MovementRules& movement, sim::DamageRules&, sim::BodySize&, sim::MovementAbility&) { movement.gravity = 9.0F; }));
        match.SetWalls(OpenWalls());
        const K::EntityId id = match.AddPlayer({5, 10, 5});
        match.World().GetMut<PW::PlayerBody>(id)->grounded = 0;
        match.Steer(id, Input(0, 0, 0));
        match.Run(64 * 3);
        REQUIRE(match.Body(id).grounded == 1);
        const double lost = static_cast<double>(MaximumHp() - match.Combat(id).hp);
        CHECK_MESSAGE(lost == doctest::Approx(90'000.0).epsilon(0.05), "[pvp-final-movement] the landing under the world's gravity: " << lost);
    }
}

TEST_CASE("world: the arena's bounds are an invisible wall: a body walking out stops at its radius and slides along") {
    LoneMatch match(WithFloor(0.0F));
    match.SetWalls(OpenWalls());
    const sim::ArenaContent& arena = ShippedContent()->arenas.front();
    const float radius = ShippedContent()->characters.Player().bodySize.radius;
    // Straight at the -Z edge, then along the +X edge.
    const K::EntityId walker = match.AddPlayer({5, 0, 3});
    match.Steer(walker, Input(1, 0, std::numbers::pi_v<float>));
    match.Run(64 * 2);
    CHECK_MESSAGE(match.Body(walker).feet.z == doctest::Approx(radius), "[pvp-bounds] the body stops at the edge");
    CHECK(match.Body(walker).feet.x == doctest::Approx(5.0F));
    // The edges across from these two are walls as well.
    const K::EntityId across = match.AddPlayer({5, 0, arena.depth - 3.0F});
    match.Steer(across, Input(1, 0, 0));
    match.Run(64 * 2);
    CHECK_MESSAGE(match.Body(across).feet.z == doctest::Approx(arena.depth - radius), "[pvp-bounds] the body stops at the +Z edge");
    const K::EntityId back = match.AddPlayer({3, 0, 10});
    match.Steer(back, Input(1, 0, -std::numbers::pi_v<float> / 2));
    match.Run(64 * 2);
    CHECK_MESSAGE(match.Body(back).feet.x == doctest::Approx(radius), "[pvp-bounds] the body stops at the -X edge");
    // Diagonally into the +X edge: it slides along it in z.
    const K::EntityId slider = match.AddPlayer({arena.width - 1.0F, 0, 5});
    match.Steer(slider, Input(1, 0, std::numbers::pi_v<float> / 4));
    match.Run(64 * 2);
    CHECK_MESSAGE(match.Body(slider).feet.x == doctest::Approx(arena.width - radius), "[pvp-bounds] the body stops at the edge");
    CHECK(match.Body(slider).feet.z > 8.0F);
}

TEST_CASE("world: a body that falls below the kill height dies, and respawns after the respawn time") {
    LoneMatch match(WithFloor(std::nullopt));
    match.SetWalls(OpenWalls());
    const sim::ArenaContent& arena = ShippedContent()->arenas.front();
    REQUIRE(arena.killHeight < 0.0F);
    // Nothing under it: it falls.
    const K::EntityId faller = match.AddPlayer({5, 0, 5});
    match.Steer(faller, Input(0, 0, 0));
    int steps = 0;
    while (match.Combat(faller).life == sim::LifeState::Alive && steps < 64 * 5) {
        match.Run(1);
        ++steps;
    }
    CHECK_MESSAGE(match.Combat(faller).life == sim::LifeState::Dead, "[pvp-kill-height] a body below the kill height died");
    CHECK(match.Combat(faller).hp == 0);
    CHECK(match.Body(faller).feet.y < arena.killHeight);
    CHECK(match.Body(faller).feet.y > arena.killHeight - 2.0F);
    CHECK(match.Combat(faller).respawnTick > match.Combat(faller).lifeTick);
}

TEST_CASE("world: a landing from above the safe height costs HP by the metres beyond it; a high enough fall kills") {
    const sim::DamageRules damage = MatchTables(*ShippedContent()).damage;
    REQUIRE(damage.fall.has_value());
    const std::uint32_t maximumHp = MaximumHp();
  // On the floor plane, and on the map's own ground (no floor plane: the kiriyu maps).
  for (const bool ground : {false, true}) {
    CAPTURE(ground);
    const auto landFrom = [&](const float height) {
        LoneMatch match(WithFloor(ground ? std::nullopt : std::optional<float>{0.0F}));
        match.SetWalls(OpenWalls(ground));
        const K::EntityId id = match.AddPlayer({5, height, 5});
        match.World().GetMut<PW::PlayerBody>(id)->grounded = 0;
        match.Steer(id, Input(0, 0, 0));
        match.Run(64 * 3);
        REQUIRE(match.Body(id).feet.y == doctest::Approx(0.0F).epsilon(0.02));
        REQUIRE(match.Body(id).grounded == 1);
        return match.Combat(id);
    };
    // Within the safe height: nothing.
    CHECK(landFrom(damage.fall->safeHeight - 0.5F).hp == maximumHp);
    // Ten metres: the metres beyond the safe height at the points per metre (the landing speed of the last step
    // overshoots the drop a little).
    const PW::PlayerCombat ten = landFrom(10.0F);
    const double expected = (10.0 - damage.fall->safeHeight) * damage.fall->milliPointsPerMetre;
    CHECK_MESSAGE(ten.life == sim::LifeState::Alive, "[pvp-fall-damage] ten metres hurt, they do not kill");
    CHECK_MESSAGE(static_cast<double>(maximumHp - ten.hp) == doctest::Approx(expected).epsilon(0.08),
                  "[pvp-fall-damage] the damage of a ten metre fall: " << (maximumHp - ten.hp));
    // Thirty metres: dead.
    const PW::PlayerCombat thirty = landFrom(30.0F);
    CHECK_MESSAGE(thirty.life == sim::LifeState::Dead, "[pvp-fall-kills] a thirty metre fall kills");
    CHECK(thirty.hp == 0);
  }
}
