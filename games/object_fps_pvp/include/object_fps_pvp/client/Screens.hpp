#pragma once

// The Client's screens (game-flow declaration 3.1; the start screen, playtest 2026-11-26 item 6): one Product, its Worlds replaced when the screen changes, the window
// and the World that draws staying (R1b: the Render World reads the new Frame World).
//
//   World    units (fixed: the description)               build, by the screen
//   "Solo"   the game's Local World, no net (own thread)   SoloGame: the game, its player at a random spawn; else empty
//   "Sim"    the game's client World and net (own thread)  MultiGame: the game and its NetConnectTarget; else empty
//                                                          (ResumeMatch too: each of its attempts is a MultiGame)
//   "Frame"  window, input, cameras, world_ui, sdl_window  each screen its own (the menu, the lobby, the game)
//   "Render" extracts from "Frame", ui_render, sdl_gpu      never replaced
//
// The screen now is the Product's one ScreenDirector (O-15, made by ConfigureClient); each World's build reads it. The
// Gateway's client (Gateway.hpp) is a Resource of every Frame World, carried from screen to screen with its session. A
// screen's System asks for the next one by writing the Frame World's ScreenRequest; between two frames the runner asks
// ScreenChangeWanted and, when it is true, calls ChangeScreen (sdl_window's SDLWindowBetweenFrames).

#include "engine/kernel/Kernel.hpp"
#include "object_fps_pvp/client/Gateway.hpp"
#include "object_fps_pvp/client/PlayRequest.hpp"
#include "object_fps_pvp/client/Save.hpp"
#include "object_fps_pvp/client/Settings.hpp"
#include "object_fps_pvp/present/UiLines.hpp"
#include "object_fps_pvp/sim/EntryRules.hpp"
#include "object_fps_pvp/world/Carried.hpp"
#include "object_fps_pvp/world/Config.hpp"
#include "object_fps_pvp/world/RoundReport.hpp"

#include "engine/net/NetService.hpp"
#include "engine/os/SocketAddress.hpp"
#include "engine/orchestration/Orchestration.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace object_fps_pvp::client {

namespace O = GYO::Engine::Orchestration;

enum class Screen : std::uint8_t {
    Menu,       // the main menu: solo, multiplayer, settings, quit
    Splash,     // the start screen: under the engine's boot logo, the content loads; then ClientStart::afterSplash
    SoloRoom,   // single player: the room before a game (the merchant and the tasks have their place), the record
    SoloGame,   // a single player's game: no server
    Lobby,      // multiplayer: the Gateway's rooms (create one, or join one)
    Room,       // multiplayer: a room's members get ready; its owner starts it
    MultiGame,  // a game connected to a Match
    // A game the player may still be in, being joined again (disconnect-keep-seat declaration 4.7): "再接続中…"
    // until an attempt (a MultiGame) takes the player over, the game is judged ended, or the player gives it up.
    ResumeMatch,
};

// A multiplayer game's entry (save-loadout declaration 6.3 point 1): its request (drawn once, kept for the game), the
// list it hands in (the save's carried list when the game was entered), whether the Match's receipt was taken into
// the save, whether the save has the entry (written before the first hand-in, until the game is settled or left), and the
// last leg a receipt was written on (SaveEntry::leg, as the save has it).
struct EntryCarried final {
    static constexpr bool kInSummary = false;
    std::uint64_t request = 0;
    std::vector<world::CarriedItem> items;
    bool receipt = false;
    bool inSave = false;
    std::optional<EntryLeg> leg{};
    friend bool operator==(const EntryCarried&, const EntryCarried&) = default;
};

// A multiplayer game's deaths of the own player (world::CountDeath on its copy), until they are written with the game's
// end: those of the leg it last died on, the respawn tick of the last one counted there (a leg's ticks begin anew), and
// those of the legs before it that are in the record. Only in memory: a Client that crashes loses them.
struct MultiDeaths final {
    static constexpr bool kInSummary = false;
    EntryLeg leg{};
    std::uint64_t count = 0;
    std::uint64_t respawnSeen = 0;
    std::uint64_t earlier = 0;
    // Those the record takes; those on one leg.
    [[nodiscard]] std::uint64_t Recorded() const noexcept { return earlier + (leg.counted ? count : 0); }
    [[nodiscard]] std::uint64_t On(const std::uint32_t world) const noexcept { return leg.world == world ? count : 0; }
    friend bool operator==(const MultiDeaths&, const MultiDeaths&) = default;
};

// A ResumeMatch under way (disconnect-keep-seat declaration 4.7), carried by its screens (the "再接続中…" screen and
// each attempt, a MultiGame): the save's entry it joins again (the ResumeMatch screen reads it), how long it has run
// (nanoseconds; each screen adds its own: its give-up is the entry's hold_seconds from the start), when its last attempt
// began and how many were made, whether it began when the Client started (then an ended game goes on to
// ClientStart::afterSplash; else to the lobby), and the connection the game had when it began in the game (its Match,
// the entry's address; none at the start: the entry's address is read).
// A player of a team that stays together joins again with nothing in the save too (pvp-extraction-loop declaration 2.5):
// entry then only says where the game is, and settledIn the raid the player's round was settled in (that Match World's
// generation; none: in no raid): nothing is handed in there, and a later raid takes a new entry.
struct ResumeState final {
    SaveEntry entry{};
    std::int64_t spent = 0;
    std::optional<std::int64_t> lastAttempt{};
    std::uint64_t attempts = 0;
    bool atStart = false;
    std::optional<std::uint32_t> settledIn{};
    std::optional<GYO::Engine::Net::NetConnectTarget> connect{};
};

// What an attempt's connection that ended says of the game (disconnect-keep-seat declaration 4.7's table): it is
// over for this Client (refused by the Match -- it left, or the match is full, or a refusal without a code this build
// knows --, or a Client that can never join it: the net's protocol, fingerprint, step or ids differ; closed by the
// Match), or it may still be joined (the token, the challenge, no answer yet). A refusal is read by the code in its
// detail (match::DecodeAdmissionRefusal), never by its text.
enum class ResumeVerdict : std::uint8_t { Ended, Retry };
[[nodiscard]] ResumeVerdict JudgeAttemptEnd(GYO::Engine::Net::DisconnectReason reason, std::string_view detail) noexcept;

// One kind of item on the round's page: how many of it, and how many places it took (a stack is one).
struct RoundItem final {
    std::string item;
    std::uint64_t quantity = 0;
    std::uint64_t pieces = 0;
    friend bool operator==(const RoundItem&, const RoundItem&) = default;
};

// What a round came to (pvp-result-page declaration), for the page the game shows once the player is back on a leg: how
// it ended, in the player's words for a status line and as its cause; how long it was played and whom it killed; what
// was taken out, or when it failed what is gone (packs' contents too, a kind once); the round's deaths; whether the save
// was written, or why not; and whether a failed round left the player what it set out with.
struct RoundSummary final {
    std::string title;
    world::RoundCause cause = world::RoundCause::Extracted;
    std::uint32_t seconds = 0;
    std::uint32_t playersKilled = 0;
    std::vector<RoundItem> items{};
    std::uint64_t deaths = 0;
    std::string record{};
    bool recorded = false;
    bool kept = false;
};

// A screen to go to and what it needs.
struct ScreenChange final {
    Screen screen = Screen::Menu;
    // The line the screen shows first (why it came back); empty: its own.
    std::string status{};
    // MultiGame: whom the Sim World connects to.
    std::optional<GYO::Engine::Net::NetConnectTarget> connect{};
    // The Gateway's room: Room, the room entered; MultiGame, the room the game came from (0: none, --connect).
    std::uint64_t room = 0;
    // SoloGame, MultiGame: the arena played, by its id (the leg of the room's expedition); empty, or one this Client
    // does not have: the Client's own (ClientOptions::arena; a Match then says which it plays).
    std::string arena{};
    // MultiGame: the team rule played, by its id (the room's); empty, or one this Client does not have: the Client's own
    // (ClientOptions::teamRules; a Match then says which it plays). The single player's game plays the solo team rule.
    std::string teamRules{};
    // SoloRoom, SoloGame, MultiGame: the expedition the room chose (its map), by id; the single player's room comes
    // back to it.
    std::string expedition{};
    // SoloGame, MultiGame: the stage played, by its id (the leg's); empty, or one this Client does not have: the first
    // installed one (a Match then says which it plays).
    std::string stage{};
    // SoloGame: the leg of the expedition it is (an index; its arena and stage are the leg's).
    std::size_t leg = 0;
    // SoloGame: the player came out of a multiplayer game into this safehouse (pvp-extraction-loop declaration 2.4), so its
    // way out is the lobby, not the single player's room; kept from leg to leg.
    bool afterMulti = false;
    // SoloGame: what the player enters carrying (the save's carried list, read by EnterSoloGame when the stage takes it;
    // none otherwise).
    std::vector<world::CarriedItem> carried{};
    // SoloGame: the level editor's request it is played for (client/PlayRequest.hpp): the player begins where it asks and
    // the game answers it; no game after it does. In ClientStart::afterSplash the rest of the change is made from it once
    // the content is there (EnterPlay).
    std::optional<PlayRequest> play{};
    // MultiGame: its entry. Given by a game built again for the same Match (another team rule or arena: LeaveOnEnd) and
    // by ResumeMatch (the entry it joins again); none: entering the screen makes a new one (EnterGame), whose carried
    // list the first hand-in reads from the save (HandIn).
    // ResumeMatch: the game's entry when it came from the game (none: the save's, at the start).
    std::optional<EntryCarried> entry{};
    // MultiGame, ResumeMatch: the deaths the game counted so far (a game joined again goes on counting).
    MultiDeaths deaths{};
    // ResumeMatch, and a MultiGame that is its attempt.
    std::optional<ResumeState> resume{};
    // SoloGame, MultiGame: the round the player comes back from (none: it does not come from one).
    std::optional<RoundSummary> round{};
};

// The Frame World's request for the next screen (written by a screen's System; the runner reads it between frames).
struct ScreenRequest final {
    static constexpr bool kInSummary = false;
    std::optional<ScreenChange> next;
    // The change waits, each for its own reason: this World's picture still has something to show (held, GamePage::TimeUp); what
    // was asked of the Match for the stash is not answered yet (waitsForStash, WaitForStash). What is asked for stays asked.
    bool held = false;
    bool waitsForStash = false;
};

// What the program reads after the runner returns, carried from screen to screen (a Resource of the Frame World,
// CarryOver).
struct FrameNotes final {
    static constexpr bool kInSummary = false;
    std::int64_t framesLeft = -1;  // > 0: the frames before the window closes itself (--frames); -1: never
    bool shown = false;            // a screen's document was laid out
    std::string failure{};           // why a screen's document was not shown (empty: no failure seen)
    std::string mismatch{};          // the Match's content differs from this Client's
    std::string endReason{};         // why the last connection ended (net's reason and its detail)
    std::string map{};               // why the game's map did not load
    std::string content{};           // why the content did not load (the start screen closes the window)
    std::string play{};              // why the play the level editor asked for did not begin (the window closes)
};

// The screen now, the Product's one (O-15). Written only between frames, by ChangeScreen.
class ScreenDirector final {
public:
    explicit ScreenDirector(ScreenChange first) : current_(std::move(first)) {}
    [[nodiscard]] const ScreenChange& Current() const noexcept { return current_; }
    void Enter(ScreenChange change) { current_ = std::move(change); }

private:
    ScreenChange current_;
};

// Product options: the first screen, the frame budget, and this player's directory (none: the menu, no budget, no
// directory -- nothing is saved).
struct ClientStart final {
    ScreenChange first;
    std::int64_t frames = -1;
    // The directory of this player's files (the user's data directory and the profile); empty: none.
    std::string dataDirectory;
    // The Gateway (its HTTP address).
    GYO::Engine::OS::SocketAddress gateway = GYO::Engine::OS::SocketAddress::Loopback(7700);
    // The settings the program started with, and their file (empty: not saved).
    ClientSettings settings;
    std::string settingsPath;
    // The name this player signs in with at the Gateway (PlayerNameCandidate; empty: none).
    std::string name;
    // Where the start screen goes once the content is loaded and the boot logo has faded (the menu, --connect's game or
    // --play's).
    ScreenChange afterSplash;
    // The content's client/client.json (world/Config.hpp; the program reads it before it starts).
    world::ClientConfig config;
};


// An address as --connect and a room's connect give it: an IPv4 address and a port (A.B.C.D:P, port 1 to 65535).
[[nodiscard]] std::optional<GYO::Engine::OS::SocketAddress> ParseMatchAddress(std::string_view text);

// What a room can choose as its map: an installed expedition (world::ExpeditionContent), its id, the name the player
// reads (empty where it has none yet: its file repeats the id), the arena and the stage of its first leg, by id, and what the
// single player's game there does with the save's carried items (the solo rules' entry on that stage).
// timeLimitSeconds: the time limit of the first of its legs that has one (each leg counts its own, and the first leg may be
// a safehouse without one; none: no leg has one, or not known). hasExtraction: a leg has a place to evacuate from.
struct ExpeditionChoice final {
    std::string id{};
    std::string name{};
    std::string arena{};
    std::string stage{};
    sim::EntryRules soloEntry{};
    std::optional<std::uint32_t> timeLimitSeconds{};
    bool hasExtraction = false;
    // Some leg of it has the player with what the save carries (its entry takes it or wears it).
    bool bringsCarried = false;
};

// A team rule a room can be made with: an installed team rule (world::TeamRulesContent), its id and the name the player reads.
struct TeamRulesChoice final {
    std::string id;
    std::string name;
};

// What a room can be made with: the installed team rules (never none), the installed expeditions (never none; any team
// rule plays any of them) and the single player's team rule (an index into teamRules).
struct RoomChoices final {
    std::vector<TeamRulesChoice> teamRules;
    std::vector<ExpeditionChoice> expeditions;
    std::size_t soloTeamRules = 0;
};

// The Gateway's screens' words (GatewayScreen.cpp): what the player reads for a call that went wrong (gateway: its
// address), for a room's team rule (the installed team rule's name; one this Client does not have, its id), and for its
// map.
[[nodiscard]] std::string GatewayErrorText(const present::UiLines& lines, const GatewayResult& result, const std::string& gateway);
[[nodiscard]] std::string TeamRulesText(const std::vector<TeamRulesChoice>& choices, std::string_view id);
// A room's map (an expedition's id): the installed expedition's name; one this Client does not have, its id.
[[nodiscard]] std::string ExpeditionName(const std::vector<ExpeditionChoice>& expeditions, std::string_view expedition);
// A room's map: the installed expedition (one this Client does not have: its id for its name, no arena and no stage --
// the Match says what it plays).
[[nodiscard]] ExpeditionChoice ChoiceOf(const std::vector<ExpeditionChoice>& expeditions, std::string_view expedition);
// A room's number as the player reads it: six digits in two groups ("481 603"); one of another length as it is.
[[nodiscard]] std::string RoomNumberText(std::uint64_t room);
// What the player reads for a player (display-name declaration 5.3): the name they signed in with, or "Player <userId>"
// when they have none. The room and the game's overhead labels show the same words.
[[nodiscard]] std::string PlayerLabel(const present::UiLines& lines, std::uint64_t userId, std::string_view name);

// Whether the Sim World plays (connects) in this screen; whether the Solo World plays.
[[nodiscard]] bool SimPlays(Screen screen) noexcept;
[[nodiscard]] bool SoloPlays(Screen screen) noexcept;

// The player's save (Save.hpp) in the player's directory (empty directory: none).
[[nodiscard]] std::string SavePath(const std::string& dataDirectory);

// The runner's part: whether the Frame World asks for another screen.
[[nodiscard]] bool ScreenChangeWanted(O::Product& product);
// Enters the requested screen: the Solo and Sim Worlds are replaced when their part changes (into or out of SoloGame,
// MultiGame), then the Frame World (the Render World reads the new one). A refused replacement is returned as it came;
// the ScreenDirector already names the new screen then (the runner ends the Product on the error: nothing reads it again).
[[nodiscard]] GYO::Engine::Base::Result<void, O::OrchestrationError> ChangeScreen(O::Product& product);

} // namespace object_fps_pvp::client
