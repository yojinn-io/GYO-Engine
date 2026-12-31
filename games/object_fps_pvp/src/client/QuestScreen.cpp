#include "client/QuestScreen.hpp"

#include "client/ClientExchange.hpp"
#include "client/ControlsState.hpp"
#include "client/FocusCardView.hpp"
#include "client/GameOrigin.hpp"
#include "client/InventoryScreen.hpp"
#include "client/ListRows.hpp"
#include "client/Overlay.hpp"
#include "client/OwnHurt.hpp"
#include "client/OwnQuests.hpp"
#include "client/OwnStash.hpp"
#include "client/Pages.hpp"
#include "client/SystemMounts.hpp"
#include "object_fps_pvp/client/BasketView.hpp"
#include "object_fps_pvp/client/QuestView.hpp"
#include "object_fps_pvp/client/Save.hpp"

#include "engine/input/Input.hpp"
#include "engine/math/linear/Vec2.hpp"
#include "engine/picking/Events.hpp"
#include "engine/state_machine/Names.hpp"
#include "engine/ui/UiLayout.hpp"
#include "engine/ui/UiNode.hpp"
#include "engine/ui/UiRoot.hpp"
#include "engine/world_asset/AssetRequests.hpp"
#include "engine/world_time/TimeTypes.hpp"

#include <algorithm>
#include <array>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

namespace object_fps_pvp::client {

namespace A = GYO::Engine::Asset;
namespace Base = GYO::Engine::Base;
namespace I = GYO::Engine::Input;
namespace M = GYO::Engine::Math;
namespace P = GYO::Engine::Picking;
namespace SM = GYO::Engine::StateMachine;
namespace Ui = GYO::Engine::Ui;
namespace WT = GYO::Engine::WorldTime;

using present::Tell;
using present::UiLine;

namespace {

// The buttons over the rows of the list, by their ids; those that turn the entries of a row of the basket.
constexpr std::array<std::string_view, kQuestRows> kRowIds{"row_0", "row_1", "row_2", "row_3", "row_4", "row_5", "row_6"};
constexpr std::array<std::string_view, kBasketRows> kEntriesPrev{"row_0_prev", "row_1_prev", "row_2_prev"};
constexpr std::array<std::string_view, kBasketRows> kEntriesNext{"row_0_next", "row_1_next", "row_2_next"};
// The element of the basket's canvas that an item let go anywhere on goes into the basket.
constexpr std::string_view kBasketPanel = "basket_panel";
// The keys of the tabs, as the settings': there are two, so either goes to the other.
constexpr std::array kTabKeys{I::KeyCode::Q, I::KeyCode::E};
// How often the file is read again while it waits for the Match's receipt (real seconds).
constexpr double kReadAgainSeconds = 0.5;

// The basket's gestures, as the inventory page's (InventoryGesture). pointer: in the window's logical pixels (none: not known
// yet). released: a drag let go, not yet taken by the page. clicked: the first of a double click, and when (real seconds).
struct BasketGesture final {
    struct Drag final {
        BasketSpot spot;
        bool split = false;
    };
    struct Release final {
        Drag drag;
        bool onBasket = false;
    };
    struct Click final {
        BasketSpot spot;
        double at = 0.0;
    };
    std::optional<Drag> drag{};
    std::optional<Release> released{};
    std::optional<M::Vec2> pointer{};
    std::optional<Click> clicked{};
};

// The page while it is open. shown: as it was last put, which is what the player pressed on. unread: why the save did not read
// (empty: it did). changed: a quest was accepted or delivered. held: the player's inventory as a delivery on its way was asked.
// basket: that of the quest selected, open in the list's place (none: the list); basketPut: which of the two canvases is there;
// returned: the list was put back, and the focus given to its first row is not the player's yet.
struct QuestScreen final {
    static constexpr bool kInSummary = false;
    std::shared_ptr<const PresentationContent> presentation;
    A::Handle<Ui::UiAsset> document;
    A::Handle<Ui::UiAsset> basketDocument;
    QuestPageState state{};
    QuestPage shown{};
    std::optional<std::size_t> focusedRow{};
    std::string unread{};
    double readAt = 0.0;  // of the last read for the receipt
    bool changed = false;
    std::optional<InventorySnapshot> held{};
    std::optional<BasketState> basket{};
    BasketPage basketShown{};
    BasketGesture gesture{};
    bool basketPut = false;
    bool returned = false;
};

struct CloseQuestsSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.CloseQuests";
};
struct DragBasketSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.DragBasket";
};

using UiNodes = K::Query<K::Read<Ui::UiNode>>;
using QuestRoots = K::Query<K::Write<Ui::UiBindings>, K::Read<Ui::UiRootState>>;
using UiActions = std::vector<const Ui::UiAction*>;

// The player's inventory alone, what a request has asked for marked (as on the stash's page).
InventorySnapshot OwnInventory(const ShownInventory& shown, const std::vector<StashAsked>& asked) {
    InventorySnapshot inventory = shown.inventory;
    HideSearched(inventory);
    inventory.window = 0;
    inventory.stash = false;
    MarkWaiting(inventory, asked);
    return inventory;
}

// What the Systems of the page read of the game.
struct Around final {
    const OwnStash& own;
    const GameOrigin& origin;
    const present::UiLines& lines;
    const ShownInventory& inventory;
};
// The same as the page has it: worked out anew once something was asked or changed.
struct Now final {
    world::ItemTables tables;
    std::vector<StashAsked> asked;
    InventorySnapshot inventory;
};
Now NowOf(const Around& around, const QuestScreen& screen) {
    std::vector<StashAsked> asked = around.own.requests->All();
    InventorySnapshot inventory = screen.held ? *screen.held : OwnInventory(around.inventory, asked);
    return {ItemTablesOf(around.origin), std::move(asked), std::move(inventory)};
}

const Quest* FindQuest(const OwnStash& own, const std::string& id) { return own.quests ? own.quests->Find(id) : nullptr; }

// The list as it is by now.
QuestPage ListNow(const Around& around, const QuestScreen& screen) {
    static const QuestContent kNone{};
    const Now now = NowOf(around, screen);
    QuestMoment moment{.quests = around.own.quests ? *around.own.quests : kNone, .save = around.own.save, .tables = now.tables, .inventory = now.inventory,
                       .unread = screen.unread, .delivers = around.origin.takesCarried};
    if (moment.unread.empty() && !around.own.read) moment.unread = Tell(around.lines, UiLine::StashUnread);
    for (const StashAsked& each : now.asked) {
        if (each.delivery) moment.onItsWay = QuestOnItsWay{each.delivery->quest, each.delivery->have};
    }
    return QuestPageOf(moment, around.lines, screen.presentation->questPage, screen.state);
}
// What the basket of the quest is judged by; now outlives it.
BasketMoment BasketNow(const Around& around, const Now& now, const Quest& quest) {
    BasketMoment moment{.quest = quest, .tables = now.tables, .inventory = now.inventory, .stash = around.own.save.stash, .waits = WaitingDelivery(around.own).has_value()};
    const std::optional<UiLine> shut = WhyShut(around.own);
    if (shut || !now.asked.empty()) moment.shut = Tell(around.lines, shut.value_or(UiLine::StashUnsettled));
    return moment;
}

// Another quest selected: what was said of the one before is over.
void Select(QuestScreen& screen, const std::size_t at) {
    if (at >= screen.shown.list.size() || screen.shown.selected == at) return;
    QuestPageState& state = screen.state;
    if (state.result && screen.shown.selected && state.result->quest == screen.shown.list[*screen.shown.selected]) state.result.reset();
    state.selected = screen.shown.list[at];
    state.goalPage = 0;
    screen.shown.selected = at;
    screen.shown.button = QuestButton::Nothing;  // the one before's
}

// Back to the list. Everything that was in the basket is where it was.
void CloseBasket(QuestScreen& screen) {
    screen.basket.reset();
    screen.gesture = BasketGesture{.pointer = screen.gesture.pointer};
}

void SayDelivered(QuestScreen& screen, const present::UiLines& lines, const std::string& quest) {
    screen.state.delivered.push_back(quest);
    screen.state.result = QuestResult{.quest = quest, .text = Tell(lines, UiLine::QuestDelivered), .good = true};
}

// What came this frame of a delivery. One over leaves its basket; refused, the basket is as it was, and why is the basket's to
// say (what this returns; empty: nothing to say there).
std::string SayAnswers(QuestScreen& screen, const OwnStash& own, const present::UiLines& lines) {
    std::string refused;
    for (const StashAnswer& answer : own.answers) {
        if (!answer.asked.delivery) continue;
        const std::string& quest = answer.asked.delivery->quest;
        const bool open = screen.basket && screen.state.selected == quest;
        if (answer.end == DeliveryEnd::Delivered) {
            SayDelivered(screen, lines, quest);
        } else if (answer.end == DeliveryEnd::PutAway) {
            screen.state.result = QuestResult{.quest = quest, .text = Tell(lines, UiLine::QuestPutAway)};
        } else if (answer.unwritten) {
            screen.state.result = QuestResult{.quest = quest, .text = SaveText(lines, *answer.unwritten)};
        } else if (open) {
            refused = ResultText(answer.result, lines);
            continue;
        } else {
            screen.state.result = QuestResult{.quest = quest, .text = ResultText(answer.result, lines)};
        }
        if (open) CloseBasket(screen);
    }
    return refused;
}

// The button of the selected quest pressed, as it was shown: it is accepted, or its basket opens.
void Press(QuestScreen& screen, const Around& around, OwnStash& own) {
    if (screen.shown.button == QuestButton::Nothing || !screen.shown.selected) return;
    const Quest* quest = FindQuest(own, screen.shown.list[*screen.shown.selected]);
    if (quest == nullptr) return;
    screen.state.selected = quest->id;
    screen.state.result.reset();
    if (std::exchange(screen.shown.button, QuestButton::Nothing) == QuestButton::Deliver) {
        const Now now = NowOf(around, screen);
        screen.basket = OpenBasket(BasketNow(around, now, *quest));
        return;
    }
    std::string refused = AcceptOwnQuest(own, around.lines, *quest);
    // The file, changed behind the page, may not have it to accept any more: the page as it is by now says how it stands.
    if (refused.empty() && std::ranges::find(own.save.quests, SaveQuest{quest->id, false}) == own.save.quests.end()) return;
    screen.changed = screen.changed || refused.empty();
    screen.state.result = refused.empty() ? QuestResult{.quest = quest->id, .text = Tell(around.lines, UiLine::QuestTaken), .good = true, .accepted = true}
                                          : QuestResult{.quest = quest->id, .text = std::move(refused)};
}

// 納品: what is in the basket is delivered, or asked for.
void Deliver(QuestScreen& screen, const Around& around, const ClientView& view, OwnStash& own, const Quest& quest) {
    if (!screen.basketShown.ready) return;
    screen.basketShown.ready = false;
    BasketState& basket = *screen.basket;
    const world::ItemTables tables = ItemTablesOf(around.origin);
    DeliveryAsked asked = AskDelivery(own, view, around.lines, tables, quest, basket.basket, CarriedPiecesOf(OwnInventory(around.inventory, {}), tables));
    switch (asked.step) {
    case DeliveryStep::Nothing: return;  // what was said before stays: that something went out of the basket, it may be
    case DeliveryStep::Refused: basket.said = std::move(asked.why); return;
    case DeliveryStep::Changed: basket.said = Tell(around.lines, UiLine::BasketChanged); return;
    case DeliveryStep::Asked:
        basket.said.clear();
        screen.held = OwnInventory(around.inventory, own.requests->All());
        break;
    case DeliveryStep::Delivered:
        SayDelivered(screen, around.lines, quest.id);
        CloseBasket(screen);
        break;
    }
    screen.changed = true;
}

// The dragged item following the pointer, as the inventory page's.
void SetDragged(Ui::UiBindings& bindings, const BasketGesture& gesture, const Ui::UiRootState* root, const Around& around) {
    std::optional<M::Vec2> at;
    if (gesture.drag && gesture.pointer && root != nullptr) at = Ui::ToCanvasPoint(*root, *gesture.pointer);
    bindings.Set("dragging", at.has_value());
    bindings.Set("drag_x", static_cast<double>(at ? at->x : 0.0F));
    bindings.Set("drag_y", static_cast<double>(at ? at->y : 0.0F));
    std::string label;
    if (gesture.drag) {
        const QuestPiece& piece = gesture.drag->spot.piece;
        label = present::ItemLabel(around.lines, present::ItemName(around.origin.game->items, piece.item), piece.rounds, piece.stacks ? piece.pieces : 0);
    }
    bindings.Set("drag_label", std::move(label));
}

// The page as it is by now, in the canvas of the two that is open. anew: put again all the same.
void Show(QuestScreen& s, const Around& around, QuestRoots& pages, OverlayRoots& roots, const bool anew) {
    if (s.basket) {
        const Now now = NowOf(around, s);
        s.basketShown = BasketPageOf(BasketNow(around, now, *FindQuest(around.own, s.state.selected)), around.lines, s.presentation->questPage, *s.basket);
        SetDragged(s.basketShown.bindings, s.gesture, pages.Get<Ui::UiRootState>(kOverlay), around);
    } else {
        s.shown = ListNow(around, s);
    }
    const Ui::UiBindings& bindings = s.basket ? s.basketShown.bindings : s.shown.bindings;
    if (anew || s.basketPut != s.basket.has_value()) {
        s.returned = s.basketPut;
        s.basketPut = s.basket.has_value();
        s.focusedRow.reset();
        PutOverlay(roots, s.basketPut ? s.basketDocument : s.document, s.basketPut ? "basket" : "quests", bindings);
        return;
    }
    if (auto put = pages.GetMut<Ui::UiBindings>(kOverlay); put && put.Read().values != bindings.values) put.Get() = bindings;
}

// GamePage.Enter.Quests: a multiplayer game may not have read the save yet, and a page opened again starts anew.
K::SystemResult EnterQuests(K::ResMut<QuestScreen> screen, K::ResMut<OwnStash> own, K::Res<GameOrigin> origin, K::Res<InterfaceLines> lines,
                            K::Res<ShownInventory> inventory, OverlayRoots roots) {
    QuestScreen& s = screen.Get();
    s = QuestScreen{.presentation = std::move(s.presentation), .document = std::move(s.document), .basketDocument = std::move(s.basketDocument)};
    if (const auto read = ReadOwn(own.Get()); !read) s.unread = SaveText(lines->lines, read.error());
    s.shown = ListNow({own.Read(), *origin, lines->lines, *inventory}, s);
    PutOverlay(roots, s.document, "quests", s.shown.bindings);
    return {};
}

// Quests: Esc undoes one thing at a time: the count asked, the drag, the window, the basket, the page. The own player hurt closes
// the page whatever is open in it. Before the frame's picking, as CloseInventory.
K::SystemResult CloseQuests(K::Res<ClientControls> controls, K::Res<OwnHurt> hurt, K::ResMut<QuestScreen> screen, K::ResMut<GamePageRequest> page) {
    if (hurt->now) {
        page->Request(GamePage::Playing);
    } else if (!controls->escapePressed) {
        return {};
    } else if (!screen.Read().basket) {
        page->Request(GamePage::Playing);
    } else if (QuestScreen& s = screen.Get(); s.basket->asking) {
        s.basket->asking.reset();
    } else if (s.gesture.drag) {
        s.gesture.drag.reset();
    } else if (s.basket->window != 0) {
        s.basket->window = 0;
    } else {
        CloseBasket(s);
    }
    return {};
}

// What of the basket's canvas an element is in: the item of its cell, and whether it is on the basket.
struct BasketHit final {
    const BasketSpot* spot = nullptr;
    bool onBasket = false;
};
BasketHit HitOf(const K::EntityId element, const std::span<const K::EntityId> path, const UiNodes& nodes, const BasketPage& page) {
    BasketHit hit;
    std::optional<std::size_t> row;
    const auto look = [&](const K::EntityId entity) {
        const Ui::UiNode* node = nodes.Get<Ui::UiNode>(entity);
        if (node == nullptr || node->element == nullptr) return;
        if (!row && node->listItem) row = node->listItem;
        if (row && node->element->type == Ui::UiElementType::FixedStepList) hit.spot = page.SpotAt(node->element->binding, *row);
        hit.onBasket = hit.onBasket || node->element->id == kBasketPanel;
    };
    look(element);
    std::ranges::for_each(path, look);
    return hit;
}

// Quests: the picking's events of the basket (the mouse's left button), as DragOnPage's: a drag begun at an item is followed and,
// released, left for the page; a click selects an item, a second one on it opens a container shut.
K::SystemResult DragBasket(K::MessageReader<P::PickingMessage> messages, UiNodes nodes, K::ResMut<QuestScreen> screen, K::Res<WT::RealTime> real) {
    const std::vector<const P::PickingMessage*> read = messages.Read();
    if (read.empty() || !screen.Read().basket) return {};
    QuestScreen& s = screen.Get();
    BasketGesture& g = s.gesture;
    const double now = static_cast<double>(real->elapsed) * 1e-9;
    bool releasedOnBasket = false;
    const auto click = [&](const BasketSpot& spot) {
        const std::optional<double>& within = s.presentation->inventory.doubleClickSeconds;
        const std::optional<BasketGesture::Click> before = std::exchange(g.clicked, std::nullopt);
        if (before && within && SameSpot(before->spot, spot) && now - before->at <= *within) {
            OpenWindow(*s.basket, spot);
        } else {
            g.clicked = BasketGesture::Click{spot, now};
        }
        s.basket->selected = spot;
    };
    for (const P::PickingMessage* message : read) {
        std::visit(
            [&](const auto& event) {
                using Event = std::decay_t<decltype(event)>;
                if (event.pointer.kind != P::PointerId::Kind::Mouse) return;
                g.pointer = event.location.position;
                if constexpr (std::is_same_v<Event, P::DragStarted> || std::is_same_v<Event, P::PointerClicked>) {
                    const BasketHit hit = HitOf(event.target, event.path, nodes, s.basketShown);
                    if (event.button != P::PointerButton::Primary || s.basket->asking) return;
                    if (hit.spot == nullptr) {
                        g.clicked.reset();
                        return;
                    }
                    if constexpr (std::is_same_v<Event, P::PointerClicked>) {
                        click(*hit.spot);
                    } else if (Drags(*hit.spot)) {
                        g.drag = BasketGesture::Drag{*hit.spot, event.modifiers.Has(I::KeyModifier::Shift)};
                        g.clicked.reset();
                    }
                } else if constexpr (std::is_same_v<Event, P::PointerReleased>) {
                    if (event.button != P::PointerButton::Primary || !g.drag) return;
                    releasedOnBasket = releasedOnBasket || HitOf(event.target, event.path, nodes, s.basketShown).onBasket;
                } else if constexpr (std::is_same_v<Event, P::DragEnded>) {
                    if (event.button != P::PointerButton::Primary || !g.drag) return;
                    if (!event.cancelled) g.released = BasketGesture::Release{*g.drag, releasedOnBasket};
                    g.drag.reset();
                    releasedOnBasket = false;
                }
            },
            message->event);
    }
    return {};
}

// The list: a row clicked or focused (the arrows) selects its quest; the button, and Enter on a row, accepts it or opens its
// basket; Q, E and the tabs' buttons change the tab; ◀ and ▶ turn a list's page. Whether the page is to be put again: the focus is
// world_ui's to give.
bool UseList(QuestScreen& s, const UiActions& actions, const bool tabKey, const Ui::UiRootState& root, const Around& around, OwnStash& own) {
    const std::optional<std::size_t> focusedRow = RowOf(root, kRowIds, root.focused);
    if (focusedRow != s.focusedRow) {
        s.focusedRow = focusedRow;
        if (focusedRow && !std::exchange(s.returned, false)) Select(s, s.shown.first + *focusedRow);
    }
    bool turned = tabKey;
    for (const Ui::UiAction* action : actions) {
        const std::string& id = action->action;
        if (id == "pvp.quests_todo") turned = turned || s.state.done;
        if (id == "pvp.quests_done") turned = turned || !s.state.done;
        if (id == "pvp.quests_prev" || id == "pvp.quests_next") {
            const std::size_t count = PageCount(s.shown.list.size(), kQuestRows);
            Select(s, Turned(s.shown.first / kQuestRows, count, id == "pvp.quests_next") * kQuestRows);
        }
        if (id == "pvp.goals_prev" || id == "pvp.goals_next") {
            s.state.goalPage = static_cast<std::uint32_t>(Turned(s.state.goalPage, s.shown.goalPages, id == "pvp.goals_next"));
        }
        if (id == "pvp.pack_prev" || id == "pvp.pack_next") {
            s.state.packPage = static_cast<std::uint32_t>(Turned(std::min(s.state.packPage, s.shown.packPages - 1), s.shown.packPages, id == "pvp.pack_next"));
        }
        // The row's own quest, also where the focus was on the row before (the list put back has it on the first).
        const std::optional<std::size_t> row = id == "pvp.quest_row" ? RowOf(root, kRowIds, action->node) : std::nullopt;
        if (row) Select(s, s.shown.first + *row);
        const bool entered = row && root.activated && root.activated == action->node;
        if (id == "pvp.quest_act" || entered) Press(s, around, own);
    }
    if (s.basket || !turned || !own.quests || own.quests->quests.empty()) return false;
    s.state = QuestPageState{.done = !s.state.done, .packPage = s.state.packPage};
    return true;
}

// A page of one of the basket's lists turned, by its two actions.
void TurnBy(const std::string_view id, const std::string_view list, std::uint32_t& page, const std::uint32_t pages) {
    const bool next = id.ends_with("_next");
    if (id.starts_with(list) && (next || id.ends_with("_prev"))) page = static_cast<std::uint32_t>(Turned(std::min(page, pages - 1), pages, next));
}

// The basket: a drag let go puts an item in or takes it out; X does so with the one selected; Q, E and the tabs show the other
// side; Enter, wherever the focus is, delivers. While a count is asked only its box answers; during a drag nothing does. refused:
// why the Match refused what was asked (empty: it did not).
void UseBasket(QuestScreen& s, const UiActions& actions, const bool tabKey, const bool giveKey, const Ui::UiRootState& root, const Around& around,
               const ClientView& view, OwnStash& own, const std::string& refused) {
    BasketState& basket = *s.basket;
    const BasketPage& shown = s.basketShown;
    const Quest& quest = *FindQuest(own, s.state.selected);
    const Now now = NowOf(around, s);
    const BasketMoment moment = BasketNow(around, now, quest);
    if (!refused.empty()) basket.said.clear();
    Follow(basket, moment, around.lines);
    if (basket.said.empty()) basket.said = refused;

    const auto move = [&](const BasketSpot& spot, const bool split) {
        if (spot.in) TakeBack(basket, moment, spot);
        else Give(basket, moment, around.lines, spot, split);
    };
    if (const auto released = std::exchange(s.gesture.released, std::nullopt); released && released->onBasket != released->drag.spot.in) {
        move(released->drag.spot, released->drag.split);
    }
    const PieceFrom other = basket.side == PieceFrom::Carried ? PieceFrom::Stash : PieceFrom::Carried;
    if (!basket.asking && !s.gesture.drag) {
        if (tabKey) TurnSide(basket, other);
        const BasketSpot* selected = giveKey && basket.selected ? shown.SpotNow(*basket.selected) : nullptr;
        if (selected != nullptr) move(*selected, false);
    }
    for (const Ui::UiAction* action : actions) {
        const std::string& id = action->action;
        if (!id.starts_with("pvp.basket_") || s.gesture.drag) continue;
        if (basket.asking) {
            const double* fraction = std::get_if<double>(&action->payload);
            if (id == "pvp.basket_count" && fraction != nullptr) basket.asking->chosen = CountAt(basket.asking->count, *fraction);
            if (id == "pvp.basket_count_ok") GiveAsked(basket, moment);
            if (id == "pvp.basket_count_cancel") basket.asking.reset();
            continue;
        }
        const bool entered = root.activated && root.activated == action->node;
        if (id == "pvp.basket_deliver" || entered) {
            Deliver(s, around, view, own, quest);
            return;
        }
        if (id == "pvp.basket_back") {
            CloseBasket(s);
            return;
        }
        if (id == "pvp.basket_carried") TurnSide(basket, PieceFrom::Carried);
        if (id == "pvp.basket_stash") TurnSide(basket, PieceFrom::Stash);
        if (id == "pvp.basket_window_close") basket.window = 0;
        TurnBy(id, "pvp.basket_pack_", basket.packPage, shown.packPages);
        TurnBy(id, "pvp.basket_shelf_", basket.stashPage, shown.stashPages);
        const std::uint32_t goalPage = basket.goalPage;
        TurnBy(id, "pvp.basket_goals_", basket.goalPage, shown.goalPages);
        if (goalPage != basket.goalPage) basket.entryPages = {};
        if (const auto row = RowOf(root, id == "pvp.basket_entries_next" ? kEntriesNext : kEntriesPrev, action->node)) {
            TurnBy(id, "pvp.basket_entries_", basket.entryPages[*row], shown.entryPages[*row]);
        }
    }
}

// Quests, once the frame's picking is taken.
K::SystemResult UseQuests(K::MessageReader<Ui::UiAction> actions, K::Res<I::ButtonInput<I::KeyCode>> keys, K::Res<ClientControls> controls,
                          K::Res<GameOrigin> origin, K::Res<InterfaceLines> lines, K::Res<ShownInventory> inventory, K::Res<ClientView> view, K::Res<WT::RealTime> real,
                          K::ResMut<OwnStash> own, K::ResMut<QuestScreen> screen, QuestRoots pages, OverlayRoots roots, K::ResMut<GamePageRequest> page) {
    const Ui::UiRootState* root = pages.Get<Ui::UiRootState>(kOverlay);
    if (root == nullptr) return {};
    QuestScreen& s = screen.Get();
    const UiActions read = actions.Read();
    if (std::ranges::any_of(read, [](const Ui::UiAction* action) { return action->action == "pvp.quests_close"; })) {
        page->Request(GamePage::Playing);
        return {};
    }
    // The Match's receipt is written while the page may be open, by the hand-in; until then nothing here changes the file.
    const double seconds = static_cast<double>(real->elapsed) * 1e-9;
    if (!own.Read().inMemory && s.unread.empty() && Unsettled(own.Read().save) && seconds - s.readAt >= kReadAgainSeconds) {
        s.readAt = seconds;
        if (const auto now = ReadOwn(own.Get()); !now) s.unread = SaveText(lines->lines, now.error());
    }
    const Around around{own.Read(), *origin, lines->lines, *inventory};
    const std::string refused = SayAnswers(s, own.Read(), lines->lines);
    if (s.held && !WaitingDelivery(own.Read())) s.held.reset();
    if (s.basket && !s.unread.empty()) CloseBasket(s);

    // Not with the Esc that has just closed the basket: the key was the basket's.
    const bool tabKey = !controls->escapePressed && std::ranges::any_of(kTabKeys, [&](const I::KeyCode key) { return keys->JustPressed(key); });
    bool anew = false;
    if (s.basket) UseBasket(s, read, tabKey, controls->discardPressed, *root, around, *view, own.Get(), refused);
    else anew = UseList(s, read, tabKey, *root, around, own.Get());
    Show(s, around, pages, roots, anew);
    return {};
}

// GamePage.Exit.Quests, whatever closed it. The page only looked at writes nothing.
K::SystemResult LeaveQuests(K::Res<QuestScreen> screen, K::ResMut<OwnStash> own) {
    if (screen->changed) AskOwnSave(own.Get());
    return {};
}

} // namespace

void BuildQuestScreen(O::WorldSetup& setup, std::shared_ptr<const PresentationContent> presentation) {
    K::Registrar& r = setup.Registrar();
    r.Resource<QuestScreen>({.name = "object_fps_pvp.QuestScreen"});
    const K::ConditionRef quests = SM::InState<GamePage, GamePage::Quests>();
    r.AddSystem<&EnterQuests>(OnState("object_fps_pvp.EnterQuests", SM::EnterScheduleName(GamePage::Quests)));
    r.AddSystem<&CloseQuests>(InUpdate(std::string(CloseQuestsSystem::kName), {}, {quests}));
    r.AddSystem<&DragBasket>(InUpdate(std::string(DragBasketSystem::kName), {CloseQuestsSystem{}}, {quests}));
    r.AddSystem<&UseQuests>(InUpdate("object_fps_pvp.UseQuests", {DragBasketSystem{}}, {quests}));
    r.AddSystem<&LeaveQuests>(OnState("object_fps_pvp.LeaveQuests", SM::ExitScheduleName(GamePage::Quests)));
    r.AddSystem<&TakeOverlay>(OnState("object_fps_pvp.ExitQuests", SM::ExitScheduleName(GamePage::Quests)));
    setup.Prepare([presentation = std::move(presentation)](K::World& world) -> Base::Result<void, O::OrchestrationError> {
        auto* assets = world.ResourceMut<GYO::Engine::WorldAsset::AssetRequests>();
        world.SetResource(QuestScreen{.presentation = presentation,
                                      .document = assets->Load<Ui::UiAsset>(A::AssetId("object_fps_pvp.ui.quests_page")),
                                      .basketDocument = assets->Load<Ui::UiAsset>(A::AssetId("object_fps_pvp.ui.quest_basket"))});
        return {};
    });
}

} // namespace object_fps_pvp::client
