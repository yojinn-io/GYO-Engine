// A Match that plays another arena and stage in the same process: the test switches the leg it holds and replaces the
// Match's World between two frames, twice (A, B, A); its Clients follow on their connections. What stays and what is
// new after each replacement: the Peers and players, the seats, the admission, the legs and the match's id, the
// Clients' connections, the World generations, and the spawns a Client refused while it still had the older World.

#include "GateSupport.hpp"
#include "PortalRoomSupport.hpp"
#include "WorldTestSupport.hpp"

#include "object_fps_pvp/match/AdmissionRefusal.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace {

using namespace object_fps_pvp::test;
namespace M = object_fps_pvp::match;

constexpr std::uint64_t kMatchId = 0x1e95'c0de'2026'1209ULL;

Leg Safehouse() { return {SafehouseArena(), Stage("safehouse")}; }
// The leg switch by itself: nobody hands anything in, so the safehouse takes nothing here (the shipped one does).
std::shared_ptr<const PW::GameContent> SafehouseTakingNothing(const std::shared_ptr<const PW::GameContent>& content = ShippedContent()) {
    return SafehouseEntering(object_fps_pvp::sim::CarriedEntry::None, content);
}
Leg Corners() { return {BareArena(), Stage("training")}; }

// What a test writes into a Client World as net would: a notice that the Match World it mirrors was replaced, and the
// leg of a Match World (each written once, at the World's next frame).
struct Told final {
    std::optional<std::uint32_t> replaced;
    std::optional<N::FromServerWorld<PW::WorldLeg>> leg;
};
struct ToldKept final {
    static constexpr bool kInSummary = false;
    std::shared_ptr<Told> told;
};
K::SystemResult WriteTold(K::Res<ToldKept> kept, K::MessageWriter<N::ServerWorldReplaced> replaced,
                          K::MessageWriter<N::FromServerWorld<PW::WorldLeg>> legs) {
    if (const auto generation = std::exchange(kept->told->replaced, std::nullopt)) replaced.Send(N::ServerWorldReplaced{*generation});
    if (auto leg = std::exchange(kept->told->leg, std::nullopt)) legs.Send(std::move(*leg));
    return {};
}
std::function<void(O::WorldDescription&)> Telling(std::shared_ptr<Told> told) {
    return [told = std::move(told)](O::WorldDescription& world) {
        world.build = [inner = std::move(world.build)](O::WorldSetup& setup) {
            inner(setup);
            setup.Registrar().Resource<ToldKept>({.name = "test.ToldKept"});
            K::SystemOptions write;
            write.name = "test.WriteTold";
            K::Mount mount;
            mount.schedule = std::string(O::DefaultSchedules::frame);
            mount.stage = std::string(O::DefaultSchedules::preUpdate);
            write.mounts.push_back(std::move(mount));
            setup.Registrar().AddSystem<&WriteTold>(std::move(write));
        };
        world.prepare.push_back([told](K::World& w) -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
            w.SetResource(ToldKept{told});
            return {};
        });
    };
}
PW::WorldLeg LegTold(const PW::GameContent& content, const Leg leg) {
    return PW::WorldLeg{0, content.arenas[leg.arena].id, content.rules.teamRules[0].id, content.rules.stages[leg.stage].id};
}

std::uint64_t SpawnsRejected(K::World& world) {
    return world.Resource<N::NetReplicaState>()->drops[static_cast<std::size_t>(N::ReplicaDrop::SpawnRejected)];
}

std::vector<std::uint64_t> PeerUsers(K::World& world) {
    std::vector<std::uint64_t> users;
    for (const K::EntityId id : world.Entities()) {
        if (const auto* peer = world.Get<N::Peer>(id)) users.push_back(peer->userId);
    }
    std::sort(users.begin(), users.end());
    return users;
}

std::size_t PlayersOf(K::World& world, const std::uint64_t userId) {
    std::size_t count = 0;
    for (const K::EntityId id : world.Entities()) {
        const PW::Owner* owner = world.Get<PW::Owner>(id);
        count += owner != nullptr && owner->userId == userId ? 1 : 0;
    }
    return count;
}

// The player the Peer of a user controls (0: none).
K::EntityId ControlledBy(K::World& world, const std::uint64_t userId) {
    for (const K::EntityId id : world.Entities()) {
        const auto* peer = world.Get<N::Peer>(id);
        const auto* controls = world.Get<N::PeerControls>(id);
        if (peer != nullptr && controls != nullptr && peer->userId == userId) return controls->entity;
    }
    return 0;
}

std::set<K::EntityId> With(K::World& world, const auto has) {
    std::set<K::EntityId> ids;
    for (const K::EntityId id : world.Entities()) {
        if (has(world, id)) ids.insert(id);
    }
    return ids;
}

std::set<K::EntityId> Players(K::World& world) {
    return With(world, [](K::World& w, const K::EntityId id) { return w.Get<PW::Owner>(id) != nullptr; });
}

std::set<K::EntityId> PlacedOf(K::World& world) {
    return With(world, [](K::World& w, const K::EntityId id) { return w.Get<N::Placed>(id) != nullptr; });
}

// The players a user's Client is sent (ShowPlayers): before the start only its own, from the start every one.
std::set<K::EntityId> SeenBy(K::World& match, const std::uint64_t user) {
    if (match.Resource<PW::MatchInfo>()->phase == PW::MatchPhase::Playing) return Players(match);
    return {PlayerOf(match, user)};
}

// A Client's connection as its Product's NetService has it: the id the server gave and the salt of its handshake.
struct ConnectionSeen final {
    std::uint32_t id = 0;
    std::uint64_t salt = 0;
    friend bool operator==(const ConnectionSeen&, const ConnectionSeen&) = default;
};

std::optional<ConnectionSeen> ConnectionOf(O::Product& client) {
    const N::ClientSession* session = client.Buffer().Find<N::NetService>()->Client();
    if (session == nullptr || !session->Accepted()) return std::nullopt;
    return ConnectionSeen{session->Accepted()->connectionId, session->Accepted()->salt};
}

// When a Client replaces its World after it is told the Match's was replaced: in the frame it is told, frames later,
// or never (it keeps the older World). It replaces it once its World knows the leg to build the game on again
// (world::LegFollow::moveTo: the leg each Match World told it, WorldLeg).
struct Follow final {
    int afterFrames = 0;
    bool never = false;
};

// A Match on the leg the test holds, with up to four Clients (users 1 to 4, each on its own memory link with a fixed
// delay of two Advance calls each way), each on a leg of its own; one frame each a step. Or a Match on an expedition of
// a content (safehouse phase 2 E2): its program moves on to the next leg after each frame (PW::MoveOnToNextLeg), and the
// test's leg follows the progress.
struct LegSession {
    std::shared_ptr<N::NetTime> clock = std::make_shared<N::NetTime>(0);
    std::shared_ptr<const PW::GameContent> content = SafehouseTakingNothing();
    std::shared_ptr<PW::Seats> seats;
    std::shared_ptr<Leg> leg;
    std::shared_ptr<PW::ExpeditionProgress> progress;
    // The step the next leg was due: the Match's players and their connections then (EndLeg ended nobody's game when
    // they are all still there).
    struct Due final {
        std::size_t players = 0;
        std::size_t controlled = 0;
    };
    std::vector<Due> dues;
    // Each user's input for every step (none: it sends none).
    std::map<std::uint64_t, PW::PlayerInput> inputs;
    std::vector<std::pair<N::MemoryLink, N::MemoryLink>> links;
    std::unique_ptr<O::Product> match;
    struct Client {
        std::shared_ptr<Leg> leg;
        std::shared_ptr<LegsTold> told = std::make_shared<LegsTold>();
        std::unique_ptr<O::Product> product;
        // The told generations the Client has followed, and the frame it is to follow the next at.
        std::size_t followed = 0;
        std::optional<int> followAt;
        // For each replacement: the frames between being told the Match's World was replaced and knowing its leg.
        std::vector<int> waited;
        // Spawns refused by its Worlds before the current one.
        std::uint64_t rejectedBefore = 0;
    };
    std::array<Client, 4> clients;
    Follow follow;
    int frame = 0;
    // The program does not move on (a program that moves on later): the Match's World stays.
    bool holdMove = false;

    LegSession(const Leg first, const std::uint32_t capacity, std::vector<std::uint64_t> expectUsers, const Follow how = {})
        : seats(std::make_shared<PW::Seats>(capacity)), leg(std::make_shared<Leg>(first)), follow(how) {
        const auto onLeg = [legOf = LegOf(leg)](PW::WorldOptions& options) {
            legOf(options);
            options.matchId = kMatchId;
        };
        Build(std::move(expectUsers), onLeg);
    }
    // On the expedition of content, from its first leg, waiting for expectUsers.
    LegSession(std::shared_ptr<const PW::GameContent> legs, const std::size_t expedition, const std::uint32_t capacity,
               std::vector<std::uint64_t> expectUsers)
        : content(std::move(legs)), seats(std::make_shared<PW::Seats>(capacity)),
          progress(std::make_shared<PW::ExpeditionProgress>(PW::ExpeditionProgress{expedition, 0, std::move(expectUsers)})) {
        leg = std::make_shared<Leg>(Current());
        Build({}, [progress = progress](PW::WorldOptions& options) {
            options.expedition = progress;
            options.matchId = kMatchId;
        });
    }
    void Build(std::vector<std::uint64_t> expectUsers, const std::function<void(PW::WorldOptions&)>& options) {
        std::vector<N::MemoryLink> serverEnds;
        for (std::size_t i = 0; i < clients.size(); ++i) {
            N::MemoryLinkSettings settings;
            settings.seed = 90 + i;
            settings.aToB.fixedDelaySteps = 2;
            settings.bToA.fixedDelaySteps = 2;
            links.push_back(N::MemoryLink::Pair(settings));
            serverEnds.push_back(links.back().first);
        }
        match = BuildMatch(content, std::make_shared<HubLink>(serverEnds), seats, Reader(), 0, std::move(expectUsers), 60, Survival(), {},
                           LoadoutForUsers(), options);
    }
    // The progress's leg.
    // The leg of the progress (a session on an expedition).
    Leg Current() const {
        REQUIRE(progress != nullptr);
        const PW::ExpeditionContent::Leg& at = content->expeditions[progress->expedition].legs[progress->leg];
        return {at.arena, at.stage};
    }
    std::function<N::NetTime()> Reader() const {
        return [c = clock] { return *c; };
    }
    K::World& Match() { return GameWorld(*match); }
    Client& Of(const std::uint64_t user) { return clients[static_cast<std::size_t>(user - 1)]; }
    K::World& ClientWorld(const std::uint64_t user) { return GameWorld(*Of(user).product); }
    std::uint64_t Rejected(const std::uint64_t user) { return Of(user).rejectedBefore + SpawnsRejected(ClientWorld(user)); }

    // User user's Client connects, on the Match's leg now (a Client of the user before it is gone, with what it counted).
    void Connect(const std::uint64_t user) {
        Client& client = Of(user);
        client = Client{};
        client.leg = std::make_shared<Leg>(*leg);
        client.product = BuildClient(content, std::make_shared<N::MemoryLink>(links[static_cast<std::size_t>(user - 1)].second), user,
                                     Reader(), 0, Survival(), NotingLegs(client.told), 0, LegOf(client.leg));
    }
    // User user's Client closes (its window closes): the Match sees the connection end at once.
    void Close(const std::uint64_t user) {
        auto* service = Of(user).product->Buffer().Find<N::NetService>();
        service->Close();
        service->Flush(service->Now(), N::Stamp{});
        Of(user).product.reset();
    }
    // The Match plays next from its next frame on: its World replaced between two frames (the new World tells each Peer
    // its leg).
    void SwitchMatch(const Leg next) {
        *leg = next;
        REQUIRE(static_cast<bool>(match->ReplaceWorld("Game", {})));
    }
    // The leg the Client's World is to build the game on again (none: it follows the Match World it mirrors).
    std::optional<Leg> MoveTo(const std::uint64_t user) {
        const PW::LegFollow* legFollow = ClientWorld(user).Resource<PW::LegFollow>();
        if (legFollow == nullptr || !legFollow->moveTo) return std::nullopt;
        const std::optional<Leg> next = LegNamed(*content, *legFollow->moveTo);
        REQUIRE_MESSAGE(next.has_value(), "the Match moved on to a leg of the test's content");
        return next;
    }
    // A Client replaces its World with one on a leg (the same connection target: it keeps the connection).
    static void Replace(Client& client, const Leg next) {
        client.rejectedBefore += SpawnsRejected(GameWorld(*client.product));
        *client.leg = next;
        REQUIRE(static_cast<bool>(client.product->ReplaceWorld("Game", {})));
    }
    void Frame() {
        for (const auto& [user, input] : inputs) {
            if (!Of(user).product) continue;
            if (auto* local = N::LocalInput<PW::PlayerInput>(ClientWorld(user))) {
                const auto target = static_cast<std::uint32_t>(TickOf(ClientWorld(user)) + 1);
                local->Set(target, input, N::ViewTime{target, 0});
            }
        }
        REQUIRE(static_cast<bool>(match->RunFrame()));
        if (progress && !holdMove) {
            if (const PW::NextLeg* next = Match().Resource<PW::NextLeg>(); next != nullptr && next->due) {
                dues.push_back(Due{Players(Match()).size(), Match().Resource<PW::SeatedPlayers>()->byPeer.size()});
            }
            auto moved = PW::MoveOnToNextLeg(*match, *progress);
            REQUIRE(static_cast<bool>(moved));
            if (*moved) *leg = Current();
        }
        for (std::uint64_t user = 1; user <= clients.size(); ++user) {
            Client& client = Of(user);
            if (!client.product) continue;
            REQUIRE(static_cast<bool>(client.product->RunFrame()));
            if (follow.never) continue;
            // Told the Match's World was replaced, or a World that mirrors none told a newest Match World on another leg.
            const std::optional<Leg> next = MoveTo(user);
            if ((client.told->generations.size() > client.followed || next) && !client.followAt) client.followAt = frame + follow.afterFrames;
            if (!client.followAt || *client.followAt > frame || !next) continue;
            client.waited.push_back(frame - *client.followAt);
            client.followed = client.told->generations.size();
            client.followAt.reset();
            Replace(client, *next);
        }
        for (auto& link : links) link.first.Advance();
        *clock += Ms(16);
        ++frame;
    }
    void Frames(const int n) {
        for (int i = 0; i < n; ++i) Frame();
    }
    bool FramesUntil(const std::function<bool()>& done, const int most) {
        for (int i = 0; i < most && !done(); ++i) Frame();
        return done();
    }
};

// What the test reads off the Match and a Client once the Client is on the Match's leg.
void CheckOnLeg(LegSession& s, const std::vector<std::uint64_t>& users, const Leg leg, const char* when) {
    CAPTURE(when);
    const auto& content = *ShippedContent();
    K::World& match = s.Match();
    CHECK_MESSAGE(PeerUsers(match) == users, "[pvp-leg-peers] each connected user has one Peer in the new World");
    for (const std::uint64_t user : users) {
        CAPTURE(user);
        CHECK_MESSAGE(PlayersOf(match, user) == 1, "[pvp-leg-peers] and one player");
        const K::EntityId player = PlayerOf(match, user);
        CHECK_MESSAGE((player != 0 && ControlledBy(match, user) == player), "[pvp-leg-peers] his Peer controls it");
        K::World& client = s.ClientWorld(user);
        const PW::MatchInfo& info = *client.Resource<PW::MatchInfo>();
        const std::optional<std::uint32_t> mirrored = client.Resource<N::NetReplicaState>()->generation;
        const auto& known = client.Resource<PW::KnownLegs>()->byGeneration;
        const auto told = mirrored ? known.find(*mirrored) : known.end();
        REQUIRE_MESSAGE(told != known.end(), "[pvp-leg-info] the Client is told the leg of the Match World it mirrors");
        CHECK_MESSAGE(told->second.SameLeg(match.Resource<PW::ThisLeg>()->leg), "[pvp-leg-info] the Match World's own leg");
        CHECK_MESSAGE(LegNamed(content, client.Resource<PW::ThisLeg>()->leg) == std::optional<Leg>(leg),
                      "[pvp-leg-info] the Client's World is built on the new arena and stage");
        CHECK_MESSAGE(info.arenaDigest == match.Resource<PW::MatchInfo>()->arenaDigest, "[pvp-leg-info] and its digests");
        CHECK_MESSAGE(info.sceneDigest == match.Resource<PW::MatchInfo>()->sceneDigest, "[pvp-leg-info] and its digests");
        CHECK_MESSAGE(info.matchId == kMatchId, "[pvp-leg-match-id] the match's id stays: " << info.matchId);
        CHECK_MESSAGE(client.Resource<PW::ContentMismatch>()->kind == PW::MismatchKind::None, "[pvp-leg-info] the Client plays the Match's");
        CHECK_MESSAGE(Players(client) == SeenBy(match, user), "[pvp-leg-resync] the Client is sent the Match's players again");
        CHECK_MESSAGE(PlacedOf(client) == PlacedOf(match), "[pvp-leg-resync] and its furnishing");
        CHECK_MESSAGE(PW::OwnPlayer(client) == player, "[pvp-leg-peers] the Client has its own player back");
    }
    CHECK(LegNamed(content, match.Resource<PW::ThisLeg>()->leg) == std::optional<Leg>(leg));
    CHECK(match.Resource<PW::MatchInfo>()->matchId == kMatchId);
}

// Why the Match and the Clients of users are not all on the Match's leg yet (empty: they are): the Worlds generated,
// each Client's World built on the Match's leg, its own player the one the Match gave it, the Match's players there.
std::string NotOn(LegSession& s, const std::vector<std::uint64_t>& users) {
    if (s.match->Generating("Game")) return "the Match generates";
    for (const std::uint64_t user : users) {
        const std::string who = "user " + std::to_string(user) + ": ";
        LegSession::Client& client = s.Of(user);
        if (client.product->Generating("Game")) return who + "generates";
        if (client.leg->arena != s.leg->arena || client.leg->stage != s.leg->stage) return who + "World on another leg";
        K::World& world = GameWorld(*client.product);
        if (PW::OwnPlayer(world) == 0) return who + "no own player";
        if (PW::OwnPlayer(world) != PlayerOf(s.Match(), user)) return who + "own player not the Match's";
        if (Players(world) != SeenBy(s.Match(), user)) {
            std::string ids = who + "players differ: the Client's";
            for (const K::EntityId id : Players(world)) ids += " " + std::to_string(id);
            ids += ", the Match's";
            for (const K::EntityId id : SeenBy(s.Match(), user)) ids += " " + std::to_string(id);
            return ids;
        }
    }
    return {};
}

bool AllOn(LegSession& s, const std::vector<std::uint64_t>& users) { return NotOn(s, users).empty(); }

} // namespace

// S0-a, S0-d, S0-e, S0-f (i): the Clients follow in the frame they are told.
TEST_CASE("world: legs: the Match replaces its World twice; Clients that follow at once keep their connection and players") {
    LegSession s(Safehouse(), 2, {1, 2});
    s.Connect(1);
    s.Connect(2);
    REQUIRE_MESSAGE(s.FramesUntil([&] { return AllOn(s, {1, 2}); }, 300), NotOn(s, {1, 2}));
    CheckOnLeg(s, {1, 2}, Safehouse(), "A");
    REQUIRE_MESSAGE(!PlacedOf(s.Match()).empty(), "the safehouse places its merchant, stash and gate");
    const auto connection1 = ConnectionOf(*s.Of(1).product);
    const auto connection2 = ConnectionOf(*s.Of(2).product);
    REQUIRE((connection1 && connection2));
    auto* server = s.match->Buffer().Find<N::NetService>();
    CHECK(server->Generation() == 1);
    CHECK(s.seats->Taken() == 2);

    s.SwitchMatch(Corners());
    // The connection is told the new World at its first frame (revision 2, 2.1b).
    CHECK(server->Generation() == 1);
    s.Frame();
    CHECK_MESSAGE(server->Generation() == 2, "[pvp-leg-generation] the replaced World is the second generation");
    REQUIRE_MESSAGE(s.FramesUntil([&] { return AllOn(s, {1, 2}); }, 600), NotOn(s, {1, 2}));
    CheckOnLeg(s, {1, 2}, Corners(), "B");
    // The Clients send no readiness here (no loading screen): the new World waits for both, as it is told to.
    CHECK_MESSAGE(s.ClientWorld(1).Resource<PW::MatchInfo>()->phase == PW::MatchPhase::Waiting, "[pvp-leg-info] the new World waits for its users");
    CHECK_MESSAGE(PlacedOf(s.Match()).empty(), "[pvp-leg-peers] nothing of the safehouse's World is in the corners'");
    CHECK_MESSAGE(s.seats->Taken() == 2, "[pvp-leg-seats] the seats count the same users");
    CHECK_MESSAGE(ConnectionOf(*s.Of(1).product) == connection1, "[pvp-leg-connection] the Client keeps its connection");
    CHECK_MESSAGE(ConnectionOf(*s.Of(2).product) == connection2, "[pvp-leg-connection] the Client keeps its connection");

    s.SwitchMatch(Safehouse());
    s.Frame();
    CHECK_MESSAGE(server->Generation() == 3, "[pvp-leg-generation] the third generation");
    REQUIRE_MESSAGE(s.FramesUntil([&] { return AllOn(s, {1, 2}); }, 600), NotOn(s, {1, 2}));
    CheckOnLeg(s, {1, 2}, Safehouse(), "A again");
    CHECK(s.seats->Taken() == 2);
    CHECK(ConnectionOf(*s.Of(1).product) == connection1);
    CHECK(ConnectionOf(*s.Of(2).product) == connection2);
    const std::vector<std::uint32_t> told{2, 3};
    for (const std::uint64_t user : {std::uint64_t{1}, std::uint64_t{2}}) {
        CAPTURE(user);
        CHECK_MESSAGE(s.Of(user).told->generations == told, "[pvp-leg-generation] the Client is told of generations 2 and 3");
        CHECK_MESSAGE(s.Rejected(user) == 0, "[pvp-leg-rejected] following in the frame it is told (Waiting): no spawn of the newer World refused");
    }
}

// S0-f (ii), (iii): a Client that follows frames late, or not at all.
TEST_CASE("world: legs: a Client that follows late, or keeps the older World, is counted") {
    for (const Follow how : {Follow{10, false}, Follow{0, true}}) {
        CAPTURE(how.afterFrames);
        CAPTURE(how.never);
        // Played from the first step (no users waited for): the Client is sent every player.
        LegSession s(Safehouse(), 2, {}, how);
        s.Connect(1);
        REQUIRE_MESSAGE(s.FramesUntil([&] { return AllOn(s, {1}); }, 300), NotOn(s, {1}));
        s.SwitchMatch(Corners());
        if (how.never) {
            s.Frames(120);
            const PW::ContentMismatch& mismatch = *s.ClientWorld(1).Resource<PW::ContentMismatch>();
            const PW::WorldLeg& own = s.ClientWorld(1).Resource<PW::ThisLeg>()->leg;
            CHECK_MESSAGE(s.Rejected(1) == 0, "[pvp-leg-rejected] keeping the older World: no spawn of the newer World refused; its arena "
                                                  << own.arenaId << "; mismatch kind " << static_cast<int>(mismatch.kind) << ", same "
                                                  << mismatch.same << " (" << mismatch.reason << "); furnishing kept "
                                                  << PlacedOf(s.ClientWorld(1)).size() << ", the Match's " << PlacedOf(s.Match()).size()
                                                  << "; spawns while alive " << s.ClientWorld(1).Resource<N::NetReplicaState>()->entriesWhileAlive);
            const std::vector<std::uint64_t> one{1};
            CHECK_MESSAGE(PeerUsers(s.Match()) == one, "[pvp-leg-stay] its connection stays");
        } else {
            REQUIRE_MESSAGE(s.FramesUntil([&] { return AllOn(s, {1}); }, 600), NotOn(s, {1}));
            CheckOnLeg(s, {1}, Corners(), "late");
            CHECK_MESSAGE(s.Rejected(1) == 0, "[pvp-leg-rejected] following " << how.afterFrames << " frames late (Playing): no spawn refused");
        }
    }
}

// S0-b, S0-c: a held seat across the replacement; a new connection and one of a user who left.
TEST_CASE("world: legs: after the replacement new connections are seated, a user who left is refused; a held seat stays counted with no player") {
    LegSession s(Safehouse(), 4, {});
    s.Connect(1);
    s.Connect(2);
    REQUIRE_MESSAGE(s.FramesUntil([&] { return AllOn(s, {1, 2}); }, 300), NotOn(s, {1, 2}));
    // User 2's window closes: his seat is held (the multiplayer end holds it until the game ends, as shipped).
    s.Close(2);
    s.Frames(10);
    REQUIRE(s.seats->Taken() == 2);
    // User 4 left the match before the replacement.
    s.seats->Leave(4);

    s.SwitchMatch(Corners());
    REQUIRE_MESSAGE(s.FramesUntil([&] { return AllOn(s, {1}); }, 600), NotOn(s, {1}));
    // The seats are the Product's: they still count user 2; the new World never had his player.
    CHECK_MESSAGE(s.seats->Taken() == 2, "[pvp-leg-held] the held seat is still counted after the replacement");
    CHECK_MESSAGE(PlayersOf(s.Match(), 2) == 0, "[pvp-leg-held] the new World has no player of his");
    CHECK_MESSAGE(s.Rejected(1) == 0, "[pvp-leg-rejected] following in the frame it is told (Playing): no spawn refused");

    s.Connect(3);
    REQUIRE_MESSAGE(s.FramesUntil([&] { return AllOn(s, {1, 3}); }, 300), "[pvp-leg-admission] a new connection is seated in the new World");
    const std::vector<std::uint64_t> seated{1, 3};
    CHECK(PeerUsers(s.Match()) == seated);

    s.Connect(4);
    s.Frames(120);
    const N::ClientSession* refused = s.Of(4).product->Buffer().Find<N::NetService>()->Client();
    REQUIRE(refused != nullptr);
    REQUIRE_MESSAGE(refused->Ended().has_value(), "[pvp-leg-admission] the user who left is refused");
    CHECK_MESSAGE(M::DecodeAdmissionRefusal(refused->Ended()->detail) == M::AdmissionRefusal::LeftMatch,
                  "[pvp-leg-admission] as one who left: " << refused->Ended()->detail);
    CHECK_MESSAGE(PlayersOf(s.Match(), 4) == 0, "[pvp-leg-admission] and has no player");

    s.Connect(2);
    REQUIRE_MESSAGE(s.FramesUntil([&] { return AllOn(s, {1, 2, 3}); }, 300), "[pvp-leg-held] user 2 connects again: " << NotOn(s, {1, 2, 3}));
    CHECK_MESSAGE(PlayersOf(s.Match(), 2) == 1, "[pvp-leg-held] seated in the new World with one player");
    CHECK_MESSAGE(s.seats->Taken() == 3, "[pvp-leg-held] users 1, 2 and 3");
}

// ---- E2 (safehouse phase 2): the Match on an expedition of the test's own moves on at the safehouse's gate.
namespace {

Leg Training() { return {SafehouseArena(), Stage("training")}; }

// A player's input before the gate: Gaze, ready (to start: kHoldReady, as a loaded Client says) and ready to go on or
// not.
PW::PlayerInput Before(const Ready readyToGo) {
    PW::PlayerInput input = Gaze(readyToGo);
    input.Hold(PW::kHoldReady, true);
    return input;
}

// A session on a trip with users connected, every one on the Match's first leg and the leg started (their inputs
// ready), stood before the gate.
struct Trip {
    LegSession s;
    std::vector<std::uint64_t> users;
    // gates (the departure rule as given) with an expedition of the test's own: the safehouse, then the same arena on the
    // training stage (another leg the Clients tell apart by its stage; its gate stands there too), then the safehouse
    // again.
    Trip(const std::shared_ptr<const PW::GameContent>& gates, std::vector<std::uint64_t> connected)
        : Trip(WithExpedition(SafehouseTakingNothing(gates), {Safehouse(), Training()}), std::move(connected)) {}
    Trip(std::pair<std::shared_ptr<const PW::GameContent>, std::size_t> trip, std::vector<std::uint64_t> connected)
        : s(std::move(trip.first), trip.second, 4, connected), users(std::move(connected)) {
        for (const std::uint64_t user : users) {
            s.Connect(user);
            s.inputs[user] = Before(Ready::Yes);
        }
        StartedAtGate();
    }
    PW::MatchPhase Phase() { return s.Match().Resource<PW::MatchInfo>()->phase; }
    // Every user on the Match's leg, the leg started, then stood before its gate looking at it.
    void StartedAtGate() {
        // The Match plays its progress's leg (the Clients are told it and follow, so check the Match itself first).
        REQUIRE(s.FramesUntil([&] { return s.Match().Resource<PW::MatchInfo>()->wallsDigest != 0; }, 300));
        const Leg played = s.Current();
        const PW::WorldLeg& leg = s.Match().Resource<PW::ThisLeg>()->leg;
        CHECK_MESSAGE(leg.arenaId == s.content->arenas[played.arena].id, "[pvp-legs-match-leg] the Match plays its leg's arena");
        CHECK_MESSAGE(leg.stageId == s.content->rules.stages[played.stage].id, "[pvp-legs-match-leg] and its stage");
        REQUIRE_MESSAGE(s.FramesUntil([&] { return AllOn(s, users) && Phase() == PW::MatchPhase::Playing; }, 900),
                        "[pvp-legs-all-joined] " << NotOn(s, users));
        float z = -0.4F;
        for (const std::uint64_t user : users) {
            s.Match().GetMut<PW::PlayerBody>(PlayerOf(s.Match(), user))->feet = kBeforeGate + Math::Vec3{0.0F, 0.0F, z};
            z += 0.4F;
        }
        s.Frames(30);
    }
    // The user presses E at the gate in one step, ready to go on or not from then on.
    void Use(const std::uint64_t user, const Ready readyToGo) {
        s.inputs[user] = Pressed(Before(readyToGo), PW::kPressInteract);
        s.Frame();
        s.inputs[user] = Before(readyToGo);
        s.Frames(20);
    }
    bool Ended() { return s.Match().Resource<PW::LegEnd>()->ended; }
};

} // namespace

// E2-b, E2-c: the gate of a leg with a leg after it: nobody's game ends; the next leg is due once every connected player
// has set off and is ready to go on, in either departure rule (Q-E2-1 A).
TEST_CASE("world: legs: a gate with a leg after it moves the match on once every connected player has set off and is ready; nobody's game ends") {
    SUBCASE("each") {
        Trip trip(GateContent(), {1, 2});
        trip.Use(1, Ready::Yes);
        CHECK_MESSAGE(!trip.Ended(), "each: one of two set off");
        CHECK_MESSAGE(trip.s.progress->leg == 0, "[pvp-legs-each-wait] one set off and ready, the other not set off: no next leg");
        CHECK_MESSAGE(trip.s.Match().Alive(PlayerOf(trip.s.Match(), 1)), "[pvp-legs-no-end-round] his game does not end");
        trip.Use(2, Ready::No);
        CHECK_MESSAGE(trip.s.progress->leg == 0, "[pvp-legs-ready-wait] both set off, one not ready: no next leg");
        REQUIRE(trip.Ended());
        CHECK(trip.s.dues.empty());
        trip.s.inputs[2] = Before(Ready::Yes);
        REQUIRE_MESSAGE(trip.s.FramesUntil([&] { return trip.s.progress->leg == 1; }, 10), "[pvp-legs-ready-wait] both ready: the next leg");
        REQUIRE(trip.s.dues.size() == 1);
        CHECK_MESSAGE(trip.s.dues[0].players == 2, "[pvp-legs-no-end-round] nobody's game ended (no EndRound settled a player)");
        CHECK_MESSAGE(trip.s.dues[0].controlled == 2, "[pvp-legs-no-end-round] both connections still control their players");
    }
    SUBCASE("together") {
        Trip trip(Together(GateContent()), {1, 2});
        trip.Use(1, Ready::Yes);
        CHECK(!trip.Ended());
        CHECK_MESSAGE(trip.s.progress->leg == 0, "[pvp-legs-ready-wait] together: one of two used the gate");
        trip.Use(2, Ready::No);
        CHECK_MESSAGE(trip.s.progress->leg == 0, "[pvp-legs-ready-wait] together: one not ready");
        REQUIRE(trip.Ended());
        trip.s.inputs[2] = Before(Ready::Yes);
        REQUIRE_MESSAGE(trip.s.FramesUntil([&] { return trip.s.progress->leg == 1; }, 10), "[pvp-legs-ready-wait] together: both ready");
        REQUIRE(trip.s.dues.size() == 1);
        CHECK_MESSAGE(trip.s.dues[0].players == 2, "[pvp-legs-no-end-round] together: nobody's game ended");
    }
}

// E2-d, E2-J4: the next leg on the same seats and id; a held seat is let go as the leg ends, and its user, back later,
// is seated on the leg then played; the next leg waits for the users connected as it was due; after the last leg, the
// first again.
TEST_CASE("world: legs: the match plays the next leg on the same seats and id, and the first one again") {
    Trip trip(GateContent(), {1, 2, 3});
    LegSession& s = trip.s;
    const auto connection1 = ConnectionOf(*s.Of(1).product);
    const auto connection2 = ConnectionOf(*s.Of(2).product);
    REQUIRE((connection1 && connection2));
    // User 3 goes away: his seat is held.
    s.Close(3);
    s.inputs.erase(3);
    REQUIRE(s.FramesUntil([&] { return s.Match().Resource<PW::SeatedPlayers>()->vacant.contains(3); }, 60));
    REQUIRE(s.seats->Taken() == 3);
    trip.users = {1, 2};
    trip.Use(1, Ready::Yes);
    trip.Use(2, Ready::Yes);
    REQUIRE_MESSAGE(s.FramesUntil([&] { return s.progress->leg == 1; }, 10), "[pvp-legs-match-moves]");
    CHECK_MESSAGE(s.match->Buffer().Find<N::NetService>()->Generation() == 2, "[pvp-legs-replaced] the Match's World is built again");
    const std::vector<std::uint64_t> connected{1, 2};
    CHECK_MESSAGE(s.progress->expectUsers == connected, "[pvp-legs-expect-connected] the next leg waits for the users connected then");
    CHECK_MESSAGE(s.seats->Taken() == 2, "[pvp-legs-vacant-released] the held seat is let go as the leg ends");
    CHECK_MESSAGE(!s.seats->Left(3), "[pvp-legs-vacant-released] on a leg that takes nothing he has not left the match");
    REQUIRE_MESSAGE(s.FramesUntil([&] { return AllOn(s, {1, 2}) && trip.Phase() == PW::MatchPhase::Playing; }, 900), NotOn(s, {1, 2}));
    CheckOnLeg(s, {1, 2}, Training(), "B");
    CHECK_MESSAGE(s.Match().Resource<PW::ThisLeg>()->leg.stageId == "training", "[pvp-legs-next-leg] the next leg's stage");
    CHECK_MESSAGE(PeerUsers(s.Match()) == connected, "[pvp-legs-vacant-released] no player of user 3 waits there");
    CHECK_MESSAGE(PlayersOf(s.Match(), 3) == 0, "[pvp-legs-vacant-released] no player of user 3 waits there");
    CHECK(ConnectionOf(*s.Of(1).product) == connection1);
    CHECK(ConnectionOf(*s.Of(2).product) == connection2);
    // User 3 comes back: seated on the leg played now.
    s.Connect(3);
    s.inputs[3] = Before(Ready::Yes);
    trip.users = {1, 2, 3};
    REQUIRE_MESSAGE(s.FramesUntil([&] { return AllOn(s, {1, 2, 3}); }, 600), NotOn(s, {1, 2, 3}));
    CHECK_MESSAGE(PlayersOf(s.Match(), 3) == 1, "[pvp-legs-held-rejoins] user 3 back: seated on this leg");
    CHECK_MESSAGE(s.seats->Taken() == 3, "[pvp-legs-held-rejoins]");
    // Every one sets off from this leg's gate: the first leg again (after_last first).
    trip.StartedAtGate();
    for (const std::uint64_t user : trip.users) trip.Use(user, Ready::Yes);
    REQUIRE_MESSAGE(s.FramesUntil([&] { return s.progress->leg == 0; }, 10), "[pvp-legs-first-again] after the last leg, the first");
    REQUIRE_MESSAGE(s.FramesUntil([&] { return AllOn(s, {1, 2, 3}) && trip.Phase() == PW::MatchPhase::Playing; }, 900), NotOn(s, {1, 2, 3}));
    CheckOnLeg(s, {1, 2, 3}, Safehouse(), "A again");
    CHECK_MESSAGE(s.Match().Resource<PW::ThisLeg>()->leg.stageId == "safehouse", "[pvp-legs-first-again]");
    CHECK_MESSAGE(s.seats->Taken() == 3, "[pvp-legs-same-seats]");
    CHECK_MESSAGE(ConnectionOf(*s.Of(1).product) == connection1, "[pvp-legs-same-seats] on the same connections");
    CHECK_MESSAGE(s.match->Buffer().Find<N::NetService>()->Generation() == 3, "two replacements");
}

// Portal declaration 5.5 (f): the next leg has nothing of the room its player left from, nor of the turn of the doorway.
TEST_CASE("world: legs: a player in a portal's room as the match moves on stands on the next leg's map and faces as its mouse says") {
    const std::string gate = ObjectOf(501, "deploy", R"({"at": [9.0, 0.0, 7.0], "yaw": 0.0, "size": [0.2, 2.2, 1.4], "color": [0.2, 0.6, 0.3]})");
    // Two metres before the gate's players, its doorway towards them: a quarter turn from its room's.
    const auto content = FurnishedWith(gate + ", " + ShellAndRoom({.at = {6.0F, 0.0F, 6.6F}, .yaw = kAlongX}), SafehouseArena());
    Trip trip(WithExpedition(SafehouseTakingNothing(content), {Safehouse(), Corners()}), {1, 2});
    LegSession& s = trip.s;
    trip.Use(1, Ready::Yes);
    // Set off, user 1 walks into the room; the match waits for user 2.
    PW::PlayerInput walk = Before(Ready::Yes);
    walk.yaw = -kAlongX;
    walk.forward = 1.0F;
    s.inputs[1] = walk;
    const auto body = [&](K::World& world) { return *world.Get<PW::PlayerBody>(PlayerOf(s.Match(), 1)); };
    REQUIRE_MESSAGE(s.FramesUntil([&] { return body(s.Match()).crossings == 1; }, 200), "[portal-leg] into the room");
    s.Frames(20);
    REQUIRE(body(s.Match()).feet.x > 300.0F);
    REQUIRE(std::abs(body(s.Match()).viewBasis) > 1.0F);
    REQUIRE(s.progress->leg == 0);
    trip.Use(2, Ready::Yes);
    REQUIRE_MESSAGE(s.FramesUntil([&] { return s.progress->leg == 1; }, 10), "[portal-leg] the match moves on with one in the room");
    REQUIRE_MESSAGE(s.FramesUntil([&] { return AllOn(s, {1, 2}) && trip.Phase() == PW::MatchPhase::Playing; }, 900), "[portal-leg] " << NotOn(s, {1, 2}));
    CheckOnLeg(s, {1, 2}, Corners(), "the next leg");
    s.Frames(30);
    for (K::World* world : {&s.Match(), &s.ClientWorld(1)}) {
        CHECK_MESSAGE(world->Resource<PW::GameRules>()->portalRooms.pairs.empty(), "[portal-leg] no rooms there");
        const PW::PlayerBody now = body(*world);
        CHECK_MESSAGE((now.feet.x > 0.0F && now.feet.x < 20.0F && now.feet.z > 0.0F && now.feet.z < 20.0F), "[portal-leg] on the map");
        CHECK_MESSAGE(now.crossings == 0U, "[portal-leg]");
        CHECK_MESSAGE(now.viewBasis == 0.0F, "[portal-leg] nothing of the doorway's turn");
        CHECK_MESSAGE(std::abs(now.yaw + kAlongX) < 1e-4F, "[portal-leg] as its mouse says: " << now.yaw);
    }
}

// World generation gate, revision 2 (declaration 3): each Match World tells each Peer its leg when it connects; a Client
// follows once told the Match's World was replaced and knows that World's leg, and its new World joins the Match World of
// its own leg.
TEST_CASE("world: legs: each Match World tells each Peer its leg; the Client's new World joins the one of its own leg") {
    Trip trip(GateContent(), {1, 2});
    LegSession& s = trip.s;
    trip.Use(1, Ready::Yes);
    trip.Use(2, Ready::Yes);
    REQUIRE_MESSAGE(s.FramesUntil([&] { return s.progress->leg == 1; }, 10), "[pvp-legs-match-moves]");
    REQUIRE_MESSAGE(s.FramesUntil([&] { return AllOn(s, {1, 2}); }, 900), "[pvp-legs-told] every Client follows: " << NotOn(s, {1, 2}));
    for (const std::uint64_t user : {std::uint64_t{1}, std::uint64_t{2}}) {
        CAPTURE(user);
        const LegsTold& told = *s.Of(user).told;
        REQUIRE_MESSAGE((told.legs.contains(1) && told.legs.contains(2)), "[pvp-legs-told] each Match World told its leg: " << told.legs.size());
        CHECK_MESSAGE(LegNamed(*s.content, told.legs.at(1)) == std::optional<Leg>(Safehouse()), "[pvp-legs-told] the first World's leg");
        CHECK_MESSAGE(LegNamed(*s.content, told.legs.at(2)) == std::optional<Leg>(Training()), "[pvp-legs-told] the next World's leg");
        CHECK_MESSAGE(told.legs.at(2).teamRulesId == s.Match().Resource<PW::ThisLeg>()->leg.teamRulesId, "[pvp-legs-told] on its team rule");
        CHECK_MESSAGE(told.generations == std::vector<std::uint32_t>{2}, "[pvp-legs-told] told the Match's World was replaced once");
        CHECK_MESSAGE(s.ClientWorld(user).Resource<PW::LegFollow>()->joined == std::optional<std::uint32_t>(2),
                      "[pvp-legs-join] the new World asked for the Match World of its own leg");
        CHECK_MESSAGE(s.ClientWorld(user).Resource<N::NetReplicaState>()->generation == std::optional<std::uint32_t>(2), "[pvp-legs-join] and mirrors it");
        CHECK_MESSAGE(s.Rejected(user) == 0, "[pvp-leg-rejected] no spawn of the newer World refused");
    }
}

TEST_CASE("world: legs: a Peer that connects right before the Match moves on is told where it goes, and follows") {
    // User 3's Peer is made on the Match and the program moves on at once: before the Match has read his Client World's
    // first resync (the link waits two steps each way).
    Trip trip(GateContent(), {1, 2});
    LegSession& s = trip.s;
    s.holdMove = true;
    trip.Use(1, Ready::Yes);
    trip.Use(2, Ready::Yes);
    REQUIRE(s.Match().Resource<PW::NextLeg>()->due);
    s.Connect(3);
    s.inputs[3] = Before(Ready::Yes);
    REQUIRE(s.FramesUntil([&] { return s.Match().Resource<N::NetWorldLink>()->peers.size() == 3; }, 300));
    s.holdMove = false;
    REQUIRE_MESSAGE(s.FramesUntil([&] { return s.progress->leg == 1; }, 10), "[pvp-legs-match-moves]");
    CHECK_MESSAGE(s.FramesUntil([&] { return AllOn(s, {1, 2, 3}); }, 900), "[pvp-legs-just-connected] every Client follows: " << NotOn(s, {1, 2, 3}));
    const auto& legs = s.Of(3).told->legs;
    CHECK_MESSAGE((legs.contains(2) && LegNamed(*s.content, legs.at(2)) == std::optional<Leg>(Training())),
                  "[pvp-legs-just-connected] the Peer that connected last is told where the Match goes");
}

// S0-g: how long the Match takes to replace its World with one on each arena (until it no longer generates), and a
// Client its own after it, five times each (the jobs run inline). The session starts on the safehouse, so only the
// other two arenas' first time is their first read. Not run by CTest (its name is not world:*): a local measurement.
TEST_CASE("measure: legs: the replacement time by arena") {
    const auto& content = *ShippedContent();
    LegSession s(Safehouse(), 2, {});
    s.Connect(1);
    REQUIRE_MESSAGE(s.FramesUntil([&] { return AllOn(s, {1}); }, 300), NotOn(s, {1}));
    const auto since = [](const std::chrono::steady_clock::time_point started) {
        return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count();
    };
    const std::size_t training = Stage("training");
    for (const std::string id : {"pvp_corners_v1", "kiriyu_extraction_250m", "safehouse_team"}) {
        const auto arena = content.FindArena(id);
        REQUIRE(arena.has_value());
        const Leg next{*arena, training};
        std::vector<double> match;
        std::vector<double> client;
        for (int round = 0; round < 5; ++round) {
            auto started = std::chrono::steady_clock::now();
            s.SwitchMatch(next);
            Generate(*s.match);
            match.push_back(since(started));
            started = std::chrono::steady_clock::now();
            LegSession::Replace(s.Of(1), next);
            Generate(*s.Of(1).product);
            client.push_back(since(started));
        }
        const double firstMatch = match.front();
        const double firstClient = client.front();
        std::sort(match.begin(), match.end());
        std::sort(client.begin(), client.end());
        MESSAGE("[pvp-leg-load] " << id << ": the Match first " << firstMatch << " ms, median " << match[2] << " ms, max " << match.back()
                                  << " ms; the Client first " << firstClient << " ms, median " << client[2] << " ms, max " << client.back()
                                  << " ms");
    }
}

// The follow's two orders (world-generation-gate declaration revision 2, 3; Engine's half by net T12): told first that the
// Match World it mirrors was replaced and only frames later of the new World's leg, a Client World still moves to that
// leg. Written into the Client World as net would, with no Match: the order the Match's own wiring never makes.
TEST_CASE("world: legs a Client World told of a replacement before the new Match World's leg follows it once the leg comes") {
    const std::shared_ptr<const PW::GameContent> content = SafehouseTakingNothing();
    const auto told = std::make_shared<Told>();
    const auto clock = std::make_shared<N::NetTime>(0);
    auto links = N::MemoryLink::Pair({});
    const Leg own = Safehouse();
    auto client = BuildClient(content, std::make_shared<N::MemoryLink>(links.second), 1, [clock] { return *clock; }, own.arena, 0,
                              Telling(told), own.stage);
    K::World* world = &GameWorld(*client);
    // It mirrors Match World 1 (as net's binding leaves it).
    world->ResourceMut<N::NetReplicaState>()->generation = 1;
    const auto frame = [&] {
        REQUIRE(static_cast<bool>(client->RunFrame()));
        *clock += N::NetTime{kStep};
        world = &GameWorld(*client);
    };
    // Its own Match World's leg is known (the newest known until the new one's comes).
    told->leg = N::FromServerWorld<PW::WorldLeg>{1, LegTold(*content, own)};
    frame();
    REQUIRE(world->Resource<N::NetReplicaState>()->generation == std::optional<std::uint32_t>(1));
    REQUIRE(!world->Resource<PW::LegFollow>()->moveTo.has_value());
    told->replaced = 2;
    for (int i = 0; i < 6; ++i) frame();
    CHECK_MESSAGE(!world->Resource<PW::LegFollow>()->moveTo.has_value(), "[pvp-legs-notice-first] no leg to move to before it is told it (not the newest it knows)");
    const PW::WorldLeg next = LegTold(*content, Corners());
    told->leg = N::FromServerWorld<PW::WorldLeg>{2, next};
    frame();
    frame();
    const std::optional<PW::WorldLeg>& moveTo = world->Resource<PW::LegFollow>()->moveTo;
    CHECK_MESSAGE(moveTo == std::optional<PW::WorldLeg>(next), "[pvp-legs-notice-first] it moves to the leg told after the notice");
}
