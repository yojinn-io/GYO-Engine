#include "client/RoundPage.hpp"

#include "client/ControlsState.hpp"
#include "client/DepartureView.hpp"
#include "client/Overlay.hpp"
#include "client/Pages.hpp"
#include "client/RoundFigure.hpp"
#include "client/SystemMounts.hpp"
#include "object_fps_pvp/present/RoundTexts.hpp"
#include "object_fps_pvp/present/UiLines.hpp"
#include "object_fps_pvp/world/PvpWorld.hpp"

#include "engine/ui/UiAsset.hpp"
#include "engine/ui/UiRoot.hpp"
#include "engine/world_asset/WorldAssetModule.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace object_fps_pvp::client {

namespace K = GYO::Kernel;
namespace SM = GYO::Engine::StateMachine;
namespace Ui = GYO::Engine::Ui;
namespace WA = GYO::Engine::WorldAsset;

namespace {

constexpr std::string_view kCanvas = "round";
constexpr std::string_view kList = "round_items";

// The element of this id among these and what they hold (nullptr: none).
const Ui::UiElement* FindElement(const std::vector<Ui::UiElement>& elements, const std::string_view id) {
    for (const Ui::UiElement& element : elements) {
        if (element.id == id) return &element;
        if (const Ui::UiElement* inside = FindElement(element.children, id)) return inside;
    }
    return nullptr;
}

// The rows the page's list shows, as its document says (max_items; 1: the document has no such list).
std::size_t PageRows(const Ui::UiAsset& asset) {
    const Ui::UiCanvas* canvas = Ui::FindCanvas(*asset.document, kCanvas);
    const Ui::UiElement* list = canvas != nullptr ? FindElement(canvas->children, kList) : nullptr;
    return list != nullptr ? std::max<std::size_t>(list->maxItems, 1) : 1;
}

// The cause as the document's round_cause names it: it has the words and the colour of each.
std::string CauseName(const world::RoundCause cause) {
    switch (cause) {
    case world::RoundCause::Extracted: return "extracted";
    case world::RoundCause::Died: return "died";
    case world::RoundCause::TimeUp: return "time_up";
    case world::RoundCause::GaveUp: return "gave_up";
    }
    return "died";
}

std::size_t PagesOf(const ReturnedRound& shown) { return std::max<std::size_t>((shown.items.size() + shown.pageRows - 1) / shown.pageRows, 1); }

// The list's page, and the pager where there is more than one.
void SetPage(Ui::UiBindings& bindings, const ReturnedRound& shown, const std::vector<sim::ItemDefinition>& definitions) {
    Ui::UiList rows;
    const std::size_t first = shown.page * shown.pageRows;
    for (std::size_t i = first; i < std::min(first + shown.pageRows, shown.items.size()); ++i) {
        Ui::UiListItem row;
        row.fields["name"] = present::ItemName(definitions, shown.items[i].item);
        row.fields["quantity"] = std::to_string(shown.items[i].quantity);
        rows.items.push_back(std::move(row));
    }
    bindings.Set(std::string(kList), std::move(rows));
    bindings.Set("round_paged", PagesOf(shown) > 1);
    bindings.Set("round_page", std::to_string(shown.page + 1));
    bindings.Set("round_pages", std::to_string(PagesOf(shown)));
}

// GamePage.Enter.Round: the page, once (the round is taken).
K::SystemResult EnterRound(K::Res<WA::AssetView> assets, K::Res<world::GameRules> rules, K::Res<InterfaceLines> lines, K::ResMut<ReturnedRound> returned,
                           K::ResMut<GamePageRequest> page, OverlayRoots roots) {
    if (!returned.Read().round) return {};
    ReturnedRound& shown = returned.Get();
    const Ui::UiAsset* document = assets->Get(shown.document);
    // Taken also when it cannot be shown: OpenRound would ask for the page again, for ever.
    RoundSummary round = *std::exchange(shown.round, std::nullopt);
    // It did not load (the game waited for it): nothing would be there to read or to close.
    if (document == nullptr) {
        page->Request(GamePage::Playing);
        return {};
    }
    shown.pageRows = PageRows(*document);
    shown.items = std::move(round.items);
    std::uint64_t pieces = 0;
    for (const RoundItem& item : shown.items) pieces += item.pieces;
    const bool extracted = round.cause == world::RoundCause::Extracted;
    Ui::UiBindings bindings;
    bindings.Set("round_cause", CauseName(round.cause));
    bindings.Set("round_time", present::PlayedText(round.seconds));
    bindings.Set("round_players", std::to_string(round.playersKilled));
    bindings.Set("round_player", shown.player);
    bindings.Set("round_items_count", std::to_string(pieces));
    SetPage(bindings, shown, rules->items);
    // Written, a failed round says what that means for the player; not written, any round says why.
    bindings.Set("round_record", round.recorded && !extracted ? present::Tell(lines->lines, present::UiLine::RoundItemsLost) : round.record);
    bindings.Set("round_record_tone", std::string(round.recorded && extracted ? "good" : "bad"));
    bindings.Set("round_kept", round.kept);
    PutOverlay(roots, shown.document, std::string(kCanvas), std::move(bindings));
    return {};
}

// 閉じる and Esc: the game. ▲ / ▼: the page before or after, round from the last to the first.
K::SystemResult RoundActions(K::MessageReader<Ui::UiAction> actions, K::Res<ClientControls> controls, K::Res<world::GameRules> rules,
                             K::ResMut<ReturnedRound> returned, K::ResMut<GamePageRequest> page, K::Query<K::Write<Ui::UiBindings>> roots) {
    if (controls->escapePressed) {
        page->Request(GamePage::Playing);
        return {};
    }
    for (const Ui::UiAction* action : actions.Read()) {
        if (action->action == "pvp.round_close") {
            page->Request(GamePage::Playing);
            continue;
        }
        const bool next = action->action == "pvp.round_next";
        if (!next && action->action != "pvp.round_prev") continue;
        ReturnedRound& shown = returned.Get();
        const std::size_t pages = PagesOf(shown);
        shown.page = (shown.page + (next ? 1 : pages - 1)) % pages;
        if (auto bindings = roots.GetMut<Ui::UiBindings>(kOverlay)) SetPage(bindings.Get(), shown, rules->items);
    }
    return {};
}

K::SystemResult OpenRound(K::Res<ReturnedRound> returned, K::ResMut<GamePageRequest> page) {
    if (returned->round) page->Request(GamePage::Round);
    return {};
}

} // namespace

void BuildRoundPage(O::WorldSetup& setup) {
    K::Registrar& r = setup.Registrar();
    r.Resource<ReturnedRound>({.name = "object_fps_pvp.ReturnedRound"});
    r.AddSystem<&EnterRound>(OnState("object_fps_pvp.EnterRound", SM::EnterScheduleName(GamePage::Round)));
    r.AddSystem<&TakeOverlay>(OnState("object_fps_pvp.ExitRound", SM::ExitScheduleName(GamePage::Round)));
    r.AddSystem<&OpenRound>(InUpdate("object_fps_pvp.OpenRound", {}, {SM::InState<GamePage, GamePage::Playing>(), DepartureStaying()}));
    r.AddSystem<&RoundActions>(InUpdate("object_fps_pvp.RoundActions", {}, {SM::InState<GamePage, GamePage::Round>()}));
    BuildRoundFigure(setup);
}

void PrepareRoundPage(K::World& world, std::optional<RoundSummary> round, std::string player, const bool later) {
    ReturnedRound returned{.round = std::move(round), .player = std::move(player)};
    // Only a game come back to from a round, or told of one later, has the page: another asks for nothing and waits for nothing.
    if (returned.round || later) {
        returned.document = world.ResourceMut<WA::AssetRequests>()->Load<Ui::UiAsset>(GYO::Engine::Asset::AssetId("object_fps_pvp.ui.result"));
    }
    world.SetResource(std::move(returned));
    PrepareRoundFigure(world);
}

} // namespace object_fps_pvp::client
