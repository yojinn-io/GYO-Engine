// The hand-in at the Match (save-loadout declaration 6.3, 6.5, 17.3) and the seat it keeps (17.2, 17.6;
// disconnect-keep-seat declaration 4.2-4.5, 4.9, 4.11): a Match that seats a connection once its hand-in came, Clients
// that are bare client Worlds whose hand-ins (and leaves) the test writes and whose replies it keeps, over memory links.

#include "CarriedTestSupport.hpp"
#include "WorldTestSupport.hpp"

#include "object_fps_pvp/match/AdmissionRefusal.hpp"
#include "object_fps_pvp/sim/GroundDirection.hpp"
#include "object_fps_pvp/world/CarriedWire.hpp"
#include "object_fps_pvp/world/ItemRequests.hpp"
#include "object_fps_pvp/world/Monsters.hpp"
#include "object_fps_pvp/world/RoundEnd.hpp"
#include "object_fps_pvp/world/Search.hpp"

#include <algorithm>
#include <chrono>
#include <optional>
#include <random>
#include <set>

namespace {

using namespace object_fps_pvp::test;

// A test Client's hand-ins and leaves to send (written once each) and the Match's replies it got.
struct HandInDriver final {
    static constexpr bool kInSummary = false;
    std::vector<PW::HandInCarried> send;
    int leave = 0;
    std::vector<PW::CarriedReceived> receipts;
    std::vector<PW::CarriedOut> outs;
    int left = 0;
};

K::SystemResult DriveHandIns(K::ResMut<HandInDriver> driver, K::MessageWriter<PW::HandInCarried> writer, K::MessageWriter<PW::LeaveMatch> leaves,
                             K::MessageReader<PW::CarriedReceived> receipts, K::MessageReader<PW::CarriedOut> outs,
                             K::MessageReader<PW::LeftMatch> lefts) {
    if (!driver.Read().send.empty()) {
        for (const PW::HandInCarried& message : driver.Read().send) writer.Send(message);
        driver->send.clear();
    }
    if (driver.Read().leave > 0) {
        for (int i = 0; i < driver.Read().leave; ++i) leaves.Send(PW::LeaveMatch{});
        driver->leave = 0;
    }
    for (const PW::CarriedReceived* receipt : receipts.Read()) driver->receipts.push_back(*receipt);
    for (const PW::CarriedOut* out : outs.Read()) driver->outs.push_back(*out);
    for ([[maybe_unused]] const PW::LeftMatch* reply : lefts.Read()) ++driver->left;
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

// A Match (HandInMatch unless told) and test Clients on the endpoints, one frame each a step. Every end plays content
// whose seat rules hold a seat for holdSeconds (the tests' own value; 30 s unless told; nullopt: until the game ends),
// or the content given.
struct HandInSession {
    std::shared_ptr<N::NetTime> clock = std::make_shared<N::NetTime>(0);
    std::vector<std::pair<N::MemoryLink, N::MemoryLink>> links;
    std::shared_ptr<PW::Seats> seats = std::make_shared<PW::Seats>(4);
    std::shared_ptr<const PW::GameContent> content;
    std::unique_ptr<O::Product> match;
    std::vector<std::unique_ptr<O::Product>> clients;

    explicit HandInSession(const int endpoints, const std::function<void(PW::WorldOptions&)>& adjust = HandInMatch(),
                           const std::optional<double> holdSeconds = 30.0)
        : HandInSession(endpoints, HoldContent(holdSeconds), adjust) {}
    HandInSession(const int endpoints, std::shared_ptr<const PW::GameContent> given, const std::function<void(PW::WorldOptions&)>& adjust = HandInMatch())
        : content(std::move(given)) {
        std::vector<N::MemoryLink> serverEnds;
        for (int i = 0; i < endpoints; ++i) {
            N::MemoryLinkSettings settings;
            settings.seed = static_cast<std::uint64_t>(80 + i);
            links.push_back(N::MemoryLink::Pair(settings));
            serverEnds.push_back(links.back().first);
        }
        match = BuildMatch(content, std::make_shared<HubLink>(serverEnds), seats, [c = clock] { return *c; }, 0, {}, 60, 0, {}, {}, adjust);
        clients.resize(static_cast<std::size_t>(endpoints));
    }
    HandInSession(const HandInSession&) = delete;
    HandInSession& operator=(const HandInSession&) = delete;
    virtual ~HandInSession() = default;
    // The Client is built on the Match's stage (a Client World joins the Match World of its own leg).
    virtual void Connect(const std::size_t endpoint, const std::uint64_t user) {
        const std::optional<std::size_t> stage = content->FindStage(Match().Resource<PW::ThisLeg>()->leg.stageId);
        REQUIRE(stage.has_value());
        clients[endpoint] = BuildClient(content, std::make_shared<N::MemoryLink>(links[endpoint].second), user, [c = clock] { return *c; },
                                        0, 0, AddDriver, *stage);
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
    // What the programs do between two frames.
    virtual void BetweenFrames() {}
    void Frame() {
        REQUIRE(static_cast<bool>(match->RunFrame()));
        for (auto& client : clients) {
            if (client) REQUIRE(static_cast<bool>(client->RunFrame()));
        }
        BetweenFrames();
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
    // The items players hold (not those a scene places on the ground).
    for (const K::EntityId id : world.Entities()) count += world.Get<PW::ItemIn>(id) != nullptr ? 1 : 0;
    return count;
}

const PW::SeatedPlayers& Seated(K::World& world) { return *world.Resource<PW::SeatedPlayers>(); }

// The list with an entry the Match refuses (a last entry: a Nailer in the backpack's slot).
std::vector<PW::CarriedItem> LoadoutWithRefusal() {
    std::vector<PW::CarriedItem> list = PlayerLoadout();
    list.push_back({"nailer_v2", "backpack", 12, 0});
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
    PW::CarriedOut failed{77, 6, {}, {}, PW::RoundResult::Failed};
    bytes.clear();
    N::NetWriter failedWriter(bytes);
    PW::CarriedOutCodec().encode(failedWriter, failed);
    N::NetReader failedReader(bytes);
    REQUIRE(PW::CarriedOutCodec().decode(failedReader, outBack));
    CHECK_MESSAGE(outBack.result == PW::RoundResult::Failed, "[pvp-extract-wire] how the round ended");
    // The result is followed by the report (its cause, two numbers of four bytes and an empty list's count) and the World's
    // four bytes, and whether it is in the record and the player goes on.
    const std::size_t cause = bytes.size() - 17;
    std::vector<std::byte> unknown = bytes;
    unknown[cause - 1] = std::byte{2};
    N::NetReader unknownReader(unknown);
    CHECK_MESSAGE(!PW::CarriedOutCodec().decode(unknownReader, outBack), "[pvp-extract-wire] a result it does not know");
    unknown = bytes;
    unknown[cause] = std::byte{3};
    N::NetReader causeReader(unknown);
    CHECK_MESSAGE(!PW::CarriedOutCodec().decode(causeReader, outBack), "[pvp-result-wire] a cause it does not know");
    failed.report = {PW::RoundCause::Died, 136, 2, PlayerLoadout()};
    bytes.clear();
    N::NetWriter reportWriter(bytes);
    PW::CarriedOutCodec().encode(reportWriter, failed);
    N::NetReader reportReader(bytes);
    REQUIRE(PW::CarriedOutCodec().decode(reportReader, outBack));
    CHECK_MESSAGE(outBack.report == failed.report, "[pvp-result-wire] the report as it was written");

    bytes.clear();
    N::NetWriter longWriter(bytes);
    PW::HandInCarriedCodec().encode(longWriter, PW::HandInCarried{1, {{std::string(65, 'x'), "primary", 0, 0}}});
    N::NetReader longReader(bytes);
    CHECK_MESSAGE(!PW::HandInCarriedCodec().decode(longReader, back), "[sv-wire-id-limit]");
}

namespace {

using object_fps_pvp::test::Entry;

// A chain of containers depth levels deep (the top 1), a stack of nails at the bottom.
std::vector<PW::CarriedItem> Chain(const std::uint32_t depth) {
    std::vector<PW::CarriedItem> list = {Entry("nail_ammo", "pack_1", 0, 1)};
    for (std::uint32_t level = 1; level < depth; ++level) list = {Entry("pack_basic", "pack_1", 0, 0, std::move(list))};
    return list;
}

// HandInCarried's bytes written by hand: a backpack holding inside items, each written in full (what the codec cannot
// be made to write past its cut).
std::vector<std::byte> BackpackHandIn(const std::uint16_t inside) {
    std::vector<std::byte> bytes;
    N::NetWriter writer(bytes);
    const auto item = [&](const std::string_view id, const std::string_view slot, const std::uint16_t holds) {
        for (const std::string_view text : {id, slot}) {
            writer.Value(static_cast<std::uint16_t>(text.size()));
            writer.Bytes(std::as_bytes(std::span(text.data(), text.size())));
        }
        writer.Value(std::uint32_t{0});
        writer.Value(std::uint32_t{1});
        writer.Value(holds);
    };
    writer.Value(std::uint64_t{1});
    writer.Value(std::uint16_t{1});
    item("pack_basic", "backpack", inside);
    for (std::uint16_t i = 0; i < inside; ++i) item("n", "p", 0);
    return bytes;
}

} // namespace

TEST_CASE("world: hand-in: the codecs carry a tree: what is inside each item, at most 8 deep and 65535 items in all") {
    const PW::HandInCarried handIn{3, {Entry("nailer_v2", "primary", 12, 0),
                                       Entry("pack_basic", "backpack", 0, 0, {Entry("nail_ammo", "pack_2", 0, 30), Entry("pack_basic", "pack_1", 0, 0, {Entry("nail_ammo", "pack_1", 0, 1)})}),
                                       Entry("nail_ammo", "pocket_1", 0, 60)}};
    PW::HandInCarried back;
    CHECK_MESSAGE((RoundTrip(PW::HandInCarriedCodec(), handIn, back) && back == handIn), "[pvp-i4d-wire-tree]");
    PW::CarriedOut out{77, 5, {{3, "no item has this id"}}, handIn.items};
    out.world = 7;
    SUBCASE("in the record") { out.counted = true; }
    SUBCASE("goes on") { out.goesOn = true; }
    PW::CarriedOut outBack;
    REQUIRE(RoundTrip(PW::CarriedOutCodec(), out, outBack));
    outBack.peer = out.peer;
    CHECK_MESSAGE(outBack == out, "[pvp-i4d-wire-tree] CarriedOut");
    CHECK_MESSAGE(PW::HandInCarriedCodec().version == 2U, "[pvp-i4d-wire-version] the encoding changed");
    CHECK_MESSAGE(PW::CarriedOutCodec().version == 5U, "[pvp-i4d-wire-version] 5: the World it was settled in, whether that is in the record, and whether its player goes on");
    CHECK_MESSAGE(PW::CarriedReceivedCodec().version == 1U, "[pvp-i4d-wire-version] the receipt's encoding did not");
    // 8 deep reads; 9 does not (the tree, not the message, is broken).
    REQUIRE(object_fps_pvp::test::Depth(Chain(8)) == 8U);
    CHECK_MESSAGE(RoundTrip(PW::HandInCarriedCodec(), PW::HandInCarried{1, Chain(8)}, back), "[pvp-i4d-wire-no-depth] 8 deep");
    CHECK(back.items == Chain(8));
    CHECK_MESSAGE(!RoundTrip(PW::HandInCarriedCodec(), PW::HandInCarried{1, Chain(9)}, back), "[pvp-i4d-wire-no-depth] 9 deep does not read");
    CHECK_MESSAGE(!RoundTrip(PW::CarriedOutCodec(), PW::CarriedOut{0, 1, {}, Chain(9)}, outBack), "[pvp-i4d-wire-no-depth] CarriedOut");
    // Written: the first 65535 items in pre-order (the rest cut); read: no more than that in all, whatever the levels.
    // A full backpack and an item after it: the cut takes the backpack's last item, and the item after it whole.
    PW::CarriedItem full = Entry("pack_basic", "backpack", 0, 0);
    full.contents.assign(65535, Entry("nail_ammo", "pack_1", 0, 1));
    const std::vector<PW::CarriedItem> over = {full, Entry("nailer_v2", "primary", 12, 0)};
    REQUIRE(PW::CarriedCount(over) == 65537U);
    REQUIRE_MESSAGE(RoundTrip(PW::HandInCarriedCodec(), PW::HandInCarried{1, over}, back), "[pvp-i4d-wire-count] the cut tree reads");
    CHECK_MESSAGE(PW::CarriedCount(back.items) == 65535U, "[pvp-i4d-wire-count] 65535 written");
    REQUIRE_MESSAGE(back.items.size() == 1U, "[pvp-i4d-wire-count] the item after the full backpack is cut");
    CHECK(back.items.front().contents.size() == 65534U);
    // A whole message of a backpack and 65535 items inside, each in full: only the count refuses it; one fewer inside
    // reads to its end.
    std::vector<std::byte> bytes = BackpackHandIn(65535);
    N::NetReader reader(bytes);
    CHECK_MESSAGE(!PW::HandInCarriedCodec().decode(reader, back), "[pvp-i4d-wire-count] more than 65535 in all does not read");
    bytes = BackpackHandIn(65534);
    N::NetReader fewer(bytes);
    CHECK_MESSAGE((PW::HandInCarriedCodec().decode(fewer, back) && fewer.Remaining() == 0), "[pvp-i4d-wire-count] 65535 in all reads");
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
    CHECK(PW::ItemInSlot(match, player, 7) == 0);
    CHECK_MESSAGE(Seated(match).pending.empty(), "[sv-list-taken] the list is taken out once used");
    CHECK(Seated(match).waiting.empty());
    REQUIRE(session.FramesUntil([&] { return !session.Driver(0).receipts.empty(); }, 30));
    const PW::CarriedReceived& receipt = session.Driver(0).receipts.front();
    CHECK(receipt.request == 41);
    CHECK_MESSAGE(receipt.intact, "[sv-receipt-intact]");
    REQUIRE(receipt.refused.size() == 1);
    CHECK_MESSAGE(receipt.refused[0].index == 5, "[sv-receipt-refused] the refused entry by its place in the list");
    CHECK(receipt.refused[0].reason == "the item does not go in a slot of kind 'backpack'");
    CHECK_MESSAGE(session.FramesUntil([&] { return PW::OwnPlayer(session.Client(0)) == player; }, 60), "the Client controls the player made from its list");
}

TEST_CASE("world: training: on a stage that takes nothing a connection is seated at once, empty-handed, and a hand-in is not taken") {
    const auto training = ShippedContent()->FindStage("training");
    REQUIRE(training.has_value());
    // As the Match program: no list given; the stage takes none from the Clients.
    HandInSession session(1, [stage = *training](PW::WorldOptions& options) {
        options.stage = stage;
        options.matchId = 3;
    });
    session.Connect(0, 1);
    REQUIRE(session.FramesUntil([&] { return session.Connected(0); }));
    REQUIRE_MESSAGE(session.FramesUntil([&] { return PlayersOf(session.Match(), 1) == 1; }, 90), "[pvp-train-match-seats] seated without a hand-in");
    CHECK_MESSAGE(!Seated(session.Match()).waitForHandIn, "[pvp-train-match-seats] the stage takes nothing");
    CHECK(Seated(session.Match()).waiting.empty());
    CHECK_MESSAGE(Items(session.Match()) == 0, "[pvp-train-match-seats] empty-handed");
    // A hand-in sent anyway: no entry, no receipt, nothing made.
    session.HandIn(0, 61, {{"nail_ammo", "pocket_1", 0, 60}});
    session.Frames(60);
    CHECK_MESSAGE(session.Driver(0).receipts.empty(), "[pvp-train-hand-in-not-taken] no receipt");
    CHECK_MESSAGE(Seated(session.Match()).entries.empty(), "[pvp-train-hand-in-not-taken] no entry");
    CHECK_MESSAGE(Seated(session.Match()).pending.empty(), "[pvp-train-hand-in-not-taken] nothing kept");
    CHECK(Items(session.Match()) == 0);
}

TEST_CASE("world: hand-in: a hand-in is kept for the Peer that sent it: of two waiting connections of one user, the sender is seated") {
    HandInSession session(2);
    // A user id no entity of the Match has: a hand-in kept by the user would be found by no waiting Peer.
    const std::uint64_t user = 0x5eed0001ULL;
    session.Connect(0, user);
    REQUIRE(session.FramesUntil([&] { return session.Connected(0); }));
    session.Connect(1, user);
    REQUIRE(session.FramesUntil([&] { return session.Connected(1); }));
    session.Frames(5);
    REQUIRE(Seated(session.Match()).waiting.size() == 2);
    session.HandIn(1, 71);
    REQUIRE_MESSAGE(session.FramesUntil([&] { return !session.Driver(1).receipts.empty(); }, 60), "[sv-hand-in-by-peer] the sender is seated");
    CHECK_MESSAGE(session.Driver(0).receipts.empty(), "[sv-hand-in-by-peer] not the other connection");
    CHECK(PlayersOf(session.Match(), user) == 1);
    CHECK_MESSAGE(Seated(session.Match()).waiting.size() == 1, "[sv-hand-in-by-peer] the other one still waits");
    CHECK(session.FramesUntil([&] { return PW::OwnPlayer(session.Client(1)) == PlayerOf(session.Match(), user); }, 60));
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

TEST_CASE("world: hand-in: a player gone with its connection (its seat's hold over) is not made again from its list: its user is refused") {
    HandInSession session(1, HandInMatch(), 0.25);
    session.Connect(0, 1);
    REQUIRE(session.FramesUntil([&] { return session.Connected(0); }));
    session.HandIn(0, 21);
    REQUIRE(session.FramesUntil([&] { return !session.Driver(0).receipts.empty(); }));
    session.Close(0);
    REQUIRE(session.FramesUntil([&] { return PlayersOf(session.Match(), 1) == 0; }, 60));
    CHECK_MESSAGE(OrphanItems(session.Match()).empty(), "[ks-items-orphaned] the hold ran out: the items went with the player");
    session.Connect(0, 1);
    CHECK_FALSE_MESSAGE(session.FramesUntil([&] { return session.Connected(0); }, 120), "[ks-left-refused] the admission refuses a user who left");
    CHECK_MESSAGE(PlayersOf(session.Match(), 1) == 0, "[sv-list-used-once] no player from the used list");
    CHECK(session.Driver(0).receipts.empty());
    CHECK(session.seats->Taken() == 0);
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

// ---- The seat kept (save-loadout declaration 17.2, 17.6; disconnect-keep-seat declaration 4.2-4.5, 4.9, 4.11)

namespace {

// A connection of the user, seated from its hand-in of request: its player.
K::EntityId SeatUser(HandInSession& session, const std::size_t endpoint, const std::uint64_t user, const std::uint64_t request,
                     std::vector<PW::CarriedItem> items = PlayerLoadout()) {
    session.Connect(endpoint, user);
    REQUIRE(session.FramesUntil([&] { return session.Connected(endpoint); }));
    session.HandIn(endpoint, request, std::move(items));
    REQUIRE(session.FramesUntil([&] { return !session.Driver(endpoint).receipts.empty(); }));
    const K::EntityId player = PlayerOf(session.Match(), user);
    REQUIRE(player != 0);
    return player;
}

// The Peer of the Match a user's (only) connection is.
K::EntityId PeerOf(K::World& match, const std::uint64_t user) {
    for (const K::EntityId id : match.Entities()) {
        const N::Peer* peer = match.Get<N::Peer>(id);
        if (peer != nullptr && peer->userId == user) return id;
    }
    return 0;
}

// Writes a LeaveMatch at the Match as if the user's connection sent it (not over the network).
void Leave(K::World& match, const std::uint64_t user) {
    const K::EntityId peer = PeerOf(match, user);
    REQUIRE(peer != 0);
    match.ResourceMut<Leaves>()->sent.push_back(N::FromPeer<PW::LeaveMatch>{peer, user, {}});
}

bool Vacant(K::World& match, const std::uint64_t user) { return Seated(match).vacant.contains(user); }

bool Same(const Math::Vec3& a, const Math::Vec3& b) { return a.x == b.x && a.y == b.y && a.z == b.z; }

// The content of HandInSession with the field's death rules leaving the items on a corpse (a stage that takes the
// carried items and leaves a corpse: an author's choice the shipped data do not make).
std::shared_ptr<const PW::GameContent> FieldLeavesCorpses() {
    auto content = std::make_shared<PW::GameContent>(*HoldContent(30.0));
    content->rules.stages[Field()].layer.tables.death.onDeath = object_fps_pvp::sim::ItemsOnDeath::Corpse;
    return content;
}

// What a holder holds itself.
std::set<K::EntityId> HeldSet(K::World& world, const K::EntityId holder) {
    std::set<K::EntityId> items;
    if (const PW::HeldItems* list = world.Get<PW::HeldItems>(holder)) items.insert(list->begin(), list->end());
    return items;
}

} // namespace

TEST_CASE("world: keep seat: the seats count a held seat with the connections; a user who left is refused") {
    PW::Seats seats(2);
    CHECK(!seats.Take(1));
    seats.Release(1);
    CHECK(seats.Taken() == 0);
    CHECK(!seats.Take(1));
    seats.Hold(1);
    seats.Release(1);
    CHECK_MESSAGE(seats.Taken() == 1, "[ks-seat-released-on-disconnect] a held seat stays taken");
    CHECK(!seats.Take(2));
    CHECK_MESSAGE(seats.Take(3) == object_fps_pvp::match::AdmissionRefusal::MatchFull, "a held seat counts against the capacity");
    CHECK_MESSAGE(!seats.Take(1), "the user of a held seat is let in");
    seats.Unhold(1);
    CHECK(seats.Taken() == 2);
    seats.Release(1);
    seats.Leave(1);
    CHECK(seats.Left(1));
    CHECK_MESSAGE(seats.Take(1) == object_fps_pvp::match::AdmissionRefusal::LeftMatch, "[ks-left-admitted]");
    CHECK(seats.Taken() == 1);
}

TEST_CASE("world: keep seat: a connection that ends leaves its player in a vacant seat: there, its input cleared, its seat held, standing still") {
    const auto content = HoldContent(30.0);
    Session session(1, 4, 0, content, {}, 60, std::nullopt, content);
    PW::PlayerInput forward;
    forward.forward = 1.0F;
    forward.present = 1;
    session.Frames(90, {forward});
    K::World& match = session.Match();
    const K::EntityId player = PlayerOf(match, 1);
    REQUIRE(player != 0);
    REQUIRE(!(*match.Get<PW::PlayerInput>(player) == PW::PlayerInput{}));
    const std::size_t items = Items(match);
    REQUIRE(items > 0);
    session.clients[0]->Buffer().Find<N::NetService>()->Close();
    for (int i = 0; i < 60 && !Vacant(match, 1); ++i) session.Frame();
    REQUIRE_MESSAGE(Vacant(match, 1), "[ks-hold-ignored] the player waits in a vacant seat");
    CHECK_MESSAGE(match.Alive(player), "[ks-hold-ignored] the player is not removed");
    CHECK(Seated(match).vacant.at(1).player == player);
    CHECK_MESSAGE(*match.Get<PW::PlayerInput>(player) == PW::PlayerInput{}, "[ks-input-kept] nobody controls it: its input is cleared");
    CHECK_MESSAGE(session.seats->Taken() == 1, "[ks-seat-released-on-disconnect] its seat is held");
    CHECK(Items(match) == items);
    const Math::Vec3 feet = match.Get<PW::PlayerBody>(player)->feet;
    session.Frames(30);
    CHECK_MESSAGE(Same(match.Get<PW::PlayerBody>(player)->feet, feet), "[ks-input-kept] it stands still");
    CHECK(OrphanItems(match).empty());
}

TEST_CASE("world: keep seat: within the hold the user's new connection takes the player over only once its hand-in names the entry") {
    HandInSession session(1);
    const K::EntityId player = SeatUser(session, 0, 1, 101, LoadoutWithRefusal());
    const PW::CarriedReceived original = session.Driver(0).receipts.front();
    K::World& match = session.Match();
    const std::size_t items = Items(match);
    session.Close(0);
    REQUIRE(session.FramesUntil([&] { return Vacant(match, 1); }, 60));
    CHECK(session.seats->Taken() == 1);
    const Math::Vec3 feet = match.Get<PW::PlayerBody>(player)->feet;
    session.Connect(0, 1);
    REQUIRE(session.FramesUntil([&] { return session.Connected(0); }));
    session.Frames(10);
    CHECK_MESSAGE(Vacant(match, 1), "[ks-takeover-unconfirmed] nothing taken over before the hand-in");
    CHECK_MESSAGE(Seated(match).byPeer.empty(), "[ks-takeover-unconfirmed] the new connection controls nothing yet");
    CHECK(Seated(match).waiting.size() == 1);
    session.HandIn(0, 101, LoadoutWithRefusal());
    REQUIRE_MESSAGE(session.FramesUntil([&] { return !session.Driver(0).receipts.empty(); }, 60), "[ks-vacant-not-taken-over]");
    const PW::CarriedReceived receipt = session.Driver(0).receipts.front();
    CHECK_MESSAGE(receipt.intact, "[ks-vacant-not-taken-over] the original receipt");
    CHECK(receipt.request == original.request);
    CHECK(receipt.refused == original.refused);
    CHECK_MESSAGE(PlayerOf(match, 1) == player, "[ks-vacant-not-taken-over] the same player");
    // The takeover itself: the new connection is seated on the player, and its input goes there (net's PeerControls,
    // what ApplyInput reads).
    const std::map<K::EntityId, K::EntityId>& byPeer = Seated(match).byPeer;
    REQUIRE_MESSAGE(byPeer.size() == 1, "[ks-vacant-not-taken-over] the new connection is seated");
    CHECK_MESSAGE(byPeer.begin()->second == player, "[ks-vacant-not-taken-over] on the player");
    const auto* controls = match.Get<N::PeerControls>(byPeer.begin()->first);
    CHECK_MESSAGE((controls != nullptr && controls->entity == player), "[ks-vacant-not-taken-over] its input goes to the player");
    CHECK(PlayersOf(match, 1) == 1);
    CHECK_MESSAGE(Items(match) == items, "[ks-vacant-not-taken-over] its items, nothing more made");
    CHECK(OrphanItems(match).empty());
    CHECK(!Vacant(match, 1));
    CHECK(Same(match.Get<PW::PlayerBody>(player)->feet, feet));
    CHECK_MESSAGE(session.seats->Taken() == 1, "[ks-hold-not-released-on-takeover]");
    CHECK_MESSAGE(session.FramesUntil([&] { return PW::OwnPlayer(session.Client(0)) == player; }, 60),
                  "[ks-vacant-not-taken-over] the new connection controls it");
}

TEST_CASE("world: keep seat: a newer handshake from the same endpoint waits for its hand-in too; the player taken over in its frame") {
    HandInSession session(1);
    const K::EntityId player = SeatUser(session, 0, 1, 111);
    K::World& match = session.Match();
    // The Client is gone without a word; a new one on the same endpoint: the server ends the older connection and
    // accepts the newer one in one frame.
    auto stale = std::move(session.clients[0]);
    session.Connect(0, 1);
    REQUIRE(session.FramesUntil([&] { return session.Connected(0); }));
    session.Frames(5);
    CHECK_MESSAGE(Vacant(match, 1), "[ks-takeover-unconfirmed] the player waits in its vacant seat for the hand-in");
    CHECK(Seated(match).byPeer.empty());
    session.HandIn(0, 111);
    REQUIRE(session.FramesUntil([&] { return !session.Driver(0).receipts.empty(); }, 60));
    CHECK(session.Driver(0).receipts.front().intact);
    CHECK(PlayerOf(match, 1) == player);
    CHECK(PlayersOf(match, 1) == 1);
    CHECK(!Vacant(match, 1));
    CHECK(session.seats->Taken() == 1);
}

TEST_CASE("world: keep seat: a new connection that hands in another request refused to come back: on the field it dies with its items, the connection is refused") {
    HandInSession session(1);
    const K::EntityId player = SeatUser(session, 0, 1, 121);
    K::World& match = session.Match();
    session.Close(0);
    REQUIRE(session.FramesUntil([&] { return Vacant(match, 1); }, 60));
    session.Connect(0, 1);
    REQUIRE(session.FramesUntil([&] { return session.Connected(0); }));
    session.HandIn(0, 122);
    REQUIRE_MESSAGE(session.FramesUntil([&] { return !session.Connected(0); }, 120), "[ks-abandoned-kept] the connection is closed");
    CHECK_MESSAGE(!match.Alive(player), "[ks-abandoned-kept] the player departs");
    CHECK(PlayersOf(match, 1) == 0);
    CHECK_MESSAGE(OrphanItems(match).empty(), "[ks-abandoned-kept] its items with it");
    CHECK(Items(match) == 0);
    CHECK(!Vacant(match, 1));
    CHECK(session.Driver(0).receipts.empty());
    CHECK(session.seats->Left(1));
    CHECK_MESSAGE(session.FramesUntil([&] { return session.seats->Taken() == 0; }, 60), "every path gives the seat back");
    session.Connect(0, 1);
    CHECK_FALSE_MESSAGE(session.FramesUntil([&] { return session.Connected(0); }, 120), "[ks-left-admitted]");
}

TEST_CASE("world: keep seat: refusing to come back where the death rules leave a corpse: the player leaves one under it with what it held") {
    HandInSession session(1, FieldLeavesCorpses());
    const K::EntityId player = SeatUser(session, 0, 1, 141);
    K::World& match = session.Match();
    const std::set<K::EntityId> held = HeldSet(match, player);
    REQUIRE_FALSE(held.empty());
    session.Close(0);
    REQUIRE(session.FramesUntil([&] { return Vacant(match, 1); }, 60));
    const PW::PlayerBody body = *match.Get<PW::PlayerBody>(player);
    session.Connect(0, 1);
    REQUIRE(session.FramesUntil([&] { return session.Connected(0); }));
    session.HandIn(0, 142);
    REQUIRE_MESSAGE(session.FramesUntil([&] { return !session.Connected(0); }, 120), "[pvp-i4death-refuse] the connection is closed");
    CHECK_MESSAGE(!match.Alive(player), "[pvp-i4death-refuse] the player is gone");
    const std::vector<K::EntityId> corpses = match.Keys<PW::Corpse>();
    REQUIRE_MESSAGE(corpses.size() == 1, "[pvp-i4death-refuse] it leaves a corpse, as a death does");
    const PW::Corpse& corpse = *match.Get<PW::Corpse>(corpses.front());
    CHECK(corpse.user == 1U);
    CHECK_MESSAGE((corpse.at.x == body.feet.x && corpse.at.z == body.feet.z && corpse.yaw == body.yaw), "[pvp-i4death-refuse] under its feet");
    CHECK_MESSAGE(HeldSet(match, corpses.front()) == held, "[pvp-i4death-refuse] with what it held");
    CHECK(OrphanItems(match).empty());
    CHECK(!Vacant(match, 1));
    CHECK(session.Driver(0).receipts.empty());
    CHECK_MESSAGE(session.seats->Left(1), "[pvp-i4death-refuse] its user has left the match");
    session.Connect(0, 1);
    CHECK_FALSE_MESSAGE(session.FramesUntil([&] { return session.Connected(0); }, 120), "[pvp-i4death-refuse] and is refused: nothing made again");
    CHECK(PlayersOf(match, 1) == 0);
}

TEST_CASE("world: keep seat: a new connection whose hand-in does not come is closed; the player stays in its vacant seat") {
    HandInSession session(1, HandInMatch(1.0));
    const K::EntityId player = SeatUser(session, 0, 1, 131);
    K::World& match = session.Match();
    session.Close(0);
    REQUIRE(session.FramesUntil([&] { return Vacant(match, 1); }, 60));
    session.Connect(0, 1);
    REQUIRE(session.FramesUntil([&] { return session.Connected(0); }));
    REQUIRE(session.FramesUntil([&] { return !session.Connected(0); }, 64 * 3));
    session.Frames(5);
    CHECK(match.Alive(player));
    CHECK(Vacant(match, 1));
    CHECK(session.seats->Taken() == 1);
}

TEST_CASE("world: keep seat: a player killed in its vacant seat respawns by the death rules and is taken over where it stands") {
    HandInSession session(1);
    const K::EntityId player = SeatUser(session, 0, 1, 141);
    K::World& match = session.Match();
    const std::size_t items = Items(match);
    session.Close(0);
    REQUIRE(session.FramesUntil([&] { return Vacant(match, 1); }, 60));
    const std::uint64_t diedAt = TickOf(match);
    match.GetMut<PW::PlayerCombat>(player)->life = object_fps_pvp::sim::LifeState::Dead;
    match.GetMut<PW::PlayerCombat>(player)->respawnTick = diedAt + 8;
    REQUIRE_MESSAGE(session.FramesUntil([&] { return match.Get<PW::PlayerCombat>(player)->life == object_fps_pvp::sim::LifeState::Alive; }, 60), "respawned");
    const PW::PlayerCombat respawned = *match.Get<PW::PlayerCombat>(player);
    CHECK(respawned.lifeTick > diedAt);
    const Math::Vec3 feet = match.Get<PW::PlayerBody>(player)->feet;
    session.Connect(0, 1);
    REQUIRE(session.FramesUntil([&] { return session.Connected(0); }));
    session.HandIn(0, 141);
    REQUIRE(session.FramesUntil([&] { return !session.Driver(0).receipts.empty(); }, 60));
    CHECK(PlayerOf(match, 1) == player);
    CHECK(match.Get<PW::PlayerCombat>(player)->lifeTick == respawned.lifeTick);
    CHECK(Same(match.Get<PW::PlayerBody>(player)->feet, feet));
    CHECK(Items(match) == items);
}

// On the training ground the death rules leave a dead player's items on a corpse (inventory-i4-death declaration 4.2,
// 4.6): killed in its vacant seat too; its user's new connection takes the player over and is sent the corpse, never
// what is on it.
TEST_CASE("world: keep seat: on the training ground a player killed in its vacant seat leaves a corpse; taken over, nothing on it is sent") {
    const auto training = ShippedContent()->FindStage("training");
    REQUIRE(training.has_value());
    HandInSession session(1, [stage = *training](PW::WorldOptions& options) { options.stage = stage; });
    session.Connect(0, 1);
    REQUIRE(session.FramesUntil([&] { return PlayersOf(session.Match(), 1) == 1; }, 120));
    K::World& match = session.Match();
    const K::EntityId player = PlayerOf(match, 1);
    K::EntityId nextItem = 7'000'001;
    Equip(match, player, nextItem);
    const std::set<K::EntityId> held = HeldSet(match, player);
    REQUIRE_FALSE(held.empty());
    REQUIRE(session.FramesUntil([&] {
        return std::all_of(held.begin(), held.end(), [&](const K::EntityId item) { return session.Client(0).Get<PW::Item>(item) != nullptr; });
    }, 120));
    session.Close(0);
    REQUIRE(session.FramesUntil([&] { return Vacant(match, 1); }, 60));
    match.GetMut<PW::PlayerBody>(player)->feet.y = match.Resource<PW::GameRules>()->arena.killHeight - 1.0F;
    session.Frames(2);
    REQUIRE(match.Get<PW::PlayerCombat>(player)->life == object_fps_pvp::sim::LifeState::Dead);
    const std::vector<K::EntityId> corpses = match.Keys<PW::Corpse>();
    REQUIRE_MESSAGE(corpses.size() == 1, "[pvp-i4death-vacant] the player in its vacant seat leaves a corpse");
    CHECK_MESSAGE(HeldSet(match, corpses.front()) == held, "[pvp-i4death-vacant] with what it held");
    session.Connect(0, 1);
    REQUIRE(session.FramesUntil([&] { return session.Connected(0) && PW::OwnPlayer(session.Client(0)) == player; }, 120));
    session.Frames(30);
    CHECK_MESSAGE(session.Client(0).Get<PW::Corpse>(corpses.front()) != nullptr, "[pvp-i4death-corpse-seen] the corpse is sent");
    for (const K::EntityId item : held) {
        CHECK_MESSAGE(session.Client(0).Get<PW::Item>(item) == nullptr, "[pvp-i4death-corpse-hidden] taken over, the corpse's item is not sent: " << item);
    }
}

TEST_CASE("world: keep seat: a seat held for hold_seconds is given up at that tick: its player departs, its user has left") {
    HandInSession session(1, HandInMatch(), 0.25);
    const K::EntityId player = SeatUser(session, 0, 1, 151);
    K::World& match = session.Match();
    session.Close(0);
    REQUIRE(session.FramesUntil([&] { return Vacant(match, 1); }, 60));
    const std::uint64_t since = Seated(match).vacant.at(1).sinceTick;
    const std::uint64_t limit = object_fps_pvp::sim::TicksFor(0.25, static_cast<std::uint64_t>(kStep));
    while (Vacant(match, 1) && TickOf(match) - since < limit + 4) session.Frame();
    REQUIRE_MESSAGE(!Vacant(match, 1), "[ks-never-expires]");
    CHECK_MESSAGE(TickOf(match) - since == limit, "[ks-expire-at-threshold] given up at since + TicksFor(hold_seconds), not later");
    session.Frame();
    CHECK(!match.Alive(player));
    CHECK_MESSAGE(OrphanItems(match).empty(), "[ks-items-orphaned]");
    CHECK(Items(match) == 0);
    CHECK(session.seats->Left(1));
    CHECK_MESSAGE(session.seats->Taken() == 0, "the hold given back");
}

TEST_CASE("world: keep seat: hold_seconds 0 keeps no seat: the player departs in the frame its connection ends") {
    HandInSession session(1, HandInMatch(), 0.0);
    const K::EntityId player = SeatUser(session, 0, 1, 161);
    K::World& match = session.Match();
    session.Close(0);
    REQUIRE(session.FramesUntil([&] { return !match.Alive(player); }, 60));
    CHECK(!Vacant(match, 1));
    CHECK(OrphanItems(match).empty());
    CHECK(session.seats->Taken() == 0);
    CHECK(session.seats->Left(1));
}

TEST_CASE("world: keep seat: seat rules without hold_seconds keep the seat until the game ends: its EndRound makes the player depart") {
    HandInSession session(1, HandInMatch(), std::nullopt);
    const K::EntityId player = SeatUser(session, 0, 1, 165);
    K::World& match = session.Match();
    session.Close(0);
    REQUIRE_MESSAGE(session.FramesUntil([&] { return Vacant(match, 1); }, 60), "[ks-hold-until-end] the connection's end leaves a vacant seat");
    session.Frames(64 * 10);
    CHECK_MESSAGE(Vacant(match, 1), "[ks-hold-until-end] no time gives the seat up");
    CHECK(match.Alive(player));
    CHECK(session.seats->Taken() == 1);
    CHECK_FALSE(session.seats->Left(1));
    match.ResourceMut<EndRounds>()->users.push_back(1);
    session.Frames(2);
    CHECK_MESSAGE(!match.Alive(player), "[ks-hold-until-end] away when its game ended: it departs (P5)");
    CHECK(OrphanItems(match).empty());
    CHECK(session.seats->Taken() == 0);
}

TEST_CASE("world: keep seat: every user away: their seats stay taken through the hold; taken over and away again, given back") {
    HandInSession session(2, HandInMatch(), 2.0);
    SeatUser(session, 0, 1, 171);
    SeatUser(session, 1, 2, 172);
    K::World& match = session.Match();
    session.Close(0);
    session.Close(1);
    REQUIRE(session.FramesUntil([&] { return Vacant(match, 1) && Vacant(match, 2); }, 60));
    session.Frames(20);
    CHECK_MESSAGE(session.seats->Taken() == 2, "[ks-seat-released-on-disconnect] nobody connected, the seats held");
    session.Connect(0, 1);
    session.Connect(1, 2);
    REQUIRE(session.FramesUntil([&] { return session.Connected(0) && session.Connected(1); }));
    session.HandIn(0, 171);
    session.HandIn(1, 172);
    REQUIRE(session.FramesUntil([&] { return !session.Driver(0).receipts.empty() && !session.Driver(1).receipts.empty(); }, 60));
    // User 1 goes away again (its seat held, then given up); user 2 leaves the match (LeaveMatch: the player departs,
    // no seat held) and its connection ends: the hold its takeover gave back is not counted again.
    session.Close(0);
    session.Driver(1).leave = 1;
    REQUIRE(session.FramesUntil([&] { return session.Driver(1).left > 0; }, 60));
    session.Close(1);
    session.Frames(5);
    CHECK(PlayerOf(match, 2) == 0);
    CHECK_MESSAGE(session.FramesUntil([&] { return session.seats->Taken() == 0; }, 64 * 5), "[ks-hold-not-released-on-takeover] every count back to 0");
    CHECK(OrphanItems(match).empty());
    CHECK(Items(match) == 0);
}

TEST_CASE("world: keep seat: EndRound for a player in its vacant seat: it departs, nothing is sent") {
    HandInSession session(1);
    const K::EntityId player = SeatUser(session, 0, 1, 181);
    K::World& match = session.Match();
    session.Close(0);
    REQUIRE(session.FramesUntil([&] { return Vacant(match, 1); }, 60));
    match.ResourceMut<EndRounds>()->users.push_back(1);
    session.Frame();
    session.Frame();
    CHECK_MESSAGE(!match.Alive(player), "[ks-settle-skips-vacant] away when its game ended: it departs");
    CHECK(!Vacant(match, 1));
    CHECK_MESSAGE(OrphanItems(match).empty(), "[ks-settle-skips-vacant]");
    CHECK_MESSAGE(!Seated(match).settled.contains(1), "nothing settled: no CarriedOut");
    CHECK(session.seats->Taken() == 0);
}

TEST_CASE("world: keep seat: a player that extracts in the very frame its connection ends is settled: its user comes back for what it took out") {
    std::optional<double> hold;
    SUBCASE("a seat kept until the game ends") {}
    SUBCASE("a seat not kept at all") { hold = 0.0; }
    HandInSession session(1, HandInMatch(), hold);
    const K::EntityId player = SeatUser(session, 0, 1, 182);
    K::World& match = session.Match();
    match.Insert(player, PW::RoundOver{PW::RoundResult::Extracted, TickOf(match)});
    session.Close(0);
    session.Frame();
    CHECK_MESSAGE(!match.Alive(player), "[pvp-extract-line-dropped] settled in that frame");
    CHECK(!Vacant(match, 1));
    CHECK(OrphanItems(match).empty());
    CHECK_MESSAGE(session.seats->Taken() == 0, "[pvp-extract-line-dropped] its seat is given back");
    session.Connect(0, 1);
    REQUIRE_MESSAGE(session.FramesUntil([&] { return session.Connected(0); }), "[pvp-extract-line-dropped] its user is let in again");
    session.HandIn(0, 182);
    REQUIRE_MESSAGE(session.FramesUntil([&] { return !session.Driver(0).outs.empty(); }, 60), "[pvp-extract-line-dropped] the settlement, sent again");
    CHECK_MESSAGE(session.Driver(0).outs.front().items == PlayerLoadout(), "[pvp-extract-line-dropped] what it took out");
    CHECK_MESSAGE(PlayerOf(match, 1) == 0, "[pvp-extract-line-dropped] nothing seated again");
}

TEST_CASE("world: keep seat: a player that extracts in the very frame its connection ends is settled for its own user only: the other plays on") {
    HandInSession session(2);
    const K::EntityId stays = SeatUser(session, 0, 1, 185);
    const K::EntityId goes = SeatUser(session, 1, 2, 186);
    K::World& match = session.Match();
    const K::EntityId peer = PeerOf(match, 1);
    REQUIRE(peer != 0);
    REQUIRE(Seated(match).byPeer.at(peer) == stays);
    match.Insert(goes, PW::RoundOver{PW::RoundResult::Extracted, TickOf(match)});
    session.Close(1);
    session.Frames(20);
    REQUIRE(!match.Alive(goes));
    const PW::CarriedOut& kept = Seated(match).settled.at(2).at(186);
    REQUIRE_MESSAGE(kept.result == PW::RoundResult::Extracted, "[pvp-extract-line-dropped-own] settled");
    // By its address too: a wrong one is not always a connection's, and what nobody received shows nothing.
    CHECK_MESSAGE(kept.peer == 0, "[pvp-extract-line-dropped-own] kept for its user, addressed to no connection");
    CHECK_MESSAGE(session.Driver(0).outs.empty(), "[pvp-extract-line-dropped-own] nobody else is told of the settlement");
    CHECK_MESSAGE(match.Alive(stays), "[pvp-extract-line-dropped-own]");
    REQUIRE_MESSAGE(Seated(match).byPeer.size() == 1U, "[pvp-extract-line-dropped-own] the other keeps its seat");
    CHECK_MESSAGE(Seated(match).byPeer.begin()->second == stays, "[pvp-extract-line-dropped-own]");
    const auto* controls = match.Get<N::PeerControls>(peer);
    REQUIRE_MESSAGE(controls != nullptr, "[pvp-extract-line-dropped-own] its connection still controls its player");
    CHECK_MESSAGE(controls->entity == stays, "[pvp-extract-line-dropped-own]");
}

TEST_CASE("world: hand-in: two Clients: each sees the other's gun in hand, not what is in the other's backpack nor its rounds") {
    HandInSession session(2);
    session.Connect(0, 1);
    session.Connect(1, 2);
    REQUIRE(session.FramesUntil([&] { return session.Connected(0) && session.Connected(1); }));
    session.HandIn(0, 1, {Entry("nailer_v2", "primary", 12, 0), Entry("pack_basic", "backpack", 0, 0, {Entry("nail_ammo", "pack_1", 0, 30)})});
    session.HandIn(1, 2, {});
    session.Frames(200);
    K::World& match = session.Match();
    const K::EntityId one = PlayerOf(match, 1);
    REQUIRE((one != 0 && PlayerOf(match, 2) != 0));
    const K::EntityId gun = PW::ItemInSlot(match, one, 1);
    const K::EntityId nails = PW::ItemInSlot(match, PW::ItemInSlot(match, one, 7), 1);
    REQUIRE((gun != 0 && nails != 0));
    CHECK_MESSAGE(PW::CarriedOf(session.Client(0), one) == PW::CarriedOf(match, one), "[pvp-wear-own] its own Client sees all of it");
    K::World& other = session.Client(1);
    REQUIRE(other.Get<PW::ActiveItem>(one) != nullptr);
    CHECK_MESSAGE(other.Get<PW::ActiveItem>(one)->slot == 1U, "[pvp-wear-seen] the weapon slot in hand");
    CHECK_MESSAGE(PW::ItemInSlot(other, one, 1) == gun, "[pvp-wear-seen] the gun");
    CHECK_MESSAGE(other.Get<PW::Item>(nails) == nullptr, "[pvp-wear-hidden] what is in the backpack");
    CHECK_MESSAGE(other.Get<PW::Magazine>(gun) == nullptr, "[pvp-wear-hidden] the rounds");
}

TEST_CASE("world: hand-in: one of two extracts and goes: the other plays on in its seat; the last one gone, no seat is taken") {
    HandInSession session(2);
    const K::EntityId one = SeatUser(session, 0, 1, 183);
    const K::EntityId two = SeatUser(session, 1, 2, 184);
    K::World& match = session.Match();
    match.Insert(one, PW::RoundOver{PW::RoundResult::Extracted, TickOf(match)});
    REQUIRE(session.FramesUntil([&] { return !session.Driver(0).outs.empty(); }, 30));
    session.Close(0);
    session.Frames(20);
    CHECK_MESSAGE(match.Alive(two), "[pvp-extract-other-plays]");
    CHECK_MESSAGE(Seated(match).byPeer.size() == 1U, "[pvp-extract-other-plays] its connection controls it");
    CHECK_MESSAGE(Seated(match).byPeer.begin()->second == two, "[pvp-extract-other-plays]");
    CHECK_MESSAGE(session.seats->Taken() == 1, "[pvp-extract-seats-back] the first one's seat is given back");
    match.Insert(two, PW::RoundOver{PW::RoundResult::Extracted, TickOf(match)});
    REQUIRE(session.FramesUntil([&] { return !session.Driver(1).outs.empty(); }, 30));
    session.Close(1);
    session.Frames(5);
    CHECK_MESSAGE(session.seats->Taken() == 0, "[pvp-extract-seats-back] the Match may end");
}

TEST_CASE("world: hand-in: a failed round is settled with nothing: what the player held stays as the death rules say, and the request is settled") {
    for (const bool corpses : {false, true}) {
        CAPTURE(corpses);
        HandInSession session(1, corpses ? FieldLeavesCorpses() : HoldContent(30.0));
        const K::EntityId player = SeatUser(session, 0, 1, 195);
        K::World& match = session.Match();
        const std::set<K::EntityId> held = HeldSet(match, player);
        REQUIRE(!held.empty());
        match.ResourceMut<EndRounds>()->failed.push_back(1);
        session.Frame();
        CHECK_MESSAGE(!match.Alive(player), "[pvp-extract-failed-settled] gone in that frame");
        CHECK(Seated(match).byPeer.empty());
        CHECK(Seated(match).leavingAsDead.empty());
        CHECK(OrphanItems(match).empty());
        const std::vector<K::EntityId> left = match.Keys<PW::Corpse>();
        REQUIRE_MESSAGE(left.size() == (corpses ? 1U : 0U), "[pvp-extract-failed-corpse]");
        if (corpses) CHECK_MESSAGE(HeldSet(match, left.front()) == held, "[pvp-extract-failed-corpse] all it held is there to be taken");
        if (!corpses) CHECK_MESSAGE(Items(match) == 0, "[pvp-extract-failed-corpse] kept on it: gone with it");
        REQUIRE(session.FramesUntil([&] { return !session.Driver(0).outs.empty(); }, 30));
        const PW::CarriedOut& out = session.Driver(0).outs.front();
        CHECK(out.request == 195);
        CHECK_MESSAGE(out.result == PW::RoundResult::Failed, "[pvp-extract-failed-settled]");
        CHECK_MESSAGE(out.items.empty(), "[pvp-extract-failed-empty] nothing is carried out");
        CHECK_MESSAGE(Seated(match).settled.at(1).at(195).result == PW::RoundResult::Failed, "[pvp-extract-failed-settled] kept for a hand-in of it");
    }
}

TEST_CASE("world: hand-in: the report of a death says what the player had as it died, whatever became of it; handed in again, the same report") {
    HandInSession session(2, FieldLeavesCorpses());
    const K::EntityId player = SeatUser(session, 0, 1, 197);
    K::World& match = session.Match();
    session.Frames(80);
    match.GetMut<PW::PlayerBody>(player)->feet.y = match.Resource<PW::GameRules>()->arena.killHeight - 1.0F;
    REQUIRE(session.FramesUntil([&] { return match.Get<PW::PlayerCombat>(player)->life == object_fps_pvp::sim::LifeState::Dead; }, 10));
    const std::uint64_t died = match.Get<PW::PlayerCombat>(player)->lifeTick;
    // A second and a half later nothing is on it any more: it is on its corpse, for who comes by.
    session.Frames(90);
    REQUIRE(match.Get<PW::PlayerCombat>(player)->life == object_fps_pvp::sim::LifeState::Dead);
    REQUIRE(HeldSet(match, player).empty());
    const std::uint64_t started = match.Resource<PW::MatchInfo>()->startTick;
    match.ResourceMut<EndRounds>()->failed.push_back(1);
    REQUIRE(session.FramesUntil([&] { return !session.Driver(0).outs.empty(); }, 30));
    const PW::RoundReport report = session.Driver(0).outs.front().report;
    CHECK_MESSAGE(report.cause == PW::RoundCause::Died, "[pvp-result-died]");
    CHECK_MESSAGE(report.lost == PlayerLoadout(), "[pvp-result-lost] what it had as it died");
    CHECK_MESSAGE(report.seconds == (died - started) / 64, "[pvp-result-died-time] until the death, not the wait after it: " << report.seconds);
    session.Close(0);
    session.Connect(1, 1);
    REQUIRE(session.FramesUntil([&] { return session.Connected(1); }));
    session.HandIn(1, 197);
    REQUIRE(session.FramesUntil([&] { return !session.Driver(1).outs.empty(); }, 60));
    CHECK_MESSAGE(session.Driver(1).outs.front().report == report, "[pvp-result-again]");
}

TEST_CASE("world: keep seat: a round that fails while its player is away: it leaves as dead, its items on a corpse, its user has left") {
    HandInSession session(1, FieldLeavesCorpses());
    const K::EntityId player = SeatUser(session, 0, 1, 196);
    K::World& match = session.Match();
    const std::set<K::EntityId> held = HeldSet(match, player);
    session.Close(0);
    REQUIRE(session.FramesUntil([&] { return Vacant(match, 1); }, 60));
    match.ResourceMut<EndRounds>()->failed.push_back(1);
    session.Frames(2);
    CHECK_MESSAGE(!match.Alive(player), "[pvp-extract-failed-away]");
    CHECK(!Vacant(match, 1));
    const std::vector<K::EntityId> left = match.Keys<PW::Corpse>();
    REQUIRE_MESSAGE(left.size() == 1, "[pvp-extract-failed-away] what it held is on its corpse");
    CHECK(HeldSet(match, left.front()) == held);
    CHECK_MESSAGE(session.seats->Left(1), "[pvp-extract-failed-away]");
    CHECK(session.seats->Taken() == 0);
}

TEST_CASE("world: keep seat: a settled game's items leave no orphan") {
    HandInSession session(1);
    SeatUser(session, 0, 1, 191);
    K::World& match = session.Match();
    match.ResourceMut<EndRounds>()->users.push_back(1);
    session.Frames(2);
    CHECK(Items(match) == 0);
    CHECK(OrphanItems(match).empty());
}

TEST_CASE("world: leave: LeaveMatch: the player departs in that frame, never vacant; LeftMatch goes back; again: LeftMatch only") {
    HandInSession session(1);
    const K::EntityId player = SeatUser(session, 0, 1, 201);
    K::World& match = session.Match();
    Leave(match, 1);
    session.Frame();
    CHECK_MESSAGE(!Vacant(match, 1), "[ks-leave-not-immediate] not a vacant seat");
    CHECK(Seated(match).byPeer.empty());
    session.Frame();
    CHECK_MESSAGE(!match.Alive(player), "[ks-leave-not-immediate] departed");
    CHECK_MESSAGE(OrphanItems(match).empty(), "[ks-items-orphaned] its items with it");
    CHECK(Items(match) == 0);
    CHECK(session.seats->Left(1));
    REQUIRE_MESSAGE(session.FramesUntil([&] { return session.Driver(0).left == 1; }, 30), "[ks-left-reply]");
    Leave(match, 1);
    REQUIRE(session.FramesUntil([&] { return session.Driver(0).left == 2; }, 30));
    CHECK(session.Driver(0).outs.empty());
    session.Close(0);
    CHECK_MESSAGE(session.FramesUntil([&] { return session.seats->Taken() == 0; }, 60), "the connection's end gives the seat back");
}

TEST_CASE("world: leave: LeaveMatch where the death rules leave a corpse: the player leaves one under it with what it held") {
    HandInSession session(1, FieldLeavesCorpses());
    const K::EntityId player = SeatUser(session, 0, 1, 241);
    K::World& match = session.Match();
    const std::set<K::EntityId> held = HeldSet(match, player);
    REQUIRE_FALSE(held.empty());
    const PW::PlayerBody body = *match.Get<PW::PlayerBody>(player);
    Leave(match, 1);
    session.Frames(2);
    CHECK_MESSAGE(!match.Alive(player), "[pvp-i4death-leave] the player is gone");
    const std::vector<K::EntityId> corpses = match.Keys<PW::Corpse>();
    REQUIRE_MESSAGE(corpses.size() == 1, "[pvp-i4death-leave] one corpse, as a death leaves");
    const PW::Corpse& corpse = *match.Get<PW::Corpse>(corpses.front());
    CHECK(corpse.user == 1U);
    CHECK_MESSAGE((corpse.at.x == body.feet.x && corpse.at.z == body.feet.z && corpse.yaw == body.yaw), "[pvp-i4death-leave] under its feet");
    CHECK_MESSAGE(HeldSet(match, corpses.front()) == held, "[pvp-i4death-leave] with what it held");
    CHECK(OrphanItems(match).empty());
    CHECK(session.seats->Left(1));
    CHECK(session.FramesUntil([&] { return session.Driver(0).left == 1; }, 30));
}

TEST_CASE("world: leave: a player that leaves mid-reload: the weapon on its corpse loses the reload, as at a death") {
    HandInSession session(1, FieldLeavesCorpses());
    const K::EntityId player = SeatUser(session, 0, 1, 261);
    K::World& match = session.Match();
    std::vector<K::EntityId> weapons;
    for (const K::EntityId item : HeldSet(match, player)) {
        if (PW::WeaponTiming* timing = match.GetMut<PW::WeaponTiming>(item)) {
            timing->reloadEndTick = match.Resource<GYO::Engine::WorldTime::Tick>()->value + 100'000;
            weapons.push_back(item);
        }
    }
    REQUIRE_FALSE(weapons.empty());
    Leave(match, 1);
    session.Frames(2);
    REQUIRE(match.Keys<PW::Corpse>().size() == 1);
    for (const K::EntityId weapon : weapons) {
        REQUIRE(match.Get<PW::ItemIn>(weapon) != nullptr);
        CHECK(match.Get<PW::ItemIn>(weapon)->holder == match.Keys<PW::Corpse>().front());
        CHECK_MESSAGE(match.Get<PW::WeaponTiming>(weapon)->reloadEndTick == 0U, "[pvp-i4death-leave-reload] no reload left on the corpse: " << weapon);
    }
}

// Two connections of one user hand in two requests in one frame: the first is seated, the second refused to come back
// (SeatHandedIn answers it): the player seated in that frame leaves as dead in the next, with the items it was made with.
TEST_CASE("world: hand-in: two waiting connections of one user hand in two requests at once: the seated player leaves as dead, nothing orphaned") {
    HandInSession session(2, FieldLeavesCorpses());
    const std::uint64_t user = 0x5eed0002ULL;
    session.Connect(0, user);
    REQUIRE(session.FramesUntil([&] { return session.Connected(0); }));
    session.Connect(1, user);
    REQUIRE(session.FramesUntil([&] { return session.Connected(1); }));
    session.Frames(5);
    K::World& match = session.Match();
    REQUIRE(Seated(match).waiting.size() == 2);
    session.HandIn(0, 271);
    session.HandIn(1, 272);
    REQUIRE(session.FramesUntil([&] { return !session.Connected(0) && !session.Connected(1); }, 120));
    session.Frames(2);
    CHECK_MESSAGE(PlayersOf(match, user) == 0, "[pvp-i4death-seated-refused] the player seated in that frame is gone");
    CHECK_MESSAGE(OrphanItems(match).empty(), "[pvp-i4death-seated-refused] no item left nowhere");
    const std::vector<K::EntityId> corpses = match.Keys<PW::Corpse>();
    REQUIRE_MESSAGE(corpses.size() == 1, "[pvp-i4death-seated-refused] it leaves a corpse, as a death does");
    CHECK_MESSAGE(!HeldSet(match, corpses.front()).empty(), "[pvp-i4death-seated-refused] with what it was made with");
    CHECK(Seated(match).leavingAsDead.empty());
    CHECK(session.seats->Left(user));
}

TEST_CASE("world: leave: a dead player that leaves where the death rules leave a corpse: its corpse is the one of its death") {
    HandInSession session(1, FieldLeavesCorpses());
    const K::EntityId player = SeatUser(session, 0, 1, 251);
    K::World& match = session.Match();
    const std::set<K::EntityId> held = HeldSet(match, player);
    match.GetMut<PW::PlayerBody>(player)->feet.y = match.Resource<PW::GameRules>()->arena.killHeight - 1.0F;
    session.Frames(2);
    REQUIRE(match.Get<PW::PlayerCombat>(player)->life == object_fps_pvp::sim::LifeState::Dead);
    REQUIRE(match.Keys<PW::Corpse>().size() == 1);
    const K::EntityId corpse = match.Keys<PW::Corpse>().front();
    Leave(match, 1);
    session.Frames(2);
    CHECK(!match.Alive(player));
    CHECK_MESSAGE(match.Keys<PW::Corpse>().size() == 1, "[pvp-i4death-leave-dead] no second corpse: it holds nothing");
    CHECK(HeldSet(match, corpse) == held);
    CHECK(OrphanItems(match).empty());
}

TEST_CASE("world: leave: the Client's LeaveMatch over the wire gets LeftMatch back") {
    HandInSession session(1);
    SeatUser(session, 0, 1, 211);
    session.Driver(0).leave = 1;
    REQUIRE_MESSAGE(session.FramesUntil([&] { return session.Driver(0).left == 1; }, 60), "[ks-left-reply] both registrations on the wire");
    CHECK(PlayersOf(session.Match(), 1) == 0);
}

TEST_CASE("world: leave: before its seat: the wait ends, its user has left, a hand-in after it seats nothing") {
    HandInSession session(1);
    session.Connect(0, 1);
    REQUIRE(session.FramesUntil([&] { return session.Connected(0); }));
    session.Frames(5);
    K::World& match = session.Match();
    REQUIRE(Seated(match).waiting.size() == 1);
    Leave(match, 1);
    session.Frame();
    CHECK(Seated(match).waiting.empty());
    CHECK(session.seats->Left(1));
    REQUIRE(session.FramesUntil([&] { return session.Driver(0).left == 1; }, 30));
    session.HandIn(0, 221);
    session.Frames(30);
    CHECK_MESSAGE(PlayersOf(match, 1) == 0, "[ks-leave-before-seat] no player after the leave");
    CHECK(Items(match) == 0);
}

TEST_CASE("world: leave: a LeaveMatch in the frame its connection ends: the player departs, not into a vacant seat") {
    HandInSession session(1);
    const K::EntityId player = SeatUser(session, 0, 1, 231);
    K::World& match = session.Match();
    Leave(match, 1);
    session.Close(0);
    session.Frame();
    CHECK_MESSAGE(!Vacant(match, 1), "[ks-leave-after-seat] the leave comes before the connection's end");
    session.Frame();
    CHECK(!match.Alive(player));
    CHECK(OrphanItems(match).empty());
    CHECK(session.seats->Taken() == 0);
}

TEST_CASE("world: leave: a settled user's LeaveMatch is not answered; one in the frame of EndRound comes first, nothing is sent") {
    {
        HandInSession session(1);
        SeatUser(session, 0, 1, 241);
        K::World& match = session.Match();
        match.ResourceMut<EndRounds>()->users.push_back(1);
        REQUIRE(session.FramesUntil([&] { return !session.Driver(0).outs.empty(); }, 30));
        Leave(match, 1);
        session.Frames(20);
        CHECK_MESSAGE(session.Driver(0).left == 0, "settled: not answered");
    }
    {
        HandInSession session(1);
        const K::EntityId player = SeatUser(session, 0, 1, 251);
        K::World& match = session.Match();
        match.ResourceMut<EndRounds>()->users.push_back(1);
        Leave(match, 1);
        session.Frame();
        CHECK_MESSAGE(!Seated(match).settled.contains(1), "[ks-leave-first] the leave comes first: nothing settled");
        REQUIRE(session.FramesUntil([&] { return session.Driver(0).left == 1; }, 30));
        CHECK(session.Driver(0).outs.empty());
        CHECK(!match.Alive(player));
        CHECK(OrphanItems(match).empty());
    }
}

TEST_CASE("world: keep seat: a settled user who hands in another request is refused; it has left the match") {
    HandInSession session(2);
    SeatUser(session, 0, 1, 261);
    K::World& match = session.Match();
    match.ResourceMut<EndRounds>()->users.push_back(1);
    REQUIRE(session.FramesUntil([&] { return !session.Driver(0).outs.empty(); }, 30));
    session.Close(0);
    session.Connect(1, 1);
    REQUIRE(session.FramesUntil([&] { return session.Connected(1); }));
    session.HandIn(1, 262);
    REQUIRE_MESSAGE(session.FramesUntil([&] { return !session.Connected(1); }, 120), "the connection is closed");
    CHECK(PlayersOf(match, 1) == 0);
    CHECK(session.Driver(1).receipts.empty());
    CHECK(session.seats->Left(1));
}

// ---- The match's next World (pvp-extraction-loop declaration 2.5, J16)

namespace {

// The Match plays its next World (its connections and seats stay), and the Client of endpoint follows with a new one.
void NextWorld(HandInSession& session, const std::size_t endpoint) {
    REQUIRE(static_cast<bool>(session.match->ReplaceWorld("Game", {})));
    REQUIRE(session.FramesUntil([&] { return session.Client(endpoint).Resource<PW::LegFollow>()->moveTo.has_value(); }));
    REQUIRE(static_cast<bool>(session.clients[endpoint]->ReplaceWorld("Game", {})));
    REQUIRE(session.FramesUntil([&] { return session.Connected(endpoint); }));
}

} // namespace

TEST_CASE("world: hand-in: a user settled in one World of the match hands another request in at the next one: seated with that list") {
    HandInSession session(1);
    SeatUser(session, 0, 1, 271);
    session.Match().ResourceMut<EndRounds>()->users.push_back(1);
    REQUIRE(session.FramesUntil([&] { return !session.Driver(0).outs.empty(); }, 30));
    NextWorld(session, 0);
    session.HandIn(0, 272, {{"nail_ammo", "pocket_1", 0, 42}});
    REQUIRE_MESSAGE(session.FramesUntil([&] { return !session.Driver(0).receipts.empty(); }, 120), "[pvp-extract-second-request] taken");
    CHECK(session.Driver(0).receipts.front().request == 272);
    const K::EntityId player = PlayerOf(session.Match(), 1);
    REQUIRE_MESSAGE(player != 0, "[pvp-extract-second-request] seated");
    const std::vector<PW::CarriedItem> carried = PW::CarriedOf(session.Match(), player);
    REQUIRE_MESSAGE(carried.size() == 1, "[pvp-extract-second-request] with the second list, not the first");
    CHECK(carried.front().count == 42);
    CHECK_FALSE(session.seats->Left(1));
}

// ---- The shipped cooperation: the players wait for each other after their rounds (pvp-extraction-loop declaration 2.5)

namespace {

std::size_t ShippedStage(const std::string& id) {
    const auto stage = ShippedContent()->FindStage(id);
    REQUIRE_MESSAGE(stage.has_value(), id);
    return *stage;
}

// A Match of the shipped cooperation on a trip of the test's own (the raid, a safehouse that takes nothing, the raid again), its program
// moving on between frames; its Clients follow it. A gate's leg ends when the test says so (SetOff).
struct CoopSession : HandInSession {
    std::shared_ptr<PW::ExpeditionProgress> progress;
    std::size_t teamRules = 0;
    std::vector<std::shared_ptr<Leg>> legs;

    using TripContent = std::pair<std::shared_ptr<PW::ExpeditionProgress>, std::shared_ptr<const PW::GameContent>>;

    explicit CoopSession(const int endpoints, const double handInSeconds = 15.0) : CoopSession(endpoints, handInSeconds, Trip(), Cooperation()) {}
    CoopSession(const int endpoints, const double handInSeconds, const TripContent& trip, const std::size_t rules)
        : HandInSession(endpoints, trip.second, [handInSeconds, rules, progress = trip.first](PW::WorldOptions& options) {
              HandInMatch(handInSeconds)(options);
              options.teamRules = rules;
              options.expedition = progress;
          }), progress(trip.first), teamRules(rules), legs(static_cast<std::size_t>(endpoints)) {}
    static std::size_t Cooperation() {
        const auto found = ShippedContent()->FindTeamRules("cooperation");
        REQUIRE(found.has_value());
        return *found;
    }
    static TripContent Trip() {
        const auto [content, expedition] = WithExpedition(SafehouseEntering(object_fps_pvp::sim::CarriedEntry::None),
                                                          {Leg{0, ShippedStage("raid")}, Leg{0, ShippedStage("safehouse")}});
        return {std::make_shared<PW::ExpeditionProgress>(PW::ExpeditionProgress{expedition, 0, {}}), content};
    }
    void Connect(const std::size_t endpoint, const std::uint64_t user) override {
        const PW::ExpeditionContent::Leg& leg = content->expeditions[progress->expedition].legs[progress->leg];
        legs[endpoint] = std::make_shared<Leg>(Leg{leg.arena, leg.stage});
        clients[endpoint] = BuildClient(content, std::make_shared<N::MemoryLink>(links[endpoint].second), user, [c = clock] { return *c; },
                                        0, teamRules, AddDriver, 0, LegOf(legs[endpoint]));
    }
    void BetweenFrames() override {
        REQUIRE(static_cast<bool>(PW::MoveOnToNextLeg(*match, *progress)));
        for (std::size_t i = 0; i < clients.size(); ++i) {
            if (!clients[i]) continue;
            const std::optional<PW::WorldLeg> next = Client(i).Resource<PW::LegFollow>()->moveTo;
            if (!next) continue;
            *legs[i] = LegNamed(*content, *next).value();
            REQUIRE(static_cast<bool>(clients[i]->ReplaceWorld("Game", {})));
        }
    }
    bool MovedTo(const std::size_t leg, const int most = 60) {
        return FramesUntil([&] { return progress->leg == leg; }, most);
    }
    // The user's round is over, its settlement at its Client.
    void Extract(const std::size_t endpoint, const std::uint64_t user) {
        Match().ResourceMut<EndRounds>()->users.push_back(user);
        REQUIRE(FramesUntil([&] { return !Driver(endpoint).outs.empty(); }, 60));
    }
    // From the raid to the safehouse, seated there: the only user's round over.
    void Home(const std::size_t endpoint, const std::uint64_t user) {
        Match().ResourceMut<EndRounds>()->users.push_back(user);
        REQUIRE(MovedTo(1));
        REQUIRE(FramesUntil([&] { return PlayersOf(Match(), user) == 1 && Connected(endpoint); }));
    }
    // From the safehouse to the raid.
    void SetOff() {
        Match().ResourceMut<PW::LegEnd>()->ended = true;
        REQUIRE(MovedTo(0));
    }
};

} // namespace

TEST_CASE("world: cooperation: the raid is over once no connected player is still in it; the safehouse is next, with every one of them") {
    CoopSession session(2);
    SeatUser(session, 0, 1, 301);
    SeatUser(session, 1, 2, 302);
    session.Frames(10);
    const PW::MatchInfo before = *session.Client(0).Resource<PW::MatchInfo>();
    CHECK_MESSAGE((before.settled == 0 && before.connected == 2), "[pvp-extract-wait-count] " << before.settled << " / " << before.connected);
    session.Extract(0, 1);
    session.Frames(60);
    CHECK_MESSAGE(session.progress->leg == 0, "[pvp-extract-wait] user 2 still plays");
    CHECK_MESSAGE(PlayersOf(session.Match(), 2) == 1, "[pvp-extract-wait]");
    const PW::MatchInfo& told = *session.Client(0).Resource<PW::MatchInfo>();
    CHECK_MESSAGE((told.settled == 1 && told.connected == 2), "[pvp-extract-wait-count] " << told.settled << " / " << told.connected);
    session.Match().ResourceMut<EndRounds>()->failed.push_back(2);
    REQUIRE_MESSAGE(session.MovedTo(1), "[pvp-extract-wait-over]");
    CHECK_MESSAGE((session.progress->expectUsers == std::vector<std::uint64_t>{1, 2}), "[pvp-extract-wait-expects] the settled too");
    REQUIRE_MESSAGE(session.FramesUntil([&] { return PlayersOf(session.Match(), 1) == 1 && PlayersOf(session.Match(), 2) == 1; }), "[pvp-extract-wait-over]");
    CHECK_FALSE_MESSAGE((session.seats->Left(1) || session.seats->Left(2)), "[pvp-extract-wait-over] neither left the match");
    // Nobody waits in the safehouse: a Client told of anyone connected would wait there.
    session.Frames(10);
    const PW::MatchInfo& home = *session.Client(0).Resource<PW::MatchInfo>();
    CHECK_MESSAGE((home.settled == 0 && home.connected == 0), "[pvp-extract-wait-count] " << home.settled << " / " << home.connected);
}

TEST_CASE("world: legs: the Match moves on from a raid only where the players wait or the next leg takes the carried items too, and from the last leg nowhere") {
    const auto moves = [](const std::size_t teamRules, const std::size_t leg, const PW::AfterLast afterLast,
                          const std::shared_ptr<const PW::GameContent>& home = SafehouseEntering(object_fps_pvp::sim::CarriedEntry::None)) {
        const auto [trip, expedition] = WithExpedition(home, {Leg{0, ShippedStage("raid")}, Leg{0, ShippedStage("safehouse")}});
        auto content = std::make_shared<PW::GameContent>(*trip);
        content->expeditions[expedition].afterLast = afterLast;
        const auto progress = std::make_shared<PW::ExpeditionProgress>(PW::ExpeditionProgress{expedition, leg, {}});
        HandInSession session(1, content, [teamRules, progress](PW::WorldOptions& options) {
            HandInMatch()(options);
            options.teamRules = teamRules;
            options.expedition = progress;
        });
        return session.Match().Resource<PW::NextLeg>()->exists;
    };
    const std::size_t cooperation = CoopSession::Cooperation();
    CHECK_MESSAGE(moves(cooperation, 0, PW::AfterLast::First), "[pvp-extract-moves-on] a raid whose players wait");
    CHECK_FALSE_MESSAGE(moves(0, 0, PW::AfterLast::First), "[pvp-extract-moves-on] a raid each player leaves alone");
    CHECK_MESSAGE(moves(cooperation, 1, PW::AfterLast::First), "[pvp-extract-moves-on] the safehouse, back to the first");
    CHECK_FALSE_MESSAGE(moves(cooperation, 1, PW::AfterLast::Leave), "[pvp-extract-moves-on] the last leg");
    for (const std::size_t rules : {std::size_t{0}, cooperation}) {
        CAPTURE(rules);
        CHECK_MESSAGE(moves(rules, 0, PW::AfterLast::First, ShippedContent()), "[pvp-extract-moves-on] both take the carried items");
        CHECK_MESSAGE(moves(rules, 1, PW::AfterLast::First, ShippedContent()), "[pvp-extract-moves-on] both take the carried items");
        CHECK_FALSE_MESSAGE(moves(rules, 1, PW::AfterLast::Leave, ShippedContent()), "[pvp-extract-moves-on] the last leg");
    }
}

// ---- To the next leg with what one carries (pvp-save-next-leg declaration 4)

namespace {

// A trip whose two legs both take the carried items: the shipped safehouse, then the raid. The players set off
// when the test says so, as at a gate: each has its record, and says that it is ready to go. holdSeconds: the seat rules'.
struct CarrySession final : CoopSession {
    explicit CarrySession(const int endpoints, const std::size_t rules = Cooperation(), const std::optional<double> holdSeconds = std::nullopt,
                          const double handInSeconds = 15.0)
        : CoopSession(endpoints, handInSeconds, CarryTrip(holdSeconds), rules) {}
    CarrySession(const int endpoints, const TripContent& trip) : CoopSession(endpoints, 15.0, trip, Cooperation()) {}
    static TripContent CarryTrip(const std::optional<double> holdSeconds) {
        const auto [content, expedition] =
            WithExpedition(HoldContent(holdSeconds), {Leg{0, ShippedStage("safehouse")}, Leg{0, ShippedStage("raid")}});
        return {std::make_shared<PW::ExpeditionProgress>(PW::ExpeditionProgress{expedition, 0, {}}), content};
    }
    // What the Clients of these users hold, on the leg they are on.
    std::set<std::uint64_t> readyToGo;
    std::set<std::uint64_t> ready;
    std::uint64_t moves = 0;
    void BetweenFrames() override {
        CoopSession::BetweenFrames();
        if (std::exchange(moves, progress->moves) != progress->moves) readyToGo.clear();
        for (std::size_t i = 0; i < clients.size(); ++i) {
            auto* local = clients[i] ? N::LocalInput<PW::PlayerInput>(Client(i)) : nullptr;
            if (local == nullptr) continue;
            const std::uint64_t user = Client(i).Resource<PW::LocalUser>()->userId;
            PW::PlayerInput input;
            input.Hold(PW::kHoldReadyToGo, readyToGo.contains(user));
            input.Hold(PW::kHoldReady, ready.contains(user));
            const auto target = static_cast<std::uint32_t>(TickOf(Client(i)) + 1);
            local->Set(target, input, N::ViewTime{target, 0});
        }
    }
    // Every player there has set off; those of the users given say that they are ready to go.
    void Depart(const std::set<std::uint64_t>& going) {
        for (const K::EntityId id : Match().Keys<PW::Owner>()) Match().Insert(id, PW::DepartureRecord{});
        readyToGo = going;
        Match().ResourceMut<PW::LegEnd>()->ended = true;
    }
    // The Clients of these endpoints are on the leg the Match is on, connected, and the players that came along are there.
    [[nodiscard]] bool Arrived(const std::vector<std::size_t>& endpoints) {
        const PW::ExpeditionContent::Leg& leg = content->expeditions[progress->expedition].legs[progress->leg];
        return FramesUntil([&] {
            return std::ranges::all_of(endpoints, [&](const std::size_t i) { return legs[i]->stage == leg.stage && Connected(i); }) &&
                   Seated(Match()).carriedOn.empty() && !Match().Resource<GYO::Engine::Orchestration::WorldGeneration>()->Generating();
        });
    }
    [[nodiscard]] bool Playing() { return Match().Resource<PW::MatchInfo>()->phase == PW::MatchPhase::Playing; }
    // The user's player, in a vacant seat it came along in.
    [[nodiscard]] bool CameAlong(const std::uint64_t user) {
        const auto& vacant = Seated(Match()).vacant;
        return vacant.contains(user) && vacant.at(user).broughtOn;
    }
};

std::vector<std::size_t> BothTeamRules() { return {0, CoopSession::Cooperation()}; }

const std::vector<PW::CarriedItem> kSmall{{"nail_ammo", "pocket_1", 0, 42}};

} // namespace

TEST_CASE("world: next leg: whoever sets off is not settled: each comes along with what it holds now, whatever its Client hands in again") {
    for (const std::size_t rules : BothTeamRules()) {
        CAPTURE(rules);
        CarrySession session(2, rules);
        const K::EntityId one = SeatUser(session, 0, 1, 601);
        const K::EntityId two = SeatUser(session, 1, 2, 602, kSmall);
        K::World& before = session.Match();
        // The nails change hands, and a magazine is shot at: what the map says, not what was handed in.
        const K::EntityId nails = *before.Get<PW::HeldItems>(two)->begin();
        before.Insert(nails, PW::ItemIn{one, 8U});  // a pocket free with the loadout
        for (const K::EntityId id : before.Keys<PW::Magazine>()) {
            const PW::ItemIn* in = before.Get<PW::ItemIn>(id);  // none: it lies on the ground
            if (in != nullptr && in->holder == one) before.GetMut<PW::Magazine>(id)->rounds = 3;
        }
        const std::vector<PW::CarriedItem> held = PW::CarriedOf(before, one);
        const std::size_t items = Items(before);
        session.Depart({1, 2});
        REQUIRE_MESSAGE(session.MovedTo(1), "[pvp-next-carry]");
        CHECK_MESSAGE(session.progress->settled.empty(), "[pvp-next-carry] nobody was settled at the gate");
        // The leg's walls are not in while it generates: a player put down then stands where they may be.
        REQUIRE(session.Match().Resource<GYO::Engine::Orchestration::WorldGeneration>()->Generating());
        session.Frame();
        CHECK_MESSAGE(Seated(session.Match()).carriedOn.size() == 2, "[pvp-next-carry] nobody is put down before the leg is there");
        REQUIRE(session.Arrived({0, 1}));
        CHECK_MESSAGE((session.CameAlong(1) && session.CameAlong(2)), "[pvp-next-loading] there before their Clients are");
        session.HandIn(0, 601);
        session.HandIn(1, 602, kSmall);
        REQUIRE_MESSAGE(session.FramesUntil([&] { return !session.Driver(0).receipts.empty() && !session.Driver(1).receipts.empty(); }, 120),
                        "[pvp-next-carry] the same requests are taken");
        K::World& after = session.Match();
        CHECK_MESSAGE(PW::CarriedOf(after, PlayerOf(after, 1)) == held, "[pvp-next-carry-list-ignored] what it held as it set off");
        CHECK_MESSAGE(PW::CarriedOf(after, PlayerOf(after, 2)).empty(), "[pvp-next-carry-list-ignored] what it gave away is not back");
        CHECK_MESSAGE((PlayersOf(after, 1) == 1 && PlayersOf(after, 2) == 1), "[pvp-next-carry] one player each");
        CHECK_MESSAGE(Items(after) == items, "[pvp-next-carry] as many items as before");
        CHECK(Seated(after).vacant.empty());
        CHECK_FALSE((session.seats->Left(1) || session.seats->Left(2)));
        // Out of the second leg: settled with the request it entered the first with.
        after.ResourceMut<EndRounds>()->users.push_back(1);
        REQUIRE(session.FramesUntil([&] { return !session.Driver(0).outs.empty(); }, 60));
        CHECK_MESSAGE(session.Driver(0).outs.front().request == 601, "[pvp-next-extract-settles]");
        CHECK_MESSAGE(session.Driver(0).outs.front().items == held, "[pvp-next-extract-settles]");
        CHECK_FALSE_MESSAGE(session.Driver(0).outs.front().goesOn, "[pvp-next-extract-settles] it waits for the others");
    }
}

TEST_CASE("world: next leg: whoever comes along appears away from a living monster") {
    // Alone, it would be put down at the first spawn, where the training ground's monster stands.
    const Math::Vec3 there{11.5F, 0.0F, 14.5F}, away{2.0F, 0.0F, 2.0F};
    const auto [progress, shipped] = CarrySession::CarryTrip(std::nullopt);
    auto content = std::make_shared<PW::GameContent>(*shipped);
    content->arenas.front().spawns = {{there, 0.0F}, {away, 0.0F}};
    CarrySession session(1, {progress, content});
    SeatUser(session, 0, 1, 611);
    session.Depart({1});
    REQUIRE(session.MovedTo(1));
    REQUIRE(session.Arrived({0}));
    REQUIRE(session.CameAlong(1));
    K::World& match = session.Match();
    const auto monsters = match.Keys<PW::MonsterBody>();
    REQUIRE(monsters.size() == 1U);
    REQUIRE(object_fps_pvp::sim::OverGround(match.Get<PW::MonsterBody>(monsters.front())->feet, there) < 0.01F);
    CHECK_MESSAGE(object_fps_pvp::sim::OverGround(match.Get<PW::PlayerBody>(PlayerOf(match, 1))->feet, away) < 0.01F, "[ms-carry-away]");
}

TEST_CASE("world: next leg: the others are not left behind: one that set off and is not ready to go is waited for") {
    for (const std::size_t rules : BothTeamRules()) {
        CAPTURE(rules);
        CarrySession session(2, rules);
        SeatUser(session, 0, 1, 611);
        SeatUser(session, 1, 2, 612);
        session.Depart({1});
        session.Frames(60);
        CHECK_MESSAGE(session.progress->leg == 0, "[pvp-next-ready] user 2 is still loading");
        CHECK_MESSAGE((PlayersOf(session.Match(), 1) == 1 && PlayersOf(session.Match(), 2) == 1), "[pvp-next-ready] nobody is settled");
        session.Depart({1, 2});
        CHECK_MESSAGE(session.MovedTo(1), "[pvp-next-ready]");
    }
}

TEST_CASE("world: next leg: one that is away as the others set off is not waited for: its player comes along, and it takes it over when it is back") {
    for (const std::size_t rules : BothTeamRules()) {
        CAPTURE(rules);
        CarrySession session(3, rules);
        SeatUser(session, 0, 1, 621);
        SeatUser(session, 1, 2, 622, kSmall);
        session.Close(1);
        REQUIRE(session.FramesUntil([&] { return Seated(session.Match()).vacant.contains(2); }, 60));
        session.Depart({1});
        REQUIRE_MESSAGE(session.MovedTo(1), "[pvp-next-away] it is not waited for");
        CHECK_MESSAGE((session.progress->expectUsers == std::vector<std::uint64_t>{1}), "[pvp-next-away] nor is it at the start");
        REQUIRE(session.Arrived({0}));
        session.HandIn(0, 621);
        REQUIRE(session.FramesUntil([&] { return !session.Driver(0).receipts.empty(); }, 120));
        session.ready = {1};
        REQUIRE_MESSAGE(session.FramesUntil([&] { return session.Playing(); }, 60), "[pvp-next-away] the start");
        const K::EntityId player = PlayerOf(session.Match(), 2);
        REQUIRE_MESSAGE((player != 0 && session.CameAlong(2)), "[pvp-next-away] its player is there");
        CHECK_FALSE_MESSAGE(session.seats->Left(2), "[pvp-next-away] it may come back");
        session.Connect(2, 2);
        REQUIRE_MESSAGE(session.FramesUntil([&] { return session.Connected(2); }), "[pvp-next-away]");
        session.HandIn(2, 622);
        REQUIRE_MESSAGE(session.FramesUntil([&] { return !session.Driver(2).receipts.empty(); }, 120), "[pvp-next-away]");
        CHECK_MESSAGE(PlayerOf(session.Match(), 2) == player, "[pvp-next-away] the same player");
        CHECK_MESSAGE(PW::CarriedOf(session.Match(), player) == kSmall, "[pvp-next-away] with what it carried");
    }
}

// pvp-save-stash-anywhere declaration 3.2: what a request did on one leg it does not do again on the next.
TEST_CASE("world: next leg: a request carried out on the leg before has its answer on this one, of whoever came along, was settled or was away") {
    CarrySession session(3);
    const K::EntityId one = SeatUser(session, 0, 1, 641);
    SeatUser(session, 1, 2, 642, kSmall);
    // Out of a stash onto the nails of user 2, away before the answer comes.
    const PW::ItemOp out{PW::ItemOpKind::TakeOut, 0, PlayerOf(session.Match(), 2), 3, 0};
    const std::vector<PW::CarriedItem> thirty{{"nail_ammo", "", 0, 30}};
    const PW::ItemAsked ask{2, 0, 9001, out, false, {}, thirty};
    session.Match().ResourceMut<PW::ItemInbox>()->Put(ask);
    session.Match().ResourceMut<PW::ItemInbox>()->Put(PW::ItemAsked{1, 0, 9002, {.kind = PW::ItemOpKind::Drop, .item = PW::ItemInSlot(session.Match(), one, 1)}});
    REQUIRE(session.FramesUntil([&] { return session.Match().Resource<PW::ItemRequestRecord>()->Find(2, 9001) != nullptr; }, 60));
    const PW::ItemRequestRecord::Kept kept = *session.Match().Resource<PW::ItemRequestRecord>()->Find(2, 9001);
    REQUIRE((!kept.refused && kept.left == 12U && kept.back == std::vector<PW::CarriedItem>{{"nail_ammo", "", 0, 12}}));
    session.Close(1);
    REQUIRE(session.FramesUntil([&] { return Seated(session.Match()).vacant.contains(2); }, 60));
    session.Depart({1});
    REQUIRE(session.MovedTo(1));
    REQUIRE(session.Arrived({0}));
    const auto* record = session.Match().Resource<PW::ItemRequestRecord>();
    REQUIRE_MESSAGE((record->Find(2, 9001) != nullptr && record->Find(1, 9002) != nullptr), "[pvp-stash-next-leg] of both");
    CHECK_MESSAGE((record->Find(2, 9001)->left == kept.left && record->Find(2, 9001)->back == kept.back), "[pvp-stash-next-leg] the same answer");
    // Asked again, as the Client that comes back does; and one that was not carried out there.
    PW::ItemAsked again = ask;
    again.otherLeg = true;
    session.Match().ResourceMut<PW::ItemInbox>()->Put(again);
    again.request = 9003;
    session.Match().ResourceMut<PW::ItemInbox>()->Put(again);
    session.Frames(10);
    REQUIRE(session.Match().Resource<PW::ItemInbox>()->Empty());
    CHECK_MESSAGE((PW::CarriedOf(session.Match(), PlayerOf(session.Match(), 2)) == std::vector<PW::CarriedItem>{{"nail_ammo", "pocket_1", 0, 60}}), "[pvp-stash-next-leg] 60 still, not a round more");
}

// Also where the next leg takes nothing of what is carried, and for whoever's game is over.
TEST_CASE("world: cooperation: what a settled user's request did is known on the next leg, whatever that leg takes") {
    CoopSession session(2);
    SeatUser(session, 0, 1, 651);
    SeatUser(session, 1, 2, 652);
    session.Match().ResourceMut<PW::ItemRequestRecord>()->Keep(1, {9001, std::nullopt, 4});
    session.Extract(0, 1);
    session.Match().ResourceMut<EndRounds>()->failed.push_back(2);
    REQUIRE(session.MovedTo(1));
    const auto* kept = session.Match().Resource<PW::ItemRequestRecord>()->Find(1, 9001);
    REQUIRE_MESSAGE(kept != nullptr, "[pvp-stash-next-leg] settled, to a leg that takes nothing");
    CHECK(kept->left == 4U);
}

TEST_CASE("world: next leg: cooperation: one that came along and stays away has 30 s from the start of the leg, then it has failed") {
    CarrySession session(2);
    const int away = static_cast<int>(session.Match().Resource<PW::GameRules>()->tables.afterExtract.awaySeconds * 1000.0 / 16.0);
    SeatUser(session, 0, 1, 631);
    SeatUser(session, 1, 2, 632);
    session.Close(1);
    REQUIRE(session.FramesUntil([&] { return Seated(session.Match()).vacant.contains(2); }, 60));
    session.Depart({1});
    REQUIRE(session.MovedTo(1));
    REQUIRE(session.Arrived({0}));
    session.HandIn(0, 631);
    REQUIRE(session.FramesUntil([&] { return !session.Driver(0).receipts.empty(); }, 120));
    // Loading takes longer than the time to come back: it does not run yet.
    session.Frames(away + 60);
    REQUIRE_FALSE(session.Playing());
    session.ready = {1};
    REQUIRE(session.FramesUntil([&] { return session.Playing(); }, 60));
    session.Extract(0, 1);
    session.Frames(away - 180);
    CHECK_MESSAGE((session.progress->leg == 1 && !session.seats->Left(2)), "[pvp-next-away-time] still awaited");
    REQUIRE_MESSAGE(session.MovedTo(0, 240), "[pvp-next-away-time] not for longer");
    CHECK_MESSAGE(session.seats->Left(2), "[pvp-next-away-time] failed");
}

TEST_CASE("world: next leg: the start waits for a Client to take its player over, its 60 s and a short hold too; with nobody connected it does not") {
    // The test's Clients only load: their hand-ins are waited for.
    CarrySession session(3, 0, 3.0, 600.0);
    SeatUser(session, 0, 1, 641);
    SeatUser(session, 1, 2, 642);
    session.Depart({1, 2});
    REQUIRE(session.MovedTo(1));
    REQUIRE(session.Arrived({0, 1}));
    SUBCASE("they load for 65 s: the match has not started, their seats are kept; then each plays") {
        session.Frames(65 * 64);
        REQUIRE((session.Connected(0) && session.Connected(1)));
        CHECK_FALSE_MESSAGE(session.Playing(), "[pvp-next-loading] the 60 s begin when the first one has come");
        CHECK_MESSAGE((session.CameAlong(1) && session.CameAlong(2)), "[pvp-next-loading] a hold of 3 s does not run while they load");
        session.HandIn(0, 641);
        REQUIRE_MESSAGE(session.FramesUntil([&] { return !session.Driver(0).receipts.empty(); }, 120), "[pvp-next-loading]");
        CHECK_MESSAGE(PlayersOf(session.Match(), 1) == 1, "[pvp-next-loading]");
    }
    SUBCASE("one is cut off while it loads and comes back: the same player") {
        const K::EntityId player = PlayerOf(session.Match(), 2);
        session.Close(1);
        session.Frames(30);
        session.Connect(2, 2);
        REQUIRE(session.FramesUntil([&] { return session.Connected(2); }));
        session.HandIn(2, 642);
        REQUIRE_MESSAGE(session.FramesUntil([&] { return !session.Driver(2).receipts.empty(); }, 120), "[pvp-next-loading] cut off while loading");
        CHECK_MESSAGE(PlayerOf(session.Match(), 2) == player, "[pvp-next-loading] cut off while loading");
    }
    SUBCASE("one leaves while it loads: it has died, nobody waits for it") {
        session.Driver(1).leave = 1;
        REQUIRE(session.FramesUntil([&] { return session.Driver(1).left > 0; }, 60));
        CHECK_MESSAGE(PlayersOf(session.Match(), 2) == 0, "[pvp-next-loading-left] its player does not stand there for ever");
        CHECK_MESSAGE((session.seats->Left(2) && !Seated(session.Match()).vacant.contains(2)), "[pvp-next-loading-left]");
    }
    SUBCASE("both Clients are gone: the match starts without them, or it would never end") {
        session.Close(0);
        session.Close(1);
        CHECK_MESSAGE(session.FramesUntil([&] { return session.Playing(); }, 62 * 64), "[pvp-next-nobody]");
    }
}

TEST_CASE("world: next leg: a leg with a gate and an extraction point: one out is settled, one through the gate is not; both go on") {
    CarrySession session(2);
    SeatUser(session, 0, 1, 651);
    SeatUser(session, 1, 2, 652, kSmall);
    session.Extract(0, 1);
    CHECK_FALSE_MESSAGE(session.Driver(0).outs.front().counted, "[pvp-next-record] settled at home");
    session.Frames(30);
    REQUIRE_MESSAGE(session.progress->leg == 0, "[pvp-next-gate-and-point] user 2 is still there");
    session.Depart({2});
    REQUIRE_MESSAGE(session.MovedTo(1), "[pvp-next-gate-and-point]");
    CHECK_MESSAGE((session.progress->expectUsers == std::vector<std::uint64_t>{1, 2}), "[pvp-next-gate-and-point] both");
    CHECK_MESSAGE((session.progress->carriedOn.size() == 1 && session.progress->carriedOn.contains(2)), "[pvp-next-gate-and-point]");
    REQUIRE(session.Arrived({0, 1}));
    session.HandIn(0, 653);
    session.HandIn(1, 652);
    REQUIRE_MESSAGE(session.FramesUntil([&] { return !session.Driver(0).receipts.empty() && !session.Driver(1).receipts.empty(); }, 120),
                    "[pvp-next-gate-and-point] a new entry for the one settled, the same for the other");
    CHECK(session.Driver(1).receipts.front().request == 652);
    CHECK_FALSE((session.seats->Left(1) || session.seats->Left(2)));
}

TEST_CASE("world: next leg: one cut off as it was settled finds the others on the next leg that takes the carried items: it is told, and plays on there") {
    CarrySession session(3);
    SeatUser(session, 0, 1, 661);
    SeatUser(session, 1, 2, 662);
    session.Depart({1, 2});
    REQUIRE(session.MovedTo(1));
    REQUIRE(session.Arrived({0, 1}));
    session.HandIn(0, 661);
    session.HandIn(1, 662);
    REQUIRE(session.FramesUntil([&] { return !session.Driver(0).receipts.empty() && !session.Driver(1).receipts.empty(); }, 120));
    session.Extract(1, 2);
    session.Close(1);
    session.Match().ResourceMut<EndRounds>()->users.push_back(1);
    REQUIRE(session.MovedTo(0));
    session.Connect(2, 2);
    REQUIRE(session.FramesUntil([&] { return session.Connected(2); }));
    session.HandIn(2, 662);
    REQUIRE_MESSAGE(session.FramesUntil([&] { return !session.Driver(2).outs.empty(); }, 60), "[pvp-next-late-settlement]");
    session.Frames(10);
    CHECK_MESSAGE((session.Driver(2).left == 0 && session.Driver(2).outs.front().goesOn), "[pvp-next-late-settlement] it is not told to leave");
    CHECK_MESSAGE(session.Driver(2).outs.front().counted, "[pvp-next-record] of the raid, though the match is at home");
    session.HandIn(2, 663);
    REQUIRE_MESSAGE(session.FramesUntil([&] { return !session.Driver(2).receipts.empty(); }, 120), "[pvp-next-late-settlement]");
    CHECK_MESSAGE(PlayersOf(session.Match(), 2) == 1, "[pvp-next-late-settlement] seated with a new entry");
}

TEST_CASE("world: next leg: one settled and not connected as the others set off has left: it gets its settlement and is told so, also where the carried items go on") {
    CarrySession session(3);
    SeatUser(session, 0, 1, 671);
    SeatUser(session, 1, 2, 672);
    session.Extract(1, 2);
    session.Close(1);
    session.Frames(30);
    session.Depart({1});
    REQUIRE(session.MovedTo(1));
    CHECK_MESSAGE(session.seats->Left(2), "[pvp-next-left-told]");
    session.Connect(2, 2);
    REQUIRE(session.FramesUntil([&] { return session.Connected(2); }));
    session.HandIn(2, 672);
    REQUIRE_MESSAGE(session.FramesUntil([&] { return !session.Driver(2).outs.empty(); }, 60), "[pvp-next-left-told] its settlement");
    CHECK_MESSAGE((session.Driver(2).left == 1 && !session.Driver(2).outs.front().goesOn), "[pvp-next-left-told] with it, that it has left");
    session.HandIn(2, 673);
    CHECK_MESSAGE(session.FramesUntil([&] { return !session.Connected(2); }, 60), "[pvp-next-left-told] not seated again");
    CHECK_MESSAGE(PlayersOf(session.Match(), 2) == 0, "[pvp-next-left-told]");
}

TEST_CASE("world: next leg: cooperation: one that is not back as the others go from the safehouse into the next raid: cut off, it may come into it; gone by itself or for too long, it has left") {
    CarrySession session(2);
    SeatUser(session, 0, 1, 681);
    SeatUser(session, 1, 2, 682);
    session.Depart({1, 2});
    REQUIRE(session.MovedTo(1));
    REQUIRE(session.Arrived({0, 1}));
    session.HandIn(0, 681);
    session.HandIn(1, 682);
    REQUIRE(session.FramesUntil([&] { return !session.Driver(0).receipts.empty() && !session.Driver(1).receipts.empty(); }, 120));
    bool stays = false;
    SUBCASE("out of the raid, then cut off") {
        session.Extract(1, 2);
        session.clients[1].reset();
        stays = true;
    }
    SUBCASE("out of the raid, then gone by itself") {
        session.Extract(1, 2);
        session.Close(1);
    }
    SUBCASE("out of the raid, gone by itself, back, and then cut off") {
        session.Extract(1, 2);
        session.Close(1);
        session.Frames(5);
        REQUIRE_MESSAGE(session.seats->HasQuit(2), "the premise: gone by itself");
        session.Connect(1, 2);
        REQUIRE(session.FramesUntil([&] { return session.Connected(1); }));
        session.clients[1].reset();
        stays = true;
    }
    SUBCASE("it left the raid") {
        Leave(session.Match(), 2);
        session.Frames(5);
        session.Close(1);
    }
    SUBCASE("cut off in the raid, its 30 s over") { session.clients[1].reset(); }
    session.Extract(0, 1);
    REQUIRE(session.MovedTo(0, 3000));
    REQUIRE(session.Arrived({0}));
    session.HandIn(0, 683);
    REQUIRE(session.FramesUntil([&] { return !session.Driver(0).receipts.empty(); }, 120));
    session.Depart({1});
    // Not before the connection of one cut off is found gone.
    REQUIRE(session.MovedTo(1, 3000));
    CHECK_MESSAGE(session.seats->Left(2) == !stays, "[pvp-next-gone-by-itself]");
    CHECK_MESSAGE(session.progress->expectUsers == std::vector<std::uint64_t>{1}, "[pvp-next-gone-by-itself] nobody waits for it");
}

TEST_CASE("world: next leg: cooperation: set off, and all dead before they were ready to go: where a failure leads, not on") {
    CarrySession session(2);
    SeatUser(session, 0, 1, 681);
    SeatUser(session, 1, 2, 682);
    SUBCASE("while they wait") {
        session.Depart({});
        session.Frames(10);
        REQUIRE(session.progress->moves == 0);
        session.Match().ResourceMut<EndRounds>()->failed = {1, 2};
    }
    SUBCASE("in the frame they would have gone") {
        // Without a DepartureRecord a player goes as soon as the leg has ended.
        for (const K::EntityId id : session.Match().Keys<PW::Owner>()) session.Match().Insert(id, PW::RoundOver{PW::RoundResult::Failed, 0});
        session.Match().ResourceMut<PW::LegEnd>()->ended = true;
    }
    REQUIRE(session.FramesUntil([&] { return session.progress->moves == 1; }, 120));
    CHECK_MESSAGE(session.progress->leg == 0, "[pvp-next-all-failed] " << session.progress->leg);
    CHECK_MESSAGE(session.progress->carriedOn.empty(), "[pvp-next-all-failed] nobody comes along");
}

// Where the team goes after a raid (pvp-stage-item-rules declaration 8.4; J26, J27): the safehouse and two raids, the
// first raid played.
namespace {

struct FailureSession final : CoopSession {
    explicit FailureSession(const std::optional<std::size_t> afterFailure, const std::size_t leg = 1, const int endpoints = 2)
        : CoopSession(endpoints, 15.0, Trip(afterFailure, leg), Cooperation()) {}
    static std::pair<std::shared_ptr<PW::ExpeditionProgress>, std::shared_ptr<const PW::GameContent>> Trip(const std::optional<std::size_t> afterFailure, const std::size_t leg) {
        const Leg raid{0, ShippedStage("raid")};
        const auto [content, expedition] = WithExpedition(SafehouseEntering(object_fps_pvp::sim::CarriedEntry::None),
                                                          {Leg{0, ShippedStage("safehouse")}, raid, raid}, afterFailure);
        return {std::make_shared<PW::ExpeditionProgress>(PW::ExpeditionProgress{expedition, leg, {}}), content};
    }
    // Until the match has moved on: the leg it is on then (none: it stays).
    std::optional<std::size_t> MovesTo() {
        if (!FramesUntil([&] { return progress->moves == 1; }, 120)) return std::nullopt;
        return progress->leg;
    }
};

} // namespace

TEST_CASE("world: cooperation: a raid one player extracts from leads everyone to the next leg; one all fail, to the leg the expedition says") {
    const std::vector<std::uint64_t> both{1, 2};
    SUBCASE("one extracts, one fails") {
        FailureSession session(0);
        SeatUser(session, 0, 1, 371);
        SeatUser(session, 1, 2, 372);
        session.Match().ResourceMut<EndRounds>()->failed.push_back(1);
        session.Frames(10);
        session.Match().ResourceMut<EndRounds>()->users.push_back(2);
        CHECK_MESSAGE(session.MovesTo() == std::optional<std::size_t>{2}, "[pvp-res-team-extracted] " << session.progress->leg);
        CHECK_MESSAGE(session.progress->expectUsers == both, "[pvp-res-team-extracted] the one that failed too");
    }
    SUBCASE("the one that extracted is gone") {
        FailureSession session(0);
        SeatUser(session, 0, 1, 371);
        SeatUser(session, 1, 2, 372);
        session.Extract(0, 1);
        session.Close(0);
        session.Frames(10);
        session.Match().ResourceMut<EndRounds>()->failed.push_back(2);
        CHECK_MESSAGE(session.MovesTo() == std::optional<std::size_t>{2}, "[pvp-res-team-extracted-gone] " << session.progress->leg);
    }
    SUBCASE("all fail") {
        std::size_t to = 0;
        SUBCASE("back to the safehouse") {}
        SUBCASE("the same raid again") { to = 1; }
        FailureSession session(to);
        SeatUser(session, 0, 1, 371);
        SeatUser(session, 1, 2, 372);
        session.Match().ResourceMut<EndRounds>()->failed = {1, 2};
        CHECK_MESSAGE(session.MovesTo() == std::optional<std::size_t>{to}, "[pvp-res-team-failed] " << session.progress->leg);
        CHECK_MESSAGE(session.progress->expectUsers == both, "[pvp-res-team-failed] all of them");
    }
    SUBCASE("set off from the safehouse") {
        FailureSession session(2, 0, 1);
        session.Connect(0, 1);
        REQUIRE(session.FramesUntil([&] { return PlayersOf(session.Match(), 1) == 1; }));
        session.Match().ResourceMut<PW::LegEnd>()->ended = true;
        CHECK_MESSAGE(session.MovesTo() == std::optional<std::size_t>{1}, "[pvp-res-team-gate] " << session.progress->leg);
    }
}

TEST_CASE("world: next leg: cooperation: cut off as all failed, the same raid played again: it gets its settlement and plays on, wherever the raid leads otherwise") {
    // The last raid: extracted from, it leads to the safehouse, that takes nothing.
    FailureSession session(2, 2, 3);
    SeatUser(session, 0, 1, 391);
    SeatUser(session, 1, 2, 392);
    session.Match().ResourceMut<EndRounds>()->failed = {1, 2};
    session.Frame(); // settled, the settlement on its way
    session.Close(1);
    REQUIRE(session.MovesTo() == std::optional<std::size_t>{2});
    session.Connect(2, 2);
    REQUIRE(session.FramesUntil([&] { return session.Connected(2); }));
    session.HandIn(2, 392);
    REQUIRE_MESSAGE(session.FramesUntil([&] { return !session.Driver(2).outs.empty(); }, 60), "[pvp-next-failed-again]");
    session.Frames(10);
    CHECK_MESSAGE((session.Driver(2).outs.front().goesOn && session.Driver(2).left == 0), "[pvp-next-failed-again] it is not told to leave");
}

TEST_CASE("world: cooperation: where a failure ends the expedition the match stays as all fail, and each player is told once that it may go; with one out it goes on") {
    FailureSession session(std::nullopt, 1, 3);
    SeatUser(session, 0, 1, 381);
    SeatUser(session, 1, 2, 382);
    SUBCASE("one extracts") {
        session.Match().ResourceMut<EndRounds>()->failed.push_back(1);
        session.Match().ResourceMut<EndRounds>()->users.push_back(2);
        CHECK_MESSAGE(session.MovesTo() == std::optional<std::size_t>{2}, "[pvp-res-team-ends] " << session.progress->leg);
    }
    SUBCASE("all fail") {
        session.Match().ResourceMut<EndRounds>()->failed = {1, 2};
        CHECK_MESSAGE(!session.MovesTo().has_value(), "[pvp-res-team-ends] nowhere to go");
        for (const std::size_t endpoint : {0U, 1U}) {
            CHECK_MESSAGE(session.Driver(endpoint).outs.size() == 1, "[pvp-res-team-ends] settled");
            CHECK_MESSAGE(session.Driver(endpoint).left == 1, "[pvp-res-team-ends-told] " << session.Driver(endpoint).left);
        }
    }
    SUBCASE("all fail, one cut off before its settlement came: back, it gets both") {
        session.Match().ResourceMut<EndRounds>()->failed = {1, 2};
        session.Frame(); // settled, the settlement on its way
        session.Close(1);
        session.Frames(60);
        session.Connect(2, 2);
        REQUIRE(session.FramesUntil([&] { return session.Connected(2); }));
        session.HandIn(2, 382);
        REQUIRE_MESSAGE(session.FramesUntil([&] { return !session.Driver(2).outs.empty(); }, 60), "[pvp-res-team-ends-back]");
        CHECK(session.Driver(2).outs.front().result == PW::RoundResult::Failed);
        session.Frames(30);
        CHECK_MESSAGE(session.Driver(2).left == 1, "[pvp-res-team-ends-back] " << session.Driver(2).left);
        CHECK_MESSAGE(session.progress->moves == 0, "[pvp-res-team-ends-back]");
    }
}

TEST_CASE("world: cooperation: one that is connected and not seated yet is waited for, until its hand-in is late") {
    CoopSession session(2, 2.0);
    SeatUser(session, 0, 1, 311);
    session.Connect(1, 2);
    REQUIRE(session.FramesUntil([&] { return session.Connected(1); }));
    session.Extract(0, 1);
    session.Frames(30);
    CHECK_MESSAGE(session.progress->leg == 0, "[pvp-extract-wait-unseated] user 2 is about to play");
    CHECK_MESSAGE(session.MovedTo(1, 200), "[pvp-extract-wait-unseated] its connection closed: nobody plays");
}

TEST_CASE("world: cooperation: one cut off has its 30 s to come back once the others are settled; with nobody settled the raid goes on") {
    CoopSession session(3);
    const int away = static_cast<int>(session.Match().Resource<PW::GameRules>()->tables.afterExtract.awaySeconds * 1000.0 / 16.0);  // frames of 16 ms
    SeatUser(session, 0, 1, 321);
    SeatUser(session, 1, 2, 322);
    session.Close(1);
    REQUIRE(session.FramesUntil([&] { return Vacant(session.Match(), 2); }, 60));
    SUBCASE("it does not come back: failed after them") {
        session.Extract(0, 1);
        session.Frames(away - 120);
        CHECK_MESSAGE((session.progress->leg == 0 && Vacant(session.Match(), 2)), "[pvp-extract-away-awaited]");
        REQUIRE_MESSAGE(session.MovedTo(1, 180), "[pvp-extract-wait-away] it is not waited for any longer");
        CHECK_MESSAGE(session.seats->Left(2), "[pvp-extract-wait-away] failed: it does not come back to its player");
        CHECK(session.progress->expectUsers == std::vector<std::uint64_t>{1});
    }
    SUBCASE("it comes back in time") {
        session.Extract(0, 1);
        bool waiting = true;
        SUBCASE("the other waits") {}
        SUBCASE("the other has left: nobody waits") {
            waiting = false;
            session.Close(0);
        }
        session.Frames(away / 2);
        session.Connect(2, 2);
        REQUIRE_MESSAGE(session.FramesUntil([&] { return session.Connected(2); }), "[pvp-extract-away-back] waiting " << waiting);
        session.HandIn(2, 322);
        session.Frames(away);
        CHECK_MESSAGE((session.progress->leg == 0 && PlayersOf(session.Match(), 2) == 1 && !Vacant(session.Match(), 2)),
                      "[pvp-extract-away-back] it plays on, waiting " << waiting);
        session.Match().ResourceMut<EndRounds>()->users.push_back(2);
        CHECK_MESSAGE(session.MovedTo(1), "[pvp-extract-away-back] then the raid is over");
    }
    SUBCASE("it comes back, has handed nothing in yet and is cut off again: 30 s from then") {
        session.Extract(0, 1);
        session.Frames(away - 300);
        session.Connect(2, 2);
        REQUIRE(session.FramesUntil([&] { return session.Connected(2); }));
        session.Frames(600);
        CHECK_MESSAGE(session.progress->leg == 0, "[pvp-extract-away-unseated] connected: not failed as the first 30 s are over");
        session.Close(2);
        session.Frames(away - 120);
        REQUIRE_MESSAGE((session.progress->leg == 0 && Vacant(session.Match(), 2)), "[pvp-extract-away-again]");
        CHECK_MESSAGE(session.MovedTo(1, 180), "[pvp-extract-away-again]");
    }
    SUBCASE("two cut off one after the other: each its own 30 s") {
        SeatUser(session, 2, 3, 323);
        session.Frames(600);
        session.Close(2);
        session.Extract(0, 1);
        session.Frames(away - 500);
        CHECK_MESSAGE((session.seats->Left(2) && !session.seats->Left(3)), "[pvp-extract-away-each] the first has failed, not the second");
        CHECK_MESSAGE((session.progress->leg == 0 && Vacant(session.Match(), 3)), "[pvp-extract-away-each] the second is waited for");
        REQUIRE_MESSAGE(session.MovedTo(1, 560), "[pvp-extract-away-each]");
        CHECK_MESSAGE(session.seats->Left(3), "[pvp-extract-away-each]");
        CHECK(session.progress->expectUsers == std::vector<std::uint64_t>{1});
    }
    SUBCASE("it is away for longer already: not waited for anew") {
        session.Frames(away + 60);
        REQUIRE_MESSAGE(Vacant(session.Match(), 2), "[pvp-extract-away-long] its seat is kept as long as the other plays");
        session.Match().ResourceMut<EndRounds>()->users.push_back(1);
        CHECK_MESSAGE(session.MovedTo(1), "[pvp-extract-away-long]");
    }
    SUBCASE("the other goes away too") {
        session.Close(0);
        session.Frames(away + 60);
        CHECK_MESSAGE(session.progress->leg == 0, "[pvp-extract-wait-nobody]");
        CHECK_MESSAGE((Vacant(session.Match(), 1) && Vacant(session.Match(), 2)), "[pvp-extract-wait-nobody] their seats are kept");
    }
}

TEST_CASE("world: cooperation: a settled user back in the raid waits there: its connection is not closed for a hand-in that does not come") {
    CoopSession session(3, 1.0);
    SeatUser(session, 0, 1, 331);
    SeatUser(session, 1, 2, 332);
    session.Extract(0, 1);
    session.Close(0);
    session.Connect(2, 1);
    REQUIRE(session.FramesUntil([&] { return session.Connected(2); }));
    session.Frames(150);
    CHECK_MESSAGE(session.Connected(2), "[pvp-extract-wait-no-limit]");
    session.Match().ResourceMut<EndRounds>()->users.push_back(2);
    CHECK_MESSAGE(session.MovedTo(1), "[pvp-extract-wait-no-limit] and it goes on with the others");
    CHECK(session.progress->expectUsers == std::vector<std::uint64_t>{1, 2});
}

TEST_CASE("world: cooperation: a settlement is kept for the legs after it: sent again when asked, never seated again, forgotten once another request comes") {
    CoopSession session(1);
    SeatUser(session, 0, 1, 341);
    session.Home(0, 1);
    // In the safehouse nothing is handed in, but a settlement that did not come is sent again.
    session.HandIn(0, 999);
    session.HandIn(0, 341);
    REQUIRE_MESSAGE(session.FramesUntil([&] { return !session.Driver(0).outs.empty(); }, 60), "[pvp-extract-settled-next-leg]");
    CHECK_MESSAGE(session.Driver(0).outs.size() == 1, "[pvp-extract-settled-next-leg] of that request only");
    CHECK(session.Driver(0).outs.front().request == 341);
    CHECK_FALSE(session.Driver(0).outs.front().items.empty());
    session.SetOff();
    REQUIRE(session.FramesUntil([&] { return session.Connected(0); }));
    session.HandIn(0, 341);
    REQUIRE_MESSAGE(session.FramesUntil([&] { return !session.Driver(0).outs.empty(); }, 60), "[pvp-extract-settled-not-seated]");
    session.Frames(10);
    CHECK_MESSAGE(PlayersOf(session.Match(), 1) == 0, "[pvp-extract-settled-not-seated] the first raid's request seats nobody in the second");
    session.HandIn(0, 342);
    REQUIRE_MESSAGE(session.FramesUntil([&] { return !session.Driver(0).receipts.empty(); }, 60), "[pvp-extract-settled-forgotten]");
    CHECK(PlayersOf(session.Match(), 1) == 1);
    CHECK_MESSAGE(Seated(session.Match()).settledBefore.empty(), "[pvp-extract-settled-forgotten]");
}

TEST_CASE("world: cooperation: one that is not connected as the others set off again does not come in the middle of the raid; its settlement it still gets") {
    CoopSession session(3);
    SeatUser(session, 0, 1, 351);
    SeatUser(session, 1, 2, 352);
    session.Extract(1, 2);
    session.Close(1);
    session.Home(0, 1);
    CHECK_FALSE_MESSAGE(session.seats->Left(2), "[pvp-extract-gone] until then it may come back to the safehouse");
    session.SetOff();
    CHECK_MESSAGE(session.seats->Left(2), "[pvp-extract-gone]");
    CHECK_FALSE(session.seats->Left(1));
    CHECK_MESSAGE(session.seats->Take(3) == object_fps_pvp::match::AdmissionRefusal::LeftMatch, "[pvp-extract-gone] one that never played is refused");
    // It may not have its settlement (it knows only that it was cut off): it asks, is told, and is not seated.
    session.Connect(2, 2);
    REQUIRE_MESSAGE(session.FramesUntil([&] { return session.Connected(2); }), "[pvp-extract-gone-settlement]");
    session.HandIn(2, 352);
    REQUIRE_MESSAGE(session.FramesUntil([&] { return !session.Driver(2).outs.empty(); }, 60), "[pvp-extract-gone-settlement]");
    CHECK(session.Driver(2).outs.front().request == 352);
    CHECK_FALSE(session.Driver(2).outs.front().items.empty());
    CHECK_MESSAGE(session.Driver(2).left == 1, "[pvp-extract-gone-told] with it, that it has left");
    // With another request it asks to play: its connection is closed.
    session.HandIn(2, 353);
    CHECK_MESSAGE(session.FramesUntil([&] { return !session.Connected(2); }, 60), "[pvp-extract-gone]");
    CHECK_MESSAGE((PlayersOf(session.Match(), 2) == 0 && session.Driver(2).receipts.empty()), "[pvp-extract-gone]");
}

TEST_CASE("world: cooperation: the next leg waits until the World has sent every message it holds") {
    CoopSession session(1);
    SeatUser(session, 0, 1, 361);
    K::World& match = session.Match();
    match.ResourceMut<PW::NextLeg>()->due = true;
    match.ResourceMut<N::NetOutbox>()->messages.push_back({});
    const auto held = PW::MoveOnToNextLeg(*session.match, *session.progress);
    REQUIRE(static_cast<bool>(held));
    CHECK_MESSAGE((!*held && session.progress->leg == 0), "[pvp-extract-outbox] one would be lost with the World");
    match.ResourceMut<N::NetOutbox>()->messages.clear();
    const auto moved = PW::MoveOnToNextLeg(*session.match, *session.progress);
    REQUIRE(static_cast<bool>(moved));
    CHECK((*moved && session.progress->leg == 1));
}

// ---- What is inside a container (inventory-i4-data declaration 4.5, 4.8, 4.10; 7.2)

namespace {

// The items at the Match each in one place: an ItemIn whose holder is there, or on the ground.
void CheckPlaces(K::World& match, const std::string& when) {
    CAPTURE(when);
    CHECK_MESSAGE(OrphanItems(match).empty(), "[pvp-i4d-conservation] an item neither held nor on the ground");
    for (const K::EntityId id : match.Entities()) {
        const PW::ItemIn* in = match.Get<PW::ItemIn>(id);
        if (in != nullptr) CHECK_MESSAGE(match.Alive(in->holder), "[pvp-i4d-conservation] an item whose holder is gone: " << id);
    }
}

// A backpack with nails, an AK and a ghost (refused: the fourth in pre-order) inside, the Nailer and a stack around it.
std::vector<PW::CarriedItem> PackedLoadout() {
    return {Entry("nailer_v2", "primary", 12, 0),
            Entry("pack_basic", "backpack", 0, 0, {Entry("nail_ammo", "pack_2", 0, 30), Entry("ghost", "pack_1", 0, 0), Entry("patchwood_ak", "pack_3", 4, 0)}),
            Entry("nail_ammo", "pocket_1", 0, 60), Entry("ghost", "pocket_2", 0, 0)};
}

} // namespace

TEST_CASE("world: hand-in: a tree handed in: the receipt numbers in pre-order; a respawn, a leave and a settlement leave every item in one place") {
    HandInSession session(2);
    // A second pack in a pocket, nails in it.
    std::vector<PW::CarriedItem> loadout = PackedLoadout();
    loadout.push_back(Entry("pack_basic", "pocket_3", 0, 0, {Entry("nail_ammo", "pack_5", 0, 9)}));
    const K::EntityId one = SeatUser(session, 0, 1, 211, loadout);
    const K::EntityId two = SeatUser(session, 1, 2, 212, loadout);
    K::World& match = session.Match();
    REQUIRE(session.Driver(0).receipts.size() == 1);
    const PW::CarriedReceived& receipt = session.Driver(0).receipts.front();
    CHECK(receipt.intact);
    REQUIRE_MESSAGE(receipt.refused.size() == 2, "[pvp-i4d-receipt-index]");
    CHECK_MESSAGE(receipt.refused[0].index == 3U, "[pvp-i4d-receipt-index] the ghost inside the backpack: fourth in pre-order");
    CHECK_MESSAGE(receipt.refused[1].index == 6U, "[pvp-i4d-receipt-index] the ghost after the backpack: past all it holds");
    CHECK_MESSAGE(Items(match) == 2 * 7U, "each player's seven: the Nailer, each pack and what is in it, the stack");
    CheckPlaces(match, "entered");
    // User 1 dies and respawns.
    const std::uint64_t diedAt = TickOf(match);
    match.GetMut<PW::PlayerCombat>(one)->life = object_fps_pvp::sim::LifeState::Dead;
    match.GetMut<PW::PlayerCombat>(one)->respawnTick = diedAt + 8;
    REQUIRE(session.FramesUntil([&] { return match.Get<PW::PlayerCombat>(one)->life == object_fps_pvp::sim::LifeState::Alive; }, 60));
    CHECK(Items(match) == 2 * 7U);
    CheckPlaces(match, "respawned");
    // User 2 leaves: its player departs with all it holds, what is inside its backpack too.
    Leave(match, 2);
    session.Frames(2);
    CHECK(!match.Alive(two));
    CHECK_MESSAGE(Items(match) == 7U, "[pvp-i4d-depart-tree] user 2's seven went");
    CheckPlaces(match, "left");
    // User 1's game ends: what it carries out is the tree, each level in its slots' order, the refused ghost not in it.
    match.ResourceMut<EndRounds>()->users.push_back(1);
    session.Frame();
    CHECK(!match.Alive(one));
    CHECK_MESSAGE(Items(match) == 0U, "[pvp-i4d-depart-tree] settled: all its items went");
    CheckPlaces(match, "settled");
    REQUIRE(session.FramesUntil([&] { return !session.Driver(0).outs.empty(); }, 30));
    const PW::CarriedOut& out = session.Driver(0).outs.front();
    REQUIRE(out.refused.size() == 2);
    CHECK(out.refused[0].index == 3U);
    CHECK(out.refused[1].index == 6U);
    const std::vector<PW::CarriedItem> expected = {
        Entry("nailer_v2", "primary", 12, 0), Entry("nail_ammo", "pocket_1", 0, 60), Entry("pack_basic", "pocket_3", 0, 0, {Entry("nail_ammo", "pack_5", 0, 9)}),
        Entry("pack_basic", "backpack", 0, 0, {Entry("nail_ammo", "pack_2", 0, 30), Entry("patchwood_ak", "pack_3", 4, 0)})};
    CHECK_MESSAGE(out.items == expected, "[pvp-i4d-carried-out-tree] [pvp-pack-full-carried]");
}

namespace {

// The holder at the top of an item's tree (a player or a corpse; 0: on the ground).
K::EntityId RootOf(K::World& world, K::EntityId item) {
    K::EntityId root = 0;
    for (const PW::ItemIn* in = world.Get<PW::ItemIn>(item); in != nullptr; in = world.Get<PW::ItemIn>(in->holder)) root = in->holder;
    return root;
}

} // namespace

// Conservation with deaths and departures (inventory-i4-death declaration 7.2): four users on the field play a seeded
// random sequence of deaths (a fall), LeaveMatch, connections that end and come back with another request (refused to
// come back), and settlements (EndRound), with the death rules keeping the items on the player or leaving a corpse; and the
// same with rounds that fail among them (pvp-extraction-loop declaration J4), a sequence of its own: a failed user does
// not come back, so that one need not get to a refusal. Every frame each item is in one place (ItemIn or OnGround), its holder there; an item leaves the World only with its player:
// settled, or (where the rules keep the items on the player) left as dead; where the rules leave a corpse, an item of a
// player that left is on a corpse.
TEST_CASE("world: hand-in: conservation over random deaths, leaves, refusals and settlements, keeping the items or leaving corpses") {
    for (const auto& [corpses, failing] : {std::pair{false, false}, {true, false}, {false, true}, {true, true}}) {
        CAPTURE(corpses);
        CAPTURE(failing);
        HandInSession session(4, corpses ? FieldLeavesCorpses() : HoldContent(30.0));
        K::World& match = session.Match();
        for (std::size_t i = 0; i < 4; ++i) SeatUser(session, i, i + 1, 400 + i);
        std::mt19937 random(corpses ? 50U : 46U);
        std::map<std::size_t, std::uint64_t> comingBack;  // endpoint -> the other request it hands in once connected
        std::set<std::uint64_t> closed;
        std::uint64_t nextRequest = 500;
        std::size_t deaths = 0;
        std::size_t leaves = 0;
        std::size_t refusals = 0;
        std::size_t settlements = 0;
        std::size_t failures = 0;
        std::set<std::uint64_t> failed;  // users whose round failed: where corpses are left, none of their items goes
        for (int frame = 0; frame < 900; ++frame) {
            // Where each item is before the frame.
            // Where each item is before the frame: the user of the player at the top of its tree (0: a corpse, the
            // ground).
            std::map<K::EntityId, std::uint64_t> userBefore;
            for (const K::EntityId id : match.Keys<PW::Item>()) {
                const PW::Owner* owner = match.Get<PW::Owner>(RootOf(match, id));
                userBefore[id] = owner != nullptr ? owner->userId : 0;
            }
            const std::size_t endpoint = random() % 4;
            const std::uint64_t user = endpoint + 1;
            const K::EntityId player = PlayerOf(match, user);
            bool controlled = false;
            for (const auto& [peer, held] : Seated(match).byPeer) controlled = controlled || (player != 0 && held == player);
            switch (random() % 40) {
            case 0:
                if (player != 0 && match.Get<PW::PlayerCombat>(player)->life == object_fps_pvp::sim::LifeState::Alive) {
                    match.GetMut<PW::PlayerBody>(player)->feet.y = match.Resource<PW::GameRules>()->arena.killHeight - 1.0F;
                    ++deaths;
                }
                break;
            case 1:
                if (controlled && !comingBack.contains(endpoint)) {
                    Leave(match, user);
                    ++leaves;
                }
                break;
            case 2:
                if (controlled && !closed.contains(user) && session.clients[endpoint]) {
                    session.Close(endpoint);
                    closed.insert(user);
                }
                break;
            case 3:
                if (closed.contains(user) && !comingBack.contains(endpoint) && Vacant(match, user)) {
                    session.Connect(endpoint, user);
                    comingBack[endpoint] = nextRequest++;
                }
                break;
            case 4:
                if (controlled) {
                    match.ResourceMut<EndRounds>()->users.push_back(user);
                    ++settlements;
                }
                break;
            case 5:
                if (failing && player != 0) {
                    match.ResourceMut<EndRounds>()->failed.push_back(user);
                    failed.insert(user);
                    ++failures;
                }
                break;
            default: break;
            }
            for (auto it = comingBack.begin(); it != comingBack.end();) {
                if (session.clients[it->first] && session.Connected(it->first)) {
                    session.HandIn(it->first, it->second);
                    ++refusals;
                    it = comingBack.erase(it);
                } else {
                    ++it;
                }
            }
            session.Frame();
            for (const K::EntityId id : match.Keys<PW::Item>()) {
                const PW::ItemIn* in = match.Get<PW::ItemIn>(id);
                const bool ground = match.Get<PW::OnGround>(id) != nullptr;
                REQUIRE_MESSAGE((in != nullptr) != ground, "[pvp-i4death-conservation] one place, item " << id << ", frame " << frame);
                if (in != nullptr) REQUIRE_MESSAGE(match.Alive(in->holder), "[pvp-i4death-conservation] its holder there, item " << id << ", frame " << frame);
            }
            for (const auto& [id, owner] : userBefore) {
                if (match.Alive(id)) continue;
                REQUIRE_MESSAGE(owner != 0, "[pvp-i4death-conservation] only a player's items leave the World, item " << id << ", frame " << frame);
                const bool settled = Seated(match).settled.contains(owner);
                const bool leftAsDead = !corpses && session.seats->Left(owner);
                CHECK_MESSAGE(!(corpses && failed.contains(owner)), "[pvp-extract-conservation] a failed player's item " << id << " gone, frame " << frame);
                CHECK_MESSAGE((settled || leftAsDead), "[pvp-i4death-conservation] item " << id << " gone with user " << owner << ", frame " << frame);
            }
        }
        // The sequence did what it is for (seed-fixed: a change of the rules that stops one of these shows here).
        CHECK(deaths > 0);
        CHECK(leaves > 0);
        if (!failing) CHECK(refusals > 0);
        CHECK(settlements > 0);
        if (failing) CHECK(failures > 0);
        if (corpses) CHECK_MESSAGE(!match.Keys<PW::Corpse>().empty(), "[pvp-i4death-conservation] corpses left");
        CHECK(OrphanItems(match).empty());
    }
}

TEST_CASE("world: item requests: the codecs read back what they write; an operation or a refusal the reader does not know does not read") {
    const PW::ItemRequest request{0xFEDCBA9876543210ULL, PW::ItemOp{PW::ItemOpKind::Split, 41, 42, 3, 7}};
    PW::ItemRequest back;
    CHECK_MESSAGE((RoundTrip(PW::ItemRequestCodec(), request, back) && back == request), "[pvp-i4m-wire-round-trip] the request");
    const PW::ItemRequest stow{12, PW::ItemOp{PW::ItemOpKind::Stow, 41, 42, 0, 0xFFFFFFFFU}};
    CHECK_MESSAGE((RoundTrip(PW::ItemRequestCodec(), stow, back) && back == stow), "[pvp-stow-wire] a stow, any count: the rules say what is too many");
    const PW::ItemRequest use{13, PW::ItemOp{PW::ItemOpKind::Use, 41, 0, 0, 0}};
    CHECK_MESSAGE((RoundTrip(PW::ItemRequestCodec(), use, back) && back == use), "[pvp-use-wire] a use");
    // An end without Use is told so as it connects (the version is in the registration's hash: [nc-hash], [nc-mismatch]).
    CHECK_MESSAGE((PW::ItemRequestCodec().version == 5 && PW::ItemRequestResultCodec().version == 2), "[pvp-stash-wire] other versions than before what crosses the World's edge");
    const std::vector<PW::CarriedItem> packed = {Entry("pack_basic", "backpack", 0, 0, {Entry("nailer_v2", "pack_2", 7, 0), Entry("nail_ammo", "pack_3", 0, 60)}), Entry("nail_ammo", "", 0, 1)};
    const PW::ItemRequest away{14, {.kind = PW::ItemOpKind::PutAway}, 0x80000001U, {{41, 0}, {0xFEDCBA9876543210ULL, 0xFFFFFFFFU}}, {}};
    CHECK_MESSAGE((RoundTrip(PW::ItemRequestCodec(), away, back) && back == away), "[pvp-stash-wire] the parts put away, and the World");
    for (const PW::ItemOpKind kind : {PW::ItemOpKind::TakeOut, PW::ItemOpKind::Give}) {
        const PW::ItemRequest brings{15, {.kind = kind, .holder = 42, .slot = 3}, 2, {}, packed};
        CHECK_MESSAGE((RoundTrip(PW::ItemRequestCodec(), brings, back) && back == brings), "[pvp-stash-wire] what is brought, with what is in it");
    }
    const PW::ItemRequest trade{15, {.kind = PW::ItemOpKind::Give}, 2, {{41, 0}, {42, 120}}, packed};
    CHECK_MESSAGE((RoundTrip(PW::ItemRequestCodec(), trade, back) && back == trade), "[pvp-stash-wire] a trade: what it takes and what it brings");
    const PW::ItemRequestResult returns{0, 16, PW::ItemRefusal::BadItem, 0, packed};
    PW::ItemRequestResult returned;
    CHECK_MESSAGE((RoundTrip(PW::ItemRequestResultCodec(), returns, returned) && returned == returns), "[pvp-stash-wire] what goes back");
    // One deeper than the wire carries does not read (the writer writes what it is given).
    std::vector<PW::CarriedItem> deep;
    for (std::size_t depth = 0; depth < PW::kMaxCarriedDepth; ++depth) deep = {Entry("pouch", "p1", 0, 0, deep)};
    CHECK_MESSAGE(RoundTrip(PW::ItemRequestCodec(), PW::ItemRequest{17, {.kind = PW::ItemOpKind::Give}, 0, {}, deep}, back), "[pvp-stash-wire] as deep as a tree goes");
    deep = {Entry("pouch", "p1", 0, 0, deep)};
    CHECK_FALSE_MESSAGE(RoundTrip(PW::ItemRequestCodec(), PW::ItemRequest{17, {.kind = PW::ItemOpKind::Give}, 0, {}, deep}, back), "[pvp-stash-wire] deeper");
    CHECK_FALSE_MESSAGE(RoundTrip(PW::ItemRequestResultCodec(), PW::ItemRequestResult{0, 17, std::nullopt, 0, deep}, returned), "[pvp-stash-wire] deeper");
    for (const PW::ItemRefusal refused : {PW::ItemRefusal::NoPlayer, PW::ItemRefusal::BadCount, PW::ItemRefusal::NotRevealed, PW::ItemRefusal::NotEmpty,
                                         PW::ItemRefusal::NotAllowedHere, PW::ItemRefusal::HandsBusy, PW::ItemRefusal::UseDoesNothing}) {
        const PW::ItemRequestResult result{0, 9, refused, 0};
        PW::ItemRequestResult resultBack;
        CHECK_MESSAGE((RoundTrip(PW::ItemRequestResultCodec(), result, resultBack) && resultBack == result), "[pvp-i4m-wire-round-trip] a refusal");
    }
    const PW::ItemRequestResult done{0, 10, std::nullopt, 5};
    PW::ItemRequestResult doneBack{0, 0, PW::ItemRefusal::Gone, 0};
    CHECK_MESSAGE((RoundTrip(PW::ItemRequestResultCodec(), done, doneBack) && doneBack == done), "[pvp-i4m-wire-round-trip] done, with what was left");
    // The Peer is the recipient's: not on the wire.
    PW::ItemRequestResult peerBack;
    REQUIRE(RoundTrip(PW::ItemRequestResultCodec(), PW::ItemRequestResult{77, 1, std::nullopt, 0}, peerBack));
    CHECK(peerBack.peer == 0);

    // A kind past the last, a refusal past the last (0 says none, a refusal is its value plus one), do not read.
    const auto withByte = [](const auto& codec, const auto& message, const std::size_t at, const std::byte value) {
        std::vector<std::byte> bytes;
        N::NetWriter writer(bytes);
        codec.encode(writer, message);
        bytes.at(at) = value;
        N::NetReader reader(bytes);
        auto read = message;
        return codec.decode(reader, read);
    };
    // The kinds' numbers as they are, not kItemOpKinds: a count that is one too high would read a kind nothing carries out.
    CHECK_MESSAGE(withByte(PW::ItemRequestCodec(), request, 8, std::byte{7}), "the byte after the number is the kind");
    CHECK_MESSAGE(!withByte(PW::ItemRequestCodec(), request, 8, std::byte{8}), "[pvp-i4m-wire-unknown] an unknown kind");
    CHECK_MESSAGE(withByte(PW::ItemRequestResultCodec(), done, 8, std::byte{PW::kItemRefusals}), "the byte after the number is the refusal");
    CHECK_MESSAGE(!withByte(PW::ItemRequestResultCodec(), done, 8, std::byte{PW::kItemRefusals + 1}), "[pvp-i4m-wire-unknown] an unknown refusal");
    CHECK_MESSAGE(static_cast<unsigned>(PW::ItemRefusal::NotRevealed) == 11U, "[pvp-i4s-wire-refusal] NotRevealed came after the others");
    CHECK_MESSAGE(static_cast<unsigned>(PW::ItemRefusal::NotEmpty) == 13U, "[pvp-pack-not-empty] added last: the others' numbers stay");
    CHECK_MESSAGE(static_cast<unsigned>(PW::ItemRefusal::NotAllowedHere) == 14U, "[pvp-act-refusal] and after it");
    CHECK_MESSAGE((static_cast<unsigned>(PW::ItemRefusal::HandsBusy) == 15U && static_cast<unsigned>(PW::ItemRefusal::UseDoesNothing) == 16U), "[pvp-use-wire] and after it");
    CHECK_MESSAGE((static_cast<unsigned>(PW::ItemRefusal::OtherLeg) == 17U && static_cast<unsigned>(PW::ItemRefusal::BadItem) == 18U), "[pvp-stash-wire] and after it");
    // None is the byte 0, whatever refusals there are.
    std::vector<std::byte> bytes;
    N::NetWriter writer(bytes);
    PW::ItemRequestResultCodec().encode(writer, done);
    CHECK_MESSAGE(bytes.at(8) == std::byte{0}, "[pvp-i4m-wire-done-zero] none refused: 0");
    PW::ItemRequestResult first{0, 10, PW::ItemRefusal::NoPlayer, 0};
    bytes.clear();
    PW::ItemRequestResultCodec().encode(writer, first);
    CHECK_MESSAGE(bytes.at(8) == std::byte{1}, "[pvp-i4m-wire-done-zero] the first refusal: 1");
}

TEST_CASE("world: search: the codec reads back what it writes") {
    // What was revealed has no wire form (inventory-i4-ui Q4: it is sent as the items).
    const PW::Searching searching{0x0102030405060708ULL, 0x1112131415161718ULL};
    PW::Searching searchingBack;
    CHECK_MESSAGE((RoundTrip(PW::SearchingCodec(), searching, searchingBack) && searchingBack == searching), "[pvp-i4s-wire-round-trip] Searching");
}

TEST_CASE("world: item requests: a step queue gives what was put, in order, and only once") {
    PW::StepQueue<int> queue;
    CHECK(queue.Empty());
    queue.Put(3);
    queue.Put(1);
    CHECK(!queue.Empty());
    CHECK_MESSAGE((queue.TakeAll() == std::vector<int>{3, 1}), "[i4q-step-queue] in the order put");
    CHECK_MESSAGE(queue.Empty(), "[i4q-step-queue] all taken: nothing left");
    CHECK_MESSAGE(queue.TakeAll().empty(), "[i4q-step-queue] taken once");
}

TEST_CASE("world: item requests: the record keeps each user's latest 256 results, the oldest dropped first") {
    PW::ItemRequestRecord record;
    record.Keep(1, {500, PW::ItemRefusal::SlotTaken, 0});
    record.Keep(2, {500, std::nullopt, 3});
    REQUIRE(record.Find(1, 500) != nullptr);
    CHECK(record.Find(1, 500)->refused == PW::ItemRefusal::SlotTaken);
    CHECK_MESSAGE(record.Find(2, 500)->left == 3U, "each user its own numbers");
    CHECK(record.Find(1, 501) == nullptr);
    for (std::uint64_t n = 0; n < PW::kItemRequestsKept - 1; ++n) record.Keep(1, {1000 + n, std::nullopt, 0});
    CHECK_MESSAGE(record.Find(1, 500) != nullptr, "[pvp-i4m-ledger-keep] 256 kept");
    record.Keep(1, {9999, std::nullopt, 0});
    CHECK_MESSAGE(record.Find(1, 500) == nullptr, "[pvp-i4m-ledger-keep] the 257th drops the oldest");
    CHECK(record.Find(1, 1000) != nullptr);
    CHECK(record.Find(2, 500) != nullptr);
}
