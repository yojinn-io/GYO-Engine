// The hand-in at the Match (save-loadout declaration 6.3, 6.5, 17.3): a Match that seats a connection once its hand-in
// came, Clients that are bare client Worlds whose hand-ins the test writes and whose replies it keeps, over memory links.

#include "WorldTestSupport.hpp"

#include "object_fps_pvp/world/CarriedWire.hpp"

#include <chrono>
#include <optional>
#include <set>

namespace {

using namespace object_fps_pvp::test;

// A test Client's hand-ins to send (written once each) and the Match's replies it got.
struct HandInDriver final {
    std::vector<PW::HandInCarried> send;
    std::vector<PW::CarriedReceived> receipts;
    std::vector<PW::CarriedOut> outs;
};
void HashValue(K::Hasher&, const HandInDriver&) {}

K::SystemResult DriveHandIns(K::ResMut<HandInDriver> driver, K::MessageWriter<PW::HandInCarried> writer,
                             K::MessageReader<PW::CarriedReceived> receipts, K::MessageReader<PW::CarriedOut> outs) {
    if (!driver.Read().send.empty()) {
        for (const PW::HandInCarried& message : driver.Read().send) writer.Send(message);
        driver->send.clear();
    }
    for (const PW::CarriedReceived* receipt : receipts.Read()) driver->receipts.push_back(*receipt);
    for (const PW::CarriedOut* out : outs.Read()) driver->outs.push_back(*out);
    return {};
}

void AddDriver(O::WorldDescription& world) {
    world.build = [inner = std::move(world.build)](O::WorldSetup& setup) {
        inner(setup);
        setup.Registrar().Resource<HandInDriver>({.name = "test.HandInDriver"});
        K::SystemOptions drive;
        drive.name = "test.DriveHandIns";
        K::Mount mount;
        mount.schedule = std::string(O::DefaultSchedules::frame);
        mount.stage = std::string(O::DefaultSchedules::update);
        drive.mounts.push_back(std::move(mount));
        setup.Registrar().AddSystem<&DriveHandIns>(std::move(drive));
        setup.Prepare([](K::World& w) -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
            w.SetResource(HandInDriver{});
            return {};
        });
    };
}

// A Match (HandInMatch unless told) and test Clients on the endpoints, one frame each a step.
struct HandInSession {
    std::shared_ptr<N::NetTime> clock = std::make_shared<N::NetTime>(0);
    std::vector<std::pair<N::MemoryLink, N::MemoryLink>> links;
    std::shared_ptr<PW::Seats> seats = std::make_shared<PW::Seats>(4);
    std::unique_ptr<O::Product> match;
    std::vector<std::unique_ptr<O::Product>> clients;

    explicit HandInSession(const int endpoints, const std::function<void(PW::WorldOptions&)>& adjust = HandInMatch()) {
        std::vector<N::MemoryLink> serverEnds;
        for (int i = 0; i < endpoints; ++i) {
            N::MemoryLinkSettings settings;
            settings.seed = static_cast<std::uint64_t>(80 + i);
            links.push_back(N::MemoryLink::Pair(settings));
            serverEnds.push_back(links.back().first);
        }
        match = BuildMatch(ShippedContent(), std::make_shared<HubLink>(serverEnds), seats, [c = clock] { return *c; }, 0, {}, 60, 0, {}, {}, adjust);
        clients.resize(static_cast<std::size_t>(endpoints));
    }
    void Connect(const std::size_t endpoint, const std::uint64_t user) {
        clients[endpoint] = BuildClient(ShippedContent(), std::make_shared<N::MemoryLink>(links[endpoint].second), user, [c = clock] { return *c; },
                                        0, 0, AddDriver);
    }
    // The Client closes (as a program whose window closes): the Match sees the connection end at once.
    void Close(const std::size_t endpoint) {
        auto* service = clients[endpoint]->Buffer().Find<N::NetService>();
        service->Close();
        service->Flush(service->Now(), N::Stamp{});
        clients[endpoint].reset();
    }
    K::World& Match() { return GameWorld(*match); }
    K::World& Client(const std::size_t endpoint) { return GameWorld(*clients[endpoint]); }
    HandInDriver& Driver(const std::size_t endpoint) { return *Client(endpoint).ResourceMut<HandInDriver>(); }
    void HandIn(const std::size_t endpoint, const std::uint64_t request, std::vector<PW::CarriedItem> items = PlayerLoadout()) {
        Driver(endpoint).send.push_back(PW::HandInCarried{request, std::move(items)});
    }
    void Frame() {
        REQUIRE(static_cast<bool>(match->RunFrame()));
        for (auto& client : clients) {
            if (client) REQUIRE(static_cast<bool>(client->RunFrame()));
        }
        for (auto& link : links) link.first.Advance();
        *clock += Ms(16);
    }
    void Frames(const int n) {
        for (int i = 0; i < n; ++i) Frame();
    }
    template <class Done>
    bool FramesUntil(const Done& done, const int most = 600) {
        for (int i = 0; i < most && !done(); ++i) Frame();
        return done();
    }
    bool Connected(const std::size_t endpoint) {
        const auto* link = Client(endpoint).Resource<N::NetWorldLink>();
        return link != nullptr && link->clientPeer != 0 && Client(endpoint).Alive(link->clientPeer);
    }
};

std::size_t PlayersOf(K::World& world, const std::uint64_t user) {
    std::size_t count = 0;
    for (const K::EntityId id : world.Entities()) {
        const PW::Owner* owner = world.Get<PW::Owner>(id);
        count += owner != nullptr && owner->userId == user ? 1 : 0;
    }
    return count;
}

std::size_t Items(K::World& world) {
    std::size_t count = 0;
    for (const K::EntityId id : world.Entities()) count += world.Get<PW::Item>(id) != nullptr ? 1 : 0;
    return count;
}

const PW::SeatedPlayers& Seated(K::World& world) { return *world.Resource<PW::SeatedPlayers>(); }

// The list with an entry the Match refuses (a seventh entry: a Nailer in the secondary slot).
std::vector<PW::CarriedItem> LoadoutWithRefusal() {
    std::vector<PW::CarriedItem> list = PlayerLoadout();
    list.push_back({"nailer_v2", "secondary", 12, 0});
    return list;
}

} // namespace

TEST_CASE("world: hand-in: the codecs read back what they write; an id longer than the wire carries does not read") {
    const PW::HandInCarried handIn{0x9f3c2a7b11d04e58ULL, {{"nailer_v2", "primary", 12, 0}, {"nail_ammo", "pocket_1", 0, 120}}};
    std::vector<std::byte> bytes;
    N::NetWriter writer(bytes);
    PW::HandInCarriedCodec().encode(writer, handIn);
    PW::HandInCarried back;
    N::NetReader reader(bytes);
    CHECK_MESSAGE((PW::HandInCarriedCodec().decode(reader, back) && reader.Remaining() == 0 && back == handIn), "[sv-wire-round-trip]");

    const PW::CarriedReceived receipt{77, 5, true, {{6, "no item has this id"}}};
    bytes.clear();
    N::NetWriter receiptWriter(bytes);
    PW::CarriedReceivedCodec().encode(receiptWriter, receipt);
    PW::CarriedReceived receiptBack;
    N::NetReader receiptReader(bytes);
    REQUIRE(PW::CarriedReceivedCodec().decode(receiptReader, receiptBack));
    CHECK_MESSAGE(receiptBack.peer == 0, "[sv-wire-peer] the recipient's Peer is not on the wire");
    receiptBack.peer = receipt.peer;
    CHECK(receiptBack == receipt);

    const PW::CarriedOut out{77, 5, {{1, "an earlier entry took the slot"}}, {{"nailer_v2", "primary", 3, 0}}};
    bytes.clear();
    N::NetWriter outWriter(bytes);
    PW::CarriedOutCodec().encode(outWriter, out);
    PW::CarriedOut outBack;
    N::NetReader outReader(bytes);
    REQUIRE(PW::CarriedOutCodec().decode(outReader, outBack));
    outBack.peer = out.peer;
    CHECK(outBack == out);

    bytes.clear();
    N::NetWriter longWriter(bytes);
    PW::HandInCarriedCodec().encode(longWriter, PW::HandInCarried{1, {{std::string(65, 'x'), "primary", 0, 0}}});
    N::NetReader longReader(bytes);
    CHECK_MESSAGE(!PW::HandInCarriedCodec().decode(longReader, back), "[sv-wire-id-limit]");
}

TEST_CASE("world: hand-in: the Match's id reaches the Client in MatchInfo") {
    HandInSession session(1, HandInMatch(15.0, 0x1234567890abcdefULL));
    session.Connect(0, 1);
    REQUIRE(session.FramesUntil([&] { return session.Client(0).Resource<PW::MatchInfo>()->wallsDigest != 0; }));
    CHECK_MESSAGE(session.Client(0).Resource<PW::MatchInfo>()->matchId == 0x1234567890abcdefULL, "[sv-match-id]");
}

TEST_CASE("world: hand-in: a connection is seated only in the frame its hand-in comes, from that list; the receipt goes to it") {
    HandInSession session(1);
    session.Connect(0, 1);
    REQUIRE(session.FramesUntil([&] { return session.Connected(0); }));
    session.Frames(90);
    CHECK_MESSAGE(PlayersOf(session.Match(), 1) == 0, "[sv-seat-waits] no player before the hand-in");
    CHECK(Seated(session.Match()).waiting.size() == 1);
    session.HandIn(0, 41, LoadoutWithRefusal());
    bool seenBefore = false;
    for (int i = 0; i < 20 && PlayersOf(session.Match(), 1) == 0; ++i) {
        seenBefore = seenBefore || !Seated(session.Match()).pending.empty();
        session.Frame();
    }
    REQUIRE_MESSAGE(PlayersOf(session.Match(), 1) == 1, "[sv-seat-on-hand-in]");
    CHECK_MESSAGE(!seenBefore, "[sv-seat-on-hand-in] seated in the frame the list came (never kept waiting)");
    K::World& match = session.Match();
    const K::EntityId player = PlayerOf(match, 1);
    CHECK_MESSAGE(Items(match) == 5, "[sv-seat-from-list] the list's five items, the refused one not made");
    CHECK(PW::ItemInSlot(match, player, 1) != 0);
    CHECK(PW::ItemInSlot(match, player, 2) == 0);
    CHECK_MESSAGE(Seated(match).pending.empty(), "[sv-list-taken] the list is taken out once used");
    CHECK(Seated(match).waiting.empty());
    REQUIRE(session.FramesUntil([&] { return !session.Driver(0).receipts.empty(); }, 30));
    const PW::CarriedReceived& receipt = session.Driver(0).receipts.front();
    CHECK(receipt.request == 41);
    CHECK_MESSAGE(receipt.intact, "[sv-receipt-intact]");
    REQUIRE(receipt.refused.size() == 1);
    CHECK_MESSAGE(receipt.refused[0].index == 5, "[sv-receipt-refused] the refused entry by its place in the list");
    CHECK(receipt.refused[0].reason == "the item does not go in a slot of kind 'secondary'");
    CHECK_MESSAGE(session.FramesUntil([&] { return PW::OwnPlayer(session.Client(0)) == player; }, 60), "the Client controls the player made from its list");
}

TEST_CASE("world: hand-in: the same request again gets the same receipt, and nothing more is made") {
    HandInSession session(1);
    session.Connect(0, 1);
    REQUIRE(session.FramesUntil([&] { return session.Connected(0); }));
    session.HandIn(0, 7, LoadoutWithRefusal());
    REQUIRE(session.FramesUntil([&] { return !session.Driver(0).receipts.empty(); }));
    const std::size_t items = Items(session.Match());
    session.HandIn(0, 7, LoadoutWithRefusal());
    REQUIRE_MESSAGE(session.FramesUntil([&] { return session.Driver(0).receipts.size() == 2; }, 60), "[sv-receipt-again]");
    CHECK_MESSAGE(session.Driver(0).receipts[1] == session.Driver(0).receipts[0], "[sv-receipt-again] the original receipt");
    CHECK_MESSAGE(PlayersOf(session.Match(), 1) == 1, "[sv-request-used-once]");
    CHECK_MESSAGE(Items(session.Match()) == items, "[sv-request-used-once] no second set of items");
}

TEST_CASE("world: hand-in: a user's newer connection hands in the same request: the receipt goes to the one that sent it") {
    HandInSession session(2);
    session.Connect(0, 1);
    REQUIRE(session.FramesUntil([&] { return session.Connected(0); }));
    session.HandIn(0, 9);
    REQUIRE(session.FramesUntil([&] { return !session.Driver(0).receipts.empty(); }));
    const K::EntityId player = PlayerOf(session.Match(), 1);
    // The same user from another endpoint (the newer connection takes the player over, the older one is closed).
    session.Connect(1, 1);
    REQUIRE(session.FramesUntil([&] { return session.Connected(1); }));
    session.HandIn(1, 9);
    REQUIRE_MESSAGE(session.FramesUntil([&] { return !session.Driver(1).receipts.empty(); }, 60), "[sv-receipt-to-sender]");
    CHECK(session.Driver(1).receipts.front().request == 9);
    CHECK(session.Driver(1).receipts.front().intact);
    CHECK_MESSAGE(session.Driver(0).receipts.size() == 1, "[sv-receipt-to-sender] the older connection got only its own");
    CHECK(PlayersOf(session.Match(), 1) == 1);
    CHECK(PlayerOf(session.Match(), 1) == player);
}

TEST_CASE("world: hand-in: a user who plays hands in another request: that connection is closed, nothing is made") {
    HandInSession session(2);
    session.Connect(0, 1);
    REQUIRE(session.FramesUntil([&] { return session.Connected(0); }));
    session.HandIn(0, 11);
    REQUIRE(session.FramesUntil([&] { return !session.Driver(0).receipts.empty(); }));
    session.Connect(1, 1);
    REQUIRE(session.FramesUntil([&] { return session.Connected(1); }));
    session.HandIn(1, 12, {{"nail_ammo", "pocket_1", 0, 60}});
    REQUIRE_MESSAGE(session.FramesUntil([&] { return !session.Connected(1); }, 120), "[sv-other-request-refused] the connection is closed");
    CHECK(session.Driver(1).receipts.empty());
    CHECK_MESSAGE(PlayersOf(session.Match(), 1) <= 1, "[sv-other-request-refused] no player made from the other list");
    CHECK(Seated(session.Match()).entries.at(1).request == 11);
}

TEST_CASE("world: hand-in: a connection whose hand-in does not come within the wait is closed, never seated") {
    HandInSession session(1, HandInMatch(2.0));
    session.Connect(0, 1);
    REQUIRE(session.FramesUntil([&] { return session.Connected(0); }));
    REQUIRE_MESSAGE(session.FramesUntil([&] { return !session.Connected(0); }, 64 * 4), "[sv-wait-timeout] closed by the Match");
    CHECK(PlayersOf(session.Match(), 1) == 0);
    CHECK(Seated(session.Match()).waiting.empty());
    CHECK(session.FramesUntil([&] { return session.seats->Taken() == 0; }, 60));
}

TEST_CASE("world: hand-in: a player gone with its connection is not made again from its list") {
    HandInSession session(1);
    session.Connect(0, 1);
    REQUIRE(session.FramesUntil([&] { return session.Connected(0); }));
    session.HandIn(0, 21);
    REQUIRE(session.FramesUntil([&] { return !session.Driver(0).receipts.empty(); }));
    session.Close(0);
    REQUIRE(session.FramesUntil([&] { return PlayersOf(session.Match(), 1) == 0; }, 60));
    session.Connect(0, 1);
    REQUIRE(session.FramesUntil([&] { return session.Connected(0); }));
    session.HandIn(0, 21);
    REQUIRE_MESSAGE(session.FramesUntil([&] { return !session.Connected(0); }, 120), "[sv-list-used-once] the connection is closed");
    CHECK_MESSAGE(PlayersOf(session.Match(), 1) == 0, "[sv-list-used-once] no player from the used list");
    CHECK(session.Driver(0).receipts.empty());
}

TEST_CASE("world: hand-in: EndRound settles the player: CarriedOut has its items in the slots' order, the player and items go at once") {
    HandInSession session(1);
    session.Connect(0, 1);
    REQUIRE(session.FramesUntil([&] { return session.Connected(0); }));
    // Listed out of the slots' order, with a refused entry.
    std::vector<PW::CarriedItem> list = {{"nail_ammo", "pocket_2", 0, 30}, {"nailer_v2", "primary", 5, 0}, {"ghost", "pocket_1", 0, 0}};
    session.HandIn(0, 31, list);
    REQUIRE(session.FramesUntil([&] { return !session.Driver(0).receipts.empty(); }));
    K::World& match = session.Match();
    const K::EntityId player = PlayerOf(match, 1);
    REQUIRE(player != 0);
    const K::EntityId peer = Seated(match).byPeer.begin()->first;
    match.ResourceMut<EndRounds>()->users.push_back(1);
    session.Frame();
    CHECK_MESSAGE(!match.Alive(player), "[sv-settle-removes] the player is gone in the frame it is settled");
    CHECK_MESSAGE(Items(match) == 0, "[sv-settle-removes] and its items");
    CHECK_MESSAGE(!Seated(match).byPeer.contains(peer), "[sv-settle-removes] its connection controls nothing");
    CHECK(match.Get<N::PeerControls>(peer) == nullptr);
    CHECK_MESSAGE(Seated(match).settled.at(1).contains(31), "[sv-settle-kept]");
    REQUIRE_MESSAGE(session.FramesUntil([&] { return !session.Driver(0).outs.empty(); }, 30), "[sv-carried-out]");
    const PW::CarriedOut& out = session.Driver(0).outs.front();
    CHECK(out.request == 31);
    REQUIRE(out.refused.size() == 1);
    CHECK(out.refused[0].index == 2);
    const std::vector<PW::CarriedItem> expected = {{"nailer_v2", "primary", 5, 0}, {"nail_ammo", "pocket_2", 0, 30}};
    CHECK_MESSAGE(out.items == expected, "[sv-carried-out-order] the slots' order, the magazine and the stack");
    // The connection ends later: nothing more is removed, and the request is settled (a hand-in of it seats nothing).
    session.Frames(10);
    CHECK(PlayersOf(match, 1) == 0);
}

TEST_CASE("world: hand-in: a settled request handed in again gets its CarriedOut again and is not seated") {
    HandInSession session(2);
    session.Connect(0, 1);
    REQUIRE(session.FramesUntil([&] { return session.Connected(0); }));
    session.HandIn(0, 51);
    REQUIRE(session.FramesUntil([&] { return !session.Driver(0).receipts.empty(); }));
    session.Match().ResourceMut<EndRounds>()->users.push_back(1);
    REQUIRE(session.FramesUntil([&] { return !session.Driver(0).outs.empty(); }));
    const PW::CarriedOut first = session.Driver(0).outs.front();
    // The Client crashed before it wrote the settlement; started again, it hands the same request in.
    session.Close(0);
    session.Connect(1, 1);
    REQUIRE(session.FramesUntil([&] { return session.Connected(1); }));
    session.HandIn(1, 51);
    REQUIRE_MESSAGE(session.FramesUntil([&] { return !session.Driver(1).outs.empty(); }, 60), "[sv-settled-again]");
    const PW::CarriedOut again = session.Driver(1).outs.front();
    CHECK(again.request == 51);
    CHECK(again.items == first.items);
    session.Frames(30);
    CHECK_MESSAGE(PlayersOf(session.Match(), 1) == 0, "[sv-settled-not-seated]");
    CHECK(session.Driver(1).receipts.empty());
}

TEST_CASE("world: hand-in: without waitForHandIn a player is seated at once and the first hand-in becomes its entry, its list not used") {
    HandInSession session(1, [](PW::WorldOptions& options) { options.matchId = 3; });
    session.Connect(0, 1);
    REQUIRE(session.FramesUntil([&] { return PlayersOf(session.Match(), 1) == 1; }));
    const std::size_t items = Items(session.Match());
    session.HandIn(0, 61, {{"nail_ammo", "pocket_1", 0, 60}});
    REQUIRE(session.FramesUntil([&] { return !session.Driver(0).receipts.empty(); }, 60));
    CHECK_MESSAGE(!session.Driver(0).receipts.front().intact, "[sv-no-wait-entry] the player was not made from that list");
    CHECK(Items(session.Match()) == items);
    CHECK(Seated(session.Match()).entries.at(1).request == 61);
}
