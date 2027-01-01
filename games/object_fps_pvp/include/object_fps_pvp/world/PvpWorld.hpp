#pragma once

// The game in a GYO World, the same registration at the Match and at every Client (the consistency fingerprints and
// the net protocol hashes must agree):
//
//   FixedUpdate/First   ApplyInput:PlayerInput   (net) each Peer's input of the step into its player's PlayerInput
//   FixedUpdate/Update  MovePlayers              both ends: stance, jump, fall, MoveAndSlide against the walls
//                       UseWeapons               both ends: the held weapon's reload (rounds taken from the player's
//                                                stacks of its caliber) and fire (magazine, cooldown, the shot's tick;
//                                                the empty click's tick)
//                       UseItems                 both ends: the item in use used up at its end; Q (world/UseItems.hpp)
//                       ApplyEffects             both ends: the effects on the bodies (world/Effects.hpp)
//                       RemoveEmptyStacks        Match only: a stack a reload or a use emptied is removed (MoveItems fills
//                                                the quick slot again)
//   FixedUpdate/PostUpdate RecordBodies          Match only, with the lag compensation rules: the step's bodies
//                                                (world/BodyHistory.hpp)
//                       JudgeShots               Match only: the shot's ray, the hit, the damage, death, of a player or a
//                                                monster (world/Monsters.hpp), where the shooter saw them with the lag
//                                                compensation rules
//                       RespawnPlayers           Match only: the farthest free spawn after the respawn time, where the
//                                                death rules respawn the dead
//                       JudgeRounds              Match only: whose round is over (world/RoundEnd.hpp: extracted, or
//                                                failed by its death or the time limit)
//   Main/Update         LeaveOnRequest           Match only: each Client's LeaveMatch: its player departs (its items,
//                                                then itself), its user has left the match, LeftMatch goes back
//                       TakeHandIns              Match only: each Client's hand-in (world/CarriedWire.hpp): kept for
//                                                its connection's seat, or answered (the user's player taken over, or
//                                                given up; the settlement again; the connection closed)
//                       SeatPlayers              Match only: a player for each Peer that connects (with the items it
//                                                carries: world/Carried.hpp); when it goes, its player waits in a
//                                                vacant seat (SeatedPlayers::vacant); with waitForHandIn
//                       SeatHandedIn             the connection waits until its hand-in is there, which its player is
//                                                made from (or the wait's time is over: the Match closes it)
//                       ExpireVacantSeats        Match only: a vacant seat held for the seat rules' hold_seconds: its
//                                                player departs, its user has left the match
//                       EndLeg                   Match only: an EndRound for every player whose round is over
//                                                (RoundOver, with its result), and for every player that has set off
//                                                (DepartureRecord) once it is ready to go (kHoldReadyToGo; together:
//                                                all of them at once), and once the leg has ended (LegEnd) for every
//                                                player there without a record (each step: one seated later too);
//                                                with a next leg (NextLeg) none: once every one set off is ready, the
//                                                next leg is due (the program builds the World again on it)
//                       SettleRounds             Match only: each EndRound: the player's items to its Client
//                                                (CarriedOut), then the player and its items are gone (one in a vacant
//                                                seat departs, nothing sent, but one that extracted is settled,
//                                                its CarriedOut kept for its user's next hand-in); a failed one's items are not sent and
//                                                stay as the death rules say (LeaveAsDead, after it)
//                       ControlOwnPlayer         Client only: PeerControls and PlayerInput on the player it owns
//                       TellWorldLeg             Match only: each Peer that connects is told this World's leg
//                                                (WorldLeg, connection-scoped)
//                       FollowWorldLeg           Client only: the legs told, by Match World (KnownLegs, carried); joins
//                                                the Match World of its own leg, or the leg to build the game on again
//                                                (LegFollow::moveTo)
//   Main/Update         LoadArena                every end, while the World generates: its arena's map from the asset
//                                                store, and the authority's surfaces, then both built on a worker
//                                                (world/ArenaLoad.hpp; MapLoad, WalkableGround)
//   Main/PreUpdate      FollowMatchContent       Client only: whether it plays the Match's team rule and arena with
//                                                the same content (MatchInfo); if not, ContentMismatch (a World plays
//                                                one team rule and one arena: another one is another World)
//   Main/Update         SpawnLocalPlayer         Local only: the local user's player at LocalSpawn
//                       ShowPlayers              Match only: before the start a connection sees only its player (and
//                                                its items, which follow their holder); its items' magazines and stacks
//   FixedUpdate/Update  StartMatch               the authority: Waiting -> Playing (MatchInfo::phase) when every
//                                                expected player is ready, or at the deadline; before it MovePlayers
//                                                takes no input and UseWeapons fires nothing
//
// The fixed steps start when the World has generated (WorldTimeOptions::fixedStepConditions: AfterGenerating), so
// nothing moves before the walls are there; SeatPlayers keeps the connections that came while it generated.
//
// Three ends: the Match (the server), a Client (predicts its own player) and Local (single player: no net; the rollback
// Module is there without a strategy, as authority needs it; the World is the authority, "Match only" runs there too,
// and the World's own product writes the player's PlayerInput). A Local World also counts its player's deaths
// (LocalDeaths, Frame/Last CountLocalDeaths), by the same rule as the Match's saves (CountDeath).
//
// The Client predicts its own player (K3: the rollback strategy) and takes everything else from the Match. A player
// without input in a step (a player the Client does not control) neither moves nor turns.

#include "object_fps_pvp/character/CharacterRig.hpp"
#include "object_fps_pvp/character/PrivateAssets.hpp"
#include "object_fps_pvp/match/AdmissionRefusal.hpp"
#include "object_fps_pvp/world/ArenaLoad.hpp"
#include "object_fps_pvp/world/Carried.hpp"
#include "object_fps_pvp/world/CarriedWire.hpp"
#include "object_fps_pvp/world/Components.hpp"
#include "object_fps_pvp/world/Expeditions.hpp"
#include "object_fps_pvp/world/FinalStats.hpp"
#include "object_fps_pvp/world/ItemRequests.hpp"
#include "object_fps_pvp/world/Rules.hpp"
#include "object_fps_pvp/world/Scene.hpp"

#include "engine/asset/AssetExecutor.hpp"

#include "engine/entity_ids/EntityIdsModule.hpp"
#include "engine/math/geometry/Aabb.hpp"
#include "engine/physics_3d/Shapes.hpp"
#include "engine/net/NetService.hpp"
#include "engine/orchestration/Orchestration.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace object_fps_pvp::world {

namespace O = GYO::Engine::Orchestration;
namespace N = GYO::Engine::Net;

// Which end a World is.
enum class WorldEnd : std::uint8_t { Match, Client, Local };

// The rules a World plays (GameContent::RulesOf): the team rule (an index into InstalledRules::teamRules), the stage (an
// index into InstalledRules::stages), the rule tables composed for the World's end with them, and their digest
// (RulesDigest).
struct PlayedRules final {
    std::size_t teamRules = 0;
    std::size_t stage = 0;
    RuleTables tables;
    std::uint64_t digest = 0;
};

// What the game reads before a World is built: every installed arena's file (maps/arenas.json, in its order), every
// installed rule layer and team rule (world/Rules.hpp: team_rules/team_rules.json, in its order), the scene kinds' table
// (world/SceneKinds.hpp; every World registers all of them), the weapons (weapons/weapons.json, in its
// order; sim/WeaponRules.hpp) and the items (items/items.json, in its order; sim/ItemDefinition.hpp), the kinds of character
// (characters/characters.json, in its order; character/CharacterDefinition.hpp), what the monster points bring out
// (spawns/spawns.json, in its order; world/MonsterSpawns.hpp), each arena's scene (world/Scene.hpp), and every
// installed expedition (expeditions/expeditions.json, in its order; world/Expeditions.hpp). An arena's map is
// not here: the World that plays the arena reads it (LoadArena, big-map declaration 15.6).
struct GameContent final {
    std::vector<sim::ArenaContent> arenas;
    // The scene of each arena, in the arenas' order (an arena without a scene: none, an empty id).
    std::vector<SceneContent> scenes;
    // The installed rules, each layer on its own (RulesOf composes a World's).
    InstalledRules rules;
    // What a room chooses as its map.
    std::vector<ExpeditionContent> expeditions;
    std::vector<SceneKind> kinds;
    // CharacterDigest of the characters, read once (MatchInfo::characterDigest).
    std::uint64_t characterDigest = 0;
    std::vector<sim::WeaponDefinition> weapons;
    std::vector<sim::ItemDefinition> items;
    // The loot tables, in loot/loot.json's order (world/Loot.hpp).
    std::vector<LootTable> loot;
    // The effects a body can have, in effects/effects.json's order (world/Effects.hpp).
    std::vector<sim::EffectDefinition> effects;
    // The private animations this build carries (GameRules::privateAssets).
    std::optional<character::PrivateAssets> privateAssets;
    character::CharacterTable characters;
    // What the monsters think with (brains/brains.json, in its order).
    std::vector<sim::Brain> brains;
    std::vector<MonsterSpawn> monsterSpawns;
    // The players' default weapon (its default_weapon resolved): an index into weapons.
    std::uint32_t defaultWeapon = 0;

    [[nodiscard]] const sim::ArenaContent* Find(const std::string& id) const;
    // The index of the installed arena with this id.
    [[nodiscard]] std::optional<std::size_t> FindArena(std::string_view id) const;
    // The index of the installed team rule with this id.
    [[nodiscard]] std::optional<std::size_t> FindTeamRules(std::string_view id) const;
    // The index of the installed expedition with this id.
    [[nodiscard]] std::optional<std::size_t> FindExpedition(std::string_view id) const;
    // The index of the installed stage with this id.
    [[nodiscard]] std::optional<std::size_t> FindStage(std::string_view id) const;
    // The rules a World of this end plays on a stage (an index into rules.stages: the leg's). The Match and a Client: the
    // room's team rule (an index into rules.teamRules), with the multiplayer end's; a Local World: the solo team rule
    // (rules.solo), with the solo end's -- the room's is not read (the single player does not choose).
    [[nodiscard]] PlayedRules RulesOf(WorldEnd end, std::size_t roomTeamRules, std::size_t stage) const;
};

// Whether the walls stand between two points: they cut the straight segment from a to b. A sound's occlusion asks it
// (the Client hears a cue behind the map at a lower gain; present/SoundCues.hpp HeardGains).
[[nodiscard]] bool Blocked(const GYO::Engine::Physics3d::BoxSet& walls, const Math::Vec3& a, const Math::Vec3& b);

// What differs from the Match's on the same leg (FollowMatchContent compares in this order): other rules (the rules
// digest), another character (the character digest), the arena with other bounds, floor, kill height or spawns (the
// arena digest), the arena furnished otherwise (the scene digest: its scene's objects), the arena with other walls (the
// walls digest). Another leg (arena, team rule or stage) is not joined at all (FollowWorldLeg: the Client follows it).
enum class MismatchKind : std::uint8_t { None = 0, Rules, Character, ArenaData, Scene, Walls };

// Why this Client cannot play the Match's match (kind None: it can). Set by FollowMatchContent; it only says what
// differs, the program decides (it leaves).
struct ContentMismatch final {
    static constexpr bool kInSummary = false;
    MismatchKind kind = MismatchKind::None;
    // In the player's words: what differs, with both ends' values.
    std::string reason;
    // The arena and the team rule the Match plays (this World's own: it joins only the Match World of its own leg).
    std::string matchArena;
    std::string matchTeamRules;
    // Every part was compared (the walls too, once this World built its own) and none differs: the content check has
    // passed (a Client hands its items in only then: save-loadout declaration 6.3).
    bool same = false;
};

// What a World plays on this arena with these rule tables (GameContent::RulesOf; both networked ends: GameRules is the
// same at the Match and every Client); its walls digest is put once its map is built (LoadArena).
[[nodiscard]] GameRules GameRulesOf(const GameContent& content, const RuleTables& tables, std::size_t arena);

// Reads the content under root (the game's asset directory), with the scene kinds' table (by default the game's).
// nullopt with error naming the file and what was wrong: a file that does not read or parse (an arena, a rule layer,
// a team rule, a rule table, the weapon table or a weapon, the item table or an item, a character), a default weapon
// not in the weapon table or with a magazine, two arenas of one id, the brains (sim::ParseBrain; their list, or two of one id), the monster spawns
// (world::ParseMonsterSpawn; their list, or two of one id), rules that do not compose (world::LoadRules), an item
// whose weapon is not in the weapon table, an item of a slot kind the players' character has no slot of, two items of
// one id, an arena spawn that leaves no room for the players' radius to the bounds, or an expedition that does not
// read or resolve (world/Expeditions.hpp) or of another's id. Whether its map reads, and its spawns are free of its
// walls, is known when a World reads the map (MapLoad). An arena's scene that does not read or parse
// (world::ParseScene) is that arena's failure.
[[nodiscard]] std::optional<GameContent> LoadGameContent(const std::string& root, std::string& error,
                                                         const std::vector<SceneKind>& kinds = SceneKinds());

// What a Product playing the game needs besides its Worlds: the loaders of the maps (voxel_map's) and of the
// surfaces baked from them (navigation's) in its asset store
// (world_asset, with AssetOptions naming the content root and an executor). A Product's configure calls it.
void ConfigureGame(O::ProductSetup& setup);

// The seats of a Match: the admission takes one per user (Take), refusing a full Match. A user who connects again
// while their connection is still open (from any endpoint: the Client crashed and came back, or reconnected) is let
// in, and the newer connection replaces the older one (SeatPlayers: the user's decision of 2026-11-25,
// v8-arch-gyo2-direct-connect-and-kick-old). The seat is counted per connection, so the old connection's release does
// not free the new one's seat. A seat whose connection ended is held while its player waits for its user (Hold, at
// most one per user; disconnect-keep-seat declaration 4.2), so a user's seat is taken while it has an open connection
// or a held seat. A user who left the match (Leave: the hold ran out, the user left, or gave the player up) is refused
// (LeftMatch). The admission runs in the World's net System, and the Match's main loop reads Taken (the World
// may run on its own thread, so the state is behind a lock).
class Seats final {
public:
    explicit Seats(std::uint32_t capacity = 4) : capacity_(capacity) {}

    // nullopt: seated; else why not (LeftMatch, MatchFull).
    [[nodiscard]] std::optional<match::AdmissionRefusal> Take(std::uint64_t userId);
    void Release(std::uint64_t userId);
    // The user's seat is held (its connection ended, its player waits), or no longer.
    void Hold(std::uint64_t userId);
    void Unhold(std::uint64_t userId);
    // The user left the match: a connection of theirs is refused from now on.
    void Leave(std::uint64_t userId);
    // The user closed its last connection by itself (it was not cut off), and whether it has not come back since. It may
    // come back still; who goes on without it (LeaveAllBut) reads this.
    void Quit(std::uint64_t userId);
    [[nodiscard]] bool HasQuit(std::uint64_t userId) const;
    // Everyone else left the match, also a user never seen: the match goes on with users only. One of settled has a
    // settlement kept that may not have come to it: its connection is taken all the same, to ask for it (TakeHandIns).
    void LeaveAllBut(const std::vector<std::uint64_t>& users, std::set<std::uint64_t> settled);
    [[nodiscard]] bool Left(std::uint64_t userId) const;
    // The users seated: with an open connection or a held seat.
    [[nodiscard]] std::uint32_t Taken() const;
    // Whether any user has an open connection.
    [[nodiscard]] bool AnyConnected() const;

private:
    // Taken, under the lock.
    [[nodiscard]] std::uint32_t Count() const;
    // Left, under the lock.
    [[nodiscard]] bool HasLeft(std::uint64_t userId) const;

    std::uint32_t capacity_;
    mutable std::mutex mutex_;
    // Each seated user's open connections.
    std::map<std::uint64_t, std::uint32_t> connections_;
    std::set<std::uint64_t> held_;
    std::set<std::uint64_t> left_;
    std::set<std::uint64_t> quit_;
    // Set (LeaveAllBut): the users the match goes on with.
    std::optional<std::set<std::uint64_t>> stayed_;
    std::set<std::uint64_t> settled_;
};

// A user's entry into this match (save-loadout declaration 6.3): the request it handed in, the entries of its list the
// entry refused, and the player made from that list (entryPlayer; it may be gone since).
struct HandInEntry final {
    std::uint64_t request = 0;
    std::vector<RefusedEntry> refused;
    K::EntityId player = 0;
};

// A seat whose connection ended (disconnect-keep-seat declaration 4.2): its player, which stays in the World with its
// input cleared, and the tick it was left at. broughtOn: its player came along from the leg before (SeatCarriedOn) and no
// connection of its user has taken it over here yet (its Client is loading, or away): its time runs from the match's
// start (AwayTicks), and the start does not count it as come (StartMatch).
struct VacantSeat final {
    K::EntityId player = 0;
    std::uint64_t sinceTick = 0;
    bool broughtOn = false;
};

// A user's player on its way to the next leg (pvp-save-next-leg declaration 4.1): the entry it was made from, and what it
// holds as the leg ends. The hand-in is the match's: the user's Client hands the same request in on the next leg and
// takes the player over; the list it sends is not read.
struct CarriedOn final {
    std::uint64_t request = 0;
    std::vector<RefusedEntry> refused;
    std::vector<CarriedItem> items;
};

// A hand-in kept for its connection's seat: whose, its request and its list.
struct PendingHandIn final {
    std::uint64_t userId = 0;
    std::uint64_t request = 0;
    std::vector<CarriedItem> items;
};

// Match: which player each connection (its Peer entity) controls. A newer connection of the same user takes the
// player over from the older one; a connection that ends leaves only the player it still controls. And the hand-in
// (save-loadout declaration 6.3): whether a connection is seated only once its hand-in came (the stage's entry rules take
// the carried items) and how long it waits for it (WorldOptions::handInTimeoutSeconds), then its state (kept until the Match ends: they are the
// protocol's receipts, not the players' items): the connections waiting for their hand-in (since which tick), the
// hand-ins not used yet (by the Peer that sent them, never by user: two connections of one user do not overwrite each
// other), each user's entry, and the settlements made (by user and request: what was sent, to send it again). And the
// vacant seats (disconnect-keep-seat declaration 4.2), by user: a player nobody controls, kept for the seat rules'
// hold_seconds (ExpireVacantSeats), taken over by a connection of its user (with waitForHandIn, once its hand-in names
// the player's entry: TakeHandIns). And the players that leave as dead (their users left the match by themselves:
// LeaveOnRequest, HandInDesk::Answer; or their rounds failed: SettleRounds), for LeaveAsDead, which takes each in the frame it is noted (one seated in that
// frame, in the next).
struct SeatedPlayers final {
    static constexpr bool kInSummary = false;
    std::map<K::EntityId, K::EntityId> byPeer;
    std::map<std::uint64_t, VacantSeat> vacant;
    bool waitForHandIn = false;
    // Whether a player whose round is over waits here for the others: this leg settles rounds (waitForHandIn), the Match
    // moves on from it, and the rules say so (sim::AfterExtract::Wait).
    bool waitsForTeam = false;
    double handInTimeoutSeconds = 0.0;
    std::map<K::EntityId, std::uint64_t> waiting;
    std::map<K::EntityId, PendingHandIn> pending;
    std::map<std::uint64_t, HandInEntry> entries;
    std::map<std::uint64_t, std::map<std::uint64_t, CarriedOut>> settled;
    // ExpeditionProgress::settled, as this World found it, less those whose users handed another request in since.
    std::map<std::uint64_t, CarriedOut> settledBefore;
    // ExpeditionProgress::carriedOn, as this World found it, until SeatCarriedOn has made their players. Nobody is seated and
    // no hand-in is read before.
    std::map<std::uint64_t, CarriedOn> carriedOn;
    // ExpeditionProgress::cameCarrying: where it did not, one that comes for an earlier settlement does not play here.
    bool cameCarrying = false;
    std::vector<K::EntityId> leavingAsDead;
};

struct MatchSeats final {
    static constexpr bool kInSummary = false;
    std::shared_ptr<Seats> seats;
};

// The Match: the names of the room's members by user (WorldOptions::playerNames), which NamePlayers gives their
// players. Not decision data.
struct PlayerNames final {
    static constexpr bool kInSummary = false;
    std::map<std::uint64_t, std::string> byUser;
};

// The Match's admission without a key (a Match started by hand, --connect, the tests): the seats only. A refusal is
// Refused with its code and name as the detail (match::EncodeAdmissionRefusal).
[[nodiscard]] N::ServerHost::Admission SeatAdmission(std::shared_ptr<Seats> seats);

// What a Match the matches service started checks first (gateway declaration D5): its own key and id, and the wall
// clock in Unix seconds (an admission is not decision data, net D-9).
struct AdmissionCheck final {
    std::vector<std::byte> key;
    std::uint64_t matchId = 0;
    std::function<std::int64_t()> nowUnixSeconds;
};

// The token (match/AdmissionToken.hpp), then the seats; a refusal is Refused with its code and name as the detail
// (match::EncodeAdmissionRefusal). Security is not in this line (the user, 2026-11-25: "現在不用考慮資安"): no TLS, no
// rate limit.
[[nodiscard]] N::ServerHost::Admission MatchAdmission(std::shared_ptr<Seats> seats, AdmissionCheck check);

// The allotter ranges: the Match's entities and every Client's own (render, sound) ones; kArenaEntity is outside both.
inline constexpr GYO::Engine::EntityIds::EntityIdsOptions kMatchIds{1, 1'000'000};
inline constexpr GYO::Engine::EntityIds::EntityIdsOptions kClientIds{1'000'001, 2'000'000};

// Where a Match is in its expedition (E2-J1), kept by its program across the World's replacements (as Seats are): the
// expedition (an index into GameContent::expeditions), the leg it plays and the users that leg's start waits for (the
// first leg: the room's members; a later one: those connected when the leg before it ended, E2-J4). The Match World's
// description reads it each time the World is built (WorldOptions::expedition); MoveOnToNextLeg moves it on.
struct ExpeditionProgress final {
    std::size_t expedition = 0;
    std::size_t leg = 0;
    std::vector<std::uint64_t> expectUsers;
    // How many times the Match moved on: each World rolls its own loot, also one that plays a leg again (LootSeedOf).
    std::uint64_t moves = 0;
    // Each user's last settlement in an earlier World of the match (its CarriedOut may not have come: the connection ended
    // first), until the user hands another request in (SeatedPlayers::settledBefore).
    std::map<std::uint64_t, CarriedOut> settled{};
    // The players that came along from the leg before, by user (NextLeg::carries; none else).
    std::map<std::uint64_t, CarriedOn> carriedOn{};
    // Whether the leg before took the carried items (whichever leg it leads to: a failure's may be another than the next).
    bool cameCarrying = false;
    // The item requests carried out in the earlier Worlds of the match, of every user: one whose answer was lost is asked
    // again in the next World, and must not be carried out twice.
    ItemRequestRecord requests{};
};

struct WorldOptions final {
    std::shared_ptr<const GameContent> content{};
    // The arena the World plays (an index into content->arenas): its map is read while the World generates.
    std::size_t arena = 0;
    // The Match and a Client: the team rule the room chose (an index into content->rules.teamRules). A Local World plays the
    // solo team rule and does not read it (GameContent::RulesOf).
    std::size_t teamRules = 0;
    // The stage the World plays (an index into content->rules.stages: its leg's).
    std::size_t stage = 0;
    // A Client: its user id (NetProductOptions::userId). The Match: 0.
    std::uint64_t localUser = 0;
    // The Match: its seats (Seats); a Client: none.
    std::shared_ptr<Seats> seats{};
    // Local: the spawn index of the local player (taken modulo the arena's spawns; the product picks it at random).
    std::size_t spawn = 0;
    // Local: where its player stands first instead, when a standing body has room there (none: at spawn).
    std::optional<sim::SpawnPoint> start{};
    // Local: the seconds left of the time limit as the match begins (none, or more than the limit: all of it).
    std::optional<double> timeLeft{};
    // The Match: the users the start waits for (the room's members; none: played from the first step), and how long
    // after the first player came it waits at most (0: no limit).
    std::vector<std::uint64_t> expectUsers{};
    std::uint32_t startDeadlineSeconds = 60;
    // The Match: the room's members' names by user (match::ParsePlayerNames; none: every player's name is empty).
    std::map<std::uint64_t, std::string> playerNames{};
    // Where the map's walls are built (the Product's worker; not owned, it outlives the World). None: in the System,
    // on the World's thread.
    GYO::Engine::Asset::AssetExecutor* jobs = nullptr;
    // The Match and Local: what each user enters carrying, as the program gives it (CarriedAtEntry; none: every player
    // enters with nothing). Not the save's: a Client hands those in at the Match (on a stage whose entry rules take them).
    std::map<std::uint64_t, std::vector<CarriedItem>> carried{};
    // The Match: how long a connection waits for its hand-in before the Match closes it, when the stage's entry rules
    // take the carried items (TakeHandIns; otherwise a connection is seated at once with nothing): match.json's
    // hand_in.timeout_seconds (the program gives it; no value of its own here).
    double handInTimeoutSeconds = 0.0;
    // The Match: how many bytes of newly sent entities it starts sending each Peer per tick (net's
    // NetEntry::SpawnBytesPerTick; 0: no limit): match.json's replication.spawn_bytes_per_tick (the program gives it).
    std::uint32_t spawnBytesPerTick = 0;
    // The Match: its id (MatchInfo::matchId).
    std::uint64_t matchId = 0;
    // The Match and Local: the seed drawn for the match's loot (world/Loot.hpp LootSeed). It is no part of matchId, which
    // every Client is told. A Client: 0, not read.
    std::uint64_t lootSeed = 0;
    // The Match: where it is in its expedition (E2-J1; none: it plays arena and stage, and nothing follows them). The
    // Match World's description reads it each time it builds the World and sets arena, stage, expectUsers and movesOn
    // from it (the values given for them are replaced); BuildWorld reads those, and this for the leg after it (NextLeg)
    // and how many times the Match moved on (LootSeedOf).
    std::shared_ptr<const ExpeditionProgress> expedition{};
    // The Match: this leg has one after it the Match moves on to (NextLeg::exists): the expedition has a leg after it
    // and this leg's stage does not take the carried items, or its players wait for each other after their rounds
    // (sim::AfterExtract::Wait), or the next leg takes them too; else a leg that takes them ends each player's match.
    bool movesOn = false;
    // The Match: this leg and the next one both take the carried items (NextLeg::carries).
    bool carriesOn = false;
};


// Local: where its player first stands (WorldOptions::spawn, start).
struct LocalSpawn final {
    std::size_t index = 0;
    std::optional<sim::SpawnPoint> start{};
};
void HashValue(K::Hasher&, const LocalSpawn&);

// Local: where its player first stood (none: it is not there yet), and whether that is a spawn because LocalSpawn::start
// had no room. For the program to tell; no rule reads it.
struct LocalStart final {
    static constexpr bool kInSummary = false;
    std::optional<GYO::Engine::Math::Vec3> at{};
    bool moved = false;
};

// The authority's start (StartMatch): the users it waits for, when the first player came, the deadline after that.
struct MatchStart final {
    std::vector<std::uint64_t> expect;
    std::optional<std::uint64_t> firstTick;
    std::uint32_t deadlineSeconds = 0;
    // The steps of its time limit that are over as it starts (WorldOptions::timeLeft).
    std::uint64_t over = 0;
};
void HashValue(K::Hasher&, const MatchStart&);

// A death of a player as a save counts it: a dead player whose respawn tick (set when it dies) was not seen before.
// respawnSeen: the last one seen for that player.
[[nodiscard]] bool CountDeath(const PlayerCombat& combat, std::uint64_t& respawnSeen) noexcept;

// Local: the deaths of its player so far (CountDeath).
struct LocalDeaths final {
    std::uint64_t count = 0;
    std::uint64_t respawnSeen = 0;
};
void HashValue(K::Hasher&, const LocalDeaths&);

// Whether this leg of the expedition has ended (safehouse-phase1 declaration S1-J5, J6): written once by what ends it
// (the deploy gates: world/Fixtures.hpp), at the authority (a Match or a Local World), never taken back. At the Match,
// with no next leg (NextLeg), EndLeg ends the game of every player there from then on; with one, the Match moves on to
// it. A Local World's product reads it (the single player's game ends).
struct LegEnd final {
    bool ended = false;
};
void HashValue(K::Hasher&, const LegEnd&);
// Match -> a Client (peer, a connection-scoped server message on kMatchFlowChannel, the Product's: SetGameNet;
// world-generation-gate declaration revision 2, 3): the leg this Match World plays -- its arena, team rule and stage (content ids). Each Match World tells
// each Peer when it connects to it; a Client reads it as FromServerWorld<WorldLeg> in whichever World it runs. The Peer
// is not on the wire: a Client reads 0.
struct WorldLeg final {
    static constexpr bool kInSummary = false;
    K::EntityId peer = 0;
    std::string arenaId;
    std::string teamRulesId;
    std::string stageId;
    // The same leg (the Peer aside).
    [[nodiscard]] bool SameLeg(const WorldLeg& other) const {
        return arenaId == other.arenaId && teamRulesId == other.teamRulesId && stageId == other.stageId;
    }
    friend bool operator==(const WorldLeg&, const WorldLeg&) = default;
};

// The game's part of the net Module's product options, the same at the Match and a Client: its channels
// (NetChannels) and its connection-scoped messages (WorldLeg), registered once in the Product, not in its Worlds.
void SetGameNet(N::NetProductOptions& options);

// The leg this World is built on (both networked ends): the WorldLeg a Match World tells, a Client World's own.
struct ThisLeg final {
    static constexpr bool kInSummary = false;
    WorldLeg leg;
};

// A Client: the leg of each Match World its connection met (WorldLeg, by the Match World's generation; the newest
// kKnownLegs), carried from one Client World to the next (CarryOver).
inline constexpr std::size_t kKnownLegs = 4;
struct KnownLegs final {
    static constexpr bool kInSummary = false;
    std::map<std::uint32_t, WorldLeg> byGeneration;
};

// A Client World following the Match (world-generation-gate declaration revision 2, 3; net's NetJoin::Manual): the
// Match World it asked to join, the newest Match World it was told replaced the one it mirrors (net's
// ServerWorldReplaced), and the leg to build the game on again (moveTo, read by the Client's program): the replacing
// Match World's leg once it is known, or, while this World mirrors none, the leg of the newest Match World it knows
// when that is not its own.
struct LegFollow final {
    static constexpr bool kInSummary = false;
    std::optional<std::uint32_t> joined;
    std::uint32_t replaced = 0;
    std::optional<WorldLeg> moveTo;
};

// The Match: the leg after this one (safehouse-phase2 declaration E2-J2, J3). exists: the Match moves on from this leg
// (WorldOptions::movesOn), to the leg `to` (an index into the expedition's: the one after this one, LegAfter; none:
// this is the last).
// Once the leg has ended (LegEnd) and every connected player that set off is ready to go, EndLeg sets due, once: the
// users connected then are those the next leg waits for (expect), and the players in vacant seats depart. Where the
// players wait after their rounds, MoveOnTogether sets it once nobody connected is still in one, and `to` is the
// expedition's afterFailure when every round failed; with none it is never due, and the connections are let go
// (hearing: those that can be told and were not yet). carries: this leg and the next one take the carried items: whoever
// sets off at a gate is not settled, and every player there, one in a vacant seat too, comes along with what it holds
// (ExpeditionProgress::carriedOn). The Match's program reads it after the frame and builds the World again on the next
// leg (MoveOnToNextLeg); the new World tells each Peer its leg (WorldLeg).
struct NextLeg final {
    static constexpr bool kInSummary = false;
    bool exists = false;
    bool carries = false;
    bool due = false;
    std::vector<std::uint64_t> expect;
    std::optional<std::size_t> to;
    std::optional<std::size_t> afterFailure;
    std::set<K::EntityId> hearing;
};

// EndLeg as an order target (the Match's Main/Update, before SettleRounds).
struct EndLegSystem final {
    static constexpr std::string_view kName = "EndLeg";
};

// Registers the game in the World (the table above). The World's description carries AuthorityOptions
// {ServerAuthorityStrategy}, dynamicInsert = false, the id range and, at the networked ends, NetWorldOptions and, at a
// Client, RollbackOptions{StateRollbackStrategy} (MatchWorld, ClientWorld and LocalWorld do that).
void BuildWorld(O::WorldSetup& setup, const WorldOptions& options, WorldEnd end);

// The World descriptions of the three ends, named "Game".
[[nodiscard]] O::WorldDescription MatchWorld(WorldOptions options);
// The Match's program between two frames (E2-J2): when its World's leg is over and a next one is due (NextLeg::due)
// and every server message of the World went to its connection (net's NetOutbox is empty: a frame without a step
// leaves them for the next; every Peer was told where it goes, NextLeg), progress moves on to it (NextLeg::to; its users:
// NextLeg::expect) and the World "Game" is built again from its description (which reads progress:
// WorldOptions::expedition). true: it moved on. When the World cannot be built again, progress stays where it was (the
// error is returned; the older World goes on, its next leg still due).
[[nodiscard]] GYO::Engine::Base::Result<bool, O::OrchestrationError> MoveOnToNextLeg(O::Product& product, ExpeditionProgress& progress);
[[nodiscard]] O::WorldDescription ClientWorld(WorldOptions options);
[[nodiscard]] O::WorldDescription LocalWorld(WorldOptions options);

// The reload of the weapon a player holds, for its animation: when it ends (0: none) and how long it takes (the
// weapon's final reload seconds).
struct HeldReload final {
    std::uint64_t reloadEndTick = 0;
    double reloadSeconds = 0.0;
};

// The change of weapons a player is making, for its clips (ActiveItem, ItemUse): while changing, the weapon in hand
// put away from since over hideSeconds (its final hide seconds); the weapon in hand taken out until readyTick over
// drawSeconds (its final draw seconds; readyTick 0: not taken out). Using an item since usingSince (0: it uses none),
// the weapon in hand is put away from then and kept down.
struct HeldChange final {
    bool changing = false;
    std::uint64_t since = 0;
    double hideSeconds = 0.0;
    std::uint64_t readyTick = 0;
    double drawSeconds = 0.0;
    std::uint64_t usingSince = 0;
    friend bool operator==(const HeldChange&, const HeldChange&) = default;
};

// The change of weapons of a player's ActiveItem and the item it uses, with the final rules of the weapon in its hand
// (none: it holds none; putting away and taking out then take no time). The Match and a Client both make it this way.
[[nodiscard]] HeldChange HeldChangeOf(const ActiveItem& active, const ItemUse& use, const std::optional<sim::WeaponRules>& inHand);

// What a player holds (sim::AnimationInput::holding): 0 no weapon, else the weapon table's index + 1.
[[nodiscard]] std::uint32_t HoldingOf(std::optional<std::uint32_t> weapon);

// Which of its shot rule's clips a player's last shot plays (sim::AnimationInput::shotClip; unarmed-punch declaration
// 4.6): a hash of its user and its shots so far. Both are replicated and a step simulated again restores the shots, so
// the Match and every Client pick the same clip, which places the hit shapes. It picks a clip, never a value of the shot.
[[nodiscard]] std::uint32_t ShotClipOf(const Owner& owner, const PlayerCombat& combat);

// What one player is doing for its animation, from its state at tick (seconds are the World's steps of
// stepNanoseconds). change: its change of weapons (HeldChangeOf; the first person's clips and the body's lowered pose
// read it); holding: what it holds (HoldingOf); its shot's clip from its owner (ShotClipOf).
[[nodiscard]] sim::AnimationInput AnimationInputOf(const Owner& owner, const PlayerBody& body, const PlayerCombat& combat,
                                                   const HitLog& hits, const HeldReload& reload, std::uint64_t tick,
                                                   std::uint64_t stepNanoseconds, const HeldChange& change, std::uint32_t holding);

// The item in a holder's slot (0: none): the held item whose ItemIn names the slot (never HeldItems' order, which the
// two ends do not share).
[[nodiscard]] K::EntityId ItemInSlot(K::World& world, K::EntityId holder, std::uint32_t slot);

// The weapon a player holds and its final rules (world/Wielding.hpp WieldedBy): the item in its ActiveItem's slot when
// that is a weapon, or its default weapon when ActiveItem is 0 (none: the slot holds no weapon).
[[nodiscard]] std::optional<Wielded> WieldedOf(K::World& world, K::EntityId player);

// The item a player holds as its weapon (WieldedOf's item; 0: none, or its default weapon, which is no item).
[[nodiscard]] K::EntityId HeldWeapon(K::World& world, K::EntityId player);

// The rounds a player carries of a caliber: the counts of its stacks of that ammunition (what a reload takes from).
[[nodiscard]] std::uint32_t CarriedRounds(K::World& world, K::EntityId player, const std::string& caliber);

// The player a Client controls (its own Owner), or 0 before the Match's player has reached it.
[[nodiscard]] K::EntityId OwnPlayer(K::World& world);

} // namespace object_fps_pvp::world
