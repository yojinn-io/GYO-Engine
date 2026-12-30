// The requests that move the items a player carries (world/ItemRequests.hpp, MoveItems in world/GroundItems.hpp;
// inventory-i4-move declaration 4), from outside: a Match with the shipped content; a test puts requests in its
// ItemInbox (as the Match's AskItemRequests does with a Client's ItemRequest) and its System reads the results. The shipped character has
// seven slots (primary, secondary, four pockets, backpack); the shipped pack has six pack slots; nails stack to 60 and go
// in a pocket or a pack slot; the Nailer goes in primary or a pack slot.
#include <doctest/doctest.h>

#include "CarriedTestSupport.hpp"
#include "ItemTestSupport.hpp"
#include "WorldTestSupport.hpp"

#include "object_fps_pvp/world/GroundItems.hpp"
#include "object_fps_pvp/world/ItemRequests.hpp"

#include "engine/physics_3d/Collider.hpp"
#include "engine/physics_3d/Shapes.hpp"
#include "engine/transform/Transform.hpp"

#include <cmath>
#include <algorithm>
#include <optional>
#include <utility>

using namespace object_fps_pvp::test;
namespace sim = object_fps_pvp::sim;

namespace {

namespace P = GYO::Engine::Physics3d;
namespace T = GYO::Engine::Transform;

// Requests as the net hands a Match a Client's (FromPeer: the connection's Peer and user), put by a test: a Match's own
// System writes them at PreUpdate, before AskItemRequests reads them.
struct PeerAsks final {
    static constexpr bool kInSummary = false;
    std::vector<N::FromPeer<PW::ItemRequest>> waiting;
};

K::SystemResult WritePeerAsks(K::ResMut<PeerAsks> asks, K::MessageWriter<N::FromPeer<PW::ItemRequest>> writer) {
    if (asks.Read().waiting.empty()) return {};
    for (const N::FromPeer<PW::ItemRequest>& ask : std::exchange(asks->waiting, {})) writer.Send(ask);
    return {};
}

O::WorldDescription WithPeerAsks(O::WorldDescription world) {
    world = WithItemDriver(std::move(world));
    world.build = [inner = std::move(world.build)](O::WorldSetup& setup) {
        inner(setup);
        setup.Registrar().Resource<PeerAsks>({.name = "test.PeerAsks"});
        K::SystemOptions write;
        write.name = "test.WritePeerAsks";
        K::Mount mount;
        mount.schedule = std::string(O::DefaultSchedules::frame);
        mount.stage = std::string(O::DefaultSchedules::preUpdate);
        write.mounts.push_back(std::move(mount));
        setup.Registrar().AddSystem<&WritePeerAsks>(std::move(write));
        setup.Prepare([](K::World& w) -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
            w.SetResource(PeerAsks{});
            return {};
        });
    };
    return world;
}

// Requests as a Local World's own Client sends them (ItemRequest), put by a test: written at Main/Update, as the
// Client's SendItemRequests does.
struct LocalAsks final {
    static constexpr bool kInSummary = false;
    std::vector<PW::ItemRequest> waiting;
};

K::SystemResult WriteLocalAsks(K::ResMut<LocalAsks> asks, K::MessageWriter<PW::ItemRequest> writer) {
    if (asks.Read().waiting.empty()) return {};
    for (const PW::ItemRequest& ask : std::exchange(asks->waiting, {})) writer.Send(ask);
    return {};
}

O::WorldDescription WithLocalAsks(O::WorldDescription world) {
    world = WithItemDriver(std::move(world));
    world.build = [inner = std::move(world.build)](O::WorldSetup& setup) {
        inner(setup);
        setup.Registrar().Resource<LocalAsks>({.name = "test.LocalAsks"});
        K::SystemOptions write;
        write.name = "test.WriteLocalAsks";
        K::Mount mount;
        mount.schedule = std::string(O::DefaultSchedules::frame);
        mount.stage = std::string(O::DefaultSchedules::update);
        write.mounts.push_back(std::move(mount));
        setup.Registrar().AddSystem<&WriteLocalAsks>(std::move(write));
        setup.Prepare([](K::World& w) -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
            w.SetResource(LocalAsks{});
            return {};
        });
    };
    return world;
}

} // namespace

TEST_CASE("world: item requests: a move puts an item whole into a free slot of the player or a worn container") {
    ItemMatch match;
    const K::EntityId player = match.Carrying(PackAndNails());
    const K::EntityId pack = match.InSlot(player, kBackpack);
    const K::EntityId nails = match.InSlot(player, kPocket1);
    REQUIRE((pack != 0 && nails != 0));
    PW::ItemRequestResult result = match.Ask(player, Move(nails, pack, 2));
    CHECK_MESSAGE(!result.refused, "[pvp-i4m-move] done");
    CHECK_MESSAGE((match.World().Get<PW::ItemIn>(nails)->holder == pack && match.World().Get<PW::ItemIn>(nails)->slot == 2), "[pvp-i4m-move] into the pack");
    CHECK(match.CountOf(nails) == 50U);
    // Back into a pocket of the player; to where it is: nothing moves, done.
    result = match.Ask(player, Move(nails, player, kPocket1 + 3));
    CHECK((!result.refused && match.World().Get<PW::ItemIn>(nails)->holder == player && match.World().Get<PW::ItemIn>(nails)->slot == kPocket1 + 3));
    result = match.Ask(player, Move(nails, player, kPocket1 + 3));
    CHECK_MESSAGE(!result.refused, "[pvp-i4m-move] to its own slot: done, nothing moved");
}

TEST_CASE("world: item requests: a stack moved onto a stack of the same item adds what fits; what does not stays, said by left") {
    ItemMatch match;
    const K::EntityId player = match.Carrying(PackAndNails());
    const K::EntityId fifty = match.InSlot(player, kPocket1);
    const K::EntityId thirty = match.InSlot(player, kPocket1 + 1);
    PW::ItemRequestResult result = match.Ask(player, Move(thirty, player, kPocket1));
    CHECK_MESSAGE((!result.refused && result.left == 20U), "[pvp-i4m-merge] 10 fit, 20 left: " << result.left);
    CHECK(match.CountOf(fifty) == 60U);
    CHECK(match.CountOf(thirty) == 20U);
    CHECK_MESSAGE(match.World().Get<PW::ItemIn>(thirty)->slot == kPocket1 + 1, "[pvp-i4m-merge] the rest where it was");
    // Onto a full stack: nothing fits, the two change places.
    result = match.Ask(player, Move(thirty, player, kPocket1));
    CHECK_MESSAGE((!result.refused && match.InSlot(player, kPocket1) == thirty && match.InSlot(player, kPocket1 + 1) == fifty), "[pvp-swap] stacks of the same item");
    CHECK_MESSAGE((match.CountOf(fifty) == 60U && match.CountOf(thirty) == 20U), "[pvp-swap] their counts as they were");
    // All of it fits: the source goes.
    const K::EntityId pack = match.InSlot(player, kBackpack);
    REQUIRE(!match.Ask(player, Split(fifty, pack, 1, 30)).refused);
    result = match.Ask(player, Move(thirty, pack, 1));
    CHECK((!result.refused && result.left == 0U));
    CHECK_MESSAGE(!match.World().Alive(thirty), "[pvp-i4m-merge] a stack all merged is removed");
    CHECK(match.CountOf(match.InSlot(pack, 1)) == 50U);
}

TEST_CASE("world: item requests: a split makes a new item of the count in a free slot, or adds it onto a stack of the same item") {
    ItemMatch match;
    const K::EntityId player = match.Carrying(PackAndNails());
    const K::EntityId pack = match.InSlot(player, kBackpack);
    const K::EntityId fifty = match.InSlot(player, kPocket1);
    PW::ItemRequestResult result = match.Ask(player, Split(fifty, pack, 3, 15));
    CHECK_MESSAGE(!result.refused, "[pvp-i4m-split] done");
    const K::EntityId made = match.InSlot(pack, 3);
    REQUIRE_MESSAGE((made != 0 && made != fifty), "[pvp-i4m-split] a new item in the pack's slot 3");
    CHECK(match.World().Get<PW::Item>(made)->definition == match.World().Get<PW::Item>(fifty)->definition);
    CHECK(match.CountOf(made) == 15U);
    CHECK(match.CountOf(fifty) == 35U);
    // 15 onto the pocket's 30.
    const K::EntityId thirty = match.InSlot(player, kPocket1 + 1);
    result = match.Ask(player, Split(fifty, player, kPocket1 + 1, 15));
    CHECK((!result.refused && result.left == 0U));
    CHECK(match.CountOf(thirty) == 45U);
    CHECK(match.CountOf(fifty) == 20U);
    // The counts a split may take: 1 to the count - 1, of a stack.
    for (const std::uint32_t bad : {0U, 20U, 21U}) {
        CAPTURE(bad);
        CHECK_MESSAGE(match.Ask(player, Split(fifty, pack, 4, bad)).refused == PW::ItemRefusal::BadCount, "[pvp-i4m-split-count]");
    }
    const K::EntityId gun = match.InSlot(player, kPrimary);
    CHECK_MESSAGE(match.Ask(player, Split(gun, pack, 4, 1)).refused == PW::ItemRefusal::BadCount, "[pvp-i4m-split-count] not a stack");
}

TEST_CASE("world: item requests: each refusal says what happened, and nothing moves") {
    ItemMatch match;
    const K::EntityId player = match.Carrying(PackAndNails());
    const K::EntityId other = match.Carrying(PackAndNails(), {9.0F, 0.0F, 4.0F});
    const K::EntityId pack = match.InSlot(player, kBackpack);
    const K::EntityId nails = match.InSlot(player, kPocket1);
    const K::EntityId gun = match.InSlot(player, kPrimary);
    const K::EntityId otherPack = match.InSlot(other, kBackpack);
    const K::EntityId otherNails = match.InSlot(other, kPocket1);
    CHECK_MESSAGE(match.Ask(nails, Move(nails, pack, 1)).refused == PW::ItemRefusal::NoPlayer, "[pvp-i4m-refuse] NoPlayer: the actor is no player");
    CHECK_MESSAGE(match.World().Resource<PW::ItemRequestRecord>()->Find(nails, match.number) == nullptr,
                  "[pvp-i4m-noplayer-unkept] no player: not a request carried out, not kept");
    // A number the record kept for a user with no player now (its player gone since it was carried out): the kept
    // result, not NoPlayer.
    match.World().ResourceMut<PW::ItemRequestRecord>()->Keep(nails, PW::ItemRequestRecord::Kept{match.number + 1, PW::ItemRefusal::SlotTaken, 0});
    CHECK_MESSAGE(match.Ask(nails, Move(nails, pack, 1)).refused == PW::ItemRefusal::SlotTaken, "[pvp-i4m-noplayer-kept-result] no player: the kept result");
    CHECK_MESSAGE(match.Ask(player, Move(9'999'999, pack, 1)).refused == PW::ItemRefusal::Gone, "[pvp-i4m-refuse] Gone");
    // An item on the ground is there, but not the player's: out of reach (E picks it up), not gone.
    const K::EntityId lying = match.nextItem++;
    match.World().Insert(lying, PW::Item{*PW::FindItem(*match.World().Resource<PW::GameRules>(), "nail_ammo")});
    match.World().Insert(lying, PW::Stack{10});
    match.World().Insert(lying, PW::OnGround{{6.5F, 0.0F, 4.5F}, 0.0F});
    match.Run(2);
    CHECK_MESSAGE(match.Ask(player, Move(lying, pack, 1)).refused == PW::ItemRefusal::OutOfReach, "[pvp-i4m-ground-out-of-reach] an item on the ground");
    CHECK_MESSAGE(match.Ask(player, Move(otherNails, pack, 1)).refused == PW::ItemRefusal::OutOfReach, "[pvp-i4m-reach] another's item");
    CHECK_MESSAGE(match.Ask(player, Move(nails, otherPack, 1)).refused == PW::ItemRefusal::OutOfReach, "[pvp-i4m-reach] into another's pack");
    CHECK_MESSAGE(match.Ask(player, Move(nails, pack, 0)).refused == PW::ItemRefusal::NoSuchSlot, "[pvp-i4m-refuse] NoSuchSlot: 0");
    CHECK_MESSAGE(match.Ask(player, Move(nails, pack, 19)).refused == PW::ItemRefusal::NoSuchSlot, "[pvp-i4m-refuse] NoSuchSlot: past the pack's eighteen");
    CHECK_MESSAGE(match.Ask(player, Move(nails, gun, 1)).refused == PW::ItemRefusal::NoSuchSlot, "[pvp-i4m-refuse] NoSuchSlot: a gun holds nothing");
    CHECK_MESSAGE(match.Ask(player, Move(nails, player, kPrimary)).refused == PW::ItemRefusal::WrongKind, "[pvp-i4m-refuse] WrongKind");
    CHECK_MESSAGE(match.Ask(player, Move(gun, player, kPocket1)).refused == PW::ItemRefusal::SlotTaken,
                  "[pvp-i4m-refuse] SlotTaken: the nails there do not go in the gun's slot");
    CHECK_MESSAGE(match.Ask(player, Move(gun, pack, 1)).refused == std::nullopt, "the gun into the pack");
    // Dead, with no respawn to come (it would be alive again before the step).
    match.World().GetMut<PW::PlayerCombat>(player)->life = sim::LifeState::Dead;
    match.World().GetMut<PW::PlayerCombat>(player)->respawnTick = ~std::uint64_t{0};
    CHECK_MESSAGE(match.Ask(player, Move(nails, pack, 2)).refused == PW::ItemRefusal::NotAlive, "[pvp-i4m-refuse] NotAlive");
    match.World().GetMut<PW::PlayerCombat>(player)->life = sim::LifeState::Alive;
    // Waiting for a user who never comes (with none expected the match would start again before the step).
    match.World().ResourceMut<PW::MatchStart>()->expect = {999};
    match.World().ResourceMut<PW::MatchInfo>()->phase = PW::MatchPhase::Waiting;
    CHECK_MESSAGE(match.Ask(player, Move(nails, pack, 2)).refused == PW::ItemRefusal::NotPlaying, "[pvp-i4m-refuse] NotPlaying: waiting");
    match.World().ResourceMut<PW::MatchInfo>()->phase = PW::MatchPhase::Playing;
    // Playing, before its start tick.
    const std::uint64_t started = match.World().Resource<PW::MatchInfo>()->startTick;
    match.World().ResourceMut<PW::MatchInfo>()->startTick = ~std::uint64_t{0};
    CHECK_MESSAGE(match.Ask(player, Move(nails, pack, 2)).refused == PW::ItemRefusal::NotPlaying, "[pvp-i4m-refuse] NotPlaying: before the start");
    match.World().ResourceMut<PW::MatchInfo>()->startTick = started;
    CHECK(match.World().Get<PW::ItemIn>(nails)->holder == player);
    CHECK(match.World().Get<PW::ItemIn>(otherNails)->holder == other);
}

TEST_CASE("world: item requests: the pack taken off goes into a pocket and back with what is in it; there it takes what is put into it by name, and as dropped on the ground") {
    ItemMatch match;
    std::vector<PW::CarriedItem> carried = PackAndNails();
    carried.push_back(Entry("pack_basic", "pocket_4", 0, 0, {Entry("nail_ammo", "pack_4", 0, 7)}));
    const K::EntityId player = match.Carrying(carried);
    const K::EntityId pack = match.InSlot(player, kBackpack);
    const K::EntityId nails = match.InSlot(player, kPocket1);
    const auto in = [&](const K::EntityId item) { return *match.World().Get<PW::ItemIn>(item); };
    REQUIRE(!match.Ask(player, Move(nails, pack, 1)).refused);
    CHECK_MESSAGE(!match.Ask(player, Move(pack, player, kPocket1)).refused, "[pvp-pack-full-pocket] taken off");
    CHECK_MESSAGE((in(pack) == PW::ItemIn{player, kPocket1} && in(nails) == PW::ItemIn{pack, 1}), "[pvp-pack-full-pocket] what is in it with it");
    CHECK_MESSAGE(!match.Ask(player, Move(nails, pack, 2)).refused, "[pvp-pack-by-name] to another slot of it there");
    CHECK_MESSAGE(!match.Ask(player, Move(nails, pack, 1)).refused, "[pvp-pack-by-name] and back");
    CHECK_MESSAGE(!match.Ask(player, Move(pack, player, kBackpack)).refused, "[pvp-pack-pocket] worn again");
    CHECK_MESSAGE((in(pack) == PW::ItemIn{player, kBackpack} && in(nails) == PW::ItemIn{pack, 1}), "[pvp-pack-full-pocket] and back");
    CHECK_MESSAGE(!match.Ask(player, Move(nails, pack, 2)).refused, "[pvp-pack-pocket] and it takes items again");
    // Changed for another in a pocket: each with what is in it.
    const K::EntityId spare = match.InSlot(player, kPocket1 + 3);
    const K::EntityId box = match.InSlot(spare, 4);
    CHECK_MESSAGE(!match.Ask(player, Move(spare, player, kBackpack)).refused, "[pvp-pack-full-pocket] changed over");
    CHECK_MESSAGE((in(spare) == PW::ItemIn{player, kBackpack} && in(pack) == PW::ItemIn{player, kPocket1 + 3} && in(box) == PW::ItemIn{spare, 4} && in(nails) == PW::ItemIn{pack, 2}),
                  "[pvp-pack-full-pocket] each with what is in it");
    CHECK_MESSAGE(!match.Ask(player, Move(nails, player, kPocket1 + 2)).refused, "[pvp-pack-by-name] out of it");
    REQUIRE(!match.Ask(player, Move(pack, player, kPocket1)).refused);
    // Dropped from the pocket: it lies there with its slots, searched as any other.
    REQUIRE(!match.Ask(player, Drop(pack)).refused);
    match.Use(player, pack);
    REQUIRE(match.World().Get<PW::Searching>(player)->holder == pack);
    CHECK_MESSAGE(!match.Ask(player, Move(nails, pack, 1)).refused, "[pvp-pack-dropped] on the ground it takes items");
    CHECK((in(nails) == PW::ItemIn{pack, 1}));
}

TEST_CASE("world: item requests: a container is not put into itself or what is inside it, nor so deep its tree passes the most") {
    ItemMatch match;
    const std::uint32_t pouch = AddPouch(match.World());
    const K::EntityId player = match.Carrying({Entry("pack_basic", "backpack", 0, 0)});
    const K::EntityId pack = match.InSlot(player, kBackpack);
    // A chain of pouches in the pack, each in the one before: the pack at depth 1, pouch n at depth 1 + n.
    std::vector<K::EntityId> chain;
    K::EntityId in = pack;
    for (int i = 0; i < 6; ++i) {
        const K::EntityId id = match.nextItem++;
        match.World().Insert(id, PW::Item{pouch});
        match.World().Insert(id, PW::ItemIn{in, 1});
        chain.push_back(id);
        in = id;
    }
    match.Run(2);
    CHECK_MESSAGE(match.Ask(player, Move(chain[0], chain[0], 1)).refused == PW::ItemRefusal::Cycle, "[pvp-i4m-cycle] into itself");
    CHECK_MESSAGE(match.Ask(player, Move(chain[0], chain[3], 1)).refused == PW::ItemRefusal::Cycle, "[pvp-i4m-cycle] into what is inside it");
    // The last pouch (depth 7): a pouch with a pouch in it (height 2) into it would reach depth 9.
    const K::EntityId a = match.nextItem++;
    const K::EntityId b = match.nextItem++;
    match.World().Insert(a, PW::Item{pouch});
    match.World().Insert(a, PW::ItemIn{pack, 2});
    match.World().Insert(b, PW::Item{pouch});
    match.World().Insert(b, PW::ItemIn{a, 1});
    match.Run(2);
    CHECK_MESSAGE(match.Ask(player, Move(a, chain[5], 1)).refused == PW::ItemRefusal::TooDeep, "[pvp-i4m-depth] into depth 7's slot, height 2");
    CHECK_MESSAGE(!match.Ask(player, Move(b, chain[5], 1)).refused, "[pvp-i4m-depth] height 1 into depth 7's slot: depth 8 fits");
}

TEST_CASE("world: item requests: a drop puts the item before the player on the ground, at its feet when a wall is between") {
    ItemMatch match;
    constexpr Math::Vec3 feet{6.5F, 0.0F, 4.0F};
    const K::EntityId player = match.Carrying(PackAndNails(), feet, 0.0F);
    const K::EntityId nails = match.InSlot(player, kPocket1);
    const float distance = match.World().Resource<PW::GameRules>()->tables.groundItems.dropDistance;
    REQUIRE(distance == doctest::Approx(0.6F));
    PW::ItemRequestResult result = match.Ask(player, Drop(nails));
    CHECK_MESSAGE(!result.refused, "[pvp-i4m-drop] done");
    CHECK_MESSAGE(match.World().Get<PW::ItemIn>(nails) == nullptr, "[pvp-i4m-drop] held no more");
    REQUIRE_MESSAGE(match.World().Get<PW::OnGround>(nails) != nullptr, "[pvp-i4m-drop] on the ground");
    const PW::OnGround lying = *match.World().Get<PW::OnGround>(nails);
    const Math::Vec3 ahead = sim::ViewDirection(0.0F, 0.0F);
    const Math::Vec3 standing = match.World().Get<PW::PlayerBody>(player)->feet;
    CHECK_MESSAGE(lying.position.x == doctest::Approx(standing.x + ahead.x * distance), "[pvp-i4m-drop-place] drop_distance along the facing");
    CHECK(lying.position.z == doctest::Approx(standing.z + ahead.z * distance));
    CHECK_MESSAGE(std::abs(lying.position.y) < 0.05F, "[pvp-i4m-drop-place] on the ground below: " << lying.position.y);
    CHECK(match.CountOf(nails) == 50U);
    // A wall 0.3 m before the player: the item at its feet.
    const K::EntityId wall = 6'900'100;
    match.World().Insert(wall, P::Collider{P::Shape{P::Cuboid{{1.0F, 1.0F, 0.05F}}}});
    match.World().Insert(wall, T::Transform{standing + Math::Vec3{0.0F, 1.0F, 0.0F} + ahead * 0.3F});
    match.Run(2);
    const K::EntityId thirty = match.InSlot(player, kPocket1 + 1);
    REQUIRE(!match.Ask(player, Drop(thirty)).refused);
    REQUIRE(match.World().Get<PW::OnGround>(thirty) != nullptr);
    const Math::Vec3 atFeet = match.World().Get<PW::OnGround>(thirty)->position;
    CHECK_MESSAGE((atFeet.x == doctest::Approx(standing.x) && atFeet.z == doctest::Approx(standing.z)), "[pvp-i4m-drop-wall] at its feet: " << atFeet.x << ", " << atFeet.z);
    // A low box before a player, under its feet raised by the body's radius: the item lies on the box's top.
    match.World().Despawn(wall);
    const float radius = match.World().Resource<PW::GameRules>()->characters.Player().bodySize.radius;
    REQUIRE(radius > 0.2F);  // the box is 0.2 m high
    const K::EntityId boxed = match.Carrying({Entry("nail_ammo", "pocket_1", 0, 20)}, {3.0F, 0.0F, 4.0F}, 0.0F);
    const Math::Vec3 boxedFeet = match.World().Get<PW::PlayerBody>(boxed)->feet;
    const K::EntityId box = 6'900'101;
    match.World().Insert(box, P::Collider{P::Shape{P::Cuboid{{0.4F, 0.1F, 0.4F}}}});
    match.World().Insert(box, T::Transform{boxedFeet + ahead * distance + Math::Vec3{0.0F, 0.1F, 0.0F}});
    match.Run(2);
    const K::EntityId onBox = match.InSlot(boxed, kPocket1);
    REQUIRE(!match.Ask(boxed, Drop(onBox)).refused);
    REQUIRE(match.World().Get<PW::OnGround>(onBox) != nullptr);
    const Math::Vec3 onTop = match.World().Get<PW::OnGround>(onBox)->position;
    CHECK_MESSAGE(onTop.y == doctest::Approx(boxedFeet.y + 0.2F), "[pvp-i4m-drop-top] on the box's top: " << onTop.y);
    CHECK(onTop.z == doctest::Approx(boxedFeet.z + ahead.z * distance));
    match.World().Despawn(box);
    match.Run(2);
    // At the arena's bounds, facing out: at its feet -- also where no wall stands at the edge (the walls taken away; the
    // players and the items keep theirs).
    for (const K::EntityId id : match.World().Keys<P::Collider>()) {
        if (match.World().Get<PW::PlayerBody>(id) == nullptr && match.World().Get<PW::Item>(id) == nullptr) match.World().Despawn(id);
    }
    const float depth = match.World().Resource<PW::GameRules>()->arena.depth;
    const K::EntityId edge = match.Carrying({Entry("nail_ammo", "pocket_1", 0, 20)}, {6.5F, 0.0F, depth - 0.3F}, 0.0F);
    // In the air (as at a jump's top): what it drops falls onto the floor below, at its feet or not.
    match.World().GetMut<PW::PlayerBody>(edge)->feet.y = 1.5F;
    const Math::Vec3 edgeFeet = match.World().Get<PW::PlayerBody>(edge)->feet;
    REQUIRE(edgeFeet.z + ahead.z * distance > depth);
    const K::EntityId twenty = match.InSlot(edge, kPocket1);
    REQUIRE(!match.Ask(edge, Drop(twenty)).refused);
    REQUIRE(match.World().Get<PW::OnGround>(twenty) != nullptr);
    const Math::Vec3 atEdge = match.World().Get<PW::OnGround>(twenty)->position;
    CHECK_MESSAGE((atEdge.x == doctest::Approx(edgeFeet.x) && atEdge.z == doctest::Approx(edgeFeet.z)), "[pvp-i4m-drop-bounds] past the bounds: at its feet: " << atEdge.z);
    CHECK_MESSAGE(std::abs(atEdge.y) < 0.05F, "[pvp-i4m-drop-air] in the air: on the floor below, not in the air: " << atEdge.y);
    // A container drops with what is inside it.
    const K::EntityId pack = match.InSlot(player, kBackpack);
    REQUIRE(!match.Ask(player, Move(match.InSlot(player, kPrimary), pack, 1)).refused);
    const K::EntityId gun = match.InSlot(pack, 1);
    REQUIRE(!match.Ask(player, Drop(pack)).refused);
    CHECK(match.World().Get<PW::OnGround>(pack) != nullptr);
    CHECK_MESSAGE((match.World().Get<PW::ItemIn>(gun) != nullptr && match.World().Get<PW::ItemIn>(gun)->holder == pack), "[pvp-i4m-drop] what is inside stays inside");
}

TEST_CASE("world: item requests: a stow carries out each of its parts in one step: the stacks filled, the rest in a free slot, some of a stack a new one; left says what stayed") {
    ItemMatch match;
    std::vector<PW::CarriedItem> inside{Entry("nail_ammo", "pack_2", 0, 45)};
    const K::EntityId player = match.Carrying({Entry("nail_ammo", "pocket_1", 0, 50), Entry("nail_ammo", "pocket_2", 0, 60), Entry("pack_basic", "pocket_3", 0, 0, inside)});
    const K::EntityId fifty = match.InSlot(player, kPocket1);
    const K::EntityId sixty = match.InSlot(player, kPocket1 + 1);
    const K::EntityId pack = match.InSlot(player, kPocket1 + 2);
    const K::EntityId there = match.InSlot(pack, 2);
    PW::ItemRequestResult result = match.Ask(player, Stow(fifty, pack));
    CHECK_MESSAGE((!result.refused && result.left == 0U), "[pvp-stow]");
    CHECK_MESSAGE((match.CountOf(there) == 60U && match.CountOf(fifty) == 35U && *match.World().Get<PW::ItemIn>(fifty) == PW::ItemIn{pack, 1}), "[pvp-stow] 15 onto the stack, the rest in slot 1");
    result = match.Ask(player, Stow(sixty, pack, 40));
    CHECK_MESSAGE((!result.refused && result.left == 0U), "[pvp-stow-count]");
    const K::EntityId made = match.InSlot(pack, 3);
    REQUIRE_MESSAGE((made != 0 && made != sixty), "[pvp-stow-count] a new stack");
    CHECK_MESSAGE((match.CountOf(fifty) == 60U && match.CountOf(made) == 15U && match.CountOf(sixty) == 20U && *match.World().Get<PW::ItemIn>(sixty) == PW::ItemIn{player, kPocket1 + 1}),
                  "[pvp-stow-count] 40 of 60");
    for (std::uint32_t slot = 4; slot <= 18; ++slot) match.Put(match.World().Get<PW::Item>(sixty)->definition, pack, slot, 60);
    match.World().GetMut<PW::Stack>(made)->count = 50;
    match.Run(2);
    result = match.Ask(player, Stow(sixty, pack));
    CHECK_MESSAGE((!result.refused && result.left == 10U && match.CountOf(sixty) == 10U && match.CountOf(made) == 60U), "[pvp-stow-left]");
    CHECK_MESSAGE(match.Ask(player, Stow(sixty, pack)).refused == PW::ItemRefusal::SlotTaken, "[pvp-stow-full]");
}

TEST_CASE("world: item requests: the weapon in hand moved away or dropped: a change to the default weapon begins, the reload stops") {
    ItemMatch match;
    const K::EntityId player = match.Carrying(PackAndNails());
    const K::EntityId gun = match.InSlot(player, kPrimary);
    const K::EntityId pack = match.InSlot(player, kBackpack);
    *match.World().GetMut<PW::ActiveItem>(player) = PW::ActiveItem::Holding(kPrimary);
    match.World().GetMut<PW::WeaponTiming>(gun)->reloadEndTick = TickOf(match.World()) + 1000;
    match.Run(1);
    // The move a frame at a time (a frame runs one fixed step at most): moved, the step that carries it out.
    match.World().ResourceMut<PW::ItemInbox>()->Put(
        PW::ItemAsked{match.World().Get<PW::Owner>(player)->userId, 0, ++match.number, Move(gun, pack, 1)});
    std::uint64_t moved = 0;
    for (int frame = 0; frame < 10 && moved == 0; ++frame) {
        match.Run(1);
        if (match.World().Get<PW::ItemIn>(gun)->holder == pack) moved = TickOf(match.World());
    }
    REQUIRE_MESSAGE(moved != 0, "the move is carried out");
    CHECK_MESSAGE(*match.World().Get<PW::ActiveItem>(player) == PW::ActiveItem::Holding(kPrimary),
                  "[pvp-i4m-s6-draw] the move itself leaves the hand to SwitchWeapons");
    match.Run(3);
    const PW::ActiveItem& active = *match.World().Get<PW::ActiveItem>(player);
    CHECK_MESSAGE(active.slot == 0U, "[pvp-i4m-s6] the gun gone from hand: the default weapon (no hide: nothing to put away): " << active.slot);
    CHECK(active.target == 0U);
    const PW::GameRules& rules = *match.World().Resource<PW::GameRules>();
    const std::uint64_t draw = sim::TicksFor(rules.weapons.at(rules.defaultWeapon).rules.drawSeconds, static_cast<std::uint64_t>(kStep));
    // The step after the move (MoveItems runs after SwitchWeapons), SwitchWeapons finds the slot in hand empty: the change
    // begins and ends that step (nothing to put away), the default weapon taken out over its draw.
    CHECK_MESSAGE(active.readyTick == active.since + draw, "[pvp-i4m-s6-draw] taken out over the default weapon's draw: " << active.readyTick << " since " << active.since);
    CHECK_MESSAGE(active.since == moved + 1, "[pvp-i4m-s6-draw] begun the step after the move: since " << active.since << ", moved " << moved);
    CHECK_MESSAGE(active.readyTick == moved + 1 + draw, "[pvp-i4m-s6-draw] ready the step it was before: " << active.readyTick);
    CHECK_MESSAGE(match.World().Get<PW::WeaponTiming>(gun)->reloadEndTick == 0U, "[pvp-i4m-s6] the reload stopped");
    REQUIRE(!match.Ask(player, Move(gun, player, kPrimary)).refused);
    // In hand again and reloading, stowed: the same.
    *match.World().GetMut<PW::ActiveItem>(player) = PW::ActiveItem::Holding(kPrimary);
    match.World().GetMut<PW::WeaponTiming>(gun)->reloadEndTick = TickOf(match.World()) + 1000;
    match.Run(1);
    REQUIRE(!match.Ask(player, Stow(gun, pack)).refused);
    CHECK_MESSAGE((*match.World().Get<PW::ItemIn>(gun) == PW::ItemIn{pack, 1} && match.World().Get<PW::ActiveItem>(player)->slot == 0U && match.World().Get<PW::WeaponTiming>(gun)->reloadEndTick == 0U),
                  "[pvp-stow-hand]");
    REQUIRE(!match.Ask(player, Move(gun, player, kPrimary)).refused);
    // In hand again, dropped: the same change.
    *match.World().GetMut<PW::ActiveItem>(player) = PW::ActiveItem::Holding(kPrimary);
    match.Run(1);
    REQUIRE(!match.Ask(player, Drop(gun)).refused);
    CHECK_MESSAGE(match.World().Get<PW::ActiveItem>(player)->slot == 0U, "[pvp-i4m-s6] dropped: the default weapon");
}

TEST_CASE("world: item requests: without a backpack the gun in hand goes into a pocket and back into its slot, its rounds with it") {
    ItemMatch match;
    const K::EntityId player = match.Carrying({Entry("nailer_v2", "primary", 7, 0)});
    const K::EntityId gun = match.InSlot(player, kPrimary);
    *match.World().GetMut<PW::ActiveItem>(player) = PW::ActiveItem::Holding(kPrimary);
    match.Run(1);
    REQUIRE_MESSAGE(!match.Ask(player, Move(gun, player, kPocket1)).refused, "[pvp-invui-gun-pocket] into a pocket");
    match.Run(3);
    CHECK_MESSAGE(match.InSlot(player, kPocket1) == gun, "[pvp-invui-gun-pocket] in the pocket");
    CHECK_MESSAGE(match.World().Get<PW::ActiveItem>(player)->slot == 0U, "[pvp-invui-gun-pocket] put away: the default weapon in hand");
    CHECK_MESSAGE(match.World().Get<PW::Magazine>(gun)->rounds == 7U, "[pvp-invui-gun-pocket] its rounds as they were");
    REQUIRE_MESSAGE(!match.Ask(player, Move(gun, player, kPrimary)).refused, "[pvp-invui-gun-pocket] back into primary");
    CHECK_MESSAGE((match.InSlot(player, kPrimary) == gun && match.World().Get<PW::Magazine>(gun)->rounds == 7U), "[pvp-invui-gun-pocket] back, with its rounds");
}

// The user's decision (pvp-inventory-ui-layout declaration 11.8): a weapon put in a weapon slot empty-handed is taken out
// as one picked up is; by a move, nothing else about the hand changes.
TEST_CASE("world: item requests: a weapon put in a weapon slot empty-handed is taken out as one picked up is; into a pocket or with a weapon in hand, the hand stays") {
    ItemMatch match;
    const K::EntityId player = match.Carrying(
        {Entry("nailer_v2", "primary", 12, 0), Entry("patchwood_ak", "pocket_1", 30, 0), Entry("pack_basic", "backpack", 0, 0)});
    const K::EntityId nailer = match.InSlot(player, kPrimary);
    const K::EntityId ak = match.InSlot(player, kPocket1);
    const K::EntityId pack = match.InSlot(player, kBackpack);
    const auto hand = [&]() -> const PW::ActiveItem& { return *match.World().Get<PW::ActiveItem>(player); };
    const auto settle = [&] { match.Run(static_cast<int>(sim::TicksFor(2.0, static_cast<std::uint64_t>(kStep)))); };
    // The Nailer in its slot and the default weapon in hand: as after a holster (F).
    *match.World().GetMut<PW::ActiveItem>(player) = PW::ActiveItem::Holding(0);
    match.Run(1);
    REQUIRE(!match.Ask(player, Move(ak, player, kPocket1 + 1)).refused);
    settle();
    CHECK_MESSAGE(hand() == PW::ActiveItem::Holding(0), "[pvp-weapon-put-pocket] into a pocket: the hand as it was");
    // Into the free weapon slot: the step after the move, a change to it as of the move's step.
    match.World().ResourceMut<PW::ItemInbox>()->Put(
        PW::ItemAsked{match.World().Get<PW::Owner>(player)->userId, 0, ++match.number, Move(ak, player, kPrimary + 1)});
    std::uint64_t moved = 0;
    for (int frame = 0; frame < 10 && moved == 0; ++frame) {
        match.Run(1);
        if (match.World().Get<PW::ItemIn>(ak)->slot == kPrimary + 1) moved = TickOf(match.World());
    }
    REQUIRE_MESSAGE(moved != 0, "the move is carried out");
    CHECK_MESSAGE(hand() == PW::ActiveItem::Holding(0), "[pvp-weapon-put-hand] the move itself leaves the hand to SwitchWeapons");
    while (TickOf(match.World()) == moved) match.Run(1);
    CHECK_MESSAGE(hand() == (PW::ActiveItem{0, kPrimary + 1, moved, 0}), "[pvp-weapon-put-hand] a change to it, as of the move's step");
    settle();
    CHECK_MESSAGE((hand().slot == kPrimary + 1 && !hand().Changing()), "[pvp-weapon-put-hand] the AK in hand");
    // A weapon in hand: another put in the other slot is not changed to.
    REQUIRE(!match.Ask(player, Move(nailer, pack, 1)).refused);
    REQUIRE(!match.Ask(player, Move(nailer, player, kPrimary)).refused);
    settle();
    CHECK_MESSAGE((hand().slot == kPrimary + 1 && !hand().Changing()), "[pvp-weapon-put-armed] the AK stays in hand");
}

// The user's decision (pvp-inventory-ui-layout declaration 11.9): an item put on another changes places with it, as worn
// equipment is replaced; the hand goes with the weapon it holds.
TEST_CASE("world: item requests: a weapon put on another changes places with it: the hand goes with its weapon; one put in the place of the weapon in hand is taken out") {
    ItemMatch match;
    const K::EntityId player = match.Carrying({Entry("nailer_v2", "primary", 12, 0), Entry("patchwood_ak", "secondary", 30, 0),
                                               Entry("nailer_v2", "pocket_1", 5, 0)});
    const K::EntityId nailer = match.InSlot(player, kPrimary);
    const K::EntityId ak = match.InSlot(player, kPrimary + 1);
    const K::EntityId spare = match.InSlot(player, kPocket1);
    const auto hand = [&]() -> PW::ActiveItem& { return *match.World().GetMut<PW::ActiveItem>(player); };
    // What the player holds, each once.
    const auto all = [&] {
        const PW::HeldItems& held = *match.World().Get<PW::HeldItems>(player);
        std::vector<K::EntityId> ids(held.begin(), held.end());
        std::sort(ids.begin(), ids.end());
        return ids;
    };
    const std::vector<K::EntityId> before = all();
    REQUIRE(before.size() == 3);
    // In hand, while it reloads and is drawn: the Nailer changes places with the AK, all of it going on.
    const std::uint64_t now = TickOf(match.World());
    hand() = PW::ActiveItem{kPrimary, kPrimary, now, now + 500};
    match.World().GetMut<PW::WeaponTiming>(nailer)->reloadEndTick = now + 1000;
    match.World().GetMut<PW::WeaponTiming>(nailer)->nextShotTick = now + 900;
    REQUIRE_MESSAGE(!match.Ask(player, Move(nailer, player, kPrimary + 1)).refused, "[pvp-swap]");
    CHECK_MESSAGE((match.InSlot(player, kPrimary) == ak && match.InSlot(player, kPrimary + 1) == nailer), "[pvp-swap] each in the other's slot");
    CHECK_MESSAGE(all() == before, "[pvp-swap] the same items, none more, none less");
    CHECK_MESSAGE((match.World().Get<PW::Magazine>(nailer)->rounds == 12U && match.World().Get<PW::Magazine>(ak)->rounds == 30U), "[pvp-swap] each its rounds");
    CHECK_MESSAGE(hand() == (PW::ActiveItem{kPrimary + 1, kPrimary + 1, now, now + 500}), "[pvp-swap-hand] still the Nailer, its draw going on");
    const PW::WeaponTiming& timing = *match.World().Get<PW::WeaponTiming>(nailer);
    CHECK_MESSAGE((timing.reloadEndTick == now + 1000 && timing.nextShotTick == now + 900), "[pvp-swap-reload] its reload and its cooldown going on");
    // The change under way to the AK goes on to it.
    hand() = PW::ActiveItem{kPrimary + 1, kPrimary, TickOf(match.World()), 0};
    REQUIRE(!match.Ask(player, Move(ak, player, kPrimary + 1)).refused);
    match.Run(static_cast<int>(sim::TicksFor(2.0, static_cast<std::uint64_t>(kStep))));
    CHECK_MESSAGE((hand().slot == kPrimary + 1 && match.InSlot(player, kPrimary + 1) == ak), "[pvp-swap-target] the AK, where it is now");
    // The pocket's Nailer in the place of the AK in hand: in hand, over its draw.
    const std::uint64_t asked = TickOf(match.World());
    REQUIRE(!match.Ask(player, Move(spare, player, kPrimary + 1)).refused);
    CHECK_MESSAGE((match.InSlot(player, kPrimary + 1) == spare && match.InSlot(player, kPocket1) == ak), "[pvp-swap] with a pocket's");
    CHECK_MESSAGE((hand().slot == kPrimary + 1 && !hand().Changing() && hand().readyTick > asked), "[pvp-swap-draw] taken out: " << hand().readyTick);
    CHECK_MESSAGE(all() == before, "[pvp-swap] the same items");
    // To a free weapon slot: the hand goes with it too. Empty-handed, weapons that change slots stay put away.
    REQUIRE(!match.Ask(player, Drop(nailer)).refused);
    REQUIRE(!match.Ask(player, Move(spare, player, kPrimary)).refused);
    CHECK_MESSAGE((hand().slot == kPrimary && !hand().Changing()), "[pvp-swap-hand] moved to the free weapon slot, still in hand");
    hand() = PW::ActiveItem::Holding(0);
    REQUIRE(!match.Ask(player, Move(spare, player, kPrimary + 1)).refused);
    match.Run(5);
    CHECK_MESSAGE(hand() == PW::ActiveItem::Holding(0), "[pvp-swap-empty] the hand stays empty");
}

TEST_CASE("world: item requests: a Match and a Client: two weapons change places, the own Client sees the same weapon in hand throughout") {
    std::map<std::uint64_t, std::vector<PW::CarriedItem>> carried{{1, {Entry("nailer_v2", "primary", 12, 0), Entry("patchwood_ak", "secondary", 30, 0)}}};
    Session session(1, 4, 0, ShippedContent(), {}, 60, std::nullopt, nullptr, Survival(), {}, carried, &WithItemDriver);
    session.Frames(60);
    const K::EntityId player = PlayerOf(session.Match(), 1);
    REQUIRE(player != 0);
    const K::EntityId gun = PW::ItemInSlot(session.Match(), player, kPrimary);
    REQUIRE(session.Client(0).Get<PW::ActiveItem>(player)->slot == kPrimary);
    session.Match().ResourceMut<PW::ItemInbox>()->Put(PW::ItemAsked{1, 0, 1, Move(gun, player, kPrimary + 1)});
    int other = 0;
    for (int i = 0; i < 60; ++i) {
        session.Frame({std::nullopt});
        const PW::ActiveItem now = *session.Client(0).Get<PW::ActiveItem>(player);
        if (now.Changing() || PW::ItemInSlot(session.Client(0), player, now.slot) != gun) ++other;
    }
    CHECK_MESSAGE(session.Client(0).Get<PW::ActiveItem>(player)->slot == kPrimary + 1, "[pvp-swap-client] in its new slot");
    CHECK_MESSAGE(other == 0, "[pvp-swap-client] frames with another weapon in hand, or a change: " << other);
}

// item-funnel-refactor declaration 4.3: SwitchWeapons alone writes a change, from the state it reads -- however the slot in
// hand came to be empty (here the test moves the items itself, no request).
TEST_CASE("world: item requests: another weapon in the place of the one in hand is never ready before its draw, however the step's moves brought it there") {
    ItemMatch match;
    const K::EntityId player = match.Carrying({Entry("nailer_v2", "primary", 12, 0), Entry("patchwood_ak", "secondary", 30, 0), Entry("nailer_v2", "pocket_1", 5, 0)});
    const K::EntityId nailer = match.InSlot(player, kPrimary);
    const K::EntityId ak = match.InSlot(player, kPrimary + 1);
    const K::EntityId spare = match.InSlot(player, kPocket1);
    PW::ActiveItem& hand = *match.World().GetMut<PW::ActiveItem>(player);
    const std::uint64_t asked = TickOf(match.World());
    PW::ItemOp away = Move(nailer, player, kPocket1 + 1);
    SUBCASE("the other weapon slot's, once the one in hand is in a pocket") {}
    SUBCASE("the other weapon slot's, once the one in hand is dropped") { away = Drop(nailer); }
    SUBCASE("a pocket's, the weapon the change goes to then dropped") {
        hand = PW::ActiveItem{kPrimary, kPrimary + 1, asked, 0};
        match.AskAll({{player, 900, Move(spare, player, kPrimary)}, {player, 901, Drop(ak)}});
        REQUIRE(match.InSlot(player, kPrimary) == spare);
        for (int i = 0; i < 200 && match.World().Get<PW::ActiveItem>(player)->Changing(); ++i) match.Run(1);
        const PW::ActiveItem now = *match.World().Get<PW::ActiveItem>(player);
        CHECK_MESSAGE((now.slot == kPrimary && !now.Ready(TickOf(match.World()))), "[pvp-swap-hiding] ready " << now.readyTick);
        return;
    }
    hand = PW::ActiveItem::Holding(kPrimary);
    match.AskAll({{player, 900, away}, {player, 901, Move(ak, player, kPrimary)}});
    REQUIRE(match.InSlot(player, kPrimary) == ak);
    match.Run(1);
    const PW::ActiveItem now = *match.World().Get<PW::ActiveItem>(player);
    CHECK_MESSAGE((now.slot == kPrimary && !now.Changing() && now.readyTick > asked), "[pvp-swap-chain] ready " << now.readyTick);
    match.Press(player, PW::kPressFire);
    match.Run(2);
    CHECK_MESSAGE(match.World().Get<PW::Magazine>(ak)->rounds == 30U, "[pvp-swap-chain] no shot before the draw ends");
}

TEST_CASE("world: item requests: a step tells of at most one weapon taken a player: another's many moves push out none") {
    ItemMatch match;
    // The first (the smaller id), empty-handed, picks a rifle up and equips its pocket's Nailer in one step.
    const K::EntityId first = match.Carrying({Entry("nailer_v2", "pocket_1", 5, 0)});
    const K::EntityId second = match.Carrying({Entry("nailer_v2", "primary", 12, 0), Entry("patchwood_ak", "pocket_1", 30, 0)}, {9.0F, 0.0F, 4.0F});
    REQUIRE(first < second);
    const K::EntityId rifle = match.Lay(*PW::FindItem(*match.World().Resource<PW::GameRules>(), "patchwood_ak"), {6.5F, 0.0F, 5.0F});
    const K::EntityId equipped = match.InSlot(first, kPocket1);
    const K::EntityId of[2] = {match.InSlot(second, kPocket1), match.InSlot(second, kPrimary)};
    *match.World().GetMut<PW::ActiveItem>(second) = PW::ActiveItem::Holding(kPrimary);
    match.Run(3);
    PW::PlayerInput press = match.LookAt(first, rifle);
    press.Press(PW::kPressInteract, true);
    match.Steer(first, press);
    // The other's requests of the step: its two weapons change places over and over, more often than messages are kept.
    PW::ItemInbox& inbox = *match.World().ResourceMut<PW::ItemInbox>();
    inbox.Put(PW::ItemAsked{match.World().Get<PW::Owner>(first)->userId, 0, 1, Move(equipped, first, kPrimary + 1)});
    for (std::uint64_t i = 0; i < 1101; ++i) inbox.Put(PW::ItemAsked{match.World().Get<PW::Owner>(second)->userId, 0, i + 1, Move(of[i % 2], second, kPrimary)});
    match.World().ResourceMut<ItemDriver>()->taken.clear();
    const std::uint64_t tick = TickOf(match.World());
    while (TickOf(match.World()) == tick) match.Run(1);
    match.Steer(first, PW::PlayerInput{});
    match.Run(3);
    REQUIRE((match.InSlot(first, kPrimary) == rifle && match.InSlot(first, kPrimary + 1) == equipped && match.InSlot(second, kPrimary) == of[0]));
    std::map<K::EntityId, std::vector<K::EntityId>> taken;
    for (const PW::WeaponTaken& weapon : match.World().Resource<ItemDriver>()->taken) taken[weapon.actor].push_back(weapon.item);
    CHECK_MESSAGE(taken[first] == std::vector<K::EntityId>{rifle}, "[pvp-taken-once] the first weapon taken: " << taken[first].size());
    CHECK_MESSAGE(taken[second] == std::vector<K::EntityId>{of[0]}, "[pvp-taken-once] the one now in hand: " << taken[second].size());
    CHECK_MESSAGE(match.World().Get<PW::ActiveItem>(first)->target == kPrimary, "[pvp-taken-flood] taken out all the same");
    CHECK_MESSAGE(match.World().Get<PW::ActiveItem>(second)->readyTick > tick, "[pvp-taken-flood] over its draw");
    match.World().ResourceMut<ItemDriver>()->taken.clear();
    REQUIRE(!match.Ask(second, Move(of[1], second, kPocket1 + 1)).refused);
    CHECK_MESSAGE(match.World().Resource<ItemDriver>()->taken.empty(), "[pvp-taken-once] none by a move between pockets");
    // Put in and away again, then another put in: that one is told of.
    match.AskAll({{first, 10, Move(rifle, first, kPocket1)}, {first, 11, Move(equipped, first, kPocket1 + 1)}});
    *match.World().GetMut<PW::ActiveItem>(first) = PW::ActiveItem::Holding(0);
    match.AskAll({{first, 12, Move(equipped, first, kPrimary)}, {first, 13, Move(equipped, first, kPocket1 + 1)}, {first, 14, Move(rifle, first, kPrimary)}});
    const std::vector<PW::WeaponTaken>& told = match.World().Resource<ItemDriver>()->taken;
    CHECK_MESSAGE((told.size() == 1 && told.front().item == rifle), "[pvp-taken-kept] the one in a weapon slot still");
    // The weapon in hand put away and back, after another was put in: its draw starts over, as it does alone.
    *match.World().GetMut<PW::ActiveItem>(first) = PW::ActiveItem::Holding(kPrimary);
    match.AskAll({{first, 15, Move(equipped, first, kPrimary + 1)}, {first, 16, Move(rifle, first, kPocket1)}, {first, 17, Move(rifle, first, kPrimary)}});
    CHECK_MESSAGE(match.World().Get<PW::ActiveItem>(first)->readyTick > tick, "[pvp-taken-back]");
}

TEST_CASE("world: item requests: SwitchWeapons: the slot in hand holding no weapon any more, the default weapon is taken out") {
    ItemMatch match;
    const K::EntityId player = match.Carrying(PackAndNails());
    const K::EntityId gun = match.InSlot(player, kPrimary);
    const K::EntityId pack = match.InSlot(player, kBackpack);
    *match.World().GetMut<PW::ActiveItem>(player) = PW::ActiveItem::Holding(kPrimary);
    match.Run(1);
    const PW::GameRules& rules = *match.World().Resource<PW::GameRules>();
    const std::uint64_t draw = sim::TicksFor(rules.weapons.at(rules.defaultWeapon).rules.drawSeconds, static_cast<std::uint64_t>(kStep));
    match.World().Insert(gun, PW::ItemIn{pack, 1});
    // A frame at a time (a frame runs one fixed step at most) until the hand changes.
    for (int frame = 0; frame < 10 && match.World().Get<PW::ActiveItem>(player)->slot == kPrimary; ++frame) match.Run(1);
    const std::uint64_t now = TickOf(match.World());
    const PW::ActiveItem active = *match.World().Get<PW::ActiveItem>(player);
    CHECK_MESSAGE((active.slot == 0U && active.target == 0U), "[sw-empty-hand] the default weapon in hand: " << active.slot << "," << active.target);
    CHECK_MESSAGE((active.since == now && active.readyTick == now + draw), "[sw-empty-hand] begun and put in hand that step, taken out over its draw: "
                                                                               << active.since << "," << active.readyTick << " at " << now);
}

TEST_CASE("world: item requests: SwitchWeapons: a change whose two ends both hold no weapon any more goes to the default weapon") {
    ItemMatch match;
    const K::EntityId player = match.Carrying({Entry("nailer_v2", "primary", 12, 0), Entry("patchwood_ak", "secondary", 30, 0),
                                               Entry("pack_basic", "backpack", 0, 0)});
    const K::EntityId nailer = match.InSlot(player, kPrimary);
    const K::EntityId ak = match.InSlot(player, kPrimary + 1);
    const K::EntityId pack = match.InSlot(player, kBackpack);
    PW::ActiveItem changing = PW::ActiveItem::Holding(kPrimary);
    changing.target = kPrimary + 1;
    changing.since = TickOf(match.World());
    *match.World().GetMut<PW::ActiveItem>(player) = changing;
    const PW::GameRules& rules = *match.World().Resource<PW::GameRules>();
    const std::uint64_t draw = sim::TicksFor(rules.weapons.at(rules.defaultWeapon).rules.drawSeconds, static_cast<std::uint64_t>(kStep));
    match.World().Insert(nailer, PW::ItemIn{pack, 1});
    match.World().Insert(ak, PW::ItemIn{pack, 2});
    for (int frame = 0; frame < 10 && match.World().Get<PW::ActiveItem>(player)->Changing(); ++frame) match.Run(1);
    const std::uint64_t now = TickOf(match.World());
    const PW::ActiveItem active = *match.World().Get<PW::ActiveItem>(player);
    CHECK_MESSAGE((active.slot == 0U && active.target == 0U), "[sw-both-ends-gone] the default weapon in hand: " << active.slot << "," << active.target);
    CHECK_MESSAGE((active.since == now && active.readyTick == now + draw), "[sw-both-ends-gone] from that step, over its draw: "
                                                                               << active.since << "," << active.readyTick << " at " << now);
}

// The own Client predicts SwitchWeapons too: the weapon in hand dropped, it is never seen held in a slot that no longer
// holds it (the Match changes the hand the step after the drop; the Client's own step finds the slot empty as well).
TEST_CASE("world: item requests: a Match and a Client: the weapon in hand dropped, the own Client never sees the hand stay on the empty slot") {
    std::map<std::uint64_t, std::vector<PW::CarriedItem>> carried{{1, PackAndNails()}};
    Session session(1, 4, 0, ShippedContent(), {}, 60, std::nullopt, nullptr, Survival(), {}, carried, &WithItemDriver);
    session.Frames(60);
    K::World& match = session.Match();
    const K::EntityId player = PlayerOf(match, 1);
    REQUIRE(player != 0);
    K::EntityId gun = 0;
    for (const K::EntityId id : *match.Get<PW::HeldItems>(player)) {
        if (match.Get<PW::ItemIn>(id)->slot == kPrimary) gun = id;
    }
    REQUIRE(gun != 0);
    REQUIRE_MESSAGE(session.Client(0).Get<PW::ActiveItem>(player)->slot == kPrimary, "the gun in hand from the start");
    match.ResourceMut<PW::ItemInbox>()->Put(PW::ItemAsked{1, 0, 1, Drop(gun)});
    std::string seen;
    int stuck = 0;
    for (int i = 0; i < 60; ++i) {
        session.Frame({std::nullopt});
        K::World& client = session.Client(0);
        const PW::ActiveItem now = *client.Get<PW::ActiveItem>(player);
        const PW::ItemIn* in = client.Get<PW::ItemIn>(gun);
        const bool held = in != nullptr && in->holder == player && in->slot == kPrimary;
        seen += "{" + std::to_string(now.slot) + "," + std::to_string(now.target) + "," + (held ? "held" : "-") + "} ";
        if (now.slot == kPrimary && !now.Changing() && !held) ++stuck;
    }
    CHECK_MESSAGE(match.Get<PW::OnGround>(gun) != nullptr, "dropped");
    CHECK_MESSAGE(session.Client(0).Get<PW::ActiveItem>(player)->slot == 0U, "[sw-client-no-stuck] the default weapon in hand at the end; " << seen);
    CHECK_MESSAGE(stuck == 0, "[sw-client-no-stuck] frames the hand was seen on the emptied slot: " << stuck << "; " << seen);
}

TEST_CASE("world: item requests: a change between two weapons that both move away goes to the default weapon") {
    ItemMatch match;
    const K::EntityId player = match.Carrying({Entry("nailer_v2", "primary", 12, 0), Entry("patchwood_ak", "secondary", 30, 0),
                                               Entry("pack_basic", "backpack", 0, 0)});
    const K::EntityId nailer = match.InSlot(player, kPrimary);
    const K::EntityId ak = match.InSlot(player, kPrimary + 1);
    const K::EntityId pack = match.InSlot(player, kBackpack);
    // The Nailer in hand, a change to the AK just begun (the Nailer is being put away).
    PW::ActiveItem changing = PW::ActiveItem::Holding(kPrimary);
    changing.target = kPrimary + 1;
    changing.since = TickOf(match.World());
    *match.World().GetMut<PW::ActiveItem>(player) = changing;
    // One end moved away: the change goes on.
    std::vector<PW::ItemRequestResult> results = match.AskAll({{player, 1, Move(ak, pack, 1)}});
    REQUIRE(!results[0].refused);
    match.Run(30);
    CHECK_MESSAGE((match.World().Get<PW::ActiveItem>(player)->slot == kPrimary && !match.World().Get<PW::ActiveItem>(player)->Changing()),
                  "one end moved away: the change ends at the Nailer (SwitchWeapons)");
    // Again, both ends move away in one step: the default weapon.
    REQUIRE(!match.Ask(player, Move(ak, player, kPrimary + 1)).refused);
    changing.since = TickOf(match.World());
    *match.World().GetMut<PW::ActiveItem>(player) = changing;
    results = match.AskAll({{player, 2, Move(nailer, pack, 1)}, {player, 3, Move(ak, pack, 2)}});
    REQUIRE((!results[0].refused && !results[1].refused));
    match.Run(5);
    const PW::ActiveItem& active = *match.World().Get<PW::ActiveItem>(player);
    CHECK_MESSAGE((active.slot == 0U && active.target == 0U), "[pvp-i4m-change-both-gone] the default weapon, not the empty slot: " << active.slot << " -> " << active.target);
}

TEST_CASE("world: item requests: a request is carried out once: again, late or out of order, the same result") {
    ItemMatch match;
    const K::EntityId player = match.Carrying(PackAndNails());
    const K::EntityId pack = match.InSlot(player, kBackpack);
    const K::EntityId fifty = match.InSlot(player, kPocket1);
    // Two splits of 10, numbers 8 then 7: each once; then 8 again, and 7 again later.
    std::vector<PW::ItemRequestResult> results = match.AskAll({{player, 8, Split(fifty, pack, 1, 10)}, {player, 7, Split(fifty, pack, 2, 10)}});
    CHECK((!results[0].refused && !results[1].refused));
    CHECK(match.CountOf(fifty) == 30U);
    results = match.AskAll({{player, 8, Split(fifty, pack, 3, 10)}});
    CHECK_MESSAGE((results[0].request == 8U && !results[0].refused), "[pvp-i4m-idempotent] the kept result");
    CHECK_MESSAGE(match.CountOf(fifty) == 30U, "[pvp-i4m-idempotent] not carried out again");
    CHECK_MESSAGE(match.InSlot(pack, 3) == 0U, "[pvp-i4m-idempotent] nothing made");
    match.Run(30);
    results = match.AskAll({{player, 7, Split(fifty, pack, 3, 10)}});
    CHECK_MESSAGE((results[0].request == 7U && !results[0].refused && match.CountOf(fifty) == 30U), "[pvp-i4m-idempotent] late, the same");
    // A refusal is kept too.
    results = match.AskAll({{player, 9, Move(fifty, player, kPrimary)}});
    REQUIRE(results[0].refused == PW::ItemRefusal::WrongKind);
    results = match.AskAll({{player, 9, Move(fifty, pack, 4)}});
    CHECK_MESSAGE(results[0].refused == PW::ItemRefusal::WrongKind, "[pvp-i4m-idempotent] the kept refusal, though this one would do");
}

TEST_CASE("world: item requests: in one step each request sees what the ones before it did; actors by ascending id") {
    ItemMatch match;
    const K::EntityId player = match.Carrying(PackAndNails());
    const K::EntityId other = match.Carrying(PackAndNails(), {9.0F, 0.0F, 4.0F});
    const K::EntityId pack = match.InSlot(player, kBackpack);
    const K::EntityId fifty = match.InSlot(player, kPocket1);
    const K::EntityId thirty = match.InSlot(player, kPocket1 + 1);
    // One step: into the pack's 1, then from there to 2, then 5 of it split into 3, then the 30 onto those 5; and the
    // other player's request for the first player's nails.
    std::vector<PW::ItemRequestResult> results = match.AskAll({{player, 1, Move(fifty, pack, 1)},
                                                               {player, 2, Move(fifty, pack, 2)},
                                                               {player, 3, Split(fifty, pack, 3, 5)},
                                                               {player, 4, Move(thirty, pack, 3)},
                                                               {other, 5, Move(fifty, match.InSlot(other, kBackpack), 1)}});
    for (std::size_t i = 0; i < 4; ++i) CHECK_MESSAGE(!results[i].refused, "[pvp-i4m-ledger] request " << i + 1);
    CHECK((match.World().Get<PW::ItemIn>(fifty)->holder == pack && match.World().Get<PW::ItemIn>(fifty)->slot == 2));
    CHECK(match.CountOf(fifty) == 45U);
    const K::EntityId made = match.InSlot(pack, 3);
    REQUIRE(made != 0);
    CHECK_MESSAGE(match.CountOf(made) == 35U, "[pvp-i4m-ledger] the split's new stack took the 30 in the same step");
    CHECK_MESSAGE(!match.World().Alive(thirty), "[pvp-i4m-ledger] the 30 merged whole");
    CHECK_MESSAGE(results[4].refused == PW::ItemRefusal::OutOfReach, "[pvp-i4m-reach] another's item, in the same step");
    // One step: the other player's 50 into its pack, then its 30 into the pocket the 50 left: the pocket is free.
    const K::EntityId otherFifty = match.InSlot(other, kPocket1);
    const K::EntityId otherThirty = match.InSlot(other, kPocket1 + 1);
    results = match.AskAll({{other, 6, Move(otherFifty, match.InSlot(other, kBackpack), 1)}, {other, 7, Move(otherThirty, other, kPocket1)}});
    CHECK_MESSAGE((!results[0].refused && !results[1].refused), "[pvp-i4m-ledger] both moves");
    CHECK_MESSAGE((match.World().Alive(otherThirty) && match.CountOf(otherThirty) == 30U && match.World().Get<PW::ItemIn>(otherThirty)->slot == kPocket1),
                  "[pvp-i4m-ledger] the 30 went into the pocket the 50 left, not onto the 50");
    CHECK(match.CountOf(otherFifty) == 50U);
}

namespace {

// An item on the ground picked up for one step, with the requests (number, op) put for the same step (the pickup first, then its
// requests); their results.
std::vector<PW::ItemRequestResult> UseAndAsk(ItemMatch& match, const K::EntityId player, const K::EntityId item,
                                             const std::vector<std::pair<std::uint64_t, PW::ItemOp>>& asks) {
    const std::size_t before = match.World().Resource<ItemDriver>()->results.size();
    for (const auto& [number, op] : asks) {
        match.World().ResourceMut<PW::ItemInbox>()->Put(PW::ItemAsked{match.World().Get<PW::Owner>(player)->userId, 0, number, op});
    }
    match.Take(player, item);
    match.Run(2);
    const std::vector<PW::ItemRequestResult>& results = match.World().Resource<ItemDriver>()->results;
    REQUIRE(results.size() == before + asks.size());
    return {results.begin() + static_cast<std::ptrdiff_t>(before), results.end()};
}

} // namespace

TEST_CASE("world: item requests: moves in one step on what the step's earlier moves changed end where each would as a step of its own") {
    ItemMatch match;
    const PW::GameRules& rules = *match.World().Resource<PW::GameRules>();
    const std::uint32_t nails = *PW::FindItem(rules, "nail_ammo");
    const std::uint32_t packDefinition = *PW::FindItem(rules, "pack_basic");
    const Math::Vec3 feet{4.5F, 0.0F, 4.0F};
    const Math::Vec3 before{4.5F, 0.0F, 5.0F};
    SUBCASE("E merges a box into a stack and puts its rest in a pocket; requests move both into the pack") {
        const K::EntityId player = match.Carrying({Entry("nail_ammo", "pocket_1", 0, 55), Entry("pack_basic", "backpack", 0, 0)}, feet);
        const K::EntityId pack = match.InSlot(player, kBackpack);
        const K::EntityId stack = match.InSlot(player, kPocket1);
        const K::EntityId box = match.Lay(nails, before);
        match.World().Insert(box, PW::Stack{10});
        match.Run(2);
        // The box is on the ground until the E: a request on it before would be out of reach.
        const std::vector<PW::ItemRequestResult> results = UseAndAsk(match, player, box, {{1, Move(box, pack, 1)}, {2, Move(stack, pack, 2)}});
        CHECK_MESSAGE((!results[0].refused && !results[1].refused), "[pvp-step-commit] the requests after the E, in its step");
        CHECK_MESSAGE((match.World().Get<PW::ItemIn>(box) != nullptr && *match.World().Get<PW::ItemIn>(box) == PW::ItemIn{pack, 1} &&
                       match.World().Get<PW::OnGround>(box) == nullptr && match.CountOf(box) == 5U),
                      "[pvp-step-commit] the box's rest: taken off the ground, then into the pack");
        CHECK_MESSAGE((*match.World().Get<PW::ItemIn>(stack) == PW::ItemIn{pack, 2} && match.CountOf(stack) == 60U), "[pvp-step-commit] the stack: 55 + 5, into the pack");
    }
    SUBCASE("E merges a box whole into a stack") {
        const K::EntityId player = match.Carrying({Entry("nail_ammo", "pocket_1", 0, 50)}, feet);
        const K::EntityId stack = match.InSlot(player, kPocket1);
        const K::EntityId box = match.Lay(nails, before);
        match.World().Insert(box, PW::Stack{10});
        match.Run(2);
        UseAndAsk(match, player, box, {});
        CHECK_MESSAGE((!match.World().Alive(box) && match.CountOf(stack) == 60U), "[pvp-step-commit] the box merged away is gone");
    }
    SUBCASE("the pack searched is picked up; a request moves what is inside it into a pocket") {
        const K::EntityId player = match.Carrying({}, feet);
        const K::EntityId bag = match.Lay(packDefinition, before);
        const K::EntityId inside = match.Put(nails, bag, 1, 20);
        match.Run(2);
        match.Use(player, bag);
        REQUIRE(match.World().Get<PW::Searching>(player)->holder == bag);
        // Not yet revealed: a request on it before the E would be refused.
        const std::vector<PW::ItemRequestResult> results = UseAndAsk(match, player, bag, {{1, Move(inside, player, kPocket1)}});
        CHECK_MESSAGE(!results[0].refused, "[pvp-step-commit] the request after the E, in its step");
        CHECK_MESSAGE((*match.World().Get<PW::ItemIn>(bag) == PW::ItemIn{player, kBackpack} && match.World().Get<PW::OnGround>(bag) == nullptr),
                      "[pvp-step-commit] the pack picked up");
        CHECK_MESSAGE((*match.World().Get<PW::ItemIn>(inside) == PW::ItemIn{player, kPocket1} && match.CountOf(inside) == 20U),
                      "[pvp-step-commit] what was inside it, into the pocket");
    }
    SUBCASE("a split, then the stack it left onto the new one; another split kept") {
        const K::EntityId player = match.Carrying(PackAndNails(), feet);
        const K::EntityId pack = match.InSlot(player, kBackpack);
        const K::EntityId fifty = match.InSlot(player, kPocket1);
        const K::EntityId thirty = match.InSlot(player, kPocket1 + 1);
        const std::vector<PW::ItemRequestResult> results =
            match.AskAll({{player, 1, Split(fifty, pack, 1, 10)}, {player, 2, Move(fifty, pack, 1)}, {player, 3, Split(thirty, pack, 2, 5)}});
        for (const PW::ItemRequestResult& result : results) CHECK(!result.refused);
        const K::EntityId back = match.InSlot(pack, 1);
        const K::EntityId kept = match.InSlot(pack, 2);
        REQUIRE((back != 0 && kept != 0));
        CHECK_MESSAGE((!match.World().Alive(fifty) && match.World().Get<PW::Stack>(back) != nullptr && match.World().Get<PW::Stack>(back)->count == 50U),
                      "[pvp-step-commit] split, then merged back whole: one stack of 50");
        CHECK_MESSAGE((match.World().Get<PW::Stack>(kept) != nullptr && match.World().Get<PW::Stack>(kept)->count == 5U && match.CountOf(thirty) == 25U),
                      "[pvp-step-commit] a new stack the step did not change again has its Stack");
    }
}

TEST_CASE("world: item requests: E at a pack on the ground searches it; a pickup while searching takes it with what is inside it; a weapon put in a pack is not wielded") {
    ItemMatch match;
    const K::EntityId player = match.Carrying({Entry("nail_ammo", "pocket_1", 0, 60), Entry("nail_ammo", "pocket_2", 0, 60),
                                               Entry("nail_ammo", "pocket_3", 0, 60), Entry("nail_ammo", "pocket_4", 0, 60),
                                               Entry("nail_ammo", "pocket_5", 0, 60), Entry("nail_ammo", "pocket_6", 0, 60)},
                                              {4.5F, 0.0F, 4.0F});
    PW::GameRules& rules = *match.World().ResourceMut<PW::GameRules>();
    const std::uint32_t packDefinition = *PW::FindItem(rules, "pack_basic");
    const std::uint32_t gunDefinition = *PW::FindItem(rules, "nailer_v2");
    // A pack before the player on the ground, a Nailer in it.
    const K::EntityId pack = match.nextItem++;
    const K::EntityId inside = match.nextItem++;
    match.World().Insert(pack, PW::Item{packDefinition});
    match.World().Insert(pack, PW::OnGround{{4.5F, 0.0F, 5.0F}, 0.0F});
    match.World().Insert(inside, PW::Item{gunDefinition});
    match.World().Insert(inside, PW::Magazine{12});
    match.World().Insert(inside, PW::WeaponTiming{});
    match.World().Insert(inside, PW::ItemIn{pack, 1});
    match.Run(3);
    const PW::PlayerBody& body = *match.World().Get<PW::PlayerBody>(player);
    const float eye = sim::EyeHeight(rules.characters.Player().bodySize, false);
    const Math::Vec3 d = Math::Vec3{4.5F, 0.25F, 5.0F} - (body.feet + Math::Vec3{0.0F, eye, 0.0F});
    PW::PlayerInput press;
    press.present = 1;
    press.yaw = std::atan2(d.x, d.z);
    press.pitch = std::atan2(-d.y, std::sqrt(d.x * d.x + d.z * d.z));
    press.Press(PW::kPressInteract, true);
    // E searches the pack (inventory-i4-search declaration 4.1): it stays on the ground.
    match.Steer(player, press);
    const std::uint64_t searched = TickOf(match.World());
    while (TickOf(match.World()) == searched) match.Run(1);
    match.Steer(player, PW::PlayerInput{.yaw = press.yaw, .pitch = press.pitch, .present = 1});
    match.Run(3);
    REQUIRE_MESSAGE(match.World().Get<PW::OnGround>(pack) != nullptr, "[pvp-i4s-e-picks] E only searches: the pack stays on the ground");
    REQUIRE(match.World().Get<PW::Searching>(player)->holder == pack);
    PW::PlayerInput pickUp{.yaw = press.yaw, .pitch = press.pitch, .present = 1};
    pickUp.Press(PW::kPressPickUp, true);
    match.Steer(player, pickUp);
    const std::uint64_t tick = TickOf(match.World());
    while (TickOf(match.World()) == tick) match.Run(1);
    match.Steer(player, PW::PlayerInput{.yaw = press.yaw, .pitch = press.pitch, .present = 1});
    match.Run(3);
    REQUIRE_MESSAGE(match.World().Get<PW::ItemIn>(pack) != nullptr, "[pvp-i4m-pick-pack] picked up");
    CHECK((match.World().Get<PW::ItemIn>(pack)->holder == player && match.World().Get<PW::ItemIn>(pack)->slot == kBackpack));
    CHECK_MESSAGE(match.World().Get<PW::ItemIn>(inside)->holder == pack, "[pvp-i4m-pick-pack] with what is inside it");
    // A Nailer in each weapon slot and the pockets full; another from the ground goes into the pack's first free slot (2: the pack's own Nailer is in 1).
    const K::EntityId second = match.nextItem++;
    match.World().Insert(second, PW::Item{gunDefinition});
    match.World().Insert(second, PW::Magazine{12});
    match.World().Insert(second, PW::WeaponTiming{});
    match.World().Insert(second, PW::ItemIn{player, kPrimary});
    const K::EntityId other = match.nextItem++;
    match.World().Insert(other, PW::Item{gunDefinition});
    match.World().Insert(other, PW::Magazine{12});
    match.World().Insert(other, PW::WeaponTiming{});
    match.World().Insert(other, PW::ItemIn{player, kPrimary + 1});
    const K::EntityId third = match.nextItem++;
    match.World().Insert(third, PW::Item{gunDefinition});
    match.World().Insert(third, PW::Magazine{12});
    match.World().Insert(third, PW::WeaponTiming{});
    match.World().Insert(third, PW::OnGround{{4.5F, 0.0F, 5.0F}, 0.0F});
    match.Run(3);
    match.Steer(player, press);
    const std::uint64_t again = TickOf(match.World());
    while (TickOf(match.World()) == again) match.Run(1);
    match.Steer(player, PW::PlayerInput{.yaw = press.yaw, .pitch = press.pitch, .present = 1});
    match.Run(3);
    REQUIRE(match.World().Get<PW::ItemIn>(third) != nullptr);
    CHECK_MESSAGE((match.World().Get<PW::ItemIn>(third)->holder == pack && match.World().Get<PW::ItemIn>(third)->slot == 2), "[pvp-i4m-pick-into-pack]");
    CHECK_MESSAGE(match.World().Get<PW::ActiveItem>(player)->target == 0U, "[pvp-i4m-wield-in-pack] a weapon put in the pack is not wielded");
}

TEST_CASE("world: item requests: a Local World takes its own Client's requests itself and carries them out in the same way") {
    O::ProductDescription description;
    description.name = "pvp-solo-items";
    ReadShippedMaps(description);
    description.worlds.push_back(WithLocalAsks(Stepped(PW::LocalWorld(
        {.content = ShippedContent(), .arena = 0, .localUser = 9, .spawn = 0, .carried = {{9, PackAndNails()}}}))));
    auto built = O::Product::Build(std::move(description), O::MakeRegisteredUnits());
    REQUIRE_MESSAGE(static_cast<bool>(built), Reported(built));
    auto product = std::move(built).value();
    Generate(*product);
    K::World& world = GameWorld(*product);
    for (int i = 0; i < 4; ++i) REQUIRE(static_cast<bool>(product->RunFrame()));
    const K::EntityId player = PlayerOf(world, 9);
    REQUIRE(player != 0);
    // The game begins once its player is ready.
    PW::PlayerInput ready;
    ready.present = 1;
    ready.Hold(PW::kHoldReady, true);
    for (int i = 0; i < 6; ++i) {
        world.Insert(player, ready);
        REQUIRE(static_cast<bool>(product->RunFrame()));
    }
    K::EntityId nails = 0;
    K::EntityId pack = 0;
    for (const K::EntityId id : *world.Get<PW::HeldItems>(player)) {
        if (world.Get<PW::ItemIn>(id)->slot == kPocket1) nails = id;
        if (world.Get<PW::ItemIn>(id)->slot == kBackpack) pack = id;
    }
    REQUIRE((nails != 0 && pack != 0));
    // As its own Client sends it: an ItemRequest message, which the World puts in its own inbox (with the local user).
    world.ResourceMut<LocalAsks>()->waiting.push_back(PW::ItemRequest{1, Move(nails, pack, 1)});
    for (int i = 0; i < 10 && world.Resource<ItemDriver>()->results.empty(); ++i) REQUIRE(static_cast<bool>(product->RunFrame()));
    REQUIRE_MESSAGE(world.Resource<ItemDriver>()->results.size() == 1U, "[pvp-i4m-local] answered in the same World");
    CHECK(!world.Resource<ItemDriver>()->results.front().refused);
    CHECK_MESSAGE(world.Resource<PW::ItemRequestRecord>()->Find(9, 1) != nullptr, "[pvp-i4m-local] kept for the local user");
    for (int i = 0; i < 2; ++i) REQUIRE(static_cast<bool>(product->RunFrame()));
    CHECK_MESSAGE(world.Get<PW::ItemIn>(nails)->holder == pack, "[pvp-i4m-local] moved");
    // What a request brings, and what it names, come with it (where the players came with what they carry).
    world.ResourceMut<PW::GameRules>()->tables.entry.carried = sim::CarriedEntry::Taken;
    const PW::CarriedItem gun = Entry("nailer_v2", "", 4, 0);
    world.ResourceMut<LocalAsks>()->waiting = {PW::ItemRequest{2, {PW::ItemOpKind::TakeOut, 0, player, kPrimary + 1, 0}, 0, {}, {gun}},
                                               PW::ItemRequest{3, {.kind = PW::ItemOpKind::PutAway}, 0, {{nails, 1}}, {}}};
    for (int i = 0; i < 20 && world.Resource<ItemDriver>()->results.size() < 3; ++i) REQUIRE(static_cast<bool>(product->RunFrame()));
    const std::vector<PW::ItemRequestResult>& results = world.Resource<ItemDriver>()->results;
    REQUIRE(results.size() == 3U);
    CHECK_MESSAGE((!results[1].refused && results[1].back.empty()), "[pvp-stash-request] brought in");
    CHECK_MESSAGE((!results[2].refused && results[2].back.size() == 1U && results[2].back.front().count == 1U), "[pvp-stash-request] one of the stack");
}

TEST_CASE("world: item requests: a Match asks a connection's request for its user's player; a user with none is answered NoPlayer") {
    std::map<std::uint64_t, std::vector<PW::CarriedItem>> carried{{1, PackAndNails()}};
    Session session(1, 4, 0, ShippedContent(), {}, 60, std::nullopt, nullptr, Survival(), {}, carried, &WithPeerAsks);
    session.Frames(60);
    K::World& match = session.Match();
    const K::EntityId player = PlayerOf(match, 1);
    REQUIRE(player != 0);
    K::EntityId pack = 0;
    K::EntityId nails = 0;
    for (const K::EntityId id : *match.Get<PW::HeldItems>(player)) {
        if (match.Get<PW::ItemIn>(id)->slot == kBackpack) pack = id;
        if (match.Get<PW::ItemIn>(id)->slot == kPocket1) nails = id;
    }
    REQUIRE((pack != 0 && nails != 0));
    constexpr K::EntityId kPeer = 4'242;
    const std::size_t before = match.Resource<ItemDriver>()->results.size();
    // User 1's request, then user 9's (no player), each with the same number.
    const std::uint32_t leg = match.Resource<N::NetWorldLink>()->generation;
    match.ResourceMut<PeerAsks>()->waiting = {{kPeer, 1, PW::ItemRequest{5, Move(nails, pack, 1), leg}}, {kPeer + 1, 9, PW::ItemRequest{5, Move(nails, pack, 2), leg}}};
    session.Frames(10);
    const std::vector<PW::ItemRequestResult>& results = match.Resource<ItemDriver>()->results;
    REQUIRE(results.size() == before + 2);
    const auto resultFor = [&](const K::EntityId peer) -> const PW::ItemRequestResult* {
        for (std::size_t i = before; i < results.size(); ++i) {
            if (results[i].peer == peer) return &results[i];
        }
        return nullptr;
    };
    REQUIRE((resultFor(kPeer) != nullptr && resultFor(kPeer + 1) != nullptr));
    CHECK_MESSAGE(!resultFor(kPeer)->refused, "[pvp-i4m-ask-user] user 1's request, for user 1's player, back to its peer");
    CHECK_MESSAGE((match.Get<PW::ItemIn>(nails)->holder == pack && match.Get<PW::ItemIn>(nails)->slot == 1U), "[pvp-i4m-ask-user] carried out");
    CHECK_MESSAGE(resultFor(kPeer + 1)->refused == PW::ItemRefusal::NoPlayer, "[pvp-i4m-ask-noplayer] a user with no player");
    CHECK_MESSAGE(match.Resource<PW::ItemRequestRecord>()->Find(9, 5) == nullptr, "[pvp-i4m-noplayer-unkept] not kept");
    CHECK(match.Resource<PW::ItemRequestRecord>()->Find(1, 5) != nullptr);
    // One of another World of the match is not for these items; one carried out there has the answer it had.
    match.ResourceMut<PeerAsks>()->waiting = {{kPeer + 2, 1, PW::ItemRequest{6, Move(nails, pack, 2), leg + 1}}, {kPeer + 3, 1, PW::ItemRequest{5, Move(nails, pack, 2), leg + 1}}};
    session.Frames(10);
    REQUIRE((resultFor(kPeer + 2) != nullptr && resultFor(kPeer + 3) != nullptr));
    CHECK_MESSAGE(resultFor(kPeer + 2)->refused == PW::ItemRefusal::OtherLeg, "[pvp-stash-next-leg] of another leg");
    CHECK_MESSAGE(!resultFor(kPeer + 3)->refused, "[pvp-stash-next-leg] carried out before");
    CHECK_MESSAGE(match.Get<PW::ItemIn>(nails)->slot == 1U, "[pvp-stash-next-leg] not moved");
    // What a request brings, and what it names, come with it (where the players came with what they carry).
    match.ResourceMut<PW::GameRules>()->tables.entry.carried = sim::CarriedEntry::Taken;
    match.ResourceMut<PeerAsks>()->waiting = {{kPeer + 4, 1, PW::ItemRequest{7, {PW::ItemOpKind::TakeOut, 0, player, kPrimary + 1, 0}, leg, {}, {Entry("nailer_v2", "", 4, 0)}}},
                                              {kPeer + 5, 1, PW::ItemRequest{8, {.kind = PW::ItemOpKind::PutAway}, leg, {{nails, 1}}, {}}}};
    session.Frames(10);
    REQUIRE((resultFor(kPeer + 4) != nullptr && resultFor(kPeer + 5) != nullptr));
    CHECK_MESSAGE((!resultFor(kPeer + 4)->refused && resultFor(kPeer + 4)->back.empty()), "[pvp-stash-request] brought in");
    CHECK_MESSAGE((!resultFor(kPeer + 5)->refused && resultFor(kPeer + 5)->back.size() == 1U && resultFor(kPeer + 5)->back.front().count == 1U), "[pvp-stash-request] one of the stack");
}

TEST_CASE("world: item requests: a Match and two Clients: what is inside a pack only its holder's Client sees; on the ground, who dropped it") {
    // User 1 wears a pack; user 2 none (so it can pick one up).
    std::map<std::uint64_t, std::vector<PW::CarriedItem>> carried{{1, PackAndNails()}, {2, {Entry("nail_ammo", "pocket_1", 0, 40)}}};
    Session session(2, 4, 0, ShippedContent(), {}, 60, std::nullopt, nullptr, Survival(), {}, carried, &WithItemDriver);
    session.Frames(60);
    K::World& match = session.Match();
    const K::EntityId a = PlayerOf(match, 1);
    const K::EntityId b = PlayerOf(match, 2);
    REQUIRE((a != 0 && b != 0));
    match.GetMut<PW::PlayerBody>(a)->feet = {6.0F, 0.0F, 3.6F};
    match.GetMut<PW::PlayerBody>(a)->yaw = 0.0F;
    match.GetMut<PW::PlayerBody>(b)->feet = {5.3F, 0.0F, 4.2F};
    session.Frames(10);
    const auto inSlot = [&match](const K::EntityId holder, const std::uint32_t slot) -> K::EntityId {
        for (const K::EntityId id : *match.Get<PW::HeldItems>(holder)) {
            if (match.Get<PW::ItemIn>(id)->slot == slot) return id;
        }
        return 0;
    };
    const K::EntityId pack = inSlot(a, kBackpack);
    const K::EntityId nails = inSlot(a, kPocket1);
    REQUIRE((pack != 0 && nails != 0));
    const auto ask = [&](const std::uint64_t request, const PW::ItemOp& op) {
        match.ResourceMut<PW::ItemInbox>()->Put(PW::ItemAsked{1, 0, request, op});
        session.Frames(30);
    };
    ask(1, Move(nails, pack, 1));
    REQUIRE(match.Get<PW::ItemIn>(nails)->holder == pack);
    K::World& seesA = session.Client(0);
    K::World& seesB = session.Client(1);
    REQUIRE_MESSAGE(seesA.Get<PW::ItemIn>(nails) != nullptr, "[pvp-i4m-show-own] the holder's Client has what is in its pack");
    CHECK(seesA.Get<PW::ItemIn>(nails)->holder == pack);
    REQUIRE_MESSAGE(seesA.Get<PW::Stack>(nails) != nullptr, "[pvp-i4m-private-tree] and its count (private data, down the tree)");
    CHECK(seesA.Get<PW::Stack>(nails)->count == 50U);
    CHECK_MESSAGE(seesB.Get<PW::Item>(pack) != nullptr, "the worn pack itself is seen");
    CHECK_MESSAGE(seesB.Get<PW::Item>(nails) == nullptr, "[pvp-i4m-show-contents] another's Client has nothing of what is in the pack");
    // The pack dropped: on the ground, its contents known to its dropper alone (own-drop-known declaration 1).
    ask(2, Drop(pack));
    REQUIRE(match.Get<PW::OnGround>(pack) != nullptr);
    CHECK(seesA.Get<PW::OnGround>(pack) != nullptr);
    CHECK(seesB.Get<PW::OnGround>(pack) != nullptr);
    CHECK_MESSAGE(seesB.Get<PW::Item>(nails) == nullptr, "[pvp-i4m-show-contents] a pack on the ground: another's Client has nothing of it");
    REQUIRE_MESSAGE((seesA.Get<PW::ItemIn>(nails) != nullptr && seesA.Get<PW::Stack>(nails) != nullptr), "[pvp-own-drop-shown] who dropped it still has it");
    CHECK(seesA.Get<PW::Stack>(nails)->count == 50U);
    // B picks it up: now B's Client has the contents, A's not.
    const PW::OnGround lying = *match.Get<PW::OnGround>(pack);
    const PW::GameRules& rules = *match.Resource<PW::GameRules>();
    const PW::PlayerBody& body = *match.Get<PW::PlayerBody>(b);
    const Math::Vec3 top = lying.position + Math::Vec3{0.0F, 0.5F * rules.items[match.Get<PW::Item>(pack)->definition].ground.size.y, 0.0F};
    const Math::Vec3 d = top - (body.feet + Math::Vec3{0.0F, sim::EyeHeight(rules.characters.Player().bodySize, false), 0.0F});
    PW::PlayerInput look;
    look.present = 1;
    look.yaw = std::atan2(d.x, d.z);
    look.pitch = std::atan2(-d.y, std::sqrt(d.x * d.x + d.z * d.z));
    session.Frames(10, {std::nullopt, look});
    PW::PlayerInput press = look;
    press.Press(PW::kPressInteract, true);
    // E searches it (inventory-i4-search declaration 4.1), a pickup takes it.
    PW::PlayerInput pickUp = look;
    pickUp.Press(PW::kPressPickUp, true);
    session.Frames(1, {std::nullopt, press});
    session.Frames(30, {std::nullopt, look});
    REQUIRE_MESSAGE(match.Get<PW::Searching>(b)->holder == pack, "B searches the pack");
    session.Frames(1, {std::nullopt, pickUp});
    session.Frames(30, {std::nullopt, look});
    REQUIRE_MESSAGE(match.Get<PW::ItemIn>(pack) != nullptr, "B picked the pack up");
    CHECK(match.Get<PW::ItemIn>(pack)->holder == b);
    CHECK_MESSAGE((seesB.Get<PW::ItemIn>(nails) != nullptr && seesB.Get<PW::Stack>(nails) != nullptr), "[pvp-i4m-show-own] the new holder's Client has them");
    CHECK_MESSAGE(seesA.Get<PW::Item>(nails) == nullptr, "[pvp-i4m-show-contents] the old holder's not");
}
