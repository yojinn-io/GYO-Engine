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
#include "object_fps_pvp/client/QuestView.hpp"
#include "object_fps_pvp/client/Save.hpp"

#include "engine/input/Input.hpp"
#include "engine/state_machine/Names.hpp"
#include "engine/ui/UiRoot.hpp"
#include "engine/world_asset/AssetRequests.hpp"

#include <algorithm>
#include <array>
#include <set>
#include <string>
#include <string_view>
#include <utility>

namespace object_fps_pvp::client {

namespace A = GYO::Engine::Asset;
namespace Base = GYO::Engine::Base;
namespace I = GYO::Engine::Input;
namespace SM = GYO::Engine::StateMachine;
namespace Ui = GYO::Engine::Ui;

using present::Tell;
using present::UiLine;

namespace {

// The buttons over the rows of the list, by their ids.
constexpr std::array<std::string_view, kQuestRows> kRowIds{"row_0", "row_1", "row_2", "row_3", "row_4", "row_5", "row_6"};
// The keys of the tabs, as the settings': there are two, so either goes to the other.
constexpr std::array kTabKeys{I::KeyCode::Q, I::KeyCode::E};

// The page while it is open. shown: as it was last put, which is what the player pressed on. unread: why the save did not read
// (empty: it did). changed: a quest was accepted or delivered. held: the player's inventory as a delivery on its way was asked.
struct QuestScreen final {
    static constexpr bool kInSummary = false;
    std::shared_ptr<const PresentationContent> presentation;
    A::Handle<Ui::UiAsset> document;
    QuestPageState state{};
    QuestPage shown{};
    std::optional<std::size_t> focusedRow{};
    std::string unread{};
    bool changed = false;
    std::optional<InventorySnapshot> held{};
};

// The player's inventory alone, what a request has asked for marked (as on the stash's page).
InventorySnapshot OwnInventory(const ShownInventory& shown, const std::vector<StashAsked>& asked) {
    InventorySnapshot inventory = shown.inventory;
    HideSearched(inventory);
    inventory.window = 0;
    inventory.stash = false;
    std::set<K::EntityId> waiting;
    for (const StashAsked& each : asked) {
        for (const PW::ItemPart& part : each.request.parts) waiting.insert(part.item);
    }
    const auto mark = [&](InventoryRegionSnapshot& region) {
        for (InventorySlotSnapshot& slot : region.slots) {
            if (slot.item && waiting.contains(slot.item->id)) slot.item->waiting = true;
        }
    };
    if (inventory.own) mark(*inventory.own);
    std::ranges::for_each(inventory.worn, mark);
    return inventory;
}

// What the Systems of the page read of the game.
struct Around final {
    const OwnStash& own;
    const GameOrigin& origin;
    const present::UiLines& lines;
    const ShownInventory& inventory;
    std::uint32_t handSlot = 0;
};

// The page as it is by now.
QuestPage PageNow(const Around& around, const QuestScreen& screen) {
    static const QuestContent kNone{};
    const OwnStash& own = around.own;
    const std::vector<StashAsked> asked = own.requests->All();
    const PW::ItemTables tables = ItemTablesOf(around.origin);
    const InventorySnapshot inventory = screen.held ? *screen.held : OwnInventory(around.inventory, asked);
    QuestMoment moment{.quests = own.quests ? *own.quests : kNone, .save = own.save, .tables = tables, .inventory = inventory, .handSlot = around.handSlot,
                       .unread = screen.unread, .busy = !asked.empty()};
    if (moment.unread.empty() && !own.read) moment.unread = Tell(around.lines, UiLine::StashUnsettled);
    if (!around.origin.takesCarried) {
        moment.held = Tell(around.lines, UiLine::QuestNotHere);
    } else if (Unsettled(own.save)) {
        moment.held = Tell(around.lines, UiLine::StashUnsettled);
    }
    for (const StashAsked& each : asked) {
        if (each.delivery) moment.onItsWay = QuestOnItsWay{each.delivery->quest, each.delivery->have, each.request.parts};
    }
    return QuestPageOf(moment, around.lines, screen.presentation->questPage, screen.state);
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

void SayDelivered(QuestScreen& screen, const present::UiLines& lines, const std::string& quest) {
    screen.state.delivered.push_back(quest);
    screen.state.result = QuestResult{.quest = quest, .text = Tell(lines, UiLine::QuestDelivered), .good = true};
}

// What came this frame of a delivery.
void SayAnswers(QuestScreen& screen, const OwnStash& own, const present::UiLines& lines) {
    for (const StashAnswer& answer : own.answers) {
        if (!answer.asked.delivery) continue;
        const std::string& quest = answer.asked.delivery->quest;
        if (answer.end == DeliveryEnd::Delivered) {
            SayDelivered(screen, lines, quest);
        } else if (answer.end == DeliveryEnd::PutAway) {
            screen.state.result = QuestResult{.quest = quest, .text = Tell(lines, UiLine::QuestPutAway)};
        } else if (answer.unwritten) {
            screen.state.result = QuestResult{.quest = quest, .text = SaveText(lines, *answer.unwritten)};
        } else {
            screen.state.result = QuestResult{.quest = quest, .text = ResultText(answer.result, lines)};
        }
    }
}

// The button of the selected quest pressed, as it was shown.
void Press(QuestScreen& screen, const Around& around, const ClientView& view, OwnStash& own) {
    if (screen.shown.button == QuestButton::Nothing || !screen.shown.selected || !own.quests) return;
    const Quest* quest = own.quests->Find(screen.shown.list[*screen.shown.selected]);
    if (quest == nullptr) return;
    screen.state.selected = quest->id;
    screen.state.result.reset();
    if (std::exchange(screen.shown.button, QuestButton::Nothing) == QuestButton::Accept) {
        std::string refused = AcceptOwnQuest(own, around.lines, *quest);
        screen.changed = screen.changed || refused.empty();
        screen.state.result = refused.empty() ? QuestResult{.quest = quest->id, .text = Tell(around.lines, UiLine::QuestTaken), .good = true, .accepted = true}
                                              : QuestResult{.quest = quest->id, .text = std::move(refused)};
        return;
    }
    const InventorySnapshot inventory = OwnInventory(around.inventory, {});
    const PW::ItemTables tables = ItemTablesOf(around.origin);
    DeliveryAsked asked = AskDelivery(own, view, around.lines, tables, *quest, CarriedPiecesOf(inventory, tables, around.handSlot));
    if (!asked.refused.empty()) {
        screen.state.result = QuestResult{.quest = quest->id, .text = std::move(asked.refused)};
        return;
    }
    if (asked.delivered) SayDelivered(screen, around.lines, quest->id);
    if (WaitingDelivery(own)) screen.held = OwnInventory(around.inventory, own.requests->All());
    screen.changed = screen.changed || asked.delivered || screen.held;
}

// GamePage.Enter.Quests: a multiplayer game may not have read the save yet, and a page opened again starts anew.
K::SystemResult EnterQuests(K::ResMut<QuestScreen> screen, K::ResMut<OwnStash> own, K::Res<GameOrigin> origin, K::Res<InterfaceLines> lines,
                            K::Res<ShownInventory> inventory, K::Res<ClientView> view, K::Query<K::Read<HeldView>> helds, OverlayRoots roots) {
    QuestScreen& s = screen.Get();
    s = QuestScreen{.presentation = std::move(s.presentation), .document = std::move(s.document)};
    if (const auto read = ReadOwn(own.Get()); !read) s.unread = SaveText(lines->lines, read.error());
    const HeldView* held = helds.Get<HeldView>(view->ownPlayer);
    s.shown = PageNow({*own, *origin, lines->lines, *inventory, held != nullptr ? held->slot : 0}, s);
    PutOverlay(roots, s.document, "quests", s.shown.bindings);
    return {};
}

// Quests: a row clicked or focused (the arrows) selects its quest; the button, and Enter on a row, accepts or delivers it; Q, E and
// the tabs' buttons change the tab, which puts the page again (the focus is world_ui's to give); ◀ and ▶ turn a list's page.
K::SystemResult UseQuests(K::MessageReader<Ui::UiAction> actions, K::Res<I::ButtonInput<I::KeyCode>> keys, K::Res<ClientControls> controls,
                          K::Res<OwnHurt> hurt, K::Res<GameOrigin> origin, K::Res<InterfaceLines> lines, K::Res<ShownInventory> inventory,
                          K::Res<ClientView> view, K::Query<K::Read<HeldView>> helds, K::ResMut<OwnStash> own, K::ResMut<QuestScreen> screen,
                          K::Query<K::Write<Ui::UiBindings>, K::Read<Ui::UiRootState>> pages, OverlayRoots roots, K::ResMut<GamePageRequest> page) {
    if (controls->escapePressed || hurt->now) {
        page->Request(GamePage::Playing);
        return {};
    }
    const Ui::UiRootState* root = pages.Get<Ui::UiRootState>(kOverlay);
    if (root == nullptr) return {};
    QuestScreen& s = screen.Get();
    // The Match's receipt is written while the page may be open, by the hand-in; until then nothing here changes the file.
    if (!own.Read().inMemory && s.unread.empty() && Unsettled(own.Read().save)) {
        if (const auto read = ReadOwn(own.Get()); !read) s.unread = SaveText(lines->lines, read.error());
    }
    const HeldView* held = helds.Get<HeldView>(view->ownPlayer);
    const Around around{own.Read(), *origin, lines->lines, *inventory, held != nullptr ? held->slot : 0};
    SayAnswers(s, own.Read(), lines->lines);
    if (s.held && !WaitingDelivery(own.Read())) s.held.reset();

    const std::optional<std::size_t> focusedRow = RowOf(*root, kRowIds, root->focused);
    if (focusedRow != s.focusedRow) {
        s.focusedRow = focusedRow;
        if (focusedRow) Select(s, s.shown.first + *focusedRow);
    }
    bool turned = std::ranges::any_of(kTabKeys, [&](const I::KeyCode key) { return keys->JustPressed(key); });
    for (const Ui::UiAction* action : actions.Read()) {
        const std::string& id = action->action;
        if (id == "pvp.quests_close") {
            page->Request(GamePage::Playing);
            return {};
        }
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
        // A row clicked has taken the focus, which selected its quest above.
        const bool entered = id == "pvp.quest_row" && root->activated && root->activated == action->node;
        if (id == "pvp.quest_act" || entered) Press(s, around, *view, own.Get());
    }
    if (turned && own.Read().quests && !own.Read().quests->quests.empty()) {
        s.state = QuestPageState{.done = !s.state.done, .packPage = s.state.packPage};
        s.focusedRow.reset();
        s.shown = PageNow(around, s);
        PutOverlay(roots, s.document, "quests", s.shown.bindings);
        return {};
    }
    s.shown = PageNow(around, s);
    if (auto bindings = pages.GetMut<Ui::UiBindings>(kOverlay); bindings && bindings.Read().values != s.shown.bindings.values) bindings.Get() = s.shown.bindings;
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
    r.AddSystem<&EnterQuests>(OnState("object_fps_pvp.EnterQuests", SM::EnterScheduleName(GamePage::Quests)));
    r.AddSystem<&UseQuests>(InUpdate("object_fps_pvp.UseQuests", {}, {SM::InState<GamePage, GamePage::Quests>()}));
    r.AddSystem<&LeaveQuests>(OnState("object_fps_pvp.LeaveQuests", SM::ExitScheduleName(GamePage::Quests)));
    r.AddSystem<&TakeOverlay>(OnState("object_fps_pvp.ExitQuests", SM::ExitScheduleName(GamePage::Quests)));
    setup.Prepare([presentation = std::move(presentation)](K::World& world) -> Base::Result<void, O::OrchestrationError> {
        world.SetResource(QuestScreen{
            .presentation = presentation,
            .document = world.ResourceMut<GYO::Engine::WorldAsset::AssetRequests>()->Load<Ui::UiAsset>(A::AssetId("object_fps_pvp.ui.quests_page"))});
        return {};
    });
}

} // namespace object_fps_pvp::client
