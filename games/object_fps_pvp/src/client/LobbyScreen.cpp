// The lobby (Screen::Lobby; assets/object_fps_pvp/ui/pvp_lobby.json; game-flow declaration 3.4, pvp-lobby-screens
// declaration 2.1, 2.2): the Gateway's open rooms, polled every second, a page of them at a time, found by their number;
// the room picked and what is known of it; a room is joined, or made on the page "create" over it, and the room's screen
// follows. The player's record is the local save's (Save.hpp), read once when the lobby is entered (save-loadout
// declaration 6.7).
//
//   Main/Update  LobbyActions  the number typed (as it is typed), the row focused (the room picked, kept by its id), the
//                              pages' actions and the keys R (read the list again) and N (the page "create")
//                LobbyGateway  the calls: the list, the room picked, the join or the creation (-> the room's screen)
//                ShowLobby     what the pages read (UiBindings), when it changed

#include "client/ListRows.hpp"
#include "client/RoomChoices.hpp"
#include "client/RoomWords.hpp"
#include "client/ScreenBuilds.hpp"

#include "object_fps_pvp/client/Save.hpp"

#include "engine/input/Input.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/transform/Transform.hpp"
#include "engine/ui/UiRoot.hpp"
#include "engine/world_time/TimeTypes.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <utility>

namespace object_fps_pvp::client {

namespace Base = GYO::Engine::Base;
namespace I = GYO::Engine::Input;
namespace Ui = GYO::Engine::Ui;
namespace WT = GYO::Engine::WorldTime;

using present::Tell;
using present::UiLine;

namespace {

struct LobbyActionsSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.LobbyActions";
};
struct LobbyGatewaySystem final {
    static constexpr std::string_view kName = "object_fps_pvp.LobbyGateway";
};

constexpr std::int64_t kListEvery = 1'000'000'000;
// The rows of a page, by the ids of the buttons over them (pvp_lobby.json: room_list's max_items is their number).
constexpr std::array<std::string_view, 5> kRows{"row_0", "row_1", "row_2", "row_3", "row_4"};

// The lobby's own state.
struct LobbyState final {
    static constexpr bool kInSummary = false;
    std::vector<Room> rooms;   // as listed; a room keeps its place while others come and go
    std::string search;        // digits: only the rooms with them in their number are shown
    std::size_t page = 0;
    // The room picked, by id (0: none yet, the next list picks its first); found again in each new list. The id of one that
    // is gone stays until the player picks another.
    std::uint64_t picked = 0;
    // The room picked as GET /v1/rooms/{id} gave it: which one was asked for since the last list, and whose the answer is.
    std::uint64_t detailAsked = 0;
    std::uint64_t detailOf = 0;
    std::string owner;
    // The new room's team rule (an index into choices.teamRules) and map (an index into choices.expeditions: any team rule
    // plays any of them).
    std::size_t teamRules = 0;
    std::size_t map = 0;
    RoomChoices choices;
    std::optional<std::int64_t> listed;  // when the list was last asked for (none: ask now)
    bool asking = false;                 // a join or a creation is going
    std::string gateway;                 // its address, for the player's words
    std::string record;
    std::string status;  // what the player asked, or why the lobby came back
    std::string notice;  // the Gateway's state, from the polls
    GYO::Engine::Asset::Handle<Ui::UiAsset> document;
    bool creating = false;                  // the page "create" is over the lobby's
    bool editing = false;                   // the number is being typed
    std::optional<std::size_t> focusedRow;  // the row focused last frame
    bool changed = true;                    // the pages do not show this state yet
};

// The rooms shown, over all pages.
std::vector<const Room*> Found(const LobbyState& lobby) {
    std::vector<const Room*> found;
    for (const Room& room : lobby.rooms) {
        if (std::to_string(room.id).find(lobby.search) != std::string::npos) found.push_back(&room);
    }
    return found;
}
const Room* PickedRoom(const LobbyState& lobby) {
    const auto at = std::ranges::find(lobby.rooms, lobby.picked, &Room::id);
    return at != lobby.rooms.end() ? &*at : nullptr;
}
bool Full(const Room& room) { return room.players >= room.capacity; }

// What was said of the last thing the player did is over (not while the Gateway is asked: its answer is to come).
void ClearStatus(LobbyState& lobby) {
    if (lobby.asking) return;
    lobby.status.clear();
    lobby.changed = true;
}
// The player's pick.
void Pick(LobbyState& lobby, const std::uint64_t room) {
    if (lobby.picked == room) return;
    lobby.picked = room;
    lobby.changed = true;
    ClearStatus(lobby);
}
void PickRow(LobbyState& lobby, const std::size_t row) {
    const std::vector<const Room*> found = Found(lobby);
    const std::size_t at = lobby.page * kRows.size() + row;
    if (at < found.size()) Pick(lobby, found[at]->id);
}
// The first room of the page shown (0: no room is).
std::uint64_t FirstShown(const LobbyState& lobby) {
    const std::vector<const Room*> found = Found(lobby);
    return found.empty() ? 0 : found[lobby.page * kRows.size()]->id;
}
// After the rooms shown changed: the page of the room picked, or a page there is when it is not among them (false).
bool FollowPick(LobbyState& lobby) {
    const std::vector<const Room*> found = Found(lobby);
    const auto at = std::ranges::find(found, lobby.picked, &Room::id);
    lobby.changed = true;
    if (at == found.end()) {
        lobby.page = std::min(lobby.page, PageCount(found.size(), kRows.size()) - 1);
        return false;
    }
    lobby.page = static_cast<std::size_t>(at - found.begin()) / kRows.size();
    return true;
}
void SearchFor(LobbyState& lobby, const std::string& digits) {
    if (lobby.search == digits) return;
    lobby.search = digits;
    if (!FollowPick(lobby)) Pick(lobby, FirstShown(lobby));
}
void TurnPage(LobbyState& lobby, const bool next) {
    lobby.page = Turned(lobby.page, PageCount(Found(lobby).size(), kRows.size()), next);
    PickRow(lobby, 0);
    lobby.changed = true;
}
// A new list. The rooms already listed keep their order and the new ones come after them, so a row does not move from
// under the pointer when a room is made. A list picks no other room for the one picked: Enter would join a room the player
// did not choose.
void TakeRooms(const present::UiLines& lines, LobbyState& lobby, std::vector<Room> listed) {
    const auto placeBefore = [&lobby](const Room& room) { return std::ranges::find(lobby.rooms, room.id, &Room::id) - lobby.rooms.begin(); };
    std::ranges::stable_sort(listed, {}, placeBefore);
    const bool had = PickedRoom(lobby) != nullptr;
    lobby.rooms = std::move(listed);
    lobby.detailAsked = 0;
    FollowPick(lobby);
    if (lobby.picked == 0) lobby.picked = FirstShown(lobby);
    // Not on the page "create", which says the same status: it is not about the room being made.
    if (had && PickedRoom(lobby) == nullptr && !lobby.asking && !lobby.creating) lobby.status = Tell(lines, UiLine::LobbyRoomGone);
}

// What a text field takes: the digits of a room's number, those of an input method too (full width), without the space
// a number is shown with (a number copied and pasted).
std::string DigitsOf(const std::string_view text) {
    constexpr std::string_view kFullWidthLead = "\xEF\xBC";  // U+FF10 to U+FF19 in UTF-8: EF BC 90 to EF BC 99
    std::string digits;
    for (std::size_t i = 0; i < text.size(); ++i) {
        if (text[i] >= '0' && text[i] <= '9') {
            digits.push_back(text[i]);
        } else if (text.substr(i, 2) == kFullWidthLead && i + 2 < text.size()) {
            const int digit = static_cast<unsigned char>(text[i + 2]) - 0x90;
            if (digit >= 0 && digit <= 9) digits.push_back(static_cast<char>('0' + digit));
            i += 2;
        }
    }
    return digits;
}

void ShowRooms(const present::UiLines& lines, const LobbyState& lobby, Ui::UiBindings& bindings) {
    const std::vector<const Room*> found = Found(lobby);
    const std::size_t first = lobby.page * kRows.size();
    Ui::UiList list;
    for (std::size_t row = 0; row < kRows.size(); ++row) {
        const bool shown = first + row < found.size();
        bindings.Set(std::string(kRows[row]), shown);
        if (!shown) continue;
        const Room& room = *found[first + row];
        Ui::UiListItem item;
        item.fields["number"] = RoomNumberText(room.id);
        const std::string map = ExpeditionName(lobby.choices.expeditions, room.map);
        item.fields["map"] = map.empty() ? Tell(lines, UiLine::ValueUnknown) : map;
        item.fields["rules"] = TeamRulesText(lobby.choices.teamRules, room.teamRules);
        item.fields["players"] = std::to_string(room.players);
        item.fields["capacity"] = std::to_string(room.capacity);
        item.fields["picked"] = room.id == lobby.picked;
        item.fields["full"] = Full(room);
        list.items.push_back(std::move(item));
    }
    bindings.Set("rooms", std::move(list));
    const auto joinable = std::ranges::count_if(found, [](const Room* room) { return !Full(*room); });
    const std::size_t pages = PageCount(found.size(), kRows.size());
    bindings.Set("rooms_found", std::to_string(found.size()));
    bindings.Set("rooms_joinable", std::to_string(joinable));
    bindings.Set("page", std::to_string(lobby.page + 1));
    bindings.Set("pages", std::to_string(pages));
    bindings.Set("many_pages", pages > 1);
    bindings.Set("none_found", found.empty());
    bindings.Set("none_open", lobby.rooms.empty());
}

void ShowPicked(const present::UiLines& lines, const LobbyState& lobby, Ui::UiBindings& bindings) {
    const Room* room = PickedRoom(lobby);
    bindings.Set("has_room", room != nullptr);
    bindings.Set("can_join", room != nullptr && !Full(*room));
    if (room == nullptr) return;
    const std::string map = ExpeditionName(lobby.choices.expeditions, room->map);
    bindings.Set("picked_map", map);
    bindings.Set("has_picked_map", !map.empty());
    bindings.Set("no_picked_map", map.empty());
    bindings.Set("picked_owner", lobby.detailOf == room->id ? lobby.owner : Tell(lines, UiLine::ValueUnknown));
    bindings.Set("picked_players", std::to_string(room->players));
    bindings.Set("picked_capacity", std::to_string(room->capacity));
    bindings.Set("picked_rules", TeamRulesText(lobby.choices.teamRules, room->teamRules));
}

void ShowNewRoom(const present::UiLines& lines, const LobbyState& lobby, Ui::UiBindings& bindings) {
    const ExpeditionChoice& map = lobby.choices.expeditions[lobby.map];
    bindings.Set("map", PickedMapText(lines, lobby.choices.expeditions, lobby.map));
    bindings.Set("has_map", !map.name.empty());
    bindings.Set("no_map", map.name.empty());
    bindings.Set("team_rules", lobby.choices.teamRules[lobby.teamRules].name);
    bindings.Set("has_time_limit", map.timeLimitSeconds.has_value());
    bindings.Set("time_limit", map.timeLimitSeconds ? MinutesText(*map.timeLimitSeconds) : std::string());
    bindings.Set("has_extraction", map.hasExtraction);
}

void ShowState(const present::UiLines& lines, const LobbyState& lobby, Ui::UiBindings& bindings) {
    // Not while it is typed: a change of the binding ends the edit.
    if (!lobby.editing) bindings.Set("search", lobby.search);
    ShowRooms(lines, lobby, bindings);
    ShowPicked(lines, lobby, bindings);
    ShowNewRoom(lines, lobby, bindings);
    bindings.Set("record", lobby.record);
    bindings.Set("status", lobby.status);
    bindings.Set("notice", lobby.notice);
}

// The page "create" over the lobby's, which stays as it is under it (its focus, its search) and takes no input meanwhile.
void OpenCreate(const present::UiLines& lines, LobbyState& lobby, Ui::UiRoot& page, PageRoots& roots) {
    lobby.creating = true;
    page.acceptsInput = false;
    ClearStatus(lobby);
    Ui::UiBindings bindings;
    ShowState(lines, lobby, bindings);
    PutPageRoot(roots, kCreateRoot, lobby.document, "create", std::move(bindings), kScreenCamera, 1);
}
void CloseCreate(LobbyState& lobby, Ui::UiRoot& page, PageRoots& roots) {
    lobby.creating = false;
    page.acceptsInput = true;
    ClearStatus(lobby);
    TakePageRoot(roots, kCreateRoot);
}

void Enter(const present::UiLines& lines, LobbyState& lobby, GatewayClient& gateway, GatewayRequest request) {
    gateway.Ask("enter", std::move(request));
    lobby.asking = true;
    lobby.status = Tell(lines, UiLine::LobbyAsking);
}
void Join(const present::UiLines& lines, LobbyState& lobby, GatewayClient& gateway) {
    const Room* room = PickedRoom(lobby);
    if (lobby.asking || room == nullptr) return;
    if (Full(*room)) {
        lobby.status = GatewayErrorText(lines, GatewayResult{"enter", 0, {}, "room_full", {}}, lobby.gateway);
        return;
    }
    Enter(lines, lobby, gateway, JoinRequest(room->id, RandomHex(16)));
}
void Create(const present::UiLines& lines, LobbyState& lobby, GatewayClient& gateway) {
    if (lobby.asking) return;
    Enter(lines, lobby, gateway, CreateRoomRequest(lobby.choices.teamRules[lobby.teamRules].id, lobby.choices.expeditions[lobby.map].id, RandomHex(16)));
}

K::SystemResult LobbyActions(K::MessageReader<Ui::UiAction> actions, K::Res<I::ButtonInput<I::KeyCode>> keys, K::Res<InterfaceLines> lines,
                             K::ResMut<LobbyState> state,
                             K::ResMut<GatewayClient> gateway, K::ResMut<ScreenRequest> request, K::Query<K::Read<Ui::UiEditing>> edits,
                             K::Query<K::Write<Ui::UiRoot>, K::Read<Ui::UiRootState>> pages, PageRoots roots) {
    LobbyState& lobby = *state;
    const Ui::UiRootState* page = pages.Get<Ui::UiRootState>(kScreenRoot);
    auto root = pages.GetMut<Ui::UiRoot>(kScreenRoot);
    if (page == nullptr || !root) return {};

    // The number as it is typed (the lobby's one text field). An edit that ends without Enter leaves what was typed.
    bool editing = false;
    edits.ForEach([&](K::EntityId, const Ui::UiEditing& edit) {
        editing = true;
        SearchFor(lobby, edit.text);
    });
    if (lobby.editing != editing) lobby.changed = true;
    lobby.editing = editing;

    // The room picked follows the focus as it moves; a list that changes under a focus that stays does not change it.
    const std::optional<std::size_t> focusedRow = RowOf(*page, kRows, page->focused);
    if (focusedRow && focusedRow != lobby.focusedRow) PickRow(lobby, *focusedRow);
    lobby.focusedRow = focusedRow;

    for (const Ui::UiAction* action : actions.Read()) {
        const std::string& id = action->action;
        lobby.changed = true;
        if (id == "pvp.back") {
            request->next = ScreenChange{.screen = Screen::Menu};
        } else if (id == "pvp.row") {
            // Enter joins the room picked; a click picks the row's, and so does Enter while none is picked (it is gone).
            const bool entered = page->activated && page->activated == action->node;
            if (entered && PickedRoom(lobby) != nullptr) Join(lines->lines, lobby, *gateway);
            else if (const auto row = RowOf(*page, kRows, action->node)) PickRow(lobby, *row);
        } else if (id == "pvp.search") {
            SearchFor(lobby, std::get<std::string>(action->payload));
        } else if (id == "pvp.refresh") {
            lobby.listed.reset();
        } else if (id == "pvp.page_prev" || id == "pvp.page_next") {
            TurnPage(lobby, id == "pvp.page_next");
        } else if (id == "pvp.join") {
            Join(lines->lines, lobby, *gateway);
        } else if (id == "pvp.open_create") {
            OpenCreate(lines->lines, lobby, *root, roots);
        } else if (id == "pvp.close_create") {
            CloseCreate(lobby, *root, roots);
        } else if (id == "pvp.team_rules_prev" || id == "pvp.team_rules_next") {
            lobby.teamRules = Turned(lobby.teamRules, lobby.choices.teamRules.size(), id == "pvp.team_rules_next");
        } else if (id == "pvp.map_prev" || id == "pvp.map_next") {
            lobby.map = Turned(lobby.map, lobby.choices.expeditions.size(), id == "pvp.map_next");
        } else if (id == "pvp.create") {
            Create(lines->lines, lobby, *gateway);
        }
    }
    // The lobby's own keys: letters are the number's field's while it is edited, and nothing's on the page "create".
    if (!editing && !lobby.creating) {
        if (keys->JustPressed(I::KeyCode::R)) lobby.listed.reset();
        if (keys->JustPressed(I::KeyCode::N)) OpenCreate(lines->lines, lobby, *root, roots);
    }
    return {};
}

// Asks for what is due while nothing else is going: the list every kListEvery, then the room picked (its owner's name).
void AskWhatIsDue(LobbyState& lobby, GatewayClient& gateway, const std::int64_t now) {
    if (!lobby.listed || now - *lobby.listed >= kListEvery) {
        gateway.Ask("list", ListRoomsRequest());
        lobby.listed = now;
    } else if (PickedRoom(lobby) != nullptr && lobby.detailAsked != lobby.picked) {
        gateway.Ask("picked", RoomRequest(lobby.picked));
        lobby.detailAsked = lobby.picked;
    }
}

K::SystemResult LobbyGateway(K::Res<WT::RealTime> time, K::Res<InterfaceLines> interfaceLines, K::ResMut<LobbyState> state,
                             K::ResMut<GatewayClient> gateway, K::ResMut<ScreenRequest> request) {
    const present::UiLines& lines = interfaceLines->lines;
    const std::int64_t now = time->elapsed;
    LobbyState& lobby = *state;
    if (!gateway.Read().Busy()) AskWhatIsDue(lobby, *gateway, now);
    const auto result = gateway->Update(now);
    // A call another screen asked (the evacuation's leave) ends here without a word.
    if (!result || request.Read().next) return {};
    std::string error;
    if (result->tag == "enter") {
        lobby.asking = false;
        lobby.changed = true;
        const auto room = result->Ok() ? ParseRoom(result->body, error) : std::nullopt;
        if (room) request->next = ScreenChange{.screen = Screen::Room, .room = room->id};
        else lobby.status = result->Ok() ? Tell(lines, UiLine::GatewayUnreadable, {{"why", error}}) : GatewayErrorText(lines, *result, lobby.gateway);
    } else if (result->tag == "list") {
        lobby.changed = true;
        if (!result->Ok()) {
            lobby.notice = GatewayErrorText(lines, *result, lobby.gateway);
        } else if (auto rooms = ParseRooms(result->body, error)) {
            TakeRooms(lines, lobby, std::move(*rooms));
            lobby.notice.clear();
        } else {
            lobby.notice = Tell(lines, UiLine::GatewayUnreadable, {{"why", error}});
        }
    } else if (result->tag == "picked" && result->Ok()) {
        // A read that went wrong says nothing: the next list says how the Gateway is, and whether the room is still there.
        if (const auto room = ParseRoom(result->body, error)) {
            const auto owner = std::ranges::find(room->members, room->owner, &RoomMember::userId);
            lobby.owner = PlayerLabel(lines, room->owner, owner != room->members.end() ? owner->name : std::string());
            lobby.detailOf = room->id;
            lobby.changed = true;
        }
    }
    return {};
}

K::SystemResult ShowLobby(K::Res<InterfaceLines> lines, K::ResMut<LobbyState> state, K::Query<K::Write<Ui::UiBindings>> pages) {
    if (!state.Read().changed) return {};
    state->changed = false;
    for (const K::EntityId id : {kScreenRoot, kCreateRoot}) {
        if (auto page = pages.GetMut<Ui::UiBindings>(id)) ShowState(lines->lines, *state, *page);
    }
    return {};
}

} // namespace

std::string_view LobbyDocument() noexcept { return "object_fps_pvp.ui.lobby"; }

void BuildLobby(O::WorldSetup& setup, const ScreenChange& change, const GatewayContext& context) {
    K::Registrar& r = setup.Registrar();
    r.Resource<LobbyState>({.name = "object_fps_pvp.LobbyState"});
    r.AddSystem<&LobbyActions>(InScreenUpdate(std::string(LobbyActionsSystem::kName)));
    r.AddSystem<&LobbyGateway>(InScreenUpdate(std::string(LobbyGatewaySystem::kName), {LobbyActionsSystem{}}));
    r.AddSystem<&ShowLobby>(InScreenUpdate("object_fps_pvp.ShowLobby", {LobbyGatewaySystem{}}));
    setup.Prepare([change, context, savePath = SavePath(context.dataDirectory)](K::World& w) -> Base::Result<void, O::OrchestrationError> {
        const present::UiLines& lines = w.Resource<InterfaceLines>()->lines;
        LobbyState state;
        state.choices = context.choices;
        state.gateway = context.gateway.ToString();
        state.record = RecordText(lines, ReadSave(savePath));
        state.status = change.status.empty() ? Tell(lines, UiLine::LobbyPick) : change.status;
        state.notice = Tell(lines, UiLine::LobbyGateway, {{"gateway", state.gateway}});
        Ui::UiBindings bindings;
        ShowState(lines, state, bindings);
        state.document = PlaceScreenDocument(w, LobbyDocument(), "lobby", std::move(bindings),
                                             [](std::string_view, const std::string_view text) { return DigitsOf(text); });
        // The page "create"'s root: an entity a page is put on and taken from (OpenCreate).
        w.Insert(kCreateRoot, GYO::Engine::Transform::Transform{});
        w.SetResource(std::move(state));
        return {};
    });
}

} // namespace object_fps_pvp::client
